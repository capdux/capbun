// Source: bun-v1.5.0 src/aot/modules/mod.rs | Eco: decouple

import builtins_id from "../builtins/id.cp";
import builtins_table from "../builtins/table.cp";
import load_proj from "../load/project.cp";
import load_sources from "../load/sources.cp";

import bindings_mod from "./bindings.cp";
import classes_mixins_mod from "./classes_passed_to_mixins.cp";
import deferred_mod from "./deferred_exports.cp";
import failures_mod from "./failures.cp";
import graph_mod from "./graph.cp";
import instances_mod from "./instances.cp";
import interop_mod from "./interop.cp";
import known_members_mod from "./known_members.cp";
import reexport_mod from "./reexport_paths.cp";
import requests_mod from "./requests.cp";
import side_effects_mod from "./side_effects.cp";
import unlinked_mod from "./unlinked_files.cp";
import written_desc_mod from "./written_descriptor.cp";

pub const BuiltinId = builtins_id.BuiltinId;
pub const Platforms = builtins_id.Platforms;
pub const RuntimeModule = builtins_id.RuntimeModule;
pub const FileId = load_proj.FileId;
pub const EntryPointKind = load_sources.EntryPointKind;
pub const SourceKind = load_sources.SourceKind;
pub const Sources = load_sources.Sources;

pub const Atom = bindings_mod.Atom;
pub const SymbolId = bindings_mod.SymbolId;
pub const ExprId = bindings_mod.ExprId;
pub const StmtId = u32;
pub const FnId = u32;
pub const Sym = bindings_mod.Sym;
pub const AccessedModule = bindings_mod.AccessedModule;
pub const AnswerMember = bindings_mod.AnswerMember;
pub const CopiedExports = bindings_mod.CopiedExports;
pub const ExportBinding = bindings_mod.ExportBinding;
pub const ExportLookup = bindings_mod.ExportLookup;
pub const ExportOrigin = bindings_mod.ExportOrigin;
pub const ExportStatement = bindings_mod.ExportStatement;
pub const ExportUse = bindings_mod.ExportUse;
pub const Holder = bindings_mod.Holder;
pub const ImportBinding = bindings_mod.ImportBinding;
pub const ModuleExport = bindings_mod.ModuleExport;
pub const ModuleRequest = bindings_mod.ModuleRequest;
pub const NO_STAR_PLACE = bindings_mod.NO_STAR_PLACE;
pub const RequestForm = bindings_mod.RequestForm;
pub const RequiredName = bindings_mod.RequiredName;
pub const ShownNames = bindings_mod.ShownNames;
pub const SpelledModule = bindings_mod.SpelledModule;
pub const StarExport = bindings_mod.StarExport;
pub const SyntheticExport = bindings_mod.SyntheticExport;
pub const SyntheticExportId = bindings_mod.SyntheticExportId;
pub const View = bindings_mod.View;

pub const DeferredExports = deferred_mod.DeferredExports;
pub const FailureEffect = failures_mod.FailureEffect;
pub const FailureOrder = failures_mod.FailureOrder;
pub const ImportSiteKind = failures_mod.ImportSiteKind;
pub const ModuleFailure = failures_mod.ModuleFailure;
pub const ModuleFailureId = failures_mod.ModuleFailureId;
pub const ModuleFailureKind = failures_mod.ModuleFailureKind;
pub const ModuleRef = failures_mod.ModuleRef;
pub const NumberedFailures = failures_mod.NumberedFailures;
pub const PendingFailure = failures_mod.PendingFailure;
pub const PendingFileFailures = failures_mod.PendingFileFailures;

pub const FileRow = graph_mod.FileRow;
pub const ModuleGraph = graph_mod.ModuleGraph;
pub const NamesByStar = graph_mod.NamesByStar;
pub const SiteKey = graph_mod.SiteKey;
pub const StoredSite = graph_mod.StoredSite;
pub const StarNamesLeftOut = graph_mod.StarNamesLeftOut;
pub const InnerModuleId = graph_mod.InnerModuleId;
pub const LoadFailureEntry = graph_mod.LoadFailureEntry;
pub const ByteSliceOwned = graph_mod.ByteSliceOwned;

pub const InstanceLayout = instances_mod.InstanceLayout;
pub const ImportPhase = interop_mod.ImportPhase;
pub const Interop = interop_mod.Interop;
pub const ModuleKind = interop_mod.ModuleKind;
pub const RequireResult = interop_mod.RequireResult;
pub const KnownMemberValues = known_members_mod.KnownMemberValues;
pub const KnownObjects = known_members_mod.KnownObjects;
pub const Validity = known_members_mod.Validity;
pub const PathStep = reexport_mod.PathStep;
pub const ReexportPath = reexport_mod.ReexportPath;
pub const ImportSite = requests_mod.ImportSite;
pub const ImportSpecifier = requests_mod.ImportSpecifier;
pub const ScannedSite = requests_mod.ScannedSite;
pub const Scans = requests_mod.Scans;
pub const Spelling = requests_mod.Spelling;
pub const InnerModuleRequests = requests_mod.InnerModuleRequests;

pub const KNOWN_PROTO: u32 = 3;

pub struct BuiltinAddedName {
    holder: BuiltinId,
    name: Atom,
}

pub struct EntryPointRecord {
    file: FileId,
    kind: EntryPointKind,
}

pub struct FileStmtPair {
    file: FileId,
    stmt: StmtId,
}

pub struct ModuleNamePair {
    module: ModuleRef,
    name: Atom,
}

pub struct FileAtomPair {
    file: FileId,
    name: Atom,
}

pub struct SpyInfo {
    names: std.array_list.Managed(Atom),
    is_any_name: bool,

    static fn init(allocator: std.mem.Allocator): SpyInfo {
        return SpyInfo{
            names: std.array_list.Managed(Atom).init(allocator),
            is_any_name: false,
        };
    }

    ~init() {
        _.names.deinit();
    }
}

pub struct CalledMemberInfo {
    accessed: ModuleRef,
    owner: ModuleRef,
    name: Atom,
}

pub struct CopiedCallInfo {
    holder: SymbolId,
    module: ModuleRef,
    name: Atom,
}

