// Source: bun-v1.5.0 src/aot/lower/types/exploration.rs | Eco: decouple

import shape_edges from "./shape_edges.cp";

pub const CheckerTypeId = shape_edges.CheckerTypeId;
pub const TypeEdges = shape_edges.TypeEdges;

pub struct ExploredType { ty: CheckerTypeId, edges: TypeEdges, ~init() { _.edges.~init(); } }

pub struct Component {
    members: std.array_list.Managed(ExploredType),
    static fn init(allocator: std.mem.Allocator): Component {
        return Component{ members: std.array_list.Managed(ExploredType).init(allocator) };
    }
    ~init() {
        for (*member of _.members.items) member.~init();
        _.members.deinit();
    }
    fn push(*_, move item: ExploredType)! { _.members.append(move item)?; }
    fn slice(): []const ExploredType { return _.members.items; }
}

pub union(enum) Explored {
    Exhausted: void,
    Alone: ExploredType,
    Components: std.array_list.Managed(Component),
    ~init() {
        switch (_.*) {
            .Alone => _.Alone.~init(),
            .Components => { for (*comp of _.Components.items) comp.~init(); _.Components.deinit(); }
            .Exhausted => {}
        }
    }
}

pub union(enum) NodeState { Open: u32, Closed: void }

pub struct Visit {
    explored: ExploredType, next_edge: usize, index: u32, lowest_link: u32, open_start: usize,
    ~init() { _.explored.~init(); }
}

pub struct Walk {
    allocator: std.mem.Allocator,
    states: std.AutoHashMap(CheckerTypeId, NodeState),
    open: std.array_list.Managed(ExploredType),
    path: std.array_list.Managed(Visit),
    components: std.array_list.Managed(Component),

    static fn init(allocator: std.mem.Allocator): Walk {
        return Walk{
            allocator: allocator,
            states: std.AutoHashMap(CheckerTypeId, NodeState).init(allocator),
            open: std.array_list.Managed(ExploredType).init(allocator),
            path: std.array_list.Managed(Visit).init(allocator),
            components: std.array_list.Managed(Component).init(allocator),
        };
    }
    ~init() { _.clear_all(); _.states.deinit(); _.open.deinit(); _.path.deinit(); _.components.deinit(); }
    fn clear_all(*_) {
        _.states.clearRetainingCapacity();
        for (*item of _.open.items) item.~init();
        _.open.clearRetainingCapacity();
        for (*item of _.path.items) item.~init();
        _.path.clearRetainingCapacity();
        for (*comp of _.components.items) comp.~init();
        _.components.clearRetainingCapacity();
    }
}

pub fn enter_type(walk: *Walk, ty: CheckerTypeId, move edges: TypeEdges)! {
    const index: u32 = @intCast(walk.states.count());
    walk.states.put(ty, NodeState{ Open: index })?;
    walk.path.append(Visit{
        explored: ExploredType{ ty: ty, edges: move edges },
        next_edge: 0, index: index, lowest_link: index, open_start: walk.open.items.len,
    })?;
}

pub fn leave_type(walk: *Walk)! {
    if (walk.path.items.len == 0) return;
    let finished = walk.path.pop().?;
    const closes_component = finished.lowest_link == finished.index;
    if (closes_component && walk.open.items.len == finished.open_start) {
        walk.states.put(finished.explored.ty, NodeState{ Closed: undefined })?;
        let comp = Component.init(walk.allocator);
        comp.push(move finished.explored)?;
        walk.components.append(move comp)?;
    } else {
        walk.open.append(move finished.explored)?;
        if (closes_component) {
            let comp = Component.init(walk.allocator);
            const start = finished.open_start;
            let idx: usize = start;
            while (idx < walk.open.items.len) : (idx += 1) {
                walk.states.put(walk.open.items[idx].ty, NodeState{ Closed: undefined })?;
                comp.push(move walk.open.items[idx])?;
            }
            walk.open.shrinkRetainingCapacity(start);
            walk.components.append(move comp)?;
        }
    }
    if (walk.path.items.len > 0) {
        const last = walk.path.items.len - 1;
        walk.path.items[last].lowest_link = @min(walk.path.items[last].lowest_link, finished.lowest_link);
    }
}

