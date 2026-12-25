// Source: bun-v1.5.0 src/sema/bind/runtime/queries.rs | Eco: standalone
//! Runtime binding query surface over `BoundIn` / `RuntimeBindings`: scope & symbol
//! lookup, mapped arguments, initial states, stability, private names, and dynamic lookups.

pub type Atom = u32;
pub type OptAtom = Atom?;
pub type ScopeId = u32;
pub type SymbolId = u32;
pub type TableId = u32;
pub type ExprId = u32;
pub type StmtId = u32;
pub type PatId = u32;
pub type FnId = u32;
pub type ClassId = u32;
pub type MemberId = u32;
pub type VarDeclId = u32;
pub type ExportSpecId = u32;
pub type ImportEqualsId = u32;
pub type EnumMemberId = u32;
pub type PrivateNameId = u32;
pub type EnumId = u32;
pub type ModuleId = u32;

pub const IDENTS_IN_RUN: usize = 16;
pub const SCOPE_NONE: ScopeId = 0xFFFF_FFFF;
pub const SYMBOL_NONE: SymbolId = 0xFFFF_FFFF;
pub const U32_MAX: u32 = 0xFFFF_FFFF;
pub const SYM_EXPORT_VALUE: u32 = 1 << 0;
pub const FLAG_STATIC: u32 = 1 << 0;

pub const FN_USES_ARGUMENTS: u32 = 1 << 0;
pub const FN_HANDS_ARGUMENTS_ON: u32 = 1 << 1;
pub const FN_HAS_ARGUMENTS_VARIABLE: u32 = 1 << 2;
pub const FN_HAS_DIRECT_EVAL: u32 = 1 << 3;
pub const FN_MAY_READ_ABOVE_ARGUMENTS: u32 = 1 << 4;
pub const FN_READS_ELEMENTS_OF_ARGUMENTS: u32 = 1 << 5;
pub const FN_HAS_REST_PATTERN_OR_DEFAULT: u32 = 1 << 6;
pub const FN_HAS_PARAMETER_EXPRESSIONS: u32 = 1 << 7;
pub const FN_MENTIONS_OWN_NAME: u32 = 1 << 8;

pub enum ModuleFormat: u8 { Esm, CommonJs }
pub enum ModuleGoal: u8 { Script, Module, ModuleWithSloppyFunctions }
pub enum VarKind: u8 { Var, Let, Const, Using, AwaitUsing }
pub enum FnKind: u8 { Decl, Expr, Arrow, Method, StaticBlock }
pub enum MemberKind: u8 { Constructor, Property, Method, Getter, Setter, Other }
pub enum StoreKind: u8 { Assign, Update, ForTarget, Destructure }
pub enum ImplicitReferenceKind: u8 { DefinedPath, Helper, Other }
pub enum InitialState: u8 { Undefined, Initialized, Uninitialized }

pub enum BindingKind: u8 {
    NoBinding, Var, Const, Let, Function, FunctionName,
    SimpleCatchParameter, Parameter, TypeScriptContainer, ClassInnerName, Import,
}

pub enum BindingStability: u8 {
    NoBinding, Stable, VisibleToEval, Linked, Stored,
    NotInitializedOnce, MappedArgument, ContainerMember,
}

pub union(enum) CodeUnit { File: void, Function: FnId, FieldInitializer: MemberId }
pub enum CommonJsVariable: u8 { Module, Exports, Require, Filename, Dirname }

pub union(enum) Binding {
    Free: void, Symbol: SymbolId, Arguments: CodeUnit, CommonJs: CommonJsVariable,

    static fn fromSymbol(sym: SymbolId): Binding {
        return if (sym == SYMBOL_NONE) Binding{ Free: {} } else Binding{ Symbol: sym };
    }

    fn eql(other: Binding): bool {
        return switch (_) {
            .Free => switch (other) { .Free => true, else => false },
            .Symbol a => switch (other) { .Symbol b => a == b, else => false },
            .CommonJs a => switch (other) { .CommonJs b => a == b, else => false },
            .Arguments a => switch (other) {
                .Arguments b => switch (a) {
                    .File => switch (b) { .File => true, else => false },
                    .Function fa => switch (b) { .Function fb => fa == fb, else => false },
                    .FieldInitializer ma => switch (b) { .FieldInitializer mb => ma == mb, else => false },
                },
                else => false,
            },
        };
    }
}

pub union(enum) ScopeKind {
    File: void, Block: void, Fn: FnId, Param: FnId, Module: ModuleId, Enum: EnumId,
    ClassDecorators: ClassId, FieldInitializer: MemberId, Other: void,
}

pub union(enum) FnBody { Expr: ExprId, Block: StmtId, None: void }
pub union(enum) ClassOwner { Expr: ExprId, Stmt: StmtId }
pub union(enum) MemberOwner { None: void, Class: ClassId, Interface: u32, TypeLiteral: u32 }
pub union(enum) FnOwner { None: void, Member: MemberId, Expr: ExprId, Stmt: StmtId, Type: u32 }
pub union(enum) Parent { File: void, Other: void }
pub union(enum) NodeData { Expr: ExprId, Pat: PatId, Other: void }
pub union(enum) BindingInitializer { None: void, Expression: ExprId, Function: FnId, Class: ClassId }

pub union(enum) Decl {
    File: void, Var: PatId, Param: PatId, Require: PatId, Fn: FnId, Class: ClassId,
    Enum: EnumId, EnumMember: EnumMemberId, Module: ModuleId, ExportExpr: StmtId,
    ImportDefault: u32, ImportNamespace: u32, ImportSpec: u32, ImportEquals: u32, Other: u32,