pub struct FileImportsDraft {
    imported_namespaces: std.array_list.Managed(ModuleRef),
    namespaces_handed_out: std.array_list.Managed(ModuleRef),
    namespaces_spied_on_whole: std.array_list.Managed(ModuleRef),
    replaced_variables: std.array_list.Managed(Sym),
    replaced_names: std.array_list.Managed(ModuleNamePair),
    mocked_modules: std.array_list.Managed(ModuleRef),
    library_modules_answered_for: std.array_list.Managed(RuntimeModule),
    exports_values: std.array_list.Managed(ModuleRef),
    called_members: std.array_list.Managed(CalledMemberInfo),
    copies_called_through: std.array_list.Managed(CopiedCallInfo),
    called_namespace_members: std.array_list.Managed(ModuleNamePair),
    spies_on_unknown_objects: SpyInfo,
    mocks_any_module: bool,
    holders: std.array_list.Managed(Holder),
    failures: std.array_list.Managed(PendingFailure),
    fails_where_it_is_linked: bool,

    static fn init(allocator: std.mem.Allocator): FileImportsDraft {
        return FileImportsDraft{
            imported_namespaces: std.array_list.Managed(ModuleRef).init(allocator),
            namespaces_handed_out: std.array_list.Managed(ModuleRef).init(allocator),
            namespaces_spied_on_whole: std.array_list.Managed(ModuleRef).init(allocator),
            replaced_variables: std.array_list.Managed(Sym).init(allocator),
            replaced_names: std.array_list.Managed(ModuleNamePair).init(allocator),
            mocked_modules: std.array_list.Managed(ModuleRef).init(allocator),
            library_modules_answered_for: std.array_list.Managed(RuntimeModule).init(allocator),
            exports_values: std.array_list.Managed(ModuleRef).init(allocator),
            called_members: std.array_list.Managed(CalledMemberInfo).init(allocator),
            copies_called_through: std.array_list.Managed(CopiedCallInfo).init(allocator),
            called_namespace_members: std.array_list.Managed(ModuleNamePair).init(allocator),
            spies_on_unknown_objects: SpyInfo.init(allocator),
            mocks_any_module: false,
            holders: std.array_list.Managed(Holder).init(allocator),
            failures: std.array_list.Managed(PendingFailure).init(allocator),
            fails_where_it_is_linked: false,
        };
    }

    ~init() {
        _.imported_namespaces.deinit();
        _.namespaces_handed_out.deinit();
        _.namespaces_spied_on_whole.deinit();
        _.replaced_variables.deinit();
        _.replaced_names.deinit();
        _.mocked_modules.deinit();
        _.library_modules_answered_for.deinit();
        _.exports_values.deinit();
        _.called_members.deinit();
        _.copies_called_through.deinit();
        _.called_namespace_members.deinit();
        _.spies_on_unknown_objects.~init();
        _.holders.deinit();
        _.failures.deinit();
    }
}

pub union(enum) ResolutionKind {
    Variable: Sym,
    Synthetic: ModuleNamePair,
    RuntimeMember: struct { module: RuntimeModule, name: Atom },
    LiveName: ModuleNamePair,
    DynamicStar: FileAtomPair,
    Namespace: ModuleRef,
    Unloadable: void,
    NotFound: void,
    Ambiguous: void,
}

pub struct NamedResolution {
    name: Atom,
    resolution: ResolutionKind,
}

pub struct UnloadableModule {
    file: FileId,
    importer: FileId,
    order: FailureOrder,
}

pub struct FileDraft {
    file: FileId,
    requests: std.array_list.Managed(ModuleRequest),
    has_imports: bool,
    import_idx: usize,

    ~init() {
        _.requests.deinit();
    }
}

pub struct InnerStmtEntry {
    file: FileId,
    stmt: StmtId,
}

pub struct EvictedState {
    is_every_module: bool,
    is_any_module_taken_out: bool,
    is_table_reached: bool,
    modules: std.array_list.Managed(ModuleRef),
    left_modules: std.array_list.Managed(ModuleRef),

    static fn init(allocator: std.mem.Allocator): EvictedState {
        return EvictedState{
            is_every_module: false,
            is_any_module_taken_out: false,
            is_table_reached: false,
            modules: std.array_list.Managed(ModuleRef).init(allocator),
            left_modules: std.array_list.Managed(ModuleRef).init(allocator),
        };
    }

    ~init() {
        _.modules.deinit();
        _.left_modules.deinit();
    }

    fn contains(module: ModuleRef): bool {
        return containsModRef(_.modules.items, module);
    }

    fn leaves(module: ModuleRef): bool {
        return containsModRef(_.left_modules.items, module);
    }
}

pub struct ModuleSetSummary {
    compiled_files: std.array_list.Managed(FileId),
    record_files: std.array_list.Managed(FileId),
    other_modules: std.array_list.Managed(ModuleRef),
    external_kinds: std.array_list.Managed(graph_mod.ExternalKindEntry),
    left_to_loader: std.array_list.Managed(FileId),
    reloadable_commonjs_files: std.array_list.Managed(FileId),
    folders_of_databases: std.array_list.Managed(FileId),
    forms_require_checks_first: std.array_list.Managed(graph_mod.FilePairEntry),
    inner_statements: std.array_list.Managed(InnerStmtEntry),
    runs_code_out_of_sight: bool,
    has_sibling_forms: bool,

    static fn init(allocator: std.mem.Allocator): ModuleSetSummary {
        return ModuleSetSummary{
            compiled_files: std.array_list.Managed(FileId).init(allocator),
            record_files: std.array_list.Managed(FileId).init(allocator),
            other_modules: std.array_list.Managed(ModuleRef).init(allocator),
            external_kinds: std.array_list.Managed(graph_mod.ExternalKindEntry).init(allocator),
            left_to_loader: std.array_list.Managed(FileId).init(allocator),
            reloadable_commonjs_files: std.array_list.Managed(FileId).init(allocator),
            folders_of_databases: std.array_list.Managed(FileId).init(allocator),
            forms_require_checks_first: std.array_list.Managed(graph_mod.FilePairEntry).init(allocator),
            inner_statements: std.array_list.Managed(InnerStmtEntry).init(allocator),
            runs_code_out_of_sight: false,
            has_sibling_forms: false,
        };
    }

