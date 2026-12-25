// Source: bun-v1.5.0 src/aot/modules/imports.rs | Eco: decouple
import builtins_id from "../builtins/id.cp";
import load_proj from "../load/project.cp";
import bindings_mod from "./bindings.cp";
import deferred_mod from "./deferred_exports.cp";
import failures_mod from "./failures.cp";
import interop_mod from "./interop.cp";
import requests_mod from "./requests.cp";

pub const BuiltinId = builtins_id.BuiltinId;
pub const RuntimeModule = builtins_id.RuntimeModule;
pub const FileId = load_proj.FileId;
pub const Atom = bindings_mod.Atom;
pub const SymbolId = bindings_mod.SymbolId;
pub const ExprId = bindings_mod.ExprId;
pub const Sym = bindings_mod.Sym;
pub const SyntheticExportId = bindings_mod.SyntheticExportId;
pub const AccessedModule = bindings_mod.AccessedModule;
pub const AnswerMember = bindings_mod.AnswerMember;
pub const AskingExport = bindings_mod.AskingExport;
pub const Holder = bindings_mod.Holder;
pub const ImportBinding = bindings_mod.ImportBinding;
pub const RequiredName = bindings_mod.RequiredName;
pub const NamespaceBindingData = bindings_mod.NamespaceBindingData;
pub const CapturedBuiltinData = bindings_mod.CapturedBuiltinData;
pub const BuiltinMemberData = bindings_mod.BuiltinMemberData;
pub const ModuleNameData = bindings_mod.ModuleNameData;
pub const ExportStatement = failures_mod.ExportStatement;
pub const ImportSiteKind = failures_mod.ImportSiteKind;
pub const ModuleFailureKind = failures_mod.ModuleFailureKind;
pub const ModuleRef = failures_mod.ModuleRef;
pub const PendingFailure = failures_mod.PendingFailure;
pub const SitePart = failures_mod.SitePart;
pub const WrittenPart = failures_mod.WrittenPart;
pub const ExportFailureData = failures_mod.ExportFailureData;
pub const FileRole = interop_mod.FileRole;
pub const ImportPhase = interop_mod.ImportPhase;
pub const Interop = interop_mod.Interop;
pub const ModuleKind = interop_mod.ModuleKind;
pub const SyntheticExportRule = interop_mod.SyntheticExportRule;
pub const ImportTypeKind = requests_mod.ImportTypeKind;
pub const RangeU32 = requests_mod.RangeU32;
pub const ImportId = u32;
pub const PatId = u32;
pub const ImportSpecId = u32;
pub const KNOWN_DEFAULT: u32 = 1;
pub const SYMBOL_NONE: u32 = 0xFFFF_FFFF;
pub const mirrorsAnObject = deferred_mod.mirrorsAnObject;

// ---------------------------------------------------------------------------
// Core binding enums and structs (1:1 with imports.rs)
// ---------------------------------------------------------------------------

pub struct SyntheticPendingData { module: ModuleRef, name: Atom }

pub struct CapturedBuiltinPendingData { module: ModuleRef, name: Atom, member: BuiltinId }

pub union(enum) PendingBinding { Bound: ImportBinding, Synthetic: SyntheticPendingData, CapturedBuiltin: CapturedBuiltinPendingData }

pub enum KnownMarker: u8 { Present = 0, Absent = 1 }

pub enum MemberKind: u8 { NamespaceObject = 0, ExportsObject = 1, DefaultValue = 2, NamedSlot = 3 }

pub struct FixedMember { kind: MemberKind, name: Atom, slot: u32 }

pub union(enum) NamedMember { Binding: PendingBinding, Fixed: FixedMember }

pub union(enum) FinishedNamedMember { Binding: ImportBinding, Fixed: FixedMember }

pub enum JsxImport: u8 {
    Jsx = 0,
    Jsxs = 1,
    JsxDev = 2,
    Fragment = 3,
    CreateElement = 4,
    fn siteKind(): ImportSiteKind {
        return switch (_) { .Jsx, .Jsxs, .JsxDev, .Fragment => .JsxRuntime, .CreateElement => .JsxPackage };
    }
    fn exportName(): []const u8 {
        return switch (_) { .Jsx => "jsx", .Jsxs => "jsxs", .JsxDev => "jsxDEV", .Fragment => "Fragment", .CreateElement => "createElement" };
    }
}

pub struct PendingJsxImport { import_kind: JsxImport, binding: PendingBinding, exporter: ModuleRef? }

pub struct SymbolPendingPair { symbol: SymbolId, binding: PendingBinding }

pub struct SymbolFinishedPair { symbol: SymbolId, binding: ImportBinding }

pub struct ExprPendingPair { expr: ExprId, binding: PendingBinding }

pub struct ExprFinishedPair { expr: ExprId, binding: ImportBinding }

pub struct ExprAccessedPair { expr: ExprId, accessed: AccessedModule }

pub struct ExprFixedMember { expr: ExprId, module: ModuleRef, member: FixedMember }

pub struct AtomSymbolPair { name: Atom, symbol: SymbolId }

pub struct SpreadNamespaceEntry {
    expr: ExprId, entries: std.array_list.Managed(AtomSymbolPair),
    ~init() { _.entries.deinit(); }
}

pub struct ModuleAtomKey {
    module: ModuleRef, name: Atom,
    fn eql(other: ModuleAtomKey): bool { return _.module.eql(other.module) && _.name == other.name; }
}

pub struct ModuleAtomNamedMember { key: ModuleAtomKey, member: NamedMember }

pub struct FinishedModuleAtomNamedMember { key: ModuleAtomKey, member: FinishedNamedMember }

pub struct CalledMemberEntry { caller: ModuleRef, target: ModuleRef, name: Atom }

pub struct ExprAnswerMemberPair { expr: ExprId, answer: AnswerMember }

pub struct SymbolAtomPair { symbol: SymbolId, name: Atom }

pub struct CopyCalledThroughEntry { symbol: SymbolId, module: ModuleRef, name: Atom }

pub struct UnreadSiteEntry { expr: ExprId, is_unread: bool }

pub struct DestructuredHolderEntry { expr: ExprId, symbol: SymbolId, module: ModuleRef }

pub struct PatModuleEntry { pat: PatId, module: ModuleRef }

pub struct FileIdPair { owner: FileId, target: FileId }

pub struct FileAtomPair { file: FileId, name: Atom }

pub struct SpiesOnUnknownObjects {
    has_unknown_spy: bool, spied_calls: std.array_list.Managed(ExprId),
    static fn init(alloc: std.mem.Allocator): SpiesOnUnknownObjects {
        return SpiesOnUnknownObjects{ has_unknown_spy: false, spied_calls: std.array_list.Managed(ExprId).init(alloc) };
    }
    ~init() { _.spied_calls.deinit(); }
}

pub struct FileImports {
    bindings: std.array_list.Managed(SymbolPendingPair), members: std.array_list.Managed(ExprPendingPair),
    accessed: std.array_list.Managed(ExprAccessedPair), fixed_members: std.array_list.Managed(ExprFixedMember),
    namespaces_spread: std.array_list.Managed(SpreadNamespaceEntry), named_members: std.array_list.Managed(ModuleAtomNamedMember),
    called_members: std.array_list.Managed(CalledMemberEntry), called_namespace_members: std.array_list.Managed(ModuleAtomKey),
    jsx: std.array_list.Managed(PendingJsxImport), namespace_values: std.array_list.Managed(ModuleRef),
    imported_namespaces: std.array_list.Managed(ModuleRef), exports_values: std.array_list.Managed(ModuleRef),
    holders: std.array_list.Managed(Holder), answer_members: std.array_list.Managed(ExprAnswerMemberPair),
    names_read_on_answers: std.array_list.Managed(SymbolAtomPair),
    copies_called_through: std.array_list.Managed(CopyCalledThroughEntry), unread_sites: std.array_list.Managed(UnreadSiteEntry),
    destructured_holders: std.array_list.Managed(DestructuredHolderEntry),
    patterns_of_import_calls: std.array_list.Managed(PatModuleEntry), members_of_import_calls: std.array_list.Managed(ExprId),
    owners_behind_import_calls: std.array_list.Managed(FileIdPair), required_names: std.array_list.Managed(RequiredName),
    names_searched_behind_stars: std.array_list.Managed(FileAtomPair), replaced_variables: std.array_list.Managed(Sym),
    replaced_names: std.array_list.Managed(ModuleAtomKey), namespaces_handed_out: std.array_list.Managed(ModuleRef),
    namespaces_spied_on_whole: std.array_list.Managed(ModuleRef), spies_on_unknown_objects: SpiesOnUnknownObjects,
    mocked_modules: std.array_list.Managed(ModuleRef), mocks_any_module: bool,
    library_modules_answered_for: std.array_list.Managed(RuntimeModule), failures: std.array_list.Managed(PendingFailure),
    fails_where_it_is_linked: bool,
    static fn init(alloc: std.mem.Allocator): FileImports {
        return FileImports{
            bindings: std.array_list.Managed(SymbolPendingPair).init(alloc),
            members: std.array_list.Managed(ExprPendingPair).init(alloc),
            accessed: std.array_list.Managed(ExprAccessedPair).init(alloc),
            fixed_members: std.array_list.Managed(ExprFixedMember).init(alloc),
            namespaces_spread: std.array_list.Managed(SpreadNamespaceEntry).init(alloc),
            named_members: std.array_list.Managed(ModuleAtomNamedMember).init(alloc),
            called_members: std.array_list.Managed(CalledMemberEntry).init(alloc),
            called_namespace_members: std.array_list.Managed(ModuleAtomKey).init(alloc),
            jsx: std.array_list.Managed(PendingJsxImport).init(alloc),
            namespace_values: std.array_list.Managed(ModuleRef).init(alloc),
            imported_namespaces: std.array_list.Managed(ModuleRef).init(alloc),
            exports_values: std.array_list.Managed(ModuleRef).init(alloc), holders: std.array_list.Managed(Holder).init(alloc),
            answer_members: std.array_list.Managed(ExprAnswerMemberPair).init(alloc),
            names_read_on_answers: std.array_list.Managed(SymbolAtomPair).init(alloc),
            copies_called_through: std.array_list.Managed(CopyCalledThroughEntry).init(alloc),
            unread_sites: std.array_list.Managed(UnreadSiteEntry).init(alloc),
            destructured_holders: std.array_list.Managed(DestructuredHolderEntry).init(alloc),
            patterns_of_import_calls: std.array_list.Managed(PatModuleEntry).init(alloc),
            members_of_import_calls: std.array_list.Managed(ExprId).init(alloc),
            owners_behind_import_calls: std.array_list.Managed(FileIdPair).init(alloc),
            required_names: std.array_list.Managed(RequiredName).init(alloc),
            names_searched_behind_stars: std.array_list.Managed(FileAtomPair).init(alloc),
            replaced_variables: std.array_list.Managed(Sym).init(alloc),
            replaced_names: std.array_list.Managed(ModuleAtomKey).init(alloc),
            namespaces_handed_out: std.array_list.Managed(ModuleRef).init(alloc),
            namespaces_spied_on_whole: std.array_list.Managed(ModuleRef).init(alloc),
            spies_on_unknown_objects: SpiesOnUnknownObjects.init(alloc),
            mocked_modules: std.array_list.Managed(ModuleRef).init(alloc), mocks_any_module: false,
            library_modules_answered_for: std.array_list.Managed(RuntimeModule).init(alloc),
            failures: std.array_list.Managed(PendingFailure).init(alloc), fails_where_it_is_linked: false,
        };
    }
    ~init() {
        _.bindings.deinit(); _.members.deinit(); _.accessed.deinit(); _.fixed_members.deinit();
        for (*s of _.namespaces_spread.items) { s.entries.deinit(); }
        _.namespaces_spread.deinit(); _.named_members.deinit(); _.called_members.deinit(); _.called_namespace_members.deinit();
        _.jsx.deinit(); _.namespace_values.deinit(); _.imported_namespaces.deinit(); _.exports_values.deinit();
        _.holders.deinit(); _.answer_members.deinit(); _.names_read_on_answers.deinit(); _.copies_called_through.deinit();
        _.unread_sites.deinit(); _.destructured_holders.deinit(); _.patterns_of_import_calls.deinit();
        _.members_of_import_calls.deinit(); _.owners_behind_import_calls.deinit(); _.required_names.deinit();
        _.names_searched_behind_stars.deinit(); _.replaced_variables.deinit(); _.replaced_names.deinit();
        _.namespaces_handed_out.deinit(); _.namespaces_spied_on_whole.deinit(); _.spies_on_unknown_objects.spied_calls.deinit();
        _.mocked_modules.deinit(); _.library_modules_answered_for.deinit(); _.failures.deinit();
    }
}

