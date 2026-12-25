// Source: bun-v1.5.0 src/sema/fold/children.rs | Eco: standalone
//! Iterative child traversal for HIR expressions, statements, functions, classes, and patterns.

pub type ExprId = u32;
pub type StmtId = u32;
pub type FnId = u32;
pub type ClassId = u32;
pub type PatId = u32;
pub type PropId = u32;
pub type ModifierId = u32;
pub type CallId = u32;
pub type JsxId = u32;
pub type BranchId = u32;
pub type EnumId = u32;
pub type ModuleId = u32;
pub type ParamId = u32;
pub type ImportEqualsId = u32;
pub const NONE_ID: u32 = 0;

fn isSomeId(id: u32): bool { return id != NONE_ID; }

pub struct IdSpan { first: u32 = 0, len: u32 = 0 }
pub struct Branches { yes: ExprId, no: ExprId }

pub union(enum) TreeNode { Expr: ExprId, Stmt: StmtId, Function: FnId, Class: ClassId, Pattern: PatId }
pub union(enum) PropKey { None, Name: u32, Private: u32, Computed: ExprId }
pub union(enum) ModifierKind { Decorator: ExprId, Keyword: u8 }
pub union(enum) FnBody { None, Block: IdSpan, Expr: ExprId }
pub union(enum) PatKind { Leaf, Object: IdSpan, Array: IdSpan }

pub struct NodeStack {
    ptr: ([*]TreeNode)? = null, len: usize = 0, cap: usize = 0,

    fn push(*_, item: TreeNode) {
        if (_.len == _.cap) {
            const next_cap: usize = if (_.cap == 0) 16 else _.cap * 2;
            const buf = unsafe { std.heap.page_allocator.alloc(TreeNode, next_cap) catch unreachable };
            if (_.len > 0) {
                if (old := _.ptr) {
                    unsafe { @memcpy(buf[0.._.len], old[0.._.len]); std.heap.page_allocator.free(old[0.._.cap]); }
                }
            }
            _.ptr = buf.ptr; _.cap = next_cap;
        }
        if (_.ptr != null) {
            let p = _.ptr.?;
            unsafe { p[_.len] = item; }
            _.len += 1;
        }
    }

    fn asSlice(): []const TreeNode {
        if (_.len == 0) return [];
        if (p := _.ptr) return unsafe { p[0.._.len] };
        return [];
    }

    ~init() {
        if (_.cap > 0) { if (p := _.ptr) { unsafe { std.heap.page_allocator.free(p[0.._.cap]); } } }
        _.ptr = null; _.len = 0; _.cap = 0;
    }
}

pub struct PairExpr { first: ExprId, second: ExprId }
pub struct CondExpr { test: ExprId, branches: BranchId }
pub struct IfStmt { test: ExprId, yes: StmtId, no: StmtId }
pub struct ForStmt { init: StmtId, test: ExprId, update: ExprId, body: StmtId }
pub struct ForIterStmt { left: StmtId, expr: ExprId, body: StmtId }
pub struct WhileStmt { expr: ExprId, body: StmtId }
pub struct SwitchStmt { expr: ExprId, cases: IdSpan }
pub struct TryStmt { block: StmtId, param: ParamId, handler: StmtId, finalizer: StmtId }

pub union(enum) ExprKind {
    Leaf, List: IdSpan, TaggedTemplate: CallId, Call: CallId, Object: IdSpan,
    Fn: FnId, Class: ClassId, Pair: PairExpr, Cond: CondExpr, Single: ExprId, Jsx: JsxId,
}

pub union(enum) StmtKind {
    Leaf, SingleExpr: ExprId, Var: IdSpan, Fn: FnId, Class: ClassId, Enum: EnumId,
    Module: ModuleId, If: IfStmt, For: ForStmt, ForIter: ForIterStmt, While: WhileStmt,
    DoWhile: WhileStmt, Block: IdSpan, Switch: SwitchStmt, Try: TryStmt,
    Labeled: StmtId, ImportEquals: ImportEqualsId,
}

pub struct PropNode { key: PropKey, value: ExprId }
pub struct CallNode { callee: ExprId, template: ExprId, args: IdSpan }
pub struct JsxNode { tag: ExprId, attrs: IdSpan, children: IdSpan, close_tag: ExprId }
pub struct VarDeclNode { pat: PatId, init: ExprId }
pub struct EnumNode { members: IdSpan }
pub struct EnumMemberNode { computed_name: ExprId, init: ExprId }
pub struct SwitchCaseNode { test: ExprId, body: IdSpan }
pub struct ParamNode { modifiers: IdSpan, pat: PatId, default_expr: ExprId }
pub struct FnNode { params: IdSpan, body: FnBody }
pub struct ClassMemberNode { modifiers: IdSpan, key: PropKey, init: ExprId, func: FnId }
pub struct ClassNode { modifiers: IdSpan, extends_expr: ExprId, other_extends: IdSpan, members: IdSpan }
pub struct PatPropNode { key: PropKey, value: PatId, default_expr: ExprId }
pub struct PatElemNode { pat: PatId, default_expr: ExprId }