    ~init() {
        _.compiled_files.deinit();
        _.record_files.deinit();
        _.other_modules.deinit();
        _.external_kinds.deinit();
        _.left_to_loader.deinit();
        _.reloadable_commonjs_files.deinit();
        _.folders_of_databases.deinit();
        _.forms_require_checks_first.deinit();
        _.inner_statements.deinit();
    }
}

pub struct BindHostView {
    ctx: *!?,
    atom_bytes_fn: *const fn (*!?, Atom): []const u8,
    builtin_name_id_fn: *const fn (*!?, Atom): u32?,
    file_name_fn: *const fn (*!?, FileId): []const u8,
    source_kind_fn: *const fn (*!?, FileId): SourceKind,
    file_interop_fn: *const fn (*!?, FileId): Interop,
    file_sites_fn: *const fn (*!?, FileId): []const ImportSite,
    table_file_fn: *const fn (*!?, ModuleRef): FileId?,
    module_behind_fn: *const fn (*!?, ModuleRef): ModuleRef,
    module_interop_fn: *const fn (*!?, ModuleRef): Interop,
    table_names_fn: *const fn (*!?, FileId): []const NamedResolution,
    table_has_dynamic_names_fn: *const fn (*!?, ModuleRef): bool,
    table_resolve_in_fn: *const fn (*!?, ModuleRef, Atom): ResolutionKind,
    table_names_behind_fn: *const fn (*!?, std.mem.Allocator, FileId, Atom): (std.array_list.Managed(FileAtomPair))!std.mem.Allocator.Error,
    table_find_stmt_or_result_fn: *const fn (*!?, FileId, Atom): ResolutionKind?,
    table_failures_of_fn: *const fn (*!?, FileId): []const PendingFailure,
    table_leaves_out_names_fn: *const fn (*!?, FileId): bool,
    is_replaced_in_text_fn: *const fn (*!?, []const u8): bool,
    has_sibling_forms_of_fn: *const fn (*!?, FileId): bool,
    cjs_ignores_this_fn: *const fn (*!?, ModuleRef, Atom): bool,
    cjs_look_at_fn: *const fn (*!?, ModuleRef): void,
    cjs_call_through_ns_fn: *const fn (*!?, ModuleRef, Atom): void,
    file_body_stmts_fn: *const fn (*!?, FileId): []const StmtId,
    has_live_tla_fn: *const fn (*!?, FileId): bool,
    is_side_effect_free_fn: *const fn (*!?, FileId): bool,

    fn atomBytes(atom: Atom): []const u8 {
        return _.atom_bytes_fn(_.ctx, atom);
    }
}

pub struct BindInput {
    host: BindHostView,
    file_count: usize,
    compiled_files: []const FileId,
    entry_points: []const EntryPointRecord,
    platform: Platforms,
    replaced_builtins: []const u32,
    names_added_to_builtins: []const BuiltinAddedName,
    runs_in_place: bool,
    ignores_declared_side_effects: bool,
    mocks_any_module: bool,
    mocked_library_modules: []const RuntimeModule,
    hands_on_any_module: bool,
    any_module_loads_again: bool,
    runs_tests: bool,
    runner_starts_entry_points: bool,
    written_entry_point_count: usize,
    entry_points_run_again: bool,
    typescript_drops_absent_exports: bool,
    runs_in_several_realms: bool,
    files_are_named_out_of_sight: bool,
    helpers_of_tests_name_files: bool,
    spies_under_any_name: bool,
    names_spied: []const Atom,
    has_modules_replaced_in_text: bool,

    fn isPlainName(name: Atom): bool {
        const bytes = _.host.atomBytes(name);
        const is_index = bytes.len > 0 && bytes[0] >= '0' && bytes[0] <= '9';
        return !is_index && !_.everyObjectHas(name);
    }

    fn everyObjectHas(name: Atom): bool {
        const bytes = _.host.atomBytes(name);
        let is_member = false;
        if (listed := _.host.builtin_name_id_fn(_.host.ctx, name)) {
            if (bn := builtins_table.findName(bytes)) {
                is_member = builtins_table.ownMember(.ObjectPrototype, bn) != null;
            }
            * = listed;
        }
        let is_added = false;
        let lo: usize = 0;
        let hi: usize = _.names_added_to_builtins.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const cur = _.names_added_to_builtins[mid];
            const h_ord = std.math.order(@intFromEnum(cur.holder), @intFromEnum(BuiltinId.ObjectPrototype));
            const ord = if (h_ord != .eq) h_ord else std.mem.order(u8, _.host.atomBytes(cur.name), bytes);
            if (ord == .eq) {
                is_added = true;
                break;
            }
            if (ord == .lt) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        return is_member || is_added || name == KNOWN_PROTO;
    }
}

pub struct BoundModules {
    graph: ModuleGraph,

    ~init() {
        _.graph.~init();
    }
}

pub enum StatementsLeft: u8 {
    StatementCheckers = 0,
    All = 1,
}

pub struct ScannedModules {
    scans: Scans,
    unloadable: std.array_list.Managed(UnloadableModule),
    evicted: EvictedState,
    modules: ModuleSetSummary,
    run_again: std.array_list.Managed(ModuleRef),
    reloadable_es_modules: std.array_list.Managed(ModuleRef),
    is_reloadable: std.array_list.Managed(bool),
    absent_modules: std.array_list.Managed(ModuleRef),
    test_files_that_ask_loader: std.array_list.Managed(FileId),
    binds_skippable_statements: bool,

    ~init() {
        _.scans.~init();
        _.unloadable.deinit();
        _.evicted.~init();
        _.modules.~init();
        _.run_again.deinit();
        _.reloadable_es_modules.deinit();
        _.is_reloadable.deinit();
        _.absent_modules.deinit();
        _.test_files_that_ask_loader.deinit();
    }
}

pub fn compareCodeUnits(a: []const u8, b: []const u8): std.math.Order {
    return std.mem.order(u8, a, b);
}

