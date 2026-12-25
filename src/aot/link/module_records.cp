// Source: bun-v1.5.0 src/aot/link/module_records.rs | Eco: decouple

import builtins_id from "../builtins/id.cp";
import builtins_table from "../builtins/table.cp";
import ir_gen from "../ir/generated.cp";
import ir_ids from "../ir/ids.cp";
import ir_keys from "../ir/keys.cp";
import ir_parallel from "../ir/parallel.cp";
import ir_refs from "../ir/references.cp";
import ir_strings from "../ir/strings.cp";
import load_proj from "../load/project.cp";
import load_sources from "../load/sources.cp";
import entries_mod from "./entries.cp";
import merged_keys from "./merged_keys.cp";
import module_table from "./module_table.cp";
import numbering from "./numbering.cp";
import pkeys from "./program_keys.cp";
import state from "./state.cp";
import unit_mod from "./unit.cp";

pub const RuntimeModule = builtins_id.RuntimeModule;
pub const ImportPhase = ir_gen.ImportPhase;
pub const ModuleExportKind = ir_gen.ModuleExportKind;
pub const ModuleFlags = ir_gen.ModuleFlags;
pub const ModuleKind = ir_gen.ModuleKind;
pub const ModuleRequestKind = ir_gen.ModuleRequestKind;
pub const RequireResult = ir_gen.RequireResult;
pub const SyntheticExportRule = ir_gen.SyntheticExportRule;
pub const DataId = ir_ids.DataId;
pub const FunctionId = ir_ids.FunctionId;
pub const LayoutId = ir_ids.LayoutId;
pub const ModuleFailureId = ir_ids.ModuleFailureId;
pub const ModuleId = ir_ids.ModuleId;
pub const StringId = ir_ids.StringId;
pub const VariableId = ir_ids.VariableId;
pub const LayoutKey = ir_keys.LayoutKey;
pub const VariableKey = ir_keys.VariableKey;
pub const InParallel = ir_parallel.InParallel;
pub const IdMap = ir_refs.IdMap;
pub const StringTable = ir_strings.StringTable;
pub const FileId = load_proj.FileId;
pub const PerProject = load_proj.PerProject;
pub const ProgramFile = load_proj.ProgramFile;
pub const ProjectId = load_proj.ProjectId;
pub const SourceKind = load_sources.SourceKind;
pub const EntryRecord = entries_mod.EntryRecord;
pub const MergedKeys = merged_keys.MergedKeys;
pub const Numbering = numbering.Numbering;
pub const Atom = pkeys.Atom;
pub const AtomInterner = pkeys.AtomInterner;
pub const KeyContext = pkeys.KeyContext;
pub const ModuleRef = pkeys.ModuleRef;
pub const ProgramFunctionKey = pkeys.ProgramFunctionKey;
pub const ProgramLayoutKey = pkeys.ProgramLayoutKey;
pub const ProgramModule = pkeys.ProgramModule;
pub const ProgramVariableKey = pkeys.ProgramVariableKey;
pub const Definitions = state.Definitions;
pub const ExportWriter = state.ExportWriter;
pub const ModuleTable = state.ModuleTable;
pub const RuntimeFunctionRoot = state.RuntimeFunctionRoot;
pub const VariableDefinition = state.VariableDefinition;
pub const LinkUnit = unit_mod.LinkUnit;
pub const PositionTable = unit_mod.PositionTable;

pub const MODULES_IN_A_TASK: u32 = 64;
pub const MOST_REQUESTS_WALKED_AS_THEY_STAND: usize = 8;
pub const NO_STAR_PLACE: u32 = std.math.maxInt(u32);
pub const KNOWN_DEFAULT: Atom = Atom{ raw: 0 };

pub enum Shape: u8 { Value = 0, AsToday = 1, EsModule = 2, Names = 3 }
pub enum Spelling: u8 { WithoutExtension = 0, WithOtherExtension = 1, AsDirectory = 2 }
pub enum ExternalKind: u8 { UncompiledCode = 0, HostValue = 1 }
pub enum ExportOrigin: u8 { Own = 0, ReExport = 1, StarExport = 2 }
pub struct Sym { file: FileId, id: u32, fn eql(other: Sym): bool { return _.file == other.file && _.id == other.id; } }
pub struct ModuleNamePair { module: ModuleRef, name: Atom }
pub struct FileNamePair { file: FileId, name: Atom }
pub struct NamespaceBinding { module: ModuleRef, phase: ImportPhase }
pub union(enum) ExportBinding { Variable: Sym, Synthetic: u32, Namespace: NamespaceBinding, Indirect: ModuleNamePair }
pub union(enum) ExportLookup { Found: ExportBinding, Unknown: void, Absent: void }
pub struct SyntheticExportInfo { module: ModuleRef, name: Atom }
pub union(enum) CommonJsMember { Variable: u32, Other: void }
pub enum RequestFormKind: u8 { Import = 0, ImportHoisted = 1, RequireCompletes = 2, RequireIncomplete = 3 }

pub struct GraphModuleRequest {
    target: ModuleRef, phase: ImportPhase, is_star: bool, is_dynamic_star: bool,
    kind: ModuleRequestKind, form: RequestFormKind, star_place: u32,
    fn isStarExport(): bool { return _.is_star; }
    fn isDynamicStarExport(): bool { return _.is_dynamic_star; }
}

pub struct GraphModuleExport { name: Atom, origin: ExportOrigin, binding: ExportBinding, is_read_from_object: bool }
pub struct AskingStatement { export_name: Atom, specifier: Atom }
pub struct AskingNamed { stmt: AskingStatement, drops_if_absent: bool }
pub union(enum) AskingExport {
    Named: AskingNamed,
    Star: AskingStatement,
    fn statement(): AskingStatement { return switch (_) { .Named n => n.stmt, .Star s => s }; }
}
pub struct GraphRequiredName { module: ModuleRef, name: Atom, is_found_unless_mocked: bool, asked_by: AskingExport? }
pub union(enum) ImportBinding { Synthetic: u32, Exports: ModuleRef, Other: void }
pub struct GraphImportBindingEntry { symbol: u32, binding: ImportBinding }
pub struct HandedOnEntry { name: Atom, source: ModuleRef, name_in_source: Atom }
pub struct ExportMayBeAbsentInfo { exporter: ModuleRef, name: Atom, asked_by: AskingStatement? }
pub union(enum) FailureKind {
    NotAProgram: void, Unresolved: Atom, UnresolvedAtLoad: Atom,
    ExportMayBeAbsent: ExportMayBeAbsentInfo, ExportNotFound: void, ExportAmbiguous: void,
}
pub struct GraphModuleFailure { importer: FileId, kind: FailureKind }

pub struct InteropInfo {
    kind: ModuleKind, export_rule: SyntheticExportRule, require_result: RequireResult, loader_returns_namespace: bool,
    static const RUNTIME: InteropInfo = InteropInfo{ kind: .Runtime, export_rule: .RuntimeModule, require_result: .DefaultExport, loader_returns_namespace: false };
    static fn ofExternal(kind: ExternalKind): InteropInfo {
        return switch (kind) {
            .UncompiledCode => InteropInfo{ kind: .External, export_rule: .None, require_result: .Namespace, loader_returns_namespace: false },
            .HostValue => InteropInfo{ kind: .External, export_rule: .RuntimeModule, require_result: .DefaultExport, loader_returns_namespace: false },
        };
    }
    fn hasExportTable(): bool { return _.kind == .SourceText || _.kind == .Data; }
}

pub struct RecordRequest {
    target: ModuleId,
    phase: ImportPhase = .Evaluation,
    is_dynamic_star_export: bool = false,
    kind: ModuleRequestKind = .Import,
    completes: bool = true,
    is_hoisted: bool = false,
    star_place: u32? = null,
}

pub struct RecordExport {
    name: StringId,
    kind: ModuleExportKind = .Variable,
    is_from_star_export: bool = false,
    is_omitted: bool = false,
    is_hidden_until_initialized: bool = false,
    variable: VariableId? = null,
    layout: LayoutId? = null,
    field: u32? = null, link: u32? = null, module: ModuleId? = null, requested: ModuleId? = null,
    writer: ModuleId? = null, import_name: StringId? = null, phase: ImportPhase = .Evaluation,
    fn remapIds(*_, map: *const IdMap) {
        ir_refs.remap(StringId, &_.name, map.strings);
        ir_refs.remapOptional(VariableId, &_.variable, map.variables);
        ir_refs.remapOptional(LayoutId, &_.layout, map.layouts);
        ir_refs.remapOptional(ModuleId, &_.module, map.modules);
        ir_refs.remapOptional(ModuleId, &_.requested, map.modules);
        ir_refs.remapOptional(ModuleId, &_.writer, map.modules);
        ir_refs.remapOptional(StringId, &_.import_name, map.strings);
    }
}

pub struct RecordSyntheticExport {
    name: StringId, variable: VariableId?, is_known_member: bool, is_replaceable: bool,
    fn remapIds(*_, map: *const IdMap) { ir_refs.remap(StringId, &_.name, map.strings); ir_refs.remapOptional(VariableId, &_.variable, map.variables); }
}

pub struct RecordRequiredName {
    module: ModuleId, name: StringId, may_be_absent: bool, export_name: StringId?,
    specifier: StringId?, drops_export_if_absent: bool, is_requested_by_star_export: bool,
    fn remapIds(*_, map: *const IdMap) {
        ir_refs.remap(ModuleId, &_.module, map.modules); ir_refs.remap(StringId, &_.name, map.strings);
        ir_refs.remapOptional(StringId, &_.export_name, map.strings); ir_refs.remapOptional(StringId, &_.specifier, map.strings);
    }
}

pub struct RecordAmbiguousExport {
    module: ModuleId, name: StringId,
    fn remapIds(*_, map: *const IdMap) { ir_refs.remap(ModuleId, &_.module, map.modules); ir_refs.remap(StringId, &_.name, map.strings); }
}

pub struct RecordModuleFailure { importer: ModuleId, specifier: StringId, exporter: ModuleId?, export_specifier: StringId?, failed_load_root: ModuleId? }
pub struct RecordRuntimeFunctionEntry { id: u32, function: FunctionId }
pub struct RecordWebAssemblyModule { module: ModuleId, bytes: std.array_list.Managed(u8), ~init() { _.bytes.deinit(); } }

pub struct ModuleRecord {
    path: StringId, display_path: StringId, kind: ModuleKind, export_rule: SyntheticExportRule, require_result: RequireResult,
    external_kind: ExternalKind = .UncompiledCode, flags: u32 = 0, exposes_global_object: bool = false, exports_are_read_off_module_object: bool = false,
    body: FunctionId? = null, data: DataId? = null, referrer: ModuleId? = null, exports_variable: VariableId? = null,
    runtime_module: RuntimeModule? = null, type_attribute: StringId? = null,
    other_names: std.array_list.Managed(StringId), requests: std.array_list.Managed(RecordRequest),
    exports: std.array_list.Managed(RecordExport), synthetic_exports: std.array_list.Managed(RecordSyntheticExport),
    required_names: std.array_list.Managed(RecordRequiredName), names_of_statements: std.array_list.Managed(StringId),
    positions: PositionTable,
    static fn create(allocator: std.mem.Allocator, interop: InteropInfo, path: StringId, display_path: StringId): ModuleRecord {
        return ModuleRecord{
            path: path, display_path: display_path, kind: interop.kind, export_rule: interop.export_rule, require_result: interop.require_result,
            other_names: std.array_list.Managed(StringId).init(allocator), requests: std.array_list.Managed(RecordRequest).init(allocator),
            exports: std.array_list.Managed(RecordExport).init(allocator), synthetic_exports: std.array_list.Managed(RecordSyntheticExport).init(allocator),
            required_names: std.array_list.Managed(RecordRequiredName).init(allocator), names_of_statements: std.array_list.Managed(StringId).init(allocator),
            positions: PositionTable.init(allocator),
        };
    }
    fn remapIds(*_, map: *const IdMap) {
        ir_refs.remap(StringId, &_.path, map.strings); ir_refs.remap(StringId, &_.display_path, map.strings);
        ir_refs.remapOptional(FunctionId, &_.body, map.functions); ir_refs.remapOptional(DataId, &_.data, map.data);
        ir_refs.remapOptional(ModuleId, &_.referrer, map.modules); ir_refs.remapOptional(VariableId, &_.exports_variable, map.variables);
        ir_refs.remapOptional(StringId, &_.type_attribute, map.strings);
        for (*s of _.other_names.items) ir_refs.remap(StringId, s, map.strings);
        for (*req of _.requests.items) ir_refs.remap(ModuleId, &req.target, map.modules);
        for (*exp of _.exports.items) exp.remapIds(map);
        for (*syn of _.synthetic_exports.items) syn.remapIds(map);
        for (*rn of _.required_names.items) rn.remapIds(map);
        for (*ns of _.names_of_statements.items) ir_refs.remap(StringId, ns, map.strings);
    }
    ~init() {
        _.other_names.deinit(); _.requests.deinit(); _.exports.deinit(); _.synthetic_exports.deinit();
        _.required_names.deinit(); _.names_of_statements.deinit(); _.positions.~init();
    }
}

