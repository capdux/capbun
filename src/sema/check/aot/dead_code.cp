// Source: bun-v1.5.0 src/sema/check/aot/dead_code.rs | Eco: standalone

pub type FileId = u32; pub type Node = u32; pub type ExprId = u32; pub type StmtId = u32;
pub type PatId = u32; pub type FnId = u32; pub type TypeNodeId = u32; pub type SymbolId = u32;
pub type TypeId = u32; pub type Flags = u32;

pub const NODE_NONE: Node = 0xFFFF_FFFF;
pub const STMT_NONE: StmtId = 0xFFFF_FFFF;
pub const EXPR_NONE: ExprId = 0xFFFF_FFFF;
pub const FLAGS_REPLACED_BODY: Flags = 1 << 0;

pub struct CodeRange { start: u32, end: u32 }
pub struct Reported { start: u32, end: u32, code: u32 }
pub struct ModuleOptions { no_unused_locals: bool, no_unused_parameters: bool }
pub struct AssignInfo { has_op: bool, target: ExprId, value: ExprId }
pub struct StmtInfo { is_empty: bool, start: u32, end: u32 }
pub struct FnInfo { flags: Flags, start: u32 }

pub union(enum) NodeData { Expr: ExprId, Stmt: StmtId, Other }
pub union(enum) Parent { None, File, Expr: ExprId, Stmt: StmtId, Other }
pub union(enum) Decl { ImportSpec: u32, ImportDefault: u32, Other }
pub enum TypeNodeTag: u8 { Ref, Typeof, Other }
pub enum ExprTag: u8 { Dot, Index, PrivateIdentifier, Assign, Object, Array, Other }

pub struct VecBuf<T> {
    ptr: ([*]T)? = null, len: usize = 0, cap: usize = 0,
    fn slice(): []const T { if (p := _.ptr) return unsafe { p[0.._.len] }; let e: [0]T = undefined; return e[0..0]; }
    fn slice_mut(*_): []T { if (p := _.ptr) return unsafe { p[0.._.len] }; let e: [0]T = undefined; return e[0..0]; }
    fn push(*_, item: T) {
        if (_.len == _.cap) {
            const nc: usize = if (_.cap == 0) 8 else _.cap * 2;
            unsafe {
                const mem = if (_.cap == 0) std.heap.c_allocator.alloc(T, nc) catch @panic("OOM")
                    else std.heap.c_allocator.realloc(_.ptr.?[0.._.cap], nc) catch @panic("OOM");
                _.ptr = mem.ptr; _.cap = mem.len;
            }
        }
        unsafe { _.ptr.?[_.len] = item; }
        _.len += 1;
    }
    fn extend(*_, items: []const T) { for (it of items) _.push(it); }
    fn clear(*_) { _.len = 0; }
    ~init() { if (_.cap > 0) { if (p := _.ptr) unsafe { std.heap.c_allocator.free(p[0.._.cap]); } } _.ptr = null; _.len = 0; _.cap = 0; }
}

pub struct DeadCodeRanges {
    ranges: VecBuf<CodeRange> = VecBuf<CodeRange>{},
    sorted_ranges: VecBuf<CodeRange> = VecBuf<CodeRange>{},
    fn clear(*_) { _.ranges.clear(); _.sorted_ranges.clear(); }
}

fn range_less(_: void, a: CodeRange, b: CodeRange): bool {
    if (a.start != b.start) return a.start < b.start;
    return a.end < b.end;
}

pub fn is_in_ranges(ranges: []const CodeRange, position: u32): bool {
    for (r of ranges) { if (position >= r.start && position < r.end) return true; }
    return false;
}

pub fn keep_outermost(ranges: *VecBuf<CodeRange>) {
    const empty_ctx: void = undefined;
    let items = ranges.slice_mut();
    std.mem.sortUnstable(CodeRange, items, empty_ctx, range_less);
    let max_end: u32 = 0;
    let write_idx: usize = 0;
    let read_idx: usize = 0;
    while (read_idx < items.len) : (read_idx += 1) {
        const r = items[read_idx];
        const is_nested = r.end <= max_end;
        if (r.end > max_end) max_end = r.end;
        if (!is_nested) { items[write_idx] = r; write_idx += 1; }
    }
    ranges.len = write_idx;
}