pub const UNUSED: PendingBinding = PendingBinding{ .Bound = ImportBinding{ .Unused = undefined } };
pub const UNBOUND: PendingBinding = PendingBinding{ .Bound = ImportBinding{ .Unbound = undefined } };

// ---------------------------------------------------------------------------
// Decoupled host views & callbacks
// ---------------------------------------------------------------------------

pub struct FindMarker {
    ctx: *!?, call: *const fn(*!?, ModuleRef): KnownMarker?,
    fn query(module: ModuleRef): KnownMarker? { return _.call(_.ctx, module); }
}

pub struct IsRequiredByStar {
    ctx: *!?, call: *const fn(*!?, FileId, ExprId): bool,
    fn query(file: FileId, expr: ExprId): bool { return _.call(_.ctx, file, expr); }
}

pub struct IsHolderInErasedGetter {
    ctx: *!?, call: *const fn(*!?, FileId, ExprId): bool,
    fn query(file: FileId, expr: ExprId): bool { return _.call(_.ctx, file, expr); }
}

pub struct SyntheticExportLookup {
    ctx: *!?, id_of_fn: *const fn(*!?, ModuleRef, Atom): SyntheticExportId,
    fn idOf(module: ModuleRef, name: Atom): SyntheticExportId { return _.id_of_fn(_.ctx, module, name); }
}

pub union(enum) ScannedSite { Unresolved: void, Erased: void, Module: ModuleRef, Candidates: RangeU32, AllModules: void }

pub union(enum) ImportSpecifier { Constant: Atom, Pattern: u32, OneOf: RangeU32, Unknown: void }

pub struct ImportSiteRecord { kind: ImportSiteKind, specifier: ImportSpecifier }

pub struct SpelledModuleEntry { spelling: Atom, module: ModuleRef }

pub struct FileScanView { sites: []const ScannedSite, spellings: []const SpelledModuleEntry }

pub struct ImportDeclInfo {
    default_atom: Atom?, default_pos: u32, namespace_atom: Atom?, named_start: u32, named_end: u32, phase: ImportPhase,
}

pub struct ImportSpecInfo { imported: Atom, start: u32, end: u32, import_id: ImportId }

pub union(enum) DeclKind { ImportDefault: ImportId, ImportNamespace: ImportId, ImportSpec: ImportSpecId, Other: void }

pub enum BindingKind: u8 { Import = 0, Local = 1, Param = 2, Other = 3 }

pub struct SpyCallInfo { call: ExprId, name: Atom? }

pub enum ResolutionTag: u8 {
    Variable = 0,
    Namespace = 1,
    RuntimeMember = 2,
    Synthetic = 3,
    LiveName = 4,
    DynamicStar = 5,
    Unloadable = 6,
    NotFound = 7,
    Ambiguous = 8,
}

pub struct RuntimeMemberData { module: RuntimeModule, name: Atom }

pub struct DynamicStarData { module: FileId, name: Atom }

pub union(enum) Resolution {
    Variable: Sym,
    Namespace: NamespaceBindingData,
    RuntimeMember: RuntimeMemberData,
    Synthetic: ModuleNameData,
    LiveName: ModuleNameData,
    DynamicStar: DynamicStarData,
    Unloadable: void,
    NotFound: void,
    Ambiguous: void,
}

pub enum RequirementKind: u8 { None = 0, Name = 1, NameOfMocks = 2 }

pub struct Requirement { kind: RequirementKind, module: ModuleRef, name: Atom, is_found_unless_mocked: bool }

pub struct ResolvedName {
    resolution: Resolution, requirement: Requirement, can_be_ambiguous_flag: bool,
    fn canBeAmbiguous(): bool { return _.can_be_ambiguous_flag; }
    fn requiredName(): RequiredName? {
        if (_.requirement.kind == .None) return null;
        return RequiredName{
            module: _.requirement.module, name: _.requirement.name, is_found_unless_mocked: _.requirement.is_found_unless_mocked,
            asked_by: null,
        };
    }
}

pub struct ExportTableEntry { name: Atom, resolved: ResolvedName }

pub enum ModuleExportResultTag: u8 { Found = 0, PropertyOfNamespace = 1, Absent = 2, Unknown = 3, HeldByNamespace = 4 }

pub struct ModuleExportResult { tag: ModuleExportResultTag, builtin: BuiltinId }

pub enum StandsForKind: u8 { ImportedNamespace = 0, Exports = 1 }

pub struct StandsFor { kind: StandsForKind, module: ModuleRef }

pub struct ImportsHostView {
    ctx: *!?, compiled_files: []const FileId, record_files: []const FileId, reloadable_commonjs_files: []const FileId,
    mocked_library_modules: []const RuntimeModule, unlocked_builtins: []const u32, runs_tests: bool, hands_on_any_module: bool,
    mocks_any_module: bool, typescript_drops_absent_exports: bool, spies_under_any_name: bool,
    loader_functions_answer_requires: bool, has_modules_replaced_in_text: bool, has_exports_spied_in_text: bool,
    has_sibling_forms: bool, run_names_spied: []const Atom, run_exports_spied_in_text_names: []const Atom,
    // Callbacks into Files / ModuleSet / ExportTables / Scans / Order / Builtins
    file_role_fn: *const fn(*!?, FileId): FileRole, file_is_js_fn: *const fn(*!?, FileId): bool,
    file_has_parsed_source_fn: *const fn(*!?, FileId): bool, file_hands_spy_on_fn: *const fn(*!?, FileId): bool,
    file_spy_calls_fn: *const fn(*!?, FileId): []const SpyCallInfo, file_is_spy_read_fn: *const fn(*!?, FileId, ExprId): bool,
    file_imports_len_fn: *const fn(*!?, FileId): u32, file_import_decl_fn: *const fn(*!?, FileId, ImportId): ImportDeclInfo,
    file_import_spec_fn: *const fn(*!?, FileId, ImportSpecId): ImportSpecInfo,
    file_import_sites_fn: *const fn(*!?, FileId): []const ImportSiteRecord,
    file_import_site_index_fn: *const fn(*!?, FileId, ImportSiteKind): usize?,
    file_imports_used_without_read_fn: *const fn(*!?, FileId): []const SymbolId,
    file_unused_import_symbols_fn: *const fn(*!?, FileId): []const SymbolId,
    file_has_runtime_value_fn: *const fn(*!?, FileId, SymbolId): bool, file_symbol_has_value_flag_fn: *const fn(*!?, Sym): bool,
    file_has_symbol_to_combine_fn: *const fn(*!?, Sym): bool, file_declared_symbol_fn: *const fn(*!?, FileId, DeclKind): SymbolId,
    file_binding_kind_fn: *const fn(*!?, FileId, SymbolId): BindingKind,
    file_symbol_decls_fn: *const fn(*!?, FileId, SymbolId): []const DeclKind,
    file_is_dead_expr_fn: *const fn(*!?, FileId, ExprId): bool, file_jsx_imports_fn: *const fn(*!?, FileId): []const JsxImport,
    file_alternatives_fn: *const fn(*!?, FileId, RangeU32): []const ImportSpecifier,
    file_scan_fn: *const fn(*!?, FileId): FileScanView, file_atom_bytes_fn: *const fn(*!?, Atom): []const u8,
    file_intern_atom_fn: *const fn(*!?, []const u8): Atom, file_is_replaced_in_text_fn: *const fn(*!?, FileId): bool,
    file_names_spied_in_text_fn: *const fn(*!?, FileId): []const Atom,
    file_module_exports_names_fn: *const fn(*!?, FileId): []const Atom,
    file_mock_reader_names_fn: *const fn(*!?, FileId, ExprId, ModuleRef?): ([]const Atom)?,
    file_import_call_type_kind_fn: *const fn(*!?, FileId, usize, ExprId): ImportTypeKind?,
    module_behind_fn: *const fn(*!?, ModuleRef): ModuleRef, module_interop_fn: *const fn(*!?, ModuleRef): Interop,
    module_forms_of_fn: *const fn(*!?, ModuleRef): []const ModuleRef,
    module_sibling_forms_fn: *const fn(*!?, ModuleRef, ImportTypeKind?): []const ModuleRef,
    module_table_file_fn: *const fn(*!?, ModuleRef): FileId?, module_is_evicted_fn: *const fn(*!?, ModuleRef): bool,
    order_half_at_link_fn: *const fn(*!?, ModuleRef): bool, order_is_code_of_program_fn: *const fn(*!?, ModuleRef): bool,
    table_names_fn: *const fn(*!?, FileId): []const ExportTableEntry,
    table_own_names_fn: *const fn(*!?, FileId): []const ExportTableEntry,
    table_resolve_in_fn: *const fn(*!?, ModuleRef, Atom): ResolvedName,
    table_resolve_required_fn: *const fn(*!?, ModuleRef, Atom): ResolvedName,
    table_is_hidden_from_ns_fn: *const fn(*!?, ModuleRef, Atom): bool, table_cjs_is_half_fn: *const fn(*!?, ModuleRef): bool,
    table_cjs_is_replaced_late_fn: *const fn(*!?, ModuleRef): bool,
    table_cjs_has_name_once_run_fn: *const fn(*!?, ModuleRef, Atom): bool,
    table_cjs_exports_ordinary_fn: *const fn(*!?, ModuleRef): bool,
    table_files_searched_for_fn: *const fn(*!?, FileId, Atom): []const FileId,
    table_names_behind_fn: *const fn(*!?, FileId, Atom): []const FileAtomPair,
    table_find_indirect_name_fn: *const fn(*!?, FileId, usize): (struct { site: u32, name: Atom })?,
    table_find_indirect_site_fn: *const fn(*!?, FileId, usize): u32?,
    table_exports_imported_name_fn: *const fn(*!?, FileId, u32, Atom): bool,
    table_find_where_names_lead_fn: *const fn(*!?, ModuleRef, Atom): ModuleAtomKey,
    table_find_mock_may_settle_fn: *const fn(*!?, FileId, Atom): bool,
    table_find_stmt_ahead_of_stars_fn: *const fn(*!?, FileId, Atom): bool,
    table_is_barrel_unmocked_fn: *const fn(*!?, ModuleRef): bool,
    table_files_stars_bring_from_fn: *const fn(*!?, FileId, Atom): []const FileId,
    builtin_object_replacing_ns_fn: *const fn(*!?, RuntimeModule): BuiltinId?,
    builtin_canonical_id_fn: *const fn(*!?, BuiltinId): BuiltinId,
    builtin_find_module_export_fn: *const fn(*!?, RuntimeModule, Atom): ModuleExportResult,
    builtin_is_member_of_runtime_fn: *const fn(*!?, RuntimeModule, Atom): bool,
    builtin_is_property_store_replaces_fn: *const fn(*!?, BuiltinId, []const u32): bool,
    builtin_specifier_of_fn: *const fn(*!?, RuntimeModule): []const u8,
    builtin_find_module_named_fn: *const fn(*!?, []const u8): RuntimeModule?,
    deferred_exports_contains_fn: *const fn(*!?, RuntimeModule, []const u8): bool,
    known_members_has_fn: *const fn(*!?, ModuleRef, Atom): bool,
    files_that_sites_name_fn: *const fn(*!?, std.mem.Allocator): []const bool,
    // Hooks for sibling sub-passes (namespace_members / test_replacements)
    on_bind_namespace_members_fn: (*const fn(*!?, *FileBinder))?, on_note_what_spy_may_reach_fn: (*const fn(*!?, *FileBinder))?,
    on_note_loads_handed_out_fn: (*const fn(*!?, *FileBinder))?, on_collect_mocked_modules_fn: (*const fn(*!?, *FileBinder))?,
    on_look_at_fn: (*const fn(*!?, *FileBinder, StandsFor))?, on_look_at_jsx_module_fn: (*const fn(*!?, *FileBinder, ModuleRef))?,
}

