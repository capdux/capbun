// Source: bun-v1.5.0 src/sema/import_sites/macro_calls.rs | Eco: standalone

pub type Atom = u32;
pub type SymbolId = u32;
pub type ExprId = u32;
pub type StmtId = u32;
pub type ImportId = u32;
pub type PropId = u32;
pub type VarDeclId = u32;
pub type PatId = u32;

pub const ID_NONE: u32 = 0xFFFF_FFFF;

pub enum BinOp: u8 { And = 0, Or = 1, Nullish = 2, Other = 3 }
pub struct Branches { yes: ExprId = ID_NONE, no: ExprId = ID_NONE }
pub struct CondData { test_expr: ExprId = ID_NONE, branches: u32 = 0 }
pub struct BinaryData { op: BinOp = .Other, left: ExprId = ID_NONE, right: ExprId = ID_NONE }
pub struct IfData { test_expr: ExprId = ID_NONE, yes: StmtId = ID_NONE, no: StmtId = ID_NONE }
pub struct MacroCallee { symbol: SymbolId, member: Atom? = null }
pub union(enum) MemberKey { Name: Atom, PrivateName: Atom, Computed: ExprId }
pub struct MemberAccess { object: ExprId, key: MemberKey }
pub type MemberAccessOpt = MemberAccess?;
pub union(enum) ExprKind { Ident: Atom, Call: ExprId, TaggedTemplate: ExprId, Cond: CondData, Binary: BinaryData, Other: void }
pub type ExprKindOpt = ExprKind?;
pub union(enum) StmtKind { If: IfData, Other: void }
pub union(enum) Binding { Symbol: SymbolId, Arguments: u32, CommonJs: u32, Free: void }
pub union(enum) Decl { ImportNamespace: u32, Var: PatId, Other: void }
pub union(enum) Parent { None: void, Expr: ExprId, Prop: PropId, PropKey: PropId, MethodKey: PropId, Stmt: StmtId, VarInit: VarDeclId, Other: void }
pub union(enum) TreeNode { Expr: ExprId, Stmt: StmtId }

pub struct PositionSet {
    bits: []u8,
    fn contains(idx: usize): bool { const b = idx >> 3; return b < _.bits.len && (_.bits[b] & (@as(u8, 1) << @as(u3, @truncate(idx & 7)))) != 0; }
    fn insert(*_, idx: usize) { const b = idx >> 3; if (b < _.bits.len) _.bits[b] |= (@as(u8, 1) << @as(u3, @truncate(idx & 7))); }
}

pub const ExprKindFn = *const fn (*!?, ExprId) ExprKindOpt;
pub const StmtKindFn = *const fn (*!?, StmtId) StmtKind;
pub const U32MapFn = *const fn (*!?, u32) u32;
pub const MemberKeyFn = *const fn (*!?, ExprId) MemberAccessOpt;
pub const BranchesFn = *const fn (*!?, u32) Branches;
pub const BoolU32Fn = *const fn (*!?, u32) bool;
pub const ImportSymsFn = *const fn (*!?, ImportId) []const SymbolId;
pub const BindingFn = *const fn (*!?, ExprId) Binding;
pub const ParentFn = *const fn (*!?, ExprId) Parent;
pub const SymbolDeclsFn = *const fn (*!?, SymbolId) []const Decl;
pub const DeclSymFn = *const fn (*!?, Decl) SymbolId;
pub const MarkBelowFn = *const fn (*!?, []const TreeNode) PositionSet;

pub struct HirView {
    ctx: *!? = null, imports_len: usize = 0, exprs_len: usize = 0,
    is_macro_import: BoolU32Fn, is_import_type_only: BoolU32Fn, value_import_symbols: ImportSymsFn,
    expr_kind: ExprKindFn, stmt_kind: StmtKindFn, skip_type_assertions: U32MapFn,
    member_key: MemberKeyFn, branches: BranchesFn, var_pat: U32MapFn,
}
pub struct BoundView {
    ctx: *!? = null, parent_of_expr: ParentFn, binding: BindingFn, is_evaluated_ident: BoolU32Fn,
    symbol_decls: SymbolDeclsFn, declared_symbol: DeclSymFn, prop_owner: []const ExprId = [],
}
pub struct DecisionsView { ctx: *!? = null, is_dead_expr: BoolU32Fn }

