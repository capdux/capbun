// Source: bun-v1.5.0 src/sema/components.rs | Eco: standalone
//! Strongly connected components of the import graph and their topological levels via iterative Tarjan.

pub type FileId = u32;
pub const NO_COMPONENT: u32 = std.math.maxInt(u32);
pub struct Component { files: []const FileId, level: u32, imports: []const u32, first_importer: FileId }

pub struct Components {
    all: []const Component = [],
    of_file: []const u32 = [],
    owns_memory: bool = false,

    static fn empty(): Components { return Components{}; }

    /// True if `file` imports a file that comes after it in program order (directly or via a cycle).
    pub fn importsLaterFile(file: FileId): bool {
        const idx: usize = @intCast(file);
        if (idx >= _.of_file.len) return false;
        const at = _.of_file[idx];
        if (at == NO_COMPONENT || @as(usize, @intCast(at)) >= _.all.len) return false;
        const files = _.all[@as(usize, @intCast(at))].files;
        return files.len > 0 && files[files.len - 1] != file;
    }

    ~init() {
        if (!_.owns_memory) return;
        unsafe {
            for (c of _.all) {
                if (c.files.len > 0) std.heap.c_allocator.free(c.files);
                if (c.imports.len > 0) std.heap.c_allocator.free(c.imports);
            }
            if (_.all.len > 0) std.heap.c_allocator.free(_.all);
            if (_.of_file.len > 0) std.heap.c_allocator.free(_.of_file);
        }
        _.all = []; _.of_file = []; _.owns_memory = false;
    }
}

pub const ImportsOfFileFn = *const fn (*!?, FileId) []const FileId;
pub const EdgesOfNodeFn = *const fn (*!?, usize) []const u32;

pub struct SccResult {
    component_of: []u32 = [],
    components: [][]usize = [],

    ~init() {
        unsafe {
            for (comp of _.components) if (comp.len > 0) std.heap.c_allocator.free(comp);
            if (_.components.len > 0) std.heap.c_allocator.free(_.components);
            if (_.component_of.len > 0) std.heap.c_allocator.free(_.component_of);
        }
        _.component_of = []; _.components = [];
    }
}

struct TarjanNode { index: u32 = NO_COMPONENT, lowlink: u32 = 0, is_on_stack: bool = false }
struct Frame { node: usize, followed: usize }
struct OrderCtx { components: []const []usize }
struct RawUsizeList { ptr: ([*]usize!)? = null, len: usize = 0, cap: usize = 0 }

fn lessU32(_: void, a: u32, b: u32): bool { return a < b; }
fn lessUsize(_: void, a: usize, b: usize): bool { return a < b; }
fn lessByFirstNode(ctx: OrderCtx, a: usize, b: usize): bool { return ctx.components[a][0] < ctx.components[b][0]; }

fn vecPush(comptime T: type, ptr: *([*]T!)?, len: *usize, cap: *usize, item: T) {
    unsafe {
        if (len.* == cap.*) {
            const nc: usize = if (cap.* == 0) 8 else cap.* * 2;
            const mem = if (p := ptr.*) std.heap.c_allocator.realloc(p[0..cap.*], nc) catch @panic("OOM")
                else std.heap.c_allocator.alloc(T, nc) catch @panic("OOM");
            ptr.* = mem.ptr; cap.* = mem.len;
        }
        let dst = ptr.*.?;
        dst[len.*] = item;
    }
    len.* += 1;
}