// ---------------------------------------------------------------------------
// Helpers: binary search & set membership
// ---------------------------------------------------------------------------

fn binarySearchU32(haystack: []const u32, needle: u32): bool {
    let lo: usize = 0;
    let hi: usize = haystack.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const val = haystack[mid];
        if (val == needle) return true;
        if (val < needle) {
            lo = mid + 1;
        } else { hi = mid; }
    }
    return false;
}

pub fn mayNameValue(host: *const ImportsHostView, alias: Sym): bool {
    return host.file_symbol_has_value_flag_fn(host.ctx, alias)
        || host.file_has_symbol_to_combine_fn(host.ctx, alias);
}

pub fn findImportedValueSite(
    host: *const ImportsHostView, file: FileId, scan: FileScanView, import_id: ImportId, symbol: SymbolId,
): usize? {
    const site_opt = host.file_import_site_index_fn(host.ctx, file, ImportSiteKind{ .Import = import_id });
    const _opt_site = site_opt;
    if (_opt_site == null) return null; const site = _opt_site.?;
    const used_without_read = host.file_imports_used_without_read_fn(host.ctx, file);
    const unused = host.file_unused_import_symbols_fn(host.ctx, file);
    const is_unused = binarySearchU32(unused, symbol);
    const has_runtime = host.file_has_runtime_value_fn(host.ctx, file, symbol);
    const is_erased = switch (scan.sites[site]) { .Erased => true, else => false };
    let is_elided = is_unused || !has_runtime || is_erased;
    if (!is_elided && host.file_role_fn(host.ctx, file) == .Checked) {
        const is_read = !binarySearchU32(used_without_read, symbol);
        const has_value_meaning = is_read || mayNameValue(host, Sym{ file: file, id: symbol });
        if (!has_value_meaning) is_elided = true;
    }
    if (is_elided) return null;
    return site;
}

pub fn finishBinding(binding: PendingBinding, synthetic: SyntheticExportLookup): ImportBinding {
    return switch (binding) {
        .Bound b => b,
        .Synthetic s => ImportBinding{ .Synthetic = synthetic.idOf(s.module, s.name) },
        .CapturedBuiltin c => ImportBinding{
            .CapturedBuiltin = CapturedBuiltinData{ member: c.member, export_id: synthetic.idOf(c.module, c.name) },
        },
    };
}

pub fn finishNamedMembers(
    alloc: std.mem.Allocator, members: []const ModuleAtomNamedMember, synthetic: SyntheticExportLookup,
): std.array_list.Managed(FinishedModuleAtomNamedMember)! {
    let out = std.array_list.Managed(FinishedModuleAtomNamedMember).init(alloc);
    errdefer out.deinit();
    out.ensureTotalCapacity(members.len)?;
    for (entry of members) {
        const finished: FinishedNamedMember = switch (entry.member) {
            .Binding b => FinishedNamedMember{ .Binding = finishBinding(b, synthetic) },
            .Fixed f => FinishedNamedMember{ .Fixed = f },
        };
        out.appendAssumeCapacity(FinishedModuleAtomNamedMember{ key: entry.key, member: finished });
    }
    return out;
}

pub fn finishSymbolBindings(
    alloc: std.mem.Allocator, bindings: []const SymbolPendingPair, synthetic: SyntheticExportLookup,
): std.array_list.Managed(SymbolFinishedPair)! {
    let out = std.array_list.Managed(SymbolFinishedPair).init(alloc);
    errdefer out.deinit();
    out.ensureTotalCapacity(bindings.len)?;
    for (entry of bindings) {
        out.appendAssumeCapacity(SymbolFinishedPair{ symbol: entry.symbol, binding: finishBinding(entry.binding, synthetic) });
    }
    return out;
}

pub fn finishExprBindings(
    alloc: std.mem.Allocator, bindings: []const ExprPendingPair, synthetic: SyntheticExportLookup,
): std.array_list.Managed(ExprFinishedPair)! {
    let out = std.array_list.Managed(ExprFinishedPair).init(alloc);
    errdefer out.deinit();
    out.ensureTotalCapacity(bindings.len)?;
    for (entry of bindings) {
        out.appendAssumeCapacity(ExprFinishedPair{ expr: entry.expr, binding: finishBinding(entry.binding, synthetic) });
    }
    return out;
}

// ---------------------------------------------------------------------------
// Set helpers for ModuleRef, Atom, FileId, Sym, ModuleAtomKey
// ---------------------------------------------------------------------------

pub struct ModuleRefSet {
    items: std.array_list.Managed(ModuleRef),
    static fn init(alloc: std.mem.Allocator): ModuleRefSet {
        return ModuleRefSet{ items: std.array_list.Managed(ModuleRef).init(alloc) };
    }
    ~init() { _.items.deinit(); }
    fn contains(module: ModuleRef): bool {
        for (m of _.items.items) { if (m.eql(module)) return true; }
        return false;
    }
    fn isEmpty(): bool { return _.items.items.len == 0; }
    fn insert(*_, module: ModuleRef): bool! {
        if (_.contains(module)) return false;
        _.items.append(module)?;
        return true;
    }
}

pub struct ModuleAtomSet {
    items: std.array_list.Managed(ModuleAtomKey),
    static fn init(alloc: std.mem.Allocator): ModuleAtomSet {
        return ModuleAtomSet{ items: std.array_list.Managed(ModuleAtomKey).init(alloc) };
    }
    ~init() { _.items.deinit(); }
    fn contains(key: ModuleAtomKey): bool {
        for (k of _.items.items) { if (k.eql(key)) return true; }
        return false;
    }
    fn insert(*_, key: ModuleAtomKey): bool! {
        if (_.contains(key)) return false;
        _.items.append(key)?;
        return true;
    }
}

pub struct StatementKey {
    module: ModuleRef, name: Atom, export_name: Atom,
    fn eql(other: StatementKey): bool { return _.module.eql(other.module) && _.name == other.name && _.export_name == other.export_name; }
}

pub struct StatementKeySet {
    items: std.array_list.Managed(StatementKey),
    static fn init(alloc: std.mem.Allocator): StatementKeySet {
        return StatementKeySet{ items: std.array_list.Managed(StatementKey).init(alloc) };
    }
    ~init() { _.items.deinit(); }
    fn insert(*_, key: StatementKey): bool! {
        for (k of _.items.items) { if (k.eql(key)) return false; }
        _.items.append(key)?;
        return true;
    }
}

pub struct SymSet {
    items: std.array_list.Managed(Sym),
    static fn init(alloc: std.mem.Allocator): SymSet {
        return SymSet{ items: std.array_list.Managed(Sym).init(alloc) };
    }
    ~init() { _.items.deinit(); }
    fn contains(sym: Sym): bool {
        for (s of _.items.items) { if (s.eql(sym)) return true; }
        return false;
    }
    fn insert(*_, sym: Sym): bool! {
        if (_.contains(sym)) return false;
        _.items.append(sym)?;
        return true;
    }
}

pub struct FileNamesEntry {
    file: FileId, names: std.array_list.Managed(Atom), is_unknown: bool,
    static fn init(alloc: std.mem.Allocator, file: FileId): FileNamesEntry {
        return FileNamesEntry{ file: file, names: std.array_list.Managed(Atom).init(alloc), is_unknown: false };
    }
    ~init() { _.names.deinit(); }
}

pub struct NamesOfMocksBuilder {
    alloc: std.mem.Allocator, entries: std.array_list.Managed(FileNamesEntry),
    static fn init(alloc: std.mem.Allocator): NamesOfMocksBuilder {
        return NamesOfMocksBuilder{ alloc: alloc, entries: std.array_list.Managed(FileNamesEntry).init(alloc) };
    }
    ~init() {
        for (*e of _.entries.items) { e.names.deinit(); }
        _.entries.deinit();
    }
    fn add(*_, host: *const ImportsHostView, module: ModuleRef, maybe_names: ([]const Atom)?): void! {
        const behind = host.module_behind_fn(host.ctx, module);
        let file = FileId{ raw: 0 };
        switch (behind) {
            .File f => { file = f; },
            else => { return; },
        }
        let found_idx: usize? = null;
        let idx: usize = 0;
        for (entry of _.entries.items) {
            if (entry.file.raw == file.raw) { found_idx = idx; break; }
            idx += 1;
        }
        if (found_idx == null) { _.entries.append(FileNamesEntry.init(_.alloc, file))?; found_idx = _.entries.items.len - 1; }
        const slot = &_.entries.items[found_idx.?];
        if (names := maybe_names) {
            if (!slot.is_unknown) {
                for (n of names) { slot.names.append(n)?; }
            }
        } else { slot.is_unknown = true; slot.names.clearRetainingCapacity(); }
    }
    fn finish(*_, out: *std.array_list.Managed(FileNamesEntry)): void! {
        for (*entry of _.entries.items) {
            if (!entry.is_unknown) {
                let copy = FileNamesEntry.init(_.alloc, entry.file);
                errdefer copy.names.deinit();
                copy.names.appendSlice(entry.names.items)?;
                out.append(copy)?;
            }
        }
    }
}

// ---------------------------------------------------------------------------
// NamespacesInSight, SpiedNames, MockedModules, ExportedByMockedModules
// ---------------------------------------------------------------------------

pub struct NamespacesInSight {
    is_every: bool, modules: ModuleRefSet,
    static fn every(alloc: std.mem.Allocator): NamespacesInSight {
        return NamespacesInSight{ is_every: true, modules: ModuleRefSet.init(alloc) };
    }
    static fn initSet(alloc: std.mem.Allocator): NamespacesInSight {
        return NamespacesInSight{ is_every: false, modules: ModuleRefSet.init(alloc) };
    }
    ~init() { _.modules.items.deinit(); }
    fn contains(module: ModuleRef): bool { if (_.is_every) return true; return _.modules.contains(module); }
}

pub struct SpiedNames {
    is_any: bool, listed: std.AutoHashMap(Atom, void),
    static fn any(alloc: std.mem.Allocator): SpiedNames {
        return SpiedNames{ is_any: true, listed: std.AutoHashMap(Atom, void).init(alloc) };
    }
    static fn initListed(alloc: std.mem.Allocator): SpiedNames {
        return SpiedNames{ is_any: false, listed: std.AutoHashMap(Atom, void).init(alloc) };
    }
    ~init() { _.listed.deinit(); }
    fn contains(name: Atom): bool { if (_.is_any) return true; return _.listed.contains(name); }
}

