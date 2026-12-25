// Source: bun-v1.5.0 src/sema/fold/dead_code.rs | Eco: standalone
//! Identifies dead AST roots from folded conditions/switches/exits and marks subtrees below them.

pub type Atom = u32; pub type ExprId = u32; pub type StmtId = u32; pub type FnId = u32;
pub type ClassId = u32; pub type PatId = u32; pub type CaseId = u32;
pub const ID_NONE: u32 = 0xFFFF_FFFF;

pub union(enum) TreeNode { Expr: ExprId, Stmt: StmtId, Function: FnId, Class: ClassId, Pattern: PatId }
pub union(enum) Parent { None: void, Other: void }
pub union(enum) FnBody { Block: IdSpan, Other: void }

pub struct IdSpan { start: u32, len: u32 }
pub struct IfStmt { test_expr: ExprId, yes: StmtId, no: StmtId }
pub struct LabeledStmt { label: Atom, body: StmtId }
pub struct WhileStmt { test_expr: ExprId, body: StmtId }
pub struct ForStmt { test_expr: ExprId, update: ExprId, body: StmtId }
pub struct SwitchStmt { expr: ExprId, cases: IdSpan }
pub struct CaseInfo { test_expr: ExprId, body: IdSpan }
pub struct ExcludedOperand { operand: ExprId, excluded_under_minify: bool, excluded_by_bun_run: bool }

pub union(enum) StmtKind {
    If: IfStmt, Labeled: LabeledStmt, While: WhileStmt, For: ForStmt, Switch: SwitchStmt,
    Block: IdSpan, ExportDefault: void, Exit: void, UnreachedDecl: void, Other: void,
}

pub struct TreeNodeList {
    ptr: ([*]TreeNode!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,
    fn slice(): []const TreeNode { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let e: [0]TreeNode = undefined; return e[0..0]; }
    fn push(*_, item: TreeNode) {
        if (_.len_val == _.cap_val) {
            const nc: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                const mem = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
                else std.heap.c_allocator.alloc(TreeNode, nc) catch @panic("OOM");
                _.ptr = mem.ptr; _.cap_val = mem.len;
            }
        }
        unsafe { if (_.ptr != null) { let p = _.ptr.?; p[_.len_val] = item; } }
        _.len_val += 1;
    }
    fn extendSlice(*_, items: []const TreeNode) { for (item of items) _.push(item); }
    fn pop(*_): TreeNode? {
        if (_.len_val == 0) return null;
        _.len_val -= 1;
        if (p := _.ptr) return unsafe { p[_.len_val] };
        return null;
    }
    ~init() { unsafe { if (p := _.ptr) std.heap.c_allocator.free(p[0.._.cap_val]); } _.ptr = null; _.len_val = 0; _.cap_val = 0; }
}

pub struct PositionSet {
    ptr: ([*]u64!)? = null,
    words_len: usize = 0,
    static fn init(count: usize): PositionSet {
        const words = (count + 63) / 64;
        if (words == 0) return PositionSet{};
        unsafe {
            const mem = std.heap.c_allocator.alloc(u64, words) catch @panic("OOM");
            @memset(mem, 0);
            return PositionSet{ ptr: mem.ptr, words_len: mem.len };
        }
    }
    fn contains(idx: usize): bool {
        const w = idx / 64;
        if (w >= _.words_len) return false;
        if (p := _.ptr) { const sh: u6 = @intCast(idx % 64); return unsafe { ((p[w] >> sh) & 1) != 0 }; }
        return false;
    }
    fn insert(*_, idx: usize) {
        const w = idx / 64;
        if (w >= _.words_len || _.ptr == null) return;
        const sh: u6 = @intCast(idx % 64);
        unsafe { let p = _.ptr.?; p[w] |= (@as(u64, 1) << sh); }
    }
    ~init() { unsafe { if (p := _.ptr) std.heap.c_allocator.free(p[0.._.words_len]); } _.ptr = null; _.words_len = 0; }
}

pub struct DeadRoots { all: TreeNodeList = TreeNodeList{}, in_bun_run: TreeNodeList = TreeNodeList{} }
pub struct MarkedNodes { exprs: PositionSet, stmts: PositionSet, functions: PositionSet }

pub struct DeadCodeCtx {
    ctx: *!? = null, expr_count: usize = 0,
    fn_bodies: []const FnBody = [], stmts: []const StmtKind = [], cases: []const CaseInfo = [],
    body_stmts: []const StmtId = [], excluded_operands: []const ExcludedOperand = [],
    decided_exprs: []const ExprId = [], dropped_labels: []const Atom = [],
    has_jsdoc: bool = false, assumes_minify_syntax: bool = false,
    parent_of_stmt: *const fn (*!?, StmtId) Parent,
    condition: *const fn (*!?, ExprId) bool?,
    is_test_truthy_in_bun_run: *const fn (*!?, ExprId) bool?,
    is_case_equal: *const fn (*!?, ExprId, ExprId) bool?,
    stmt_list_slice: *const fn (*!?, IdSpan) []const StmtId,
    exports_value: *const fn (*!?, StmtId) bool,
    is_expr_in_jsdoc: *const fn (*!?, ExprId) bool,
    push_children: *const fn (*!?, TreeNode, *TreeNodeList),
    push_removed_by_bun_run: *const fn (*!?, *DeadRoots),
}