fn sort_u32_unstable(items: []u32) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j = i;
        while (j > 0 && items[j - 1] > key) : (j -= 1) items[j] = items[j - 1];
        items[j] = key;
    }
}

fn binary_search_u32(slice: []const u32, needle: u32): bool {
    let lo: usize = 0; let hi: usize = slice.len;
    while (lo < hi) {
        const mid = lo + ((hi - lo) >> 1);
        if (slice[mid] == needle) return true;
        if (slice[mid] < needle) lo = mid + 1 else hi = mid;
    }
    return false;
}

pub fn macro_import_symbols(hir: HirView, out: []SymbolId): usize {
    let count: usize = 0;
    let idx: usize = 0;
    while (idx < hir.imports_len) : (idx += 1) {
        const imp = u32(idx);
        if (hir.is_macro_import(hir.ctx, imp) && !hir.is_import_type_only(hir.ctx, imp)) {
            for (sym of hir.value_import_symbols(hir.ctx, imp)) {
                if (count < out.len) { out[count] = sym; count += 1; }
            }
        }
    }
    sort_u32_unstable(out[0..count]);
    return count;
}

pub fn macro_callee(hir: HirView, bound: BoundView, macro_symbols: []const SymbolId, call: ExprId): MacroCallee? {
    if (macro_symbols.len == 0) return null;
    let callee_raw: ExprId = ID_NONE;
    if (kind := hir.expr_kind(hir.ctx, call)) {
        switch (kind) { .Call c => callee_raw = c, .TaggedTemplate c => callee_raw = c, else => return null }
    } else return null;
    const callee = hir.skip_type_assertions(hir.ctx, callee_raw);
    if (sym := find_macro_symbol(hir, bound, macro_symbols, callee)) {
        return if (!is_namespace_import(bound, sym)) MacroCallee{ symbol: sym, member: null } else null;
    }
    if (access := hir.member_key(hir.ctx, callee)) {
        switch (access.key) {
            .Name member => {
                const obj = hir.skip_type_assertions(hir.ctx, access.object);
                if (sym := find_macro_symbol(hir, bound, macro_symbols, obj)) {
                    if (is_namespace_import(bound, sym)) return MacroCallee{ symbol: sym, member: member };
                }
                return null;
            },
            .PrivateName, .Computed => return null,
        }
    }
    return null;
}

fn is_macro_call(hir: HirView, bound: BoundView, macro_symbols: []const SymbolId, call: ExprId): bool { return macro_callee(hir, bound, macro_symbols, call) != null; }

fn find_macro_symbol(hir: HirView, bound: BoundView, macro_symbols: []const SymbolId, e: ExprId): SymbolId? {
    if (kind := hir.expr_kind(hir.ctx, e)) { switch (kind) { .Ident => {}, else => return null } } else return null;
    switch (bound.binding(bound.ctx, e)) {
        .Symbol sym => return if (binary_search_u32(macro_symbols, sym)) sym else null,
        .Arguments, .CommonJs, .Free => return null,
    }
}

fn is_namespace_import(bound: BoundView, symbol: SymbolId): bool {
    for (decl of bound.symbol_decls(bound.ctx, symbol)) { switch (decl) { .ImportNamespace => return true, else => {} } }
    return false;
}

pub struct PendingResultFlow {
    hir: HirView, bound: BoundView,
    dependent_exprs: PositionSet, dependent_variables: PositionSet,
    guarded_nodes: []TreeNode, guarded_len: usize = 0,

    fn push_guarded(*_, node: TreeNode) {
        if (_.guarded_len < _.guarded_nodes.len) { _.guarded_nodes[_.guarded_len] = node; _.guarded_len += 1; }
    }