pub struct MockedModules {
    modules: ModuleRefSet, names_without_code: std.array_list.Managed(Atom), out_of_sight: std.array_list.Managed(ModuleRef),
    is_every: bool, files_without_code: std.AutoHashMap(u32, void), names: std.array_list.Managed(FileNamesEntry),
    spied_names: std.AutoHashMap(Atom, void),
    static fn init(alloc: std.mem.Allocator): MockedModules {
        return MockedModules{
            modules: ModuleRefSet.init(alloc), names_without_code: std.array_list.Managed(Atom).init(alloc),
            out_of_sight: std.array_list.Managed(ModuleRef).init(alloc), is_every: false,
            files_without_code: std.AutoHashMap(u32, void).init(alloc), names: std.array_list.Managed(FileNamesEntry).init(alloc),
            spied_names: std.AutoHashMap(Atom, void).init(alloc),
        };
    }
    ~init() {
        _.modules.items.deinit(); _.names_without_code.deinit(); _.out_of_sight.deinit(); _.files_without_code.deinit();
        for (*e of _.names.items) { e.names.deinit(); }
        _.names.deinit(); _.spied_names.deinit();
    }
    fn contains(module: ModuleRef): bool {
        if (_.is_every) {
            const has_code = switch (module) { .File f => !_.files_without_code.contains(f.raw), else => true };
            if (has_code) return true;
        }
        return _.modules.contains(module);
    }
    fn isEmpty(): bool { return !_.is_every && _.modules.isEmpty(); }
    fn isEveryModule(): bool { return _.is_every; }
    fn insertWithForms(*_, host: *const ImportsHostView, module: ModuleRef): void! {
        * = _.modules.insert(module)?;
        const forms = host.module_forms_of_fn(host.ctx, module);
        for (form of forms) { * = _.modules.insert(form)?; }
    }
}

pub struct ExportedByMockedModules {
    variables: SymSet, namespaces: ModuleRefSet, names_found_in_run: ModuleAtomSet,
    static fn init(alloc: std.mem.Allocator): ExportedByMockedModules {
        return ExportedByMockedModules{
            variables: SymSet.init(alloc), namespaces: ModuleRefSet.init(alloc), names_found_in_run: ModuleAtomSet.init(alloc),
        };
    }
    ~init() {
        _.variables.items.deinit(); _.namespaces.items.deinit(); _.names_found_in_run.items.deinit();
    }
}

// ---------------------------------------------------------------------------
// BindContext (lazy OnceLock caches mirrored with explicit initialized flags)
// ---------------------------------------------------------------------------

pub struct BindContext {
    alloc: std.mem.Allocator, host: *const ImportsHostView, marker: FindMarker, is_required_by_star: IsRequiredByStar,
    is_holder_in_erased_getter: IsHolderInErasedGetter, mocked: MockedModules,
    // Lazy caches (mirroring Rust OnceLock fields)
    files_that_sites_name_loaded: bool, files_that_sites_name: []const bool, exported_by_mocked_loaded: bool,
    exported_by_mocked: ExportedByMockedModules, mocked_file_names_loaded: bool, mocked_file_names: std.AutoHashMap(Atom, void),
    defaults_spied_on_loaded: bool, defaults_spied_on: ModuleRefSet, names_spied_on_loaded: bool, names_spied_on: SpiedNames,
    static fn init(
        alloc: std.mem.Allocator, host: *const ImportsHostView, marker: FindMarker, is_required_by_star: IsRequiredByStar,
        is_holder_in_erased_getter: IsHolderInErasedGetter,
    ): BindContext! {
        const mocked = findMockedModules(alloc, host)?;
        let empty_bools: [0]bool = undefined;
        return BindContext{
            alloc: alloc, host: host, marker: marker, is_required_by_star: is_required_by_star,
            is_holder_in_erased_getter: is_holder_in_erased_getter, mocked: move mocked, files_that_sites_name_loaded: false,
            files_that_sites_name: empty_bools[0..0], exported_by_mocked_loaded: false,
            exported_by_mocked: ExportedByMockedModules.init(alloc), mocked_file_names_loaded: false,
            mocked_file_names: std.AutoHashMap(Atom, void).init(alloc), defaults_spied_on_loaded: false,
            defaults_spied_on: ModuleRefSet.init(alloc), names_spied_on_loaded: false,
            names_spied_on: SpiedNames.initListed(alloc),
        };
    }
    ~init() {
        _.mocked.~init();
        _.exported_by_mocked.~init();
        _.mocked_file_names.deinit();
        _.defaults_spied_on.~init();
        _.names_spied_on.~init();
    }
    fn runsTests(): bool { return _.host.runs_tests; }
    fn ensureExportedByMocked(*_): void! {
        if (_.exported_by_mocked_loaded) return;
        for (file of _.host.compiled_files) {
            if (!_.mocked.contains(ModuleRef{ .File = file })) continue;
            const entries = _.host.table_names_fn(_.host.ctx, file);
            for (entry of entries) {
                switch (entry.resolved.resolution) {
                    .Variable v => { * = _.exported_by_mocked.variables.insert(v)?; },
                    .Namespace ns => { * = _.exported_by_mocked.namespaces.insert(ns.module)?; },
                    .Synthetic s => {
                        * = _.exported_by_mocked.names_found_in_run.insert(ModuleAtomKey{ module: s.module, name: s.name })?;
                    },
                    .LiveName l => {
                        * = _.exported_by_mocked.names_found_in_run.insert(ModuleAtomKey{ module: l.module, name: l.name })?;
                    },
                    else => {},
                }
            }
        }
        _.exported_by_mocked_loaded = true;
    }
    fn ensureMockedFileNames(*_): void! {
        if (_.mocked_file_names_loaded) return;
        for (entry of _.mocked.names.items) {
            const exports = _.host.file_module_exports_names_fn(_.host.ctx, entry.file);
            for (ex of exports) { _.mocked_file_names.put(ex, undefined)?; }
            for (n of entry.names.items) { _.mocked_file_names.put(n, undefined)?; }
        }
        _.mocked_file_names_loaded = true;
    }
    fn ensureDefaultsSpiedOn(*_): void! {
        if (_.defaults_spied_on_loaded) return;
        _.defaults_spied_on_loaded = true;
        if (!_.runsTests()) return;
        let spied = findNamesOfSpies(_.alloc, _.host)?;
        defer spied.~init();
        if (_.host.has_exports_spied_in_text) {
            for (file of _.host.compiled_files) {
                const names = _.host.file_names_spied_in_text_fn(_.host.ctx, file);
                for (name of names) {
                    const resolved = _.host.table_resolve_in_fn(_.host.ctx, ModuleRef{ .File = file }, name);
                    switch (resolved.resolution) {
                        .Synthetic s => {
                            if (s.name == KNOWN_DEFAULT) { * = _.defaults_spied_on.insert(s.module)?; }
                        },
                        else => {},
                    }
                }
            }
        }
        if (!spied.is_any && spied.listed.count() == 0) return;
        let in_sight = findNamespacesInSight(_.alloc, _.host)?;
        defer in_sight.~init();
        for (file of _.host.compiled_files) {
            const module = ModuleRef{ .File = file };
            if (!in_sight.contains(module)) continue;
            if (spied.contains(KNOWN_DEFAULT)) {
                const resolved = _.host.table_resolve_in_fn(_.host.ctx, module, KNOWN_DEFAULT);
                switch (resolved.resolution) {
                    .Synthetic s => {
                        if (s.name == KNOWN_DEFAULT) { * = _.defaults_spied_on.insert(s.module)?; }
                    },
                    else => {},
                }
            }
            const entries = _.host.table_names_fn(_.host.ctx, file);
            for (entry of entries) {
                if (spied.contains(entry.name)) {
                    switch (entry.resolved.resolution) {
                        .Synthetic s => {
                            if (s.name == KNOWN_DEFAULT) { * = _.defaults_spied_on.insert(s.module)?; }
                        },
                        else => {},
                    }
                }
            }
        }
    }
    fn ensureNamesSpiedOn(*_): void! {
        if (_.names_spied_on_loaded) return;
        _.names_spied_on_loaded = true;
        if (!_.runsTests()) return;
        let spied = findNamesOfSpies(_.alloc, _.host)?;
        if (!spied.is_any) {
            for (n of _.host.run_exports_spied_in_text_names) { spied.listed.put(n, undefined)?; }
        }
        _.names_spied_on.~init();
        _.names_spied_on = move spied;
    }
    fn ensureFilesThatSitesName(*_) {
        if (_.files_that_sites_name_loaded) return;
        _.files_that_sites_name = _.host.files_that_sites_name_fn(_.host.ctx, _.alloc);
        _.files_that_sites_name_loaded = true;
    }
}

// ---------------------------------------------------------------------------
// Module discovery helpers (1:1 with imports.rs)
// ---------------------------------------------------------------------------

pub fn findModulesOfAlternatives(
    alloc: std.mem.Allocator, host: *const ImportsHostView, file: FileId, scan: FileScanView, specifier: ImportSpecifier,
    spelled: RangeU32,
): std.array_list.Managed(ModuleRef)?! {
    const one_of_range = switch (specifier) { .OneOf r => r, else => return null };
    const spelled_slice = scan.spellings[spelled.start..spelled.end];
    const alternatives = host.file_alternatives_fn(host.ctx, file, one_of_range);
    let out = std.array_list.Managed(ModuleRef).init(alloc);
    errdefer out.deinit();
    for (alt of alternatives) {
        switch (alt) {
            .Constant text => {
                let found: ModuleRef? = null;
                for (entry of spelled_slice) {
                    if (entry.spelling == text) { found = entry.module; break; }
                }
                if (m := found) {
                    out.append(m)?;
                } else { out.deinit(); return null; }
            },
            .Pattern, .OneOf, .Unknown => { out.deinit(); return null; },
        }
    }
    return out;
}

fn findNamespacesInSight(alloc: std.mem.Allocator, host: *const ImportsHostView): NamespacesInSight! {
    if (host.hands_on_any_module) return NamespacesInSight.every(alloc);
    let found = NamespacesInSight.initSet(alloc);
    errdefer found.~init();
    for (file of host.compiled_files) {
        const sites = host.file_import_sites_fn(host.ctx, file);
        const scan = host.file_scan_fn(host.ctx, file);
        let idx: usize = 0;
        while (idx < sites.len && idx < scan.sites.len) : (idx += 1) {
            const site = sites[idx];
            const answer = scan.sites[idx];
            let answers_with_exports = false;
            let should_check = false;
            switch (site.kind) {
                .Import imp_id => {
                    const decl = host.file_import_decl_fn(host.ctx, file, imp_id);
                    if (decl.namespace_atom != null) { should_check = true; answers_with_exports = false; }
                },
                .ImportCall, .ImportByTestRunner => { should_check = true; answers_with_exports = false; },
                .ImportEquals, .Require, .ImportMetaRequire, .RequireByTestRunner => { should_check = true; answers_with_exports = true; },
                else => {},
            }
            if (!should_check) continue;
            switch (answer) {
                .Module m => {
                    const behind = host.module_behind_fn(host.ctx, m);
                    if (!answers_with_exports || host.module_interop_fn(host.ctx, behind).kind != .CommonJs) {
                        * = found.modules.insert(behind)?;
                    }
                },
                .Candidates spelled => {
                    const opt_named = findModulesOfAlternatives(alloc, host, file, scan, site.specifier, spelled)?;
                    if (named_list := opt_named) {
                        let owned_named = named_list;
                        defer owned_named.deinit();
                        for (m of owned_named.items) {
                            const behind = host.module_behind_fn(host.ctx, m);
                            if (!answers_with_exports || host.module_interop_fn(host.ctx, behind).kind != .CommonJs) {
                                * = found.modules.insert(behind)?;
                            }
                        }
                    } else { found.~init(); return NamespacesInSight.every(alloc); }
                },
                .AllModules => { found.~init(); return NamespacesInSight.every(alloc); },
                .Unresolved, .Erased => {},
            }
        }
        const entries = host.table_names_fn(host.ctx, file);
        for (entry of entries) {
            switch (entry.resolved.resolution) {
                .Namespace ns => { * = found.modules.insert(host.module_behind_fn(host.ctx, ns.module))?; },
                else => {},
            }
        }
    }
    return found;
}

fn findNamesOfSpies(alloc: std.mem.Allocator, host: *const ImportsHostView): SpiedNames! {
    let names = std.AutoHashMap(Atom, void).init(alloc);
    errdefer names.deinit();
    for (n of host.run_names_spied) { names.put(n, undefined)?; }
    let is_any_name = host.spies_under_any_name;
    for (file of host.compiled_files) {
        if (!host.file_has_parsed_source_fn(host.ctx, file)) { is_any_name = true; continue; }
        if (host.file_hands_spy_on_fn(host.ctx, file)) { is_any_name = true; }
        const calls = host.file_spy_calls_fn(host.ctx, file);
        for (spy of calls) {
            if (n := spy.name) {
                names.put(n, undefined)?;
            } else if (!host.file_is_spy_read_fn(host.ctx, file, spy.call)) { is_any_name = true; }
        }
    }
    if (is_any_name) { names.deinit(); return SpiedNames.any(alloc); }
    return SpiedNames{ is_any: false, listed: names };
}