pub struct ModuleGraphView {
    ctx: *!?,
    shape_fn: *const fn (*!?, ModuleRef): Shape,
    interop_fn: *const fn (*!?, ModuleRef): InteropInfo,
    lazy_export_fn: *const fn (*!?, ExportBinding): ModuleNamePair?,
    synthetic_export_fn: *const fn (*!?, u32): SyntheticExportInfo,
    facade_fn: *const fn (*!?, ModuleRef): ModuleRef?,
    settled_fn: *const fn (*!?, ModuleRef, Atom): bool,
    member_behind_getter_fn: *const fn (*!?, ModuleRef, Atom): CommonJsMember?,
    has_capturing_facade_fn: *const fn (*!?, FileId): bool,
    may_stay_empty_fn: *const fn (*!?, u32): bool,
    uses_module_object_fn: *const fn (*!?, ModuleRef): bool,
    find_export_fn: *const fn (*!?, ModuleRef, Atom, AtomInterner): ExportLookup,
    is_library_fn: *const fn (*!?, FileId): bool,
    exports_fn: *const fn (*!?, FileId): []const GraphModuleExport,
    exports_of_fn: *const fn (*!?, ModuleRef): []const GraphModuleExport,
    requests_fn: *const fn (*!?, FileId): []const GraphModuleRequest,
    requests_of_fn: *const fn (*!?, ModuleRef): []const GraphModuleRequest,
    in_order_of_stars_fn: *const fn (*!?, ModuleRef, []const GraphModuleRequest): []const GraphModuleRequest,
    lists_export_fn: *const fn (*!?, ModuleRef, Atom, AtomInterner): bool,
    is_named_by_mock_fn: *const fn (*!?, ModuleRef): bool,
    is_any_module_named_by_mock_fn: *const fn (*!?): bool,
    has_dynamic_names_fn: *const fn (*!?, FileId): bool,
    find_what_hands_on_names_fn: *const fn (*!?, FileId, Atom): ModuleNamePair?,
    names_handed_on_fn: *const fn (*!?, FileId): []const HandedOnEntry,
    reaches_mock_fn: *const fn (*!?, FileId): bool,
    find_file_that_asks_mock_fn: *const fn (*!?, FileId, *const GraphModuleExport): FileId?,
    runs_tests_fn: *const fn (*!?): bool,
    is_code_of_program_fn: *const fn (*!?, ModuleRef): bool,
    has_no_side_effects_fn: *const fn (*!?, FileId): bool,
    is_found_by_computed_names_alone_fn: *const fn (*!?, FileId): bool,
    exposes_global_object_fn: *const fn (*!?, ModuleRef): bool,
    may_be_mocked_fn: *const fn (*!?, ModuleRef): bool,
    may_be_evicted_fn: *const fn (*!?, ModuleRef): bool,
    is_found_by_name_fn: *const fn (*!?, ModuleRef): bool,
    is_named_by_copies_fn: *const fn (*!?, ModuleRef): bool,
    runtime_module_fn: *const fn (*!?, FileId): RuntimeModule?,
    is_named_to_test_runner_fn: *const fn (*!?, RuntimeModule): bool,
    rejects_require_cache_override_fn: *const fn (*!?, RuntimeModule): bool,
    is_exposed_by_test_runner_fn: *const fn (*!?, RuntimeModule): bool,
    external_kind_fn: *const fn (*!?, ModuleRef): ExternalKind?,
    is_imported_as_namespace_fn: *const fn (*!?, ModuleRef): bool,
    planned_flags_extra_fn: *const fn (*!?, ModuleRef): u32,
    has_top_level_await_fn: *const fn (*!?, FileId): bool,
    lists_names_of_statements_fn: *const fn (*!?): bool,
    statement_names_fn: *const fn (*!?, FileId): []const Atom,
    names_left_out_fn: *const fn (*!?, FileId): []const Atom,
    ambiguous_names_fn: *const fn (*!?, FileId): []const Atom,
    required_names_fn: *const fn (*!?, FileId): []const GraphRequiredName,
    import_bindings_fn: *const fn (*!?, FileId): []const GraphImportBindingEntry,
    is_importable_during_evaluation_fn: *const fn (*!?, ModuleRef): bool,
    may_fail_in_require_fn: *const fn (*!?, FileId): bool,
    instance_layout_field_of_export_fn: *const fn (*!?, FileId, u32): u32?,
    has_instance_layout_fn: *const fn (*!?, FileId): bool,
    field_of_reexport_path_fn: *const fn (*!?, FileId, Atom, ExportBinding): u32?,
    find_reexport_of_binding_fn: *const fn (*!?, FileId, Atom, ExportBinding): FileNamePair?,
    holds_link_or_mock_fn: *const fn (*!?, FileId, FileId): bool,
    failures_fn: *const fn (*!?): []const GraphModuleFailure,
    unloadable_files_fn: *const fn (*!?): []const FileId,
    load_failure_fn: *const fn (*!?, FileId): u32?,
    fn shape(module: ModuleRef): Shape { return _.shape_fn(_.ctx, module); }
    fn interop(module: ModuleRef): InteropInfo { return _.interop_fn(_.ctx, module); }
    fn lazyExport(binding: ExportBinding): ModuleNamePair? { return _.lazy_export_fn(_.ctx, binding); }
    fn syntheticExport(id: u32): SyntheticExportInfo { return _.synthetic_export_fn(_.ctx, id); }
    fn facade(module: ModuleRef): ModuleRef? { return _.facade_fn(_.ctx, module); }
    fn settled(module: ModuleRef, name: Atom): bool { return _.settled_fn(_.ctx, module, name); }
    fn memberBehindGetter(module: ModuleRef, name: Atom): CommonJsMember? { return _.member_behind_getter_fn(_.ctx, module, name); }
    fn hasCapturingFacade(file: FileId): bool { return _.has_capturing_facade_fn(_.ctx, file); }
    fn mayStayEmpty(copy_id: u32): bool { return _.may_stay_empty_fn(_.ctx, copy_id); }
    fn usesModuleObject(module: ModuleRef): bool { return _.uses_module_object_fn(_.ctx, module); }
    fn findExport(module: ModuleRef, name: Atom, atoms: AtomInterner): ExportLookup { return _.find_export_fn(_.ctx, module, name, atoms); }
    fn isLibrary(file: FileId): bool { return _.is_library_fn(_.ctx, file); }
    fn exports(file: FileId): []const GraphModuleExport { return _.exports_fn(_.ctx, file); }
    fn exportsOf(module: ModuleRef): []const GraphModuleExport { return _.exports_of_fn(_.ctx, module); }
    fn requests(file: FileId): []const GraphModuleRequest { return _.requests_fn(_.ctx, file); }
    fn requestsOf(module: ModuleRef): []const GraphModuleRequest { return _.requests_of_fn(_.ctx, module); }
    fn inOrderOfStars(module: ModuleRef, reqs: []const GraphModuleRequest): []const GraphModuleRequest { return _.in_order_of_stars_fn(_.ctx, module, reqs); }
    fn listsExport(module: ModuleRef, name: Atom, atoms: AtomInterner): bool { return _.lists_export_fn(_.ctx, module, name, atoms); }
    fn isNamedByMock(module: ModuleRef): bool { return _.is_named_by_mock_fn(_.ctx, module); }
    fn isAnyModuleNamedByMock(): bool { return _.is_any_module_named_by_mock_fn(_.ctx); }
    fn hasDynamicNames(file: FileId): bool { return _.has_dynamic_names_fn(_.ctx, file); }
    fn findWhatHandsOnNames(file: FileId, name: Atom): ModuleNamePair? { return _.find_what_hands_on_names_fn(_.ctx, file, name); }
    fn namesHandedOn(file: FileId): []const HandedOnEntry { return _.names_handed_on_fn(_.ctx, file); }
    fn reachesMock(file: FileId): bool { return _.reaches_mock_fn(_.ctx, file); }
    fn findFileThatAsksMock(file: FileId, exp: *const GraphModuleExport): FileId? { return _.find_file_that_asks_mock_fn(_.ctx, file, exp); }
    fn runsTests(): bool { return _.runs_tests_fn(_.ctx); }
    fn isCodeOfProgram(module: ModuleRef): bool { return _.is_code_of_program_fn(_.ctx, module); }
    fn hasNoSideEffects(file: FileId): bool { return _.has_no_side_effects_fn(_.ctx, file); }
    fn isFoundByComputedNamesAlone(file: FileId): bool { return _.is_found_by_computed_names_alone_fn(_.ctx, file); }
    fn exposesGlobalObject(module: ModuleRef): bool { return _.exposes_global_object_fn(_.ctx, module); }
    fn mayBeMocked(module: ModuleRef): bool { return _.may_be_mocked_fn(_.ctx, module); }
    fn mayBeEvicted(module: ModuleRef): bool { return _.may_be_evicted_fn(_.ctx, module); }
    fn isFoundByName(module: ModuleRef): bool { return _.is_found_by_name_fn(_.ctx, module); }
    fn isNamedByCopies(module: ModuleRef): bool { return _.is_named_by_copies_fn(_.ctx, module); }
    fn runtimeModule(file: FileId): RuntimeModule? { return _.runtime_module_fn(_.ctx, file); }
    fn isNamedToTestRunner(module: RuntimeModule): bool { return _.is_named_to_test_runner_fn(_.ctx, module); }
    fn rejectsRequireCacheOverride(module: RuntimeModule): bool { return _.rejects_require_cache_override_fn(_.ctx, module); }
    fn isExposedByTestRunner(module: RuntimeModule): bool { return _.is_exposed_by_test_runner_fn(_.ctx, module); }
    fn externalKind(module: ModuleRef): ExternalKind? { return _.external_kind_fn(_.ctx, module); }
    fn isImportedAsNamespace(module: ModuleRef): bool { return _.is_imported_as_namespace_fn(_.ctx, module); }
    fn plannedFlagsExtra(module: ModuleRef): u32 { return _.planned_flags_extra_fn(_.ctx, module); }
    fn hasTopLevelAwait(file: FileId): bool { return _.has_top_level_await_fn(_.ctx, file); }
    fn listsNamesOfStatements(): bool { return _.lists_names_of_statements_fn(_.ctx); }
    fn statementNames(file: FileId): []const Atom { return _.statement_names_fn(_.ctx, file); }
    fn namesLeftOut(file: FileId): []const Atom { return _.names_left_out_fn(_.ctx, file); }
    fn ambiguousNames(file: FileId): []const Atom { return _.ambiguous_names_fn(_.ctx, file); }
    fn requiredNames(file: FileId): []const GraphRequiredName { return _.required_names_fn(_.ctx, file); }
    fn importBindings(file: FileId): []const GraphImportBindingEntry { return _.import_bindings_fn(_.ctx, file); }
    fn isImportableDuringEvaluation(module: ModuleRef): bool { return _.is_importable_during_evaluation_fn(_.ctx, module); }
    fn mayFailInRequire(file: FileId): bool { return _.may_fail_in_require_fn(_.ctx, file); }
    fn fieldOfExport(file: FileId, sym_id: u32): u32? { return _.instance_layout_field_of_export_fn(_.ctx, file, sym_id); }
    fn hasInstanceLayout(file: FileId): bool { return _.has_instance_layout_fn(_.ctx, file); }
    fn fieldOfReexportPath(file: FileId, name: Atom, binding: ExportBinding): u32? { return _.field_of_reexport_path_fn(_.ctx, file, name, binding); }
    fn findReexportOfBinding(file: FileId, name: Atom, binding: ExportBinding): FileNamePair? { return _.find_reexport_of_binding_fn(_.ctx, file, name, binding); }
    fn holdsLinkOrMock(file: FileId, target: FileId): bool { return _.holds_link_or_mock_fn(_.ctx, file, target); }
    fn failures(): []const GraphModuleFailure { return _.failures_fn(_.ctx); }
    fn unloadableFiles(): []const FileId { return _.unloadable_files_fn(_.ctx); }
    fn loadFailure(file: FileId): u32? { return _.load_failure_fn(_.ctx, file); }
}

pub struct SourcesView {
    ctx: *!?,
    public_path_fn: *const fn (*!?, FileId): []const u8,
    display_path_fn: *const fn (*!?, FileId): []const u8,
    kind_fn: *const fn (*!?, FileId): SourceKind,
    parse_failure_refused_fn: *const fn (*!?, FileId): bool,
    second_form_type_attr_fn: *const fn (*!?, FileId): ([]const u8)?,
    runtime_named_files_fn: *const fn (*!?): []const FileId,
    web_assembly_files_fn: *const fn (*!?): []const FileId,
    web_assembly_bytes_fn: *const fn (*!?, FileId): ([]const u8)?,
    depends_on_more_than_source_fn: *const fn (*!?, FileId): bool,
    fn publicPath(file: FileId): []const u8 { return _.public_path_fn(_.ctx, file); }
    fn displayPath(file: FileId): []const u8 { return _.display_path_fn(_.ctx, file); }
    fn kind(file: FileId): SourceKind { return _.kind_fn(_.ctx, file); }
    fn isUnreadableParseFailure(file: FileId): bool { return _.parse_failure_refused_fn(_.ctx, file); }
    fn secondFormTypeAttribute(file: FileId): ([]const u8)? { return _.second_form_type_attr_fn(_.ctx, file); }
    fn runtimeNamedFiles(): []const FileId { return _.runtime_named_files_fn(_.ctx); }
    fn webAssemblyFiles(): []const FileId { return _.web_assembly_files_fn(_.ctx); }
    fn webAssemblyBytes(file: FileId): ([]const u8)? { return _.web_assembly_bytes_fn(_.ctx, file); }
    fn dependsOnMoreThanSource(file: FileId): bool { return _.depends_on_more_than_source_fn(_.ctx, file); }
}

pub struct LinkProjectView {
    graph: ModuleGraphView,
    sources: SourcesView,
    key_ctx: KeyContext,
}

pub struct RecordInput {
    projects: PerProject(LinkProjectView),
    atoms: AtomInterner,
    modules: *const ModuleTable,
    functions: *const MergedKeys(ProgramFunctionKey),
    variables: *const MergedKeys(ProgramVariableKey),
    layouts: *const MergedKeys(ProgramLayoutKey),
    definitions: *const Definitions,
    numbering: *const Numbering,
    entry_points: []const entries_mod.EntryPointInfo,
    in_parallel: InParallel,
    fn projectView(project: ProjectId): *const LinkProjectView { return _.projects.getConst(project); }
    fn findId(module: ProgramModule): ModuleId? {
        const idx = _.modules.index_by_module.get(module);
        if (i := idx) { return _.numbering.modules.items[@as(usize, i)]; }
        return null;
    }
    fn idOf(project: ProjectId, module: ModuleRef): ModuleId {
        const pm = _.projectView(project).key_ctx.module(module);
        return _.findId(pm) ?? @panic("a record names a module that has none");
    }
    fn exportedVariable(project: ProjectId, key: VariableKey): VariableId {
        const pk = _.projectView(project).key_ctx.variableKey(key);
        const merged = _.variables.find(pk) ?? @panic("the variable of an export that is read has no id");
        return _.numbering.variables.items[@as(usize, merged)] ?? @panic("the variable of an export that is read has no id");
    }
    fn instanceLayoutOf(project: ProjectId, file: FileId): LayoutId {
        const lk = LayoutKey{ ModuleInstance: file };
        const pk = _.projectView(project).key_ctx.layoutKey(lk);
        const merged = _.layouts.find(pk) ?? @panic("the instance layout of an export that is read has no id");
        return _.numbering.layouts.items[@as(usize, merged)] ?? @panic("the instance layout of an export that is read has no id");
    }
    fn bodyOf(module: ProgramModule): FunctionId {
        const fk = module.bodyKey() ?? @panic("the fragment names the body of a file");
        const merged = _.functions.find(fk) ?? @panic("the body of a record has no id");
        return _.numbering.functions.items[@as(usize, merged)] ?? @panic("the body of a record has no id");
    }
    fn exportsVariable(module: ProgramModule): VariableId? {
        const vk = module.exportsVariableKey() ?? return null;
        const own = module.inOwnProject() ?? return null;
        if (!holdsExportsInVariable(&_.projectView(own.project).graph, own.module)) { return null; }
        const merged = _.variables.find(vk) ?? return null;
        return _.numbering.variables.items[@as(usize, merged)];
    }
}