    fn sortKey(): u64 {
        const tag: u64 = switch (_) {
            .File => 0, .Var => 1, .Param => 2, .Require => 3, .Fn => 4,
            .Class => 5, .Enum => 6, .EnumMember => 7, .Module => 8, .ExportExpr => 9,
            .ImportDefault => 10, .ImportNamespace => 11, .ImportSpec => 12,
            .ImportEquals => 13, .Other => 14,
        };
        const id: u64 = switch (_) {
            .File => 0, .Var v => v, .Param v => v, .Require v => v, .Fn v => v,
            .Class v => v, .Enum v => v, .EnumMember v => v, .Module v => v,
            .ExportExpr v => v, .ImportDefault v => v, .ImportNamespace v => v,
            .ImportSpec v => v, .ImportEquals v => v, .Other v => v,
        };
        return (tag << 32) | id;
    }
}

pub struct Scope { kind: ScopeKind = ScopeKind{ Block: {} }, parent: ScopeId = SCOPE_NONE }
pub struct SymbolInfo { parent: SymbolId = SYMBOL_NONE, flags: u32 = 0, decl_start: u32 = 0, decl_len: u32 = 0 }
pub struct Redeclaration { symbol: SymbolId = SYMBOL_NONE, decl: Decl = Decl{ File: {} } }
pub struct FnInfo { scope: ScopeId = SCOPE_NONE, owner: FnOwner = FnOwner{ None: {} } }
pub struct SymbolStore { symbol: SymbolId = SYMBOL_NONE, target: ExprId = 0, kind: StoreKind = .Assign }
pub struct UnboundNameStore { expr: ExprId = 0, kind: StoreKind = .Assign }
pub struct AnnexBFunction { func: FnId = 0, target: SymbolId = SYMBOL_NONE }
pub struct ParameterVarCopy { param: SymbolId = SYMBOL_NONE, variable: SymbolId = SYMBOL_NONE }
pub struct ImplicitReference { kind: ImplicitReferenceKind = .Other, node: NodeData = NodeData{ Other: {} }, binding: Binding = Binding{ Free: {} } }
pub struct RedeclaredCjs { symbol: SymbolId = SYMBOL_NONE, variable: CommonJsVariable = .Require }
pub struct EvalScope { scope: ScopeId = SCOPE_NONE, direct: bool = true }
pub struct EvalScopeEntry { expr: ExprId = 0, eval_scope: EvalScope = EvalScope{} }
pub struct EarlyRedeclaration { name: Atom = 0, decl: Decl = Decl{ File: {} } }
pub struct PrivateName { cls: ClassId = 0, name: Atom = 0, kind: u8 = 0 }
pub struct PrivateNameRange { start: u32 = 0, len: u32 = 0 }
pub struct U32Pair { key: u32 = 0, val: u32 = 0 }
pub struct DeclSymEntry { decl: Decl = Decl{ File: {} }, symbol: SymbolId = SYMBOL_NONE }
pub struct ExprBindingEntry { expr: ExprId = 0, binding: Binding = Binding{ Free: {} } }
pub struct PatBindingEntry { pat: PatId = 0, binding: Binding = Binding{ Free: {} } }
pub struct SpecBindingEntry { spec: ExportSpecId = 0, binding: Binding = Binding{ Free: {} } }
pub struct ImportBindingEntry { import_eq: ImportEqualsId = 0, binding: Binding = Binding{ Free: {} } }
pub struct OnceBool { initialized: bool = false, value: bool = false }
pub struct OnceOptSymbol { initialized: bool = false, value: SymbolId? = null }

pub fn hasBit(words: []const u64, index: usize): bool {
    const word = index >> 6;
    if (word >= words.len) return false;
    return ((words[word] >> @as(u6, @intCast(index & 63))) & 1) != 0;
}

pub fn findU32Pair(list: []const U32Pair, key: u32): u32? {
    let lo: usize = 0; let hi = list.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (list[mid].key < key) lo = mid + 1 else if (list[mid].key > key) hi = mid else return list[mid].val;
    }
    return null;
}

pub fn findDeclSymbol(list: []const DeclSymEntry, decl: Decl): SymbolId? {
    const target = decl.sortKey();
    let lo: usize = 0; let hi = list.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const cur = list[mid].decl.sortKey();
        if (cur < target) lo = mid + 1 else if (cur > target) hi = mid else return list[mid].symbol;
    }
    return null;
}

pub fn findPatBinding(list: []const PatBindingEntry, key: PatId): Binding? {
    let lo: usize = 0; let hi = list.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (list[mid].pat < key) lo = mid + 1 else if (list[mid].pat > key) hi = mid else return list[mid].binding;
    }
    return null;
}

pub fn findSpecBinding(list: []const SpecBindingEntry, key: ExportSpecId): Binding? {
    let lo: usize = 0; let hi = list.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (list[mid].spec < key) lo = mid + 1 else if (list[mid].spec > key) hi = mid else return list[mid].binding;
    }
    return null;
}

pub fn findImportBinding(list: []const ImportBindingEntry, key: ImportEqualsId): Binding? {
    let lo: usize = 0; let hi = list.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (list[mid].import_eq < key) lo = mid + 1 else if (list[mid].import_eq > key) hi = mid else return list[mid].binding;
    }
    return null;
}

pub fn findEvalScope(list: []const EvalScopeEntry, key: ExprId): EvalScope? {
    let lo: usize = 0; let hi = list.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (list[mid].expr < key) lo = mid + 1 else if (list[mid].expr > key) hi = mid else return list[mid].eval_scope;
    }
    return null;
}

pub fn binarySearchU32(list: []const u32, key: u32): bool {
    let lo: usize = 0; let hi = list.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (list[mid] < key) lo = mid + 1 else if (list[mid] > key) hi = mid else return true;
    }
    return false;
}

pub fn partitionPointStores(stores: []const SymbolStore, symbol: SymbolId, include_eq: bool): usize {
    let lo: usize = 0; let hi = stores.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (if (include_eq) stores[mid].symbol <= symbol else stores[mid].symbol < symbol) lo = mid + 1 else hi = mid;
    }
    return lo;
}