pub fn findModulesThatProgramMayAnswerFor(
    alloc: std.mem.Allocator, host: *const ImportsHostView, file: FileId,
): std.array_list.Managed(ModuleRef)! {
    const sites = host.file_import_sites_fn(host.ctx, file);
    const scan = host.file_scan_fn(host.ctx, file);
    const is_commonjs = host.module_interop_fn(host.ctx, ModuleRef{ .File = file }).kind == .CommonJs;
    let found = std.array_list.Managed(ModuleRef).init(alloc);
    errdefer found.deinit();
    let idx: usize = 0;
    while (idx < sites.len && idx < scan.sites.len) : (idx += 1) {
        const site = sites[idx];
        const asks = switch (site.kind) {
            .Require, .RequireByTestRunner, .ImportMetaRequire, .ImportEquals => true,
            .JsxRuntime, .JsxPackage => is_commonjs,
            else => false,
        };
        if (!asks) continue;
        switch (scan.sites[idx]) {
            .Module m => { if (isAnswerableModule(m)) found.append(m)?; },
            .Candidates spelled => {
                for (sp of scan.spellings[spelled.start..spelled.end]) { if (isAnswerableModule(sp.module)) found.append(sp.module)?; }
            },
            .AllModules, .Unresolved, .Erased => {},
        }
    }
    return found;
}

fn isAnswerableModule(module: ModuleRef): bool {
    return switch (module) { .File, .Facade => true, .Runtime rt => rt != .Bun && rt != .BunTest, else => false };
}

fn findSpiedNames(alloc: std.mem.Allocator, host: *const ImportsHostView): std.AutoHashMap(Atom, void)?! {
    if (host.spies_under_any_name) return null;
    let names = std.AutoHashMap(Atom, void).init(alloc);
    errdefer names.deinit();
    for (n of host.run_names_spied) { names.put(n, undefined)?; }
    for (n of host.run_exports_spied_in_text_names) { names.put(n, undefined)?; }
    for (file of host.compiled_files) {
        if (!host.file_has_parsed_source_fn(host.ctx, file)) continue;
        if (host.file_hands_spy_on_fn(host.ctx, file)) { names.deinit(); return null; }
        const calls = host.file_spy_calls_fn(host.ctx, file);
        for (spy of calls) {
            if (n := spy.name) {
                names.put(n, undefined)?;
            } else if (!host.file_is_spy_read_fn(host.ctx, file, spy.call)) { names.deinit(); return null; }
        }
    }
    return names;
}

pub fn findMockedModules(alloc: std.mem.Allocator, host: *const ImportsHostView): MockedModules! {
    let mocked = MockedModules.init(alloc);
    errdefer mocked.~init();
    for (rt of host.mocked_library_modules) {
        const m = ModuleRef{ .Runtime = rt };
        mocked.out_of_sight.append(m)?;
        * = mocked.modules.insert(m)?;
    }
    let is_every_module = host.mocks_any_module;
    let names = NamesOfMocksBuilder.init(alloc);
    defer names.~init();
    for (file of host.reloadable_commonjs_files) {
        const m = ModuleRef{ .File = file };
        mocked.insertWithForms(host, m)?;
        names.add(host, m, null)?;
    }
    for (file of host.compiled_files) {
        const sites = host.file_import_sites_fn(host.ctx, file);
        const scan = host.file_scan_fn(host.ctx, file);
        let idx: usize = 0;
        while (idx < sites.len && idx < scan.sites.len) : (idx += 1) {
            const site = sites[idx];
            const call = switch (site.kind) { .MockModule c => c, else => continue };
            if (host.file_is_dead_expr_fn(host.ctx, file, call)) continue;
            const answer = scan.sites[idx];
            const has_no_code = switch (answer) {
                .Unresolved, .Erased => true,
                .Module m => switch (m) { .External => true, else => false },
                else => false,
            };
            if (has_no_code) {
                switch (site.specifier) {
                    .Constant name => {
                        const bytes = host.file_atom_bytes_fn(host.ctx, name);
                        const starts_dot_slash = bytes.len > 0 && (bytes[0] == '.' || bytes[0] == '/');
                        if (!starts_dot_slash) { mocked.names_without_code.append(name)?; }
                    },
                    else => {},
                }
            }
            switch (answer) {
                .Module m => {
                    mocked.insertWithForms(host, m)?;
                    const in_mock = host.file_mock_reader_names_fn(host.ctx, file, call, m);
                    names.add(host, m, in_mock)?;
                },
                .Candidates spelled => {
                    const opt_named = findModulesOfAlternatives(alloc, host, file, scan, site.specifier, spelled)?;
                    if (named_list := opt_named) {
                        let owned_named = named_list;
                        defer owned_named.deinit();
                        const in_mock = host.file_mock_reader_names_fn(host.ctx, file, call, null);
                        for (m of owned_named.items) { mocked.insertWithForms(host, m)?; names.add(host, m, in_mock)?; }
                    } else { is_every_module = true; }
                },
                .AllModules => { is_every_module = true; },
                .Unresolved, .Erased => {},
            }
        }
    }
    if (host.loader_functions_answer_requires) {
        for (file of host.compiled_files) {
            let named = findModulesThatProgramMayAnswerFor(alloc, host, file)?;
            defer named.deinit();
            for (m of named.items) { mocked.insertWithForms(host, m)?; names.add(host, m, null)?; }
        }
    }
    if (host.has_modules_replaced_in_text) {
        for (file of host.compiled_files) {
            if (host.file_is_replaced_in_text_fn(host.ctx, file)) {
                const m = ModuleRef{ .File = file };
                mocked.insertWithForms(host, m)?;
                names.add(host, m, null)?;
            }
        }
    }
    if (is_every_module) {
        mocked.is_every = true;
        for (file of host.record_files) {
            if (host.file_role_fn(host.ctx, file) == .TypesOnly) { mocked.files_without_code.put(file.raw, undefined)?; }
        }
    } else {
        const opt_spied = findSpiedNames(alloc, host)?;
        if (of_spies := opt_spied) {
            names.finish(&mocked.names)?;
            mocked.spied_names.deinit();
            mocked.spied_names = of_spies;
        }
    }
    return mocked;
}

// ---------------------------------------------------------------------------
// ImportedItem & collection
// ---------------------------------------------------------------------------

pub struct ImportedNameItem { name: Atom, part: SitePart, start: u32, end: u32 }

pub union(enum) ImportedItem { Namespace: void, Name: ImportedNameItem }

pub struct DeclImportedItem { decl: DeclKind, item: ImportedItem }

pub fn collectImportedItems(
    alloc: std.mem.Allocator, host: *const ImportsHostView, file: FileId, import_id: ImportId,
): std.array_list.Managed(DeclImportedItem)! {
    let out = std.array_list.Managed(DeclImportedItem).init(alloc);
    errdefer out.deinit();
    const imp = host.file_import_decl_fn(host.ctx, file, import_id);
    if (def_atom := imp.default_atom) {
        const def_len = host.file_atom_bytes_fn(host.ctx, def_atom).len as u32;
        out.append(DeclImportedItem{
            decl: DeclKind{ .ImportDefault = import_id },
            item: ImportedItem{
                .Name = ImportedNameItem{
                    name: KNOWN_DEFAULT,
                    part: SitePart{ .Name = 0 },
                    start: imp.default_pos, end: imp.default_pos + def_len,
                },
            },
        })?;
    }
    if (imp.namespace_atom != null) {
        out.append(DeclImportedItem{
            decl: DeclKind{ .ImportNamespace = import_id },
            item: ImportedItem{ .Namespace = undefined },
        })?;
    }
    let position: u32 = 1;
    let spec_id: u32 = imp.named_start;
    while (spec_id < imp.named_end) : (spec_id += 1) {
        const spec = host.file_import_spec_fn(host.ctx, file, spec_id);
        out.append(DeclImportedItem{
            decl: DeclKind{ .ImportSpec = spec_id },
            item: ImportedItem{
                .Name = ImportedNameItem{
                    name: spec.imported,
                    part: SitePart{ .Name = position },
                    start: spec.start, end: spec.end,
                },
            },
        })?;
        position += 1;
    }
    return out;
}

// ---------------------------------------------------------------------------
// FileBinder (1:1 with imports.rs)
// ---------------------------------------------------------------------------

fn lessThanSymbolPending(_: void, a: SymbolPendingPair, b: SymbolPendingPair): bool { return a.symbol < b.symbol; }

fn lessThanExprPending(_: void, a: ExprPendingPair, b: ExprPendingPair): bool { return a.expr < b.expr; }