pub fn exportedVariableKey(graph: *const ModuleGraphView, binding: ExportBinding): VariableKey? {
    return switch (binding) {
        .Variable sym => VariableKey{ Symbol: sym.id },
        .Synthetic id => {
            if (graph.lazyExport(binding) != null) return null;
            const info = graph.syntheticExport(id);
            const is_copy = graph.facade(info.module) != null && !graph.settled(info.module, info.name);
            if (is_copy) return VariableKey{ Copy: id };
            if (behind := graph.memberBehindGetter(info.module, info.name)) {
                return switch (behind) {
                    .Variable ret_id => VariableKey{ SyntheticExport: ret_id },
                    .Other => VariableKey{ SyntheticExport: id },
                };
            }
            return VariableKey{ SyntheticExport: id };
        },
        .Namespace, .Indirect => null,
    };
}

pub fn holdsExportsInVariable(graph: *const ModuleGraphView, module: ModuleRef): bool {
    return switch (graph.shape(module)) {
        .Value => true,
        .AsToday => switch (module) {
            .File file => graph.hasCapturingFacade(file),
            .Facade, .Inner, .Check, .Runtime, .External => false,
        },
        .EsModule, .Names => false,
    };
}

pub fn isFilledByLoader(graph: *const ModuleGraphView, facade: ModuleRef): bool {
    return graph.interop(facade).export_rule != .None;
}

pub struct ProjectBinding {
    project: ProjectId,
    binding: ExportBinding,
}

fn findBindingInOtherProject(projects: *const PerProject(LinkProjectView), atoms: AtomInterner, project: ProjectId, binding: ExportBinding): ProjectBinding? {
    const indirect: ModuleNamePair = switch (binding) {
        .Indirect pair => pair,
        .Variable, .Synthetic, .Namespace => return ProjectBinding{ project: project, binding: binding },
    };
    const pm = projects.getConst(project).key_ctx.module(indirect.module);
    const target: ProgramFile = switch (pm) {
        .File f => f,
        .Facade, .Inner, .Check, .Runtime, .External => return ProjectBinding{ project: project, binding: binding },
    };
    const graph = &projects.getConst(target.project).graph;
    return switch (graph.findExport(ModuleRef{ File: target.file }, indirect.name, atoms)) {
        .Found found => ProjectBinding{ project: target.project, binding: found },
        .Unknown => switch (indirect.module) {
            .File => ProjectBinding{ project: project, binding: binding },
            .Facade, .Inner, .Check, .Runtime, .External => null,
        },
        .Absent => null,
    };
}

fn findListedBinding(projects: *const PerProject(LinkProjectView), atoms: AtomInterner, project: ProjectId, binding: ExportBinding): ProjectBinding? {
    const res = findBindingInOtherProject(projects, atoms, project, binding) ?? return null;
    const graph = &projects.getConst(res.project).graph;
    if (lazy := graph.lazyExport(res.binding)) {
        return ProjectBinding{
            project: res.project,
            binding: ExportBinding{ Indirect: lazy },
        };
    }
    return res;
}

pub fn variablesShownByExportTables(
    allocator: std.mem.Allocator,
    projects: *const PerProject(LinkProjectView),
    atoms: AtomInterner,
    modules: *const ModuleTable,
): (std.array_list.Managed(ProgramVariableKey))! {
    let keys = std.array_list.Managed(ProgramVariableKey).init(allocator);
    errdefer keys.deinit();
    for (module of modules.modules.items) {
        let proj: ProjectId = .Application;
        let exports_slice: []const GraphModuleExport = [];
        switch (module) {
            .File file => {
                const graph = &projects.getConst(file.project).graph;
                const has_table = graph.interop(ModuleRef{ File: file.file }).hasExportTable();
                if (!has_table || graph.isLibrary(file.file)) continue;
                proj = file.project;
                exports_slice = graph.exports(file.file);
            },
            .Facade file => {
                const graph = &projects.getConst(file.project).graph;
                const facade = ModuleRef{ Facade: file.file };
                if (isFilledByLoader(graph, facade)) continue;
                proj = file.project;
                exports_slice = graph.exportsOf(facade);
            },
            .Inner, .Check, .Runtime, .External => continue,
        }
        for (exp of exports_slice) {
            if (!exp.is_read_from_object) continue;
            const listed = findListedBinding(projects, atoms, proj, exp.binding) ?? continue;
            switch (listed.binding) {
                .Synthetic => {
                    const pview = projects.getConst(listed.project);
                    if (vk := exportedVariableKey(&pview.graph, listed.binding)) {
                        keys.append(pview.key_ctx.variableKey(vk))?;
                    }
                },
                .Variable, .Namespace, .Indirect => {},
            }
        }
    }
    return move keys;
}

pub struct PlaceUnitPair {
    place: u32,
    unit: u32,
}

struct BuiltRecords {
    first_id: ModuleId?,
    modules: std.array_list.Managed(ModuleRecord),
    units_with_positions: std.array_list.Managed(PlaceUnitPair),
    ambiguous_exports: std.array_list.Managed(RecordAmbiguousExport),
    strings: StringTable,
    ~init() {
        for (*m of _.modules.items) m.~init();
        _.modules.deinit();
        _.units_with_positions.deinit();
        _.ambiguous_exports.deinit();
        _.strings.~init();
    }
}

fn listIdsAsTheyAre(comptime I: type, allocator: std.mem.Allocator, count: usize): (std.array_list.Managed(I?))! {
    let out = std.array_list.Managed(I?).init(allocator);
    errdefer out.deinit();
    out.ensureTotalCapacity(count)?;
    let idx: usize = 0;
    while (idx < count) : (idx += 1) { out.appendAssumeCapacity(I.new(idx)); }
    return move out;
}

pub struct ModuleRecords {
    modules: std.array_list.Managed(ModuleRecord),
    units_with_positions: std.array_list.Managed(PlaceUnitPair),
    module_failures: std.array_list.Managed(RecordModuleFailure),
    ambiguous_exports: std.array_list.Managed(RecordAmbiguousExport),
    entries: std.array_list.Managed(EntryRecord),
    runtime_functions: std.array_list.Managed(RecordRuntimeFunctionEntry),
    web_assembly_modules: std.array_list.Managed(RecordWebAssemblyModule),
    fn takePositionsFrom(*_, units: []LinkUnit) {
        for (pair of _.units_with_positions.items) {
            const unit_ptr = &units[@as(usize, pair.unit)];
            const mod_ptr = &_.modules.items[@as(usize, pair.place)];
            const tmp = mod_ptr.positions;
            mod_ptr.positions = unit_ptr.module.positions;
            unit_ptr.module.positions = tmp;
        }
        _.units_with_positions.clearRetainingCapacity();
    }
    ~init() {
        for (*m of _.modules.items) m.~init();
        _.modules.deinit();
        _.units_with_positions.deinit();
        _.module_failures.deinit();
        _.ambiguous_exports.deinit();
        for (*e of _.entries.items) e.~init();
        _.entries.deinit();
        _.runtime_functions.deinit();
        for (*w of _.web_assembly_modules.items) w.~init();
        _.web_assembly_modules.deinit();
    }
}

struct MergedSyntheticExport {
    name: Atom,
    merged_variable: u32,
    is_known_member: bool,
    is_replaceable: bool,
}

fn compareCodeUnits(a: []const u8, b: []const u8): std.math.Order { return std.mem.order(u8, a, b); }

struct AtomSortCtx { atoms: AtomInterner, }

fn lessThanSyntheticExport(ctx: AtomSortCtx, a: MergedSyntheticExport, b: MergedSyntheticExport): bool {
    return compareCodeUnits(ctx.atoms.bytes(a.name), ctx.atoms.bytes(b.name)) == .lt;
}

fn lessThanGraphExport(ctx: AtomSortCtx, a: GraphModuleExport, b: GraphModuleExport): bool {
    return compareCodeUnits(ctx.atoms.bytes(a.name), ctx.atoms.bytes(b.name)) == .lt;
}

fn collectSyntheticExports(allocator: std.mem.Allocator, input: *const RecordInput): (std.array_list.Managed(std.array_list.Managed(MergedSyntheticExport)))! {
    const mod_count = input.modules.modules.items.len;
    let exports = std.array_list.Managed(std.array_list.Managed(MergedSyntheticExport)).init(allocator);
    errdefer { for (*list of exports.items) list.deinit(); exports.deinit(); }
    exports.ensureTotalCapacity(mod_count)?;
    let i: usize = 0;
    while (i < mod_count) : (i += 1) {
        exports.appendAssumeCapacity(std.array_list.Managed(MergedSyntheticExport).init(allocator));
    }
    let merged_var: usize = 0;
    while (merged_var < input.definitions.variables.items.len) : (merged_var += 1) {
        const def_opt = input.definitions.variables.items[merged_var];
        if (def := def_opt) {
            switch (def) {
                .SyntheticExport syn => {
                    switch (syn.writer) {
                        .Loader, .Facade, .Capture => {
                            exports.items[@as(usize, syn.module)].append(MergedSyntheticExport{
                                name: syn.name,
                                merged_variable: @as(u32, @intCast(merged_var)),
                                is_known_member: syn.is_known_member,
                                is_replaceable: syn.is_replaceable,
                            })?;
                        },
                        .Body => {},
                    }
                },
                .MockOfRuntimeModule, .Unit => {},
            }
        }
    }
    const sort_ctx = AtomSortCtx{ atoms: input.atoms };
    for (*list of exports.items) { std.mem.sort(MergedSyntheticExport, list.items, sort_ctx, lessThanSyntheticExport); }
    return move exports;
}

fn findModulesNamedAtRunTime(allocator: std.mem.Allocator, input: *const RecordInput): (std.array_list.Managed(bool))! {
    let flags = std.array_list.Managed(bool).init(allocator);
    errdefer flags.deinit();
    flags.resize(input.modules.modules.items.len)?;
    @memset(flags.items, false);
    const project_list: [2]ProjectId = [ .Application, .Runtime ];
    for (proj of project_list) {
        const pview = input.projectView(proj);
        for (file of pview.sources.runtimeNamedFiles()) {
            const pm = ProgramModule{ File: ProgramFile{ project: proj, file: file } };
            if (idx := input.modules.index_by_module.get(pm)) { flags.items[@as(usize, idx)] = true; }
        }
    }
    return move flags;
}

fn findCommonjsRecords(allocator: std.mem.Allocator, input: *const RecordInput, count: usize): (std.array_list.Managed(bool))! {
    let is_cjs = std.array_list.Managed(bool).init(allocator);
    errdefer is_cjs.deinit();
    is_cjs.resize(count)?;
    @memset(is_cjs.items, false);
    let idx: usize = 0;
    while (idx < input.modules.modules.items.len) : (idx += 1) {
        const id = input.numbering.modules.items[idx] ?? continue;
        const mod = input.modules.modules.items[idx];
        const flag: bool = switch (mod) {
            .Facade => true,
            .File file => input.projectView(file.project).graph.interop(ModuleRef{ File: file.file }).kind == .CommonJs,
            .Inner, .Check, .Runtime, .External => false,
        };
        is_cjs.items[id.index()] = flag;
    }
    return move is_cjs;
}

fn followOnly(allocator: std.mem.Allocator, module: *ModuleRecord, way: ModuleId?, runs_before: []const bool, runs_tests: bool)! {
    let written = std.array_list.Managed(RecordRequest).init(allocator);
    defer written.deinit();
    written.appendSlice(module.requests.items)?;
    module.requests.clearRetainingCapacity();
    let way_place: usize? = null;
    if (w := way) {
        let i: usize = 0;
        while (i < written.items.len) : (i += 1) {
            if (written.items[i].kind == .Import && written.items[i].target.eql(w)) {
                way_place = i;
                break;
            }
        }
    }
    let remaining = std.array_list.Managed(RecordRequest).init(allocator);
    defer remaining.deinit();
    if (place := way_place) {
        let i: usize = 0;
        while (i < place) : (i += 1) {
            const req = written.items[i];
            if (req.kind == .Import && !req.is_hoisted && runs_before[req.target.index()]) {
                module.requests.append(req)?;
            } else { remaining.append(req)?; }
        }
        i = place;
        while (i < written.items.len) : (i += 1) { remaining.append(written.items[i])?; }
    } else { remaining.appendSlice(written.items)?; }
    let after_deferred = std.array_list.Managed(RecordRequest).init(allocator);
    defer after_deferred.deinit();
    for (req of remaining.items) {
        let matches_way = false;
        if (w := way) matches_way = req.kind == .Import && req.target.eql(w);
        const is_deferred = runs_tests && req.kind == .Import && req.phase == .Defer && !matches_way;
        if (is_deferred) {
            module.requests.append(req)?;
        } else { after_deferred.append(req)?; }
    }
    if (target := way) {
        module.requests.append(RecordRequest{ target: target, phase: .Evaluation, is_dynamic_star_export: false, kind: .Import, completes: true, is_hoisted: false, star_place: null, })?;
    }
    for (req of after_deferred.items) {
        const is_import = req.kind == .Import;
        let matches_way = false;
        if (w := way) matches_way = is_import && req.target.eql(w);
        if (matches_way) continue;
        let already_req = false;
        for (existing of module.requests.items) {
            if (existing.kind == .Require && existing.target.eql(req.target)) {
                already_req = true;
                break;
            }
        }
        if (already_req) continue;
        module.requests.append(RecordRequest{ target: req.target, phase: .Evaluation, is_dynamic_star_export: false, kind: .Require, completes: req.completes && !is_import, is_hoisted: false, star_place: null, })?;
    }
    module.required_names.clearRetainingCapacity();
}