pub fn partitionPointPrivateNames(names: []const PrivateName, cls: ClassId, include_eq: bool): usize {
    let lo: usize = 0; let hi = names.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (if (include_eq) names[mid].cls <= cls else names[mid].cls < cls) lo = mid + 1 else hi = mid;
    }
    return lo;
}

pub fn symbolAt(column: []const SymbolId, index: usize): SymbolId {
    return if (index < column.len) column[index] else SYMBOL_NONE;
}

pub struct HirView {
    ctx: *!? = null,
    has_typescript_semantics: bool = false,
    fn_body_fn: *const fn (*!?, FnId) FnBody,
    fn_kind_fn: *const fn (*!?, FnId) FnKind,
    expr_pos_fn: *const fn (*!?, ExprId) u32,
    position_of_evaluation_fn: *const fn (*!?, u32) u32,
    var_kind_fn: *const fn (*!?, VarDeclId) VarKind,
    class_has_name_fn: *const fn (*!?, ClassId) bool,
    class_members_fn: *const fn (*!?, ClassId) []const MemberId,
    member_flags_fn: *const fn (*!?, MemberId) u32,
    member_func_fn: *const fn (*!?, MemberId) FnId,
    runtime_member_kind_fn: *const fn (*!?, MemberId) MemberKind,
    has_runtime_member_fn: *const fn (*!?, MemberId) bool,
    has_mapped_arguments_fn: *const fn (*!?, CodeUnit) bool,
    decl_name_pos_fn: *const fn (*!?, Decl) u32,
}

pub fn isAmongParameters(hir: HirView, func: FnId, from_kind: ScopeKind, pos: u32): bool {
    return switch (hir.fn_body_fn(hir.ctx, func)) {
        .Expr body => {
            const body_pos = hir.expr_pos_fn(hir.ctx, body);
            const is_eval = hir.position_of_evaluation_fn(hir.ctx, body_pos) != body_pos;
            const check_pos = if (is_eval) pos else hir.position_of_evaluation_fn(hir.ctx, pos);
            return check_pos < body_pos;
        },
        .Block, .None => switch (from_kind) { .Param => true, else => false },
    };
}

pub struct TableEntry { name: Atom = 0, symbol: SymbolId = SYMBOL_NONE }

pub struct BoundBuilderView {
    ctx: *!? = null,
    entries_to_scan_fn: *const fn (*!?, TableId) ([]const TableEntry)?,
    position_in_large_table_fn: *const fn (*!?, TableId, Atom) usize?,
    table_fn: *const fn (*!?, TableId) []const TableEntry,

    fn findInTable(table: TableId, name: Atom): SymbolId? {
        if (entries := _.entries_to_scan_fn(_.ctx, table)) {
            for (entry of entries) { if (entry.name == name) return entry.symbol; }
            return null;
        }
        return _.findInLargeTable(table, name);
    }

    fn findInLargeTable(table: TableId, name: Atom): SymbolId? {
        if (pos := _.position_in_large_table_fn(_.ctx, table, name)) return _.table_fn(_.ctx, table)[pos].symbol;
        return null;
    }
}

pub struct RuntimeDeclarationsView {
    own_scopes: []const U32Pair = [],
    binding_kinds: []const BindingKind = [],
    symbol_scopes: []const ScopeId = [],
    own_bindings_of_decorated_classes: []const U32Pair = [],
    declared_symbols: []const DeclSymEntry = [],
    parameters_with_function_of_body: []const u64 = [],
    exported_values: []const U32Pair = [],
    import_default_symbols: []const SymbolId = [],
    import_namespace_symbols: []const SymbolId = [],
    import_spec_symbols: []const SymbolId = [],
    import_equals_symbols: []const SymbolId = [],
    annex_b_functions: []const AnnexBFunction = [],
    parameter_var_copies: []const ParameterVarCopy = [],
    early_redeclarations: []const EarlyRedeclaration = [],
    goal_independent_redeclaration_count: u32 = 0,
    valueless_symbols: []const u64 = [],
    bound_without_export: []const u64 = [],
    scope_units: []const CodeUnit = [],
    inner_class_symbols: []const U32Pair = [],
    container_parameters: []const U32Pair = [],
    names_taken_from_imports: []const U32Pair = [],

    fn createdScope(stmt: StmtId): ScopeId {
        if (s := findU32Pair(_.own_scopes, stmt)) return s;
        return SCOPE_NONE;
    }
}

pub struct RuntimeReferencesView {
    stores: []const SymbolStore = [],
    unbound_name_stores: []const UnboundNameStore = [],
    eval_visible_symbols: []const u64 = [],
    initialized_bindings: []const PatBindingEntry = [],
    implicit_references: []const ImplicitReference = [],
    redeclared_commonjs_variables: []const RedeclaredCjs = [],
    eval_scopes: []const EvalScopeEntry = [],
    ident_binding_runs: []const u32 = [],
    ident_bindings: []const ExprBindingEntry = [],
    exported_bindings: []const SpecBindingEntry = [],
    entity_root_bindings: []const ImportBindingEntry = [],
    symbols_named_by_exports: []const u64 = [],
    dynamic_ident_lookups: []const U32Pair = [],
    dynamic_declarator_lookups: []const U32Pair = [],
    idents_behind_eval_variables: []const u64 = [],
    store_targets: []const u64 = [],
    jump_targets: []const U32Pair = [],
    evaluated_idents: []const u64 = [],
}

pub struct RuntimeStabilityView {
    initialized_first: []const SymbolId = [],
    stabilities: []const BindingStability = [],
    initializers: []const Decl? = [],
}

pub struct PrivateNamesView {
    names: []const PrivateName = [],
    references: []const U32Pair = [],
    members: []const U32Pair = [],
}