pub struct FileBinder {
    alloc: std.mem.Allocator, context: *BindContext, file: FileId, scan: FileScanView, imports: FileImports,
    required_name_set: ModuleAtomSet, statements_listed: StatementKeySet, namespace_value_set: ModuleRefSet,
    exports_value_set: ModuleRefSet,
    static fn init(alloc: std.mem.Allocator, context: *BindContext, file: FileId): FileBinder {
        const scan = context.host.file_scan_fn(context.host.ctx, file);
        return FileBinder{
            alloc: alloc, context: context, file: file, scan: scan, imports: FileImports.init(alloc),
            required_name_set: ModuleAtomSet.init(alloc), statements_listed: StatementKeySet.init(alloc),
            namespace_value_set: ModuleRefSet.init(alloc), exports_value_set: ModuleRefSet.init(alloc),
        };
    }
    ~init() {
        _.imports.~init();
        _.required_name_set.~init();
        _.statements_listed.~init();
        _.namespace_value_set.~init();
        _.exports_value_set.~init();
    }
    fn bindFile(*_): FileImports! {
        const host = _.context.host;
        _.addRequiredExportNames()?;
        const imports_len = host.file_imports_len_fn(host.ctx, _.file);
        let imp_id: ImportId = 0;
        while (imp_id < imports_len) : (imp_id += 1) {
            let items = collectImportedItems(_.alloc, host, _.file, imp_id)?;
            defer items.deinit();
            for (entry of items.items) { _.bindSymbol(entry.decl, imp_id, entry.item)?; }
        }
        _.bindJsxImports()?;
        if (hook := host.on_bind_namespace_members_fn) { hook(host.ctx, _); }
        _.lookAtSiblingFormsOfImportCalls();
        if (hook := host.on_note_what_spy_may_reach_fn) { hook(host.ctx, _); }
        if (_.context.runsTests()) {
            if (hook := host.on_note_loads_handed_out_fn) { hook(host.ctx, _); }
        }
        if (hook := host.on_collect_mocked_modules_fn) { hook(host.ctx, _); }
        _.addNamesThatStarsBringFromMockedModules()?;
        // Sort & dedup bindings by symbol
        const empty_ctx: void = undefined;
        std.mem.sort(SymbolPendingPair, _.imports.bindings.items, empty_ctx, lessThanSymbolPending);
        if (_.imports.bindings.items.len > 1) {
            let write_idx: usize = 1;
            let read_idx: usize = 1;
            while (read_idx < _.imports.bindings.items.len) : (read_idx += 1) {
                if (_.imports.bindings.items[read_idx].symbol != _.imports.bindings.items[write_idx - 1].symbol) {
                    _.imports.bindings.items[write_idx] = _.imports.bindings.items[read_idx];
                    write_idx += 1;
                }
            }
            _.imports.bindings.shrinkRetainingCapacity(write_idx);
        }
        // Sort members by expr
        std.mem.sort(ExprPendingPair, _.imports.members.items, empty_ctx, lessThanExprPending);
        // Move out FileImports and replace with empty so ~init() doesn't double-free
        const result = move _.imports;
        _.imports = FileImports.init(_.alloc);
        return result;
    }
    fn lookAt(*_, stands_for: StandsFor) {
        const host = _.context.host;
        if (hook := host.on_look_at_fn) { hook(host.ctx, _, stands_for); }
    }
    fn lookAtSiblingFormsOfImportCalls(*_) {
        const host = _.context.host;
        if (!host.has_sibling_forms) return;
        const sites = host.file_import_sites_fn(host.ctx, _.file);
        let idx: usize = 0;
        while (idx < sites.len && idx < _.scan.sites.len) : (idx += 1) {
            const site = sites[idx];
            const call = switch (site.kind) { .ImportCall c => c, else => continue };
            const kind = host.file_import_call_type_kind_fn(host.ctx, _.file, idx, call);
            switch (_.scan.sites[idx]) {
                .Module m => {
                    const siblings = host.module_sibling_forms_fn(host.ctx, m, kind);
                    for (sibling of siblings) {
                        _.lookAt(StandsFor{ kind: .ImportedNamespace, module: sibling });
                    }
                },
                .Candidates range => {
                    for (sp of _.scan.spellings[range.start..range.end]) {
                        const siblings = host.module_sibling_forms_fn(host.ctx, sp.module, kind);
                        for (sibling of siblings) {
                            _.lookAt(StandsFor{ kind: .ImportedNamespace, module: sibling });
                        }
                    }
                },
                .AllModules, .Unresolved, .Erased => {},
            }
        }
    }
    fn bindSymbol(*_, declaration: DeclKind, import_id: ImportId, item: ImportedItem): void! {
        const host = _.context.host;
        const symbol = host.file_declared_symbol_fn(host.ctx, _.file, declaration);
        if (symbol == SYMBOL_NONE) return;
        if (host.file_binding_kind_fn(host.ctx, _.file, symbol) != .Import) return;
        const site_opt = findImportedValueSite(host, _.file, _.scan, import_id, symbol);
        const _opt_binding = site_opt;
        const binding = if (_opt_binding != null) _.bindItem(_opt_binding.?, import_id, item, symbol)? else UNUSED;
        _.imports.bindings.append(SymbolPendingPair{ symbol: symbol, binding: binding })?;
    }
    fn bindItem(*_, site: usize, import_id: ImportId, item: ImportedItem, symbol: SymbolId): PendingBinding! {
        const host = _.context.host;
        const scanned = _.scan.sites[site];
        switch (scanned) {
            .Module exporter => {
                switch (item) {
                    .Name name_item => {
                        if (copied := _.bindCopiedMember(exporter, name_item.name, symbol)) {
                            return PendingBinding{ .Bound = copied };
                        }
                        if (name_item.name == KNOWN_DEFAULT && _.isDefaultWholeExports(exporter)?) {
                            return PendingBinding{ .Bound = ImportBinding{ .Exports = exporter } };
                        }
                        const sites = host.file_import_sites_fn(host.ctx, _.file);
                        const kind = sites[site].kind;
                        const written = WrittenPart.new(site, name_item.part, kind, name_item.start, name_item.end);
                        return _.bindName(exporter, name_item.name, written)?;
                    },
                    .Namespace => {
                        const imp = host.file_import_decl_fn(host.ctx, _.file, import_id);
                        switch (imp.phase) {
                            .Evaluation => _.imports.imported_namespaces.append(exporter)?,
                            .Defer => {
                                if (host.module_interop_fn(host.ctx, exporter).kind == .CommonJs) {
                                    _.lookAt(StandsFor{ kind: .ImportedNamespace, module: exporter });
                                }
                            },
                        }
                        return PendingBinding{ .Bound = importedNamespaceBinding(host, exporter, imp.phase) };
                    },
                }
            },
            .Unresolved => return UNBOUND,
            .AllModules, .Candidates, .Erased => return UNUSED,
        }
    }
    fn bindCopiedMember(exporter: ModuleRef, name: Atom, symbol: SymbolId): ImportBinding? {
        const host = _.context.host;
        const rt = switch (exporter) { .Runtime r => r, else => return null };
        const replacing = host.builtin_object_replacing_ns_fn(host.ctx, rt);
        const _opt_obj = replacing;
        if (_opt_obj == null) return null; const obj = _opt_obj.?;
        const holder = host.builtin_canonical_id_fn(host.ctx, obj);
        const res = host.builtin_find_module_export_fn(host.ctx, rt, name);
        return switch (res.tag) {
            .Found => {
                const is_copied = name != KNOWN_DEFAULT
                    && (host.builtin_is_property_store_replaces_fn(host.ctx, res.builtin, host.unlocked_builtins)
                        || _.isExported(symbol));
                return if (is_copied) ImportBinding{
                    .BuiltinMember = BuiltinMemberData{ holder: holder, name: name },
                } else ImportBinding{ .Builtin = res.builtin };
            },
            .PropertyOfNamespace => ImportBinding{
                .BuiltinMember = BuiltinMemberData{ holder: holder, name: name },
            },
            .Absent, .Unknown, .HeldByNamespace => null,
        };
    }
    fn isDefaultWholeExports(*_, exporter: ModuleRef): bool! {
        const host = _.context.host;
        const interop = host.module_interop_fn(host.ctx, exporter);
        if (interop.kind != .CommonJs) return false;
        if (_.context.mocked.contains(exporter)) return false;
        if (host.module_is_evicted_fn(host.ctx, exporter)) return false;
        _.context.ensureDefaultsSpiedOn()?;
        if (_.context.defaults_spied_on.contains(exporter)) return false;
        if (!host.order_is_code_of_program_fn(host.ctx, exporter)) return false;
        const is_half_at_link = host.table_cjs_is_half_fn(host.ctx, exporter)
            && host.order_half_at_link_fn(host.ctx, exporter);
        const mk = _.context.marker.query(exporter);
        if (m := mk) { if (m == .Absent) return true; }
        return interop.export_rule == .CommonJsIgnoringAnnotation
            && !is_half_at_link
            && !host.table_cjs_is_replaced_late_fn(host.ctx, exporter);
    }
    fn isExported(symbol: SymbolId): bool {
        const host = _.context.host;
        const entries = host.table_names_fn(host.ctx, _.file);
        for (entry of entries) {
            switch (entry.resolved.resolution) {
                .Variable v => { if (v.file.raw == _.file.raw && v.id == symbol) return true; },
                else => {},
            }
        }
        return false;
    }
    fn resolveName(*_, exporter: ModuleRef, name: Atom): ResolveOutcome! {
        const resolved = _.context.host.table_resolve_in_fn(_.context.host.ctx, exporter, name);
        return _.bindResolvedName(exporter, name, resolved);
    }
    fn isAbsentFromMocks(*_, module: ModuleRef, name: Atom): bool! {
        const host = _.context.host;
        const resolved = host.table_resolve_in_fn(host.ctx, module, name);
        if (resolved.requirement.kind != .NameOfMocks) return false;
        if (_.context.mocked.spied_names.contains(name)) return false;
        _.context.ensureMockedFileNames()?;
        return !_.context.mocked_file_names.contains(name);
    }
    fn isHiddenFromNamespace(module: ModuleRef, name: Atom): bool {
        return _.context.host.table_is_hidden_from_ns_fn(_.context.host.ctx, module, name);
    }
    fn hasNameOnceRun(exporter: ModuleRef, name: Atom): bool {
        return _.context.host.table_cjs_has_name_once_run_fn(_.context.host.ctx, exporter, name);
    }
    fn exportsOrdinaryObject(exporter: ModuleRef): bool { return _.context.host.table_cjs_exports_ordinary_fn(_.context.host.ctx, exporter); }
    fn isMemberOfRuntimeModule(module: RuntimeModule, name: Atom): bool {
        return _.context.host.builtin_is_member_of_runtime_fn(_.context.host.ctx, module, name);
    }
    fn resolveRequiredName(*_, exporter: ModuleRef, name: Atom): ResolveOutcome! {
        const resolved = _.context.host.table_resolve_required_fn(_.context.host.ctx, exporter, name);
        return _.bindResolvedName(exporter, name, resolved);
    }
    fn isHandedOnByMockedFile(*_, handed_on: ModuleRef): bool! {
        _.context.ensureExportedByMocked()?;
        return _.context.exported_by_mocked.namespaces.contains(handed_on);
    }
    fn bindResolvedName(*_, exporter: ModuleRef, name: Atom, resolved: ResolvedName): ResolveOutcome! {
        const host = _.context.host;
        const not_found = ModuleFailureKind{
            .ExportNotFound = ExportFailureData{ exporter: exporter, name: name },
        };
        let binding: PendingBinding = UNBOUND;
        switch (resolved.resolution) {
            .Variable sym => {
                if (obj := _.findObjectImportedAs(sym)) {
                    binding = PendingBinding{ .Bound = ImportBinding{ .Builtin = obj } };
                } else {
                    binding = PendingBinding{ .Bound = ImportBinding{ .Variable = sym } };
                }
            },
            .Namespace ns => {
                const exporter_is_file = switch (exporter) { .File => true, else => false };
                if (!exporter.eql(ns.module) && exporter_is_file && _.isHandedOnByMockedFile(ns.module)?) {
                    binding = PendingBinding{
                        .Bound = ImportBinding{
                            .NamespaceRead = ModuleNameData{ module: exporter, name: name },
                        },
                    };
                } else {
                    binding = PendingBinding{
                        .Bound = ImportBinding{ .Namespace = ns },
                    };
                }
            },
            .RuntimeMember rm => {
                const rt_mod = ModuleRef{ .Runtime = rm.module };
                const imp_kind: ImportKind = if (_.context.mocked.contains(rt_mod))
                    .OfMocked
                else if (exporter.eql(rt_mod))
                    .Direct
                else
                    .ThroughAnotherModule;
                if (rt_binding := bindRuntimeMember(host, rm.module, rm.name, imp_kind)) {
                    binding = rt_binding;
                } else {
                    return ResolveOutcome{ .Err = not_found };
                }
            },
            .Synthetic s => {
                binding = PendingBinding{
                    .Synthetic = SyntheticPendingData{ module: s.module, name: s.name },
                };
            },
            .LiveName l => {
                binding = PendingBinding{
                    .Bound = ImportBinding{ .NamespaceRead = l },
                };
            },
            .DynamicStar ds => {
                binding = PendingBinding{
                    .Bound = ImportBinding{
                        .NamespaceRead = ModuleNameData{
                            module: ModuleRef{ .File = ds.module },
                            name: ds.name,
                        },
                    },
                };
            },
            .Unloadable => { binding = UNBOUND; },
            .NotFound => {
                return ResolveOutcome{ .Err = not_found };
            },
            .Ambiguous => {
                return ResolveOutcome{
                    .Err = ModuleFailureKind{
                        .ExportAmbiguous = ExportFailureData{ exporter: exporter, name: name },
                    },
                };
            },
        }
        let required_name: RequiredName? = null;
        const deferred = _.findDeferredExport(resolved.resolution);
        if (deferred != null && isFilledByLoader(binding)) {
            required_name = deferred;
        } else if (req := resolved.requiredName()) {
            const is_file_needing_override = switch (exporter) { .File f => !_.isOwnName(f, name) || _.context.mocked.contains(exporter), else => false };
            required_name = if (is_file_needing_override)
                RequiredName.new(exporter, name)
            else
                req;
        }
        return ResolveOutcome{
            .Ok = ResolvedPair{ binding: binding, required_name: required_name },
        };
    }
    fn isOwnName(file: FileId, name: Atom): bool {
        const own = _.context.host.table_own_names_fn(_.context.host.ctx, file);
        for (entry of own) { if (entry.name == name) return true; }
        return false;
    }
    fn findObjectImportedAs(variable: Sym): BuiltinId? {
        const host = _.context.host;
        if (host.file_binding_kind_fn(host.ctx, variable.file, variable.id) != .Import) return null;
        const decls = host.file_symbol_decls_fn(host.ctx, variable.file, variable.id);
        let found_import: ImportId? = null;
        for (d of decls) {
            switch (d) {
                .ImportDefault imp => { found_import = imp; break; },
                .ImportNamespace imp => { found_import = imp; break; },
                .ImportSpec spec_id => {
                    const spec = host.file_import_spec_fn(host.ctx, variable.file, spec_id);
                    if (spec.imported == KNOWN_DEFAULT) { found_import = spec.import_id; break; }
                },
                .Other => {},
            }
        }
        const _opt_imp_id = found_import;
        if (_opt_imp_id == null) return null; const imp_id = _opt_imp_id.?;
        const site_opt = host.file_import_site_index_fn(host.ctx, variable.file, ImportSiteKind{ .Import = imp_id });
        const _opt_site = site_opt;
        if (_opt_site == null) return null; const site = _opt_site.?;
        const target_scan = host.file_scan_fn(host.ctx, variable.file);
        return switch (target_scan.sites[site]) {
            .Module m => switch (m) { .Runtime rt => host.builtin_object_replacing_ns_fn(host.ctx, rt), else => null },
            else => null,
        };
    }
    fn findDeferredExport(resolution: Resolution): RequiredName? {
        const rm = switch (resolution) { .RuntimeMember r => r, else => return null };
        const host = _.context.host;
        const name_bytes = host.file_atom_bytes_fn(host.ctx, rm.name);
        if (!host.deferred_exports_contains_fn(host.ctx, rm.module, name_bytes)) return null;
        return RequiredName.new(ModuleRef{ .Runtime = rm.module }, rm.name);
    }
    fn findUnlistedName(module: ModuleRef, name: Atom): RequiredName? {
        const host = _.context.host;
        if (host.module_interop_fn(host.ctx, module).export_rule != .RuntimeModule) return null;
        const is_listed = host.known_members_has_fn(host.ctx, module, name);
        if (is_listed && !_.context.mocked.contains(module)) return null;
        return RequiredName{ module: module, name: name, is_found_unless_mocked: is_listed, asked_by: null };
    }
    fn findNameThatAMockOfAFileMayLeaveOut(exporter: ModuleRef, name: Atom, owner: ModuleRef): RequiredName? {
        const host = _.context.host;
        const exporter_is_cjs = host.module_interop_fn(host.ctx, exporter).kind == .CommonJs;
        const owner_is_cjs = host.module_interop_fn(host.ctx, owner).kind == .CommonJs;
        const is_mocked_exporter = exporter_is_cjs && _.context.mocked.contains(exporter);
        const is_mocked_owner = owner_is_cjs && _.context.mocked.contains(owner);
        if (name == KNOWN_DEFAULT || !(is_mocked_owner || is_mocked_exporter)) return null;
        switch (exporter) {
            .File f => { if (!exporter_is_cjs && _.isOwnName(f, name)) return null; },
            else => {},
        }
        if (!exporter_is_cjs) { return RequiredName.new(exporter, name); }
        return RequiredName{ module: exporter, name: name, is_found_unless_mocked: true, asked_by: null };
    }
    fn findNameThatAMockOfAnEsModuleMayLeaveOut(*_, exporter: ModuleRef, name: Atom): RequiredName?! {
        const host = _.context.host;
        if (_.context.mocked.isEmpty()) return null;
        const file_opt = host.module_table_file_fn(host.ctx, exporter);
        const _opt_file = file_opt;
        if (_opt_file == null) return null; const file = _opt_file.?;
        const searched = host.table_files_searched_for_fn(host.ctx, file, name);
        let is_searched_in_mock = false;
        for (sf of searched) {
            if (_.context.mocked.contains(ModuleRef{ .File = sf })) { is_searched_in_mock = true; break; }
        }
        const resolved = host.table_resolve_in_fn(host.ctx, exporter, name);
        const is_compared = resolved.canBeAmbiguous();
        if ((is_compared || is_searched_in_mock) && !_.required_name_set.contains(ModuleAtomKey{ module: exporter, name: name })) {
            if (is_compared) {
                const behind = host.table_names_behind_fn(host.ctx, file, name);
                if (behind.len > 1) { _.imports.names_searched_behind_stars.appendSlice(behind[1..])?; }
            } else if (searched.len > 1) {
                for (sf of searched[1..]) {
                    _.imports.names_searched_behind_stars.append(FileAtomPair{ file: sf, name: name })?;
                }
            }
        }
        if (!is_searched_in_mock) return null;
        return RequiredName{ module: exporter, name: name, is_found_unless_mocked: true, asked_by: null };
    }
    fn findNameThatAnExportStatementAsksFor(position: usize): ModuleAtomKey? {
        const host = _.context.host;
        const indirect_opt = host.table_find_indirect_name_fn(host.ctx, _.file, position);
        const _opt_indirect = indirect_opt;
        if (_opt_indirect == null) return null; const indirect = _opt_indirect.?;
        return switch (_.scan.sites[indirect.site]) {
            .Module exporter => ModuleAtomKey{ module: exporter, name: indirect.name },
            else => null,
        };
    }
    fn findExportedNameThatAMockOfAnEsModuleMayLeaveOut(*_, position: usize): RequiredName?! {
        const asked_opt = _.findNameThatAnExportStatementAsksFor(position);
        const _opt_asked = asked_opt;
        if (_opt_asked == null) return null; const asked = _opt_asked.?;
        const left_out = _.findNameThatAMockOfAnEsModuleMayLeaveOut(asked.module, asked.name)?;
        if (left_out != null) return left_out;
        const own = _.context.host.table_own_names_fn(_.context.host.ctx, _.file);
        const resolved = own[position].resolved;
        const is_listed = _.context.host.module_table_file_fn(_.context.host.ctx, asked.module) != null
            && _.isExportedByMockedModule(resolved)?;
        if (!is_listed) return null;
        return RequiredName{ module: asked.module, name: asked.name, is_found_unless_mocked: true, asked_by: null };
    }
    fn isExportedByMockedModule(*_, resolved: ResolvedName): bool! {
        if (_.context.mocked.isEmpty()) return false;
        _.context.ensureExportedByMocked()?;
        const exported = &_.context.exported_by_mocked;
        return switch (resolved.resolution) {
            .Variable v => v.file.raw != _.file.raw && exported.variables.contains(v),
            .Namespace ns => exported.namespaces.contains(ns.module),
            .Synthetic s => exported.names_found_in_run.contains(ModuleAtomKey{ module: s.module, name: s.name }),
            .LiveName l => exported.names_found_in_run.contains(ModuleAtomKey{ module: l.module, name: l.name }),
            else => false,
        };
    }
    fn bindName(*_, exporter: ModuleRef, name: Atom, written: WrittenPart): PendingBinding! {
        const outcome = _.resolveName(exporter, name)?;
        switch (outcome) {
            .Ok pair => {
                const unlisted_name = switch (pair.binding) { .Synthetic s => _.findUnlistedName(s.module, s.name), .Bound, .CapturedBuiltin => null };
                const name_of_file = switch (pair.binding) {
                    .Synthetic s => _.findNameThatAMockOfAFileMayLeaveOut(exporter, name, s.module),
                    .Bound, .CapturedBuiltin => null,
                };
                const name_of_es_module = _.findNameThatAMockOfAnEsModuleMayLeaveOut(exporter, name)?;
                if (req := pair.required_name) _.addRequiredName(req)?;
                if (req := unlisted_name) _.addRequiredName(req)?;
                if (req := name_of_file) _.addRequiredName(req)?;
                if (req := name_of_es_module) _.addRequiredName(req)?;
                return pair.binding;
            },
            .Err kind => {
                switch (kind) {
                    .ExportNotFound d => {
                        if (_.dropsAbsentExports()
                            && name != KNOWN_DEFAULT
                            && _.context.host.table_exports_imported_name_fn(_.context.host.ctx, _.file, written.order.site, name))
                        { return UNBOUND; }
                        if (_.isFoundByComputedNamesAlone() && !_.isListedByExporter(d.exporter, d.name)) {
                            _.addRequiredName(RequiredName.new(d.exporter, d.name))?;
                            return UNBOUND;
                        }
                        const lead = _.context.host.table_find_where_names_lead_fn(_.context.host.ctx, d.exporter, d.name);
                        const mock_left_out = _.findNameThatAMockOfAnEsModuleMayLeaveOut(lead.module, lead.name)?;
                        if (mock_left_out != null) {
                            _.addRequiredName(RequiredName.new(d.exporter, d.name))?;
                            return PendingBinding{
                                .Bound = ImportBinding{
                                    .NamespaceRead = ModuleNameData{ module: d.exporter, name: d.name },
                                },
                            };
                        }
                        _.imports.failures.append(written.fail(_.file, kind))?;
                        return UNBOUND;
                    },
                    .ExportAmbiguous d => {
                        if (_.isFoundByComputedNamesAlone() && !_.isListedByExporter(d.exporter, d.name)) {
                            _.addRequiredName(RequiredName.new(d.exporter, d.name))?;
                            return UNBOUND;
                        }
                        const lead = _.context.host.table_find_where_names_lead_fn(_.context.host.ctx, d.exporter, d.name);
                        const mock_left_out = _.findNameThatAMockOfAnEsModuleMayLeaveOut(lead.module, lead.name)?;
                        if (mock_left_out != null) {
                            _.addRequiredName(RequiredName.new(d.exporter, d.name))?;
                            return PendingBinding{
                                .Bound = ImportBinding{
                                    .NamespaceRead = ModuleNameData{ module: d.exporter, name: d.name },
                                },
                            };
                        }
                        _.imports.failures.append(written.fail(_.file, kind))?;
                        return UNBOUND;
                    },
                    else => { _.imports.failures.append(written.fail(_.file, kind))?; return UNBOUND; },
                }
            },
        }
    }
    fn isFoundByComputedNamesAlone(*_): bool {
        if (_.context.runsTests()) return false;
        if (_.context.host.file_role_fn(_.context.host.ctx, _.file) == .Checked) return false;
        _.context.ensureFilesThatSitesName();
        const idx = _.file.raw as usize;
        if (idx >= _.context.files_that_sites_name.len) return true;
        return !_.context.files_that_sites_name[idx];
    }
    fn isListedByExporter(exporter: ModuleRef, name: Atom): bool {
        const resolved = _.context.host.table_resolve_in_fn(_.context.host.ctx, exporter, name);
        return switch (resolved.resolution) {
            .RuntimeMember rm => !exporter.eql(ModuleRef{ .Runtime = rm.module }),
            else => false,
        };
    }
    fn dropsAbsentExports(): bool {
        return _.context.host.typescript_drops_absent_exports
            && !_.context.host.file_is_js_fn(_.context.host.ctx, _.file);
    }
    fn addRequiredName(*_, required_name: RequiredName): void! {
        const key = ModuleAtomKey{ module: required_name.module, name: required_name.name };
        const is_first = _.required_name_set.insert(key)?;
        let is_new_statement = false;
        if (asked := required_name.asked_by) {
            const stmt = asked.statement();
            is_new_statement = _.statements_listed.insert(StatementKey{
                module: required_name.module, name: required_name.name, export_name: stmt.export_name,
            })?;
        }
        if (is_first || is_new_statement) { _.imports.required_names.append(required_name)?; }
    }
    fn bindJsxImports(*_): void! {
        const host = _.context.host;
        const jsx_list = host.file_jsx_imports_fn(host.ctx, _.file);
        for (jsx_imp of jsx_list) {
            const site_kind = jsx_imp.siteKind();
            const site_opt = host.file_import_site_index_fn(host.ctx, _.file, site_kind);
            const site = site_opt.?;
            let exporter: ModuleRef? = null;
            let binding: PendingBinding = UNBOUND;
            switch (_.scan.sites[site]) {
                .Module exp => {
                    const name = host.file_intern_atom_fn(host.ctx, jsx_imp.exportName());
                    const part = SitePart{ .Name = @intFromEnum(jsx_imp) };
                    const written = WrittenPart.new(site, part, site_kind, 0, 0);
                    exporter = exp;
                    binding = _.bindName(exp, name, written)?;
                },
                .Unresolved, .AllModules, .Candidates, .Erased => {},
            }
            if (exp := exporter) {
                if (hook := host.on_look_at_jsx_module_fn) { hook(host.ctx, _, exp); }
            }
            _.imports.jsx.append(PendingJsxImport{ import_kind: jsx_imp, binding: binding, exporter: exporter })?;
        }
    }
    fn findExportStatement(position: usize, export_name: Atom): ExportStatement? {
        const host = _.context.host;
        const site_opt = host.table_find_indirect_site_fn(host.ctx, _.file, position);
        const _opt_site = site_opt;
        if (_opt_site == null) return null; const site = _opt_site.? as usize;
        const spec_opt = findSpecifierOfSite(host, _.file, _.scan, site);
        const _opt_specifier = spec_opt;
        if (_opt_specifier == null) return null; const specifier = _opt_specifier.?;
        return ExportStatement{ export_name: export_name, specifier: specifier };
    }
    fn findStarStatement(named: FileId, export_name: Atom): ExportStatement? {
        const host = _.context.host;
        const sites = host.file_import_sites_fn(host.ctx, _.file);
        let idx: usize = 0;
        while (idx < sites.len && idx < _.scan.sites.len) : (idx += 1) {
            const is_star = switch (sites[idx].kind) { .ExportStar => true, else => false };
            if (!is_star) continue;
            const matches_file = switch (_.scan.sites[idx]) {
                .Module m => switch (m) { .File f => f.raw == named.raw, else => false },
                else => false,
            };
            if (!matches_file) continue;
            switch (sites[idx].specifier) {
                .Constant specifier => {
                    return ExportStatement{ export_name: export_name, specifier: specifier };
                },
                else => {},
            }
        }
        return null;
    }
    fn addRequiredExportNames(*_): void! {
        const host = _.context.host;
        const own_names = host.table_own_names_fn(host.ctx, _.file);
        let position: usize = 0;
        for (entry of own_names) {
            const export_name = entry.name;
            const resolved = entry.resolved;
            let name_of_file: RequiredName? = null;
            switch (resolved.resolution) {
                .Synthetic s => {
                    const asked_for = _.findNameThatAnExportStatementAsksFor(position);
                    const _opt_exporter = asked_for;
                    const exporter = if (_opt_exporter != null) _opt_exporter.?.module else s.module;
                    const _opt_req_name = asked_for;
                    const req_name = if (_opt_req_name != null) _opt_req_name.?.name else s.name;
                    name_of_file = _.findNameThatAMockOfAFileMayLeaveOut(exporter, req_name, s.module);
                },
                else => {},
            }
            const is_found_by_mocks_alone = host.table_find_mock_may_settle_fn(host.ctx, _.file, export_name);
            let name_of_es_module = _.findExportedNameThatAMockOfAnEsModuleMayLeaveOut(position)?;
            if (req := name_of_es_module) {
                name_of_es_module = RequiredName{
                    module: req.module, name: req.name, is_found_unless_mocked: !is_found_by_mocks_alone, asked_by: req.asked_by,
                };
            }
            const name_that_no_link_finds = _.findNameThatNoLinkFinds(position, resolved);
            if (host.table_find_stmt_ahead_of_stars_fn(host.ctx, _.file, export_name)) {
                const searched = host.table_files_searched_for_fn(host.ctx, _.file, export_name);
                if (searched.len > 1) {
                    for (sf of searched[1..]) {
                        _.imports.names_searched_behind_stars.append(FileAtomPair{ file: sf, name: export_name })?;
                    }
                }
            }
            let asked_for_star: ModuleAtomKey? = null;
            switch (resolved.resolution) {
                .DynamicStar => {
                    if (asked := _.findNameThatAnExportStatementAsksFor(position)) {
                        if (host.table_is_barrel_unmocked_fn(host.ctx, asked.module)) { asked_for_star = asked; }
                    }
                },
                else => {},
            }
            let required_name: RequiredName? = null;
            if (req := resolved.requiredName()) {
                if (asked := asked_for_star) {
                    required_name = RequiredName{
                        module: asked.module, name: asked.name, is_found_unless_mocked: req.is_found_unless_mocked,
                        asked_by: req.asked_by,
                    };
                } else { required_name = req; }
            } else { required_name = name_of_file; }
            if (req := required_name) _.addNameRequiredByExport(position, export_name, req)?;
            if (req := name_of_es_module) _.addNameRequiredByExport(position, export_name, req)?;
            if (req := name_that_no_link_finds) _.addNameRequiredByExport(position, export_name, req)?;
            position += 1;
        }
        const all_names = host.table_names_fn(host.ctx, _.file);
        position = 0;
        for (entry of all_names) {
            const export_name = entry.name;
            const resolved = entry.resolved;
            const unlisted_name: RequiredName? = switch (resolved.resolution) {
                .RuntimeMember rm => _.findUnlistedName(ModuleRef{ .Runtime = rm.module }, rm.name),
                .Synthetic s => _.findUnlistedName(s.module, s.name),
                else => null,
            };
            const deferred: RequiredName? = switch (resolved.resolution) {
                .RuntimeMember rm => if (mirrorsAnObject(rm.module)) null else _.findDeferredExport(resolved.resolution),
                else => _.findDeferredExport(resolved.resolution),
            };
            if (req := deferred) _.addNameRequiredByExport(position, export_name, req)?;
            if (req := unlisted_name) _.addNameRequiredByExport(position, export_name, req)?;
            position += 1;
        }
    }
    fn addNamesThatStarsBringFromMockedModules(*_): void! {
        const host = _.context.host;
        const own_count = host.table_own_names_fn(host.ctx, _.file).len;
        const all_names = host.table_names_fn(host.ctx, _.file);
        if (own_count >= all_names.len) return;
        for (entry of all_names[own_count..]) {
            if (!_.isExportedByMockedModule(entry.resolved)?) continue;
            const named_files = host.table_files_stars_bring_from_fn(host.ctx, _.file, entry.name);
            for (named of named_files) {
                const asked_opt = _.findStarStatement(named, entry.name);
                const _opt_asked_by = asked_opt;
                if (_opt_asked_by == null) continue; const asked_by = _opt_asked_by.?;
                _.addRequiredName(RequiredName{
                    module: ModuleRef{ .File = named },
                    name: entry.name, is_found_unless_mocked: true,
                    asked_by: AskingExport{ .Star = asked_by },
                })?;
            }
        }
    }
    fn findNameThatNoLinkFinds(*_, position: usize, resolved: ResolvedName): RequiredName? {
        const is_missing = switch (resolved.resolution) { .NotFound, .Ambiguous => true, else => false };
        if (!is_missing || !_.isFoundByComputedNamesAlone()) return null;
        const asked_opt = _.findNameThatAnExportStatementAsksFor(position);
        const _opt_asked = asked_opt;
        if (_opt_asked == null) return null; const asked = _opt_asked.?;
        _.imports.fails_where_it_is_linked = true;
        return RequiredName.new(asked.module, asked.name);
    }
    fn addNameRequiredByExport(*_, position: usize, export_name: Atom, required_name: RequiredName): void! {
        const stmt_opt = _.findExportStatement(position, export_name);
        let asked_by: AskingExport? = null;
        if (stmt := stmt_opt) {
            asked_by = AskingExport{
                .Named = bindings_mod.NamedAskingExport{
                    statement: stmt, drops_if_absent: required_name.name != KNOWN_DEFAULT && _.dropsAbsentExports(),
                },
            };
        }
        _.addRequiredName(RequiredName{
            module: required_name.module, name: required_name.name, is_found_unless_mocked: required_name.is_found_unless_mocked,
            asked_by: asked_by,
        })?;
    }
}

