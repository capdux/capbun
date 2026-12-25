// Source: bun-v1.5.0 src/sema/bind/runtime/storage.rs | Eco: standalone
//! Growable and arena-frozen storage tables for runtime binding results.

pub type ExprId = u32; pub type StmtId = u32; pub type PatId = u32; pub type ClassId = u32;
pub type MemberId = u32; pub type ScopeId = u32; pub type SymbolId = u32; pub type ExportSpecId = u32;
pub type ImportEqualsId = u32; pub type PrivateNameId = u32; pub type FnId = u32; pub type Atom = u32;
pub type CodeUnit = u32; pub type FunctionFlags = u32; pub type EvalScope = u32;
pub type BindingKind = u8; pub type BindingStability = u8; pub type StoreKind = u8; pub type CommonJsVariable = u8;
pub type Decl = u64; pub type Binding = u64; pub type MetadataReference = u64;

pub struct AnnexBFunction { function: FnId, target_scope: ScopeId }
pub struct ParameterVarCopy { function: FnId, symbol: SymbolId }
pub struct EarlyRedeclaration { symbol: SymbolId, decl: Decl }
pub struct SymbolStore { symbol: SymbolId, target: ExprId, kind: StoreKind }
pub struct PrivateName { class_id: ClassId, first_member: MemberId, name: Atom }
pub struct JsxOrder { element: ExprId, is_fragment: bool }
pub struct Pair<K, V> { first: K, second: V }

pub type DeclSym = Pair<Decl, SymbolId>; pub type ClassSym = Pair<ClassId, SymbolId>;
pub type SymSym = Pair<SymbolId, SymbolId>; pub type ScopeSym = Pair<ScopeId, SymbolId>;
pub type StmtScope = Pair<StmtId, ScopeId>; pub type MemberScope = Pair<MemberId, ScopeId>;
pub type ExprBind = Pair<ExprId, Binding>; pub type PatBind = Pair<PatId, Binding>;
pub type ExportBind = Pair<ExportSpecId, Binding>; pub type ImportEqBind = Pair<ImportEqualsId, Binding>;
pub type SymCjs = Pair<SymbolId, CommonJsVariable>; pub type ExprStore = Pair<ExprId, StoreKind>;
pub type ExprScope = Pair<ExprId, ScopeId>; pub type PatScope = Pair<PatId, ScopeId>;
pub type ExprEval = Pair<ExprId, EvalScope>; pub type StmtPair = Pair<StmtId, StmtId>;
pub type ExprPriv = Pair<ExprId, PrivateNameId>; pub type MemberPriv = Pair<MemberId, PrivateNameId>;

pub union(enum) ImplicitReferenceKind { JsxFactory, DefinedPath, JsxFragment, DecoratorMetadata: MetadataReference }
pub union(enum) NodeData { Expr: ExprId, Stmt: StmtId, Other: u32 }
pub struct ImplicitReference { kind: ImplicitReferenceKind, node: NodeData, binding: Binding }
pub enum ModuleGoal: u8 { Script, Module, ModuleWithSloppyFunctions }

pub union(enum) ImplicitReferenceOrder {
    Jsx: JsxOrder,
    DecoratorMetadata: MetadataReference,

    fn lessThan(other: ImplicitReferenceOrder): bool {
        return switch (_) {
            .Jsx a => switch (other) {
                .Jsx b => a.element < b.element || (a.element == b.element && !a.is_fragment && b.is_fragment),
                .DecoratorMetadata => true,
            },
            .DecoratorMetadata a => switch (other) { .Jsx => false, .DecoratorMetadata b => a < b },
        };
    }
}

fn implicitReferenceOrder(reference: ImplicitReference): ImplicitReferenceOrder {
    let is_fragment = false;
    switch (reference.kind) {
        .JsxFactory, .DefinedPath => { is_fragment = false; },
        .JsxFragment => { is_fragment = true; },
        .DecoratorMetadata recorded => return ImplicitReferenceOrder{ DecoratorMetadata: recorded },
    }
    const element: ExprId = switch (reference.node) { .Expr el => el, else => unreachable };
    return ImplicitReferenceOrder{ Jsx: JsxOrder{ element: element, is_fragment: is_fragment } };
}