pub struct RuntimeBindings {
    computed: bool = false,
    depends_on_sloppy_mode_flag: bool = false,
    hoists_top_level_variables: bool = false,
    goal: ModuleGoal = .Script,
    jsx_paths_val: [2]OptAtom = [null, null],
    function_flags: []const u32 = [],
    variables_stored_by_functions_of_blocks: []const u64 = [],
    strict_scopes: []const u64 = [],
    field_initializer_scopes: []const U32Pair = [],
    file_uses_arguments_flag: bool = false,
    import_meta_may_be_modified_flag: bool = false,
    writes_import_meta_path_flag: bool = false,
    may_name_own_path_flag: bool = false,
    may_name_own_require_flag: bool = false,
    first_appended_symbol: u32 = 0,
    appended_symbol_end: u32 = 0,
    early_error_redeclarations: []const u32 = [],
    declarations: RuntimeDeclarationsView = RuntimeDeclarationsView{},
    references: RuntimeReferencesView = RuntimeReferencesView{},
    stability: RuntimeStabilityView = RuntimeStabilityView{},
    private_names_tbl: PrivateNamesView = PrivateNamesView{},
    lets_made_requires_cache: OnceBool = OnceBool{},
    redeclared_own_require_cache: OnceOptSymbol = OnceOptSymbol{},
    redeclared_own_module_cache: OnceOptSymbol = OnceOptSymbol{},
    may_require_get_members_cache: OnceBool = OnceBool{},

    fn isComputed(): bool { return _.computed; }
    fn dependsOnSloppyMode(): bool { return _.depends_on_sloppy_mode_flag; }
    fn resetModuleGoal(*_) { _.goal = .Script; }

    fn setModuleGoal(*_, format: ModuleFormat, has_sloppy_functions: bool) {
        _.goal = switch (format) {
            .CommonJs => .Script,
            .Esm => if (has_sloppy_functions) .ModuleWithSloppyFunctions else .Module,
        };
    }

    fn stores(): []const SymbolStore { return _.references.stores; }
    fn unboundNameStores(): []const UnboundNameStore { return _.references.unbound_name_stores; }
    fn jsxPaths(): [2]OptAtom { const res: [2]OptAtom = _.jsx_paths_val; return res; }
    fn isStoredByFunctionOfBlock(variable: SymbolId): bool { return hasBit(_.variables_stored_by_functions_of_blocks, variable); }
    fn annexBFunctions(): []const AnnexBFunction { return _.declarations.annex_b_functions; }
    fn parameterVarCopies(): []const ParameterVarCopy { return _.declarations.parameter_var_copies; }
    fn implicitReferences(): []const ImplicitReference { return _.references.implicit_references; }

    fn bindingOfDefinedPath(path: ExprId): Binding {
        for (it of _.references.implicit_references) {
            if (it.kind == .DefinedPath) {
                switch (it.node) { .Expr at => { if (at == path) return it.binding; }, else => {} }
            }
        }
        return Binding{ Free: {} };
    }

    fn isNamedImplicitly(symbol: SymbolId): bool {
        const target = Binding{ Symbol: symbol };
        for (it of _.references.implicit_references) { if (it.binding.eql(target)) return true; }
        return false;
    }

    fn redeclaredCommonjsVariables(): []const RedeclaredCjs { return _.references.redeclared_commonjs_variables; }
    fn evalScopes(): []const EvalScopeEntry { return _.references.eval_scopes; }

    fn earlyRedeclarations(): []const EarlyRedeclaration {
        const all = _.declarations.early_redeclarations;
        return switch (_.goal) {
            .Module, .ModuleWithSloppyFunctions => all,
            .Script => all[0.._.declarations.goal_independent_redeclaration_count],
        };
    }

    fn privateNames(): []const PrivateName { return _.private_names_tbl.names; }

    fn privateClass(reference: ExprId): ClassId? {
        if (name_id := findU32Pair(_.private_names_tbl.references, reference)) return _.private_names_tbl.names[name_id].cls;
        return null;
    }

    fn fieldInitializerScopes(): []const U32Pair { return _.field_initializer_scopes; }
}

pub struct BoundQuery {
    ctx: *!? = null,
    file_symbol: SymbolId = SYMBOL_NONE,
    scopes: []const Scope = [],
    symbols: []const SymbolInfo = [],
    decls_pool: []const Decl = [],
    redeclarations: []const Redeclaration = [],
    var_stmt: []const StmtId = [],
    class_scope: []const ScopeId = [],
    class_owner: []const ClassOwner = [],
    member_owner: []const MemberOwner = [],
    fns: []const FnInfo = [],
    pat_symbol: []const SymbolId = [],
    runtime: RuntimeBindings = RuntimeBindings{},
    parent_of_stmt_fn: *const fn (*!?, StmtId) Parent,
    symbol_of_expr_fn: *const fn (*!?, ExprId) SymbolId,
    symbol_of_declaration_fn: *const fn (*!?, Decl) SymbolId,
    declaration_symbol_fn: *const fn (*!?, Decl) SymbolId,
    export_symbol_of_value_fn: *const fn (*!?, SymbolId) SymbolId,
    scope_of_declaration_fn: *const fn (*!?, Decl) ScopeId,
    find_binding_initializer_fn: *const fn (*!?, SymbolId) BindingInitializer,
    get_iife_fn: *const fn (*!?, FnId) ExprId?,

    fn symbolDecls(symbol: SymbolId): []const Decl {
        const info = _.symbols[symbol];
        return _.decls_pool[info.decl_start..(info.decl_start + info.decl_len)];
    }

    fn bindingKind(symbol: SymbolId): BindingKind {
        const kinds = _.runtime.declarations.binding_kinds;
        return if (symbol < kinds.len) kinds[symbol] else .NoBinding;
    }