fn containsAtom(haystack: []const Atom, needle: Atom): bool {
    for (a of haystack) { if (a == needle) return true; }
    return false;
}

pub struct DeadCodeFolder {
    c: DeadCodeCtx,

    fn findDeadRoots(): DeadRoots {
        let roots = DeadRoots{};
        for (ex of _.c.excluded_operands) {
            if (ex.operand == ID_NONE) continue;
            const node = TreeNode{ Expr: ex.operand };
            roots.all.push(node);
            const in_run = if (_.c.assumes_minify_syntax) ex.excluded_under_minify else ex.excluded_by_bun_run;
            if (in_run) roots.in_bun_run.push(node);
        }
        let idx: usize = 0;
        while (idx < _.c.stmts.len) : (idx += 1) {
            const st: StmtId = @intCast(idx);
            if (switch (_.c.parent_of_stmt(_.c.ctx, st)) { .None => true, .Other => false }) continue;
            switch (_.c.stmts[idx]) {
                .If info => {
                    let excluded: StmtId = ID_NONE;
                    if (cond := _.c.condition(_.c.ctx, info.test_expr)) {
                        excluded = if (cond) info.no else info.yes;
                    }
                    if (excluded != ID_NONE) {
                        roots.all.push(TreeNode{ Stmt: excluded });
                        if (_.c.is_test_truthy_in_bun_run(_.c.ctx, info.test_expr) != null) {
                            roots.in_bun_run.push(TreeNode{ Stmt: excluded });
                        }
                    }
                },
                .Labeled lbl => {
                    if (containsAtom(_.c.dropped_labels, lbl.label) && !_.countsUnreached(lbl.body)) {
                        roots.all.push(TreeNode{ Stmt: lbl.body });
                        roots.in_bun_run.push(TreeNode{ Stmt: lbl.body });
                    }
                },
                else => _.pushExcludedParts(st, &roots.all),
            }
        }
        _.pushStatementsNeverReached(&roots.all);
        _.pushDefaultExportsOfTypes(&roots);
        for (e of _.c.decided_exprs) {
            const first = roots.all.len_val;
            _.c.push_children(_.c.ctx, TreeNode{ Expr: e }, &roots.all);
            roots.in_bun_run.extendSlice(roots.all.slice()[first..]);
        }
        _.c.push_removed_by_bun_run(_.c.ctx, &roots);
        _.pushExpressionsInComments(&roots);
        return roots;
    }

    fn pushExpressionsInComments(roots: *DeadRoots) {
        if (!_.c.has_jsdoc) return;
        const first = roots.all.len_val;
        let idx: usize = 0;
        while (idx < _.c.expr_count) : (idx += 1) {
            const e: ExprId = @intCast(idx);
            if (_.c.is_expr_in_jsdoc(_.c.ctx, e)) roots.all.push(TreeNode{ Expr: e });
        }
        roots.in_bun_run.extendSlice(roots.all.slice()[first..]);
    }

    fn pushDefaultExportsOfTypes(roots: *DeadRoots) {
        for (st of _.c.body_stmts) {
            const is_def = switch (_.c.stmts[st]) { .ExportDefault => true, else => false };
            if (is_def && !_.c.exports_value(_.c.ctx, st)) {
                roots.all.push(TreeNode{ Stmt: st });
                roots.in_bun_run.push(TreeNode{ Stmt: st });
            }
        }
    }

    fn pushExcludedParts(stmt: StmtId, roots: *TreeNodeList) {
        switch (_.c.stmts[stmt]) {
            .While w => { if (cond := _.c.condition(_.c.ctx, w.test_expr)) { if (!cond) roots.push(TreeNode{ Stmt: w.body }); } },
            .For f => {
                if (f.test_expr != ID_NONE) {
                    if (cond := _.c.condition(_.c.ctx, f.test_expr)) {
                        if (!cond) {
                            roots.push(TreeNode{ Stmt: f.body });
                            if (f.update != ID_NONE) roots.push(TreeNode{ Expr: f.update });
                        }
                    }
                }
            },
            .Switch sw => _.pushClausesNeverEntered(sw.expr, sw.cases, roots),
            else => {},
        }
    }

    fn isCaseSelected(discriminant: ExprId, case_id: CaseId): bool? {
        const test_expr = _.c.cases[case_id].test_expr;
        if (test_expr == ID_NONE) return null;
        return _.c.is_case_equal(_.c.ctx, discriminant, test_expr);
    }