pub struct OnceLock<T> {
    value: T? = null,
    fn get(): T? { return _.value; }
    fn set(*_, v: T): bool { if (_.value != null) return false; _.value = v; return true; }
}

pub struct Arena {
    allocator: std.mem.Allocator,
    fn copySlice<T>(*_, src: []const T): []T {
        if (src.len == 0) return [];
        return unsafe { _.allocator.dupe(T, src) catch unreachable };
    }
}

pub struct TableVec<T> {
    ptr: ([*]T)? = null, len: usize = 0, cap: usize = 0, owned: bool = true,

    fn asSlice(): []const T {
        if (_.len == 0) return [];
        if (p := _.ptr) return unsafe { p[0.._.len] };
        return [];
    }

    fn asMutSlice(*_): []T {
        if (_.len == 0) return [];
        if (p := _.ptr) return unsafe { p[0.._.len] };
        return [];
    }

    fn moveToArena(move _, arena: *Arena): TableVec<T> {
        const src = _.asSlice();
        if (src.len == 0) return TableVec<T>{ owned: false };
        const copied = arena.copySlice<T>(src);
        return TableVec<T>{ ptr: copied.ptr, len: copied.len, cap: copied.len, owned: false };
    }

    ~init() {
        if (_.owned && _.cap > 0) { if (p := _.ptr) { unsafe { std.heap.page_allocator.free(p[0.._.cap]); } } }
        _.ptr = null; _.len = 0; _.cap = 0;
    }
}

fn isSortedByFirst(items: auto): bool {
    let i: usize = 1;
    while (i < items.len) : (i += 1) { if (items[i].first < items[i - 1].first) return false; }
    return true;
}

fn sortByFirst(items: auto) {
    if (items.len <= 1 || isSortedByFirst(items)) return;
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const cur = items[i]; let j = i;
        while (j > 0 && cur.first < items[j - 1].first) : (j -= 1) items[j] = items[j - 1];
        items[j] = cur;
    }
}

fn isSortedScalar(items: auto): bool {
    let i: usize = 1;
    while (i < items.len) : (i += 1) { if (items[i] < items[i - 1]) return false; }
    return true;
}

fn sortScalar(items: auto) {
    if (items.len <= 1 || isSortedScalar(items)) return;
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const cur = items[i]; let j = i;
        while (j > 0 && cur < items[j - 1]) : (j -= 1) items[j] = items[j - 1];
        items[j] = cur;
    }
}

fn isSortedByFn(items: auto): bool {
    let i: usize = 1;
    while (i < items.len) : (i += 1) { if (items[i].function < items[i - 1].function) return false; }
    return true;
}

fn sortByFn(items: auto) {
    if (items.len <= 1 || isSortedByFn(items)) return;
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const cur = items[i]; let j = i;
        while (j > 0 && cur.function < items[j - 1].function) : (j -= 1) items[j] = items[j - 1];
        items[j] = cur;
    }
}

fn storeLess(a: SymbolStore, b: SymbolStore): bool { return a.symbol < b.symbol || (a.symbol == b.symbol && a.target < b.target); }
fn privateNameLess(a: PrivateName, b: PrivateName): bool { return a.class_id < b.class_id || (a.class_id == b.class_id && a.first_member < b.first_member); }