    fn symbolScope(symbol: SymbolId): ScopeId {
        const sc = _.runtime.declarations.symbol_scopes;
        return if (symbol < sc.len) sc[symbol] else SCOPE_NONE;
    }

    fn ownBindingOfDecoratedClass(inner: SymbolId): SymbolId? {
        return findU32Pair(_.runtime.declarations.own_bindings_of_decorated_classes, inner);
    }

    fn functionFlags(func: FnId): u32 {
        return if (func < _.runtime.function_flags.len) _.runtime.function_flags[func] else 0;
    }

    fn isMappedArgument(hir: HirView, symbol: SymbolId, names_lie_on_object_prototype: bool): bool {
        const sc_id = _.symbolScope(symbol);
        if (sc_id >= _.scopes.len) return false;
        const func = switch (_.scopes[sc_id].kind) { .Fn f => f, else => return false };
        const flags = _.functionFlags(func);
        if ((flags & FN_USES_ARGUMENTS) == 0 || !hir.has_mapped_arguments_fn(hir.ctx, CodeUnit{ Function: func })) return false;
        let other_ways = FN_HANDS_ARGUMENTS_ON | FN_HAS_ARGUMENTS_VARIABLE | FN_HAS_DIRECT_EVAL;
        if (names_lie_on_object_prototype) other_ways |= FN_MAY_READ_ABOVE_ARGUMENTS;
        const eval_vis = hasBit(_.runtime.references.eval_visible_symbols, symbol);
        if ((flags & (other_ways | FN_READS_ELEMENTS_OF_ARGUMENTS)) == 0 && !eval_vis) return false;
        for (entry of _.runtime.declarations.declared_symbols) {
            if (entry.symbol == symbol) { switch (entry.decl) { .Fn => return false, else => {} } }
        }
        const all_stores = _.runtime.references.stores;
        const first_store = partitionPointStores(all_stores, symbol, false);
        let has_var_or_req = false;
        for (d of _.symbolDecls(symbol)) { switch (d) { .Var, .Require => { has_var_or_req = true; break; }, else => {} } }
        const has_store = first_store < all_stores.len && all_stores[first_store].symbol == symbol;
        return has_var_or_req || (flags & other_ways) != 0 || eval_vis || has_store;
    }

    fn isOutsideBodyVariables(b: Binding): bool {
        const func = switch (b) {
            .Symbol sym => {
                if (_.bindingKind(sym) != .Parameter) return false;
                return switch (_.scopes[_.symbolScope(sym)].kind) { .Fn f => f, else => return false };
            },
            .Arguments cu => switch (cu) { .Function f => f, else => return false },
            else => return false,
        };
        const flags = _.functionFlags(func);
        if ((flags & FN_HAS_REST_PATTERN_OR_DEFAULT) == 0) return false;
        return switch (b) {
            .Symbol sym => {
                if ((flags & FN_HAS_PARAMETER_EXPRESSIONS) != 0) return true;
                if (hasBit(_.runtime.declarations.parameters_with_function_of_body, sym)) return false;
                for (d of _.symbolDecls(sym)) { switch (d) { .Param => {}, else => return false } }
                return true;
            },
            else => (flags & FN_HAS_ARGUMENTS_VARIABLE) == 0,
        };
    }

    fn variableKind(hir: HirView, decl_id: VarDeclId): VarKind {
        const written = hir.var_kind_fn(hir.ctx, decl_id);
        const stmt = _.var_stmt[decl_id];
        const is_lex = written == .Let || written == .Const;
        const is_file = switch (_.parent_of_stmt_fn(_.ctx, stmt)) { .File => true, .Other => false };
        return if (_.runtime.hoists_top_level_variables && is_lex && is_file) .Var else written;
    }

    fn runtimeParentScope(hir: HirView, scope: ScopeId): ScopeId {
        const cls = switch (_.scopes[scope].kind) { .ClassDecorators c => c, else => return _.scopes[scope].parent };
        const around = _.scopes[_.class_scope[cls]].parent;
        return switch (_.class_owner[cls]) {
            .Expr => if (hir.class_has_name_fn(hir.ctx, cls)) _.scopes[around].parent else around,
            .Stmt => around,
        };
    }

    fn constructorOfFieldValue(hir: HirView, scope: ScopeId): FnId? {
        const field = switch (_.scopes[scope].kind) { .FieldInitializer m => m, else => return null };
        if (!hir.has_typescript_semantics || (hir.member_flags_fn(hir.ctx, field) & FLAG_STATIC) != 0) return null;
        const cls_opt = _.memberClass(field);
        if (cls_opt == null) return null;
        for (mid of hir.class_members_fn(hir.ctx, cls_opt.?)) {
            if (hir.runtime_member_kind_fn(hir.ctx, mid) == .Constructor && hir.has_runtime_member_fn(hir.ctx, mid)) {
                return hir.member_func_fn(hir.ctx, mid);
            }
        }
        return null;
    }

    fn memberClass(member: MemberId): ClassId? {
        return switch (_.member_owner[member]) { .Class c => c, else => null };
    }

    fn functionClass(func: FnId): ClassId? {
        return switch (_.fns[func].owner) { .Member m => _.memberClass(m), else => null };
    }

    fn defaultBinding(ident: ExprId): Binding { return Binding.fromSymbol(_.symbol_of_expr_fn(_.ctx, ident)); }

    fn isDefaultBinding(ident: ExprId, b: Binding): bool {
        const sym = _.symbol_of_expr_fn(_.ctx, ident);
        return switch (b) {
            .Symbol found => found == sym && sym != SYMBOL_NONE,
            .Free => sym == SYMBOL_NONE,
            .Arguments, .CommonJs => false,
        };
    }

