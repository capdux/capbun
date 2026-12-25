// Source: bun-v1.5.0 src/sema/bind/runtime/declaration_kinds.rs | Eco: standalone
//! Classifies declaration kinds, binding creation, function positions, and parameter patterns.

pub type Atom = u32;
pub type FnId = u32;
pub type PatId = u32;
pub type ClassId = u32;
pub type EnumId = u32;
pub type ModuleId = u32;
pub type EnumMemberId = u32;
pub type ImportId = u32;
pub type ImportSpecId = u32;
pub type ImportEqualsId = u32;
pub type ExportSpecId = u32;
pub type StmtId = u32;
pub type ExprId = u32;
pub type VarDeclId = u32;
pub type ParamId = u32;
pub type ScopeId = u32;
pub type SymbolId = u32;
pub type TableId = u32;
pub type OptSymbolId = SymbolId?;

pub const NONE_ID: u32 = 0xFFFF_FFFF;
pub const FLAG_AMBIENT: u32 = 1 << 0;
pub const FLAG_TYPE_ONLY: u32 = 1 << 1;
pub const FLAG_ASYNC: u32 = 1 << 2;
pub const FLAG_GENERATOR: u32 = 1 << 3;

pub struct VecBuf<T> {
    ptr: ([*]T)? = null, len: usize = 0, cap: usize = 0,
    fn clear(*_) { _.len = 0; }
    fn push(*_, item: T) {
        if (_.len == _.cap) {
            const new_cap: usize = if (_.cap == 0) 8 else _.cap * 2;
            const mem = unsafe { std.heap.page_allocator.alloc(T, new_cap) } catch return;
            if (old := _.ptr) {
                if (_.len > 0) unsafe { std.mem.copyForwards(T, mem[0.._.len], old[0.._.len]); }
                unsafe { std.heap.page_allocator.free(old[0.._.cap]); }
            }
            _.ptr = mem.ptr; _.cap = new_cap;
        }
        if (_.ptr != null) { unsafe { _.ptr.?[_.len] = item; } _.len += 1; }
    }
    fn pop(*_): T? { if (_.len == 0) return null; _.len -= 1; return unsafe { _.ptr.?[_.len] }; }
    ~init() { if (p := _.ptr) { unsafe { std.heap.page_allocator.free(p[0.._.cap]); } _.ptr = null; _.len = 0; _.cap = 0; } }
}

pub enum DeclarationKind: u8 {
    NoBinding, Var, Parameter, TopLevelFunction, BlockFunction, ImplicitBlockFunction,
    Lexical, BlockScopedRequire, Import, SimpleCatchParameter, Enum, Namespace, ImportEquals,

    fn bindsInTableScope(): bool {
        return switch (_) {
            .NoBinding, .ImplicitBlockFunction, .BlockScopedRequire => false,
            else => true,
        };
    }
}

pub enum FunctionPosition: u8 { TopLevel, Block, ImplicitBlock }
pub enum VarKind: u8 { Var, Let, Const, Using, AwaitUsing }
pub enum FnKind: u8 { Expr, Decl, Arrow, Method, Getter, Setter, Constructor, Other }
pub enum FnBodyKind: u8 { None, Block, Expr }
pub enum NameKind: u8 { Normal, ComputedString, ComputedNumber }
pub enum PropKeyKind: u8 { Name, Computed }

pub union(enum) Decl {
    Var: PatId, Param: PatId, Require: PatId, Fn: FnId, Class: ClassId, Enum: EnumId,
    Module: ModuleId, EnumMember: EnumMemberId, Interface: u32, Alias: u32, TypeParam: u32,
    TypeLiteral: u32, UmdGlobal: u32, ImportDefault: ImportId, ImportNamespace: ImportId,
    ImportSpec: ImportSpecId, ImportEquals: ImportEqualsId, ExportSpec: ExportSpecId,
    ExportStarAs: StmtId, ExportExpr: StmtId, Other: u32,
}

pub struct Declaration {
    decl: Decl, kind: DeclarationKind,
    fn isImport(): bool { return _.kind == .Import || _.kind == .ImportEquals; }
    static fn new(hir: HirFileView, bound: BoundBuilderView, decl: Decl): Declaration {
        return Declaration{ decl: decl, kind: declarationKind(hir, bound, decl) };
    }
}