fn endLoadsAtModulesThatThrow(allocator: std.mem.Allocator, modules: []ModuleRecord, input: *const RecordInput)! {
    let on_the_way = std.array_list.Managed(usize).init(allocator);
    defer on_the_way.deinit();
    let idx: usize = 0;
    while (idx < modules.len) : (idx += 1) {
        if ((modules[idx].flags & ModuleFlags.THROWS_AT_LOAD) != 0) { on_the_way.append(idx)?; }
    }
    if (on_the_way.items.len == 0) return;
    let importers = std.array_list.Managed(std.array_list.Managed(usize)).init(allocator);
    defer { for (*list of importers.items) list.deinit(); importers.deinit(); }
    importers.ensureTotalCapacity(modules.len)?;
    idx = 0;
    while (idx < modules.len) : (idx += 1) { importers.appendAssumeCapacity(std.array_list.Managed(usize).init(allocator)); }
    idx = 0;
    while (idx < modules.len) : (idx += 1) {
        for (req of modules[idx].requests.items) {
            if (req.kind == .Import) { importers.items[req.target.index()].append(idx)?; }
        }
    }
    const runs_tests = input.projectView(.Application).graph.runsTests();
    let runs_before = if (runs_tests) runs_blk: {
        let f = std.array_list.Managed(bool).init(allocator);
        errdefer f.deinit();
        f.resize(modules.len)?;
        @memset(f.items, false);
        break :runs_blk move f;
    } else findCommonjsRecords(allocator, input, modules.len)?;
    defer runs_before.deinit();
    let is_found = std.array_list.Managed(bool).init(allocator);
    defer is_found.deinit();
    is_found.resize(modules.len)?;
    @memset(is_found.items, false);
    for (m_idx of on_the_way.items) {
        is_found.items[m_idx] = true;
        followOnly(allocator, &modules[m_idx], null, runs_before.items, runs_tests)?;
    }
    let next: usize = 0;
    while (next < on_the_way.items.len) : (next += 1) {
        const target = on_the_way.items[next];
        if ((modules[target].flags & ModuleFlags.MAY_BE_MOCKED) != 0) continue;
        for (importer of importers.items[target].items) {
            if (!is_found.items[importer]) {
                is_found.items[importer] = true;
                followOnly(allocator, &modules[importer], ModuleId.new(target), runs_before.items, runs_tests)?;
                on_the_way.append(importer)?;
            }
        }
    }
}

pub struct FileAtomKey {
    file: ProgramFile,
    name: Atom,
}

pub struct MockQueryKey {
    file: ProgramFile,
    name: Atom,
    declaring_file: FileId,
    is_below_another: bool,
}

struct WhatWalkMet {
    rings: bool,
    files_under_another_name: bool,
}

struct KeptAnswer {
    answer: bool,
    holds_while_off_path: std.array_list.Managed(FileId),
    ~init() { _.holds_while_off_path.deinit(); }
}

struct StarsOfFile {
    first_that_leads_to: std.AutoHashMap(FileId, usize),
    first_that_lists: std.AutoHashMap(Atom, usize),
    files_that_run_follows: std.AutoHashMap(FileId, void),
    names_that_run_follows: std.AutoHashMap(Atom, void),
    may_answer: std.array_list.Managed(usize),
    static fn of(allocator: std.mem.Allocator, graph: *const ModuleGraphView, atoms: AtomInterner, file: FileId): StarsOfFile! {
        let stars = StarsOfFile{
            first_that_leads_to: std.AutoHashMap(FileId, usize).init(allocator),
            first_that_lists: std.AutoHashMap(Atom, usize).init(allocator),
            files_that_run_follows: std.AutoHashMap(FileId, void).init(allocator),
            names_that_run_follows: std.AutoHashMap(Atom, void).init(allocator),
            may_answer: std.array_list.Managed(usize).init(allocator),
        };
        errdefer stars.~init();
        const requests = graph.inOrderOfStars(ModuleRef{ File: file }, graph.requests(file));
        let place: usize = 0;
        while (place < requests.len) : (place += 1) {
            const req = requests[place];
            const follows = req.isDynamicStarExport();
            const target: FileId = switch (req.target) {
                .File f => f,
                .Facade, .Inner, .Check, .Runtime, .External => {
                    if (follows && graph.isNamedByMock(req.target)) { stars.may_answer.append(place)?; }
                    continue;
                },
            };
            if (!req.isStarExport()) continue;
            for (exp of graph.exports(target)) {
                if (graph.listsExport(req.target, exp.name, atoms)) {
                    if (!stars.first_that_lists.contains(exp.name)) { stars.first_that_lists.put(exp.name, place)?; }
                    if (follows) {
                        stars.names_that_run_follows.put(exp.name, {})?;
                    }
                }
            }
            if (!stars.first_that_leads_to.contains(target)) { stars.first_that_leads_to.put(target, place)?; }
            if (!follows) continue;
            stars.files_that_run_follows.put(target, {})?;
            let below_has_dyn = false;
            for (breq of graph.requests(target)) {
                if (breq.isDynamicStarExport()) {
                    below_has_dyn = true;
                    break;
                }
            }
            if (graph.isNamedByMock(req.target) || below_has_dyn) { stars.may_answer.append(place)?; }
        }
        return move stars;
    }
    ~init() {
        _.first_that_leads_to.deinit();
        _.first_that_lists.deinit();
        _.files_that_run_follows.deinit();
        _.names_that_run_follows.deinit();
        _.may_answer.deinit();
    }
}

struct AnswersOfMocks {
    allocator: std.mem.Allocator,
    kept: std.AutoHashMap(MockQueryKey, KeptAnswer),
    stars: std.AutoHashMap(ProgramFile, StarsOfFile),
    on_path: std.AutoHashMap(FileId, void),
    rings_met: usize = 0,
    times_met_under_another_name: usize = 0,
    files_found_off_path: std.array_list.Managed(FileId),
    walked_in_this_walk: std.AutoHashMap(FileId, WhatWalkMet),
    static fn init(allocator: std.mem.Allocator): AnswersOfMocks {
        return AnswersOfMocks{
            allocator: allocator,
            kept: std.AutoHashMap(MockQueryKey, KeptAnswer).init(allocator),
            stars: std.AutoHashMap(ProgramFile, StarsOfFile).init(allocator),
            on_path: std.AutoHashMap(FileId, void).init(allocator),
            files_found_off_path: std.array_list.Managed(FileId).init(allocator),
            walked_in_this_walk: std.AutoHashMap(FileId, WhatWalkMet).init(allocator),
        };
    }
    ~init() {
        let kept_it = _.kept.valueIterator();
        while (val := kept_it.next()) val.~init();
        _.kept.deinit();
        let stars_it = _.stars.valueIterator();
        while (st := stars_it.next()) st.~init();
        _.stars.deinit();
        _.on_path.deinit();
        _.files_found_off_path.deinit();
        _.walked_in_this_walk.deinit();
    }
}

fn exportsNameItself(graph: *const ModuleGraphView, atoms: AtomInterner, file: FileId, name: Atom): bool {
    const exports = graph.exports(file);
    const target_bytes = atoms.bytes(name);
    let lo: usize = 0;
    let hi: usize = exports.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const ord = compareCodeUnits(atoms.bytes(exports[mid].name), target_bytes);
        if (ord == .lt) {
            lo = mid + 1;
        } else if (ord == .gt) {
            hi = mid;
        } else { return exports[mid].origin == .Own; }
    }
    return false;
}

fn findFileThatEntryComesFrom(graph: *const ModuleGraphView, atoms: AtomInterner, file: FileId, name: Atom): FileId? {
    const exports = graph.exports(file);
    const target_bytes = atoms.bytes(name);
    let lo: usize = 0;
    let hi: usize = exports.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const ord = compareCodeUnits(atoms.bytes(exports[mid].name), target_bytes);
        if (ord == .lt) {
            lo = mid + 1;
        } else if (ord == .gt) {
            hi = mid;
        } else {
            return switch (exports[mid].binding) {
                .Variable sym => sym.file,
                .Indirect pair => switch (pair.module) {
                    .File src => src,
                    .Facade, .Inner, .Check, .Runtime, .External => null,
                },
                .Synthetic, .Namespace => null,
            };
        }
    }
    return null;
}

fn takesNameBackFromPath(graph: *const ModuleGraphView, answers: *AnswersOfMocks, file: FileId, name: Atom): bool! {
    let cur_file = file;
    let cur_name = name;
    let met = std.AutoHashMap(FileNamePair, void).init(answers.allocator);
    defer met.deinit();
    while (handed := graph.findWhatHandsOnNames(cur_file, cur_name)) {
        const source: FileId = switch (handed.module) {
            .File f => f,
            .Facade, .Inner, .Check, .Runtime, .External => break,
        };
        if (answers.on_path.contains(source)) {
            if (handed.name.eql(name)) return true;
            answers.times_met_under_another_name += 1;
        } else {
            let has_dyn = false;
            for (req of graph.requests(source)) {
                if (req.isDynamicStarExport()) {
                    has_dyn = true;
                    break;
                }
            }
            if (has_dyn) answers.files_found_off_path.append(source)?;
        }
        cur_file = source;
        cur_name = handed.name;
        const pair = FileNamePair{ file: cur_file, name: cur_name };
        if (met.contains(pair)) return false;
        met.put(pair, {})?;
    }
    return false;
}

fn findFirstStarThatLists(graph: *const ModuleGraphView, atoms: AtomInterner, file: ProgramFile, name: Atom, answers: *AnswersOfMocks): ModuleRef?! {
    const requests = graph.inOrderOfStars(ModuleRef{ File: file.file }, graph.requests(file.file));
    if (requests.len > MOST_REQUESTS_WALKED_AS_THEY_STAND) {
        if (!answers.stars.contains(file)) {
            let built = StarsOfFile.of(answers.allocator, graph, atoms, file.file)?;
            answers.stars.put(file, move built)?;
        }
        if (st := answers.stars.getPtr(file)) {
            if (place := st.first_that_lists.get(name)) { return requests[place].target; }
        }
        return null;
    }
    for (req of requests) {
        if (req.isStarExport() && graph.listsExport(req.target, name, atoms)) { return req.target; }
    }
    return null;
}

fn lessThanFileId(_: void, a: FileId, b: FileId): bool { return a < b; }

fn mayBringUnlistedName(graph: *const ModuleGraphView, req: GraphModuleRequest): bool {
    if (!req.isDynamicStarExport()) return false;
    if (!graph.interop(req.target).hasExportTable()) return true;
    return switch (req.target) {
        .File target => graph.hasDynamicNames(target),
        .Facade, .Inner, .Check, .Runtime, .External => false,
    };
}

fn isBehindUnlistedNames(graph: *const ModuleGraphView, declaring_file: FileId, requests: []const GraphModuleRequest, place: usize): bool {
    if (!graph.isNamedByMock(ModuleRef{ File: declaring_file })) return false;
    let i: usize = 0;
    while (i < place) : (i += 1) { if (mayBringUnlistedName(graph, requests[i])) return true; }
    return false;
}

fn isListedForRunAlone(allocator: std.mem.Allocator, graph: *const ModuleGraphView, atoms: AtomInterner, declaring_file: FileId, listing: FileId, name: Atom): bool! {
    if (!graph.isNamedByMock(ModuleRef{ File: declaring_file })) return false;
    let cur_file = listing;
    let cur_name = name;
    let met = std.AutoHashMap(FileNamePair, void).init(allocator);
    defer met.deinit();
    while (handed := graph.findWhatHandsOnNames(cur_file, cur_name)) {
        const source: FileId = switch (handed.module) {
            .File f => f,
            .Facade, .Inner, .Check, .Runtime, .External => break,
        };
        if (graph.hasDynamicNames(source) && !exportsNameItself(graph, atoms, source, handed.name)) {
            const comes_from = findFileThatEntryComesFrom(graph, atoms, source, handed.name);
            const is_settled_by_own_mock = (comes_from == null) && graph.isNamedByMock(ModuleRef{ File: source });
            let from_declaring = false;
            if (cf := comes_from) from_declaring = cf == declaring_file;
            return !is_settled_by_own_mock && !from_declaring;
        }
        cur_file = source;
        cur_name = handed.name;
        const pair = FileNamePair{ file: cur_file, name: cur_name };
        if (met.contains(pair)) return false;
        met.put(pair, {})?;
    }
    return false;
}