    fn reads_dependent_variable(e: ExprId): bool {
        if (!_.bound.is_evaluated_ident(_.bound.ctx, e)) return false;
        switch (_.bound.binding(_.bound.ctx, e)) { .Symbol sym => return _.dependent_variables.contains(sym), else => return false }
    }

    fn add_dependent_expr(*_, start_expr: ExprId) {
        let e = start_expr;
        while (!_.dependent_exprs.contains(e)) {
            _.dependent_exprs.insert(e);
            let enclosing: ExprId = ID_NONE;
            switch (_.bound.parent_of_expr(_.bound.ctx, e)) {
                .Expr enc => enclosing = enc,
                .Prop p => enclosing = _.bound.prop_owner[p],
                .PropKey p => enclosing = _.bound.prop_owner[p],
                .MethodKey p => enclosing = _.bound.prop_owner[p],
                .Stmt stmt => { _.add_guarded_statements(stmt, e); return; },
                .VarInit decl => { _.add_dependent_variable(decl); return; },
                else => { return; },
            }
            if (enclosing == ID_NONE) return;
            _.add_guarded_operands(enclosing, e);
            e = enclosing;
        }
    }

    fn add_guarded_operands(*_, parent: ExprId, condition: ExprId) {
        if (kind := _.hir.expr_kind(_.hir.ctx, parent)) {
            switch (kind) {
                .Cond c => {
                    if (c.test_expr == condition) {
                        const br = _.hir.branches(_.hir.ctx, c.branches);
                        _.push_guarded(TreeNode{ Expr: br.yes });
                        _.push_guarded(TreeNode{ Expr: br.no });
                    }
                },
                .Binary b => {
                    if (b.left == condition && (b.op == .And || b.op == .Or || b.op == .Nullish)) _.push_guarded(TreeNode{ Expr: b.right });
                },
                else => {},
            }
        }
    }

    fn add_guarded_statements(*_, parent: StmtId, condition: ExprId) {
        switch (_.hir.stmt_kind(_.hir.ctx, parent)) {
            .If data => {
                if (data.test_expr == condition) {
                    if (data.yes != ID_NONE) _.push_guarded(TreeNode{ Stmt: data.yes });
                    if (data.no != ID_NONE) _.push_guarded(TreeNode{ Stmt: data.no });
                }
            },
            .Other => {},
        }
    }

    fn add_dependent_variable(*_, declaration: VarDeclId) {
        const name = _.hir.var_pat(_.hir.ctx, declaration);
        if (name == ID_NONE) return;
        const sym = _.bound.declared_symbol(_.bound.ctx, Decl{ Var: name });
        if (sym != ID_NONE) _.dependent_variables.insert(sym);
    }
}

pub fn find_pending_macro_calls(
    hir: HirView, bound: BoundView, decisions: DecisionsView,
    host_value_exprs: []const ExprId, macro_symbols: []const SymbolId,
    flow: *PendingResultFlow, mark_below: MarkBelowFn, mark_ctx: *!?, pending_out: []ExprId,
): usize {
    if (macro_symbols.len == 0) return 0;
    let pending_len: usize = 0;
    let idx: usize = 0;
    while (idx < hir.exprs_len) : (idx += 1) {
        const e = u32(idx);
        switch (bound.parent_of_expr(bound.ctx, e)) { .None => continue, else => {} }
        if (decisions.is_dead_expr(decisions.ctx, e)) continue;
        if (is_macro_call(hir, bound, macro_symbols, e)) {
            if (!binary_search_u32(host_value_exprs, e)) {
                if (pending_len < pending_out.len) { pending_out[pending_len] = e; pending_len += 1; }
                flow.add_dependent_expr(e);
            }
        } else if (flow.reads_dependent_variable(e)) flow.add_dependent_expr(e);
    }
    if (pending_len == 0) return 0;
    const guarded = mark_below(mark_ctx, flow.guarded_nodes[0..flow.guarded_len]);
    let kept: usize = 1;
    while (kept < pending_len && !guarded.contains(pending_out[kept])) : (kept += 1) {}
    return kept;
}