pub fn rankOfModule(module: ModuleRef): u8 {
    return switch (module) {
        .File => 0,
        .Inner => 1,
        .Facade => 2,
        .Check => 3,
        .Runtime => 4,
        .External => 5,
    };
}

pub fn compareModules(a: ModuleRef, b: ModuleRef, host: BindHostView): std.math.Order {
    const ra = rankOfModule(a);
    const rb = rankOfModule(b);
    if (ra != rb) return std.math.order(ra, rb);
    return switch (a) {
        .File fa => switch (b) { .File fb => std.math.order(fa.raw, fb.raw), else => .eq },
        .Facade fa => switch (b) { .Facade fb => std.math.order(fa.raw, fb.raw), else => .eq },
        .Check fa => switch (b) { .Check fb => std.math.order(fa.raw, fb.raw), else => .eq },
        .Inner ia => switch (b) {
            .Inner ib => {
                const fo = std.math.order(ia.file.raw, ib.file.raw);
                return if (fo != .eq) fo else std.math.order(ia.callback, ib.callback);
            },
            else => .eq,
        },
        .Runtime rta => switch (b) { .Runtime rtb => std.math.order(@intFromEnum(rta), @intFromEnum(rtb)), else => .eq },
        .External ea => switch (b) {
            .External eb => {
                const imp_o = std.math.order(ea.importer.raw, eb.importer.raw);
                if (imp_o != .eq) return imp_o;
                const sp_o = std.mem.order(u8, host.atomBytes(ea.specifier), host.atomBytes(eb.specifier));
                if (sp_o != .eq) return sp_o;
                const ta: u16 = if (t := ea.type_attribute) @as(u16, t) + 1 else 0;
                const tb: u16 = if (t := eb.type_attribute) @as(u16, t) + 1 else 0;
                return std.math.order(ta, tb);
            },
            else => .eq,
        },
    };
}

pub fn findLibraryFiles(allocator: std.mem.Allocator, input: *const BindInput): (std.array_list.Managed(bool))! {
    let is_library = std.array_list.Managed(bool).init(allocator);
    errdefer is_library.deinit();
    is_library.resize(input.file_count)?;
    for (*slot of is_library.items) slot.* = false;
    for (ep of input.entry_points) {
        const idx = @as(usize, ep.file.raw);
        if (idx < is_library.items.len && ep.kind == .Library) {
            is_library.items[idx] = true;
        }
    }
    return move is_library;
}

pub fn findModulesBehindStars(
    allocator: std.mem.Allocator,
    input: *const BindInput,
    scans: *const Scans,
    file: FileId,
): (std.array_list.Managed(ModuleRef))! {
    let found = std.array_list.Managed(ModuleRef).init(allocator);
    errdefer found.deinit();
    let seen = std.AutoHashMap(u32, void).init(allocator);
    defer seen.deinit();
    let pending = std.array_list.Managed(FileId).init(allocator);
    defer pending.deinit();
    pending.append(file)?;

    while (pending.items.len > 0) {
        const cur = pending.items[pending.items.len - 1];
        pending.items.len -= 1;
        if (seen.contains(cur.raw)) continue;
        seen.put(cur.raw, {})?;

        const scan = scans.find(cur) ?? continue;
        const sites = input.host.file_sites_fn(input.host.ctx, cur);
        let i: usize = 0;
        while (i < sites.len && i < scan.sites.items.len) : (i += 1) {
            const is_star = switch (sites[i].kind) {
                .ExportStar => true,
                else => false,
            };
            if (!is_star) continue;
            const target = switch (scan.sites.items[i]) {
                .Module m => m,
                else => continue,
            };
            if (passed_on := input.host.table_file_fn(input.host.ctx, target)) {
                pending.append(passed_on)?;
            } else {
                found.append(target)?;
            }
        }
    }
    return move found;
}

pub fn findFilesThatReachMocks(
    allocator: std.mem.Allocator,
    drafts: []const FileDraft,
    inner_requests: []const InnerModuleRequests,
    named_by_mocks: []const ModuleRef,
): (std.AutoHashMap(u32, void))! {
    let reaching = std.AutoHashMap(u32, void).init(allocator);
    errdefer reaching.deinit();
    let pending = std.array_list.Managed(FileId).init(allocator);
    defer pending.deinit();

    for (m of named_by_mocks) {
        switch (m) {
            .File f => {
                if (!reaching.contains(f.raw)) {
                    reaching.put(f.raw, {})?;
                    pending.append(f)?;
                }
            },
            .Facade f => {
                if (!reaching.contains(f.raw)) {
                    reaching.put(f.raw, {})?;
                    pending.append(f)?;
                }
            },
            else => {},
        }
    }
    if (reaching.count() > 0) {
        let requested_by = std.AutoHashMap(u32, std.array_list.Managed(FileId)).init(allocator);
        defer {
            let it = requested_by.valueIterator();
            while (list := it.next()) list.deinit();
            requested_by.deinit();
        }

        for (draft of drafts) {
            for (req of draft.requests.items) {
                const target = fileOfTarget(req.target) ?? continue;
                addRequester(allocator, &requested_by, target, draft.file)?;
            }
        }
        for (im of inner_requests) {
            const src_file = switch (im.module) {
                .Inner inner => inner.file,
                else => continue,
            };
            for (req of im.requests.items) {
                const target = fileOfTarget(req.target) ?? continue;
                addRequester(allocator, &requested_by, target, src_file)?;
            }
        }

        while (pending.items.len > 0) {
            const cur = pending.items[pending.items.len - 1];
            pending.items.len -= 1;
            if (list := requested_by.getPtr(cur.raw)) {
                for (src_f of list.items) {
                    if (!reaching.contains(src_f.raw)) {
                        reaching.put(src_f.raw, {})?;
                        pending.append(src_f)?;
                    }
                }
            }
        }
    }
    return move reaching;
}

fn fileOfTarget(target: ModuleRef): FileId? {
    return switch (target) {
        .File f => f,
        .Facade f => f,
        .Check f => f,
        .Inner inner => inner.file,
        else => null,
    };
}