pub struct HirFile {
    exprs: []const ExprKind = [], stmts: []const StmtKind = [], pats: []const PatKind = [],
    props: []const PropNode = [], modifiers: []const ModifierKind = [], calls: []const CallNode = [],
    branches_list: []const Branches = [], jsxs: []const JsxNode = [], decls: []const VarDeclNode = [],
    enums: []const EnumNode = [], enum_members: []const EnumMemberNode = [], modules: []const IdSpan = [],
    cases: []const SwitchCaseNode = [], params: []const ParamNode = [], fns: []const FnNode = [],
    classes: []const ClassNode = [], class_members: []const ClassMemberNode = [],
    pat_props: []const PatPropNode = [], pat_elems: []const PatElemNode = [],
    import_equals: []const ExprId = [], id_pool: []const u32 = [],

    fn ids(span: IdSpan): []const u32 {
        const start = usize(span.first);
        return _.id_pool[start .. start + usize(span.len)];
    }
}

pub fn pushChildren(hir: *const HirFile, node: TreeNode, stack: *NodeStack) {
    switch (node) {
        .Expr e => pushExprChildren(hir, e, stack),
        .Stmt stmt => pushStmtChildren(hir, stmt, stack),
        .Function function => pushFunctionChildren(hir, function, stack),
        .Class cls => pushClassChildren(hir, cls, stack),
        .Pattern pattern => pushPatternChildren(hir, pattern, stack),
    }
}

fn pushExpr(e: ExprId, stack: *NodeStack) { if (isSomeId(e)) stack.push(TreeNode{ Expr: e }); }
fn pushExprSlice(exprs: []const ExprId, stack: *NodeStack) { for (e of exprs) pushExpr(e, stack); }
fn pushStmt(stmt: StmtId, stack: *NodeStack) { if (isSomeId(stmt)) stack.push(TreeNode{ Stmt: stmt }); }
fn pushStmtSlice(stmts: []const StmtId, stack: *NodeStack) { for (stmt of stmts) pushStmt(stmt, stack); }
fn pushPattern(pattern: PatId, stack: *NodeStack) { if (isSomeId(pattern)) stack.push(TreeNode{ Pattern: pattern }); }

fn pushComputedKey(key: PropKey, stack: *NodeStack) {
    switch (key) { .Computed e => pushExpr(e, stack), .None, .Name, .Private => {} }
}

fn pushProps(hir: *const HirFile, props: IdSpan, stack: *NodeStack) {
    let i: u32 = 0;
    while (i < props.len) : (i += 1) {
        const prop = hir.props[props.first + i];
        pushComputedKey(prop.key, stack); pushExpr(prop.value, stack);
    }
}

fn pushDecorators(hir: *const HirFile, modifiers: IdSpan, stack: *NodeStack) {
    let i: u32 = 0;
    while (i < modifiers.len) : (i += 1) {
        switch (hir.modifiers[modifiers.first + i]) { .Decorator e => pushExpr(e, stack), .Keyword => {} }
    }
}

fn pushExprChildren(hir: *const HirFile, e: ExprId, stack: *NodeStack) {
    switch (hir.exprs[e]) {
        .Leaf => {},
        .List list => pushExprSlice(hir.ids(list), stack),
        .TaggedTemplate call => {
            const c = hir.calls[call];
            pushExpr(c.callee, stack); pushExpr(c.template, stack); pushExprSlice(hir.ids(c.args), stack);
        },
        .Call call => {
            const c = hir.calls[call];
            pushExpr(c.callee, stack); pushExprSlice(hir.ids(c.args), stack);
        },
        .Object props => pushProps(hir, props, stack),
        .Fn function => stack.push(TreeNode{ Function: function }),
        .Class cls => stack.push(TreeNode{ Class: cls }),
        .Pair p => { pushExpr(p.first, stack); pushExpr(p.second, stack); },
        .Cond c => {
            const b = hir.branches_list[c.branches];
            pushExpr(c.test, stack); pushExpr(b.yes, stack); pushExpr(b.no, stack);
        },
        .Single expr => pushExpr(expr, stack),
        .Jsx jsx_id => {
            const jsx = hir.jsxs[jsx_id];
            pushExpr(jsx.tag, stack); pushProps(hir, jsx.attrs, stack);
            pushExprSlice(hir.ids(jsx.children), stack); pushExpr(jsx.close_tag, stack);
        },
    }
}