    fn pushClausesNeverEntered(discriminant: ExprId, cases: IdSpan, roots: *TreeNodeList) {
        const n: usize = cases.len;
        let sels: []bool? = unsafe { std.heap.c_allocator.alloc(bool?, n) catch @panic("OOM") };
        defer unsafe { std.heap.c_allocator.free(sels); }
        let always_selected: usize? = null;
        let i: usize = 0;
        while (i < n) : (i += 1) {
            const s = _.isCaseSelected(discriminant, cases.start + @as(u32, @intCast(i)));
            sels[i] = s;
            if (always_selected == null) { if (v := s) { if (v) always_selected = i; } }
        }
        let falls_through = false;
        i = 0;
        while (i < n) : (i += 1) {
            const cid: CaseId = cases.start + @as(u32, @intCast(i));
            const is_false = if (v := sels[i]) !v else false;
            let can_select = !is_false;
            if (sel := always_selected) can_select = _.c.cases[cid].test_expr != ID_NONE && i <= sel && !is_false;
            const body = _.c.stmt_list_slice(_.c.ctx, _.c.cases[cid].body);
            if (can_select || falls_through) {
                let leaves = false;
                for (st of body) { if (_.alwaysLeavesList(st)) { leaves = true; break; } }
                falls_through = !leaves;
            } else {
                for (st of body) { if (!_.countsUnreached(st)) roots.push(TreeNode{ Stmt: st }); }
            }
        }
    }

    fn pushStatementsNeverReached(roots: *TreeNodeList) {
        for (fb of _.c.fn_bodies) { switch (fb) { .Block list => _.pushStatementsAfterExit(list, roots), .Other => {} } }
        let idx: usize = 0;
        while (idx < _.c.stmts.len) : (idx += 1) {
            const st: StmtId = @intCast(idx);
            if (switch (_.c.parent_of_stmt(_.c.ctx, st)) { .None => true, .Other => false }) continue;
            switch (_.c.stmts[idx]) {
                .Block list => _.pushStatementsAfterExit(list, roots),
                .Switch sw => {
                    let i: u32 = 0;
                    while (i < sw.cases.len) : (i += 1) _.pushStatementsAfterExit(_.c.cases[sw.cases.start + i].body, roots);
                },
                else => {},
            }
        }
    }

    fn pushStatementsAfterExit(list: IdSpan, roots: *TreeNodeList) {
        let exited = false;
        for (st of _.c.stmt_list_slice(_.c.ctx, list)) {
            if (exited) { if (!_.countsUnreached(st)) roots.push(TreeNode{ Stmt: st }); }
            else if (_.alwaysLeavesList(st)) exited = true;
        }
    }

    @inline fn alwaysLeavesList(statement: StmtId): bool {
        return switch (_.c.stmts[statement]) {
            .Exit => true,
            .If _, .Block _ => _.alwaysLeavesListSlow(statement),
            else => false,
        };
    }

    fn alwaysLeavesListSlow(statement: StmtId): bool {
        let cur = statement;
        while (true) {
            const info = switch (_.c.stmts[cur]) { .If x => x, else => break };
            if (cond := _.c.condition(_.c.ctx, info.test_expr)) cur = if (cond) info.yes else info.no
            else if (_.alwaysLeavesList(info.yes)) cur = info.no
            else return false;
            if (cur == ID_NONE) return false;
        }
        return switch (_.c.stmts[cur]) {
            .Exit => true,
            .Block list => {
                for (inner of _.c.stmt_list_slice(_.c.ctx, list)) { if (_.alwaysLeavesList(inner)) return true; }
                return false;
            },
            else => false,
        };
    }

    fn countsUnreached(statement: StmtId): bool {
        let cur = statement;
        while (true) {
            switch (_.c.stmts[cur]) { .Labeled lbl => cur = lbl.body, else => break }
        }
        return switch (_.c.stmts[cur]) { .UnreachedDecl => true, else => false };
    }
}

pub fn markNodesBelow(c: DeadCodeCtx, move roots: TreeNodeList): MarkedNodes {
    let marked = MarkedNodes{
        exprs: PositionSet.init(c.expr_count),
        stmts: PositionSet.init(c.stmts.len),
        functions: PositionSet.init(c.fn_bodies.len),
    };
    let stack = move roots;
    while (node := stack.pop()) {
        const is_new = switch (node) {
            .Expr e => tryInsert(&marked.exprs, e),
            .Stmt s => tryInsert(&marked.stmts, s),
            .Function f => tryInsert(&marked.functions, f),
            .Class _, .Pattern _ => true,
        };
        if (is_new) c.push_children(c.ctx, node, &stack);
    }
    return marked;
}

fn tryInsert(set: *PositionSet, pos: usize): bool {
    if (set.contains(pos)) return false;
    set.insert(pos);
    return true;
}