    fn declaredPatternSymbol(pattern: PatId): SymbolId {
        if (sym := findDeclSymbol(_.runtime.declarations.declared_symbols, Decl{ Var: pattern })) return sym;
        return _.fileBinding(_.pat_symbol[pattern]);
    }

    fn fileBinding(declared: SymbolId): SymbolId {
        if (declared == SYMBOL_NONE || (_.symbols[declared].flags & SYM_EXPORT_VALUE) == 0) return declared;
        return _.fileBindingOfExportedValue(declared);
    }

    fn isExportedByContainer(decl: Decl): bool {
        const own = _.declaration_symbol_fn(_.ctx, decl);
        return own != SYMBOL_NONE && _.symbols[own].parent != SYMBOL_NONE;
    }

    fn hasRefusedDeclarations(local: SymbolId): bool {
        for (it of _.redeclarations) { if (it.symbol == local) return true; }
        return false;
    }

    fn firstDeclaration(hir: HirView, local: SymbolId, pred_ctx: *!?, passes: *const fn (*!?, Decl) bool): Decl? {
        let best: Decl? = null;
        let best_pos: u32 = U32_MAX;
        for (d of _.symbolDecls(local)) {
            if (passes(pred_ctx, d)) { best = d; best_pos = hir.decl_name_pos_fn(hir.ctx, d); break; }
        }
        for (it of _.redeclarations) {
            if (it.symbol == local && passes(pred_ctx, it.decl)) {
                const pos = hir.decl_name_pos_fn(hir.ctx, it.decl);
                if (best == null || pos < best_pos) { best = it.decl; best_pos = pos; }
            }
        }
        return best;
    }

    fn exportedValue(local: SymbolId): SymbolId {
        if (_.runtime.isComputed()) { if (rep := findU32Pair(_.runtime.declarations.exported_values, local)) return rep; }
        return _.export_symbol_of_value_fn(_.ctx, local);
    }

    fn fileBindingOfExportedValue(declared: SymbolId): SymbolId {
        const exported = _.exportedValue(declared);
        return if (_.symbols[exported].parent == _.file_symbol) exported else declared;
    }

    fn declaredBindingSymbol(decl: Decl): SymbolId? {
        const decls = _.runtime.declarations;
        return switch (decl) {
            .Var p, .Param p, .Require p => _.declaredPatternSymbol(p),
            .Fn, .Class, .Enum, .Module, .ExportExpr => {
                if (sym := findDeclSymbol(decls.declared_symbols, decl)) return sym;
                return _.fileBinding(_.declaration_symbol_fn(_.ctx, decl));
            },
            .ImportDefault imp => symbolAt(decls.import_default_symbols, imp),
            .ImportNamespace imp => symbolAt(decls.import_namespace_symbols, imp),
            .ImportSpec spec => symbolAt(decls.import_spec_symbols, spec),
            .ImportEquals imp => symbolAt(decls.import_equals_symbols, imp),
            else => null,
        };
    }

    fn initializedPatternBinding(name: PatId): Binding {
        if (b := findPatBinding(_.runtime.references.initialized_bindings, name)) return b;
        return Binding.fromSymbol(_.declaredPatternSymbol(name));
    }

    fn bindingUnderGoal(b: Binding): Binding {
        return switch (b) {
            .Arguments cu => switch (cu) {
                .File => if (_.runtime.goal != .Script) Binding{ Free: {} } else b,
                else => b,
            },
            else => b,
        };
    }

    fn binding(ident: ExprId): Binding {
        const run = ident / IDENTS_IN_RUN;
        const runs = _.runtime.references.ident_binding_runs;
        if (run + 1 < runs.len) {
            const start = runs[run]; const end = runs[run + 1];
            if (start != end) return _.bindingInRun(ident, start, end);
        }
        return _.defaultBinding(ident);
    }

    fn bindingInRun(ident: ExprId, start: u32, end: u32): Binding {
        for (entry of _.runtime.references.ident_bindings[start..end]) {
            if (entry.expr == ident) return _.bindingUnderGoal(entry.binding);
        }
        return _.defaultBinding(ident);
    }

    fn declaredSymbol(decl: Decl): SymbolId {
        if (sym := _.declaredBindingSymbol(decl)) return sym;
        return _.symbol_of_declaration_fn(_.ctx, decl);
    }

    fn exportedBinding(spec: ExportSpecId): Binding {
        if (b := findSpecBinding(_.runtime.references.exported_bindings, spec)) return _.bindingUnderGoal(b);
        return Binding{ Free: {} };
    }

    fn entityRootBinding(imp: ImportEqualsId): Binding {
        if (b := findImportBinding(_.runtime.references.entity_root_bindings, imp)) return _.bindingUnderGoal(b);
        return Binding{ Free: {} };
    }

    fn isNamedByExport(symbol: SymbolId): bool { return hasBit(_.runtime.references.symbols_named_by_exports, symbol); }

    fn exportsValue(stmt: StmtId): bool {
        if (sym := findDeclSymbol(_.runtime.declarations.declared_symbols, Decl{ ExportExpr: stmt })) return sym != SYMBOL_NONE;
        return true;
    }

    fn hasRuntimeValue(symbol: SymbolId): bool { return !hasBit(_.runtime.declarations.valueless_symbols, symbol); }

    fn lastMadeEnumMember(member: EnumMemberId): EnumMemberId? {
        const sym = _.declaredSymbol(Decl{ EnumMember: member });
        let i = _.redeclarations.len;
        while (i > 0) {
            i -= 1;
            const it = _.redeclarations[i];
            if (it.symbol == sym) {
                switch (it.decl) {
                    .EnumMember later => { if (_.hasRuntimeValue(_.declaredSymbol(it.decl))) return later; },
                    else => {},
                }
            }
        }
        return if (_.hasRuntimeValue(sym)) member else null;
    }