pub struct PatPropParent { outer: PatId = NONE_ID, prop: u32 = NONE_ID }
pub union(enum) PatParent { None, Var: VarDeclId, Param: ParamId, Prop: PatPropParent, Elem: PatPropParent }
pub union(enum) FnOwner { None, Stmt: StmtId, Expr: ExprId, Member: u32, Type: u32 }
pub union(enum) Parent { None, Stmt: StmtId, FnBody: FnId, File, Module: ModuleId, Other }
pub union(enum) StmtKind { ExportDefault: ExprId, ExportStar: bool, Labeled, Block, Switch, Try, Other }
pub union(enum) ExprKind { Ident: Atom, Other }
pub struct IdRange { start: u32 = 0, len: u32 = 0 }
pub union(enum) PatKind { Missing, Ident: Atom, Object: IdRange, Array: IdRange }

pub struct FnInfo { flags: u32 = 0, kind: FnKind = .Other, body: FnBodyKind = .None, params: IdRange = IdRange{} }
pub struct ParamInfo { pat: PatId = NONE_ID, default_expr: ExprId = NONE_ID }
pub struct PatPropInfo { key_kind: PropKeyKind = .Name, name_kind: NameKind = .Normal, default_expr: ExprId = NONE_ID, value: PatId = NONE_ID }
pub struct PatElemInfo { default_expr: ExprId = NONE_ID, pat: PatId = NONE_ID }
pub struct ImportInfo { type_only: bool = false }
pub struct ImportSpecInfo { type_only: bool = false, import_id: ImportId = NONE_ID }
pub struct ImportEqualsInfo { flags: u32 = 0 }
pub struct ExportSpecInfo { type_only: bool = false, export_id: u32 = NONE_ID }
pub struct ExportInfo { type_only: bool = false }
pub struct EnumInfo { flags: u32 = 0 }
pub struct VarDeclInfo { pat: PatId = NONE_ID }
pub struct ScopeInfo { kind: u8 = 0, locals: TableId = NONE_ID }
pub struct SymbolInfo { exports: TableId = NONE_ID, decls: IdRange = IdRange{} }
pub struct ScopeBoundary { is_boundary: bool = false, is_strict: bool? = null }

pub const SkipTypeAssertFn = *const fn (*const void!, ExprId) ExprId;
pub const HasSimpleParamsFn = *const fn (*const void!, FnId) bool;
pub const ScopeBoundaryFn = *const fn (*const void!, u8) ScopeBoundary;
pub const ContainerScopeFn = *const fn (*const void!, ScopeId) ScopeId;
pub const RuntimeParentScopeFn = *const fn (*const void!, ScopeId) ScopeId;
pub const FindInTableFn = *const fn (*const void!, TableId, Atom) OptSymbolId;
pub const ModifierFlagsFn = *const fn (*const void!, Decl) u32;
pub const MakesNamespaceFn = *const fn (*const void!, ModuleId) bool;
pub const ParentOfStmtFn = *const fn (*const void!, StmtId) Parent;
pub const VariableKindFn = *const fn (*const void!, VarDeclId) VarKind;

pub struct HirFileView {
    ctx: *const void!, is_js_file: bool = false,
    fns: []const FnInfo = [], params: []const ParamInfo = [], pats: []const PatKind = [],
    pat_props: []const PatPropInfo = [], pat_elems: []const PatElemInfo = [],
    stmts: []const StmtKind = [], exprs: []const ExprKind = [], enums: []const EnumInfo = [],
    imports: []const ImportInfo = [], import_specs: []const ImportSpecInfo = [],
    import_equals: []const ImportEqualsInfo = [], export_specs: []const ExportSpecInfo = [],
    exports: []const ExportInfo = [], var_decls: []const VarDeclInfo = [],
    skip_type_assertions: SkipTypeAssertFn,
    has_simple_parameter_list: HasSimpleParamsFn,
    scope_boundary_fn: ScopeBoundaryFn,
}