pub fn is_in_outermost(ranges: []const CodeRange, position: u32): bool {
    let lo: usize = 0; let hi: usize = ranges.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (ranges[mid].start <= position) lo = mid + 1; else hi = mid;
    }
    return lo != 0 && position < ranges[lo - 1].end;
}

pub struct HirDeadView {
    ctx: *!? = null, data: *const fn (*!?, Node) NodeData, parent: *const fn (*!?, Node) Node,
    expr_tag: *const fn (*!?, ExprId) ExprTag, expr_pos: *const fn (*!?, ExprId) u32,
    expr_assign: *const fn (*!?, ExprId) AssignInfo, is_parenthesized: *const fn (*!?, ExprId) bool,
    type_count: *const fn (*!?) u32, type_tag: *const fn (*!?, TypeNodeId) TypeNodeTag,
    type_pos: *const fn (*!?, TypeNodeId) u32, expr_count: *const fn (*!?) u32,
    pat_count: *const fn (*!?) u32, pat_pos: *const fn (*!?, PatId) u32,
    stmt_info: *const fn (*!?, StmtId) StmtInfo, node_of_stmt: *const fn (*!?, StmtId) Node,
    node_of_expr: *const fn (*!?, ExprId) Node, node_of_fn: *const fn (*!?, FnId) Node,
    fns: *const fn (*!?) []const FnInfo, import_spec_range: *const fn (*!?, u32) CodeRange,
    import_default_pos: *const fn (*!?, u32) u32,
}

pub struct BoundDeadView {
    ctx: *!? = null, parent_of_expr: *const fn (*!?, ExprId) Parent, parent_of_stmt: *const fn (*!?, StmtId) Parent,
    is_head_of_for: *const fn (*!?, HirDeadView, StmtId) bool, is_unchecked_type: *const fn (*!?, usize) bool,
    is_unchecked_expr: *const fn (*!?, usize) bool, pat_prop_parent: *const fn (*!?, usize) PatId?,
    symbol_decls: *const fn (*!?, SymbolId) []const Decl,
}

pub struct DecisionsView {
    ctx: *!? = null, is_dead_expr: *const fn (*!?, ExprId) bool, is_dead_stmt: *const fn (*!?, StmtId) bool,
    dead_stmts: *const fn (*!?) []const StmtId, dead_exprs_and_links: *const fn (*!?) []const ExprId,
    is_short_circuited_link: *const fn (*!?, ExprId) bool, imports_only_in_dead_code: *const fn (*!?) []const SymbolId,
}

pub struct DirectivesView { ctx: *!? = null, preceding: *const fn (*!?, FileId, HirDeadView, u32) u32 }

/// Whether the statement or expression right above `node` is dead.
pub fn is_in_dead_node(hir: HirDeadView, bound: BoundDeadView, decisions: DecisionsView, node: Node): bool {
    let known: Parent = .None;
    switch (hir.data(hir.ctx, node)) {
        .Expr => |e| { known = bound.parent_of_expr(bound.ctx, e); },
        .Stmt => |s| { if (!bound.is_head_of_for(bound.ctx, hir, s)) known = bound.parent_of_stmt(bound.ctx, s); },
        .Other => {},
    }
    switch (known) {
        .File => return false,
        .Expr => |e| { if (hir.expr_tag(hir.ctx, e) != .Assign) return decisions.is_dead_expr(decisions.ctx, e); },
        .Stmt => |s| { if (s != STMT_NONE && !bound.is_head_of_for(bound.ctx, hir, s)) return decisions.is_dead_stmt(decisions.ctx, s); },
        .None, .Other => {},
    }
    let above = hir.parent(hir.ctx, node);
    while (above != NODE_NONE) {
        switch (hir.data(hir.ctx, above)) {
            .Stmt => |s| return decisions.is_dead_stmt(decisions.ctx, s),
            .Expr => |e| return decisions.is_dead_expr(decisions.ctx, e),
            .Other => { above = hir.parent(hir.ctx, above); },
        }
    }
    return false;
}