    fn exportedVariable(decl: Decl): SymbolId? {
        const local = _.declaredSymbol(decl);
        if (local == SYMBOL_NONE) return null;
        const shown = !hasBit(_.runtime.declarations.bound_without_export, local);
        return if (shown && _.hasRuntimeValue(local)) local else null;
    }

    fn isInitializedFirst(symbol: SymbolId): bool { return binarySearchU32(_.runtime.stability.initialized_first, symbol); }

    fn initialState(symbol: SymbolId): InitialState {
        return switch (_.bindingKind(symbol)) {
            .Var => .Undefined,
            .Const => if (_.isInitializedFirst(symbol)) .Undefined else .Uninitialized,
            .TypeScriptContainer => {
                const sc_id = _.symbolScope(symbol);
                if (sc_id >= _.scopes.len) return .Undefined;
                return switch (_.scopes[sc_id].kind) { .File => .Undefined, else => .Uninitialized };
            },
            .Function, .FunctionName, .SimpleCatchParameter => .Initialized,
            .Parameter => {
                const sc_id = _.symbolScope(symbol);
                if (sc_id >= _.scopes.len) return .Uninitialized;
                const has_dz = switch (_.scopes[sc_id].kind) {
                    .Fn f => (_.functionFlags(f) & FN_HAS_PARAMETER_EXPRESSIONS) != 0,
                    .Module, .Enum => false,
                    else => true,
                };
                return if (has_dz) .Uninitialized else .Initialized;
            },
            .ClassInnerName => if (_.ownBindingOfDecoratedClass(symbol) != null) .Undefined else .Uninitialized,
            else => .Uninitialized,
        };
    }

    fn initializedBinding(name: PatId): Binding { return _.bindingUnderGoal(_.initializedPatternBinding(name)); }

    fn staticInitializedSymbol(name: PatId): SymbolId? {
        const sym = switch (_.initializedBinding(name)) { .Symbol s => s, else => return null };
        return if (_.dynamicLookupScope(NodeData{ Pat: name }) == null) sym else null;
    }

    fn staticBinding(ident: ExprId): Binding? {
        return if (_.dynamicLookupScope(NodeData{ Expr: ident }) == null) _.binding(ident) else null;
    }

    fn dynamicLookupScope(node: NodeData): ScopeId? {
        const refs = _.runtime.references;
        if (refs.dynamic_ident_lookups.len == 0 && refs.dynamic_declarator_lookups.len == 0) return null;
        return _.findDynamicLookupScope(node);
    }

    fn findDynamicLookupScope(node: NodeData): ScopeId? {
        const refs = _.runtime.references;
        return switch (node) {
            .Expr ident => findU32Pair(refs.dynamic_ident_lookups, ident),
            .Pat name => findU32Pair(refs.dynamic_declarator_lookups, name),
            .Other => null,
        };
    }

    fn dynamicLookupEnd(ident: ExprId, declaring_scope: ScopeId): ScopeId {
        return if (hasBit(_.runtime.references.idents_behind_eval_variables, ident)) _.scopes[declaring_scope].parent else declaring_scope;
    }

    fn ownScope(stmt: StmtId): ScopeId { return _.runtime.declarations.createdScope(stmt); }
    fn fieldInitializerScope(member: MemberId): ScopeId? { return findU32Pair(_.runtime.field_initializer_scopes, member); }

    fn isFieldAssignedBehindClass(member: MemberId): bool {
        if (sc := _.fieldInitializerScope(member)) {
            return switch (_.scopes[_.scopes[sc].parent].kind) { .ClassDecorators => true, else => false };
        }
        return false;
    }

    fn codeUnit(scope: ScopeId): CodeUnit {
        const units = _.runtime.declarations.scope_units;
        return if (scope < units.len) units[scope] else CodeUnit{ File: {} };
    }

    fn topScope(unit: CodeUnit): ScopeId {
        return switch (unit) {
            .File => _.scope_of_declaration_fn(_.ctx, Decl{ File: {} }),
            .Function f => _.fns[f].scope,
            .FieldInitializer m => _.fieldInitializerScope(m) ?? SCOPE_NONE,
        };
    }

    fn isStrictScope(scope: ScopeId): bool { return _.runtime.goal == .Module || hasBit(_.runtime.strict_scopes, scope); }
    fn fileUsesArguments(): bool { return _.runtime.file_uses_arguments_flag; }

    fn letsMadeRequiresOutOfSight(*_, ask_ctx: *!?, ask: *const fn (*!?) bool): bool {
        if (!_.runtime.lets_made_requires_cache.initialized) {
            _.runtime.lets_made_requires_cache.value = ask(ask_ctx);
            _.runtime.lets_made_requires_cache.initialized = true;
        }
        return _.runtime.lets_made_requires_cache.value;
    }

    fn redeclaredOwnRequire(*_, find_ctx: *!?, find: *const fn (*!?) SymbolId?): SymbolId? {
        if (!_.runtime.redeclared_own_require_cache.initialized) {
            _.runtime.redeclared_own_require_cache.value = find(find_ctx);
            _.runtime.redeclared_own_require_cache.initialized = true;
        }
        return _.runtime.redeclared_own_require_cache.value;
    }

    fn redeclaredOwnModule(*_, find_ctx: *!?, find: *const fn (*!?) SymbolId?): SymbolId? {
        if (!_.runtime.redeclared_own_module_cache.initialized) {
            _.runtime.redeclared_own_module_cache.value = find(find_ctx);
            _.runtime.redeclared_own_module_cache.initialized = true;
        }
        return _.runtime.redeclared_own_module_cache.value;
    }

    fn stores(): []const SymbolStore { return _.runtime.references.stores; }

    fn mayRequireGetMembers(*_, comp_ctx: *!?, compute: *const fn (*!?) bool): bool {
        if (!_.runtime.may_require_get_members_cache.initialized) {
            _.runtime.may_require_get_members_cache.value = compute(comp_ctx);
            _.runtime.may_require_get_members_cache.initialized = true;
        }
        return _.runtime.may_require_get_members_cache.value;
    }