fn addRequester(
    allocator: std.mem.Allocator,
    map: *std.AutoHashMap(u32, std.array_list.Managed(FileId)),
    target: FileId,
    src_file: FileId,
)! {
    if (existing := map.getPtr(target.raw)) {
        existing.append(src_file)?;
    } else {
        let list = std.array_list.Managed(FileId).init(allocator);
        errdefer list.deinit();
        list.append(src_file)?;
        map.put(target.raw, move list)?;
    }
}

pub fn findStatementsOfInnerModules(
    allocator: std.mem.Allocator,
    modules: *const ModuleSetSummary,
): (std.array_list.Managed(FileStmtPair))! {
    let stmts = std.array_list.Managed(FileStmtPair).init(allocator);
    errdefer stmts.deinit();
    for (entry of modules.inner_statements.items) {
        stmts.append(FileStmtPair{ file: entry.file, stmt: entry.stmt })?;
    }
    const empty_ctx: void = undefined;
    std.mem.sort(FileStmtPair, stmts.items, empty_ctx, lessThanFileStmt);
    dedupFileStmts(&stmts);
    return move stmts;
}

pub fn collectPendingFailures(
    allocator: std.mem.Allocator,
    host: BindHostView,
    scans: *const Scans,
    compiled_files: []const FileId,
    imports: []const FileImportsDraft,
): (std.array_list.Managed(PendingFileFailures))! {
    std.debug.assert(compiled_files.len == imports.len);
    let out = std.array_list.Managed(PendingFileFailures).init(allocator);
    errdefer {
        for (*item of out.items) item.list.deinit();
        out.deinit();
    }

    let i: usize = 0;
    while (i < compiled_files.len) : (i += 1) {
        const file = compiled_files[i];
        let list = std.array_list.Managed(PendingFailure).init(allocator);
        errdefer list.deinit();
        list.appendSlice(scans.of(file).failures.items)?;
        list.appendSlice(host.table_failures_of_fn(host.ctx, file))?;
        list.appendSlice(imports[i].failures.items)?;

        if (imports[i].fails_where_it_is_linked) {
            let w: usize = 0;
            for (pf of list.items) {
                if (pf.failure.exporter() == null || pf.failure.effect() != .StopsBuild) {
                    list.items[w] = pf;
                    w += 1;
                }
            }
            list.items.len = w;
        }
        out.append(PendingFileFailures{ importer: file, list: move list })?;
    }
    return move out;
}

pub struct MockReplacementSummary {
    replaced_variables: std.array_list.Managed(Sym),
    replaced_names: std.array_list.Managed(ModuleNamePair),
    mocked_modules: std.array_list.Managed(ModuleRef),
    named_by_mocks: std.array_list.Managed(ModuleRef),
    mocked_library_modules: std.array_list.Managed(RuntimeModule),
    mocks_any_module: bool,
    spy_may_reach_any_module: bool,

    ~init() {
        _.replaced_variables.deinit();
        _.replaced_names.deinit();
        _.mocked_modules.deinit();
        _.named_by_mocks.deinit();
        _.mocked_library_modules.deinit();
    }
}

