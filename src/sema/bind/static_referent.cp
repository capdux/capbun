// Source: bun-v1.5.0 src/sema/bind/static_referent.rs | Eco: standalone
//! Static referent types, member store tables, and context interface for expression/export resolution.

pub type Atom = u32;
pub type FileId = u32;
pub type SymbolId = u32;
pub type ExprId = u32;
pub type CallId = u32;
pub type FnId = u32;
pub type BuiltinId = u32;
pub type ModuleId = u32;
pub type ClassRef = u64;
pub type FunctionRef = u64;
pub type BindingStability = u8;

pub struct Sym { file: FileId, id: SymbolId }
pub enum ReferentCertainty: u8 { Expected = 0, Proven = 1 }
pub union(enum) NamespaceReferent { Module: ModuleId, Declared: Sym }

pub union(enum) UnknownReferent {
    NotAReference, FreeName, DynamicScope, NotCompiled, UnstableBinding: BindingStability,
    OpaqueInitializer, DecoratedClass, UnlinkedImport, MemberOfValue, MissingMember, Cycle,
}

pub union(enum) StaticReferent {
    Class: ClassRef,
    Function: FunctionRef,
    Builtin: BuiltinId,
    Namespace: NamespaceReferent,
    Unknown: UnknownReferent,
}

pub struct ResolvedReferent { referent: StaticReferent, certainty: ReferentCertainty }
pub struct CommonJsExport { file: FileId, name: Atom? }

pub union(enum) LinkedBinding {
    ExportOfCommonJs: CommonJsExport,
    Binding: Sym,
    Namespace: ModuleId,
    Builtin: BuiltinId,
    Unknown,
}

pub struct InnerExportsRef { file: FileId, body: FnId }

pub union(enum) LoadedValue {
    Namespace: ModuleId,
    DefaultExport: FileId,
    ModuleExports: FileId,
    /// The exports of a module whose body is a function of the file.
    InnerExports: InnerExportsRef,
}

pub struct MemberAssignment { holder: SymbolId, name: Atom, target: ExprId, value: ExprId }
pub struct MemberCopy { holder: SymbolId, call: CallId }
pub struct LongLiteralValue { hash: u64, value: ExprId? }

pub struct MemberStores {
    assignments: []MemberAssignment = [],
    copies: []MemberCopy = [],
    values_in_long_literals: ([]LongLiteralValue)? = null,
    owns_memory: bool = false,

    ~init() {
        if (!_.owns_memory) return;
        unsafe {
            if (_.assignments.len > 0) std.heap.c_allocator.free(_.assignments);
            if (_.copies.len > 0) std.heap.c_allocator.free(_.copies);
            if (vals := _.values_in_long_literals) {
                if (vals.len > 0) std.heap.c_allocator.free(vals);
            }
        }
        _.assignments = [];
        _.copies = [];
        _.values_in_long_literals = null;
        _.owns_memory = false;
    }
}

pub struct StarSources {
    items: [4]FileId = [0, 0, 0, 0],
    len: usize = 0,
    fn slice(): []const FileId { return _.items[0.._.len]; }
}

pub type OptBuiltin = BuiltinId?;
pub type OptLoaded = LoadedValue?;
pub type OptExpr = ExprId?;
pub type OptLinked = LinkedBinding?;
pub type OptU32 = u32?;
pub type OptMemberStoresPtr = (*const MemberStores!)?;

pub const BuiltinOfExprFn = *const fn (*!?, FileId, ExprId) OptBuiltin;
pub const BuiltinMemberFn = *const fn (*!?, BuiltinId, Atom) OptBuiltin;
pub const LinkedBindingFn = *const fn (*!?, FileId, SymbolId) LinkedBinding;
pub const ModuleExportFn = *const fn (*!?, ModuleId, Atom) LinkedBinding;
pub const LoadedValueFn = *const fn (*!?, FileId, ExprId) OptLoaded;
pub const MayReplaceEvalFn = *const fn (*!?) bool;
pub const InnerExportFn = *const fn (*!?, FileId, FnId, Atom?) OptExpr;
pub const BeginsInnerExportsFn = *const fn (*!?, FileId, SymbolId) bool;
pub const InteropArgFn = *const fn (*!?, FileId, ExprId) OptExpr;
pub const ForwardedExportFn = *const fn (*!?, FileId, Atom) OptLinked;
pub const StarSourcesFn = *const fn (*!?, FileId) StarSources;
pub const IsDeadStoreFn = *const fn (*!?, FileId, ExprId) bool;
pub const CopiedPropsTargetFn = *const fn (*!?, BuiltinId) OptU32;
pub const MemberStoresPtrFn = *const fn (*!?, FileId) OptMemberStoresPtr;