fn pushStmtChildren(hir: *const HirFile, stmt: StmtId, stack: *NodeStack) {
    switch (hir.stmts[stmt]) {
        .Leaf => {},
        .SingleExpr e => pushExpr(e, stack),
        .Var declarations => {
            let i: u32 = 0;
            while (i < declarations.len) : (i += 1) {
                const decl = hir.decls[declarations.first + i];
                pushPattern(decl.pat, stack); pushExpr(decl.init, stack);
            }
        },
        .Fn function => stack.push(TreeNode{ Function: function }),
        .Class cls => stack.push(TreeNode{ Class: cls }),
        .Enum en => {
            const members = hir.enums[en].members;
            let i: u32 = 0;
            while (i < members.len) : (i += 1) {
                const m = hir.enum_members[members.first + i];
                pushExpr(m.computed_name, stack); pushExpr(m.init, stack);
            }
        },
        .Module mod => pushStmtSlice(hir.ids(hir.modules[mod]), stack),
        .If s => { pushExpr(s.test, stack); pushStmt(s.yes, stack); pushStmt(s.no, stack); },
        .For s => { pushStmt(s.init, stack); pushExpr(s.test, stack); pushExpr(s.update, stack); pushStmt(s.body, stack); },
        .ForIter s => { pushStmt(s.left, stack); pushExpr(s.expr, stack); pushStmt(s.body, stack); },
        .While s => { pushExpr(s.expr, stack); pushStmt(s.body, stack); },
        .DoWhile s => { pushStmt(s.body, stack); pushExpr(s.expr, stack); },
        .Block statements => pushStmtSlice(hir.ids(statements), stack),
        .Switch s => {
            pushExpr(s.expr, stack);
            let i: u32 = 0;
            while (i < s.cases.len) : (i += 1) {
                const cs = hir.cases[s.cases.first + i];
                pushExpr(cs.test, stack); pushStmtSlice(hir.ids(cs.body), stack);
            }
        },
        .Try s => {
            pushStmt(s.block, stack);
            if (isSomeId(s.param)) pushPattern(hir.params[s.param].pat, stack);
            pushStmt(s.handler, stack); pushStmt(s.finalizer, stack);
        },
        .Labeled body => pushStmt(body, stack),
        .ImportEquals imp => pushExpr(hir.import_equals[imp], stack),
    }
}

pub fn pushParameterDecorators(hir: *const HirFile, function: FnId, stack: *NodeStack) {
    const params = hir.fns[function].params;
    let i: u32 = 0;
    while (i < params.len) : (i += 1) pushDecorators(hir, hir.params[params.first + i].modifiers, stack);
}

fn pushFunctionChildren(hir: *const HirFile, function: FnId, stack: *NodeStack) {
    const f = hir.fns[function];
    let i: u32 = 0;
    while (i < f.params.len) : (i += 1) {
        const p = hir.params[f.params.first + i];
        pushDecorators(hir, p.modifiers, stack); pushPattern(p.pat, stack); pushExpr(p.default_expr, stack);
    }
    switch (f.body) {
        .None => {},
        .Block statements => pushStmtSlice(hir.ids(statements), stack),
        .Expr e => pushExpr(e, stack),
    }
}

fn pushClassChildren(hir: *const HirFile, cls: ClassId, stack: *NodeStack) {
    const c = hir.classes[cls];
    pushDecorators(hir, c.modifiers, stack);
    pushExpr(c.extends_expr, stack); pushExprSlice(hir.ids(c.other_extends), stack);
    let i: u32 = 0;
    while (i < c.members.len) : (i += 1) {
        const m = hir.class_members[c.members.first + i];
        pushDecorators(hir, m.modifiers, stack); pushComputedKey(m.key, stack); pushExpr(m.init, stack);
        if (isSomeId(m.func)) stack.push(TreeNode{ Function: m.func });
    }
}

fn pushPatternChildren(hir: *const HirFile, pattern: PatId, stack: *NodeStack) {
    switch (hir.pats[pattern]) {
        .Leaf => {},
        .Object props => {
            let i: u32 = 0;
            while (i < props.len) : (i += 1) {
                const p = hir.pat_props[props.first + i];
                pushComputedKey(p.key, stack); pushPattern(p.value, stack); pushExpr(p.default_expr, stack);
            }
        },
        .Array elements => {
            let i: u32 = 0;
            while (i < elements.len) : (i += 1) {
                const el = hir.pat_elems[elements.first + i];
                pushPattern(el.pat, stack); pushExpr(el.default_expr, stack);
            }
        },
    }
}