pub struct RuntimeDeclarations {
    goal_independent_redeclaration_count: u32 = 0,
    declared_symbols: TableVec<DeclSym> = TableVec<DeclSym>{}, inner_class_symbols: TableVec<ClassSym> = TableVec<ClassSym>{},
    own_bindings_of_decorated_classes: TableVec<SymSym> = TableVec<SymSym>{}, container_parameters: TableVec<ScopeSym> = TableVec<ScopeSym>{},
    names_taken_from_imports: TableVec<SymSym> = TableVec<SymSym>{}, exported_values: TableVec<SymSym> = TableVec<SymSym>{},
    own_scopes: TableVec<StmtScope> = TableVec<StmtScope>{}, annex_b_functions: TableVec<AnnexBFunction> = TableVec<AnnexBFunction>{},
    parameter_var_copies: TableVec<ParameterVarCopy> = TableVec<ParameterVarCopy>{}, import_default_symbols: TableVec<SymbolId> = TableVec<SymbolId>{},
    import_namespace_symbols: TableVec<SymbolId> = TableVec<SymbolId>{}, import_spec_symbols: TableVec<SymbolId> = TableVec<SymbolId>{},
    import_equals_symbols: TableVec<SymbolId> = TableVec<SymbolId>{}, symbol_scopes: TableVec<ScopeId> = TableVec<ScopeId>{},
    scope_units: TableVec<CodeUnit> = TableVec<CodeUnit>{}, valueless_symbols: TableVec<u64> = TableVec<u64>{},
    bound_without_export: TableVec<u64> = TableVec<u64>{}, binding_kinds: TableVec<BindingKind> = TableVec<BindingKind>{},
    early_redeclarations: TableVec<EarlyRedeclaration> = TableVec<EarlyRedeclaration>{}, parameters_with_function_of_body: TableVec<u64> = TableVec<u64>{},

    fn sort(*_) {
        sortByFirst(_.declared_symbols.asMutSlice()); sortByFirst(_.inner_class_symbols.asMutSlice());
        sortByFirst(_.own_bindings_of_decorated_classes.asMutSlice()); sortByFirst(_.container_parameters.asMutSlice());
        sortByFirst(_.names_taken_from_imports.asMutSlice()); sortByFirst(_.exported_values.asMutSlice());
        sortByFirst(_.own_scopes.asMutSlice()); sortByFn(_.annex_b_functions.asMutSlice()); sortByFn(_.parameter_var_copies.asMutSlice());
    }

    fn isSorted(): bool {
        return isSortedByFirst(_.declared_symbols.asSlice()) && isSortedByFirst(_.inner_class_symbols.asSlice())
            && isSortedByFirst(_.own_bindings_of_decorated_classes.asSlice()) && isSortedByFirst(_.container_parameters.asSlice())
            && isSortedByFirst(_.names_taken_from_imports.asSlice()) && isSortedByFirst(_.exported_values.asSlice())
            && isSortedByFirst(_.own_scopes.asSlice()) && isSortedByFn(_.annex_b_functions.asSlice()) && isSortedByFn(_.parameter_var_copies.asSlice());
    }

    fn intoArena(move _, arena: *Arena): RuntimeDeclarations {
        return RuntimeDeclarations{
            goal_independent_redeclaration_count: _.goal_independent_redeclaration_count,
            declared_symbols: _.declared_symbols.moveToArena(arena), inner_class_symbols: _.inner_class_symbols.moveToArena(arena),
            own_bindings_of_decorated_classes: _.own_bindings_of_decorated_classes.moveToArena(arena), container_parameters: _.container_parameters.moveToArena(arena),
            names_taken_from_imports: _.names_taken_from_imports.moveToArena(arena), exported_values: _.exported_values.moveToArena(arena),
            own_scopes: _.own_scopes.moveToArena(arena), annex_b_functions: _.annex_b_functions.moveToArena(arena),
            parameter_var_copies: _.parameter_var_copies.moveToArena(arena), import_default_symbols: _.import_default_symbols.moveToArena(arena),
            import_namespace_symbols: _.import_namespace_symbols.moveToArena(arena), import_spec_symbols: _.import_spec_symbols.moveToArena(arena),
            import_equals_symbols: _.import_equals_symbols.moveToArena(arena), symbol_scopes: _.symbol_scopes.moveToArena(arena),
            scope_units: _.scope_units.moveToArena(arena), valueless_symbols: _.valueless_symbols.moveToArena(arena),
            bound_without_export: _.bound_without_export.moveToArena(arena), binding_kinds: _.binding_kinds.moveToArena(arena),
            early_redeclarations: _.early_redeclarations.moveToArena(arena), parameters_with_function_of_body: _.parameters_with_function_of_body.moveToArena(arena),
        };
    }
}