pub struct DeadCodeChecker {
    ctx: *!? = null, dead_code: DeadCodeRanges = DeadCodeRanges{},
    hir_of: *const fn (*!?, FileId) HirDeadView, bound_of: *const fn (*!?, FileId) BoundDeadView,
    decisions_of: *const fn (*!?, FileId) DecisionsView?, is_in_compile_build: *const fn (*!?, FileId) bool,
    module_options: *const fn (*!?, FileId) ModuleOptions, type_from_node: *const fn (*!?, FileId, TypeNodeId),
    type_of_expr: *const fn (*!?, FileId, ExprId) TypeId, is_assignment_element_with_initializer: *const fn (*!?, FileId, ExprId) bool,
    check_destructuring_assignment: *const fn (*!?, FileId, ExprId, TypeId), check_binding_element_accessibility: *const fn (*!?, FileId, PatId, PatId),
    start_of_expr: *const fn (*!?, FileId, ExprId) u32, end_of_expr: *const fn (*!?, FileId, ExprId) u32,
    end_of_node: *const fn (*!?, FileId, Node) u32, end_of_name_at: *const fn (*!?, FileId, u32) u32,
    push_left_out_functions: *const fn (*!?, *VecBuf<CodeRange>), never_check: *const fn (*!?, FileId, u32, u32),
    remove_diagnostics_in_unchecked_ranges: *const fn (*!?, FileId),

    fn compute_dead_code_ranges(*_, file: FileId) {
        _.dead_code.clear();
        if (_.is_in_compile_build(_.ctx, file)) _.collect_dead_code_ranges(file, *_.dead_code.ranges);
        _.dead_code.sorted_ranges.extend(_.dead_code.ranges.slice());
        keep_outermost(*_.dead_code.sorted_ranges);
    }

    fn clear_dead_code_ranges(*_) { _.dead_code.clear(); }
    fn is_in_dead_code(position: u32): bool { return is_in_outermost(_.dead_code.sorted_ranges.slice(), position); }

    fn resolve_names_in_dead_code(*_, file: FileId) {
        const opts = _.module_options(_.ctx, file);
        if (_.dead_code.sorted_ranges.len == 0 || !(opts.no_unused_locals || opts.no_unused_parameters)) return;
        const hir = _.hir_of(_.ctx, file);
        const bound = _.bound_of(_.ctx, file);
        let tid: u32 = 0;
        const type_count = hir.type_count(hir.ctx);
        while (tid < type_count) : (tid += 1) {
            const tag = hir.type_tag(hir.ctx, tid);
            if ((tag == .Ref || tag == .Typeof) && !bound.is_unchecked_type(bound.ctx, tid as usize)
                && _.is_in_dead_code(hir.type_pos(hir.ctx, tid))) _.type_from_node(_.ctx, file, tid);
        }
        let eid: u32 = 0;
        const expr_count = hir.expr_count(hir.ctx);
        while (eid < expr_count) : (eid += 1) {
            if (bound.is_unchecked_expr(bound.ctx, eid as usize) || !_.is_in_dead_code(hir.expr_pos(hir.ctx, eid))) continue;
            const etag = hir.expr_tag(hir.ctx, eid);
            if (etag == .Dot || etag == .Index || etag == .PrivateIdentifier) {
                * = _.type_of_expr(_.ctx, file, eid);
            } else if (etag == .Assign) {
                const a = hir.expr_assign(hir.ctx, eid);
                const ttag = if (a.target != EXPR_NONE) hir.expr_tag(hir.ctx, a.target) else .Other;
                if (!a.has_op && a.target != EXPR_NONE && (ttag == .Object || ttag == .Array)
                    && !hir.is_parenthesized(hir.ctx, a.target)
                    && !_.is_assignment_element_with_initializer(_.ctx, file, eid))
                {
                    _.check_destructuring_assignment(_.ctx, file, a.target, _.type_of_expr(_.ctx, file, a.value));
                }
            }
        }
        let pid: u32 = 0;
        const pat_count = hir.pat_count(hir.ctx);
        while (pid < pat_count) : (pid += 1) {
            if (pattern := bound.pat_prop_parent(bound.ctx, pid as usize)) {
                if (_.is_in_dead_code(hir.pat_pos(hir.ctx, pid))) _.check_binding_element_accessibility(_.ctx, file, pattern, pid);
            }
        }
    }