pub struct ResolvedPair { binding: PendingBinding, required_name: RequiredName? }

pub union(enum) ResolveOutcome { Ok: ResolvedPair, Err: ModuleFailureKind }

// ---------------------------------------------------------------------------
// Top-level entry & runtime member helpers (1:1 with imports.rs)
// ---------------------------------------------------------------------------

pub fn bindImports(
    alloc: std.mem.Allocator, host: *const ImportsHostView, marker: FindMarker, is_required_by_star: IsRequiredByStar,
    is_holder_in_erased_getter: IsHolderInErasedGetter,
): std.array_list.Managed(FileImports)! {
    let context = BindContext.init(alloc, host, marker, is_required_by_star, is_holder_in_erased_getter)?;
    defer context.~init();
    let results = std.array_list.Managed(FileImports).init(alloc);
    errdefer {
        for (*item of results.items) { item.~init(); }
        results.deinit();
    }
    results.ensureTotalCapacity(host.compiled_files.len)?;
    for (file of host.compiled_files) {
        let binder = FileBinder.init(alloc, &context, file);
        defer binder.~init();
        const file_imports = binder.bindFile()?;
        results.appendAssumeCapacity(move file_imports);
    }
    return results;
}

pub fn findSpecifierOfSite(host: *const ImportsHostView, file: FileId, scan: FileScanView, site: usize): Atom? {
    const module_of_bun: RuntimeModule? = switch (scan.sites[site]) {
        .Module m => switch (m) {
            .Runtime rt => rt,
            .External ext => host.builtin_find_module_named_fn(host.ctx, host.file_atom_bytes_fn(host.ctx, ext.specifier)),
            else => null,
        },
        else => null,
    };
    if (rt := module_of_bun) { return host.file_intern_atom_fn(host.ctx, host.builtin_specifier_of_fn(host.ctx, rt)); }
    const sites = host.file_import_sites_fn(host.ctx, file);
    return switch (sites[site].specifier) { .Constant spec => spec, else => null };
}