fn mockMayAnswerAheadOfDeclaration(
    graph: *const ModuleGraphView,
    atoms: AtomInterner,
    file: ProgramFile,
    name: Atom,
    declaring_file: FileId,
    answers: *AnswersOfMocks,
): bool! {
    const is_below_another = answers.on_path.count() > 0;
    const key = MockQueryKey{ file: file, name: name, declaring_file: declaring_file, is_below_another: is_below_another, };
    if (met := answers.walked_in_this_walk.get(file.file)) {
        if (met.rings) answers.rings_met += 1;
        if (met.files_under_another_name) answers.times_met_under_another_name += 1;
        return false;
    }
    if (kept := answers.kept.getPtr(key)) {
        let all_off = true;
        for (f of kept.holds_while_off_path.items) {
            if (answers.on_path.contains(f)) {
                all_off = false;
                break;
            }
        }
        if (all_off) {
            answers.files_found_off_path.appendSlice(kept.holds_while_off_path.items)?;
            return kept.answer;
        }
    }
    const requests = graph.inOrderOfStars(ModuleRef{ File: file.file }, graph.requests(file.file));
    const use_stars_raw = requests.len > MOST_REQUESTS_WALKED_AS_THEY_STAND;
    if (use_stars_raw && !answers.stars.contains(file)) {
        let built = StarsOfFile.of(answers.allocator, graph, atoms, file.file)?;
        answers.stars.put(file, move built)?;
    }
    let is_found_by_run = false;
    if (is_below_another) {
        is_found_by_run = !exportsNameItself(graph, atoms, file.file, name);
    } else if (use_stars_raw) {
        if (st := answers.stars.getPtr(file)) {
            is_found_by_run = st.files_that_run_follows.contains(declaring_file)
                || st.names_that_run_follows.contains(name);
        }
    } else {
        for (req of requests) {
            const is_decl = switch (req.target) {
                .File f => f == declaring_file,
                .Facade, .Inner, .Check, .Runtime, .External => false,
            };
            if (req.isDynamicStarExport() && (is_decl || graph.listsExport(req.target, name, atoms))) {
                is_found_by_run = true;
                break;
            }
        }
    }
    let use_stars = false;
    let last_place: usize? = null;
    let places_copy = std.array_list.Managed(usize).init(answers.allocator);
    defer places_copy.deinit();
    let first_that_lists_place: usize? = null;
    if (use_stars_raw) {
        if (st := answers.stars.getPtr(file)) {
            let comes_round = false;
            for (p of st.may_answer.items) {
                switch (requests[p].target) {
                    .File target => {
                        if (answers.on_path.contains(target)) {
                            comes_round = true;
                            break;
                        }
                    },
                    .Facade, .Inner, .Check, .Runtime, .External => {},
                }
            }
            if (!comes_round) {
                use_stars = true;
                const p_decl = st.first_that_leads_to.get(declaring_file);
                const p_list = st.first_that_lists.get(name);
                first_that_lists_place = p_list;
                if (pd := p_decl) { last_place = pd; }
                if (pl := p_list) {
                    if (lp := last_place) {
                        if (pl < lp) last_place = pl;
                    } else { last_place = pl; }
                }
                places_copy.appendSlice(st.may_answer.items)?;
            }
        }
    }
    if (!use_stars) {
        places_copy.ensureTotalCapacity(requests.len)?;
        let p: usize = 0;
        while (p < requests.len) : (p += 1) places_copy.appendAssumeCapacity(p);
    }
    const rings_met_before = answers.rings_met;
    const times_met_before = answers.times_met_under_another_name;
    const first_found_off_path = answers.files_found_off_path.items.len;
    answers.on_path.put(file.file, {})?;
    let is_ring_met_below = false;
    if (ftl := first_that_lists_place) {
        switch (requests[ftl].target) {
            .File first_f => {
                if (takesNameBackFromPath(graph, answers, first_f, name)?) {
                    is_ring_met_below = true;
                    answers.rings_met += 1;
                }
            },
            .Facade, .Inner, .Check, .Runtime, .External => {},
        }
    }
    let answer = false;
    for (place of places_copy.items) {
        let past_last = false;
        if (lp := last_place) past_last = place > lp;
        if (!is_found_by_run || (!is_ring_met_below && past_last)) break;
        const req = requests[place];
        const target: FileId = switch (req.target) {
            .File f => f,
            .Facade, .Inner, .Check, .Runtime, .External => {
                if (req.isDynamicStarExport() && graph.isNamedByMock(req.target)) {
                    answer = true;
                    break;
                }
                continue;
            },
        };
        if (!req.isStarExport()) continue;
        if (target == declaring_file) {
            answer = isBehindUnlistedNames(graph, declaring_file, requests, place);
            break;
        }
        if (!req.isDynamicStarExport()) {
            if (graph.listsExport(req.target, name, atoms)) {
                const taken_back = takesNameBackFromPath(graph, answers, target, name)?;
                if (taken_back) answers.rings_met += 1;
                if (!taken_back) break;
            }
            continue;
        }
        if (answers.on_path.contains(target)) {
            answers.rings_met += 1;
            continue;
        }
        const below = ProgramFile{ project: file.project, file: target };
        const rings_above = answers.rings_met;
        if (graph.isNamedByMock(req.target)
            || mockMayAnswerAheadOfDeclaration(graph, atoms, below, name, declaring_file, answers)?)
        {
            answer = true;
            break;
        }
        if (rings_above != answers.rings_met) {
            is_ring_met_below = true;
            continue;
        }
        if (graph.listsExport(req.target, name, atoms)) {
            const taken_back = takesNameBackFromPath(graph, answers, target, name)?;
            if (taken_back) answers.rings_met += 1;
            if (!taken_back) {
                answer = isBehindUnlistedNames(graph, declaring_file, requests, place)
                    || isListedForRunAlone(answers.allocator, graph, atoms, declaring_file, target, name)?;
                break;
            }
        }
    }
    if (!answer && is_found_by_run && !is_ring_met_below && graph.isNamedByMock(ModuleRef{ File: declaring_file })) {
        if (end_place := last_place) {
            switch (requests[end_place].target) {
                .File target => {
                    if (target == declaring_file || requests[end_place].isDynamicStarExport()) {
                        answer = isBehindUnlistedNames(graph, declaring_file, requests, end_place)
                            || isListedForRunAlone(answers.allocator, graph, atoms, declaring_file, target, name)?;
                    }
                },
                .Facade, .Inner, .Check, .Runtime, .External => {},
            }
        }
    }
    * = answers.on_path.remove(file.file);
    let found_off = std.array_list.Managed(FileId).init(answers.allocator);
    errdefer found_off.deinit();
    found_off.appendSlice(answers.files_found_off_path.items[first_found_off_path..])?;
    answers.files_found_off_path.items.len = first_found_off_path;
    const empty_ctx: void = undefined;
    std.mem.sort(FileId, found_off.items, empty_ctx, lessThanFileId);
    let w_idx: usize = 0;
    let r_idx: usize = 0;
    while (r_idx < found_off.items.len) : (r_idx += 1) {
        if (w_idx == 0 || found_off.items[w_idx - 1] != found_off.items[r_idx]) {
            found_off.items[w_idx] = found_off.items[r_idx];
            w_idx += 1;
        }
    }
    found_off.items.len = w_idx;
    if (is_below_another) { answers.files_found_off_path.appendSlice(found_off.items)?; }
    const met = WhatWalkMet{ rings: rings_met_before != answers.rings_met, files_under_another_name: times_met_before != answers.times_met_under_another_name, };
    if (!is_below_another) {
        answers.walked_in_this_walk.clearRetainingCapacity();
    } else if (!answer && (met.rings || met.files_under_another_name)) { answers.walked_in_this_walk.put(file.file, met)?; }
    if (!met.rings && !met.files_under_another_name) {
        if (old := answers.kept.getPtr(key)) { old.~init(); }
        answers.kept.put(key, KeptAnswer{ answer: answer, holds_while_off_path: move found_off, })?;
    } else { found_off.deinit(); }
    return answer;
}

pub const NamesLeftToRun = std.AutoHashMap(FileAtomKey, ModuleNamePair?);
pub const WritersOfExports = std.AutoHashMap(FileAtomKey, FileId);

fn listWritersOfExports(allocator: std.mem.Allocator, input: *const RecordInput, names_left_to_run: *const NamesLeftToRun): WritersOfExports! {
    let writers = WritersOfExports.init(allocator);
    errdefer writers.deinit();
    for (module of input.modules.modules.items) {
        const holder: ProgramFile = switch (module) {
            .File f => f,
            .Facade, .Inner, .Check, .Runtime, .External => continue,
        };
        const graph = &input.projectView(holder.project).graph;
        if (!graph.reachesMock(holder.file)) continue;
        for (exp of graph.exports(holder.file)) {
            if (!exp.is_read_from_object) continue;
            const key = FileAtomKey{ file: holder, name: exp.name };
            if (names_left_to_run.contains(key)) continue;
            if (writer := graph.findFileThatAsksMock(holder.file, &exp)) {
                if (writer != holder.file) { writers.put(key, writer)?; }
            }
        }
    }
    return move writers;
}