pub fn buildComponents(order: []const FileId, ctx: *!?, imports_fn: ImportsOfFileFn): Components {
    if (order.len == 0) return Components.empty();
    let max_files: usize = 0;
    for (f of order) { const next: usize = @as(usize, @intCast(f)) + 1; if (next > max_files) max_files = next; }
    const empty_ctx: void = undefined;
    unsafe {
        let node_of = std.heap.c_allocator.alloc(u32, max_files) catch @panic("OOM");
        defer std.heap.c_allocator.free(node_of);
        @memset(node_of, NO_COMPONENT);
        let i: usize = 0;
        while (i < order.len) : (i += 1) node_of[@as(usize, @intCast(order[i]))] = @intCast(i);

        let edges = std.heap.c_allocator.alloc([]u32, order.len) catch @panic("OOM");
        defer { for (e of edges) if (e.len > 0) std.heap.c_allocator.free(e); std.heap.c_allocator.free(edges); }
        i = 0;
        while (i < order.len) : (i += 1) {
            let bp: ([*]u32!)? = null; let bl: usize = 0; let bc: usize = 0;
            for (imp of imports_fn(ctx, order[i])) {
                const idx: usize = @intCast(imp);
                if (idx < node_of.len && node_of[idx] != NO_COMPONENT) vecPush(u32, &bp, &bl, &bc, node_of[idx]);
            }
            if (p := bp) {
                let s = p[0..bl];
                std.mem.sort(u32, s, empty_ctx, lessU32);
                let w: usize = 0; let r: usize = 0;
                while (r < s.len) : (r += 1) { if (w == 0 || s[r] != s[w - 1]) { s[w] = s[r]; w += 1; } }
                const shrunk = std.heap.c_allocator.alloc(u32, w) catch @panic("OOM");
                @memcpy(shrunk, s[0..w]); std.heap.c_allocator.free(p[0..bc]);
                edges[i] = shrunk;
            } else edges[i] = [];
        }

        let scc = stronglyConnectedComponents(edges);
        const nc = scc.components.len;
        let levels = std.heap.c_allocator.alloc(u32, nc) catch @panic("OOM");
        defer std.heap.c_allocator.free(levels);
        @memset(levels, 0);
        let imps = std.heap.c_allocator.alloc(RawUsizeList, nc) catch @panic("OOM");
        @memset(imps, RawUsizeList{});
        defer { for (l of imps) if (p := l.ptr) std.heap.c_allocator.free(p[0..l.cap]); std.heap.c_allocator.free(imps); }
        let last_imp = std.heap.c_allocator.alloc(usize, nc) catch @panic("OOM");
        defer std.heap.c_allocator.free(last_imp);
        @memset(last_imp, std.math.maxInt(usize));

        let num: usize = 0;
        while (num < nc) : (num += 1) {
            for (node of scc.components[num]) {
                for (imp_node of edges[node]) {
                    const imported: usize = @intCast(scc.component_of[@as(usize, @intCast(imp_node))]);
                    if (imported != num) {
                        if (levels[imported] + 1 > levels[num]) levels[num] = levels[imported] + 1;
                        if (last_imp[imported] != num) {
                            last_imp[imported] = num;
                            vecPush(usize, &imps[num].ptr, &imps[num].len, &imps[num].cap, imported);
                        }
                    }
                }
            }
        }

        let first_imp = std.heap.c_allocator.alloc(usize, nc) catch @panic("OOM");
        defer std.heap.c_allocator.free(first_imp);
        i = 0; while (i < nc) : (i += 1) first_imp[i] = scc.components[i][0];
        let rev = nc;
        while (rev > 0) {
            rev -= 1;
            if (p := imps[rev].ptr) {
                for (imported of p[0..imps[rev].len]) { if (first_imp[rev] < first_imp[imported]) first_imp[imported] = first_imp[rev]; }
            }
        }

        let in_order = std.heap.c_allocator.alloc(usize, nc) catch @panic("OOM");
        defer std.heap.c_allocator.free(in_order);
        i = 0; while (i < nc) : (i += 1) in_order[i] = i;
        std.mem.sort(usize, in_order, OrderCtx{ components: scc.components }, lessByFirstNode);
        let index_of = std.heap.c_allocator.alloc(u32, nc) catch @panic("OOM");
        defer std.heap.c_allocator.free(index_of);
        i = 0; while (i < nc) : (i += 1) index_of[in_order[i]] = @intCast(i);

        let out_all = std.heap.c_allocator.alloc(Component, nc) catch @panic("OOM");
        i = 0;
        while (i < nc) : (i += 1) {
            const cn = in_order[i]; const nodes = scc.components[cn];
            let fs = std.heap.c_allocator.alloc(FileId, nodes.len) catch @panic("OOM");
            let k: usize = 0; while (k < nodes.len) : (k += 1) fs[k] = order[nodes[k]];
            let is = std.heap.c_allocator.alloc(u32, imps[cn].len) catch @panic("OOM");
            if (p := imps[cn].ptr) { k = 0; while (k < imps[cn].len) : (k += 1) is[k] = index_of[p[k]]; }
            out_all[i] = Component{ files: fs, level: levels[cn], imports: is, first_importer: order[first_imp[cn]] };
        }
        let out_of_file = std.heap.c_allocator.alloc(u32, max_files) catch @panic("OOM");
        i = 0;
        while (i < max_files) : (i += 1) {
            const n = node_of[i];
            out_of_file[i] = if (n != NO_COMPONENT && @as(usize, @intCast(n)) < scc.component_of.len)
                index_of[@as(usize, @intCast(scc.component_of[@as(usize, @intCast(n))]))] else NO_COMPONENT;
        }
        return Components{ all: out_all, of_file: out_of_file, owns_memory: true };
    }
}

