// Source: bun-v1.5.0 src/sema/import_sites/wrapper_variables.rs | Eco: standalone
//! Detects redeclared CommonJS wrapper variables (`require`, `module`) and whether user code reads the wrapper parameter.

pub type ExprId = u32;
pub type StmtId = u32;
pub type PatId = u32;
pub type VarDeclId = u32;
pub type SymbolId = u32;

pub enum CommonJsVariable: u8 {
    Require,
    Module,
}

pub struct RedeclaredVar {
    symbol: SymbolId,
    variable: CommonJsVariable,
}

pub enum EsmSyntax: u8 {
    None,
    Static,
    Dynamic,
}

pub enum DeclKind: u8 {
    Var,
    Other,
}

pub struct Decl {
    kind: DeclKind = .Other,
    pat: PatId = 0,
}

pub enum PatParentKind: u8 {
    Var,
    Other,
}

pub struct PatParent {
    kind: PatParentKind = .Other,
    decl_id: VarDeclId = 0,
}

pub enum StmtParentKind: u8 {
    File,
    Stmt,
    Other,
}

pub struct StmtParent {
    kind: StmtParentKind = .Other,
    stmt_id: StmtId = 0,
}

pub enum TreeNodeTag: u8 {
    Stmt,
    Expr,
    Pattern,
}

pub struct TreeNode {
    tag: TreeNodeTag,
    id: u32,
}

