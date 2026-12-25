// Source: bun-v1.5.0 src/sema/module_format/this_of_file.rs | Eco: standalone

pub type ExprId = u32;
pub type FnId = u32;
pub type MemberId = u32;
pub type StmtId = u32;
pub type ClassId = u32;
pub type PatternId = u32;
pub type Flags = u32;
pub const ID_NONE: u32 = 0xFFFF_FFFF;
pub const FLAGS_STATIC: Flags = 1 << 0;

pub enum ExprKind: u8 { This, Jsx, Other }
pub enum FnKind: u8 { Arrow, Other }
pub enum StmtKind: u8 { Module, Enum, Other }
pub enum ControlFlow: u8 { Continue, Break }
enum ValuesBehindClasses: u8 { PassedBy, Visited }

pub union(enum) FnBody { None: void, Expr: ExprId, Block: []const StmtId }
pub union(enum) TreeNode { Function: FnId, Expr: ExprId, Stmt: StmtId, Class: ClassId, Pattern: PatternId }
pub struct ExprInfo { kind: ExprKind = .Other, pos: u32 = 0 }
pub struct FnInfo { kind: FnKind = .Other, start: u32 = 0, body: FnBody = .None }
pub struct MemberInfo { flags: Flags = 0, init_expr: ExprId = ID_NONE }
pub struct StmtInfo { kind: StmtKind = .Other, loc_end: u32 = 0 }

pub struct PositionSet {
    ptr: ([*]u8!)? = null,
    len: usize = 0,
    static fn init(len: usize): PositionSet {
        if (len == 0) return PositionSet{};
        const mem = unsafe { std.heap.c_allocator.alloc(u8, len) catch @panic("OOM") };
        for (*b of mem) { b.* = 0; }
        return PositionSet{ ptr: mem.ptr, len: mem.len };
    }
    fn contains(idx: usize): bool {
        if (idx >= _.len) return false;
        if (p := _.ptr) return unsafe { p[idx] != 0 };
        return false;
    }
    fn insert(*_, idx: usize) {
        if (idx >= _.len || _.ptr == null) return;
        unsafe { let p = _.ptr.?; p[idx] = 1; }
    }
    ~init() { if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.len]); } _.ptr = null; _.len = 0; } }
}

pub struct OwnedVec<T> {
    ptr: ([*]T!)? = null,
    len: usize = 0,
    cap: usize = 0,
    fn push(*_, item: T) {
        if (_.len == _.cap) {
            const new_cap: usize = if (_.cap == 0) 16 else _.cap * 2;
            unsafe {
                const mem = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap], new_cap) catch @panic("OOM")
                    else std.heap.c_allocator.alloc(T, new_cap) catch @panic("OOM");
                _.ptr = mem.ptr;
                _.cap = mem.len;
            }
        }
        unsafe { if (_.ptr != null) { let p = _.ptr.?; p[_.len] = item; } }
        _.len += 1;
    }
    fn pop(*_): T? {
        if (_.len == 0) return null;
        _.len -= 1;
        if (p := _.ptr) return unsafe { p[_.len] };
        return null;
    }
    ~init() { if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap]); } _.ptr = null; _.len = 0; _.cap = 0; } }
}

pub type ExprIdList = OwnedVec<ExprId>;
pub type TreeNodeStack = OwnedVec<TreeNode>;
pub type VisitExprFn = *const fn (*!?, ExprId) ControlFlow;

pub struct HirFileView {
    ctx: *!? = null,
    body: []const StmtId = [],
    exprs: []const ExprInfo = [],
    fns: []const FnInfo = [],
    members: []const MemberInfo = [],
    stmts: []const StmtInfo = [],
    has_typescript_semantics: bool = false,
    legacy_decorators: bool = false,
    class_members: *const fn (*!?, ClassId) []const MemberId,
    is_field_moved_by_legacy_decorators: *const fn (*!?, MemberId) bool,
    push_children: *const fn (*!?, TreeNode, *TreeNodeStack),
    push_parameter_decorators: *const fn (*!?, FnId, *TreeNodeStack),
}
pub struct DecisionsView {
    ctx: *!? = null,
    is_dead_expr: (*const fn (*!?, ExprId) bool)? = null,
    is_dead_stmt: (*const fn (*!?, StmtId) bool)? = null,
    fn isDeadExpr(expr: ExprId): bool { if (f := _.is_dead_expr) return f(_.ctx, expr); return false; }
    fn isDeadStmt(stmt: StmtId): bool { if (f := _.is_dead_stmt) return f(_.ctx, stmt); return false; }
}

fn takes_this(expr: ExprInfo, jsx_takes_this: bool): bool {
    switch (expr.kind) { .This => return true, .Jsx => return jsx_takes_this, .Other => return false }
}
fn is_compiled_to_function(hir: HirFileView, stmt: StmtId): bool {
    return hir.stmts[stmt].kind == .Module || hir.stmts[stmt].kind == .Enum;
}
fn is_value_assigned_behind_class(hir: HirFileView, member: MemberId): bool {
    return hir.has_typescript_semantics && hir.legacy_decorators
        && (hir.members[member].flags & FLAGS_STATIC) != 0
        && hir.is_field_moved_by_legacy_decorators(hir.ctx, member);
}