pub fn computeMockReplacements(
    allocator: std.mem.Allocator,
    input: *const BindInput,
    scans: *const Scans,
    modules: *const ModuleSetSummary,
    imports: []FileImportsDraft,
): MockReplacementSummary! {
    for (*file_imp of imports) {
        for (*m of file_imp.imported_namespaces.items) {
            m.* = input.host.module_behind_fn(input.host.ctx, m.*);
        }
        for (*m of file_imp.namespaces_handed_out.items) {
            m.* = input.host.module_behind_fn(input.host.ctx, m.*);
        }
        for (*m of file_imp.namespaces_spied_on_whole.items) {
            m.* = input.host.module_behind_fn(input.host.ctx, m.*);
        }
    }

    let replaced_variables = std.array_list.Managed(Sym).init(allocator);
    errdefer replaced_variables.deinit();
    let replaced_names = std.array_list.Managed(ModuleNamePair).init(allocator);
    errdefer replaced_names.deinit();
    let replaced_resolutions = std.array_list.Managed(ResolutionKind).init(allocator);
    defer replaced_resolutions.deinit();
    let mocked_modules = std.array_list.Managed(ModuleRef).init(allocator);
    errdefer mocked_modules.deinit();

    for (file_imp of imports) {
        replaced_variables.appendSlice(file_imp.replaced_variables.items)?;
        replaced_names.appendSlice(file_imp.replaced_names.items)?;
        for (m of file_imp.mocked_modules.items) {
            appendUniqueModRef(&mocked_modules, m)?;
        }
    }

    if (input.has_modules_replaced_in_text) {
        for (file of modules.compiled_files.items) {
            const path = input.host.file_name_fn(input.host.ctx, file);
            if (input.host.is_replaced_in_text_fn(input.host.ctx, path)) {
                appendUniqueModRef(&mocked_modules, ModuleRef{ .File = file })?;
            }
        }
    }
    for (file of modules.reloadable_commonjs_files.items) {
        appendUniqueModRef(&mocked_modules, ModuleRef{ .File = file })?;
    }

    let named_by_mocks = std.array_list.Managed(ModuleRef).init(allocator);
    errdefer named_by_mocks.deinit();
    named_by_mocks.appendSlice(mocked_modules.items)?;

    let mocked_es_lib = std.array_list.Managed(RuntimeModule).init(allocator);
    defer mocked_es_lib.deinit();
    for (m of named_by_mocks.items) {
        switch (m) {
            .Runtime rm => {
                if (builtins_table.isEsModule(rm)) mocked_es_lib.append(rm)?;
            },
            else => {},
        }
    }
    for (rm of input.mocked_library_modules) {
        if (builtins_table.isEsModule(rm)) mocked_es_lib.append(rm)?;
    }
    if (mocked_es_lib.items.len > 0) {
        for (file of modules.compiled_files.items) {
            const sk = input.host.source_kind_fn(input.host.ctx, file);
            switch (sk) {
                .RuntimeModule rm => {
                    if (containsRuntimeMod(mocked_es_lib.items, rm)) {
                        appendUniqueModRef(&mocked_modules, ModuleRef{ .File = file })?;
                    }
                },
                else => {},
            }
        }
    }

    let mocked_files_with_stars = std.array_list.Managed(FileId).init(allocator);
    defer mocked_files_with_stars.deinit();
    for (m of mocked_modules.items) {
        if (tf := input.host.table_file_fn(input.host.ctx, m)) {
            if (input.host.table_has_dynamic_names_fn(input.host.ctx, m)) {
                mocked_files_with_stars.append(tf)?;
            }
        }
    }
    for (file of mocked_files_with_stars.items) {
        let behind = findModulesBehindStars(allocator, input, scans, file)?;
        defer behind.deinit();
        for (bm of behind.items) appendUniqueModRef(&mocked_modules, bm)?;
    }

    if (input.runs_tests) {
        for (file of modules.compiled_files.items) {
            if (scans.of(file).failures.items.len == 0) continue;
            for (nr of input.host.table_names_fn(input.host.ctx, file)) {
                replaced_resolutions.append(nr.resolution)?;
            }
        }
    }

    let spy_may_reach_any_module = false;
    let names_spied_on = std.AutoHashMap(Atom, void).init(allocator);
    defer names_spied_on.deinit();
    let is_any_name_spied = input.spies_under_any_name;
    for (n of input.names_spied) names_spied_on.put(n, {})?;
    for (fi of imports) {
        if (fi.spies_on_unknown_objects.is_any_name) is_any_name_spied = true;
        for (n of fi.spies_on_unknown_objects.names.items) names_spied_on.put(n, {})?;
    }

    if (input.runs_tests && (is_any_name_spied || names_spied_on.count() > 0)) {
        let handed_out = std.array_list.Managed(ModuleRef).init(allocator);
        defer handed_out.deinit();
        for (fi of imports) {
            for (m of fi.namespaces_handed_out.items) appendUniqueModRef(&handed_out, m)?;
        }
        for (file of modules.compiled_files.items) {
            for (nr of input.host.table_names_fn(input.host.ctx, file)) {
                switch (nr.resolution) {
                    .Namespace ns => appendUniqueModRef(&handed_out, ns)?,
                    else => {},
                }
            }
        }
        if (input.hands_on_any_module) {
            spy_may_reach_any_module = true;
            for (file of modules.compiled_files.items) {
                appendUniqueModRef(&handed_out, ModuleRef{ .File = file })?;
            }
        }
        for (mod of handed_out.items) {
            const tf = input.host.table_file_fn(input.host.ctx, mod);
            if (tf == null) {
                appendUniqueModRef(&mocked_modules, mod)?;
                continue;
            }
            const file = tf.?;
            const is_src = input.host.module_interop_fn(input.host.ctx, mod).kind == .SourceText;
            for (nr of input.host.table_names_fn(input.host.ctx, file)) {
                if (is_any_name_spied || !is_src || names_spied_on.contains(nr.name)) {
                    replaced_resolutions.append(nr.resolution)?;
                }
            }
            if (!input.host.table_has_dynamic_names_fn(input.host.ctx, mod)) continue;
            let behind = findModulesBehindStars(allocator, input, scans, file)?;
            defer behind.deinit();
            for (bm of behind.items) {
                if (is_any_name_spied) {
                    appendUniqueModRef(&mocked_modules, bm)?;
                    continue;
                }
                let it = names_spied_on.keyIterator();
                while (kptr := it.next()) {
                    const res = input.host.table_resolve_in_fn(input.host.ctx, bm, kptr.*);
                    replaced_resolutions.append(res)?;
                }
            }
        }
        for (file of modules.compiled_files.items) {
            if (scans.of(file).interop.kind == .Data) {
                for (nr of input.host.table_names_fn(input.host.ctx, file)) {
                    replaced_resolutions.append(nr.resolution)?;
                }
            }
        }
    }

    for (fi of imports) {
        for (mod of fi.namespaces_spied_on_whole.items) {
            if (tf := input.host.table_file_fn(input.host.ctx, mod)) {
                if (!input.host.table_has_dynamic_names_fn(input.host.ctx, mod)) {
                    for (nr of input.host.table_names_fn(input.host.ctx, tf)) {
                        replaced_resolutions.append(nr.resolution)?;
                    }
                } else {
                    appendUniqueModRef(&mocked_modules, mod)?;
                    let behind = findModulesBehindStars(allocator, input, scans, tf)?;
                    defer behind.deinit();
                    for (bm of behind.items) appendUniqueModRef(&mocked_modules, bm)?;
                }
            } else {
                appendUniqueModRef(&mocked_modules, mod)?;
            }
        }
    }

    if (modules.has_sibling_forms) {
        for (file of modules.compiled_files.items) {
            if (scans.of(file).interop.kind == .Data && input.host.has_sibling_forms_of_fn(input.host.ctx, file)) {
                for (nr of input.host.table_names_fn(input.host.ctx, file)) {
                    replaced_resolutions.append(nr.resolution)?;
                }
            }
        }
    }

    let mocks_any_module = input.mocks_any_module;
    for (fi of imports) {
        if (fi.mocks_any_module) mocks_any_module = true;
    }
    if (mocks_any_module) {
        for (file of modules.compiled_files.items) {
            appendUniqueModRef(&mocked_modules, ModuleRef{ .File = file })?;
        }
    }
    for (mod of mocked_modules.items) {
        if (tf := input.host.table_file_fn(input.host.ctx, mod)) {
            for (nr of input.host.table_names_fn(input.host.ctx, tf)) {
                replaced_resolutions.append(nr.resolution)?;
            }
        }
    }

    let names_found_in_run = std.AutoHashMap(u64, void).init(allocator);
    defer names_found_in_run.deinit();
    let searched_files = std.AutoHashMap(u32, void).init(allocator);
    defer searched_files.deinit();

    while (replaced_resolutions.items.len > 0) {
        const res = replaced_resolutions.items[replaced_resolutions.items.len - 1];
        replaced_resolutions.items.len -= 1;
        switch (res) {
            .Variable v => replaced_variables.append(v)?,
            .Synthetic s => replaced_names.append(s)?,
            .RuntimeMember rm => replaced_names.append(ModuleNamePair{ module: ModuleRef{ .Runtime = rm.module }, name: rm.name })?,
            .LiveName ln => {
                switch (ln.module) {
                    .File f => {
                        expandLiveName(allocator, input, scans, f, ln.name, &names_found_in_run, &searched_files, &replaced_resolutions, &mocked_modules)?;
                    },
                    else => {},
                }
            },
            .DynamicStar ds => {
                expandLiveName(allocator, input, scans, ds.file, ds.name, &names_found_in_run, &searched_files, &replaced_resolutions, &mocked_modules)?;
            },
            else => {},
        }
    }

    let mocked_library_modules = std.array_list.Managed(RuntimeModule).init(allocator);
    errdefer mocked_library_modules.deinit();
    for (m of mocked_modules.items) {
        switch (m) {
            .Runtime rm => mocked_library_modules.append(rm)?,
            else => {},
        }
    }
    const empty_ctx: void = undefined;
    std.mem.sort(RuntimeModule, mocked_library_modules.items, empty_ctx, lessThanRuntimeMod);
    dedupRuntimeMods(&mocked_library_modules);

    for (fi of imports) {
        for (rm of fi.library_modules_answered_for.items) {
            appendUniqueModRef(&mocked_modules, ModuleRef{ .Runtime = rm })?;
        }
    }

    return MockReplacementSummary{
        replaced_variables: move replaced_variables,
        replaced_names: move replaced_names,
        mocked_modules: move mocked_modules,
        named_by_mocks: move named_by_mocks,
        mocked_library_modules: move mocked_library_modules,
        mocks_any_module: mocks_any_module,
        spy_may_reach_any_module: spy_may_reach_any_module,
    };
}