pub struct TreeNodeStack {
    ptr: ([*]TreeNode!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    fn push(*_, node: TreeNode) {
        if (_.len_val == _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 16 else _.cap_val * 2;
            unsafe {
                if (p := _.ptr) {
                    const mem = std.heap.c_allocator.realloc(p[0.._.cap_val], new_cap) catch @panic("OOM");
                    _.ptr = mem.ptr;
                    _.cap_val = mem.len;
                } else {
                    const mem = std.heap.c_allocator.alloc(TreeNode, new_cap) catch @panic("OOM");
                    _.ptr = mem.ptr;
                    _.cap_val = mem.len;
                }
            }
        }
        unsafe {
            if (_.ptr != null) {
                let p = _.ptr.?;
                p[_.len_val] = node;
            }
        }
        _.len_val += 1;
    }

    fn pop(*_): TreeNode? {
        if (_.len_val == 0) return null;
        _.len_val -= 1;
        if (p := _.ptr) return unsafe { p[_.len_val] };
        return null;
    }

    ~init() {
        if (p := _.ptr) {
            unsafe {
                std.heap.c_allocator.free(p[0.._.cap_val]);
            }
            _.ptr = null;
            _.len_val = 0;
            _.cap_val = 0;
        }
    }
}

pub struct CountResult {
    mentions: usize = 0,
    declared: usize = 0,
}

pub type OptSymbolId = SymbolId?;
pub type OptStmtSlice = ([]const StmtId)?;
pub const IsIdentFn = *const fn (*!?, ExprId) bool;
pub const BindingSymbolFn = *const fn (*!?, ExprId) OptSymbolId;
pub const CacheLookupFn = *const fn (*!?, CommonJsVariable) OptSymbolId;
pub const CacheStoreFn = *const fn (*!?, CommonJsVariable, OptSymbolId) OptSymbolId;
pub const SymbolDeclsFn = *const fn (*!?, SymbolId) []const Decl;
pub const PatPosFn = *const fn (*!?, PatId) u32;
pub const PatParentFn = *const fn (*!?, PatId) PatParent;
pub const VarHasInitFn = *const fn (*!?, VarDeclId) bool;
pub const VarStmtFn = *const fn (*!?, VarDeclId) StmtId;
pub const ParentOfStmtFn = *const fn (*!?, StmtId) StmtParent;
pub const BlockStmtsFn = *const fn (*!?, StmtId) OptStmtSlice;
pub const IsFnStmtFn = *const fn (*!?, StmtId) bool;
pub const PushChildrenFn = *const fn (*!?, TreeNode, *TreeNodeStack);

pub struct WrapperView {
    ctx: *!? = null,
    redeclared: []const RedeclaredVar = [],
    file_uses_arguments: bool = false,
    has_eval_scopes: bool = false,
    has_with_scope: bool = false,
    esm_syntax: EsmSyntax = .None,
    expr_count: usize = 0,
    body_stmts: []const StmtId = [],
    is_ident: IsIdentFn,
    binding_symbol: BindingSymbolFn,
    cache_lookup: CacheLookupFn? = null,
    cache_store: CacheStoreFn? = null,
    symbol_decls: SymbolDeclsFn,
    pat_pos: PatPosFn,
    pat_parent: PatParentFn,
    var_has_init: VarHasInitFn,
    var_stmt: VarStmtFn,
    parent_of_stmt: ParentOfStmtFn,
    block_stmts: BlockStmtsFn,
    is_fn_stmt: IsFnStmtFn,
    push_children: PushChildrenFn,
}

fn declsContainVar(decls: []const Decl, pat: PatId): bool {
    for (d of decls) {
        if (d.kind == .Var && d.pat == pat) return true;
    }
    return false;
}

fn namesVariable(view: WrapperView, variable: SymbolId, e: ExprId): bool {
    if (!view.is_ident(view.ctx, e)) return false;
    if (sym := view.binding_symbol(view.ctx, e)) {
        return sym == variable;
    }
    return false;
}

fn countBelow(view: WrapperView, variable: SymbolId, decls: []const Decl, stmts: []const StmtId): CountResult {
    let stack = TreeNodeStack{};
    for (s of stmts) {
        stack.push(TreeNode{ tag: .Stmt, id: s });
    }
    let mentions: usize = 0;
    let declared: usize = 0;
    while (node := stack.pop()) {
        if (node.tag == .Stmt) {
            if (view.is_fn_stmt(view.ctx, node.id)) continue;
        } else if (node.tag == .Expr) {
            if (namesVariable(view, variable, node.id)) mentions += 1;
        } else {
            if (declsContainVar(decls, node.id)) declared += 1;
        }
        view.push_children(view.ctx, node, *stack);
    }
    return CountResult{ mentions: mentions, declared: declared };
}

fn resolveOwnWrapperVar(view: WrapperView, variable: CommonJsVariable): SymbolId? {
    if (lookup := view.cache_lookup) {
        if (cached := lookup(view.ctx, variable)) return cached;
    }
    const found = findFilledByWrapper(view, variable);
    if (store := view.cache_store) {
        return store(view.ctx, variable, found);
    }
    return found;
}

pub fn namesRedeclaredRequire(view: WrapperView, e: ExprId): bool {
    if (view.redeclared.len == 0 || !view.is_ident(view.ctx, e)) return false;
    if (sym := resolveOwnWrapperVar(view, .Require)) {
        if (b := view.binding_symbol(view.ctx, e)) return b == sym;
    }
    return false;
}

pub fn namesRedeclaredModule(view: WrapperView, e: ExprId): bool {
    if (view.redeclared.len == 0 || !view.is_ident(view.ctx, e)) return false;
    if (sym := resolveOwnWrapperVar(view, .Module)) {
        if (b := view.binding_symbol(view.ctx, e)) return b == sym;
    }
    return false;
}

pub fn redeclaresModule(redeclared: []const RedeclaredVar): bool {
    for (it of redeclared) {
        if (it.variable == .Module) return true;
    }
    return false;
}

fn findFilledByWrapper(view: WrapperView, variable: CommonJsVariable): SymbolId? {
    for (it of view.redeclared) {
        if (it.variable == variable) {
            if (view.esm_syntax == .None && readsWhatWrapperHandsIn(view, it.symbol)) {
                return it.symbol;
            }
            return null;
        }
    }
    return null;
}

pub fn readsWhatWrapperHandsIn(view: WrapperView, variable: SymbolId): bool {
    if (view.file_uses_arguments || view.has_eval_scopes || view.has_with_scope) {
        return true;
    }
    const declarators = view.symbol_decls(view.ctx, variable);
    let first_pat: PatId? = null;
    let first_pos: u32 = 0xFFFF_FFFF;
    for (d of declarators) {
        if (d.kind == .Var) {
            const p = view.pat_pos(view.ctx, d.pat);
            if (first_pat == null || p < first_pos) {
                first_pat = d.pat;
                first_pos = p;
            }
        }
    }
    const first = first_pat ?? return true;
    const pp = view.pat_parent(view.ctx, first);
    if (pp.kind != .Var) return true;
    if (!view.var_has_init(view.ctx, pp.decl_id)) return true;

    const statement = view.var_stmt(view.ctx, pp.decl_id);
    const parent = view.parent_of_stmt(view.ctx, statement);
    let list: []const StmtId = [];
    if (parent.kind == .File) {
        list = view.body_stmts;
    } else if (parent.kind == .Stmt) {
        if (blk := view.block_stmts(view.ctx, parent.stmt_id)) {
            list = blk;
        } else {
            return true;
        }
    } else {
        return true;
    }

    let stmt_idx: usize = list.len;
    let idx: usize = 0;
    while (idx < list.len) : (idx += 1) {
        if (list[idx] == statement) {
            stmt_idx = idx;
            break;
        }
    }
    const behind = if (stmt_idx + 1 <= list.len) list[(stmt_idx + 1)..list.len] else list[list.len..list.len];
    const behind_res = countBelow(view, variable, declarators, behind);
    let single_stmt: [1]StmtId = [statement];
    const self_res = countBelow(view, variable, declarators, single_stmt[0..1]);

    let all_mentions: usize = 0;
    let ei: usize = 0;
    while (ei < view.expr_count) : (ei += 1) {
        if (namesVariable(view, variable, u32(ei))) all_mentions += 1;
    }
    return self_res.mentions != 0
        || self_res.declared != 1
        || all_mentions != behind_res.mentions
        || declarators.len != behind_res.declared + 1;
}

pub fn redeclaresWhatWrapperHandsIn(view: WrapperView): bool {
    for (it of view.redeclared) {
        if (readsWhatWrapperHandsIn(view, it.symbol)) return true;
    }
    return false;
}