    fn collect_dead_code_ranges(file: FileId, dead_code: *VecBuf<CodeRange>) {
        const decisions = _.decisions_of(_.ctx, file) ?? return;
        const hir = _.hir_of(_.ctx, file);
        const bound = _.bound_of(_.ctx, file);
        for (id of decisions.dead_stmts(decisions.ctx)) {
            const st = hir.stmt_info(hir.ctx, id);
            if (!st.is_empty && !is_in_dead_node(hir, bound, decisions, hir.node_of_stmt(hir.ctx, id))) {
                dead_code.push(CodeRange{ start: st.start, end: st.end });
            }
        }
        for (id of decisions.dead_exprs_and_links(decisions.ctx)) {
            if (decisions.is_short_circuited_link(decisions.ctx, id)
                || !is_in_dead_node(hir, bound, decisions, hir.node_of_expr(hir.ctx, id)))
            {
                dead_code.push(CodeRange{ start: _.start_of_expr(_.ctx, file, id), end: _.end_of_expr(_.ctx, file, id) });
            }
        }
    }

    fn never_check_dead_code(file: FileId): VecBuf<CodeRange> {
        let dead_code = VecBuf<CodeRange>{};
        if (!_.is_in_compile_build(_.ctx, file)) return dead_code;
        dead_code.extend(_.dead_code.ranges.slice());
        _.push_imports_used_only_in_dead_code(file, *dead_code);
        _.push_replaced_functions(file, *dead_code);
        _.push_left_out_functions(_.ctx, *dead_code);
        for (r of dead_code.slice()) _.never_check(_.ctx, file, r.start, r.end);
        return dead_code;
    }

    fn push_replaced_functions(file: FileId, dead_code: *VecBuf<CodeRange>) {
        const hir = _.hir_of(_.ctx, file);
        let idx: usize = 0;
        const fns = hir.fns(hir.ctx);
        while (idx < fns.len) : (idx += 1) {
            const f = fns[idx];
            if ((f.flags & FLAGS_REPLACED_BODY) != 0) {
                dead_code.push(CodeRange{ start: f.start, end: _.end_of_node(_.ctx, file, hir.node_of_fn(hir.ctx, idx as FnId)) });
            }
        }
    }

    fn push_imports_used_only_in_dead_code(file: FileId, dead_code: *VecBuf<CodeRange>) {
        const decisions = _.decisions_of(_.ctx, file) ?? return;
        const hir = _.hir_of(_.ctx, file);
        const bound = _.bound_of(_.ctx, file);
        for (symbol of decisions.imports_only_in_dead_code(decisions.ctx)) {
            for (decl of bound.symbol_decls(bound.ctx, symbol)) {
                switch (decl) {
                    .ImportSpec => |spec| dead_code.push(hir.import_spec_range(hir.ctx, spec)),
                    .ImportDefault => |imp| {
                        const start = hir.import_default_pos(hir.ctx, imp);
                        dead_code.push(CodeRange{ start: start, end: _.end_of_name_at(_.ctx, file, start) });
                    },
                    .Other => {},
                }
            }
        }
    }

    fn remove_diagnostics_in_dead_code(*_, file: FileId, dead_code: []const CodeRange) {
        if (dead_code.len > 0) _.remove_diagnostics_in_unchecked_ranges(_.ctx, file);
    }

    fn remove_expected_errors_in_dead_code(
        file: FileId,
        dead_code: []const CodeRange,
        directives: DirectivesView,
        expected_errors: *VecBuf<Reported>,
    ) {
        if (expected_errors.len == 0 || dead_code.len == 0) return;
        const hir = _.hir_of(_.ctx, file);
        let above = VecBuf<u32>{};
        for (r of dead_code) above.push(directives.preceding(directives.ctx, file, hir, r.start));
        let items = expected_errors.slice_mut();
        let write_idx: usize = 0;
        let read_idx: usize = 0;
        while (read_idx < items.len) : (read_idx += 1) {
            const unused = items[read_idx];
            if (!is_in_ranges(dead_code, unused.start) && !contains_u32(above.slice(), unused.start)) {
                items[write_idx] = unused;
                write_idx += 1;
            }
        }
        expected_errors.len = write_idx;
    }
}

fn contains_u32(slice: []const u32, needle: u32): bool {
    for (v of slice) { if (v == needle) return true; }
    return false;
}