pub struct BoundBuilderView {
    ctx: *const void!,
    pat_symbol: []const SymbolId = [], fn_symbol: []const SymbolId = [], class_symbol: []const SymbolId = [],
    enum_symbol: []const SymbolId = [], module_symbol: []const SymbolId = [],
    import_equals_symbols: []const SymbolId = [], pat_parent: []const PatParent = [],
    param_fn: []const FnId = [], var_stmt: []const StmtId = [], stmt_scope: []const ScopeId = [],
    scopes: []const ScopeInfo = [], symbols: []const SymbolInfo = [], decl_pool: []const Decl = [],
    global_augmentations: []const SymbolId = [], enum_member_owner: []const EnumId = [],
    fn_owners: []const FnOwner = [],
    container_scope_fn: ContainerScopeFn, runtime_parent_scope_fn: RuntimeParentScopeFn,
    find_in_table_fn: FindInTableFn, modifier_flags_fn: ModifierFlagsFn,
    makes_namespace_object_fn: MakesNamespaceFn, parent_of_stmt_fn: ParentOfStmtFn,
    variable_kind_fn: VariableKindFn,
}

pub fn declarationSymbol(bound: BoundBuilderView, decl: Decl): SymbolId {
    return switch (decl) {
        .Var pat => bound.pat_symbol[pat],
        .Param pat => bound.pat_symbol[pat],
        .Require pat => bound.pat_symbol[pat],
        .Fn f => bound.fn_symbol[f],
        .Class c => bound.class_symbol[c],
        .Enum e => bound.enum_symbol[e],
        .Module m => bound.module_symbol[m],
        .ImportEquals imp => if (imp < bound.import_equals_symbols.len) bound.import_equals_symbols[imp] else NONE_ID,
        else => NONE_ID,
    };
}

fn functionCreatesBinding(hir: HirFileView, f: FnId): bool {
    const info = hir.fns[f];
    return (info.flags & FLAG_AMBIENT) == 0 && info.body != .None;
}

pub fn patternRoot(bound: BoundBuilderView, initial_pat: PatId): PatParent {
    let pat = initial_pat;
    while (true) {
        switch (bound.pat_parent[pat]) {
            .Prop p => pat = p.outer,
            .Elem p => pat = p.outer,
            else => return bound.pat_parent[pat],
        }
    }
}

fn parameterFunction(bound: BoundBuilderView, pat: PatId): FnId? {
    return switch (patternRoot(bound, pat)) {
        .Param param => if (bound.param_fn[param] != NONE_ID) bound.param_fn[param] else null,
        else => null,
    };
}

pub fn variableDeclaration(bound: BoundBuilderView, pat: PatId): VarDeclId? {
    return switch (patternRoot(bound, pat)) { .Var decl_id => decl_id, else => null };
}

pub fn patternScope(bound: BoundBuilderView, pat: PatId): ScopeId {
    const decl_id_opt = variableDeclaration(bound, pat);
    if (decl_id_opt == null) return NONE_ID;
    const stmt = bound.var_stmt[decl_id_opt.?];
    if (stmt >= bound.stmt_scope.len) return NONE_ID;
    return bound.stmt_scope[stmt];
}

pub fn isBlockLevel(bound: BoundBuilderView, scope: ScopeId): bool {
    return scope != NONE_ID && bound.container_scope_fn(bound.ctx, scope) != scope;
}

fn checkTableExportsType(hir: HirFileView, bound: BoundBuilderView, table: TableId, name: Atom, has_type: *bool, has_binding: *bool) {
    const sym_opt = bound.find_in_table_fn(bound.ctx, table, name);
    if (sym_opt == null) return;
    const info = bound.symbols[sym_opt.?];
    const start: usize = @intCast(info.decls.start);
    for (decl of bound.decl_pool[start .. start + @as(usize, @intCast(info.decls.len))]) {
        switch (decl) { .Interface, .Alias, .Module => has_type.* = true, else => {} }
        if (createsBinding(hir, bound, decl)) has_binding.* = true;
    }
}