fn expandLiveName(
    allocator: std.mem.Allocator,
    input: *const BindInput,
    scans: *const Scans,
    file: FileId,
    name: Atom,
    names_found_in_run: *std.AutoHashMap(u64, void),
    searched_files: *std.AutoHashMap(u32, void),
    replaced_resolutions: *std.array_list.Managed(ResolutionKind),
    mocked_modules: *std.array_list.Managed(ModuleRef),
)! {
    const fmod = ModuleRef{ .File = file };
    if (input.host.table_file_fn(input.host.ctx, fmod) == null) return;
    const key: u64 = (@as(u64, file.raw) << 32) | @as(u64, name);
    if (names_found_in_run.contains(key)) return;
    names_found_in_run.put(key, {})?;

    let behind = input.host.table_names_behind_fn(input.host.ctx, allocator, file, name)?;
    defer behind.deinit();
    for (pair of behind.items) {
        if (found := input.host.table_find_stmt_or_result_fn(input.host.ctx, pair.file, pair.name)) {
            replaced_resolutions.append(found)?;
        }
    }
    if (input.host.table_has_dynamic_names_fn(input.host.ctx, fmod) && !searched_files.contains(file.raw)) {
        searched_files.put(file.raw, {})?;
        let star_mods = findModulesBehindStars(allocator, input, scans, file)?;
        defer star_mods.deinit();
        for (bm of star_mods.items) appendUniqueModRef(mocked_modules, bm)?;
    }
}

pub fn applyCommonJsCalls(input: *const BindInput, imports: []FileImportsDraft, replaced_names: []const ModuleNamePair) {
    for (fi of imports) {
        for (m of fi.exports_values.items) {
            input.host.cjs_look_at_fn(input.host.ctx, m);
        }
        for (cm of fi.called_members.items) {
            if (!input.host.cjs_ignores_this_fn(input.host.ctx, cm.owner, cm.name)) {
                input.host.cjs_look_at_fn(input.host.ctx, cm.accessed);
            }
        }
    }
    for (*fi of imports) {
        for (cc of fi.copies_called_through.items) {
            if (input.host.cjs_ignores_this_fn(input.host.ctx, cc.module, cc.name)) continue;
            let lo: usize = 0;
            let hi: usize = fi.holders.items.len;
            while (lo < hi) {
                const mid = lo + (hi - lo) / 2;
                const cur = fi.holders.items[mid].symbol;
                if (cur == cc.holder) {
                    if (fi.holders.items[mid].copy != null) {
                        fi.holders.items[mid].copy.?.is_called_through = true;
                    }
                    break;
                }
                if (cur < cc.holder) {
                    lo = mid + 1;
                } else {
                    hi = mid;
                }
            }
        }
        fi.copies_called_through.clearRetainingCapacity();
    }
    for (rn of replaced_names) {
        input.host.cjs_look_at_fn(input.host.ctx, rn.module);
    }
    for (fi of imports) {
        for (cnm of fi.called_namespace_members.items) {
            input.host.cjs_call_through_ns_fn(input.host.ctx, cnm.module, cnm.name);
        }
    }
}

pub fn collectObjectPrototypeNames(
    allocator: std.mem.Allocator,
    input: *const BindInput,
): (std.array_list.Managed(ByteSliceOwned))! {
    let out = std.array_list.Managed(ByteSliceOwned).init(allocator);
    errdefer {
        for (*b of out.items) b.~init();
        out.deinit();
    }

    for (added of input.names_added_to_builtins) {
        if (added.holder == .ObjectPrototype) {
            let owned = ByteSliceOwned.initCopy(allocator, input.host.atomBytes(added.name))?;
            out.append(move owned)?;
        }
    }
    for (wire of input.replaced_builtins) {
        if (bid := BuiltinId.fromWire(wire)) {
            const entry = builtins_table.entry(bid);
            if (h := entry.holder) {
                if (h == .ObjectPrototype) {
                    let owned = ByteSliceOwned.initCopy(allocator, builtins_table.textOfName(entry.name))?;
                    out.append(move owned)?;
                }
            }
        }
    }

    const empty_ctx: void = undefined;
    std.mem.sort(ByteSliceOwned, out.items, empty_ctx, lessThanByteSliceOwned);
    if (out.items.len > 1) {
        let w: usize = 1;
        let r: usize = 1;
        while (r < out.items.len) : (r += 1) {
            if (!std.mem.eql(u8, out.items[r].bytes.items, out.items[w - 1].bytes.items)) {
                if (w != r) {
                    out.items[w].~init();
                    out.items[w] = move out.items[r];
                    out.items[r] = ByteSliceOwned{ bytes: std.array_list.Managed(u8).init(allocator) };
                }
                w += 1;
            }
        }
        let k = w;
        while (k < out.items.len) : (k += 1) {
            out.items[k].~init();
        }
        out.items.len = w;
    }
    return move out;
}

