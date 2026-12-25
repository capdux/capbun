// Source: bun-v1.5.0 src/sema/file_analysis/top_level_await.rs | Eco: standalone
//! Top-level and function-level `await` detection over HIR trees.

pub const ExprId = u32;
pub const StmtId = u32;
pub const FnId = u32;
pub const ClassId = u32;
pub const PatId = u32;
pub const VarId = u32;

pub const SUSPENDS_IN_PARAMETERS: u32 = 1 << 0;

pub struct IdRange {
    start: u32 = 0,
    len: u32 = 0,
}

pub enum Sought: u8 {
    live,
    written,
}

pub enum VarKind: u8 {
    var_decl,
    let_decl,
    const_decl,
    using_decl,
    await_using,
}

pub enum ExprKind: u8 {
    await_expr,
    other,
}

pub union(enum) FnBody {
    block: IdRange,
    expr: ExprId,
    none,
}

pub union(enum) StmtKind {
    ret,
    throw_stmt,
    brk,
    cont,
    block: IdRange,
    for_of_await: bool,
    var_decl: IdRange,
    other,
}

pub union(enum) TreeNode {
    function: FnId,
    expr: ExprId,
    stmt: StmtId,
    cls: ClassId,
    pattern: PatId,
}

pub struct FnNode {
    body: FnBody,
}

pub struct StmtNode {
    kind: StmtKind,
}

pub struct ExprNode {
    kind: ExprKind,
}

pub struct VarNode {
    kind: VarKind,
}

pub struct NodeStack {
    ptr: ([*]TreeNode)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): NodeStack {
        return NodeStack{};
    }

    fn push(*_, node: TreeNode) {
        if (_.len_val == _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 16 else _.cap_val * 2;
            unsafe {
                const mem = if (_.cap_val == 0)
                    std.heap.c_allocator.alloc(TreeNode, new_cap) catch @panic("OOM")
                else
                    std.heap.c_allocator.realloc(_.ptr.?[0.._.cap_val], new_cap) catch @panic("OOM");
                _.ptr = mem.ptr;
                _.cap_val = mem.len;
            }
        }
        unsafe {
            _.ptr.?[_.len_val] = node;
        }
        _.len_val += 1;
    }

    fn pop(*_): TreeNode? {
        if (_.len_val == 0) return null;
        _.len_val -= 1;
        return unsafe { _.ptr.?[_.len_val] };
    }

    ~init() {
        if (_.cap_val > 0) {
            if (p := _.ptr) {
                unsafe {
                    std.heap.c_allocator.free(p[0.._.cap_val]);
                }
            }
        }
        _.ptr = null;
        _.len_val = 0;
        _.cap_val = 0;
    }
}

pub struct VisitedExprs {
    ptr: ([*]u64)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): VisitedExprs {
        return VisitedExprs{};
    }

    fn insert(*_, id: ExprId): bool {
        const word_idx: usize = @as(usize, id) / 64;
        if (word_idx >= _.len_val) {
            const needed = word_idx + 1;
            if (needed > _.cap_val) {
                let new_cap: usize = if (_.cap_val == 0) 4 else _.cap_val * 2;
                while (new_cap < needed) {
                    new_cap *= 2;
                }
                unsafe {
                    const mem = if (_.cap_val == 0)
                        std.heap.c_allocator.alloc(u64, new_cap) catch @panic("OOM")
                    else
                        std.heap.c_allocator.realloc(_.ptr.?[0.._.cap_val], new_cap) catch @panic("OOM");
                    _.ptr = mem.ptr;
                    _.cap_val = mem.len;
                }
            }
            let i = _.len_val;
            while (i < needed) : (i += 1) {
                unsafe {
                    _.ptr.?[i] = 0;
                }
            }
            _.len_val = needed;
        }
        const shift: u6 = @intCast(@as(usize, id) % 64);
        const mask: u64 = @as(u64, 1) << shift;
        unsafe {
            let p = _.ptr.?;
            const is_new = (p[word_idx] & mask) == 0;
            p[word_idx] |= mask;
            return is_new;
        }
    }

    ~init() {
        if (_.cap_val > 0) {
            if (p := _.ptr) {
                unsafe {
                    std.heap.c_allocator.free(p[0.._.cap_val]);
                }
            }
        }
        _.ptr = null;
        _.len_val = 0;
        _.cap_val = 0;
    }
}

pub const IsDeadExprFn = *const fn (*const void!, ExprId) bool;
pub const IsDeadStmtFn = *const fn (*const void!, StmtId) bool;
pub const PushChildrenFn = *const fn (*const void!, TreeNode, *NodeStack) void;
pub const PushParamDecoratorsFn = *const fn (*const void!, FnId, *NodeStack) void;