pub fn explore(allocator: std.mem.Allocator, file: auto, root: CheckerTypeId): Explored! {
    std.debug.assert(file.find_mapped(root) == null);
    if (file.types.exhausted.contains(root)) return Explored{ Exhausted: undefined };
    let edges = shape_edges.collect_edges(allocator, file, root)?;
    let all_mapped = true;
    for (edge of edges.slice()) {
        if (file.find_mapped(edge.target) == null) { all_mapped = false; break; }
    }
    if (all_mapped) {
        return Explored{ Alone: ExploredType{ ty: root, edges: move edges } };
    } else {
        if (components := explore_parts(allocator, file, root, move edges)?) return Explored{ Components: move components };
        return Explored{ Exhausted: undefined };
    }
}

fn explore_parts(allocator: std.mem.Allocator, file: auto, root: CheckerTypeId, move edges: TypeEdges): (std.array_list.Managed(Component)?)! {
    file.types.walk.clear_all();
    enter_type(*file.types.walk, root, move edges)?;
    if (!walk_from_root(allocator, file, *file.types.walk, root)?) { file.types.walk.clear_all(); return null; }
    let components = std.array_list.Managed(Component).init(allocator);
    errdefer components.deinit();
    for (*comp of file.types.walk.components.items) components.append(move comp.*)?;
    file.types.walk.components.clearRetainingCapacity();
    file.types.walk.clear_all();
    return move components;
}

fn walk_from_root(allocator: std.mem.Allocator, file: auto, walk: *Walk, root: CheckerTypeId): bool! {
    const limit: u64 = file.inputs.limits.max_type_nodes();
    while (walk.path.items.len > 0) {
        const last = walk.path.items.len - 1;
        const next_idx = walk.path.items[last].next_edge;
        const edge_slice = walk.path.items[last].explored.edges.slice();
        if (next_idx >= edge_slice.len) { leave_type(walk)?; continue; }
        const edge = edge_slice[next_idx];
        walk.path.items[last].next_edge = next_idx + 1;
        if (file.find_mapped(edge.target) != null) continue;
        if (file.types.exhausted.contains(edge.target)) {
            for (visit of walk.path.items) file.types.exhausted.put(visit.explored.ty, undefined)?;
            return false;
        }
        if (state := walk.states.get(edge.target)) {
            switch (state) {
                .Closed => {}
                .Open open_index => walk.path.items[last].lowest_link = @min(walk.path.items[last].lowest_link, open_index),
            }
        } else if (@as(u64, walk.states.count()) >= limit) {
            file.types.exhausted.put(root, undefined)?;
            return false;
        } else {
            let next_edges = shape_edges.collect_edges(allocator, file, edge.target)?;
            enter_type(walk, edge.target, move next_edges)?;
        }
    }
    return true;
}

pub fn count_reachable_types(allocator: std.mem.Allocator, file: auto, root: CheckerTypeId): (u32?)! {
    const limit: u64 = file.inputs.limits.max_type_nodes();
    let visited = std.AutoHashMap(CheckerTypeId, void).init(allocator);
    defer visited.deinit();
    visited.put(root, undefined)?;
    let pending = std.array_list.Managed(CheckerTypeId).init(allocator);
    defer pending.deinit();
    pending.append(root)?;
    while (pending.items.len > 0) {
        const ty = pending.pop().?;
        if (@as(u64, visited.count()) > limit || file.types.exhausted.contains(ty)) return null;
        let edges = shape_edges.collect_edges(allocator, file, ty)?;
        for (edge of edges.slice()) {
            if (!visited.contains(edge.target)) { visited.put(edge.target, undefined)?; pending.append(edge.target)?; }
        }
    }
    return @intCast(visited.count());
}