pub struct ReferentContext {
    ctx: *!? = null,
    builtin_of_expression_fn: BuiltinOfExprFn,
    builtin_member_fn: BuiltinMemberFn,
    linked_binding_fn: LinkedBindingFn,
    module_export_fn: ModuleExportFn,
    loaded_value_fn: LoadedValueFn,
    may_replace_evaluators_fn: MayReplaceEvalFn? = null,
    inner_export_fn: InnerExportFn? = null,
    begins_with_inner_exports_fn: BeginsInnerExportsFn? = null,
    interop_argument_fn: InteropArgFn? = null,
    forwarded_export_fn: ForwardedExportFn? = null,
    star_sources_fn: StarSourcesFn? = null,
    is_dead_store_fn: IsDeadStoreFn,
    find_target_of_copied_properties_fn: CopiedPropsTargetFn? = null,
    member_stores_fn: MemberStoresPtrFn? = null,

    pub fn builtinOfExpression(file: FileId, expr: ExprId): BuiltinId? {
        return _.builtin_of_expression_fn(_.ctx, file, expr);
    }

    pub fn builtinMember(holder: BuiltinId, name: Atom): BuiltinId? {
        return _.builtin_member_fn(_.ctx, holder, name);
    }

    pub fn linkedBinding(file: FileId, imp: SymbolId): LinkedBinding {
        return _.linked_binding_fn(_.ctx, file, imp);
    }

    pub fn moduleExport(module: ModuleId, name: Atom): LinkedBinding {
        return _.module_export_fn(_.ctx, module, name);
    }

    pub fn loadedValue(file: FileId, call: ExprId): LoadedValue? {
        return _.loaded_value_fn(_.ctx, file, call);
    }

    pub fn mayReplaceEvaluators(): bool {
        if (f := _.may_replace_evaluators_fn) return f(_.ctx);
        return false;
    }

    pub fn innerExport(file: FileId, body: FnId, name: Atom?): ExprId? {
        if (f := _.inner_export_fn) return f(_.ctx, file, body, name);
        return null;
    }

    pub fn beginsWithInnerExports(file: FileId, variable: SymbolId): bool {
        if (f := _.begins_with_inner_exports_fn) return f(_.ctx, file, variable);
        return false;
    }

    pub fn interopArgument(file: FileId, call: ExprId): ExprId? {
        if (f := _.interop_argument_fn) return f(_.ctx, file, call);
        return null;
    }

    pub fn forwardedExport(file: FileId, name: Atom): LinkedBinding? {
        if (f := _.forwarded_export_fn) return f(_.ctx, file, name);
        return null;
    }

    pub fn starSources(file: FileId): StarSources {
        if (f := _.star_sources_fn) return f(_.ctx, file);
        return StarSources{};
    }

    pub fn isDeadStore(file: FileId, target: ExprId): bool {
        return _.is_dead_store_fn(_.ctx, file, target);
    }

    pub fn findTargetOfCopiedProperties(b: BuiltinId): u32? {
        if (f := _.find_target_of_copied_properties_fn) return f(_.ctx, b);
        return null;
    }

    pub fn memberStores(file: FileId): (*const MemberStores!)? {
        if (f := _.member_stores_fn) return f(_.ctx, file);
        return null;
    }
}

pub const IndexMemberStoresFn = *const fn (*const ReferentContext!, FileId) MemberStores;
pub const ResolveExprFn = *const fn (*const ReferentContext!, FileId, ExprId) ResolvedReferent;
pub const ResolveExportFn = *const fn (*const ReferentContext!, FileId, Atom, Atom?) ResolvedReferent;
pub const ResolveSymbolFn = *const fn (*const ReferentContext!, Sym) ResolvedReferent;

pub struct ReferentWalker {
    index_member_stores_fn: IndexMemberStoresFn,
    resolve_expression_fn: ResolveExprFn,
    resolve_export_fn: ResolveExportFn,
    resolve_symbol_fn: ResolveSymbolFn,

    pub fn indexMemberStores(context: ReferentContext, file: FileId): MemberStores {
        return _.index_member_stores_fn(unsafe { &context }, file);
    }

    pub fn staticReferent(context: ReferentContext, file: FileId, expr: ExprId): ResolvedReferent {
        return _.resolve_expression_fn(unsafe { &context }, file, expr);
    }

    pub fn exportReferent(context: ReferentContext, file: FileId, name: Atom, member: Atom?): ResolvedReferent {
        return _.resolve_export_fn(unsafe { &context }, file, name, member);
    }

    pub fn symbolReferent(context: ReferentContext, symbol: Sym): ResolvedReferent {
        return _.resolve_symbol_fn(unsafe { &context }, symbol);
    }
}