    fn importMetaMayBeModified(): bool { return _.runtime.import_meta_may_be_modified_flag; }
    fn writesImportMetaPath(): bool { return _.runtime.writes_import_meta_path_flag; }
    fn mayNameOwnPath(): bool { return _.runtime.may_name_own_path_flag; }
    fn mayNameOwnRequire(): bool { return _.runtime.may_name_own_require_flag; }

    fn storesTo(symbol: SymbolId): []const SymbolStore {
        const all = _.runtime.references.stores;
        const start = partitionPointStores(all, symbol, false);
        if (start >= all.len || all[start].symbol != symbol) { let e: [0]SymbolStore = undefined; return e[0..0]; }
        return all[start..partitionPointStores(all, symbol, true)];
    }

    fn isStoreTarget(ident: ExprId): bool { return hasBit(_.runtime.references.store_targets, ident); }
    fn isVisibleToEval(symbol: SymbolId): bool { return hasBit(_.runtime.references.eval_visible_symbols, symbol); }
    fn evalScope(call: ExprId): EvalScope? { return findEvalScope(_.runtime.references.eval_scopes, call); }

    fn bindingStabilityIgnoring(symbol: SymbolId, dead_ctx: *!?, is_dead_store: *const fn (*!?, ExprId) bool): BindingStability {
        const recorded = _.bindingStability(symbol);
        return switch (recorded) { .Stored => _.stabilityOfStoredBinding(symbol, dead_ctx, is_dead_store), else => recorded };
    }

    fn stabilityOfStoredBinding(symbol: SymbolId, dead_ctx: *!?, is_dead_store: *const fn (*!?, ExprId) bool): BindingStability {
        const all = _.runtime.references.stores;
        let i = partitionPointStores(all, symbol, false);
        while (i < all.len && all[i].symbol == symbol) : (i += 1) {
            if (!is_dead_store(dead_ctx, all[i].target)) return .Stored;
        }
        return .Stable;
    }

    fn bindingStability(symbol: SymbolId): BindingStability {
        const st = _.runtime.stability.stabilities;
        return if (symbol < st.len) st[symbol] else .NoBinding;
    }

    fn isStableBinding(symbol: SymbolId): bool { return _.bindingStability(symbol) == .Stable; }

    fn isStableBesideEvals(symbol: SymbolId): bool {
        return switch (_.bindingStability(symbol)) {
            .Stable => true,
            .VisibleToEval => _.initializingDeclaration(symbol) != null && _.storesTo(symbol).len == 0,
            else => false,
        };
    }

    fn bindingInitializer(symbol: SymbolId): BindingInitializer { return _.find_binding_initializer_fn(_.ctx, symbol); }

    fn initializingDeclaration(symbol: SymbolId): Decl? {
        const inits = _.runtime.stability.initializers;
        return if (symbol < inits.len) inits[symbol] else null;
    }

    fn privateName(name_id: PrivateNameId): PrivateName { return _.runtime.private_names_tbl.names[name_id]; }
    fn privateNameOfReference(reference: ExprId): PrivateNameId? { return findU32Pair(_.runtime.private_names_tbl.references, reference); }
    fn privateNameOfMember(member: MemberId): PrivateNameId? { return findU32Pair(_.runtime.private_names_tbl.members, member); }

    fn privateNamesOfClassRange(cls: ClassId): PrivateNameRange {
        const names = _.runtime.private_names_tbl.names;
        const start = partitionPointPrivateNames(names, cls, false);
        const end = partitionPointPrivateNames(names, cls, true);
        return PrivateNameRange{ start: @as(u32, @intCast(start)), len: @as(u32, @intCast(end - start)) };
    }

    fn innerClassSymbol(cls: ClassId): SymbolId {
        if (sym := findU32Pair(_.runtime.declarations.inner_class_symbols, cls)) return sym;
        return SYMBOL_NONE;
    }

    fn containerParameter(scope: ScopeId): SymbolId {
        if (sym := findU32Pair(_.runtime.declarations.container_parameters, scope)) return sym;
        return SYMBOL_NONE;
    }

    fn jumpTarget(jump: StmtId): StmtId? { return findU32Pair(_.runtime.references.jump_targets, jump); }

    fn isAppendedSymbol(symbol: SymbolId): bool {
        if (!_.runtime.isComputed()) return false;
        return symbol >= _.runtime.first_appended_symbol && symbol < _.runtime.appended_symbol_end;
    }

    fn isEarlyErrorRedeclaration(redeclaration: usize): bool {
        if (!_.runtime.isComputed()) return false;
        return binarySearchU32(_.runtime.early_error_redeclarations, @as(u32, @intCast(redeclaration)));
    }

    fn namesTakenFromImports(): []const U32Pair {
        if (_.runtime.isComputed()) return _.runtime.declarations.names_taken_from_imports;
        let e: [0]U32Pair = undefined; return e[0..0];
    }

    fn isEvaluatedIdent(e: ExprId): bool { return hasBit(_.runtime.references.evaluated_idents, e); }

    fn findsItself(hir: HirView, func: FnId): bool {
        const ways = FN_USES_ARGUMENTS | FN_HAS_DIRECT_EVAL | FN_MENTIONS_OWN_NAME;
        return hir.fn_kind_fn(hir.ctx, func) != .Arrow && (_.functionFlags(func) & ways) != 0;
    }

    fn isCalledOnlyWhereWritten(hir: HirView, func: FnId): bool {
        return _.get_iife_fn(_.ctx, func) != null && !_.findsItself(hir, func);
    }

    fn identBindings(): []const ExprBindingEntry { return _.runtime.references.ident_bindings; }
}