fn listNamesLeftToRun(allocator: std.mem.Allocator, input: *const RecordInput): NamesLeftToRun! {
    let answers = AnswersOfMocks.init(allocator);
    defer answers.~init();
    let left_to_run = NamesLeftToRun.init(allocator);
    errdefer left_to_run.deinit();
    for (module of input.modules.modules.items) {
        const asking: ProgramFile = switch (module) {
            .File f => f,
            .Facade, .Inner, .Check, .Runtime, .External => continue,
        };
        const graph = &input.projectView(asking.project).graph;
        if (!graph.isAnyModuleNamedByMock()) continue;
        let has_dyn = false;
        for (req of graph.requests(asking.file)) {
            if (req.isDynamicStarExport()) {
                has_dyn = true;
                break;
            }
        }
        if (!has_dyn) continue;
        for (exp of graph.exports(asking.file)) {
            const comes_from: FileId = switch (exp.binding) {
                .Variable sym => sym.file,
                .Indirect pair => switch (pair.module) {
                    .File src => src,
                    .Facade, .Inner, .Check, .Runtime, .External => continue,
                },
                .Synthetic, .Namespace => continue,
            };
            if (exp.origin != .Own
                && mockMayAnswerAheadOfDeclaration(graph, input.atoms, asking, exp.name, comes_from, &answers)?)
            {
                left_to_run.put(FileAtomKey{ file: asking, name: exp.name }, null)?;
            }
        }
    }
    if (left_to_run.count() > 0) {
        let handing_on = std.AutoHashMap(FileAtomKey, std.array_list.Managed(FileAtomKey)).init(allocator);
        defer {
            let it = handing_on.valueIterator();
            while (v := it.next()) v.deinit();
            handing_on.deinit();
        }
        let holding_stars = std.AutoHashMap(ProgramFile, std.array_list.Managed(ProgramFile)).init(allocator);
        defer {
            let it = holding_stars.valueIterator();
            while (v := it.next()) v.deinit();
            holding_stars.deinit();
        }
        for (module of input.modules.modules.items) {
            const handing: ProgramFile = switch (module) {
                .File f => f,
                .Facade, .Inner, .Check, .Runtime, .External => continue,
            };
            const graph = &input.projectView(handing.project).graph;
            for (entry of graph.namesHandedOn(handing.file)) {
                switch (entry.source) {
                    .File src_file => {
                        const src_key = FileAtomKey{
                            file: ProgramFile{ project: handing.project, file: src_file },
                            name: entry.name_in_source,
                        };
                        const gop = handing_on.getOrPut(src_key)?;
                        if (!gop.found_existing) { gop.value_ptr.* = std.array_list.Managed(FileAtomKey).init(allocator); }
                        gop.value_ptr.append(FileAtomKey{ file: handing, name: entry.name })?;
                    },
                    .Facade, .Inner, .Check, .Runtime, .External => {},
                }
            }
            for (req of graph.requests(handing.file)) {
                if (req.isStarExport()) {
                    switch (req.target) {
                        .File src_file => {
                            const src_pf = ProgramFile{ project: handing.project, file: src_file };
                            const gop = holding_stars.getOrPut(src_pf)?;
                            if (!gop.found_existing) {
                                gop.value_ptr.* = std.array_list.Managed(ProgramFile).init(allocator);
                            }
                            gop.value_ptr.append(handing)?;
                        },
                        .Facade, .Inner, .Check, .Runtime, .External => {},
                    }
                }
            }
        }
        let waiting = std.array_list.Managed(FileAtomKey).init(allocator);
        defer waiting.deinit();
        let key_it = left_to_run.keyIterator();
        while (k := key_it.next()) waiting.append(k.*)?;
        while (waiting.items.len > 0) {
            const item = waiting.pop();
            const asked = ModuleRef{ File: item.file.file };
            let hands_it_on = false;
            if (val := left_to_run.get(item)) hands_it_on = val != null;
            if (list := handing_on.getPtr(item)) {
                for (taken of list.items) {
                    if (!left_to_run.contains(taken)) {
                        left_to_run.put(taken, ModuleNamePair{ module: asked, name: item.name })?;
                        waiting.append(taken)?;
                    }
                }
            }
            if (hands_it_on) {
                if (holders := holding_stars.getPtr(item.file)) {
                    for (holder of holders.items) {
                        const graph = &input.projectView(holder.project).graph;
                        if (!exportsNameItself(graph, input.atoms, holder.file, item.name)
                            && graph.listsExport(ModuleRef{ File: holder.file }, item.name, input.atoms))
                        {
                            const first_star = findFirstStarThatLists(graph, input.atoms, holder, item.name, &answers)?;
                            if (fs := first_star) {
                                const matches_asked = switch (fs) {
                                    .File f => f == item.file.file,
                                    .Facade, .Inner, .Check, .Runtime, .External => false,
                                };
                                if (matches_asked) {
                                    const taken = FileAtomKey{ file: holder, name: item.name };
                                    if (!left_to_run.contains(taken)) {
                                        left_to_run.put(taken, ModuleNamePair{ module: asked, name: item.name })?;
                                        waiting.append(taken)?;
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    return move left_to_run;
}

struct AskedDefault {
    file: FileId,
    export_name: Atom?,
}

struct ModuleAtomPair {
    module: ModuleId,
    name: Atom,
}

struct RecordBuilder {
    allocator: std.mem.Allocator,
    input: *const RecordInput,
    strings: *StringTable,
    names: std.AutoHashMap(Atom, StringId),
    synthetic_exports: []const std.array_list.Managed(MergedSyntheticExport),
    is_named_at_run_time: []const bool,
    units_with_positions: std.array_list.Managed(PlaceUnitPair),
    ambiguous_exports: std.array_list.Managed(RecordAmbiguousExport),
    names_left_to_run: *const NamesLeftToRun,
    writers_of_exports: *const WritersOfExports,
    static fn init(
        allocator: std.mem.Allocator,
        input: *const RecordInput,
        strings: *StringTable,
        synthetic_exports: []const std.array_list.Managed(MergedSyntheticExport),
        is_named_at_run_time: []const bool,
        names_left_to_run: *const NamesLeftToRun,
        writers_of_exports: *const WritersOfExports,
    ): RecordBuilder {
        return RecordBuilder{
            allocator: allocator,
            input: input,
            strings: strings,
            names: std.AutoHashMap(Atom, StringId).init(allocator),
            synthetic_exports: synthetic_exports,
            is_named_at_run_time: is_named_at_run_time,
            units_with_positions: std.array_list.Managed(PlaceUnitPair).init(allocator),
            ambiguous_exports: std.array_list.Managed(RecordAmbiguousExport).init(allocator),
            names_left_to_run: names_left_to_run,
            writers_of_exports: writers_of_exports,
        };
    }
    fn internAtom(*_, atom: Atom): StringId! {
        if (existing := _.names.get(atom)) return existing;
        const id = _.strings.intern(_.input.atoms.bytes(atom))?;
        _.names.put(atom, id)?;
        return id;
    }
    fn buildModules(*_, units: []const LinkUnit, start_idx: u32, end_idx: u32): BuildRangeResult! {
        let first_id: ModuleId? = null;
        let records = std.array_list.Managed(ModuleRecord).init(_.allocator);
        errdefer { for (*r of records.items) r.~init(); records.deinit(); }
        records.ensureTotalCapacity(@as(usize, end_idx - start_idx))?;
        let index = start_idx;
        while (index < end_idx) : (index += 1) {
            const module = _.input.modules.modules.items[@as(usize, index)];
            const id = _.input.numbering.modules.items[@as(usize, index)] ?? continue;
            if (fid := first_id) {
                std.debug.assert(id.index() == fid.index() + records.items.len);
            } else { first_id = id; }
            const rec = switch (module) {
                .File file => file_blk: {
                    const unit_opt = module_table.findUnit(units, module);
                    if (u := unit_opt) {
                        _.units_with_positions.append(PlaceUnitPair{ place: @as(u32, @intCast(records.items.len)), unit: u, })?;
                    }
                    break :file_blk _.buildFileRecord(units, unit_opt, index, file)?;
                },
                .Inner inner => _.buildFurtherRecord(index, module, inner.file)?,
                .Facade file => _.buildFurtherRecord(index, module, file)?,
                .Check file => _.buildFurtherRecord(index, module, file)?,
                .Runtime rt => rt_blk: {
                    const path = _.strings.intern(builtins_table.specifierOf(rt))?;
                    let r = ModuleRecord.create(_.allocator, InteropInfo.RUNTIME, path, path);
                    errdefer r.~init();
                    r.runtime_module = rt;
                    r.other_names.deinit();
                    r.other_names = _.otherNamesOf(rt)?;
                    r.synthetic_exports.deinit();
                    r.synthetic_exports = _.buildSyntheticExports(index)?;
                    r.flags |= _.flagsOfRuntimeModule(rt);
                    break :rt_blk move r;
                },
                .External ext => _.buildExternalRecord(index, ext.importer, ext.specifier, ext.type_attribute)?,
            };
            records.appendAssumeCapacity(move rec);
        }
        return BuildRangeResult{ first_id: first_id, records: move records };
    }
    fn buildExternalRecord(*_, index: u32, importer: ProgramFile, specifier: Atom, type_attribute: u8?): ModuleRecord! {
        const graph = &_.input.projectView(importer.project).graph;
        const own = ModuleRef{ External: pkeys.ModuleRefExternal{ importer: importer.file, specifier: specifier, type_attribute: type_attribute, } };
        const kind = graph.externalKind(own) ?? ExternalKind.UncompiledCode;
        const path = _.internAtom(specifier)?;
        let record = ModuleRecord.create(_.allocator, InteropInfo.ofExternal(kind), path, path);
        errdefer record.~init();
        record.referrer = _.input.idOf(importer.project, ModuleRef{ File: importer.file });
        switch (kind) {
            .UncompiledCode => {
                record.external_kind = .UncompiledCode;
                if (graph.isImportedAsNamespace(own)) { record.flags |= ModuleFlags.IS_IMPORTED_AS_NAMESPACE; }
                if (ta := type_attribute) {
                    const attr_str = typeAttributeBytes(ta);
                    record.type_attribute = _.strings.intern(attr_str)?;
                }
            },
            .HostValue => {
                record.external_kind = .HostValue;
                record.synthetic_exports.deinit();
                record.synthetic_exports = _.buildSyntheticExports(index)?;
            },
        }
        return move record;
    }
    fn buildFileRecord(*_, units: []const LinkUnit, unit_opt: u32?, index: u32, file: ProgramFile): ModuleRecord! {
        const pview = _.input.projectView(file.project);
        const graph = &pview.graph;
        const sources = &pview.sources;
        const path = _.strings.intern(sources.publicPath(file.file))?;
        const display_path = _.strings.intern(sources.displayPath(file.file))?;
        const own = ModuleRef{ File: file.file };
        const interop = graph.interop(own);
        let record = ModuleRecord.create(_.allocator, interop, path, display_path);
        errdefer record.~init();
        std.debug.assert(unit_opt != null || !graph.isCodeOfProgram(own));
        let unit_idx: u32? = null;
        if (u := unit_opt) { if (!graph.isLibrary(file.file)) unit_idx = u; }
        if (unit_idx == null) {
            const is_decl = file.project == .Application && sources.kind(file.file) == .TypesOnly;
            if (!is_decl) record.flags = ModuleFlags.IS_LIBRARY;
        } else {
            if (graph.hasNoSideEffects(file.file)) record.flags |= ModuleFlags.HAS_NO_SIDE_EFFECTS;
            if (isBundlerHelper(sources.kind(file.file), interop.kind)) record.flags |= ModuleFlags.IS_BUNDLER_HELPER;
            const unit = &units[@as(usize, unit_idx.?)];
            const fragment = &unit.module;
            const ids = &_.input.numbering.tables.items[@as(usize, unit.tables)];
            record.body = findProgramId(FunctionId, fragment.body, ids.functions.items);
            const unreadable = sources.isUnreadableParseFailure(file.file)
                || graph.isFoundByComputedNamesAlone(file.file);
            if ((fragment.throws_at_load || unreadable) && interop.hasExportTable()) {
                record.flags |= ModuleFlags.THROWS_AT_LOAD;
            }
            switch (interop.kind) {
                .SourceText => {
                    record.flags |= _.plannedFlags(file.project, own);
                    record.exposes_global_object = graph.exposesGlobalObject(own);
                    if (attr := sources.secondFormTypeAttribute(file.file)) {
                        record.type_attribute = _.strings.intern(attr)?;
                    }
                    record.data = findProgramId(DataId, fragment.data, ids.data.items);
                    _.fillExportTableRecord(file, &record)?;
                },
                .Data => {
                    if (graph.mayBeMocked(own)) record.flags |= ModuleFlags.MAY_BE_MOCKED;
                    if (graph.mayBeEvicted(own)) record.flags |= ModuleFlags.MAY_BE_EVICTED;
                    if (graph.isFoundByName(own) || graph.isNamedByCopies(own)) {
                        record.flags |= ModuleFlags.IS_FOUND_BY_NAME;
                    }
                    if (interop.loader_returns_namespace) record.flags |= ModuleFlags.LOADER_RETURNS_NAMESPACE;
                    record.data = findProgramId(DataId, fragment.data, ids.data.items);
                    _.fillExportTableRecord(file, &record)?;
                },
                .CommonJs => {
                    record.flags |= _.plannedFlags(file.project, own);
                    record.exposes_global_object = graph.exposesGlobalObject(own);
                    record.exports_are_read_off_module_object = graph.usesModuleObject(own);
                    record.requests.deinit();
                    record.requests = _.buildRequests(file.project, own)?;
                    record.exports_variable = _.input.exportsVariable(ProgramModule{ File: file });
                },
                .RuntimeSource => {
                    record.runtime_module = graph.runtimeModule(file.file);
                    record.other_names.deinit();
                    record.other_names = _.otherNamesOf(record.runtime_module)?;
                    record.flags |= _.flagsOfRuntimeModule(record.runtime_module);
                    record.synthetic_exports.deinit();
                    record.synthetic_exports = _.buildSyntheticExports(index)?;
                    const app_graph = &_.input.projectView(.Application).graph;
                    let named_to_runner = false;
                    if (rm := record.runtime_module) named_to_runner = app_graph.isNamedToTestRunner(rm);
                    if (!_.is_named_at_run_time[@as(usize, index)] && !named_to_runner) {
                        record.flags |= ModuleFlags.IS_LOADED_BY_IMPORT_ONLY;
                    }
                },
                .Runtime, .External => unreachable,
            }
            for (named of fragment.files_named_without_load.items) {
                const target = _.input.idOf(file.project, ModuleRef{ File: named });
                let has_req = false;
                for (r of record.requests.items) {
                    if (r.target.eql(target)) {
                        has_req = true;
                        break;
                    }
                }
                if (!has_req) {
                    record.requests.append(RecordRequest{ target: target, phase: .Evaluation, is_dynamic_star_export: false, kind: .Require, completes: false, is_hoisted: false, star_place: null, })?;
                }
            }
        }
        return move record;
    }
    fn buildFurtherRecord(*_, index: u32, module: ProgramModule, file: ProgramFile): ModuleRecord! {
        const pview = _.input.projectView(file.project);
        const graph = &pview.graph;
        const sources = &pview.sources;
        const own_pair = module.inOwnProject() ?? @panic("the record belongs to a file");
        const id = _.input.numbering.modules.items[@as(usize, index)] ?? @panic("every module has an id");
        let path_buf: [32]u8 = undefined;
        const path_slice = std.fmt.bufPrint(&path_buf, "#{d}", .{ id.index() }) catch unreachable;
        const path = _.strings.intern(path_slice)?;
        const display_path = _.strings.intern(sources.displayPath(file.file))?;
        const interop = graph.interop(own_pair.module);
        let record = ModuleRecord.create(_.allocator, interop, path, display_path);
        errdefer record.~init();
        record.flags = _.plannedFlags(own_pair.project, own_pair.module);
        record.exposes_global_object = graph.exposesGlobalObject(own_pair.module);
        if (isBundlerHelper(sources.kind(file.file), interop.kind)) { record.flags |= ModuleFlags.IS_BUNDLER_HELPER; }
        record.body = _.input.bodyOf(module);
        record.requests.deinit();
        record.requests = _.buildRequests(own_pair.project, own_pair.module)?;
        record.exports_variable = _.input.exportsVariable(module);
        switch (module) {
            .Facade => {
                if (isFilledByLoader(graph, own_pair.module)) {
                    record.synthetic_exports.deinit();
                    record.synthetic_exports = _.buildSyntheticExports(index)?;
                } else {
                    record.exports.deinit();
                    record.exports = _.buildExports(own_pair.project, null, graph.exportsOf(own_pair.module))?;
                }
            },
            .Inner, .Check => {},
            .File, .Runtime, .External => unreachable,
        }
        return move record;
    }
    fn otherNamesOf(*_, module_opt: RuntimeModule?): (std.array_list.Managed(StringId))! {
        let out = std.array_list.Managed(StringId).init(_.allocator);
        errdefer out.deinit();
        if (mod := module_opt) {
            const aliases = builtins_table.otherSpecifiersOf(mod);
            out.ensureTotalCapacity(aliases.len)?;
            for (alias of aliases) { out.appendAssumeCapacity(_.strings.intern(alias)?); }
        }
        return move out;
    }
    fn flagsOfRuntimeModule(module_opt: RuntimeModule?): u32 {
        const mod = module_opt ?? return 0;
        const graph = &_.input.projectView(.Application).graph;
        let flags: u32 = 0;
        if (graph.mayBeMocked(ModuleRef{ Runtime: mod })) flags |= ModuleFlags.MAY_BE_MOCKED;
        if (graph.rejectsRequireCacheOverride(mod)) flags |= ModuleFlags.REJECTS_REQUIRE_CACHE_OVERRIDE;
        if (graph.isExposedByTestRunner(mod)) flags |= ModuleFlags.IS_EXPOSED_BY_TEST_RUNNER;
        return flags;
    }
    fn plannedFlags(project: ProjectId, module: ModuleRef): u32 {
        const pview = _.input.projectView(project);
        const graph = &pview.graph;
        let flags = graph.plannedFlagsExtra(module);
        if (graph.mayBeMocked(module)) flags |= ModuleFlags.MAY_BE_MOCKED;
        if (graph.mayBeEvicted(module) && graph.isCodeOfProgram(module)) flags |= ModuleFlags.MAY_BE_EVICTED;
        if (graph.isImportedAsNamespace(module)) flags |= ModuleFlags.IS_IMPORTED_AS_NAMESPACE;
        switch (module) {
            .File file => {
                if (pview.sources.dependsOnMoreThanSource(file)) { flags |= ModuleFlags.DEPENDS_ON_MORE_THAN_SOURCE; }
            },
            .Facade, .Inner, .Check, .Runtime, .External => {},
        }
        const named_by_copies = graph.isNamedByCopies(module) && graph.isCodeOfProgram(module);
        if (graph.isFoundByName(module) || named_by_copies) flags |= ModuleFlags.IS_FOUND_BY_NAME;
        return flags;
    }
    fn buildRequests(project: ProjectId, module: ModuleRef): (std.array_list.Managed(RecordRequest))! {
        const requests = _.input.projectView(project).graph.requestsOf(module);
        let places = std.array_list.Managed(u32).init(_.allocator);
        defer places.deinit();
        let follows_every_star = true;
        let follows_no_star = true;
        let has_no_star_place = false;
        let is_sorted = true;
        let prev_place: u32 = 0;
        let first_star = true;
        for (req of requests) {
            if (!req.isStarExport()) continue;
            if (req.star_place == NO_STAR_PLACE) has_no_star_place = true;
            if (!first_star && req.star_place < prev_place) is_sorted = false;
            prev_place = req.star_place;
            first_star = false;
            places.append(req.star_place)?;
            if (req.isDynamicStarExport()) {
                follows_no_star = false;
            } else { follows_every_star = false; }
        }
        const says_nothing_new = follows_no_star || (follows_every_star && is_sorted);
        if (says_nothing_new || has_no_star_place) {
            places.clearRetainingCapacity();
        } else {
            const empty_ctx: void = undefined;
            std.mem.sort(u32, places.items, empty_ctx, lessThanU32);
        }
        let out = std.array_list.Managed(RecordRequest).init(_.allocator);
        errdefer out.deinit();
        out.ensureTotalCapacity(requests.len)?;
        for (req of requests) {
            let star_place: u32? = null;
            if (req.isStarExport() && places.items.len > 0) {
                let lo: usize = 0;
                let hi: usize = places.items.len;
                while (lo < hi) {
                    const mid = lo + (hi - lo) / 2;
                    if (places.items[mid] < req.star_place) {
                        lo = mid + 1;
                    } else { hi = mid; }
                }
                star_place = @as(u32, @intCast(lo));
            }
            out.appendAssumeCapacity(RecordRequest{
                target: _.input.idOf(project, req.target),
                phase: req.phase,
                is_dynamic_star_export: req.isDynamicStarExport(),
                kind: req.kind,
                completes: req.form != .RequireIncomplete,
                is_hoisted: req.form == .ImportHoisted,
                star_place: star_place,
            });
        }
        return move out;
    }
    fn buildExports(*_, project: ProjectId, holder: FileId?, exports: []const GraphModuleExport): (std.array_list.Managed(RecordExport))! {
        let out = std.array_list.Managed(RecordExport).init(_.allocator);
        errdefer out.deinit();
        for (exp of exports) {
            if (!exp.is_read_from_object) continue;
            const writer = if (h := holder) _.findWriter(project, h, &exp) else null;
            if (rec_val := _.buildExport(project, holder, &exp)?) {
                let rec = rec_val;
                rec.writer = writer;
                out.append(rec)?;
            }
        }
        return move out;
    }
    fn findWriter(project: ProjectId, holder: FileId, exp: *const GraphModuleExport): ModuleId? {
        const is_followed = switch (exp.binding) {
            .Variable, .Synthetic => true,
            .Namespace, .Indirect => false,
        };
        if (!is_followed) return null;
        const key = FileAtomKey{ file: ProgramFile{ project: project, file: holder }, name: exp.name };
        const writer = _.writers_of_exports.get(key) ?? return null;
        return _.input.idOf(project, ModuleRef{ File: writer });
    }
    fn fillExportTableRecord(*_, pf: ProgramFile, record: *ModuleRecord)! {
        const project = pf.project;
        const file = pf.file;
        const graph = &_.input.projectView(project).graph;
        if (graph.hasTopLevelAwait(file)) record.flags |= ModuleFlags.HAS_TOP_LEVEL_AWAIT;
        record.requests.deinit();
        record.requests = _.buildRequests(project, ModuleRef{ File: file })?;
        if (graph.listsNamesOfStatements()) {
            for (atom of graph.statementNames(file)) { record.names_of_statements.append(_.internAtom(atom)?)?; }
        }
        let exports = std.array_list.Managed(GraphModuleExport).init(_.allocator);
        defer exports.deinit();
        for (exp of graph.exports(file)) {
            const key = FileAtomKey{ file: pf, name: exp.name };
            if (asked_opt := _.names_left_to_run.get(key)) {
                if (asked := asked_opt) {
                    exports.append(GraphModuleExport{
                        name: exp.name,
                        origin: exp.origin,
                        binding: ExportBinding{ Indirect: asked },
                        is_read_from_object: exp.is_read_from_object,
                    })?;
                }
            } else { exports.append(exp)?; }
        }
        const names_left_out = graph.namesLeftOut(file);
        if (names_left_out.len > 0) {
            let whole_opt: GraphModuleExport? = null;
            for (exp of exports.items) {
                if (exp.name.eql(KNOWN_DEFAULT)) {
                    whole_opt = exp;
                    break;
                }
            }
            if (whole := whole_opt) {
                for (name of names_left_out) {
                    exports.append(GraphModuleExport{ name: name, origin: whole.origin, binding: whole.binding, is_read_from_object: whole.is_read_from_object, })?;
                }
                const sort_ctx = AtomSortCtx{ atoms: _.input.atoms };
                std.mem.sort(GraphModuleExport, exports.items, sort_ctx, lessThanGraphExport);
            }
        }
        record.exports.deinit();
        record.exports = _.buildExports(project, file, exports.items)?;
        if (names_left_out.len > 0) {
            const default_name = _.internAtom(KNOWN_DEFAULT)?;
            let whole_var: VariableId? = null;
            for (exp of record.exports.items) {
                if (exp.name.eql(default_name)) {
                    whole_var = exp.variable;
                    break;
                }
            }
            if (wv := whole_var) {
                for (*exp of record.exports.items) {
                    let same_var = false;
                    if (ev := exp.variable) same_var = ev.eql(wv);
                    exp.is_omitted = same_var && !exp.name.eql(default_name);
                }
            }
        }
        for (name of graph.ambiguousNames(file)) {
            _.ambiguous_exports.append(RecordAmbiguousExport{
                module: _.input.idOf(project, ModuleRef{ File: file }),
                name: _.internAtom(name)?,
            })?;
        }
        const reqs = graph.requestsOf(ModuleRef{ File: file });
        for (req of graph.requiredNames(file)) {
            const exporter = if (req.is_found_unless_mocked)
                (graph.facade(req.module) ?? req.module)
            else
                req.module;
            const rule = graph.interop(req.module).export_rule;
            const may_be_gone = req.is_found_unless_mocked && rule != .RuntimeModule;
            if (may_be_gone && !containsRequestTarget(reqs, exporter)) continue;
            let exp_name: StringId? = null;
            let spec: StringId? = null;
            let drops = false;
            let by_star = false;
            if (ab := req.asked_by) {
                const st = ab.statement();
                exp_name = _.internAtom(st.export_name)?;
                spec = _.internAtom(st.specifier)?;
                switch (ab) {
                    .Named n => drops = n.drops_if_absent,
                    .Star => by_star = true,
                }
            }
            record.required_names.append(RecordRequiredName{
                module: _.input.idOf(project, exporter),
                name: _.internAtom(req.name)?,
                may_be_absent: req.is_found_unless_mocked,
                export_name: exp_name,
                specifier: spec,
                drops_export_if_absent: drops,
                is_requested_by_star_export: by_star,
            })?;
        }
        let asked_defaults = std.array_list.Managed(AskedDefault).init(_.allocator);
        defer asked_defaults.deinit();
        for (exp of graph.exports(file)) {
            if (exp.origin != .Own) continue;
            let exporter_opt: ModuleRef? = null;
            switch (exp.binding) {
                .Synthetic sid => {
                    const info = graph.syntheticExport(sid);
                    if (info.name.eql(KNOWN_DEFAULT)) exporter_opt = info.module;
                },
                .Indirect pair => { if (pair.name.eql(KNOWN_DEFAULT)) exporter_opt = pair.module; },
                .Variable, .Namespace => {},
            }
            if (exporter := exporter_opt) { appendAskedDefault(graph, &asked_defaults, exporter, exp.name)?; }
        }
        for (ib of graph.importBindings(file)) {
            let exporter_opt: ModuleRef? = null;
            switch (ib.binding) {
                .Synthetic sid => {
                    const info = graph.syntheticExport(sid);
                    if (info.name.eql(KNOWN_DEFAULT)) exporter_opt = info.module;
                },
                .Exports mod => exporter_opt = mod,
                .Other => {},
            }
            if (exporter := exporter_opt) { appendAskedDefault(graph, &asked_defaults, exporter, null)?; }
        }
        const written_reqs = graph.requests(file);
        for (asked of asked_defaults.items) {
            const target_ref = ModuleRef{ File: asked.file };
            const is_written = containsRequestTarget(written_reqs, target_ref);
            let eff_name: Atom? = null;
            if (en := asked.export_name) {
                eff_name = en;
            } else if (!is_written) { eff_name = KNOWN_DEFAULT; }
            const exporter = graph.facade(target_ref) ?? target_ref;
            if (!containsRequestTarget(reqs, exporter)) continue;
            const path = _.input.projectView(project).sources.publicPath(asked.file);
            let exp_name_id: StringId? = null;
            if (en := eff_name) exp_name_id = _.internAtom(en)?;
            const spec_id: StringId? = if (eff_name != null) _.strings.intern(path)? else null;
            record.required_names.append(RecordRequiredName{
                module: _.input.idOf(project, exporter),
                name: _.internAtom(KNOWN_DEFAULT)?,
                may_be_absent: false,
                export_name: exp_name_id,
                specifier: spec_id,
                drops_export_if_absent: false,
                is_requested_by_star_export: false,
            })?;
        }
    }
    fn buildExport(*_, project: ProjectId, holder: FileId?, exp: *const GraphModuleExport): (RecordExport?)! {
        const holder_project = project;
        const is_found_by_run: bool = switch (exp.binding) {
            .Indirect pair => switch (pair.module) {
                .File f => _.names_left_to_run.contains(FileAtomKey{
                    file: ProgramFile{ project: project, file: f },
                    name: pair.name,
                }),
                .Facade, .Inner, .Check, .Runtime, .External => false,
            },
            .Variable, .Synthetic, .Namespace => false,
        };
        let resolved_proj = project;
        let resolved_binding = exp.binding;
        if (!is_found_by_run) {
            const listed = findListedBinding(&_.input.projects, _.input.atoms, project, exp.binding) ?? return null;
            const keep_original: bool = switch (exp.binding) {
                .Indirect => switch (listed.binding) {
                    .Synthetic copy_id => _.input.projectView(listed.project).graph.mayStayEmpty(copy_id),
                    .Variable, .Namespace, .Indirect => false,
                },
                .Variable, .Synthetic, .Namespace => false,
            };
            if (!keep_original) {
                resolved_proj = listed.project;
                resolved_binding = listed.binding;
            }
        }
        const base_name = _.internAtom(exp.name)?;
        const from_star = exp.origin != .Own;
        const graph = &_.input.projectView(resolved_proj).graph;
        switch (resolved_binding) {
            .Variable sym => {
                if (field := graph.fieldOfExport(sym.file, sym.id)) {
                    const exporter: FileId? = if (holder_project == resolved_proj) holder else null;
                    let own_rec = RecordExport{ name: base_name, kind: .Field, is_from_star_export: from_star, layout: _.input.instanceLayoutOf(resolved_proj, sym.file), field: field, };
                    if (ex := exporter) {
                        if (ex == sym.file) return own_rec;
                        if (link := graph.fieldOfReexportPath(ex, exp.name, resolved_binding)) {
                            const hop = _.findFirstHop(resolved_proj, exporter, exp, sym);
                            own_rec.link = link;
                            own_rec.module = hop.module;
                            own_rec.import_name = _.internAtom(hop.name)?;
                            return own_rec;
                        }
                        if (graph.hasInstanceLayout(ex)) return null;
                    }
                    return own_rec;
                }
            },
            .Synthetic, .Namespace, .Indirect => {},
        }
        return switch (resolved_binding) {
            .Variable, .Synthetic => var_blk: {
                const key = exportedVariableKey(graph, resolved_binding) ?? @panic("the binding is a variable");
                const hidden = switch (resolved_binding) {
                    .Synthetic copy_id => graph.mayStayEmpty(copy_id),
                    .Variable, .Namespace, .Indirect => false,
                };
                const exporter: FileId? = if (holder_project == resolved_proj) holder else null;
                const first = _.findRequestedModule(resolved_proj, exporter, exp.name, resolved_binding);
                let req_mod: ModuleId? = null;
                let imp_name: StringId? = null;
                if (f := first) {
                    req_mod = f.module;
                    imp_name = _.internAtom(f.name)?;
                }
                break :var_blk RecordExport{
                    name: base_name,
                    kind: .Variable,
                    is_from_star_export: from_star,
                    variable: _.input.exportedVariable(resolved_proj, key),
                    is_hidden_until_initialized: hidden,
                    requested: req_mod,
                    import_name: imp_name,
                };
            },
            .Namespace ns => ns_blk: {
                const exporter: FileId? = if (holder_project == resolved_proj) holder else null;
                let link: u32? = null;
                if (ex := exporter) {
                    if (graph.hasInstanceLayout(ex)) link = graph.fieldOfReexportPath(ex, exp.name, resolved_binding);
                }
                const first = _.findRequestedModule(resolved_proj, exporter, exp.name, resolved_binding);
                let req_mod: ModuleId? = null;
                let imp_name: StringId? = null;
                if (f := first) {
                    req_mod = f.module;
                    imp_name = _.internAtom(f.name)?;
                }
                break :ns_blk RecordExport{
                    name: base_name,
                    kind: .Namespace,
                    is_from_star_export: from_star,
                    module: _.input.idOf(resolved_proj, ns.module),
                    phase: ns.phase,
                    link: if (first != null) link else null,
                    requested: req_mod,
                    import_name: imp_name,
                };
            },
            .Indirect pair => RecordExport{ name: base_name, kind: .Indirect, is_from_star_export: from_star, module: _.input.idOf(resolved_proj, pair.module), import_name: _.internAtom(pair.name)?, },
        };
    }
    fn findRequestedModule(project: ProjectId, exporter_opt: FileId?, name: Atom, binding: ExportBinding): ModuleAtomPair? {
        const exporter = exporter_opt ?? return null;
        const graph = &_.input.projectView(project).graph;
        if (!graph.hasInstanceLayout(exporter)) return null;
        const next_pair = graph.findReexportOfBinding(exporter, name, binding) ?? return null;
        if (next_pair.file == exporter || !graph.holdsLinkOrMock(exporter, next_pair.file)) return null;
        const pm = _.input.projectView(project).key_ctx.module(ModuleRef{ File: next_pair.file });
        const mid = _.input.findId(pm) ?? return null;
        return ModuleAtomPair{ module: mid, name: next_pair.name };
    }
    fn findFirstHop(project: ProjectId, exporter_opt: FileId?, exp: *const GraphModuleExport, declared: Sym): ModuleAtomPair {
        const graph = &_.input.projectView(project).graph;
        const binding = ExportBinding{ Variable: declared };
        if (exporter := exporter_opt) {
            if (hop := graph.findReexportOfBinding(exporter, exp.name, binding)) {
                const pm = _.input.projectView(project).key_ctx.module(ModuleRef{ File: hop.file });
                if (mid := _.input.findId(pm)) {
                    return ModuleAtomPair{ module: mid, name: hop.name };
                }
            }
        }
        for (listed of graph.exports(declared.file)) {
            switch (listed.binding) {
                .Variable sym => {
                    if (sym.eql(declared)) {
                        return ModuleAtomPair{
                            module: _.input.idOf(project, ModuleRef{ File: declared.file }),
                            name: listed.name,
                        };
                    }
                },
                .Synthetic, .Namespace, .Indirect => {},
            }
        }
        @panic("an instance holds only exported variables");
    }
    fn buildSyntheticExports(*_, index: u32): (std.array_list.Managed(RecordSyntheticExport))! {
        const exports = _.synthetic_exports[@as(usize, index)].items;
        let out = std.array_list.Managed(RecordSyntheticExport).init(_.allocator);
        errdefer out.deinit();
        out.ensureTotalCapacity(exports.len)?;
        for (exp of exports) {
            const variable = _.input.numbering.variables.items[@as(usize, exp.merged_variable)];
            if (variable == null && !exp.is_replaceable) continue;
            out.appendAssumeCapacity(RecordSyntheticExport{ name: _.internAtom(exp.name)?, variable: variable, is_known_member: exp.is_known_member, is_replaceable: exp.is_replaceable, });
        }
        return move out;
    }
    fn buildFailures(*_): (std.array_list.Managed(RecordModuleFailure))! {
        let records = std.array_list.Managed(RecordModuleFailure).init(_.allocator);
        errdefer records.deinit();
        const project_list: [2]ProjectId = [ .Application, .Runtime ];
        for (proj of project_list) {
            const pview = _.input.projectView(proj);
            const ids = _.input.numbering.module_failures.getConst(proj);
            const failures = pview.graph.failures();
            let i: usize = 0;
            while (i < failures.len && i < ids.len) : (i += 1) {
                const fid = ids[i] ?? continue;
                std.debug.assert(fid.index() == records.items.len);
                records.append(_.buildFailure(proj, &failures[i])?)?;
            }
        }
        for (proj of project_list) {
            const pview = _.input.projectView(proj);
            const ids = _.input.numbering.module_failures.getConst(proj);
            for (file of pview.graph.unloadableFiles()) {
                const fail_idx = pview.graph.loadFailure(file) ?? continue;
                if (@as(usize, fail_idx) >= ids.len) continue;
                const fid = ids[@as(usize, fail_idx)] ?? continue;
                const pm = pview.key_ctx.module(ModuleRef{ File: file });
                const mod_id = _.input.findId(pm) ?? continue;
                const orig = records.items[fid.index()];
                if (orig.exporter != null) continue;
                records.append(RecordModuleFailure{ importer: orig.importer, specifier: orig.specifier, exporter: null, export_specifier: null, failed_load_root: mod_id, })?;
            }
        }
        return move records;
    }
    fn buildFailure(*_, project: ProjectId, failure: *const GraphModuleFailure): RecordModuleFailure! {
        let export_specifier: StringId? = null;
        let specifier: StringId = StringId.new(0);
        let exporter_opt: ModuleRef? = null;
        switch (failure.kind) {
            .NotAProgram => {
                const path = _.input.projectView(project).sources.publicPath(failure.importer);
                specifier = _.strings.intern(path)?;
            },
            .Unresolved atom => { specifier = _.internAtom(atom)?; },
            .UnresolvedAtLoad atom => { specifier = _.internAtom(atom)?; },
            .ExportMayBeAbsent info => {
                if (ab := info.asked_by) {
                    export_specifier = _.internAtom(ab.specifier)?;
                    specifier = _.internAtom(ab.export_name)?;
                } else { specifier = _.internAtom(info.name)?; }
                exporter_opt = info.exporter;
            },
            .ExportNotFound, .ExportAmbiguous => unreachable,
        }
        let exporter_id: ModuleId? = null;
        if (ex := exporter_opt) exporter_id = _.input.idOf(project, ex);
        return RecordModuleFailure{
            importer: _.input.idOf(project, ModuleRef{ File: failure.importer }),
            specifier: specifier,
            exporter: exporter_id,
            export_specifier: export_specifier,
            failed_load_root: null,
        };
    }
    ~init() {
        _.names.deinit();
        _.units_with_positions.deinit();
        _.ambiguous_exports.deinit();
    }
}

struct BuildRangeResult {
    first_id: ModuleId?,
    records: std.array_list.Managed(ModuleRecord),
    ~init() {
        for (*r of _.records.items) r.~init();
        _.records.deinit();
    }
}

fn containsRequestTarget(reqs: []const GraphModuleRequest, target: ModuleRef): bool {
    for (r of reqs) { if (std.meta.eql(r.target, target)) return true; }
    return false;
}

fn appendAskedDefault(graph: *const ModuleGraphView, out: *std.array_list.Managed(AskedDefault), exporter: ModuleRef, export_name: Atom?)! {
    const file: FileId = switch (exporter) {
        .File f => f,
        .Facade, .Inner, .Check, .Runtime, .External => { return; },
    };
    const mod_ref = ModuleRef{ File: file };
    if (!(graph.isImportableDuringEvaluation(mod_ref)
        || graph.mayFailInRequire(file)
        || graph.mayBeMocked(mod_ref)))
    { return; }
    for (existing of out.items) { if (existing.file == file) return; }
    out.append(AskedDefault{ file: file, export_name: export_name })?;
}

fn lessThanU32(_: void, a: u32, b: u32): bool { return a < b; }

fn isBundlerHelper(source: SourceKind, kind: ModuleKind): bool {
    return switch (source) {
        .RuntimeModule => kind == .SourceText || kind == .CommonJs,
        .Program, .Data, .RuntimeFunctions, .TypesOnly => false,
    };
}

fn typeAttributeBytes(loader: u8): []const u8 {
    return switch (loader) {
        1 => "json",
        2 => "text",
        3 => "toml",
        4 => "yaml",
        else => "bytes",
    };
}

fn findProgramId(comptime I: type, local: I?, ids: []const I?): I? {
    const loc = local ?? return null;
    return ids[loc.index()] ?? @panic("link dropped the body or the data of an evaluated module");
}

struct BuiltAllModules {
    modules: std.array_list.Managed(ModuleRecord),
    ambiguous_exports: std.array_list.Managed(RecordAmbiguousExport),
    units_with_positions: std.array_list.Managed(PlaceUnitPair),
    ~init() {
        for (*m of _.modules.items) m.~init();
        _.modules.deinit();
        _.ambiguous_exports.deinit();
        _.units_with_positions.deinit();
    }
}

fn buildRecordsOfModules(
    allocator: std.mem.Allocator,
    units: []const LinkUnit,
    input: *const RecordInput,
    synthetic_exports: []const std.array_list.Managed(MergedSyntheticExport),
    is_named_at_run_time: []const bool,
    names_left_to_run: *const NamesLeftToRun,
    writers_of_exports: *const WritersOfExports,
    strings: *StringTable,
): BuiltAllModules! {
    const module_count: u32 = @intCast(input.modules.modules.items.len);
    let built = std.array_list.Managed(BuiltRecords).init(allocator);
    defer { for (*b of built.items) b.~init(); built.deinit(); }
    let start: u32 = 0;
    while (start < module_count) {
        const end = @min(module_count, start + MODULES_IN_A_TASK);
        let local_strings = StringTable.init(allocator);
        errdefer local_strings.~init();
        let builder = RecordBuilder.init(
            allocator,
            input,
            &local_strings,
            synthetic_exports,
            is_named_at_run_time,
            names_left_to_run,
            writers_of_exports,
        );
        defer builder.~init();
        let range_res = builder.buildModules(units, start, end)?;
        errdefer range_res.~init();
        let units_pos = std.array_list.Managed(PlaceUnitPair).init(allocator);
        errdefer units_pos.deinit();
        units_pos.appendSlice(builder.units_with_positions.items)?;
        let amb = std.array_list.Managed(RecordAmbiguousExport).init(allocator);
        errdefer amb.deinit();
        amb.appendSlice(builder.ambiguous_exports.items)?;
        built.append(BuiltRecords{ first_id: range_res.first_id, modules: move range_res.records, units_with_positions: move units_pos, ambiguous_exports: move amb, strings: move local_strings, })?;
        start = end;
    }
    let program_str_ids = std.array_list.Managed(std.array_list.Managed(StringId?)).init(allocator);
    defer { for (*p of program_str_ids.items) p.deinit(); program_str_ids.deinit(); }
    program_str_ids.ensureTotalCapacity(built.items.len)?;
    for (rec of built.items) {
        let sids = std.array_list.Managed(StringId?).init(allocator);
        errdefer sids.deinit();
        sids.ensureTotalCapacity(rec.strings.len())?;
        let sid_idx: usize = 0;
        while (sid_idx < rec.strings.len()) : (sid_idx += 1) {
            const sid = StringId.new(sid_idx);
            const found = strings.findStringOf(&rec.strings, sid);
            if (f := found) {
                sids.appendAssumeCapacity(f);
            } else { sids.appendAssumeCapacity(strings.internStringOf(&rec.strings, sid)?); }
        }
        program_str_ids.appendAssumeCapacity(move sids);
    }
    const counts = &input.numbering.counts;
    let mod_ids = listIdsAsTheyAre(ModuleId, allocator, counts.modules)?;
    defer mod_ids.deinit();
    let fn_ids = listIdsAsTheyAre(FunctionId, allocator, counts.functions)?;
    defer fn_ids.deinit();
    let var_ids = listIdsAsTheyAre(VariableId, allocator, counts.variables)?;
    defer var_ids.deinit();
    let data_ids = listIdsAsTheyAre(DataId, allocator, counts.data)?;
    defer data_ids.deinit();
    let layout_ids = listIdsAsTheyAre(LayoutId, allocator, counts.layouts)?;
    defer layout_ids.deinit();
    let b_idx: usize = 0;
    while (b_idx < built.items.len) : (b_idx += 1) {
        const map = IdMap{
            strings: program_str_ids.items[b_idx].items,
            property_keys: [],
            types: [],
            type_sites: [],
            expected_results: [],
            layouts: layout_ids.items,
            variables: var_ids.items,
            modules: mod_ids.items,
            module_failures: [],
            eval_scopes: [],
            functions: fn_ids.items,
            data: data_ids.items,
        };
        for (*m of built.items[b_idx].modules.items) m.remapIds(&map);
        for (*a of built.items[b_idx].ambiguous_exports.items) a.remapIds(&map);
    }
    let record_count: usize = 0;
    let all_modules = std.array_list.Managed(ModuleRecord).init(allocator);
    errdefer { for (*m of all_modules.items) m.~init(); all_modules.deinit(); }
    let all_amb = std.array_list.Managed(RecordAmbiguousExport).init(allocator);
    errdefer all_amb.deinit();
    let all_pos = std.array_list.Managed(PlaceUnitPair).init(allocator);
    errdefer all_pos.deinit();
    for (*b of built.items) {
        if (fid := b.first_id) { std.debug.assert(fid.index() == record_count); }
        const first: u32 = @intCast(record_count);
        for (pair of b.units_with_positions.items) {
            all_pos.append(PlaceUnitPair{ place: first + pair.place, unit: pair.unit })?;
        }
        record_count += b.modules.items.len;
        for (m of b.modules.items) all_modules.append(m)?;
        b.modules.clearRetainingCapacity();
        all_amb.appendSlice(b.ambiguous_exports.items)?;
    }
    return BuiltAllModules{ modules: move all_modules, ambiguous_exports: move all_amb, units_with_positions: move all_pos, };
}

fn collectRuntimeFunctions(allocator: std.mem.Allocator, units: []const LinkUnit, input: *const RecordInput): (std.array_list.Managed(RecordRuntimeFunctionEntry))! {
    const roots = input.definitions.runtime_functions.items;
    let entries = std.array_list.Managed(RecordRuntimeFunctionEntry).init(allocator);
    errdefer entries.deinit();
    entries.ensureTotalCapacity(roots.len)?;
    for (root of roots) {
        const unit_idx = module_table.findUnit(units, ProgramModule{ File: root.file }) ?? @panic("a unit lists each runtime function");
        const unit = &units[@as(usize, unit_idx)];
        const ids = &input.numbering.tables.items[@as(usize, unit.tables)];
        const fn_id = ids.functions.items[@as(usize, root.entry.function)] ?? @panic("link dropped a runtime function");
        entries.appendAssumeCapacity(RecordRuntimeFunctionEntry{ id: root.entry.role, function: fn_id, });
    }
    let i: usize = 1;
    while (i < entries.items.len) : (i += 1) { std.debug.assert(entries.items[i - 1].id < entries.items[i].id); }
    return move entries;
}

fn collectWebAssemblyModules(allocator: std.mem.Allocator, input: *const RecordInput): (std.array_list.Managed(RecordWebAssemblyModule))! {
    const app = input.projectView(.Application);
    let out = std.array_list.Managed(RecordWebAssemblyModule).init(allocator);
    errdefer { for (*w of out.items) w.~init(); out.deinit(); }
    for (file of app.sources.webAssemblyFiles()) {
        const pf = ProgramFile{ project: .Application, file: file };
        const mod_id = input.findId(ProgramModule{ File: pf }) ?? continue;
        const raw = app.sources.webAssemblyBytes(file) ?? @panic("the payload of a WebAssembly file holds its bytes");
        let owned = std.array_list.Managed(u8).init(allocator);
        errdefer owned.deinit();
        owned.appendSlice(raw)?;
        out.append(RecordWebAssemblyModule{ module: mod_id, bytes: move owned })?;
    }
    return move out;
}

pub fn buildModuleRecords(allocator: std.mem.Allocator, units: []const LinkUnit, input: *const RecordInput, strings: *StringTable): ModuleRecords! {
    let synthetic_exports = collectSyntheticExports(allocator, input)?;
    defer { for (*list of synthetic_exports.items) list.deinit(); synthetic_exports.deinit(); }
    let is_named_at_run_time = findModulesNamedAtRunTime(allocator, input)?;
    defer is_named_at_run_time.deinit();
    let names_left_to_run = listNamesLeftToRun(allocator, input)?;
    defer names_left_to_run.deinit();
    let writers_of_exports = listWritersOfExports(allocator, input, &names_left_to_run)?;
    defer writers_of_exports.deinit();
    let all_built = buildRecordsOfModules(
        allocator,
        units,
        input,
        synthetic_exports.items,
        is_named_at_run_time.items,
        &names_left_to_run,
        &writers_of_exports,
        strings,
    )?;
    errdefer all_built.~init();
    endLoadsAtModulesThatThrow(allocator, all_built.modules.items, input)?;
    let builder = RecordBuilder.init(
        allocator,
        input,
        strings,
        synthetic_exports.items,
        is_named_at_run_time.items,
        &names_left_to_run,
        &writers_of_exports,
    );
    defer builder.~init();
    let module_failures = builder.buildFailures()?;
    errdefer module_failures.deinit();
    let entries = std.array_list.Managed(EntryRecord).init(allocator);
    errdefer { for (*e of entries.items) e.~init(); entries.deinit(); }
    let runtime_functions = collectRuntimeFunctions(allocator, units, input)?;
    errdefer runtime_functions.deinit();
    let wasm_modules = collectWebAssemblyModules(allocator, input)?;
    errdefer { for (*w of wasm_modules.items) w.~init(); wasm_modules.deinit(); }
    return ModuleRecords{
        modules: move all_built.modules,
        units_with_positions: move all_built.units_with_positions,
        module_failures: move module_failures,
        ambiguous_exports: move all_built.ambiguous_exports,
        entries: move entries,
        runtime_functions: move runtime_functions,
        web_assembly_modules: move wasm_modules,
    };
}