pub struct RuntimeReferences {
    ident_bindings: TableVec<ExprBind> = TableVec<ExprBind>{}, initialized_bindings: TableVec<PatBind> = TableVec<PatBind>{},
    exported_bindings: TableVec<ExportBind> = TableVec<ExportBind>{}, entity_root_bindings: TableVec<ImportEqBind> = TableVec<ImportEqBind>{},
    redeclared_commonjs_variables: TableVec<SymCjs> = TableVec<SymCjs>{}, unbound_name_stores: TableVec<ExprStore> = TableVec<ExprStore>{},
    dynamic_ident_lookups: TableVec<ExprScope> = TableVec<ExprScope>{}, dynamic_declarator_lookups: TableVec<PatScope> = TableVec<PatScope>{},
    eval_scopes: TableVec<ExprEval> = TableVec<ExprEval>{}, jump_targets: TableVec<StmtPair> = TableVec<StmtPair>{},
    stores: TableVec<SymbolStore> = TableVec<SymbolStore>{}, implicit_references: TableVec<ImplicitReference> = TableVec<ImplicitReference>{},
    ident_binding_runs: TableVec<u32> = TableVec<u32>{}, evaluated_idents: TableVec<u64> = TableVec<u64>{},
    eval_visible_symbols: TableVec<u64> = TableVec<u64>{}, idents_behind_eval_variables: TableVec<u64> = TableVec<u64>{},
    symbols_named_by_exports: TableVec<u64> = TableVec<u64>{}, store_targets: TableVec<u64> = TableVec<u64>{},

    fn sort(*_) {
        sortByFirst(_.ident_bindings.asMutSlice()); sortByFirst(_.initialized_bindings.asMutSlice());
        sortByFirst(_.exported_bindings.asMutSlice()); sortByFirst(_.entity_root_bindings.asMutSlice());
        sortByFirst(_.redeclared_commonjs_variables.asMutSlice()); sortByFirst(_.unbound_name_stores.asMutSlice());
        sortByFirst(_.dynamic_ident_lookups.asMutSlice()); sortByFirst(_.dynamic_declarator_lookups.asMutSlice());
        sortByFirst(_.eval_scopes.asMutSlice()); sortByFirst(_.jump_targets.asMutSlice());
        let st = _.stores.asMutSlice();
        let i: usize = 1;
        while (i < st.len) : (i += 1) {
            const cur = st[i]; let j = i;
            while (j > 0 && storeLess(cur, st[j - 1])) : (j -= 1) st[j] = st[j - 1];
            st[j] = cur;
        }
        let im = _.implicit_references.asMutSlice();
        let k: usize = 1;
        while (k < im.len) : (k += 1) {
            const cur = im[k]; const ord = implicitReferenceOrder(cur); let j = k;
            while (j > 0 && ord.lessThan(implicitReferenceOrder(im[j - 1]))) : (j -= 1) im[j] = im[j - 1];
            im[j] = cur;
        }
    }

    fn isSorted(): bool {
        if (!isSortedByFirst(_.ident_bindings.asSlice()) || !isSortedByFirst(_.initialized_bindings.asSlice())
            || !isSortedByFirst(_.exported_bindings.asSlice()) || !isSortedByFirst(_.entity_root_bindings.asSlice())
            || !isSortedByFirst(_.redeclared_commonjs_variables.asSlice()) || !isSortedByFirst(_.unbound_name_stores.asSlice())
            || !isSortedByFirst(_.dynamic_ident_lookups.asSlice()) || !isSortedByFirst(_.dynamic_declarator_lookups.asSlice())
            || !isSortedByFirst(_.eval_scopes.asSlice()) || !isSortedByFirst(_.jump_targets.asSlice())) return false;
        const st = _.stores.asSlice();
        let i: usize = 1;
        while (i < st.len) : (i += 1) { if (storeLess(st[i], st[i - 1])) return false; }
        const im = _.implicit_references.asSlice();
        let k: usize = 1;
        while (k < im.len) : (k += 1) { if (implicitReferenceOrder(im[k]).lessThan(implicitReferenceOrder(im[k - 1]))) return false; }
        return true;
    }

