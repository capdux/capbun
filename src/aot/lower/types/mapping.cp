// Source: bun-v1.5.0 src/aot/lower/types/mapping.rs | Eco: decouple

import ir_gen from "../../ir/generated.cp";
import ir_types from "../../ir/types.cp";

pub const LimitId = ir_gen.LimitId;
pub const Mapped = ir_types.Mapped;
pub const CheckerTypeId = u32;

pub enum EdgeKind { Transparent, Contents }
pub struct TypeEdge { target: CheckerTypeId, kind: EdgeKind }
pub struct MappedType { mapped: Mapped, weight: u32? }

pub struct OpenTypes {
    items: std.array_list.Managed(CheckerTypeId),

    static fn init(allocator: std.mem.Allocator): OpenTypes {
        return OpenTypes{ items: std.array_list.Managed(CheckerTypeId).init(allocator) };
    }
    fn is_empty(): bool { return _.items.items.len == 0; }
    fn contains(ty: CheckerTypeId): bool {
        for (item of _.items.items) { if (item == ty) return true; }
        return false;
    }
    fn push(*_, ty: CheckerTypeId)! { _.items.append(ty)?; }
    fn pop(*_) { if (_.items.items.len > 0) * = _.items.pop(); }
    fn clear(*_) { _.items.clearRetainingCapacity(); }
    ~init() { _.items.deinit(); }
}

pub fn map_type_at(allocator: std.mem.Allocator, file: auto, ty: CheckerTypeId): Mapped! {
    const row = usize(file.queries.row_of_type(ty));
    if (entry := file.find_mapped_in_row(row)) return entry.mapped;
    let open = OpenTypes.init(allocator);
    return map_type_anew(allocator, file, ty, row, *open);
}

fn ensure_mapped(allocator: std.mem.Allocator, file: auto, ty: CheckerTypeId, open: *OpenTypes): Mapped! {
    const row = usize(file.queries.row_of_type(ty));
    if (entry := file.find_mapped_in_row(row)) return entry.mapped;
    return map_type_anew(allocator, file, ty, row, open);
}

fn map_type_anew(allocator: std.mem.Allocator, file: auto, ty: CheckerTypeId, row: usize, open: *OpenTypes): Mapped! {
    const unstable_answers_before = file.queries.count_unstable_answers();
    switch (file.explore(ty)) {
        .Alone alone => map_alone(allocator, file, alone, row, unstable_answers_before, open)?,
        .Components components => {
            for (component of components) {
                map_component(allocator, file, component, unstable_answers_before, open)?;
            }
        }
        .Exhausted => map_exhausted_type(allocator, file, ty, row, unstable_answers_before, open)?,
    }
    const entry = file.find_mapped_in_row(row);
    std.debug.assert(entry != null);
    if (found := entry) return found.mapped;
    return Mapped.UNKNOWN;
}

fn map_alone(allocator: std.mem.Allocator, file: auto, alone: auto, row: usize, unstable_answers_before: u64, open: *OpenTypes)! {
    if (file.meet_again(alone, row)) return;
    const single: [1]@TypeOf(alone) = [alone];
    const weight = weigh_component(allocator, file, single[0..1])?;
    * = map_member(allocator, file, single[0..1], weight, unstable_answers_before, open, alone.ty, row)?;
}

fn map_component(allocator: std.mem.Allocator, file: auto, component: auto, unstable_answers_before: u64, open: *OpenTypes)! {
    const first_row = usize(file.queries.row_of_type(component[0].ty));
    if (file.find_mapped_in_row(first_row) != null) return;
    if (component.len == 1) {
        return map_alone(allocator, file, component[0], first_row, unstable_answers_before, open);
    }
    const weight = weigh_component(allocator, file, component)?;
    let idx: usize = 0;
    while (idx < component.len) : (idx += 1) {
        const member = component[idx];
        const row = if (idx == 0) first_row else usize(file.queries.row_of_type(member.ty));
        * = map_member(allocator, file, component, weight, unstable_answers_before, open, member.ty, row)?;
    }
}

fn compare_type_id(_: void, a: CheckerTypeId, b: CheckerTypeId): bool { return a < b; }

fn weigh_component(allocator: std.mem.Allocator, file: auto, component: auto): (u32?)! {
    if (component.len == 1 && component[0].edges.len == 0) return 1;
    let targets = std.array_list.Managed(CheckerTypeId).init(allocator);
    defer targets.deinit();
    for (member of component) {
        for (edge of member.edges) {
            if (!is_member(component, edge.target)) targets.append(edge.target)?;
        }
    }
    if (targets.items.len > 1) {
        const empty_ctx: void = undefined;
        std.mem.sort(CheckerTypeId, targets.items, empty_ctx, compare_type_id);
        let write_idx: usize = 1;
        let read_idx: usize = 1;
        while (read_idx < targets.items.len) : (read_idx += 1) {
            if (targets.items[read_idx] != targets.items[write_idx - 1]) {
                targets.items[write_idx] = targets.items[read_idx];
                write_idx += 1;
            }
        }
        targets.shrinkRetainingCapacity(write_idx);
    }
    const base_len: u32 = if (component.len > std.math.maxInt(u32)) std.math.maxInt(u32) else u32(component.len);
    let weight: u32? = base_len;
    for (target of targets.items) {
        const entry_opt = file.find_mapped(target);
        if (entry_opt == null) { std.debug.assert(false); continue; }
        if (sum := weight) {
            if (part := entry_opt.?.weight) { weight = sum +| part; } else { weight = null; }
        }
    }
    if (weight == null) return null;
    const total = weight.?;
    if (u64(total) <= file.inputs.limits.get(LimitId.MaxTypeNodes)) return total;
    return file.count_reachable_types(component[0].ty);
}