fn exportsType(hir: HirFileView, bound: BoundBuilderView, statement: StmtId): bool {
    const value = switch (hir.stmts[statement]) { .ExportDefault v => v, else => return false };
    const unwrapped = hir.skip_type_assertions(hir.ctx, value);
    const name = switch (hir.exprs[unwrapped]) { .Ident n => n, else => return false };
    const scope = bound.stmt_scope[statement];
    if (hir.is_js_file || scope == NONE_ID) return false;
    const container = bound.container_scope_fn(bound.ctx, scope);
    const locals = bound.scopes[container].locals;
    let has_type = false;
    let has_binding = false;
    for (global_sym of bound.global_augmentations) {
        checkTableExportsType(hir, bound, bound.symbols[global_sym].exports, name, *has_type, *has_binding);
    }
    checkTableExportsType(hir, bound, locals, name, *has_type, *has_binding);
    return has_type && !has_binding;
}

pub fn createsBinding(hir: HirFileView, bound: BoundBuilderView, decl: Decl): bool {
    return switch (decl) {
        .Interface, .Alias, .TypeParam, .TypeLiteral, .UmdGlobal => false,
        .Var, .Require, .Class, .Enum => (bound.modifier_flags_fn(bound.ctx, decl) & FLAG_AMBIENT) == 0,
        .Fn f => functionCreatesBinding(hir, f),
        .Param pat => if (f := parameterFunction(bound, pat)) functionCreatesBinding(hir, f) else true,
        .Module m => bound.makes_namespace_object_fn(bound.ctx, m),
        .EnumMember m => (hir.enums[bound.enum_member_owner[m]].flags & FLAG_AMBIENT) == 0,
        .ImportDefault i => !hir.imports[i].type_only,
        .ImportNamespace i => !hir.imports[i].type_only,
        .ImportSpec s => !hir.import_specs[s].type_only && !hir.imports[hir.import_specs[s].import_id].type_only,
        .ImportEquals i => (bound.modifier_flags_fn(bound.ctx, decl) & FLAG_AMBIENT) == 0 && (hir.import_equals[i].flags & FLAG_TYPE_ONLY) == 0,
        .ExportSpec s => !hir.export_specs[s].type_only && !hir.exports[hir.export_specs[s].export_id].type_only,
        .ExportStarAs s => switch (hir.stmts[s]) { .ExportStar is_type_only => !is_type_only, else => true },
        .ExportExpr stmt => !exportsType(hir, bound, stmt),
        .Other => true,
    };
}

fn isStrictScope(hir: HirFileView, bound: BoundBuilderView, initial_scope: ScopeId): bool {
    let scope = initial_scope;
    while (scope != NONE_ID) {
        const boundary = hir.scope_boundary_fn(hir.ctx, bound.scopes[scope].kind);
        if (strict := boundary.is_strict) return strict;
        scope = bound.runtime_parent_scope_fn(bound.ctx, scope);
    }
    return false;
}

pub fn functionPosition(hir: HirFileView, bound: BoundBuilderView, f: FnId): FunctionPosition {
    return switch (bound.fn_owners[f]) { .Stmt stmt => statementPosition(hir, bound, stmt), else => .TopLevel };
}

pub fn statementPosition(hir: HirFileView, bound: BoundBuilderView, initial_stmt: StmtId): FunctionPosition {
    let stmt = initial_stmt;
    while (true) {
        switch (bound.parent_of_stmt_fn(bound.ctx, stmt)) {
            .Stmt parent => {
                if (parent == NONE_ID) return .ImplicitBlock;
                switch (hir.stmts[parent]) {
                    .Labeled => {
                        if (isStrictScope(hir, bound, bound.stmt_scope[parent])) return .ImplicitBlock;
                        stmt = parent;
                    },
                    .Block, .Switch => return .Block,
                    else => return .ImplicitBlock,
                }
            },
            .FnBody, .File, .Module => return .TopLevel,
            else => return .ImplicitBlock,
        }
    }
}

fn variableKind(hir: HirFileView, bound: BoundBuilderView, pat: PatId): DeclarationKind {
    const decl_id_opt = variableDeclaration(bound, pat);
    if (decl_id_opt == null) return .NoBinding;
    const decl_id = decl_id_opt.?;
    const stmt = bound.var_stmt[decl_id];
    if (stmt < hir.stmts.len && hir.stmts[stmt] == .Try) {
        return if (hir.var_decls[decl_id].pat == pat) .SimpleCatchParameter else .Lexical;
    }
    return switch (bound.variable_kind_fn(bound.ctx, decl_id)) {
        .Var => .Var,
        .Let, .Const, .Using, .AwaitUsing => .Lexical,
    };
}