    fn intoArena(move _, arena: *Arena): RuntimeReferences {
        return RuntimeReferences{
            ident_bindings: _.ident_bindings.moveToArena(arena), initialized_bindings: _.initialized_bindings.moveToArena(arena),
            exported_bindings: _.exported_bindings.moveToArena(arena), entity_root_bindings: _.entity_root_bindings.moveToArena(arena),
            redeclared_commonjs_variables: _.redeclared_commonjs_variables.moveToArena(arena), unbound_name_stores: _.unbound_name_stores.moveToArena(arena),
            dynamic_ident_lookups: _.dynamic_ident_lookups.moveToArena(arena), dynamic_declarator_lookups: _.dynamic_declarator_lookups.moveToArena(arena),
            eval_scopes: _.eval_scopes.moveToArena(arena), jump_targets: _.jump_targets.moveToArena(arena),
            stores: _.stores.moveToArena(arena), implicit_references: _.implicit_references.moveToArena(arena),
            ident_binding_runs: _.ident_binding_runs.moveToArena(arena), evaluated_idents: _.evaluated_idents.moveToArena(arena),
            eval_visible_symbols: _.eval_visible_symbols.moveToArena(arena), idents_behind_eval_variables: _.idents_behind_eval_variables.moveToArena(arena),
            symbols_named_by_exports: _.symbols_named_by_exports.moveToArena(arena), store_targets: _.store_targets.moveToArena(arena),
        };
    }
}

pub struct PrivateNames {
    references: TableVec<ExprPriv> = TableVec<ExprPriv>{}, members: TableVec<MemberPriv> = TableVec<MemberPriv>{},
    names: TableVec<PrivateName> = TableVec<PrivateName>{},

    fn sort(*_) {
        sortByFirst(_.references.asMutSlice()); sortByFirst(_.members.asMutSlice());
        let ns = _.names.asMutSlice();
        let i: usize = 1;
        while (i < ns.len) : (i += 1) {
            const cur = ns[i]; let j = i;
            while (j > 0 && privateNameLess(cur, ns[j - 1])) : (j -= 1) ns[j] = ns[j - 1];
            ns[j] = cur;
        }
    }

    fn isSorted(): bool {
        if (!isSortedByFirst(_.references.asSlice()) || !isSortedByFirst(_.members.asSlice())) return false;
        const ns = _.names.asSlice();
        let i: usize = 1;
        while (i < ns.len) : (i += 1) { if (privateNameLess(ns[i], ns[i - 1])) return false; }
        return true;
    }

    fn intoArena(move _, arena: *Arena): PrivateNames {
        return PrivateNames{ references: _.references.moveToArena(arena), members: _.members.moveToArena(arena), names: _.names.moveToArena(arena) };
    }
}

pub struct BindingStabilities {
    initialized_first: TableVec<SymbolId> = TableVec<SymbolId>{}, stabilities: TableVec<BindingStability> = TableVec<BindingStability>{},
    initializers: TableVec<Decl?> = TableVec<Decl?>{},
    fn sort(*_) { sortScalar(_.initialized_first.asMutSlice()); }
    fn isSorted(): bool { return isSortedScalar(_.initialized_first.asSlice()); }
    fn intoArena(move _, arena: *Arena): BindingStabilities {
        return BindingStabilities{ initialized_first: _.initialized_first.moveToArena(arena), stabilities: _.stabilities.moveToArena(arena), initializers: _.initializers.moveToArena(arena) };
    }
}

