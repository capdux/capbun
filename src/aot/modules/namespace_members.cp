// Source: bun-v1.5.0 src/aot/modules/namespace_members.rs | Eco: decouple

import builtins_id from "../builtins/id.cp";
import ir_gen from "../ir/generated.cp";
import load_proj from "../load/project.cp";
import bindings_mod from "./bindings.cp";
import failures_mod from "./failures.cp";
import interop_mod from "./interop.cp";
import order_mod from "./order.cp";
pub const RuntimeModule = builtins_id.RuntimeModule;
pub const BuiltinId = builtins_id.BuiltinId;
pub const ModuleRequestKind = ir_gen.ModuleRequestKind;
pub const FileId = load_proj.FileId;
pub const ModuleRef = failures_mod.ModuleRef;
pub const ImportPhase = interop_mod.ImportPhase;
pub const ModuleKind = interop_mod.ModuleKind;
pub const AccessedModule = bindings_mod.AccessedModule;
pub const AnswerMember = bindings_mod.AnswerMember;
pub const CopiedExports = bindings_mod.CopiedExports;
pub const Holder = bindings_mod.Holder;
pub const ImportBinding = bindings_mod.ImportBinding;
pub const ShownNames = bindings_mod.ShownNames;
pub const Sym = bindings_mod.Sym;
pub const View = bindings_mod.View;
pub const PlannedSite = order_mod.PlannedSite;
pub const SiteKey = order_mod.SiteKey;
pub const SitePosition = order_mod.SitePosition;
pub const InnerModuleKind = order_mod.InnerModuleKind;
pub const Atom = u32;
pub const SymbolId = u32;
pub const ExprId = u32;
pub const StmtId = u32;
pub const FnId = u32;
pub const PatId = u32;
pub const PropId = u32;
pub const VarDeclId = u32;
pub const CallId = u32;
pub const NONE_ID: u32 = 0xFFFF_FFFF;
pub const KNOWN_ES_MODULE: Atom = 1;
pub const KNOWN_DEFAULT: Atom = 2;
const empty_ctx: void = undefined;
pub enum KnownMarker: u8 { Present = 0, Absent = 1, }
pub union(enum) Member { Binding: Sym, Marker: KnownMarker, Undefined: void, }
pub struct SyntheticBindingData { module: ModuleRef, name: Atom, }
pub struct CapturedBuiltinBindingData { member: BuiltinId, }
pub union(enum) PendingBinding { Bound: ImportBinding, Synthetic: SyntheticBindingData, CapturedBuiltin: CapturedBuiltinBindingData, }
pub union(enum) NamedMember { Binding: PendingBinding, Fixed: Member, }
pub enum CopyKind: u8 {
    Marked = 0,
    Unmarked = 1,
    Star = 2,
    DefaultAlone = 3,
    static fn of(copy: CopiedExports): CopyKind {
        if (copy.has_marker) return .Marked;
        if (copy.passes_marked_answer_on) return .Star;
        if (copy.wraps_unmarked_answer) return .DefaultAlone;
        return .Unmarked;
    }
}
pub struct CopyStandsFor { module: ModuleRef, kind: CopyKind, }
pub union(enum) StandsFor {
    ImportedNamespace: ModuleRef,
    RequiredNamespace: ModuleRef,
    Exports: ModuleRef,
    Copy: CopyStandsFor,
    fn module(): ModuleRef {
        return switch (_) { .ImportedNamespace m => m, .RequiredNamespace m => m, .Exports m => m, .Copy c => c.module, };
    }
    fn isNamespace(): bool {
        return switch (_) { .ImportedNamespace, .RequiredNamespace => true, .Exports, .Copy => false, };
    }
    fn isExportsOrCopy(): bool {
        return switch (_) { .Exports, .Copy => true, .ImportedNamespace, .RequiredNamespace => false, };
    }
    fn isAnswer(): bool {
        return switch (_) { .Exports, .RequiredNamespace => true, .ImportedNamespace, .Copy => false, };
    }
}
struct Root { symbol: SymbolId, stands_for: StandsFor, holder: u32?, }
fn lessThanRoot(ctx: void, a: Root, b: Root): bool { * = ctx; return a.symbol < b.symbol; }
fn lessThanHolder(ctx: void, a: Holder, b: Holder): bool { * = ctx; return a.symbol < b.symbol; }
fn lessThanU32(ctx: void, a: u32, b: u32): bool { * = ctx; return a < b; }
fn binarySearchU32(slice: []const u32, target: u32): usize? {
    let lo: usize = 0;
    let hi: usize = slice.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (slice[mid] == target) return mid;
        if (slice[mid] < target) { lo = mid + 1; } else { hi = mid; }
    }
    return null;
}
pub struct GetterKey {
    symbol: SymbolId,
    name: Atom,
    fn eql(other: GetterKey): bool { return _.symbol == other.symbol && _.name == other.name; }
}
pub struct GetterEntry { key: GetterKey, end: u32, returned: SymbolId?, }
pub struct RedefinableEntry { symbol: SymbolId, filled_expr: ExprId, }
pub struct NameReturnPair { name: Atom, returned: SymbolId?, }
pub struct HelperNamesList {
    symbol: SymbolId,
    items: std.array_list.Managed(NameReturnPair),
    static fn init(allocator: std.mem.Allocator, symbol: SymbolId): HelperNamesList {
        return HelperNamesList{ symbol: symbol, items: std.array_list.Managed(NameReturnPair).init(allocator), };
    }
    ~init() { _.items.deinit(); }
}
struct NamespacesOfHelpers {
    getters: std.array_list.Managed(GetterEntry),
    /// The calls that fill objects whose getters may be defined again.
    redefinable: std.array_list.Managed(RedefinableEntry),
    /// In the order of their keys.
    names: std.array_list.Managed(HelperNamesList),
    static fn init(allocator: std.mem.Allocator): NamespacesOfHelpers {
        return NamespacesOfHelpers{
            getters: std.array_list.Managed(GetterEntry).init(allocator),
            redefinable: std.array_list.Managed(RedefinableEntry).init(allocator),
            names: std.array_list.Managed(HelperNamesList).init(allocator),
        };
    }
    ~init() {
        _.getters.deinit();
        _.redefinable.deinit();
        for (*entry of _.names.items) entry.~init();
        _.names.deinit();
    }
    fn insertGetter(*_, symbol: SymbolId, name: Atom, end: u32, returned: SymbolId?)! {
        const key = GetterKey{ symbol: symbol, name: name };
        for (*entry of _.getters.items) {
            if (entry.key.eql(key)) { entry.end = end; entry.returned = null; return; }
        }
        _.getters.append(GetterEntry{ key: key, end: end, returned: returned })?;
    }
    fn getGetter(symbol: SymbolId, name: Atom): GetterEntry? {
        const key = GetterKey{ symbol: symbol, name: name };
        for (entry of _.getters.items) { if (entry.key.eql(key)) return entry; }
        return null;
    }
    fn insertRedefinable(*_, symbol: SymbolId, filled_expr: ExprId)! {
        for (*entry of _.redefinable.items) {
            if (entry.symbol == symbol) { entry.filled_expr = filled_expr; return; }
        }
        _.redefinable.append(RedefinableEntry{ symbol: symbol, filled_expr: filled_expr })?;
    }
    fn getRedefinable(symbol: SymbolId): ExprId? {
        for (entry of _.redefinable.items) { if (entry.symbol == symbol) return entry.filled_expr; }
        return null;
    }
    fn getNamesIndex(symbol: SymbolId): usize? {
        let i: usize = 0;
        while (i < _.names.items.len) : (i += 1) { if (_.names.items[i].symbol == symbol) return i; }
        return null;
    }
    fn insertNames(*_, allocator: std.mem.Allocator, symbol: SymbolId, found: []const NameReturnPair)! {
        if (idx := _.getNamesIndex(symbol)) { _.names.items[idx].items.clearRetainingCapacity(); _.names.items[idx].items.appendSlice(found)?; return; }
        let list = HelperNamesList.init(allocator, symbol);
        errdefer list.~init();
        list.items.appendSlice(found)?;
        _.names.append(move list)?;
    }
}
pub enum HelperShape: u8 {
    ExportDefinesGetters = 0,
    ExportDefinesGettersAndBoundSetters = 1,
    ExportDefinesConfigurableGetters = 2,
    ImportStar = 3,
    ImportDefault = 4,
    ToEsModuleShowsUnmarkedValueAsDefault = 5,
    ToEsModuleShowsValueWithoutDefaultAsDefault = 6,
    ImportStarAnswersMarkedValueOrBindsItsEnumerableNames = 7,
    ImportStarAnswersMarkedValueOrBindsItsOwnNames = 8,
    ImportDefaultAnswersMarkedValueOrWrapsIt = 9,
    CreateBindingCopiesValue = 10,
    Other = 11,
}
pub enum HelperKind: u8 { ImportStar = 0, ImportDefault = 1, Other = 2, }
pub union(enum) KnownReference { Helper: SymbolId, Global: void, Loaded: void, Holder: void, }
pub struct KnownFunctionInfo { shape: HelperShape, helper_kind: HelperKind, references: []const KnownReference, }
pub enum Chain: u8 { No = 0, Optional = 1, }
pub enum PropKind: u8 { Init = 0, Method = 1, Spread = 2, Other = 3, }
pub union(enum) PropKey { Name: Atom, Other: void, }
pub union(enum) MemberKey { Name: Atom, PrivateName: Atom, Computed: ExprId, }
pub struct MemberKeyInfo { object: ExprId, key: MemberKey, }
pub enum FnKind: u8 { Arrow = 0, Other = 1, }
pub enum VarKind: u8 { Var = 0, Let = 1, Const = 2, Using = 3, AwaitUsing = 4, }
pub enum BinOp: u8 { And = 0, EqEq = 1, NotEq = 2, EqEqEq = 3, NotEqEq = 4, Other = 5, }
pub enum UnOp: u8 { Not = 0, Delete = 1, Other = 2, }
pub struct CallInfo { callee: ExprId, chain: Chain, args: []const ExprId, }
pub struct PropInfo { kind: PropKind, key: PropKey, value: ExprId, is_proto_setter: bool, }
pub struct PatPropInfo { key: PropKey, is_rest: bool, }
pub struct FnInfo { kind: FnKind, params_empty: bool, is_async_or_gen: bool, expr_body: ExprId?, }
pub struct VarDeclInfo { kind: VarKind, pat: PatId, init_expr: ExprId, }
pub struct AssignInfo { has_op: bool, target: ExprId, value: ExprId, }
pub struct BinaryInfo { op: BinOp, left: ExprId, right: ExprId, }
pub struct CondInfo { test_expr: ExprId, yes: ExprId, no: ExprId, }
pub union(enum) NsExprKind {
    Ident: void,
    Object: []const PropId,
    Call: CallId,
    TaggedTemplate: CallId,
    Fn: FnId,
    Dot: Chain,
    Index: Chain,
    Assign: AssignInfo,
    Binary: BinaryInfo,
    Cond: CondInfo,
    Unary: UnOp,
    Other: void,
}
pub union(enum) NsStmtKind {
    Var: []const VarDeclId,
    Expr: ExprId,
    IfTest: ExprId,
    WhileTest: ExprId,
    DoWhileTest: ExprId,
    ForTest: ExprId,
    Other: void,
}
pub union(enum) NsPatKind { Ident: void, Object: []const PatPropInfo, Other: void, }
pub union(enum) NsBinding { Symbol: SymbolId, Other: void, }
pub union(enum) NsParent { None: void, Expr: ExprId, VarInit: VarDeclId, Stmt: StmtId, Other: void, }
pub union(enum) FoldedConstant { Undefined: void, Null: void, Boolean: bool, Number: f64, Other: void, }
pub enum DecisionKind: u8 { Unknown = 0, Known = 1, }
pub enum InitialState: u8 { Undefined = 0, Other = 1, }
pub struct ResolvedNameResult { ok: bool, binding: PendingBinding, has_mock_guard: bool, }
pub struct SymbolBindingPair { symbol: SymbolId, binding: PendingBinding, }
pub struct UnreadSiteEntry { call: ExprId, is_stmt: bool, }
pub struct DestructuredHolderEntry { reference: ExprId, symbol: SymbolId, module: ModuleRef, }
pub struct AccessedEntry { member: ExprId, accessed: AccessedModule, }
pub struct SpreadNamePair { name: Atom, symbol: SymbolId, }
pub struct NamespaceSpreadEntry {
    spread: ExprId,
    names: std.array_list.Managed(SpreadNamePair),
    ~init() { _.names.deinit(); }
}
pub struct FixedMemberEntry { member: ExprId, module: ModuleRef, fixed: Member, }
pub struct AnswerMemberEntry { member: ExprId, answer: AnswerMember, }
pub struct NameOnAnswerEntry {
    holder: SymbolId,
    name: Atom,
    fn eql(other: NameOnAnswerEntry): bool { return _.holder == other.holder && _.name == other.name; }
}
pub struct CopyCallThroughEntry { holder: SymbolId, module: ModuleRef, name: Atom, }
pub struct NamedMemberEntry { module: ModuleRef, name: Atom, found: NamedMember, }
pub struct MemberBindingEntry { member: ExprId, binding: PendingBinding, }
pub struct CalledMemberEntry { module: ModuleRef, owner: ModuleRef, name: Atom, }
pub struct CalledNsMemberEntry { module: ModuleRef, name: Atom, }
fn lessThanUnreadSite(ctx: void, a: UnreadSiteEntry, b: UnreadSiteEntry): bool { * = ctx; return a.call < b.call; }
fn lessThanDestructuredHolder(ctx: void, a: DestructuredHolderEntry, b: DestructuredHolderEntry): bool { * = ctx; return a.reference < b.reference; }
fn lessThanAccessed(ctx: void, a: AccessedEntry, b: AccessedEntry): bool { * = ctx; return a.member < b.member; }
fn lessThanSpread(ctx: void, a: NamespaceSpreadEntry, b: NamespaceSpreadEntry): bool { * = ctx; return a.spread < b.spread; }
fn lessThanFixedMember(ctx: void, a: FixedMemberEntry, b: FixedMemberEntry): bool { * = ctx; return a.member < b.member; }
fn lessThanAnswerMember(ctx: void, a: AnswerMemberEntry, b: AnswerMemberEntry): bool { * = ctx; return a.member < b.member; }
fn lessThanNameOnAnswer(ctx: void, a: NameOnAnswerEntry, b: NameOnAnswerEntry): bool { * = ctx; return a.holder < b.holder; }
pub struct FileImportsState {
    bindings: std.array_list.Managed(SymbolBindingPair),
    holders: std.array_list.Managed(Holder),
    unread_sites: std.array_list.Managed(UnreadSiteEntry),
    destructured_holders: std.array_list.Managed(DestructuredHolderEntry),
    accessed: std.array_list.Managed(AccessedEntry),
    namespaces_spread: std.array_list.Managed(NamespaceSpreadEntry),
    fixed_members: std.array_list.Managed(FixedMemberEntry),
    answer_members: std.array_list.Managed(AnswerMemberEntry),
    names_read_on_answers: std.array_list.Managed(NameOnAnswerEntry),
    copies_called_through: std.array_list.Managed(CopyCallThroughEntry),
    named_members: std.array_list.Managed(NamedMemberEntry),
    members: std.array_list.Managed(MemberBindingEntry),
    called_members: std.array_list.Managed(CalledMemberEntry),
    called_namespace_members: std.array_list.Managed(CalledNsMemberEntry),
    namespace_values: std.array_list.Managed(ModuleRef),
    exports_values: std.array_list.Managed(ModuleRef),
    namespaces_handed_out: std.array_list.Managed(ModuleRef),
    static fn init(allocator: std.mem.Allocator): FileImportsState {
        return FileImportsState{
            bindings: std.array_list.Managed(SymbolBindingPair).init(allocator),
            holders: std.array_list.Managed(Holder).init(allocator),
            unread_sites: std.array_list.Managed(UnreadSiteEntry).init(allocator),
            destructured_holders: std.array_list.Managed(DestructuredHolderEntry).init(allocator),
            accessed: std.array_list.Managed(AccessedEntry).init(allocator),
            namespaces_spread: std.array_list.Managed(NamespaceSpreadEntry).init(allocator),
            fixed_members: std.array_list.Managed(FixedMemberEntry).init(allocator),
            answer_members: std.array_list.Managed(AnswerMemberEntry).init(allocator),
            names_read_on_answers: std.array_list.Managed(NameOnAnswerEntry).init(allocator),
            copies_called_through: std.array_list.Managed(CopyCallThroughEntry).init(allocator),
            named_members: std.array_list.Managed(NamedMemberEntry).init(allocator),
            members: std.array_list.Managed(MemberBindingEntry).init(allocator),
            called_members: std.array_list.Managed(CalledMemberEntry).init(allocator),
            called_namespace_members: std.array_list.Managed(CalledNsMemberEntry).init(allocator),
            namespace_values: std.array_list.Managed(ModuleRef).init(allocator),
            exports_values: std.array_list.Managed(ModuleRef).init(allocator),
            namespaces_handed_out: std.array_list.Managed(ModuleRef).init(allocator),
        };
    }
    ~init() {
        _.bindings.deinit();
        _.holders.deinit();
        _.unread_sites.deinit();
        _.destructured_holders.deinit();
        _.accessed.deinit();
        for (*s of _.namespaces_spread.items) s.~init();
        _.namespaces_spread.deinit();
        _.fixed_members.deinit();
        _.answer_members.deinit();
        _.names_read_on_answers.deinit();
        _.copies_called_through.deinit();
        _.named_members.deinit();
        _.members.deinit();
        _.called_members.deinit();
        _.called_namespace_members.deinit();
        _.namespace_values.deinit();
        _.exports_values.deinit();
        _.namespaces_handed_out.deinit();
    }
}
pub struct NamespaceBinderHost {
    ctx: *!?,
    file: FileId,
    expr_count: u32,
    has_enums: bool,
    may_call_helpers: bool,
    may_be_reevaluated: bool,
    runs_tests: bool,
    body_stmts: []const StmtId,
    planned_sites: []const PlannedSite,
    spy_object_exprs: []const ExprId,
    bindings_read_without_expr: []const NsBinding,
    names_spied_on: ([]const Atom)?,
    expr_kind_fn: *const fn (*!?, ExprId): NsExprKind,
    expr_pos_fn: *const fn (*!?, ExprId): u32,
    expr_end_fn: *const fn (*!?, ExprId): u32,
    stmt_kind_fn: *const fn (*!?, StmtId): NsStmtKind,
    pat_kind_fn: *const fn (*!?, PatId): NsPatKind,
    prop_info_fn: *const fn (*!?, PropId): PropInfo,
    runtime_prop_key_fn: *const fn (*!?, PropId): PropKey,
    var_decl_fn: *const fn (*!?, VarDeclId): VarDeclInfo,
    call_info_fn: *const fn (*!?, CallId): CallInfo,
    fn_info_fn: *const fn (*!?, FnId): FnInfo,
    member_key_fn: *const fn (*!?, ExprId): MemberKeyInfo?,
    skip_type_assertions_fn: *const fn (*!?, ExprId): ExprId,
    type_assertion_operand_fn: *const fn (*!?, ExprId): ExprId?,
    import_equals_stmt_fn: *const fn (*!?, u32): StmtId,
    is_evaluated_ident_fn: *const fn (*!?, ExprId): bool,
    is_dead_expr_fn: *const fn (*!?, ExprId): bool,
    is_dead_stmt_fn: *const fn (*!?, StmtId): bool,
    is_in_type_query_fn: *const fn (*!?, ExprId): bool,
    has_dynamic_lookup_scope_fn: *const fn (*!?, ExprId): bool,
    binding_fn: *const fn (*!?, ExprId): NsBinding,
    parent_of_expr_fn: *const fn (*!?, ExprId): NsParent,
    has_assignment_target_fn: *const fn (*!?, ExprId): bool,
    declared_var_symbol_fn: *const fn (*!?, PatId): SymbolId?,
    declared_import_equals_symbol_fn: *const fn (*!?, u32): SymbolId?,
    static_initialized_symbol_fn: *const fn (*!?, PatId): SymbolId?,
    is_stable_binding_fn: *const fn (*!?, SymbolId): bool,
    is_visible_to_eval_fn: *const fn (*!?, SymbolId): bool,
    has_runtime_value_fn: *const fn (*!?, SymbolId): bool,
    initial_state_fn: *const fn (*!?, SymbolId): InitialState,
    decision_fn: *const fn (*!?, ExprId): DecisionKind,
    constant_fn: *const fn (*!?, ExprId): FoldedConstant?,
    is_exported_fn: *const fn (*!?, SymbolId): bool,
    atom_bytes_fn: *const fn (*!?, Atom): []const u8,
    is_plain_name_fn: *const fn (*!?, Atom): bool,
    known_callee_any_fn: *const fn (*!?, ExprId): KnownFunctionInfo?,
    callee_returning_marked_fn: *const fn (*!?, ExprId): KnownFunctionInfo?,
    certain_callee_fn: *const fn (*!?, ExprId): KnownFunctionInfo?,
    helper_binding_is_all_non_copy_fn: *const fn (*!?, SymbolId): bool,
    module_kind_fn: *const fn (*!?, ModuleRef): ModuleKind,
    inner_module_kind_fn: *const fn (*!?, FileId, u32): InnerModuleKind?,
    file_may_be_reevaluated_fn: *const fn (*!?, FileId): bool,
    evicted_is_stored_in_cache_fn: *const fn (*!?, ModuleRef): bool,
    evicted_contains_fn: *const fn (*!?, ModuleRef): bool,
    evicted_is_table_reached_fn: *const fn (*!?, ModuleRef): bool,
    mocked_contains_fn: *const fn (*!?, ModuleRef): bool,
    order_is_code_of_program_fn: *const fn (*!?, ModuleRef): bool,
    is_holder_in_erased_getter_fn: *const fn (*!?, FileId, ExprId): bool,
    is_required_by_star_fn: *const fn (*!?, FileId, ExprId): bool,
    commonjs_is_replaced_late_fn: *const fn (*!?, ModuleRef): bool,
    commonjs_exports_function_fn: *const fn (*!?, ModuleRef): bool,
    commonjs_exports_ignore_this_fn: *const fn (*!?, ModuleRef): bool,
    runtime_is_es_module_fn: *const fn (*!?, RuntimeModule): bool,
    exports_ordinary_object_fn: *const fn (*!?, ModuleRef): bool,
    has_name_once_run_fn: *const fn (*!?, ModuleRef, Atom): bool,
    is_member_of_runtime_module_fn: *const fn (*!?, RuntimeModule, Atom): bool,
    marker_fn: *const fn (*!?, ModuleRef): KnownMarker?,
    resolve_name_fn: *const fn (*!?, ModuleRef, Atom): ResolvedNameResult,
    resolve_required_name_fn: *const fn (*!?, ModuleRef, Atom): ResolvedNameResult,
    is_hidden_from_namespace_fn: *const fn (*!?, ModuleRef, Atom): bool,
    is_absent_from_mocks_fn: *const fn (*!?, ModuleRef, Atom): bool,
    bind_names_of_import_calls_fn: (*const fn (*!?, *FileImportsState): void!std.mem.Allocator.Error)?,
}
fn containsModuleRef(slice: []const ModuleRef, target: ModuleRef): bool {
    for (item of slice) { if (item.eql(target)) return true; }
    return false;
}
fn containsAtom(slice: []const Atom, target: Atom): bool {
    for (item of slice) { if (item == target) return true; }
    return false;
}
fn containsSymbol(slice: []const SymbolId, target: SymbolId): bool {
    for (item of slice) { if (item == target) return true; }
    return false;
}
fn containsExpr(slice: []const ExprId, target: ExprId): bool {
    for (item of slice) { if (item == target) return true; }
    return false;
}
pub struct NamespaceBinder {
    allocator: std.mem.Allocator,
    host: *const NamespaceBinderHost,
    imports: *FileImportsState,
    static fn init(allocator: std.mem.Allocator, host: *const NamespaceBinderHost, imports: *FileImportsState): NamespaceBinder {
        return NamespaceBinder{ allocator: allocator, host: host, imports: imports, };
    }
    fn bindNamespaceMembers(*_)! {
        let roots = _.collectImportedRoots()?;
        defer roots.deinit();
        let holders = std.array_list.Managed(Holder).init(_.allocator); errdefer holders.deinit();
        for (site of _.host.planned_sites) { _.bindSite(site, &roots, &holders)?; }
        if (roots.items.len > 0) { std.mem.sort(Root, roots.items, empty_ctx, lessThanRoot); _.bindReferences(roots.items, holders.items)?; }
        if (cb := _.host.bind_names_of_import_calls_fn) { cb(_.host.ctx, _.imports)?; }
        _.bindMembersOfExportHelpers()?;
        _.settleCopies(holders.items)?;
        std.mem.sort(Holder, holders.items, empty_ctx, lessThanHolder);
        _.imports.holders.clearRetainingCapacity();
        _.imports.holders.appendSlice(holders.items)?;
        holders.deinit();
        std.mem.sort(UnreadSiteEntry, _.imports.unread_sites.items, empty_ctx, lessThanUnreadSite);
        std.mem.sort(DestructuredHolderEntry, _.imports.destructured_holders.items, empty_ctx, lessThanDestructuredHolder);
        std.mem.sort(AccessedEntry, _.imports.accessed.items, empty_ctx, lessThanAccessed);
        std.mem.sort(NamespaceSpreadEntry, _.imports.namespaces_spread.items, empty_ctx, lessThanSpread);
        std.mem.sort(FixedMemberEntry, _.imports.fixed_members.items, empty_ctx, lessThanFixedMember);
    }
    fn bindMembersOfExportHelpers(*_)! {
        if (_.host.has_enums || !_.host.may_call_helpers || _.host.may_be_reevaluated) return;
        let namespaces = NamespacesOfHelpers.init(_.allocator);
        const stmts = _.host.body_stmts;
        if (stmts.len >= 2) {
            let i: usize = 0;
            while (i + 1 < stmts.len) : (i += 1) { _.findGettersOfExportHelper(stmts[i], stmts[i + 1], &namespaces)?; }
        }
        let spreads = std.array_list.Managed(ExprId).init(_.allocator); defer spreads.deinit();
        if (namespaces.redefinable.items.len > 0) { _.findNamesSpreadIntoLiterals(&spreads)?; }
        _.leaveObjectsHandedOut(&namespaces.getters, namespaces.redefinable.items, spreads.items)?;
        if (namespaces.getters.items.len == 0) return;
        const spied_opt = _.host.names_spied_on;
        const _names_spied_on_opt = spied_opt; if (_names_spied_on_opt == null) return; const names_spied_on = _names_spied_on_opt.?;
        let imported = std.array_list.Managed(SymbolId).init(_.allocator); defer imported.deinit();
        for (pair of _.imports.bindings.items) { imported.append(pair.symbol)?; }
        let reference: u32 = 0;
        while (reference < _.host.expr_count) : (reference += 1) {
            if (!_.host.is_evaluated_ident_fn(_.host.ctx, reference) || _.host.is_dead_expr_fn(_.host.ctx, reference)
                || _.host.is_in_type_query_fn(_.host.ctx, reference) || _.host.has_dynamic_lookup_scope_fn(_.host.ctx, reference))
            { continue; }
            const target = switch (_.host.binding_fn(_.host.ctx, reference)) {
                .Symbol s => s,
                .Other => continue,
            };
            const _enc_opt = enclosingMember(_.host, reference); if (_enc_opt == null) continue; const enc = _enc_opt.?;
            const _getter_opt = namespaces.getGetter(target, enc.name); if (_getter_opt == null) continue; const getter = _getter_opt.?;
            const _returned_opt = getter.returned; if (_returned_opt == null) continue; const returned = _returned_opt.?;
            const is_read = getter.end <= _.host.expr_pos_fn(_.host.ctx, reference) && isOutsideOptionalChain(_.host, enc.member)
                && !isAssignmentTarget(_.host, enc.member) && !isDeleted(_.host, enc.member);
            if (is_read && !containsAtom(names_spied_on, enc.name) && !containsSymbol(imported.items, returned)) {
                _.imports.fixed_members.append(FixedMemberEntry{
                    member: enc.member,
                    module: ModuleRef{ File: _.host.file },
                    fixed: Member{ Binding: Sym{ file: _.host.file, id: returned } },
                })?;
            }
        }
        for (spread of spreads.items) {
            const target = switch (_.host.binding_fn(_.host.ctx, spread)) {
                .Symbol s => s,
                .Other => continue,
            };
            const _list_idx_opt = namespaces.getNamesIndex(target); if (_list_idx_opt == null) continue; const list_idx = _list_idx_opt.?;
            const name_list = namespaces.names.items[list_idx].items.items;
            const is_read = _.host.is_evaluated_ident_fn(_.host.ctx, spread) && !_.host.is_dead_expr_fn(_.host.ctx, spread)
                && !_.host.has_dynamic_lookup_scope_fn(_.host.ctx, spread);
            if (!is_read || namespaces.getRedefinable(target) == null || name_list.len == 0) continue;
            let stands_for_vars = true;
            const spread_pos = _.host.expr_pos_fn(_.host.ctx, spread);
            for (nr of name_list) {
                const g = namespaces.getGetter(target, nr.name);
                if (g == null || g.?.end > spread_pos || g.?.returned == null) { stands_for_vars = false; break; }
                if (containsAtom(names_spied_on, nr.name)) { stands_for_vars = false; break; }
                const bytes = _.host.atom_bytes_fn(_.host.ctx, nr.name);
                if (bytes.len > 0 && bytes[0] >= '0' && bytes[0] <= '9') { stands_for_vars = false; break; }
            }
            if (stands_for_vars) {
                let spread_names = std.array_list.Managed(SpreadNamePair).init(_.allocator); errdefer spread_names.deinit();
                for (nr of name_list) {
                    if (sym := nr.returned) {
                        spread_names.append(SpreadNamePair{ name: nr.name, symbol: sym })?;
                    }
                }
                _.imports.namespaces_spread.append(NamespaceSpreadEntry{ spread: spread, names: spread_names, })?;
            }
        }
    }
    fn findNamesSpreadIntoLiterals(out: *std.array_list.Managed(ExprId))! {
        let e: u32 = 0;
        while (e < _.host.expr_count) : (e += 1) {
            const ek = _.host.expr_kind_fn(_.host.ctx, e);
            switch (ek) {
                .Object props => {
                    for (pid of props) {
                        const prop = _.host.prop_info_fn(_.host.ctx, pid);
                        if (prop.kind != .Spread) continue;
                        const spread = _.host.skip_type_assertions_fn(_.host.ctx, prop.value);
                        switch (_.host.expr_kind_fn(_.host.ctx, spread)) {
                            .Ident => {
                                if (!containsExpr(out.items, spread)) { out.append(spread)?; }
                            }, else => {},
                        }
                    }
                }, else => {},
            }
        }
    }
    fn findGettersOfExportHelper(declared: StmtId, called: StmtId, namespaces: *NamespacesOfHelpers)! {
        if (_.host.is_dead_stmt_fn(_.host.ctx, declared) || _.host.is_dead_stmt_fn(_.host.ctx, called)) return;
        const decls = switch (_.host.stmt_kind_fn(_.host.ctx, declared)) {
            .Var d => d, else => { return; },
        };
        const call_expr = switch (_.host.stmt_kind_fn(_.host.ctx, called)) {
            .Expr ce => ce, else => { return; },
        };
        if (decls.len != 1) return;
        const decl = _.host.var_decl_fn(_.host.ctx, decls[0]);
        const is_ident_pat = switch (_.host.pat_kind_fn(_.host.ctx, decl.pat)) {
            .Ident => true, else => false,
        };
        const is_plain_kind = decl.kind == .Var || decl.kind == .Let || decl.kind == .Const;
        if (!is_ident_pat || !is_plain_kind || decl.init_expr == NONE_ID) return;
        const init_skipped = _.host.skip_type_assertions_fn(_.host.ctx, decl.init_expr);
        const is_empty_lit = switch (_.host.expr_kind_fn(_.host.ctx, init_skipped)) {
            .Object props => props.len == 0, else => false,
        };
        if (!is_empty_lit) return;
        const _target_opt = _.host.declared_var_symbol_fn(_.host.ctx, decl.pat); if (_target_opt == null) return; const target = _target_opt.?;
        if (!_.host.is_stable_binding_fn(_.host.ctx, target) || _.host.is_visible_to_eval_fn(_.host.ctx, target)) return;
        const end = _.host.expr_end_fn(_.host.ctx, call_expr);
        const call_skipped = _.host.skip_type_assertions_fn(_.host.ctx, call_expr);
        const call_id = switch (_.host.expr_kind_fn(_.host.ctx, call_skipped)) {
            .Call cid => cid, else => { return; },
        };
        const call = _.host.call_info_fn(_.host.ctx, call_id);
        if (call.chain != .No || call.args.len != 2) return;
        const _known_opt = _.host.known_callee_any_fn(_.host.ctx, call.callee); if (_known_opt == null) return; const known = _known_opt.?;
        let may_be_redefined = false;
        switch (known.shape) {
            .ExportDefinesGetters => may_be_redefined = false,
            .ExportDefinesGettersAndBoundSetters, .ExportDefinesConfigurableGetters => may_be_redefined = true, else => { return; },
        }
        const object = _.host.skip_type_assertions_fn(_.host.ctx, call.args[0]);
        const is_obj_ident = switch (_.host.expr_kind_fn(_.host.ctx, object)) {
            .Ident => true, else => false,
        };
        const obj_sym = switch (_.host.binding_fn(_.host.ctx, object)) {
            .Symbol s => s == target,
            .Other => false,
        };
        if (!is_obj_ident || !obj_sym) return;
        const literal = _.host.skip_type_assertions_fn(_.host.ctx, call.args[1]);
        const props = switch (_.host.expr_kind_fn(_.host.ctx, literal)) {
            .Object p => p, else => { return; },
        };
        let found = std.array_list.Managed(NameReturnPair).init(_.allocator); defer found.deinit();
        for (pid of props) {
            const prop = _.host.prop_info_fn(_.host.ctx, pid);
            const is_val = prop.kind == .Init || prop.kind == .Method;
            const name = switch (_.host.runtime_prop_key_fn(_.host.ctx, pid)) {
                .Name n => n,
                .Other => { return; },
            };
            const val_skipped = _.host.skip_type_assertions_fn(_.host.ctx, prop.value);
            const getter_fn = switch (_.host.expr_kind_fn(_.host.ctx, val_skipped)) {
                .Fn f => f, else => { return; },
            };
            const f_info = _.host.fn_info_fn(_.host.ctx, getter_fn);
            const sees_obj = may_be_redefined && f_info.kind != .Arrow;
            if (!is_val || sees_obj || prop.is_proto_setter) return;
            found.append(NameReturnPair{ name: name, returned: _.findBindingReturnedByArrow(prop.value), })?;
        }
        for (nr of found.items) { namespaces.insertGetter(target, nr.name, end, nr.returned)?; }
        if (may_be_redefined) { namespaces.insertRedefinable(target, object)?; }
        namespaces.insertNames(_.allocator, target, found.items)?;
    }
    /// Getters that may be defined again stay as they are while nothing but reads of names gets hold of their object.
    fn leaveObjectsHandedOut( getters: *std.array_list.Managed(GetterEntry),
        redefinable: []const RedefinableEntry,
        spreads: []const ExprId,
    )! {
        if (redefinable.len == 0) return;
        let handed_out = std.array_list.Managed(SymbolId).init(_.allocator); defer handed_out.deinit();
        for (entry of redefinable) {
            if (_.host.is_exported_fn(_.host.ctx, entry.symbol)) { handed_out.append(entry.symbol)?; }
        }
        for (b of _.host.bindings_read_without_expr) {
            switch (b) { .Symbol obj => handed_out.append(obj)?, .Other => {}, }
        }
        let mention: u32 = 0;
        while (mention < _.host.expr_count) : (mention += 1) {
            const obj = switch (_.host.binding_fn(_.host.ctx, mention)) {
                .Symbol s => s,
                .Other => continue,
            };
            let filled_opt: ExprId? = null;
            for (re of redefinable) {
                if (re.symbol == obj) { filled_opt = re.filled_expr; break; }
            }
            const _filled_opt = filled_opt; if (_filled_opt == null) continue; const filled = _filled_opt.?;
            if (mention == filled || !_.host.is_evaluated_ident_fn(_.host.ctx, mention) || _.host.is_dead_expr_fn(_.host.ctx, mention)
                || _.host.is_in_type_query_fn(_.host.ctx, mention))
            { continue; }
            const resolved_at_rt = _.host.has_dynamic_lookup_scope_fn(_.host.ctx, mention);
            let is_only_read = containsExpr(spreads, mention);
            if (!is_only_read) {
                if (enc := enclosingMember(_.host, mention)) {
                    is_only_read = isOutsideOptionalChain(_.host, enc.member) && !isAssignmentTarget(_.host, enc.member) && !isDeleted(_.host, enc.member)
                        && !isCallee(_.host, enc.member);
                }
            }
            if (resolved_at_rt || !is_only_read) { handed_out.append(obj)?; }
        }
        let w: usize = 0;
        let r: usize = 0;
        while (r < getters.items.len) : (r += 1) {
            if (!containsSymbol(handed_out.items, getters.items[r].key.symbol)) { getters.items[w] = getters.items[r]; w += 1; }
        }
        getters.shrinkRetainingCapacity(w);
    }
    fn findBindingReturnedByArrow(getter: ExprId): SymbolId? {
        const skipped = _.host.skip_type_assertions_fn(_.host.ctx, getter);
        const func = switch (_.host.expr_kind_fn(_.host.ctx, skipped)) {
            .Fn f => f, else => return null,
        };
        const record = _.host.fn_info_fn(_.host.ctx, func);
        const _returned_raw_opt = record.expr_body; if (_returned_raw_opt == null) return null; const returned_raw = _returned_raw_opt.?;
        const runs_at_once = record.kind == .Arrow && record.params_empty && !record.is_async_or_gen;
        if (!runs_at_once) return null;
        const returned = _.host.skip_type_assertions_fn(_.host.ctx, returned_raw);
        const is_ident = switch (_.host.expr_kind_fn(_.host.ctx, returned)) {
            .Ident => true, else => false,
        };
        if (!is_ident || _.host.decision_fn(_.host.ctx, returned) != .Unknown || _.host.has_dynamic_lookup_scope_fn(_.host.ctx, returned))
        { return null; }
        return switch (_.host.binding_fn(_.host.ctx, returned)) {
            .Symbol s => if (_.host.has_runtime_value_fn(_.host.ctx, s)) s else null,
            .Other => null,
        };
    }
    fn settleCopies(*_, holders: []Holder)! {
        std.mem.sort(AnswerMemberEntry, _.imports.answer_members.items, empty_ctx, lessThanAnswerMember);
        let read_whole = std.array_list.Managed(SymbolId).init(_.allocator); defer read_whole.deinit();
        let names = std.array_list.Managed(NameOnAnswerEntry).init(_.allocator); errdefer names.deinit();
        for (entry of _.imports.answer_members.items) {
            if (name := entry.answer.name) {
                names.append(NameOnAnswerEntry{ holder: entry.answer.holder, name: name })?;
            } else { read_whole.append(entry.answer.holder)?; }
        }
        std.mem.sort(u32, read_whole.items, empty_ctx, lessThanU32);
        std.mem.sort(NameOnAnswerEntry, names.items, empty_ctx, lessThanNameOnAnswer);
        let deduped = std.array_list.Managed(NameOnAnswerEntry).init(_.allocator); errdefer deduped.deinit();
        for (item of names.items) {
            let exists = false;
            for (prev of deduped.items) {
                if (prev.eql(item)) { exists = true; break; }
            }
            if (!exists) { deduped.append(item)?; }
        }
        names.deinit();
        _.imports.names_read_on_answers.clearRetainingCapacity();
        _.imports.names_read_on_answers.appendSlice(deduped.items)?;
        deduped.deinit();
        for (*holder of holders) {
            if (holder.copy == null) continue;
            const copy = holder.copy.?;
            if (copy.passes_marked_answer_on || binarySearchU32(read_whole.items, holder.symbol) != null) {
                holder.is_needed_as_value = true;
                // Note: View in bindings.cp is an enum; module comes from holder tracking if needed.
                // Mark exports value via lookAt for all matching roots handled in caller.
            }
        }
    }
    fn collectImportedRoots(): std.array_list.Managed(Root)! {
        let roots = std.array_list.Managed(Root).init(_.allocator); errdefer roots.deinit();
        for (pair of _.imports.bindings.items) {
            if (sf := importedModule(pair.binding)) {
                roots.append(Root{ symbol: pair.symbol, stands_for: sf, holder: null })?;
            }
        }
        std.mem.sort(Root, roots.items, empty_ctx, lessThanRoot);
        let w: usize = 0;
        let r: usize = 0;
        while (r < roots.items.len) : (r += 1) {
            if (w == 0 || roots.items[w - 1].symbol != roots.items[r].symbol) { roots.items[w] = roots.items[r]; w += 1; }
        }
        roots.shrinkRetainingCapacity(w);
        return roots;
    }
    fn bindReferences(*_, roots: []const Root, holders: []Holder)! {
        for (root of roots) {
            if (_.host.is_visible_to_eval_fn(_.host.ctx, root.symbol)) { _.lookAt(root.stands_for)?; }
        }
        for (b of _.host.bindings_read_without_expr) {
            if (pos := findRoot(roots, b)) { _.lookAtRoot(roots[pos], holders)?; }
        }
        let objects_of_spies = std.array_list.Managed(ExprId).init(_.allocator); defer objects_of_spies.deinit();
        objects_of_spies.appendSlice(_.host.spy_object_exprs)?;
        std.mem.sort(u32, objects_of_spies.items, empty_ctx, lessThanU32);
        let is_used_as_value = std.array_list.Managed(bool).init(_.allocator); defer is_used_as_value.deinit();
        is_used_as_value.appendNTimes(false, roots.len)?;
        let is_handed_out = std.array_list.Managed(bool).init(_.allocator); defer is_handed_out.deinit();
        is_handed_out.appendNTimes(false, roots.len)?;
        let reference: u32 = 0;
        while (reference < _.host.expr_count) : (reference += 1) {
            if (!_.host.is_evaluated_ident_fn(_.host.ctx, reference)) continue;
            const _pos_opt = findRoot(roots, _.host.binding_fn(_.host.ctx, reference)); if (_pos_opt == null) continue; const pos = _pos_opt.?;
            if (_.host.is_dead_expr_fn(_.host.ctx, reference) || _.host.is_in_type_query_fn(_.host.ctx, reference)) continue;
            if (_.host.is_holder_in_erased_getter_fn(_.host.ctx, _.host.file, reference)) continue;
            const root = roots[pos];
            const resolved_at_rt = _.host.has_dynamic_lookup_scope_fn(_.host.ctx, reference);
            let is_value = resolved_at_rt;
            if (!is_value) {
                const destructured = _.bindDestructuredHolder(reference, root)?;
                if (!destructured) { is_value = _.bindMemberPath(reference, root.stands_for)?; }
            }
            if (!is_value) continue;
            if (!is_used_as_value.items[pos]) { is_used_as_value.items[pos] = true; _.lookAtRoot(root, holders)?; }
            const is_taken_by_spy = !resolved_at_rt && binarySearchU32(objects_of_spies.items, reference) != null;
            if (!is_taken_by_spy && !is_handed_out.items[pos]) {
                is_handed_out.items[pos] = true;
                switch (root.stands_for) {
                    .ImportedNamespace m, .RequiredNamespace m => { _.imports.namespaces_handed_out.append(m)?; },
                    .Exports, .Copy => {},
                }
            }
        }
    }
    /// `const { name } = holder`
    fn bindDestructuredHolder(*_, reference: ExprId, root: Root): bool! {
        if (root.holder == null || !root.stands_for.isAnswer()) return false;
        const initializer = findOutermostTypeAssertion(_.host, reference);
        const decl = switch (_.host.parent_of_expr_fn(_.host.ctx, initializer)) {
            .VarInit d => d, else => return false,
        };
        const pat = _.host.var_decl_fn(_.host.ctx, decl).pat;
        if (!_.bindPattern(pat, root.stands_for)?) return false;
        _.imports.destructured_holders.append(DestructuredHolderEntry{
            reference: reference,
            symbol: root.symbol,
            module: root.stands_for.module(),
        })?;
        return true;
    }
    fn lookAtRoot(*_, root: Root, holders: []Holder)! {
        if (h_idx := root.holder) {
            const idx = usize(h_idx);
            if (idx < holders.len) {
                holders[idx].is_needed_as_value = true;
                if (holders[idx].copy != null) { let c = holders[idx].copy.?; c.is_looked_at = true; holders[idx].copy = c; }
            }
        }
        _.lookAt(root.stands_for)?;
    }
    fn lookAt(*_, stands_for: StandsFor)! {
        const module = stands_for.module();
        if (stands_for.isNamespace() && !containsModuleRef(_.imports.namespace_values.items, module)) { _.imports.namespace_values.append(module)?; }
        if (_.isCommonJs(module) && !containsModuleRef(_.imports.exports_values.items, module)) { _.imports.exports_values.append(module)?; }
    }
    fn lookAtRequiredJsxModule(*_, exporter: ModuleRef)! {
        if (_.isCommonJs(ModuleRef{ File: _.host.file }) && _.isCommonJs(exporter)) {
            _.lookAt(StandsFor{ Exports: exporter })?;
        }
    }
    fn isCommonJs(module: ModuleRef): bool { return _.host.module_kind_fn(_.host.ctx, module) == .CommonJs; }
    fn isEsmWrapper(module: ModuleRef): bool {
        return switch (module) {
            .Inner inner => {
                if (k := _.host.inner_module_kind_fn(_.host.ctx, inner.file, inner.index)) { return k == .Esm; }
                return false;
            }, else => false,
        };
    }
    fn isDeadSite(site: PlannedSite): bool {
        return switch (site.key) {
            .Call c, .Request c => _.host.is_dead_expr_fn(_.host.ctx, c),
            .ImportEquals decl => { const st = _.host.import_equals_stmt_fn(_.host.ctx, decl); return _.host.is_dead_stmt_fn(_.host.ctx, st); },
        };
    }
    fn bindSite(*_, site: PlannedSite, roots: *std.array_list.Managed(Root), holders: *std.array_list.Managed(Holder))! {
        if (_.isDeadSite(site)) return;
        const target = site.target;
        if (_.isEsmWrapper(target)) return;
        const target_kind = _.host.module_kind_fn(_.host.ctx, target);
        const answer = if (target_kind == .SourceText)
            StandsFor{ RequiredNamespace: target }
        else
            StandsFor{ Exports: target };
        const view: View = if (target_kind == .SourceText) .Namespace else .Exports;
        const target_reeval = switch (target) { .File f => _.host.file_may_be_reevaluated_fn(_.host.ctx, f), else => false, };
        const has_instances = target_reeval && target_kind == .SourceText;
        const may_answer_another = has_instances || _.host.evicted_is_stored_in_cache_fn(_.host.ctx, target)
            || (_.host.order_is_code_of_program_fn(_.host.ctx, target) && (_.host.evicted_contains_fn(_.host.ctx, target)
                    || _.host.mocked_contains_fn(_.host.ctx, target)
                    || (target_kind != .CommonJs && _.host.evicted_is_table_reached_fn(_.host.ctx, target))));
        if (may_answer_another) { _.lookAt(answer)?; return; }
        if (_.bindCopy(site, view, target, roots, holders)?) return;
        if (!site.evaluates || !site.is_proven) { _.lookAt(answer)?; return; }
        let call: ExprId = NONE_ID;
        switch (site.key) {
            .Call c => call = c,
            .Request => { _.lookAt(answer)?; return; },
            .ImportEquals decl => {
                const sym_opt = _.host.declared_import_equals_symbol_fn(_.host.ctx, decl);
                if (sym := sym_opt) {
                    if (!_.host.is_exported_fn(_.host.ctx, sym) && !_.host.is_visible_to_eval_fn(_.host.ctx, sym)) {
                        addHolder(roots, holders, sym, NONE_ID, view, target, null)?;
                        return;
                    }
                }
                _.lookAt(answer)?;
                return;
            },
        }
        if (_.host.is_required_by_star_fn(_.host.ctx, _.host.file, call)) {
            _.imports.unread_sites.append(UnreadSiteEntry{ call: call, is_stmt: false })?;
            return;
        }
        if (sym := _.findHolderOfMarkedModule(call, answer)) {
            _.imports.unread_sites.append(UnreadSiteEntry{ call: call, is_stmt: false })?;
            addHolder(roots, holders, sym, call, view, target, null)?;
            return;
        }
        const behind = _.findUseBehindKnownConditions(call);
        switch (behind.parent) {
            .VarInit decl => {
                if (sym := _.findHolderDeclaredBy(decl)) {
                    _.imports.unread_sites.append(UnreadSiteEntry{ call: call, is_stmt: false })?;
                    addHolder(roots, holders, sym, call, view, target, null)?;
                    return;
                }
            }, else => {},
        }
        const outer = findOutermostTypeAssertion(_.host, call);
        switch (_.host.parent_of_expr_fn(_.host.ctx, outer)) {
            .VarInit decl => {
                if (_.bindPattern(_.host.var_decl_fn(_.host.ctx, decl).pat, answer)?) {
                    _.imports.unread_sites.append(UnreadSiteEntry{ call: call, is_stmt: false })?;
                    return;
                }
            },
            .Stmt st => {
                const is_expr_stmt = switch (_.host.stmt_kind_fn(_.host.ctx, st)) {
                    .Expr => true, else => false,
                };
                if (is_expr_stmt && !_.host.commonjs_is_replaced_late_fn(_.host.ctx, target)) {
                    _.imports.unread_sites.append(UnreadSiteEntry{ call: call, is_stmt: true })?;
                    return;
                }
            }, else => {},
        }
        if (_.bindMemberPath(call, answer)?) {
            _.lookAt(answer)?;
        } else {
            _.imports.unread_sites.append(UnreadSiteEntry{ call: call, is_stmt: false })?;
        }
    }
    /// `const lib = feature("LIB") ? require("./lib") : null`, where the build knows the condition.
    fn findUseBehindKnownConditions(start_value: ExprId): ExprParentPair {
        let value = start_value;
        while (true) {
            value = findOutermostTypeAssertion(_.host, value);
            const _chosen_opt = parentExpression(_.host, value);
            if (_chosen_opt == null) {
                return ExprParentPair{ expr: value, parent: _.host.parent_of_expr_fn(_.host.ctx, value) };
            }
            const chosen_by = _chosen_opt.?;
            const cond = switch (_.host.expr_kind_fn(_.host.ctx, chosen_by)) {
                .Cond c => c, else => return ExprParentPair{ expr: value, parent: NsParent{ Expr: chosen_by } },
            };
            const other = if (cond.yes == value) cond.no else cond.yes;
            const test_skipped = _.host.skip_type_assertions_fn(_.host.ctx, cond.test_expr);
            const is_chosen = !_.host.runs_tests && value != cond.test_expr && _.host.is_dead_expr_fn(_.host.ctx, other)
                && _.host.constant_fn(_.host.ctx, test_skipped) != null;
            if (!is_chosen) {
                return ExprParentPair{ expr: value, parent: NsParent{ Expr: chosen_by } };
            }
            value = chosen_by;
        }
    }
    fn isMarked(answer: StandsFor): bool {
        const module = answer.module();
        const mk = _.host.marker_fn(_.host.ctx, module);
        if (mk == null || mk.? != .Present) return false;
        return switch (answer) {
            .RequiredNamespace => !_.host.resolve_name_fn(_.host.ctx, module, KNOWN_ES_MODULE).ok,
            .Exports => true,
            .ImportedNamespace, .Copy => false,
        };
    }
    fn findHolderOfMarkedModule(required: ExprId, answer: StandsFor): SymbolId? {
        const operand = findOutermostTypeAssertion(_.host, required);
        const _written_opt = parentExpression(_.host, operand); if (_written_opt == null) return null; const written = _written_opt.?;
        const cid = switch (_.host.expr_kind_fn(_.host.ctx, written)) {
            .Call id => id, else => return null,
        };
        const call = _.host.call_info_fn(_.host.ctx, cid);
        if (call.chain != .No || call.args.len != 1 || call.args[0] != operand || !_.isMarked(answer)) { return null; }
        const _known_opt = _.host.callee_returning_marked_fn(_.host.ctx, call.callee); if (_known_opt == null) return null; const known = _known_opt.?;
        if (known.helper_kind != .ImportStar && known.helper_kind != .ImportDefault) return null;
        const outer = findOutermostTypeAssertion(_.host, written);
        const decl = switch (_.host.parent_of_expr_fn(_.host.ctx, outer)) {
            .VarInit d => d, else => return null,
        };
        return _.findHolderDeclaredBy(decl);
    }
    fn bindCopy(
        *_,
        site: PlannedSite,
        view: View,
        target: ModuleRef,
        roots: *std.array_list.Managed(Root),
        holders: *std.array_list.Managed(Holder),
    ): bool! {
        const call = switch (site.key) { .Call c => c, else => return false, };
        if (!site.is_proven) return false;
        const _copy_opt = _.findCopy(site, call); if (_copy_opt == null) return false; const copy = _copy_opt.?;
        const outer = findOutermostTypeAssertion(_.host, copy.written);
        const decl = switch (_.host.parent_of_expr_fn(_.host.ctx, outer)) {
            .VarInit d => d, else => return false,
        };
        const _symbol_opt = _.findHolderDeclaredBy(decl); if (_symbol_opt == null) return false; const symbol = _symbol_opt.?;
        if (site.evaluates) {
            _.imports.unread_sites.append(UnreadSiteEntry{ call: call, is_stmt: false })?;
        }
        addHolder(roots, holders, symbol, call, view, target, copy)?;
        return true;
    }
    fn makeWrappingCopy(base: CopiedExports, target: ModuleRef, written: ExprId): CopiedExports? {
        const mk = _.host.marker_fn(_.host.ctx, target);
        const is_marked = mk != null && mk.? == .Present;
        const exports_fn = _.host.commonjs_exports_function_fn(_.host.ctx, target);
        if (!exports_fn || is_marked) return null;
        let out = base;
        out.written = written;
        out.wraps_unmarked_answer = true;
        out.may_hold_answer = true;
        return out;
    }
    fn findCopy(site: PlannedSite, required_in: ExprId): CopiedExports? {
        const target = site.target;
        const required = findOutermostTypeAssertion(_.host, required_in);
        let copy = CopiedExports{
            written: NONE_ID,
            shows: .Own,
            passes_marked_answer_on: false,
            wraps_unmarked_answer: false,
            runs_once: site.position == .InOrder,
            is_of_ordinary_object: false,
            has_marker: false,
            passes_over_marker: false,
            reads_own_default: false,
            may_hold_answer: false,
            is_looked_at: false,
            is_called_through: false,
        };
        if (written := _.findInlineWrapper(required)) { return _.makeWrappingCopy(copy, target, written); }
        const _written_opt = parentExpression(_.host, required); if (_written_opt == null) return null; const written = _written_opt.?;
        const cid = switch (_.host.expr_kind_fn(_.host.ctx, written)) {
            .Call id => id, else => return null,
        };
        const call = _.host.call_info_fn(_.host.ctx, cid);
        if (call.chain != .No || (call.args.len != 1 && call.args.len != 2) || call.args[0] != required) { return null; }
        const gives_object = switch (target) {
            .Runtime r => !_.host.runtime_is_es_module_fn(_.host.ctx, r), else => _.isCommonJs(target),
        };
        if (!gives_object) return null;
        const _known_opt = _.host.certain_callee_fn(_.host.ctx, call.callee); if (_known_opt == null) return null; const known = _known_opt.?;
        const is_ordinary_object = switch (target) {
            .Runtime => !_.host.mocked_contains_fn(_.host.ctx, target) && !_.host.evicted_is_table_reached_fn(_.host.ctx, target),
            else => _.host.exports_ordinary_object_fn(_.host.ctx, target),
        };
        const mk_opt = _.host.marker_fn(_.host.ctx, target);
        const is_marked = _.isCommonJs(target) && mk_opt != null && mk_opt.? == .Present;
        copy.written = written;
        copy.is_of_ordinary_object = is_ordinary_object;
        let asks_for_marker_alone = false;
        switch (known.shape) {
            .ToEsModuleShowsUnmarkedValueAsDefault => asks_for_marker_alone = true,
            .ToEsModuleShowsValueWithoutDefaultAsDefault => asks_for_marker_alone = false,
            .ImportStarAnswersMarkedValueOrBindsItsEnumerableNames, .ImportStarAnswersMarkedValueOrBindsItsOwnNames => {
                const shows: ShownNames = if (known.shape == .ImportStarAnswersMarkedValueOrBindsItsOwnNames)
                    .OwnWithValue
                else
                    .OwnEnumerableWithValue;
                if (call.args.len == 1 && !is_marked && _.bindsGetters(known)) { copy.shows = shows; copy.passes_marked_answer_on = true; return copy; }
                return null;
            },
            .ImportDefaultAnswersMarkedValueOrWrapsIt => {
                if (call.args.len == 1) return _.makeWrappingCopy(copy, target, written);
                return null;
            }, else => return null,
        }
        let passes_over_marker = false;
        if (call.args.len == 2) {
            const flag = _.host.skip_type_assertions_fn(_.host.ctx, call.args[1]);
            const _fc_opt = _.host.constant_fn(_.host.ctx, flag); if (_fc_opt == null) return null; const fc = _fc_opt.?;
            switch (fc) {
                .Undefined, .Null => passes_over_marker = false,
                .Boolean b => passes_over_marker = b,
                .Number num => passes_over_marker = num != 0.0 && !std.math.isNan(num),
                .Other => return null,
            }
        }
        const has_marker = !passes_over_marker && is_marked && (asks_for_marker_alone || _.host.has_name_once_run_fn(_.host.ctx, target, KNOWN_DEFAULT));
        copy.has_marker = has_marker;
        copy.passes_over_marker = passes_over_marker;
        copy.reads_own_default = !asks_for_marker_alone;
        const marker_absent = mk_opt != null && mk_opt.? == .Absent;
        copy.may_hold_answer = is_ordinary_object && (asks_for_marker_alone || passes_over_marker || marker_absent);
        return copy;
    }
    /// `(a = require("./a")) && a.__esModule ? a : { default: a }`
    fn findInlineWrapper(required: ExprId): ExprId? {
        const _assigned_opt = parentExpression(_.host, required); if (_assigned_opt == null) return null; const assigned = _assigned_opt.?;
        const asg = switch (_.host.expr_kind_fn(_.host.ctx, assigned)) {
            .Assign info => info, else => return null,
        };
        if (asg.has_op || asg.value != required) return null;
        const target_ident = switch (_.host.expr_kind_fn(_.host.ctx, asg.target)) {
            .Ident => true, else => false,
        };
        const name_sym = switch (_.host.binding_fn(_.host.ctx, asg.target)) {
            .Symbol s => s,
            .Other => return null,
        };
        if (!target_ident) return null;
        const _test_expr_opt = parentExpression(_.host, assigned); if (_test_expr_opt == null) return null; const test_expr = _test_expr_opt.?;
        const _written_opt = parentExpression(_.host, test_expr); if (_written_opt == null) return null; const written = _written_opt.?;
        const bin = switch (_.host.expr_kind_fn(_.host.ctx, test_expr)) {
            .Binary b => b, else => return null,
        };
        const cond = switch (_.host.expr_kind_fn(_.host.ctx, written)) {
            .Cond c => c, else => return null,
        };
        if (bin.op != .And || bin.left != assigned || cond.test_expr != test_expr) return null;
        const _mk_opt = _.host.member_key_fn(_.host.ctx, bin.right); if (_mk_opt == null) return null; const mk = _mk_opt.?;
        const is_plain_dot = switch (_.host.expr_kind_fn(_.host.ctx, bin.right)) {
            .Dot chain => chain == .No, else => false,
        };
        const is_es_mod_key = switch (mk.key) { .Name n => n == KNOWN_ES_MODULE, else => false, };
        if (!is_plain_dot || !is_es_mod_key) return null;
        const props = switch (_.host.expr_kind_fn(_.host.ctx, cond.no)) {
            .Object p => p, else => return null,
        };
        if (props.len != 1) return null;
        const wrapped = _.host.prop_info_fn(_.host.ctx, props[0]);
        const is_default_key = switch (wrapped.key) { .Name n => n == KNOWN_DEFAULT, .Other => false, };
        if (!is_default_key || wrapped.kind != .Init) return null;
        if (!_.namesSymbol(mk.object, name_sym) || !_.namesSymbol(cond.yes, name_sym) || !_.namesSymbol(wrapped.value, name_sym))
        { return null; }
        return written;
    }
    fn namesSymbol(expr: ExprId, expected: SymbolId): bool {
        const is_ident = switch (_.host.expr_kind_fn(_.host.ctx, expr)) {
            .Ident => true, else => false,
        };
        if (!is_ident) return false;
        return switch (_.host.binding_fn(_.host.ctx, expr)) {
            .Symbol s => s == expected,
            .Other => false,
        };
    }
    fn bindsGetters(helper: KnownFunctionInfo): bool {
        for (ref_item of helper.references) {
            switch (ref_item) {
                .Helper sym => { if (!_.host.helper_binding_is_all_non_copy_fn(_.host.ctx, sym)) return false; },
                .Global => {},
                .Loaded, .Holder => return false,
            }
        }
        return true;
    }
    fn bindMemberOfAnswer(*_, holder_expr: ExprId, member: ExprId, name: Atom, module: ModuleRef, kind: CopyKind): bool?! {
        const skipped = _.host.skip_type_assertions_fn(_.host.ctx, holder_expr);
        const holder = switch (_.host.binding_fn(_.host.ctx, skipped)) {
            .Symbol s => s,
            .Other => return null,
        };
        const is_called = isCallee(_.host, member);
        if (name == KNOWN_DEFAULT) {
            const gets_this = is_called && !_.host.commonjs_exports_ignore_this_fn(_.host.ctx, module);
            if (kind == .Star || gets_this) return null;
            _.imports.answer_members.append(AnswerMemberEntry{
                member: member,
                answer: AnswerMember{ holder: holder, name: null },
            })?;
            return true;
        }
        const has_name = switch (module) {
            .Runtime r => _.host.is_member_of_runtime_module_fn(_.host.ctx, r, name), else => _.host.has_name_once_run_fn(_.host.ctx, module, name),
        };
        if (!has_name) return null;
        _.imports.answer_members.append(AnswerMemberEntry{
            member: member,
            answer: AnswerMember{ holder: holder, name: name },
        })?;
        if (is_called) {
            _.imports.copies_called_through.append(CopyCallThroughEntry{ holder: holder, module: module, name: name, })?;
        }
        const is_rt = switch (module) { .Runtime => true, else => false };
        return kind == .Star || is_rt;
    }
    fn findHolderDeclaredBy(declaration: VarDeclId): SymbolId? {
        const info = _.host.var_decl_fn(_.host.ctx, declaration);
        if (info.kind == .Using || info.kind == .AwaitUsing) return null;
        return _.findHolder(info.pat);
    }
    fn findHolder(pattern: PatId): SymbolId? {
        const is_ident = switch (_.host.pat_kind_fn(_.host.ctx, pattern)) {
            .Ident => true, else => false,
        };
        if (!is_ident) return null;
        const _holder_opt = _.host.static_initialized_symbol_fn(_.host.ctx, pattern); if (_holder_opt == null) return null; const holder = _holder_opt.?;
        const ok = _.host.is_stable_binding_fn(_.host.ctx, holder) && !_.host.is_exported_fn(_.host.ctx, holder)
            && !_.host.is_visible_to_eval_fn(_.host.ctx, holder);
        return if (ok) holder else null;
    }
    fn bindPattern(*_, pattern: PatId, answer: StandsFor): bool! {
        const props = switch (_.host.pat_kind_fn(_.host.ctx, pattern)) {
            .Object p => p, else => return false,
        };
        let members = std.array_list.Managed(NamedMemberEntry).init(_.allocator); defer members.deinit();
        for (prop of props) {
            if (prop.is_rest) return false;
            const name = switch (prop.key) { .Name n => n, .Other => return false, };
            const _found_opt = _.resolveMember(answer, name); if (_found_opt == null) return false; const found = _found_opt.?;
            switch (found) { .Binding b => { if (!hasVariable(b)) return false; }, .Fixed => {}, }
            members.append(NamedMemberEntry{ module: answer.module(), name: name, found: found, })?;
        }
        _.imports.named_members.appendSlice(members.items)?;
        return true;
    }
    fn resolveMember(stands_for: StandsFor, name: Atom): NamedMember? {
        const module = stands_for.module();
        const is_copy = switch (stands_for) { .Copy => true, else => false };
        const is_exports = stands_for.isExportsOrCopy();
        if (is_exports && !_.host.is_plain_name_fn(_.host.ctx, name)) return null;
        if (is_copy && name != KNOWN_ES_MODULE && !_.host.has_name_once_run_fn(_.host.ctx, module, name)) { return null; }
        if (name == KNOWN_ES_MODULE) {
            switch (stands_for) {
                .RequiredNamespace => {
                    const res = _.host.resolve_name_fn(_.host.ctx, module, name);
                    if (res.ok && !res.has_mock_guard) {
                        return NamedMember{ Binding: res.binding };
                    }
                }, else => {},
            }
            return switch (stands_for) {
                .RequiredNamespace, .Exports, .Copy => {
                    const _mk_opt = _.host.marker_fn(_.host.ctx, module); if (_mk_opt == null) return null; const mk = _mk_opt.?;
                    return NamedMember{ Fixed: Member{ Marker: mk } };
                },
                .ImportedNamespace => null,
            };
        }
        let resolved = ResolvedNameResult{
            ok: false,
            binding: PendingBinding{ Bound: ImportBinding{ Unbound: {} } },
            has_mock_guard: false,
        };
        switch (stands_for) {
            .ImportedNamespace => {
                if (_.host.is_hidden_from_namespace_fn(_.host.ctx, module, name)) return null;
                resolved = _.host.resolve_name_fn(_.host.ctx, module, name);
                if (resolved.ok && resolved.has_mock_guard && isBoundVariable(resolved.binding)) {
                    if (_.host.is_absent_from_mocks_fn(_.host.ctx, module, name)) { resolved.has_mock_guard = false; }
                }
            },
            .RequiredNamespace, .Exports, .Copy => { resolved = _.host.resolve_required_name_fn(_.host.ctx, module, name); },
        }
        if (resolved.ok && !resolved.has_mock_guard) {
            if (!is_exports || hasVariable(resolved.binding)) {
                return NamedMember{ Binding: resolved.binding };
            }
            return null;
        }
        if (!resolved.ok) {
            switch (stands_for) { .RequiredNamespace => return NamedMember{ Fixed: Member{ Undefined: {} } }, else => {}, }
        }
        return null;
    }
    fn mayBeUndefined(reference_in: ExprId): bool {
        const reference = _.host.skip_type_assertions_fn(_.host.ctx, reference_in);
        const is_ident = switch (_.host.expr_kind_fn(_.host.ctx, reference)) {
            .Ident => true, else => false,
        };
        if (!is_ident) return false;
        return switch (_.host.binding_fn(_.host.ctx, reference)) {
            .Symbol holder => _.host.initial_state_fn(_.host.ctx, holder) == .Undefined,
            .Other => false,
        };
    }
    fn bindEnclosingMember(*_, reference: ExprId, stands_for: StandsFor): EnclosingBindResult?! {
        const _enc_opt = enclosingMember(_.host, reference); if (_enc_opt == null) return null; const enc = _enc_opt.?;
        const member = enc.member;
        const name = enc.name;
        const module = stands_for.module();
        const is_exports = stands_for.isExportsOrCopy();
        if (isAssignmentTarget(_.host, member) || isDeleted(_.host, member)
            || (!isOutsideOptionalChain(_.host, member) && (is_exports || _.mayBeUndefined(reference))))
        { return null; }
        switch (stands_for) {
            .Copy c => {
                if (c.kind == .DefaultAlone && name != KNOWN_DEFAULT) return null;
                if (c.kind == .Unmarked || c.kind == .Star || c.kind == .DefaultAlone) {
                    const ans = _.bindMemberOfAnswer(reference, member, name, module, c.kind)?;
                    if (ans == null) return null;
                    if (ans.?) {
                        return EnclosingBindResult{ member: member, inner: null };
                    }
                } else if (c.kind == .Marked) {
                    if (isCallee(_.host, member)) {
                        const skipped = _.host.skip_type_assertions_fn(_.host.ctx, reference);
                        switch (_.host.binding_fn(_.host.ctx, skipped)) {
                            .Symbol holder => {
                                _.imports.copies_called_through.append(CopyCallThroughEntry{
                                    holder: holder,
                                    module: module,
                                    name: name,
                                })?;
                            },
                            .Other => {},
                        }
                    }
                }
            },
            .ImportedNamespace, .RequiredNamespace, .Exports => {},
        }
        const _resolved_opt = _.resolveMember(stands_for, name); if (_resolved_opt == null) return null; const resolved = _resolved_opt.?;
        let binding = PendingBinding{ Bound: ImportBinding{ Unbound: {} } };
        switch (resolved) {
            .Fixed fixed => {
                _.imports.fixed_members.append(FixedMemberEntry{ member: member, module: module, fixed: fixed, })?;
                return EnclosingBindResult{ member: member, inner: null };
            },
            .Binding b => binding = b,
        }
        _.imports.members.append(MemberBindingEntry{ member: member, binding: binding })?;
        const is_imported_ns = switch (stands_for) { .ImportedNamespace => true, else => false };
        const req_kind: ModuleRequestKind = if (is_imported_ns) .Import else .Require;
        _.imports.accessed.append(AccessedEntry{
            member: member,
            accessed: AccessedModule{ module: module, name: name, request_kind: req_kind, },
        })?;
        if (isCallee(_.host, member)) {
            switch (binding) {
                .Synthetic syn => {
                    if (is_exports) {
                        _.imports.called_members.append(CalledMemberEntry{ module: module, owner: syn.module, name: syn.name, })?;
                    } else if (req_kind == .Import && _.isCommonJs(module)) {
                        _.imports.called_namespace_members.append(CalledNsMemberEntry{ module: module, name: name, })?;
                    }
                }, else => {
                    if (req_kind == .Import && _.isCommonJs(module)) {
                        _.imports.called_namespace_members.append(CalledNsMemberEntry{ module: module, name: name, })?;
                    }
                },
            }
        }
        let inner_sf: StandsFor? = null;
        if (inner_mod := eagerNamespaceModule(binding)) {
            inner_sf = switch (stands_for) {
                .RequiredNamespace => StandsFor{ RequiredNamespace: inner_mod },
                .ImportedNamespace, .Exports, .Copy => StandsFor{ ImportedNamespace: inner_mod },
            };
        }
        if (inner := inner_sf) {
            if (_.host.mocked_contains_fn(_.host.ctx, module)) {
                _.lookAt(inner)?;
                return EnclosingBindResult{ member: member, inner: null };
            }
        }
        return EnclosingBindResult{ member: member, inner: inner_sf };
    }
    fn bindMemberPath(*_, start_ref: ExprId, start_sf: StandsFor): bool! {
        let reference = start_ref;
        let stands_for = start_sf;
        let is_member_bound = false;
        while (true) {
            const step = _.bindEnclosingMember(reference, stands_for)?;
            const _res_opt = step; if (_res_opt == null) break; const res = _res_opt.?;
            is_member_bound = true;
            if (inner := res.inner) {
                reference = res.member;
                stands_for = inner;
            } else { return false; }
        }
        if (is_member_bound) { _.lookAt(stands_for)?; return false; }
        return !_.isOnlyTested(reference);
    }
    fn isNullOrUndefined(expr_in: ExprId): bool {
        const expr = _.host.skip_type_assertions_fn(_.host.ctx, expr_in);
        const _fc_opt = _.host.constant_fn(_.host.ctx, expr); if (_fc_opt == null) return false; const fc = _fc_opt.?;
        return switch (fc) { .Undefined, .Null => true, else => false, };
    }
    fn isOnlyTested(expression: ExprId): bool {
        const tested = findOutermostTypeAssertion(_.host, expression);
        const parent = _.host.parent_of_expr_fn(_.host.ctx, tested);
        return switch (parent) {
            .Expr user => {
                if (user == NONE_ID) return false;
                return switch (_.host.expr_kind_fn(_.host.ctx, user)) {
                    .Unary op => op == .Not,
                    .Cond c => c.test_expr == tested,
                    .Binary b => {
                        if (b.op == .And) return b.left == tested;
                        if (b.op == .EqEq || b.op == .NotEq || b.op == .EqEqEq || b.op == .NotEqEq) {
                            const other = if (b.left == tested) b.right else b.left;
                            return _.isNullOrUndefined(other);
                        }
                        return false;
                    }, else => false,
                };
            },
            .Stmt st => {
                return switch (_.host.stmt_kind_fn(_.host.ctx, st)) {
                    .IfTest t, .WhileTest t, .DoWhileTest t, .ForTest t => t == tested, else => false,
                };
            }, else => false,
        };
    }
}
pub struct ExprParentPair { expr: ExprId, parent: NsParent, }
pub struct EnclosingMember { member: ExprId, name: Atom, }
pub struct EnclosingBindResult { member: ExprId, inner: StandsFor?, }
fn findRoot(roots: []const Root, binding: NsBinding): usize? {
    const symbol = switch (binding) { .Symbol s => s, .Other => return null, };
    let lo: usize = 0;
    let hi: usize = roots.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (roots[mid].symbol == symbol) return mid;
        if (roots[mid].symbol < symbol) { lo = mid + 1; } else { hi = mid; }
    }
    return null;
}
fn isBoundVariable(binding: PendingBinding): bool {
    return switch (binding) { .Bound ib => switch (ib) { .Variable => true, else => false }, else => false, };
}
fn hasVariable(binding: PendingBinding): bool {
    return switch (binding) {
        .Synthetic => true,
        .Bound ib => switch (ib) { .Variable => true, else => false },
        .CapturedBuiltin => false,
    };
}
fn addHolder( roots: *std.array_list.Managed(Root),
    holders: *std.array_list.Managed(Holder),
    symbol: SymbolId,
    call: ExprId,
    view: View,
    target: ModuleRef,
    copy: CopiedExports?,
)! {
    let stands_for = StandsFor{ Exports: target };
    if (c := copy) {
        stands_for = StandsFor{ Copy: CopyStandsFor{ module: target, kind: CopyKind.of(c) } };
    } else if (view == .Namespace) {
        stands_for = StandsFor{ RequiredNamespace: target };
    } else {
        stands_for = StandsFor{ Exports: target };
    }
    roots.append(Root{ symbol: symbol, stands_for: stands_for, holder: u32(holders.items.len), })?;
    holders.append(Holder{ symbol: symbol, call: call, view: view, is_needed_as_value: false, copy: copy, })?;
}
pub fn importedModule(binding: PendingBinding): StandsFor? {
    switch (binding) { .Bound ib => { switch (ib) { .Exports m => return StandsFor{ Exports: m }, else => {}, }
        }, else => {},
    }
    if (m := eagerNamespaceModule(binding)) {
        return StandsFor{ ImportedNamespace: m };
    }
    return null;
}
fn eagerNamespaceModule(binding: PendingBinding): ModuleRef? {
    return switch (binding) {
        .Bound ib => switch (ib) { .Namespace ns => if (ns.phase == .Evaluation) ns.module else null, else => null, },
        .Synthetic, .CapturedBuiltin => null,
    };
}
fn parentExpression(host: *const NamespaceBinderHost, expression: ExprId): ExprId? {
    return switch (host.parent_of_expr_fn(host.ctx, expression)) {
        .Expr p => if (p != NONE_ID) p else null, else => null,
    };
}
pub fn findOutermostTypeAssertion(host: *const NamespaceBinderHost, operand: ExprId): ExprId {
    let outermost = operand;
    while (true) {
        const _parent_opt = parentExpression(host, outermost); if (_parent_opt == null) break; const parent = _parent_opt.?;
        const _inner_opt = host.type_assertion_operand_fn(host.ctx, parent); if (_inner_opt == null) break; const inner = _inner_opt.?;
        if (inner != outermost) break;
        outermost = parent;
    }
    return outermost;
}
pub fn enclosingMember(host: *const NamespaceBinderHost, object_in: ExprId): EnclosingMember? {
    const object = findOutermostTypeAssertion(host, object_in);
    const _member_opt = parentExpression(host, object); if (_member_opt == null) return null; const member = _member_opt.?;
    const _info_opt = host.member_key_fn(host.ctx, member); if (_info_opt == null) return null; const info = _info_opt.?;
    if (info.object != object) return null;
    return switch (info.key) { .Name n => EnclosingMember{ member: member, name: n }, .PrivateName, .Computed => null, };
}
fn isAssignmentTarget(host: *const NamespaceBinderHost, member: ExprId): bool {
    const target = findOutermostTypeAssertion(host, member);
    return host.has_assignment_target_fn(host.ctx, target);
}
fn isOutsideOptionalChain(host: *const NamespaceBinderHost, member: ExprId): bool {
    return switch (host.expr_kind_fn(host.ctx, member)) {
        .Dot chain, .Index chain => chain == .No, else => false,
    };
}
fn isDeleted(host: *const NamespaceBinderHost, member: ExprId): bool {
    const outermost = findOutermostTypeAssertion(host, member);
    const _user_opt = parentExpression(host, outermost); if (_user_opt == null) return false; const user = _user_opt.?;
    return switch (host.expr_kind_fn(host.ctx, user)) {
        .Unary op => op == .Delete, else => false,
    };
}
fn isCallee(host: *const NamespaceBinderHost, member: ExprId): bool {
    const outermost = findOutermostTypeAssertion(host, member);
    const _user_opt = parentExpression(host, outermost); if (_user_opt == null) return false; const user = _user_opt.?;
    return switch (host.expr_kind_fn(host.ctx, user)) {
        .Call cid, .TaggedTemplate cid => host.call_info_fn(host.ctx, cid).callee == outermost, else => false,
    };
}