fn isFilledByLoader(binding: PendingBinding): bool {
    return switch (binding) { .Synthetic, .CapturedBuiltin => true, .Bound => false };
}

fn importedNamespaceBinding(host: *const ImportsHostView, module: ModuleRef, phase: ImportPhase): ImportBinding {
    const replacement: BuiltinId? = switch (module) { .Runtime rt => host.builtin_object_replacing_ns_fn(host.ctx, rt), else => null };
    if (obj := replacement) {
        return ImportBinding{ .Builtin = obj };
    }
    return ImportBinding{
        .Namespace = NamespaceBindingData{ module: module, phase: phase },
    };
}

pub enum ImportKind: u8 { Direct = 0, ThroughAnotherModule = 1, OfMocked = 2 }

fn bindRuntimeMember(
    host: *const ImportsHostView, module: RuntimeModule, name: Atom, import_kind: ImportKind,
): PendingBinding? {
    const res = host.builtin_find_module_export_fn(host.ctx, module, name);
    if (res.tag == .Absent) return null;
    if (import_kind == .OfMocked) {
        return PendingBinding{
            .Synthetic = SyntheticPendingData{ module: ModuleRef{ .Runtime = module }, name: name },
        };
    }
    return switch (res.tag) {
        .Found => {
            if (host.builtin_is_property_store_replaces_fn(host.ctx, res.builtin, host.unlocked_builtins)) {
                return PendingBinding{
                    .CapturedBuiltin = CapturedBuiltinPendingData{
                        module: ModuleRef{ .Runtime = module },
                        name: name, member: res.builtin,
                    },
                };
            }
            return PendingBinding{ .Bound = ImportBinding{ .Builtin = res.builtin } };
        },
        .PropertyOfNamespace => {
            if (import_kind == .Direct) {
                return PendingBinding{
                    .Bound = ImportBinding{
                        .BuiltinMember = BuiltinMemberData{ holder: res.builtin, name: name },
                    },
                };
            }
            return PendingBinding{
                .Synthetic = SyntheticPendingData{ module: ModuleRef{ .Runtime = module }, name: name },
            };
        },
        .Unknown, .HeldByNamespace => PendingBinding{
            .Synthetic = SyntheticPendingData{ module: ModuleRef{ .Runtime = module }, name: name },
        },
        .Absent => null,
    };
}