fn requireKind(hir: HirFileView, bound: BoundBuilderView, pat: PatId): DeclarationKind {
    const kind = variableKind(hir, bound, pat);
    if (kind == .Lexical && isBlockLevel(bound, patternScope(bound, pat))) return .BlockScopedRequire;
    return kind;
}

fn functionKind(hir: HirFileView, bound: BoundBuilderView, f: FnId): DeclarationKind {
    const info = hir.fns[f];
    return switch (info.kind) {
        .Expr => .Lexical,
        .Decl => switch (functionPosition(hir, bound, f)) {
            .TopLevel => .TopLevelFunction,
            .ImplicitBlock => .ImplicitBlockFunction,
            .Block => if ((info.flags & (FLAG_ASYNC | FLAG_GENERATOR)) != 0) .Lexical else .BlockFunction,
        },
        else => .NoBinding,
    };
}

pub fn declarationKind(hir: HirFileView, bound: BoundBuilderView, decl: Decl): DeclarationKind {
    if (!createsBinding(hir, bound, decl)) return .NoBinding;
    return switch (decl) {
        .Var pat => variableKind(hir, bound, pat),
        .Require pat => requireKind(hir, bound, pat),
        .Param => .Parameter,
        .Fn f => functionKind(hir, bound, f),
        .Class => .Lexical,
        .ImportDefault, .ImportNamespace, .ImportSpec => .Import,
        .Enum => .Enum,
        .Module => .Namespace,
        .ImportEquals => .ImportEquals,
        else => .NoBinding,
    };
}

pub fn hasParameterExpressions(hir: HirFileView, func: FnInfo, pending: *VecBuf<PatId>): bool {
    pending.clear();
    let p_idx = func.params.start;
    const p_end = func.params.start + func.params.len;
    while (p_idx < p_end) : (p_idx += 1) {
        const param = hir.params[p_idx];
        if (param.default_expr != NONE_ID) return true;
        pending.push(param.pat);
    }
    while (pat := pending.pop()) {
        switch (hir.pats[pat]) {
            .Missing, .Ident => {},
            .Object props => {
                let i = props.start;
                const end = props.start + props.len;
                while (i < end) : (i += 1) {
                    const prop = hir.pat_props[i];
                    const is_computed = prop.key_kind == .Computed || prop.name_kind == .ComputedString || prop.name_kind == .ComputedNumber;
                    if (prop.default_expr != NONE_ID || is_computed) return true;
                    pending.push(prop.value);
                }
            },
            .Array elems => {
                let i = elems.start;
                const end = elems.start + elems.len;
                while (i < end) : (i += 1) {
                    const elem = hir.pat_elems[i];
                    if (elem.default_expr != NONE_ID) return true;
                    pending.push(elem.pat);
                }
            },
        }
    }
    return false;
}

pub const VisitNameFn = *const fn (*!?, PatId, Atom) void;

pub fn forEachName(hir: HirFileView, pattern: PatId, visit_ctx: *!?, visit: VisitNameFn) {
    let pending = VecBuf<PatId>{};
    pending.push(pattern);
    while (pat := pending.pop()) {
        switch (hir.pats[pat]) {
            .Missing => {},
            .Ident name => visit(visit_ctx, pat, name),
            .Object props => {
                let rem = props.len;
                while (rem > 0) { rem -= 1; pending.push(hir.pat_props[props.start + rem].value); }
            },
            .Array elems => {
                let rem = elems.len;
                while (rem > 0) { rem -= 1; pending.push(hir.pat_elems[elems.start + rem].pat); }
            },
        }
    }
}

pub fn needsUniqueParameters(hir: HirFileView, function: FnId): bool {
    const is_non_plain = switch (hir.fns[function].kind) {
        .Arrow, .Method, .Getter, .Setter, .Constructor => true,
        else => false,
    };
    return is_non_plain || !hir.has_simple_parameter_list(hir.ctx, function);
}