pub fn buildModuleGraphShell(
    allocator: std.mem.Allocator,
    input: *const BindInput,
    modules: *const ModuleSetSummary,
    scans: *const Scans,
    is_library: []const bool,
    load_failures: []const LoadFailureEntry,
    reaches_mock: *const std.AutoHashMap(u32, void),
    mocked_library_modules: []const RuntimeModule,
): BoundModules! {
    let graph = ModuleGraph.init(allocator, input.file_count)?;
    errdefer graph.~init();

    graph.runs_code_out_of_sight = modules.runs_code_out_of_sight;
    graph.other_modules.appendSlice(modules.other_modules.items)?;
    graph.external_kinds.appendSlice(modules.external_kinds.items)?;
    graph.load_failures.appendSlice(load_failures)?;
    graph.mocked_library_modules.appendSlice(mocked_library_modules)?;
    graph.forms_require_checks_first.appendSlice(modules.forms_require_checks_first.items)?;
    graph.folders_of_databases.appendSlice(modules.folders_of_databases.items)?;

    let proto_names = collectObjectPrototypeNames(allocator, input)?;
    graph.names_laid_on_object_prototype.deinit();
    graph.names_laid_on_object_prototype = move proto_names;

    for (file of modules.record_files.items) {
        const interop = input.host.module_interop_fn(input.host.ctx, ModuleRef{ .File = file });
        let row = FileRow.init(allocator, file, interop);
        errdefer row.~init();

        const sk = input.host.source_kind_fn(input.host.ctx, file);
        switch (sk) {
            .RuntimeModule rm => {
                if (interop.kind == .RuntimeSource) row.runtime_module = rm;
            },
            else => {},
        }
        const fidx = @as(usize, file.raw);
        row.is_library = fidx < is_library.len && is_library[fidx];
        row.has_dynamic_names = input.host.table_has_dynamic_names_fn(input.host.ctx, ModuleRef{ .File = file });
        const is_compiled = scans.find(file) != null;
        row.has_top_level_await = is_compiled && interop.kind == .SourceText && input.host.has_live_tla_fn(input.host.ctx, file);
        const is_prog = sk == .Program && (interop.kind == .SourceText || interop.kind == .CommonJs);
        const has_load_fail = hasLoadFailure(load_failures, file);
        row.has_no_side_effects = is_prog && !input.ignores_declared_side_effects && !row.is_library && !has_load_fail && input.host.is_side_effect_free_fn(input.host.ctx, file);
        if (is_compiled) {
            row.spellings.appendSlice(scans.of(file).spellings.items)?;
        }
        row.reaches_mock = reaches_mock.contains(file.raw);
        graph.rows.append(move row)?;
    }

    graph.finish()?;
    return BoundModules{ graph: move graph };
}

fn hasLoadFailure(list: []const LoadFailureEntry, file: FileId): bool {
    for (entry of list) {
        if (entry.file.raw == file.raw) return true;
    }
    return false;
}

fn modRefEql(a: ModuleRef, b: ModuleRef): bool {
    return switch (a) {
        .File fa => switch (b) { .File fb => fa.raw == fb.raw, else => false },
        .Inner ia => switch (b) { .Inner ib => ia.file.raw == ib.file.raw && ia.callback == ib.callback, else => false },
        .Facade fa => switch (b) { .Facade fb => fa.raw == fb.raw, else => false },
        .Check fa => switch (b) { .Check fb => fa.raw == fb.raw, else => false },
        .Runtime ra => switch (b) { .Runtime rb => ra == rb, else => false },
        .External ea => switch (b) { .External eb => ea.importer.raw == eb.importer.raw && ea.specifier == eb.specifier && ea.type_attribute == eb.type_attribute, else => false },
    };
}

fn containsModRef(list: []const ModuleRef, target: ModuleRef): bool {
    for (m of list) {
        if (modRefEql(m, target)) return true;
    }
    return false;
}

fn appendUniqueModRef(list: *std.array_list.Managed(ModuleRef), target: ModuleRef)! {
    if (!containsModRef(list.items, target)) {
        list.append(target)?;
    }
}

fn containsRuntimeMod(list: []const RuntimeModule, target: RuntimeModule): bool {
    for (m of list) {
        if (m == target) return true;
    }
    return false;
}

fn lessThanRuntimeMod(_: void, a: RuntimeModule, b: RuntimeModule): bool {
    return @intFromEnum(a) < @intFromEnum(b);
}

fn dedupRuntimeMods(list: *std.array_list.Managed(RuntimeModule)) {
    if (list.items.len <= 1) return;
    let w: usize = 1;
    let r: usize = 1;
    while (r < list.items.len) : (r += 1) {
        if (list.items[r] != list.items[w - 1]) {
            list.items[w] = list.items[r];
            w += 1;
        }
    }
    list.items.len = w;
}

fn lessThanFileStmt(_: void, a: FileStmtPair, b: FileStmtPair): bool {
    if (a.file.raw != b.file.raw) return a.file.raw < b.file.raw;
    return a.stmt < b.stmt;
}

fn dedupFileStmts(list: *std.array_list.Managed(FileStmtPair)) {
    if (list.items.len <= 1) return;
    let w: usize = 1;
    let r: usize = 1;
    while (r < list.items.len) : (r += 1) {
        if (list.items[r].file.raw != list.items[w - 1].file.raw || list.items[r].stmt != list.items[w - 1].stmt) {
            list.items[w] = list.items[r];
            w += 1;
        }
    }
    list.items.len = w;
}

fn lessThanByteSliceOwned(_: void, a: ByteSliceOwned, b: ByteSliceOwned): bool {
    return std.mem.order(u8, a.bytes.items, b.bytes.items) == .lt;
}