fn visit_this_below(
    hir: HirFileView, decisions: DecisionsView, stack: *TreeNodeStack,
    values_behind_classes: ValuesBehindClasses, jsx_takes_this: bool, visit_ctx: *!?, visit_fn: VisitExprFn,
) {
    let any_this = false;
    for (e of hir.exprs) { if (takes_this(e, jsx_takes_this)) { any_this = true; break; } }
    if (!any_this) return;
    let skipped_exprs = PositionSet.init(hir.exprs.len);
    while (node := stack.pop()) {
        switch (node) {
            .Function func => {
                if (hir.fns[func].kind != .Arrow) { hir.push_parameter_decorators(hir.ctx, func, stack); continue; }
            }
            .Expr expr => {
                if (decisions.isDeadExpr(expr) || skipped_exprs.contains(expr)) continue;
                if (takes_this(hir.exprs[expr], jsx_takes_this) && visit_fn(visit_ctx, expr) == .Break) return;
                skipped_exprs.insert(expr);
            }
            .Stmt stmt => { if (decisions.isDeadStmt(stmt) || is_compiled_to_function(hir, stmt)) continue; }
            .Class cls => {
                for (member of hir.class_members(hir.ctx, cls)) {
                    const runs_around = values_behind_classes == .Visited && is_value_assigned_behind_class(hir, member);
                    if (!runs_around && hir.members[member].init_expr != ID_NONE) skipped_exprs.insert(hir.members[member].init_expr);
                }
            }
            .Pattern => {}
        }
        hir.push_children(hir.ctx, node, stack);
    }
}

fn visit_this_of_file(hir: HirFileView, decisions: DecisionsView, visit_ctx: *!?, visit_fn: VisitExprFn) {
    let stack = TreeNodeStack{};
    for (stmt of hir.body) { stack.push(TreeNode{ Stmt: stmt }); }
    visit_this_below(hir, decisions, *stack, .PassedBy, false, visit_ctx, visit_fn);
}
fn mark_found(ctx: *!?, expr: ExprId): ControlFlow {
    * = expr;
    if (p := ctx) { unsafe { const flag = p as *bool!; flag.* = true; } }
    return .Break;
}
fn record_pos(ctx: *!?, expr: ExprId): ControlFlow {
    if (p := ctx) { unsafe { const set = p as *PositionSet!; set.insert(expr); } }
    return .Continue;
}
fn push_expr(ctx: *!?, expr: ExprId): ControlFlow {
    if (p := ctx) { unsafe { const list = p as *ExprIdList!; list.push(expr); } }
    return .Continue;
}
fn eval_own_this_impl(hir: HirFileView, func: FnId, jsx_takes_this: bool): bool {
    let stack = TreeNodeStack{};
    hir.push_children(hir.ctx, TreeNode{ Function: func }, *stack);
    let is_found = false;
    visit_this_below(hir, DecisionsView{}, *stack, .Visited, jsx_takes_this, unsafe { &is_found as *!? }, mark_found);
    return is_found;
}

pub fn has_live_this_of_file(hir: HirFileView, decisions: DecisionsView): bool {
    let is_found = false;
    visit_this_of_file(hir, decisions, unsafe { &is_found as *!? }, mark_found);
    return is_found;
}
pub fn evaluates_own_this(hir: HirFileView, func: FnId, jsx_takes_this: bool): bool { return eval_own_this_impl(hir, func, jsx_takes_this); }
pub fn collect_this_of_file(hir: HirFileView): PositionSet {
    let found = PositionSet.init(hir.exprs.len);
    visit_this_of_file(hir, DecisionsView{}, unsafe { &found as *!? }, record_pos);
    return move found;
}
pub fn list_this_of_file(hir: HirFileView): ExprIdList {
    let found = ExprIdList{};
    visit_this_of_file(hir, DecisionsView{}, unsafe { &found as *!? }, push_expr);
    return move found;
}

pub struct ThisPositions {
    ptr: ([*]u32!)? = null,
    len: usize = 0,
    jsx_takes_this: bool = false,
    static fn of(hir: HirFileView, jsx_takes_this: bool): ThisPositions {
        let count: usize = 0;
        for (e of hir.exprs) { if (takes_this(e, jsx_takes_this)) count += 1; }
        if (count == 0) return ThisPositions{ jsx_takes_this: jsx_takes_this };
        let mem = unsafe { std.heap.c_allocator.alloc(u32, count) catch @panic("OOM") };
        let i: usize = 0;
        for (e of hir.exprs) { if (takes_this(e, jsx_takes_this)) { mem[i] = e.pos; i += 1; } }
        const empty_sort_ctx: void = undefined;
        std.mem.sort(u32, mem, empty_sort_ctx, std.sort.asc(u32));
        return ThisPositions{ ptr: mem.ptr, len: mem.len, jsx_takes_this: jsx_takes_this };
    }
    fn evaluates_own_this(hir: HirFileView, func: FnId): bool {
        const start = hir.fns[func].start;
        let end: u32 = 0xFFFF_FFFF;
        switch (hir.fns[func].body) {
            .Block stmts => { if (stmts.len > 0) end = hir.stmts[stmts[stmts.len - 1]].loc_end; }
            .None, .Expr => {}
        }
        if (p := _.ptr) {
            let lo: usize = 0;
            let hi: usize = _.len;
            while (lo < hi) { const mid = lo + (hi - lo) / 2; if (unsafe { p[mid] } < start) lo = mid + 1 else hi = mid; }
            if (lo < _.len && unsafe { p[lo] } < end) return eval_own_this_impl(hir, func, _.jsx_takes_this);
        }
        return false;
    }
    ~init() { if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.len]); } _.ptr = null; _.len = 0; } }
}