fn sliceEdgesAdapter(raw_ctx: *!?, node: usize): []const u32 {
    unsafe { const ptr: *[]const []u32! = @ptrCast(@alignCast(raw_ctx.?)); return ptr.*[node]; }
}

pub fn stronglyConnectedComponents(edges: []const []u32): SccResult {
    let edges_ref = edges;
    return stronglyConnectedComponentsOf(edges.len, unsafe { &edges_ref }, sliceEdgesAdapter, null);
}

pub fn stronglyConnectedComponentsOf(count: usize, ctx: *!?, edges_of: EdgesOfNodeFn, no_edge: u32?): SccResult {
    const empty_ctx: void = undefined;
    unsafe {
        let nodes = std.heap.c_allocator.alloc(TarjanNode, count) catch @panic("OOM");
        defer std.heap.c_allocator.free(nodes); @memset(nodes, TarjanNode{});
        let component_of = std.heap.c_allocator.alloc(u32, count) catch @panic("OOM");
        @memset(component_of, 0);
        let cp: ([*][]usize!)? = null; let cl: usize = 0; let cc: usize = 0;
        let sp: ([*]usize!)? = null; let sl: usize = 0; let sc: usize = 0;
        defer if (p := sp) std.heap.c_allocator.free(p[0..sc]);
        let pp: ([*]Frame!)? = null; let pl: usize = 0; let pc: usize = 0;
        defer if (p := pp) std.heap.c_allocator.free(p[0..pc]);

        let visited: u32 = 0; let root: usize = 0;
        while (root < count) : (root += 1) {
            if (nodes[root].index != NO_COMPONENT) continue;
            vecPush(Frame, &pp, &pl, &pc, Frame{ node: root, followed: 0 });
            while (pl > 0) {
                let prog = pp.?; const top = pl - 1; const node = prog[top].node;
                if (prog[top].followed == 0) {
                    nodes[node].index = visited; nodes[node].lowlink = visited; nodes[node].is_on_stack = true;
                    visited += 1; vecPush(usize, &sp, &sl, &sc, node);
                }
                const ne_list = edges_of(ctx, node); const followed = prog[top].followed;
                if (followed < ne_list.len) {
                    prog[top].followed = followed + 1;
                    const next_val = ne_list[followed];
                    if (ne := no_edge) { if (next_val == ne) continue; }
                    const next: usize = @intCast(next_val);
                    if (nodes[next].index == NO_COMPONENT) vecPush(Frame, &pp, &pl, &pc, Frame{ node: next, followed: 0 })
                    else if (nodes[next].is_on_stack && nodes[next].index < nodes[node].lowlink) nodes[node].lowlink = nodes[next].index;
                    continue;
                }
                pl -= 1;
                if (pl > 0) {
                    const parent = pp.?[pl - 1].node;
                    if (nodes[node].lowlink < nodes[parent].lowlink) nodes[parent].lowlink = nodes[node].lowlink;
                }
                if (nodes[node].lowlink == nodes[node].index) {
                    const stk = sp.?; let start_idx = sl;
                    while (start_idx > 0) { start_idx -= 1; if (stk[start_idx] == node) break; }
                    const slice = stk[start_idx..sl];
                    let comp = std.heap.c_allocator.alloc(usize, slice.len) catch @panic("OOM");
                    const comp_id: u32 = @intCast(cl); let k: usize = 0;
                    while (k < slice.len) : (k += 1) {
                        const m = slice[k]; nodes[m].is_on_stack = false; component_of[m] = comp_id; comp[k] = m;
                    }
                    sl = start_idx; std.mem.sort(usize, comp, empty_ctx, lessUsize);
                    vecPush([]usize, &cp, &cl, &cc, comp);
                }
            }
        }
        let out_comps: [][]usize = [];
        if (p := cp) {
            out_comps = std.heap.c_allocator.alloc([]usize, cl) catch @panic("OOM");
            @memcpy(out_comps, p[0..cl]); std.heap.c_allocator.free(p[0..cc]);
        }
        return SccResult{ component_of: component_of, components: out_comps };
    }
}