pub struct RuntimeTables {
    goal: ModuleGoal = .Script,
    depends_on_sloppy_mode: bool = false, file_uses_arguments: bool = false,
    import_meta_may_be_modified: bool = false, writes_import_meta_path: bool = false,
    may_name_own_require: bool = false, may_name_own_path: bool = false,
    may_require_get_members: OnceLock<bool> = OnceLock<bool>{}, lets_made_requires_out_of_sight: OnceLock<bool> = OnceLock<bool>{},
    redeclared_own_require: OnceLock<SymbolId?> = OnceLock<SymbolId?>{}, redeclared_own_module: OnceLock<SymbolId?> = OnceLock<SymbolId?>{},
    hoists_top_level_variables: bool = false, jsx_paths: [2]Atom? = [null, null],
    first_appended_symbol: u32 = 0, appended_symbol_end: u32 = 0,
    declarations: RuntimeDeclarations = RuntimeDeclarations{}, references: RuntimeReferences = RuntimeReferences{},
    private_names: PrivateNames = PrivateNames{}, stability: BindingStabilities = BindingStabilities{},
    field_initializer_scopes: TableVec<MemberScope> = TableVec<MemberScope>{}, early_error_redeclarations: TableVec<u32> = TableVec<u32>{},
    strict_scopes: TableVec<u64> = TableVec<u64>{}, variables_stored_by_functions_of_blocks: TableVec<u64> = TableVec<u64>{},
    function_flags: TableVec<FunctionFlags> = TableVec<FunctionFlags>{},

    fn sort(*_) {
        _.declarations.sort(); _.references.sort(); _.private_names.sort(); _.stability.sort();
        sortByFirst(_.field_initializer_scopes.asMutSlice()); sortScalar(_.early_error_redeclarations.asMutSlice());
    }

    fn isSorted(): bool {
        return _.declarations.isSorted() && _.references.isSorted() && _.private_names.isSorted()
            && _.stability.isSorted() && isSortedByFirst(_.field_initializer_scopes.asSlice())
            && isSortedScalar(_.early_error_redeclarations.asSlice());
    }

    fn intoArena(move _, arena: *Arena): RuntimeTables {
        return RuntimeTables{
            goal: _.goal, depends_on_sloppy_mode: _.depends_on_sloppy_mode, file_uses_arguments: _.file_uses_arguments,
            import_meta_may_be_modified: _.import_meta_may_be_modified, writes_import_meta_path: _.writes_import_meta_path,
            may_name_own_require: _.may_name_own_require, may_name_own_path: _.may_name_own_path,
            may_require_get_members: _.may_require_get_members, lets_made_requires_out_of_sight: _.lets_made_requires_out_of_sight,
            redeclared_own_require: _.redeclared_own_require, redeclared_own_module: _.redeclared_own_module,
            hoists_top_level_variables: _.hoists_top_level_variables, jsx_paths: _.jsx_paths,
            first_appended_symbol: _.first_appended_symbol, appended_symbol_end: _.appended_symbol_end,
            declarations: _.declarations.intoArena(arena), references: _.references.intoArena(arena),
            private_names: _.private_names.intoArena(arena), stability: _.stability.intoArena(arena),
            field_initializer_scopes: _.field_initializer_scopes.moveToArena(arena), early_error_redeclarations: _.early_error_redeclarations.moveToArena(arena),
            strict_scopes: _.strict_scopes.moveToArena(arena), variables_stored_by_functions_of_blocks: _.variables_stored_by_functions_of_blocks.moveToArena(arena),
            function_flags: _.function_flags.moveToArena(arena),
        };
    }
}

pub struct RuntimeBindings {
    tables: RuntimeTables? = null,
    fn isComputed(): bool { return _.tables != null; }
    fn clear(*_) { _.tables = null; }
    fn moveToArena(*_, arena: *Arena): RuntimeBindings {
        if (tbl := _.tables) { _.tables = null; return RuntimeBindings{ tables: tbl.intoArena(arena) }; }
        return RuntimeBindings{ tables: null };
    }
    fn share(): RuntimeBindings { std.debug.assert(!_.isComputed()); return RuntimeBindings{ tables: null }; }
}