fn map_member(
    allocator: std.mem.Allocator,
    file: auto,
    component: auto,
    weight: u32?,
    unstable_answers_before: u64,
    open: *OpenTypes,
    ty: CheckerTypeId,
    row: usize,
): Mapped! {
    if (entry := file.find_mapped_in_row(row)) return entry.mapped;
    if (!open.is_empty() && open.contains(ty)) return Mapped.UNKNOWN;
    open.push(ty)?;
    if (component.len == 1) file.begin_list_of_function_types();
    const mapped = file.map_shape_member(allocator, ty, component, weight, unstable_answers_before, open)?;
    open.pop();
    const function_types = file.take_list_of_function_types();
    file.keep_mapped(ty, row, MappedType{ mapped: mapped, weight: weight }, unstable_answers_before, function_types);
    return mapped;
}

pub fn resolve_member_edge(
    allocator: std.mem.Allocator,
    file: auto,
    component: auto,
    weight: u32?,
    unstable_answers_before: u64,
    open: *OpenTypes,
    edge: TypeEdge,
): Mapped! {
    if (!is_member(component, edge.target)) return map_mapped_child(allocator, file, edge);
    return switch (edge.kind) {
        .Transparent => {
            const target_row = usize(file.queries.row_of_type(edge.target));
            return map_member(allocator, file, component, weight, unstable_answers_before, open, edge.target, target_row);
        }
        .Contents => {
            let fresh = OpenTypes.init(allocator);
            return map_shallow(allocator, file, edge.target, *fresh);
        }
    };
}

pub fn map_mapped_child(allocator: std.mem.Allocator, file: auto, edge: TypeEdge): Mapped! {
    const entry_opt = file.find_mapped(edge.target);
    if (entry_opt == null) return Mapped.UNKNOWN;
    const entry = entry_opt.?;
    return switch (edge.kind) {
        .Contents => {
            if (entry.weight == null) {
                let fresh = OpenTypes.init(allocator);
                return map_shallow(allocator, file, edge.target, *fresh);
            }
            return entry.mapped;
        }
        .Transparent => entry.mapped,
    };
}

fn map_exhausted_type(allocator: std.mem.Allocator, file: auto, ty: CheckerTypeId, row: usize, unstable_answers_before: u64, open: *OpenTypes)! {
    open.push(ty)?;
    const mapped = file.map_shape_exhausted(allocator, ty, open)?;
    open.pop();
    file.keep_mapped(ty, row, MappedType{ mapped: mapped, weight: null }, unstable_answers_before, null);
}

pub fn resolve_exhausted_edge(allocator: std.mem.Allocator, file: auto, open: *OpenTypes, edge: TypeEdge): Mapped! {
    return switch (edge.kind) {
        .Transparent => if (open.contains(edge.target)) Mapped.UNKNOWN else ensure_mapped(allocator, file, edge.target, open)?,
        .Contents => map_exhausted_contents(allocator, file, edge)?,
    };
}

fn map_exhausted_contents(allocator: std.mem.Allocator, file: auto, edge: TypeEdge): Mapped! {
    if (file.find_mapped(edge.target) == null) {
        const unstable_answers_before = file.queries.count_unstable_answers();
        let open = OpenTypes.init(allocator);
        switch (file.explore(edge.target)) {
            .Alone alone => {
                const target_row = usize(file.queries.row_of_type(edge.target));
                map_alone(allocator, file, alone, target_row, unstable_answers_before, *open)?;
            }
            .Components components => {
                for (component of components) {
                    map_component(allocator, file, component, unstable_answers_before, *open)?;
                    open.clear();
                }
            }
            .Exhausted => return map_shallow(allocator, file, edge.target, *open),
        }
    }
    return map_mapped_child(allocator, file, edge);
}

pub fn map_shallow(allocator: std.mem.Allocator, file: auto, ty: CheckerTypeId, open: *OpenTypes): Mapped! {
    if (cached := file.find_shallow(ty)) return cached;
    if (open.contains(ty)) return Mapped.UNKNOWN;
    open.push(ty)?;
    const mapped = file.map_shape_shallow(allocator, ty, open)?;
    open.pop();
    file.keep_shallow(ty, mapped);
    return mapped;
}

pub fn resolve_shallow_edge(allocator: std.mem.Allocator, file: auto, open: *OpenTypes, edge: TypeEdge): Mapped! {
    return switch (edge.kind) {
        .Transparent => map_shallow(allocator, file, edge.target, open)?,
        .Contents => Mapped.UNKNOWN,
    };
}

fn is_member(component: auto, ty: CheckerTypeId): bool {
    for (member of component) { if (member.ty == ty) return true; }
    return false;
}