pub struct Decisions {
    ctx: *!? = null,
    is_dead_expr_fn: IsDeadExprFn? = null,
    is_dead_stmt_fn: IsDeadStmtFn? = null,

    static fn initDefault(): Decisions {
        return Decisions{};
    }

    fn isDeadExpr(expr: ExprId): bool {
        if (f := _.is_dead_expr_fn) {
            if (c := _.ctx) return f(c, expr);
        }
        return false;
    }

    fn isDeadStmt(stmt: StmtId): bool {
        if (f := _.is_dead_stmt_fn) {
            if (c := _.ctx) return f(c, stmt);
        }
        return false;
    }
}

pub struct HirFile {
    ctx: *const void!,
    body: IdRange,
    has_top_level_await: bool,
    rare_syntax: u32,
    stmt_ids: []const StmtId,
    stmts: []const StmtNode,
    exprs: []const ExprNode,
    fns: []const FnNode,
    var_ids: []const VarId,
    vars: []const VarNode,
    push_children_fn: PushChildrenFn,
    push_param_decorators_fn: PushParamDecoratorsFn,
}

/// The parser does not count an `await` in the decorator of a parameter.
pub fn mayAwaitAtTopLevel(hir: HirFile): bool {
    return hir.has_top_level_await || (hir.rare_syntax & SUSPENDS_IN_PARAMETERS) != 0;
}

pub fn hasLiveTopLevelAwait(hir: HirFile, decisions: Decisions): bool {
    if (!mayAwaitAtTopLevel(hir)) return false;
    let roots = collectBodyRoots(hir);
    return hasAwaitBelow(hir, decisions, move roots, .live);
}

pub fn hasWrittenTopLevelAwait(hir: HirFile): bool {
    if (!mayAwaitAtTopLevel(hir)) return false;
    let roots = collectBodyRoots(hir);
    return hasAwaitBelow(hir, Decisions.initDefault(), move roots, .written);
}

pub fn hasLiveAwait(hir: HirFile, decisions: Decisions, function: FnId): bool {
    let roots = NodeStack.init();
    switch (hir.fns[function].body) {
        .block statements => pushStatementsUntilExit(hir, statements, &roots),
        .expr value => roots.push(TreeNode{ expr: value }),
        .none => {},
    }
    return hasAwaitBelow(hir, decisions, move roots, .live);
}

fn collectBodyRoots(hir: HirFile): NodeStack {
    let roots = NodeStack.init();
    const start: usize = hir.body.start;
    const end: usize = start + hir.body.len;
    let i = start;
    while (i < end) : (i += 1) {
        roots.push(TreeNode{ stmt: hir.stmt_ids[i] });
    }
    return move roots;
}

fn pushStatementsUntilExit(hir: HirFile, list: IdRange, stack: *NodeStack) {
    const start: usize = list.start;
    const end: usize = start + list.len;
    let i = start;
    while (i < end) : (i += 1) {
        const statement = hir.stmt_ids[i];
        stack.push(TreeNode{ stmt: statement });
        switch (hir.stmts[statement].kind) {
            .ret, .throw_stmt, .brk, .cont => break,
            else => {},
        }
    }
}

fn hasAwaitBelow(
    hir: HirFile,
    decisions: Decisions,
    move roots: NodeStack,
    sought: Sought,
): bool {
    let visited = VisitedExprs.init();
    let stack = move roots;
    while (node := stack.pop()) {
        let is_await = false;
        switch (node) {
            .function function => {
                hir.push_param_decorators_fn(hir.ctx, function, &stack);
                continue;
            },
            .expr expr => {
                if (decisions.isDeadExpr(expr)) continue;
                if (!visited.insert(expr)) continue;
                is_await = hir.exprs[expr].kind == .await_expr;
            },
            .stmt stmt => {
                if (decisions.isDeadStmt(stmt)) continue;
                is_await = isAwaitStatement(hir, stmt);
            },
            .cls, .pattern => {
                is_await = false;
            },
        }
        if (is_await) return true;
        switch (node) {
            .stmt stmt => {
                if (sought == .live) {
                    switch (hir.stmts[stmt].kind) {
                        .block statements => {
                            pushStatementsUntilExit(hir, statements, &stack);
                            continue;
                        },
                        else => {},
                    }
                }
                hir.push_children_fn(hir.ctx, node, &stack);
            },
            else => hir.push_children_fn(hir.ctx, node, &stack),
        }
    }
    return false;
}

fn isAwaitStatement(hir: HirFile, stmt: StmtId): bool {
    switch (hir.stmts[stmt].kind) {
        .for_of_await is_await => return is_await,
        .var_decl decls => {
            if (decls.len == 0) return false;
            const first = hir.var_ids[decls.start];
            return hir.vars[first].kind == .await_using;
        },
        else => return false,
    }
}
