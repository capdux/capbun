// Source: bun-v1.5.0 src/aot/modules/requests.rs | Eco: decouple

import builtins_id from "../builtins/id.cp";
import builtins_table from "../builtins/table.cp";
import load_proj from "../load/project.cp";
import load_sources from "../load/sources.cp";
import bindings_mod from "./bindings.cp";
import failures_mod from "./failures.cp";
import graph_mod from "./graph.cp";
import interop_mod from "./interop.cp";
pub const RuntimeModule = builtins_id.RuntimeModule; pub const FileId = load_proj.FileId; pub const SourceKind = load_sources.SourceKind;
pub const Sources = load_sources.Sources; pub const Atom = bindings_mod.Atom; pub const ExprId = bindings_mod.ExprId; pub const StmtId = u32;
pub const ImportId = u32; pub const ExportId = u32; pub const AttrId = u32; pub const FnId = u32;
pub const ModuleRequest = bindings_mod.ModuleRequest; pub const NO_STAR_PLACE = bindings_mod.NO_STAR_PLACE;
pub const SpelledModule = bindings_mod.SpelledModule; pub const StarExport = bindings_mod.StarExport;
pub const CodeFailure = failures_mod.CodeFailure; pub const FailureEffect = failures_mod.FailureEffect;
pub const FailureOrder = failures_mod.FailureOrder; pub const ImportSiteKind = failures_mod.ImportSiteKind;
pub const ModuleFailureKind = failures_mod.ModuleFailureKind; pub const ModuleRef = failures_mod.ModuleRef;
pub const NumberedFailures = failures_mod.NumberedFailures; pub const PendingFailure = failures_mod.PendingFailure;
pub const SitePart = failures_mod.SitePart; pub const WrittenPart = failures_mod.WrittenPart; pub const RangeU32 = graph_mod.RangeU32;
pub const StoredSiteAnswer = graph_mod.StoredSiteAnswer; pub const SiteEntry = graph_mod.SiteEntry; pub const InnerModuleId = graph_mod.InnerModuleId;
pub const ExternalKind = interop_mod.ExternalKind; pub const ImportPhase = interop_mod.ImportPhase; pub const Interop = interop_mod.Interop;
pub const ModuleKind = interop_mod.ModuleKind;
pub const MAX_SCANNED_REQUESTS: usize = 16;
pub const DATABASE_NAMESPACE: []const u8 = "bun:sqlite";
pub const FOLDER_OF_DATABASE_NAMESPACE: []const u8 = "bun:sqlite-folder";
pub const EXPR_NONE: u32 = 0xFFFF_FFFF;
pub const ATTR_NONE: u32 = 0xFFFF_FFFF;

pub union(enum) ScannedSite {
    Module: ModuleRef,
    Unresolved: void,
    AllModules: void,
    Candidates: RangeU32,
    Erased: void,
    fn eql(other: ScannedSite): bool {
        return switch (_) {
            .Module a => switch (other) { .Module b => modRefEql(a, b), else => false },
            .Unresolved => switch (other) { .Unresolved => true, else => false },
            .AllModules => switch (other) { .AllModules => true, else => false },
            .Candidates a => switch (other) { .Candidates b => a.start == b.start && a.end == b.end, else => false },
            .Erased => switch (other) { .Erased => true, else => false },
        };
    }
}

pub struct RequestDraft { target: ModuleRef, phase: ImportPhase, is_star_export: bool, star_place: u32, }

pub struct ExternalEntry { specifier: Atom, kind: ExternalKind, }

pub struct LeftToLoaderEntry {
    specifier: Atom,
    target: FileId,
    fn eql(other: LeftToLoaderEntry): bool { return _.specifier == other.specifier && _.target.raw == other.target.raw; }
}

pub struct FileScan {
    interop: Interop,
    sites: std.array_list.Managed(ScannedSite),
    candidates: std.array_list.Managed(ModuleRef),
    spellings: std.array_list.Managed(SpelledModule),
    externals: std.array_list.Managed(ExternalEntry),
    left_to_loader: std.array_list.Managed(LeftToLoaderEntry),
    requests: std.array_list.Managed(RequestDraft),
    failures: std.array_list.Managed(PendingFailure),
    static fn init(allocator: std.mem.Allocator, interop: Interop): FileScan {
        return FileScan{
            interop: interop,
            sites: std.array_list.Managed(ScannedSite).init(allocator),
            candidates: std.array_list.Managed(ModuleRef).init(allocator),
            spellings: std.array_list.Managed(SpelledModule).init(allocator),
            externals: std.array_list.Managed(ExternalEntry).init(allocator),
            left_to_loader: std.array_list.Managed(LeftToLoaderEntry).init(allocator),
            requests: std.array_list.Managed(RequestDraft).init(allocator),
            failures: std.array_list.Managed(PendingFailure).init(allocator),
        };
    }
    ~init() {
        _.sites.deinit(); _.candidates.deinit(); _.spellings.deinit(); _.externals.deinit(); _.left_to_loader.deinit(); _.requests.deinit();
        _.failures.deinit();
    }
    fn modulesSpelledIn(range: RangeU32): []const SpelledModule { const start = @as(usize, range.start); const end = @as(usize, range.end); return _.spellings.items[start..end]; }
}

pub struct Scans {
    by_file: std.array_list.Managed(FileScan?),
    static fn init(allocator: std.mem.Allocator, file_count: usize): Scans! {
        let by_file = std.array_list.Managed(FileScan?).init(allocator);
        errdefer by_file.deinit();
        by_file.resize(file_count)?;
        for (*slot of by_file.items) slot.* = null;
        return Scans{ by_file: move by_file };
    }
    ~init() {
        for (*slot of _.by_file.items) {
            if (slot.* != null) { slot.*.?.~init(); }
        }
        _.by_file.deinit();
    }
    fn find(file: FileId): (*const FileScan)? {
        const idx = @as(usize, file.raw);
        if (idx >= _.by_file.items.len) return null;
        if (_.by_file.items[idx] != null) { return &_.by_file.items[idx].?; }
        return null;
    }
    fn findMut(*_, file: FileId): (*FileScan)? {
        const idx = @as(usize, file.raw);
        if (idx >= _.by_file.items.len) return null;
        if (_.by_file.items[idx] != null) { return &_.by_file.items[idx].?; }
        return null;
    }
    fn of(file: FileId): *const FileScan { return _.find(file) ?? @panic("a file the loader did not compile"); }
    fn setScan(*_, file: FileId, move scan: FileScan) {
        const idx = @as(usize, file.raw);
        if (_.by_file.items[idx] != null) { _.by_file.items[idx].?.~init(); }
        _.by_file.items[idx] = move scan;
    }
}

pub enum Spelling: u8 { WithoutExtension = 0, WithOtherExtension = 1, AsDirectory = 2, }

pub enum ImportTypeKind: u8 { None = 0, Json = 1, HostDefined = 2, }

pub enum SiteForm: u8 { Declaration = 0, Load = 1, Resolve = 2, GetBuiltinModule = 3, Mock = 4, }

pub union(enum) NodeData { None: void, Expr: ExprId, Stmt: StmtId, }

pub union(enum) ImportSpecifier { Constant: Atom, Pattern: void, OneOf: void, Unknown: void, }

pub struct ImportSite {
    kind: ImportSiteKind,
    specifier: ImportSpecifier,
    specifier_node: ExprId,
    attributes: AttrId,
    reexport_specifier: Atom?,
    is_import_equals: bool,
    is_get_builtin: bool,
    is_jsx_runtime: bool,
    is_jsx_package: bool,
}

pub union(enum) ComputedTarget { File: FileId, HostModule: u32, }

pub struct SpelledTargetEntry { spelling: Atom, target: ComputedTarget, }

pub struct ComputedModulesData { files: []const FileId, host_modules: []const u32, spellings: []const SpelledTargetEntry, }

pub union(enum) ComputedTargets { Modules: ComputedModulesData, All: void, }

pub struct ExternalAnswer { specifier: Atom, kind: ExternalKind, }

pub union(enum) CodeAnswer { File: FileId, HostModule: u32, External: ExternalAnswer, Erased: void, Computed: ComputedTargets, NotFound: CodeFailure, }

pub struct NamedModuleChoice { name: Atom, module: RuntimeModule, specifier_node: ExprId, }

pub struct SourceRange { start: u32, end: u32, }

pub struct ScanHostView {
    ctx: *!?,
    atom_bytes_fn: *const fn (*!?, Atom): []const u8,
    file_interop_fn: *const fn (*!?, FileId): Interop,
    source_kind_fn: *const fn (*!?, FileId): SourceKind,
    plugin_namespace_fn: *const fn (*!?, FileId): ([]const u8)?,
    has_parse_failure_fn: *const fn (*!?, FileId): bool,
    is_entry_point_fn: *const fn (*!?, FileId): bool,
    is_followed_further_fn: *const fn (*!?, FileId, *const ImportSite): bool,
    type_attribute_fn: *const fn (*!?, FileId, *const ImportSite): u8?,
    import_phase_fn: *const fn (*!?, FileId, ImportId): ImportPhase,
    is_star_export_entry_fn: *const fn (*!?, FileId, StmtId): bool,
    is_missing_at_build_fn: *const fn (*!?, FileId, u32): bool,
    range_of_node_fn: *const fn (*!?, FileId, NodeData): SourceRange,
    stmt_of_import_fn: *const fn (*!?, FileId, ImportId): StmtId,
    stmt_of_export_fn: *const fn (*!?, FileId, ExportId): StmtId,
    is_bun_prefixed_builtin_fn: *const fn (*!?, []const u8): bool,
    is_read_by_transpiler_fn: *const fn (*!?, FileId, *const ImportSite, Atom): bool,
    has_phase_of_written_fn: *const fn (*!?, FileId, ImportSiteKind): bool,
    fn atomBytes(atom: Atom): []const u8 { return _.atom_bytes_fn(_.ctx, atom); }
    fn fileInterop(file: FileId): Interop { return _.file_interop_fn(_.ctx, file); }
    fn sourceKind(file: FileId): SourceKind { return _.source_kind_fn(_.ctx, file); }
    fn pluginNamespace(file: FileId): ([]const u8)? { return _.plugin_namespace_fn(_.ctx, file); }
    fn hasParseFailure(file: FileId): bool { return _.has_parse_failure_fn(_.ctx, file); }
    fn isEntryPoint(file: FileId): bool { return _.is_entry_point_fn(_.ctx, file); }
    fn isFollowedFurther(file: FileId, site: *const ImportSite): bool { return _.is_followed_further_fn(_.ctx, file, site); }
    fn typeAttribute(file: FileId, site: *const ImportSite): u8? { return _.type_attribute_fn(_.ctx, file, site); }
    fn importPhase(file: FileId, imp: ImportId): ImportPhase { return _.import_phase_fn(_.ctx, file, imp); }
    fn isStarExportEntry(file: FileId, stmt: StmtId): bool { return _.is_star_export_entry_fn(_.ctx, file, stmt); }
    fn isMissingAtBuild(file: FileId, index: u32): bool { return _.is_missing_at_build_fn(_.ctx, file, index); }
    fn rangeOfNode(file: FileId, node: NodeData): SourceRange { return _.range_of_node_fn(_.ctx, file, node); }
    fn stmtOfImport(file: FileId, imp: ImportId): StmtId { return _.stmt_of_import_fn(_.ctx, file, imp); }
    fn stmtOfExport(file: FileId, exp: ExportId): StmtId { return _.stmt_of_export_fn(_.ctx, file, exp); }
    fn isBunPrefixedBuiltin(bytes: []const u8): bool { return _.is_bun_prefixed_builtin_fn(_.ctx, bytes); }
    fn isReadByTranspiler(file: FileId, site: *const ImportSite, name: Atom): bool { return _.is_read_by_transpiler_fn(_.ctx, file, site, name); }
    fn hasPhaseOfWritten(file: FileId, kind: ImportSiteKind): bool { return _.has_phase_of_written_fn(_.ctx, file, kind); }
}

pub struct ScanProgramConfig { runs_tests: bool, asks_loader_where_bundler_does: bool, runner_starts_entry_points: bool, runs_in_several_realms: bool, written_entry_point_count: usize, mentions_plugin: bool, }

pub struct AsksLoaderCallback {
    ctx: *!?,
    call_fn: *const fn (*!?, FileId, FileId): bool,
    fn call(importer: FileId, imported: FileId): bool { return _.call_fn(_.ctx, importer, imported); }
}

pub struct ExportTableQuery {
    ctx: *!?,
    follows_every_star_fn: *const fn (*!?, FileId): bool,
    has_dynamic_names_fn: *const fn (*!?, ModuleRef): bool,
    fn followsEveryStar(file: FileId): bool { return _.follows_every_star_fn(_.ctx, file); }
    fn hasDynamicNames(module: ModuleRef): bool { return _.has_dynamic_names_fn(_.ctx, module); }
}

pub struct OrderHalfQuery {
    ctx: *!?,
    half_fn: *const fn (*!?, ModuleRef): bool,
    fn half(module: ModuleRef): bool { return _.half_fn(_.ctx, module); }
}

pub struct PlannedSiteEdge { referrer: ModuleRef, target: ModuleRef, evaluates: bool, }

pub struct PlannedFileSites { sites: []const PlannedSiteEdge, candidates: []const PlannedSiteEdge, }

pub struct InnerModuleRequests {
    module: ModuleRef,
    requests: std.array_list.Managed(ModuleRequest),
    ~init() { _.requests.deinit(); }
}

pub struct FinishedRequests {
    files: std.array_list.Managed(std.array_list.Managed(ModuleRequest)),
    inner_modules: std.array_list.Managed(InnerModuleRequests),
    files_with_late_stars: std.array_list.Managed(FileId),
    ~init() {
        for (*f of _.files.items) f.deinit();
        _.files.deinit();
        for (*m of _.inner_modules.items) m.~init();
        _.inner_modules.deinit(); _.files_with_late_stars.deinit();
    }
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

fn lessThanFileId(_: void, a: FileId, b: FileId): bool { return a.raw < b.raw; }

fn containsFileId(list: []const FileId, target: FileId): bool {
    for (f of list) { if (f.raw == target.raw) return true; }
    return false;
}

fn containsAtom(list: []const Atom, target: Atom): bool {
    for (a of list) { if (a == target) return true; }
    return false;
}

fn containsU32(list: []const u32, target: u32): bool {
    for (v of list) { if (v == target) return true; }
    return false;
}

fn containsModuleRef(list: []const ModuleRef, target: ModuleRef): bool {
    for (m of list) { if (modRefEql(m, target)) return true; }
    return false;
}

fn containsChar(bytes: []const u8, ch: u8): bool {
    for (b of bytes) { if (b == ch) return true; }
    return false;
}

fn lastIndexOfChar(bytes: []const u8, ch: u8): usize? {
    let i = bytes.len;
    while (i > 0) { i -= 1; if (bytes[i] == ch) return i; }
    return null;
}

fn hasPrefix(bytes: []const u8, prefix: []const u8): bool { if (bytes.len < prefix.len) return false; return std.mem.eql(u8, bytes[0..prefix.len], prefix); }

pub fn withoutExtensionOfFile(path: []const u8): []const u8 {
    let start_of_name: usize = 0;
    if (slash := lastIndexOfChar(path, '/')) start_of_name = slash + 1;
    if (dot := lastIndexOfChar(path, '.')) { if (dot > start_of_name) return path[0..dot]; }
    return path;
}

pub fn pathNamed(allocator: std.mem.Allocator, importer_path: []const u8, specifier: []const u8): (std.array_list.Managed(u8))! {
    const end_of_folder: usize = lastIndexOfChar(importer_path, '/') ?? 0;
    let parts = std.array_list.Managed([]const u8).init(allocator);
    defer parts.deinit();
    const base = importer_path[0..end_of_folder];
    let pos: usize = 0;
    while (pos <= base.len) {
        let next = pos;
        while (next < base.len && base[next] != '/') : (next += 1) {}
        parts.append(base[pos..next])?;
        if (next == base.len) break;
        pos = next + 1;
    }
    let spos: usize = 0;
    while (spos <= specifier.len) {
        let snext = spos;
        while (snext < specifier.len && specifier[snext] != '/') : (snext += 1) {}
        const part = specifier[spos..snext];
        if (std.mem.eql(u8, part, ".")) {
        } else if (std.mem.eql(u8, part, "..")) { if (parts.items.len > 0) parts.items.len -= 1; } else { parts.append(part)?; }
        if (snext == specifier.len) break;
        spos = snext + 1;
    }
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    let i: usize = 0;
    while (i < parts.items.len) : (i += 1) { if (i > 0) out.append('/')?; out.appendSlice(parts.items[i])?; }
    return move out;
}

pub fn findSpelling(allocator: std.mem.Allocator, importer_path: []const u8, specifier: []const u8, target_path: []const u8): (Spelling?)! {
    if (!hasPrefix(specifier, "./") && !hasPrefix(specifier, "../")) { return null; }
    let written_buf = pathNamed(allocator, importer_path, specifier)?;
    defer written_buf.deinit();
    const written = written_buf.items;
    if (std.mem.eql(u8, written, target_path)) return null;
    if (std.mem.eql(u8, written, withoutExtensionOfFile(target_path))) return Spelling.WithoutExtension;
    if (slash := lastIndexOfChar(target_path, '/')) { if (std.mem.eql(u8, written, target_path[0..slash])) return Spelling.AsDirectory; }
    if (std.mem.eql(u8, withoutExtensionOfFile(written), withoutExtensionOfFile(target_path))) { return Spelling.WithOtherExtension; }
    return null;
}

pub fn isReplacedByObject(target: ModuleRef): bool {
    return switch (target) {
        .Runtime m => builtins_table.objectReplacingNamespace(m) != null,
        else => false,
    };
}

pub fn siteForm(site: ImportSite): SiteForm {
    if (site.is_jsx_runtime || site.is_jsx_package) return .Declaration;
    if (site.is_get_builtin) return .GetBuiltinModule;
    return switch (site.kind) {
        .Import => .Declaration,
        .ExportFrom => .Declaration,
        .ExportStar => .Declaration,
        .ImportMetaResolve => .Resolve,
        .MockModule => .Mock,
        else => .Load,
    };
}

pub fn isJsxSite(site: ImportSite): bool { return site.is_jsx_runtime || site.is_jsx_package; }

pub fn diagnosticNode(host: ScanHostView, file: FileId, site: *const ImportSite): NodeData {
    if (site.specifier_node != EXPR_NONE) {
        return NodeData{ .Expr = site.specifier_node };
    }
    if (site.is_jsx_runtime || site.is_jsx_package) {
        return NodeData{ .None = {} };
    }
    return switch (site.kind) {
        .Import imp => NodeData{ .Stmt = host.stmtOfImport(file, imp) },
        .ExportFrom exp => NodeData{ .Stmt = host.stmtOfExport(file, exp) },
        .ExportStar stmt => NodeData{ .Stmt = stmt },
        .ImportCall call => NodeData{ .Expr = call },
        .Require call => NodeData{ .Expr = call },
        .RequireResolve call => NodeData{ .Expr = call },
        .ImportMetaRequire call => NodeData{ .Expr = call },
        .ImportMetaResolve call => NodeData{ .Expr = call },
        .MockModule call => NodeData{ .Expr = call },
        .ImportByTestRunner call => NodeData{ .Expr = call },
        .RequireByTestRunner call => NodeData{ .Expr = call },
    };
}

pub fn phaseOfRequest(target: ModuleKind, written: ImportPhase): ImportPhase { return if (target == .CommonJs) .Evaluation else written; }

pub fn importCallTypeKind(host: ScanHostView, file: FileId, site: *const ImportSite, has_options: bool): ImportTypeKind? {
    if (!has_options) return .None;
    const attr = host.typeAttribute(file, site) ?? return null;
    if (attr == 1) return .Json;
    return .HostDefined;
}

pub fn findTypeAttribute(host: ScanHostView, file: FileId, site: *const ImportSite): u8? {
    const is_stmt = switch (site.kind) {
        .Import => true,
        .ExportFrom => true,
        .ExportStar => true,
        else => false,
    };
    if (!is_stmt || site.attributes == ATTR_NONE) return null;
    return host.typeAttribute(file, site);
}

fn findSpelledModule(entry: SpelledTargetEntry): SpelledModule? {
    const module = switch (entry.target) {
        .File f => ModuleRef{ .File = f },
        .HostModule reg_id => {
            const rm = RuntimeModule.fromRegistryId(reg_id) ?? return null;
            ModuleRef{ .Runtime = rm }
        },
    };
    return SpelledModule{
        spelling: entry.spelling,
        module: module,
        is_left_to_loader: false,
    };
}

struct RequestList {
    drafts: std.array_list.Managed(RequestDraft),
    stars: u32,
    static fn init(allocator: std.mem.Allocator): RequestList {
        return RequestList{
            drafts: std.array_list.Managed(RequestDraft).init(allocator),
            stars: 0,
        };
    }
    ~init() { _.drafts.deinit(); }
    fn find(target: ModuleRef, phase: ImportPhase): usize? {
        let i: usize = 0;
        while (i < _.drafts.items.len) : (i += 1) { const d = _.drafts.items[i]; if (d.phase == phase && modRefEql(d.target, target)) return i; }
        return null;
    }
    fn add(*_, draft: RequestDraft)! {
        let pos: usize = 0;
        if (found := _.find(draft.target, draft.phase)) { pos = found; } else {
            let clean = draft;
            clean.is_star_export = false;
            _.drafts.append(clean)?;
            pos = _.drafts.items.len - 1;
        }
        if (draft.is_star_export && !_.drafts.items[pos].is_star_export) { _.drafts.items[pos].is_star_export = true; _.drafts.items[pos].star_place = _.stars; _.stars += 1; }
    }
}

struct FileScanner {
    allocator: std.mem.Allocator,
    file: FileId,
    host: ScanHostView,
    runs_tests: bool,
    asks_loader_where_bundler_does: bool,
    sites: []const ImportSite,
    answers: []const CodeAnswer,
    named_in_choices: []const NamedModuleChoice,
    candidates: std.array_list.Managed(ModuleRef),
    spellings: std.array_list.Managed(SpelledModule),
    externals: std.array_list.Managed(ExternalEntry),
    failures: std.array_list.Managed(PendingFailure),
    ~init() {
        _.candidates.deinit(); _.spellings.deinit(); _.externals.deinit(); _.failures.deinit();
    }
    fn scanSites(*_): (std.array_list.Managed(ScannedSite))! {
        std.debug.assert(_.sites.len == _.answers.len);
        let out = std.array_list.Managed(ScannedSite).init(_.allocator);
        errdefer out.deinit();
        out.ensureTotalCapacity(_.sites.len)?; let idx: u32 = 0;
        while (idx < _.sites.len) : (idx += 1) { const scanned = _.scanSite(idx, &_.sites[idx], _.answers[idx])?; out.append(scanned)?; }
        return move out;
    }
    fn scanSite(*_, index: u32, site: *const ImportSite, answer: CodeAnswer): ScannedSite! {
        const is_import_call = switch (site.kind) {
            .ImportCall => true,
            else => false,
        };
        const is_not_found = switch (answer) {
            .NotFound => true,
            else => false,
        };
        const finds_nothing = is_import_call && is_not_found; const is_followed = _.host.isFollowedFurther(_.file, site);
        const asks_loader = _.asks_loader_where_bundler_does && (finds_nothing || is_followed);
        if (asks_loader) {
            const left = _.leaveSiteToLoader(site, answer)?;
            if (scanned := left) {
                if (!is_followed) {
                    switch (site.specifier) {
                        .Constant spec => {
                            switch (answer) {
                                .NotFound reason => _.sayNameIsNotFound(index, site, spec, reason)?,
                                else => {},
                            }
                        },
                        else => {},
                    }
                }
                return scanned;
            }
        }
        const lib_left = _.leaveLibraryNameToLoader(site, answer)?;
        if (scanned := lib_left) return scanned;
        return switch (site.specifier) {
            .Constant spec => {
                const scanned = _.scanConstantSite(index, site, spec, answer)?;
                return _.withTypeAttribute(site, scanned);
            },
            .Pattern => _.scanComputedSite(site, answer, asks_loader),
            .OneOf => _.scanComputedSite(site, answer, asks_loader),
            .Unknown => _.scanComputedSite(site, answer, asks_loader),
        };
    }
    fn leaveSiteToLoader(*_, site: *const ImportSite, answer: CodeAnswer): (ScannedSite?)! {
        const at: u32 = @intCast(_.spellings.items.len);
        const target = switch (answer) {
            .File f => f,
            .NotFound => return ScannedSite{ .Candidates = RangeU32{ start: at, end: at } },
            else => return null,
        };
        const sk = _.host.sourceKind(target);
        const is_found = switch (sk) {
            .Program => _.host.isEntryPoint(target),
            .Data => true,
            else => false,
        };
        if (!is_found) return null;
        _.candidates.append(ModuleRef{ .File = target })?;
        switch (site.specifier) {
            .Constant spelling => {
                _.spellings.append(SpelledModule{
                    spelling: spelling,
                    module: ModuleRef{ .File = target },
                    is_left_to_loader: true,
                })?;
            },
            else => {},
        }
        const end_at: u32 = @intCast(_.spellings.items.len);
        return ScannedSite{ .Candidates = RangeU32{ start: at, end: end_at } };
    }
    fn withTypeAttribute(site: *const ImportSite, scanned: ScannedSite): ScannedSite {
        return switch (scanned) {
            .Module m => switch (m) {
                .External ext => ScannedSite{
                    .Module = ModuleRef{
                        .External = .{
                            importer: ext.importer,
                            specifier: ext.specifier,
                            type_attribute: findTypeAttribute(_.host, _.file, site),
                        },
                    },
                },
                else => scanned,
            },
            else => scanned,
        };
    }
    fn isLibraryNameAskedOfPlugins(site: *const ImportSite, spelled: SpelledModule): bool {
        const loads = switch (site.kind) {
            .ImportCall => true,
            .Require => true,
            .ImportMetaRequire => true,
            else => false,
        };
        if (!_.asks_loader_where_bundler_does || !loads) return false;
        const is_rt = switch (spelled.module) {
            .Runtime => true,
            else => false,
        };
        if (!is_rt) return false;
        const name = _.host.atomBytes(spelled.spelling);
        if (_.host.isFollowedFurther(_.file, site)) { return containsChar(name, ':'); }
        return hasPrefix(name, "bun:");
    }
    fn leaveLibraryNameToLoader(*_, site: *const ImportSite, answer: CodeAnswer): (ScannedSite?)! {
        const reg_id = switch (answer) {
            .HostModule id => id,
            else => return null,
        };
        const spelling = switch (site.specifier) {
            .Constant s => s,
            else => return null,
        };
        const rm = RuntimeModule.fromRegistryId(reg_id) ?? return null;
        const spelled = SpelledModule{
            spelling: spelling,
            module: ModuleRef{ .Runtime = rm },
            is_left_to_loader: true,
        };
        if (!_.isLibraryNameAskedOfPlugins(site, spelled)) return null;
        const at: u32 = @intCast(_.spellings.items.len); _.candidates.append(spelled.module)?; _.spellings.append(spelled)?;
        return ScannedSite{ .Candidates = RangeU32{ start: at, end: at + 1 } };
    }
    fn isFileThatLoaderFinds(spelled: SpelledModule): bool {
        return switch (spelled.module) {
            .File target => {
                const sk = _.host.sourceKind(target);
                return sk == .Program || sk == .Data;
            },
            else => false,
        };
    }
    fn scanComputedSite(*_, site: *const ImportSite, answer: CodeAnswer, asks_loader: bool): ScannedSite! {
        const targets = switch (answer) {
            .Computed t => t,
            else => return ScannedSite{ .AllModules = {} },
        };
        switch (targets) {
            .Modules mod_data => {
                for (f of mod_data.files) {
                    _.candidates.append(ModuleRef{ .File = f })?;
                }
                for (reg_id of mod_data.host_modules) {
                    if (rm := RuntimeModule.fromRegistryId(reg_id)) {
                        _.candidates.append(ModuleRef{ .Runtime = rm })?;
                    }
                }
                const start: u32 = @intCast(_.spellings.items.len); let unread = std.array_list.Managed(Atom).init(_.allocator);
                defer unread.deinit();
                for (sp_entry of mod_data.spellings) {
                    if (sp := findSpelledModule(sp_entry)) {
                        if (_.host.isBunPrefixedBuiltin(_.host.atomBytes(sp.spelling))) {
                            if (!_.host.isReadByTranspiler(_.file, site, sp.spelling)) { unread.append(sp.spelling)?; }
                        }
                    }
                }
                for (sp_entry of mod_data.spellings) {
                    if (sp := findSpelledModule(sp_entry)) {
                        if (containsAtom(unread.items, sp.spelling)) continue;
                        let item = sp;
                        item.is_left_to_loader = (asks_loader && _.isFileThatLoaderFinds(sp)) || _.isLibraryNameAskedOfPlugins(site, sp);
                        _.spellings.append(item)?;
                    }
                }
                _.addSpellingsNamedIn(site, start)?; const end_at: u32 = @intCast(_.spellings.items.len);
                return ScannedSite{ .Candidates = RangeU32{ start: start, end: end_at } };
            },
            .All => {
                const start: u32 = @intCast(_.spellings.items.len); _.addSpellingsNamedIn(site, start)?; const end_at: u32 = @intCast(_.spellings.items.len);
                if (end_at == start) return ScannedSite{ .AllModules = {} };
                return ScannedSite{ .Candidates = RangeU32{ start: start, end: end_at } };
            },
        }
    }
    fn addSpellingsNamedIn(*_, site: *const ImportSite, start: u32)! {
        for (named of _.named_in_choices) {
            if (named.specifier_node != site.specifier_node) continue;
            if (_.host.isBunPrefixedBuiltin(_.host.atomBytes(named.name))) { if (!_.host.isReadByTranspiler(_.file, site, named.name)) continue; }
            let already = false; const existing = _.spellings.items[@as(usize, start)..];
            for (it of existing) {
                if (it.spelling == named.name) { already = true; break; }
            }
            if (!already) {
                let sp = SpelledModule{
                    spelling: named.name,
                    module: ModuleRef{ .Runtime = named.module },
                    is_left_to_loader: false,
                };
                sp.is_left_to_loader = _.isLibraryNameAskedOfPlugins(site, sp);
                _.spellings.append(sp)?;
            }
        }
    }
    fn scanConstantSite(*_, index: u32, site: *const ImportSite, specifier: Atom, answer: CodeAnswer): ScannedSite! {
        const form = siteForm(site.*); let fail_reason: CodeFailure? = null; let ok_site: ScannedSite? = null;
        switch (answer) {
            .File f => { ok_site = ScannedSite{ .Module = ModuleRef{ .File = f } }; },
            .HostModule reg_id => {
                if (rm := RuntimeModule.fromRegistryId(reg_id)) {
                    ok_site = ScannedSite{ .Module = ModuleRef{ .Runtime = rm } };
                } else { fail_reason = .BuiltinModuleNotFound; }
            },
            .External ext => {
                _.externals.append(ExternalEntry{ specifier: ext.specifier, kind: ext.kind })?;
                ok_site = ScannedSite{
                    .Module = ModuleRef{
                        .External = .{
                            importer: _.file,
                            specifier: ext.specifier,
                            type_attribute: null,
                        },
                    },
                };
            },
            .Erased => { ok_site = ScannedSite{ .Erased = {} }; },
            .Computed => { ok_site = ScannedSite{ .AllModules = {} }; },
            .NotFound reason => { fail_reason = reason; },
        }
        if (ok := ok_site) {
            const is_erased = switch (ok) {
                .Erased => true,
                else => false,
            };
            if (is_erased) {
                if (form == .Load || (form == .Declaration && isJsxSite(site.*))) {
                    _.sayNameIsNotFound(index, site, specifier, .ModuleNotFound)?;
                    return ScannedSite{ .Unresolved = {} };
                }
                if (form == .Resolve) return ScannedSite{ .AllModules = {} };
            }
            if (form == .GetBuiltinModule) {
                switch (ok) {
                    .Module m => switch (m) {
                        .Runtime rm => {
                            if (builtins_table.isEsModule(rm)) return ScannedSite{ .Erased = {} };
                        },
                        else => {},
                    },
                    else => {},
                }
            }
            return ok;
        }
        const reason = fail_reason ?? .ModuleNotFound;
        if (form == .Resolve) return ScannedSite{ .AllModules = {} };
        if (form == .GetBuiltinModule || form == .Mock) return ScannedSite{ .Erased = {} };
        if (_.runs_tests || _.host.isMissingAtBuild(_.file, index)) {
            _.externals.append(ExternalEntry{ specifier: specifier, kind: .UncompiledCode })?;
            return ScannedSite{
                .Module = ModuleRef{
                    .External = .{
                        importer: _.file,
                        specifier: specifier,
                        type_attribute: null,
                    },
                },
            };
        }
        _.sayNameIsNotFound(index, site, specifier, reason)?;
        return ScannedSite{ .Unresolved = {} };
    }
    fn sayNameIsNotFound(*_, index: u32, site: *const ImportSite, specifier: Atom, reason: CodeFailure)! {
        const range = _.host.rangeOfNode(_.file, diagnosticNode(_.host, _.file, site));
        const written = WrittenPart{
            site: index,
            part: .Specifier,
            site_kind: site.kind,
            start: range.start,
            end: range.end,
        };
        const kind = ModuleFailureKind{ .Unresolved = .{ specifier: specifier, reason: reason } };
        _.failures.append(written.fail(_.file, kind))?;
    }
    fn collectRequests(scanned_sites: []const ScannedSite): (std.array_list.Managed(RequestDraft))! {
        let req_list = RequestList.init(_.allocator);
        errdefer req_list.~init();
        let pass: u8 = 0;
        while (pass < 2) : (pass += 1) {
            let i: usize = 0;
            while (i < _.sites.len && i < scanned_sites.len) : (i += 1) {
                const site = _.sites[i];
                if (pass == 0 && !_.host.hasPhaseOfWritten(_.file, site.kind)) continue;
                const target = switch (scanned_sites[i]) {
                    .Module m => m,
                    else => continue,
                };
                let phase = ImportPhase.Evaluation; let is_star = false;
                if (site.is_jsx_runtime || site.is_jsx_package) { phase = .Evaluation; } else {
                    switch (site.kind) {
                        .ExportFrom => { phase = .Evaluation; },
                        .Import imp => {
                            if (isReplacedByObject(target)) continue;
                            phase = _.host.importPhase(_.file, imp);
                        },
                        .ExportStar stmt => {
                            phase = .Evaluation;
                            is_star = _.host.isStarExportEntry(_.file, stmt);
                        },
                        else => continue,
                    }
                }
                switch (target) {
                    .File f => { phase = phaseOfRequest(_.host.fileInterop(f).kind, phase); },
                    else => {},
                }
                req_list.add(RequestDraft{
                    target: target,
                    phase: phase,
                    is_star_export: is_star,
                    star_place: NO_STAR_PLACE,
                })?;
            }
        }
        let out = move req_list.drafts;
        return move out;
    }
}

pub fn scanFile(
    allocator: std.mem.Allocator,
    host: ScanHostView,
    program: ScanProgramConfig,
    file: FileId,
    sites: []const ImportSite,
    answers: []const CodeAnswer,
    named_in_choices: []const NamedModuleChoice,
): FileScan! {
    let scanner = FileScanner{
        allocator: allocator,
        file: file,
        host: host,
        runs_tests: program.runs_tests,
        asks_loader_where_bundler_does: program.asks_loader_where_bundler_does,
        sites: sites,
        answers: answers,
        named_in_choices: named_in_choices,
        candidates: std.array_list.Managed(ModuleRef).init(allocator),
        spellings: std.array_list.Managed(SpelledModule).init(allocator),
        externals: std.array_list.Managed(ExternalEntry).init(allocator),
        failures: std.array_list.Managed(PendingFailure).init(allocator),
    };
    errdefer scanner.~init();
    let scanned_sites = scanner.scanSites()?;
    errdefer scanned_sites.deinit();
    if (host.hasParseFailure(file)) {
        const written = WrittenPart{
            site: 0,
            part: .Specifier,
            site_kind: ImportSiteKind{ .ExportFrom = 0 },
            start: 0,
            end: 0,
        };
        const kind = ModuleFailureKind{ .NotAProgram = .{ is_loaded_at_start: true, is_silent: false } };
        scanner.failures.append(written.fail(file, kind))?;
    }
    for (named of named_in_choices) {
        scanner.candidates.append(ModuleRef{ .Runtime = named.module })?;
    }
    const interop = host.fileInterop(file);
    let requests = if (interop.kind == .SourceText) scanner.collectRequests(scanned_sites.items)? else std.array_list.Managed(RequestDraft).init(allocator);
    errdefer requests.deinit();
    let out = FileScan{
        interop: interop,
        sites: move scanned_sites,
        candidates: move scanner.candidates,
        spellings: move scanner.spellings,
        externals: move scanner.externals,
        left_to_loader: std.array_list.Managed(LeftToLoaderEntry).init(allocator),
        requests: move requests,
        failures: move scanner.failures,
    };
    return move out;
}

pub fn requestFoldersOfDatabasesFirst(allocator: std.mem.Allocator, host: ScanHostView, compiled_files: []const FileId, entry_points: []const FileId, scans: *Scans): (std.array_list.Managed(FileId))! {
    let folders = std.array_list.Managed(FileId).init(allocator);
    errdefer folders.deinit();
    let folder_imported = std.array_list.Managed(bool).init(allocator);
    defer folder_imported.deinit();
    for (db of compiled_files) {
        const ns = host.pluginNamespace(db) ?? continue;
        if (!std.mem.eql(u8, ns, DATABASE_NAMESPACE)) continue;
        let folder_opt: FileId? = null;
        if (scan := scans.find(db)) {
            for (site of scan.sites.items) {
                switch (site) {
                    .Module m => switch (m) {
                        .File f => {
                            if (fns := host.pluginNamespace(f)) {
                                if (std.mem.eql(u8, fns, FOLDER_OF_DATABASE_NAMESPACE)) { folder_opt = f; break; }
                            }
                        },
                        else => {},
                    },
                    else => {},
                }
            }
        }
        const folder = folder_opt ?? continue; let is_imported = false;
        for (importer of compiled_files) {
            if (scan := scans.find(importer)) {
                for (req of scan.requests.items) {
                    if (modRefEql(req.target, ModuleRef{ .File = db })) { is_imported = true; break; }
                }
            }
            if (is_imported) break;
        }
        folders.append(folder)?; folder_imported.append(is_imported)?;
    }
    for (ep of entry_points) {
        if (scan := scans.findMut(ep)) {
            if (scan.interop.kind != .SourceText && scan.interop.kind != .CommonJs) continue;
            let prefix = std.array_list.Managed(RequestDraft).init(allocator);
            defer prefix.deinit();
            let i: usize = 0;
            while (i < folders.items.len) : (i += 1) {
                if (folder_imported.items[i]) {
                    prefix.append(RequestDraft{
                        target: ModuleRef{ .File = folders.items[i] },
                        phase: .Evaluation,
                        is_star_export: false,
                        star_place: NO_STAR_PLACE,
                    })?;
                }
            }
            if (prefix.items.len > 0) {
                let merged = std.array_list.Managed(RequestDraft).init(allocator);
                errdefer merged.deinit();
                merged.appendSlice(prefix.items)?; merged.appendSlice(scan.requests.items)?;
                scan.requests.deinit();
                scan.requests = move merged;
            }
        }
    }
    return move folders;
}

pub fn leaveCallsOfTestRunToLoader(host: ScanHostView, mentions_plugin: bool, compiled_files: []const FileId, sites_by_file: []const []const ImportSite, scans: *Scans)! {
    if (!mentions_plugin) return;
    for (file of compiled_files) {
        const scan = scans.findMut(file) ?? continue;
        for (*sp of scan.spellings.items) {
            if (isAskedOfPlugins(host, sp.spelling, sp.module)) { sp.is_left_to_loader = true; }
        }
        const idx = @as(usize, file.raw);
        if (idx >= sites_by_file.len) continue;
        const file_sites = sites_by_file[idx]; let si: usize = 0;
        while (si < file_sites.len && si < scan.sites.items.len) : (si += 1) {
            const site = file_sites[si];
            const is_call = site.is_import_equals || switch (site.kind) {
                .ImportCall => true,
                .Require => true,
                .ImportMetaRequire => true,
                .RequireResolve => true,
                .ImportMetaResolve => true,
                else => false,
            };
            if (!is_call) continue;
            const spelling = switch (site.specifier) {
                .Constant s => s,
                else => continue,
            };
            const module = switch (scan.sites.items[si]) {
                .Module m => m,
                else => continue,
            };
            if (isAskedOfPlugins(host, spelling, module)) {
                const at: u32 = @intCast(scan.spellings.items.len);
                scan.spellings.append(SpelledModule{
                    spelling: spelling,
                    module: module,
                    is_left_to_loader: true,
                })?;
                scan.candidates.append(module)?;
                scan.sites.items[si] = ScannedSite{ .Candidates = RangeU32{ start: at, end: at + 1 } };
            }
        }
    }
}

fn isAskedOfPlugins(host: ScanHostView, spelling: Atom, module: ModuleRef): bool {
    return switch (module) {
        .File => true,
        .Runtime rm => {
            if (rm == .BunTest) return false;
            return !isReplacedByObject(module) && containsChar(host.atomBytes(spelling), ':');
        },
        else => false,
    };
}

struct StatementToLeave { importer: FileId, site: usize, specifier: Atom, type_attribute: u8?, target: FileId, }

struct FirstStmtKey { importer: u32, target: u32, }

pub fn leaveImportsOfTestFilesToLoader(
    allocator: std.mem.Allocator,
    host: ScanHostView,
    program: ScanProgramConfig,
    file_count: usize,
    compiled_files: []const FileId,
    entry_points: []const FileId,
    sites_by_file: []const []const ImportSite,
    scans: *Scans,
    asks_loader: AsksLoaderCallback,
)! {
    if (!program.runner_starts_entry_points) return;
    let given_several = std.AutoHashMap(u32, void).init(allocator);
    defer given_several.deinit();
    if (program.runs_in_several_realms) {
        let first_types = std.AutoHashMap(u32, u8).init(allocator);
        defer first_types.deinit();
        for (imp of compiled_files) {
            const scan = scans.find(imp) ?? continue; const idx = @as(usize, imp.raw);
            if (idx >= sites_by_file.len) continue;
            const file_sites = sites_by_file[idx]; let si: usize = 0;
            while (si < file_sites.len && si < scan.sites.items.len) : (si += 1) {
                const target = switch (scan.sites.items[si]) {
                    .Module m => switch (m) { .File f => f, else => continue },
                    else => continue,
                };
                const asked = findTypeAttribute(host, imp, &file_sites[si]) ?? continue;
                if (prev := first_types.get(target.raw)) {
                    if (prev != asked && host.sourceKind(target) == .Data) {
                        given_several.put(target.raw, {})?;
                    }
                } else { first_types.put(target.raw, asked)?; }
            }
        }
    }
    leaveCallsOfTestRunToLoader(host, program.mentions_plugin, compiled_files, sites_by_file, scans)?;
    const test_len = if (entry_points.len < program.written_entry_point_count) entry_points.len else program.written_entry_point_count;
    const test_files = entry_points[0..test_len];
    const importers = if (given_several.count() == 0) test_files else compiled_files;
    let statements = std.array_list.Managed(StatementToLeave).init(allocator);
    defer statements.deinit();
    for (importer of importers) {
        const scan = scans.find(importer) ?? continue; const is_test_file = given_several.count() == 0 || containsFileId(test_files, importer);
        const idx = @as(usize, importer.raw);
        if (idx >= sites_by_file.len) continue;
        const file_sites = sites_by_file[idx]; let si: usize = 0;
        while (si < file_sites.len && si < scan.sites.items.len) : (si += 1) {
            const site = file_sites[si];
            if (siteForm(site) != .Declaration) continue;
            const spec = switch (site.specifier) {
                .Constant s => s,
                else => continue,
            };
            const target = switch (scan.sites.items[si]) {
                .Module m => switch (m) { .File f => f, else => continue },
                else => continue,
            };
            if ((is_test_file && asks_loader.call(importer, target)) || given_several.contains(target.raw)) {
                statements.append(StatementToLeave{
                    importer: importer,
                    site: si,
                    specifier: spec,
                    type_attribute: findTypeAttribute(host, importer, &site),
                    target: target,
                })?;
            }
        }
    }
    if (statements.items.len == 0) return;
    let edges = std.array_list.Managed(std.array_list.Managed(u32)).init(allocator);
    defer { for (*e of edges.items) e.deinit(); edges.deinit(); }
    let fi: usize = 0;
    while (fi < file_count) : (fi += 1) {
        let e_list = std.array_list.Managed(u32).init(allocator);
        errdefer e_list.deinit();
        if (scan := scans.find(FileId{ raw: @intCast(fi) })) {
            for (req of scan.requests.items) {
                switch (req.target) {
                    .File target => e_list.append(target.raw)?,
                    else => {},
                }
            }
        }
        edges.append(move e_list)?;
    }
    let comp_of = computeComponentOf(allocator, edges.items)?;
    defer comp_of.deinit();
    let first_stmts = std.AutoHashMap(FirstStmtKey, ModuleRef).init(allocator);
    defer first_stmts.deinit();
    for (stmt of statements.items) {
        if (comp_of.items[stmt.importer.raw] == comp_of.items[stmt.target.raw]) continue;
        const scan = scans.findMut(stmt.importer) ?? @panic("the file was scanned");
        const key = FirstStmtKey{ importer: stmt.importer.raw, target: stmt.target.raw };
        let is_new = false;
        let left = ModuleRef{
            .External = .{
                importer: stmt.importer,
                specifier: stmt.specifier,
                type_attribute: stmt.type_attribute,
            },
        };
        if (existing := first_stmts.get(key)) { left = existing; } else { is_new = true; first_stmts.put(key, left)?; }
        scan.sites.items[stmt.site] = ScannedSite{ .Module = left };
        const entry = LeftToLoaderEntry{ specifier: stmt.specifier, target: stmt.target };
        let has_entry = false;
        for (e of scan.left_to_loader.items) {
            if (e.eql(entry)) { has_entry = true; break; }
        }
        if (!has_entry) scan.left_to_loader.append(entry)?;
        if (!is_new) continue;
        for (*req of scan.requests.items) {
            if (modRefEql(req.target, ModuleRef{ .File = stmt.target })) { req.target = left; }
        }
        scan.externals.append(ExternalEntry{ specifier: stmt.specifier, kind: .UncompiledCode })?;
    }
}

pub fn findFilesThatLoadThemselves(allocator: std.mem.Allocator, file_count: usize, compiled_files: []const FileId, sites_by_file: []const []const ImportSite, scans: *const Scans): (std.array_list.Managed(bool))! {
    let edges = std.array_list.Managed(std.array_list.Managed(u32)).init(allocator);
    defer { for (*e of edges.items) e.deinit(); edges.deinit(); }
    let fi: usize = 0;
    while (fi < file_count) : (fi += 1) { edges.append(std.array_list.Managed(u32).init(allocator))?; }
    for (file of compiled_files) {
        const idx = @as(usize, file.raw);
        if (idx >= sites_by_file.len) continue;
        const file_sites = sites_by_file[idx]; const scan = scans.of(file); let si: usize = 0;
        while (si < file_sites.len && si < scan.sites.items.len) : (si += 1) {
            const site = file_sites[si];
            const loads = site.is_jsx_runtime || site.is_jsx_package || site.is_import_equals || switch (site.kind) {
                .Import => true,
                .ExportFrom => true,
                .ExportStar => true,
                .Require => true,
                .ImportMetaRequire => true,
                else => false,
            };
            if (!loads) continue;
            switch (scan.sites.items[si]) {
                .Module m => switch (m) {
                    .File target => edges.items[idx].append(target.raw)?,
                    else => {},
                },
                else => {},
            }
        }
    }
    let comp_of = computeComponentOf(allocator, edges.items)?;
    defer comp_of.deinit();
    let comp_sizes = std.array_list.Managed(u32).init(allocator);
    defer comp_sizes.deinit();
    comp_sizes.resize(file_count)?;
    for (*s of comp_sizes.items) s.* = 0;
    for (c of comp_of.items) { if (c < comp_sizes.items.len) comp_sizes.items[c] += 1; }
    let result = std.array_list.Managed(bool).init(allocator);
    errdefer result.deinit();
    result.resize(file_count)?;
    let i: usize = 0;
    while (i < file_count) : (i += 1) {
        const cid = comp_of.items[i];
        const in_cycle = (cid < comp_sizes.items.len && comp_sizes.items[cid] > 1) || containsU32(edges.items[i].items, @intCast(i));
        result.items[i] = in_cycle;
    }
    return move result;
}

struct TarjanFrame { node: usize, edge_idx: usize, }

fn computeComponentOf(allocator: std.mem.Allocator, edges: []const std.array_list.Managed(u32)): (std.array_list.Managed(u32))! {
    const n = edges.len;
    let comp_of = std.array_list.Managed(u32).init(allocator);
    errdefer comp_of.deinit();
    comp_of.resize(n)?;
    for (*s of comp_of.items) s.* = 0;
    let indices = std.array_list.Managed(u32).init(allocator);
    defer indices.deinit();
    indices.resize(n)?;
    const UNVISITED: u32 = std.math.maxInt(u32);
    for (*s of indices.items) s.* = UNVISITED;
    let lowlink = std.array_list.Managed(u32).init(allocator);
    defer lowlink.deinit();
    lowlink.resize(n)?;
    for (*s of lowlink.items) s.* = 0;
    let on_stack = std.array_list.Managed(bool).init(allocator);
    defer on_stack.deinit();
    on_stack.resize(n)?;
    for (*s of on_stack.items) s.* = false;
    let stack = std.array_list.Managed(usize).init(allocator);
    defer stack.deinit();
    let call_stack = std.array_list.Managed(TarjanFrame).init(allocator);
    defer call_stack.deinit();
    let next_index: u32 = 0;
    let next_comp: u32 = 0;
    let start: usize = 0;
    while (start < n) : (start += 1) {
        if (indices.items[start] != UNVISITED) continue;
        indices.items[start] = next_index;
        lowlink.items[start] = next_index;
        next_index += 1;
        stack.append(start)?;
        on_stack.items[start] = true;
        call_stack.append(TarjanFrame{ node: start, edge_idx: 0 })?;
        while (call_stack.items.len > 0) {
            const top = call_stack.items.len - 1; const v = call_stack.items[top].node; const ei = call_stack.items[top].edge_idx;
            if (ei < edges[v].items.len) {
                call_stack.items[top].edge_idx = ei + 1;
                const w = @as(usize, edges[v].items[ei]);
                if (w >= n) continue;
                if (indices.items[w] == UNVISITED) {
                    indices.items[w] = next_index;
                    lowlink.items[w] = next_index;
                    next_index += 1;
                    stack.append(w)?;
                    on_stack.items[w] = true;
                    call_stack.append(TarjanFrame{ node: w, edge_idx: 0 })?;
                } else if (on_stack.items[w] && indices.items[w] < lowlink.items[v]) { lowlink.items[v] = indices.items[w]; }
            } else {
                call_stack.items.len -= 1;
                if (call_stack.items.len > 0) {
                    const p = call_stack.items[call_stack.items.len - 1].node;
                    if (lowlink.items[v] < lowlink.items[p]) lowlink.items[p] = lowlink.items[v];
                }
                if (lowlink.items[v] == indices.items[v]) {
                    while (stack.items.len > 0) {
                        const w = stack.items[stack.items.len - 1];
                        stack.items.len -= 1;
                        on_stack.items[w] = false;
                        comp_of.items[w] = next_comp;
                        if (w == v) break;
                    }
                    next_comp += 1;
                }
            }
        }
    }
    return move comp_of;
}

fn findModulesWithNamesOfMocks(allocator: std.mem.Allocator, scans: *const Scans, record_files: []const FileId, mocked_modules: []const ModuleRef): (std.array_list.Managed(ModuleRef))! {
    let found = std.array_list.Managed(ModuleRef).init(allocator);
    errdefer found.deinit();
    found.appendSlice(mocked_modules)?;
    if (found.items.len > 0) {
        let pending = std.array_list.Managed(ModuleRef).init(allocator);
        defer pending.deinit();
        pending.appendSlice(mocked_modules)?;
        while (pending.items.len > 0) {
            const mod = pending.items[pending.items.len - 1];
            pending.items.len -= 1;
            for (file of record_files) {
                const scan = scans.find(file) ?? continue; let has_star = false;
                for (draft of scan.requests.items) {
                    if (draft.is_star_export && modRefEql(draft.target, mod)) { has_star = true; break; }
                }
                if (has_star) {
                    const fmod = ModuleRef{ .File = file };
                    if (!containsModuleRef(found.items, fmod)) { found.append(fmod)?; pending.append(fmod)?; }
                }
            }
        }
    }
    return move found;
}

fn hasLateStar(requests: []const ModuleRequest): bool {
    let prev: u32 = 0;
    let has_prev = false;
    for (req of requests) {
        if (req.star_place == NO_STAR_PLACE) continue;
        if (has_prev && req.star_place < prev) return true;
        prev = req.star_place;
        has_prev = true;
    }
    return false;
}

pub fn finishRequests(
    allocator: std.mem.Allocator,
    scans: *const Scans,
    record_files: []const FileId,
    inner_modules: []const InnerModuleId,
    tables: ExportTableQuery,
    order: OrderHalfQuery,
    planned_by_file: []const PlannedFileSites,
    mocked_modules: []const ModuleRef,
): FinishedRequests! {
    let with_mock_names = findModulesWithNamesOfMocks(allocator, scans, record_files, mocked_modules)?;
    defer with_mock_names.deinit();
    let files_out = std.array_list.Managed(std.array_list.Managed(ModuleRequest)).init(allocator);
    errdefer { for (*l of files_out.items) l.deinit(); files_out.deinit(); }
    const is_any_mock_named = with_mock_names.items.len > 0;
    for (file of record_files) {
        const fmod = ModuleRef{ .File = file };
        const has_mock_names = containsModuleRef(with_mock_names.items, fmod); let reaches_another = false;
        if (scan := scans.find(file)) {
            for (draft of scan.requests.items) {
                if (draft.is_star_export && containsModuleRef(with_mock_names.items, draft.target)) { reaches_another = true; break; }
            }
        }
        const follows_every_star = tables.followsEveryStar(file) || (has_mock_names && (!containsModuleRef(mocked_modules, fmod) || reaches_another));
        let reqs = std.array_list.Managed(ModuleRequest).init(allocator);
        errdefer reqs.deinit();
        if (scan := scans.find(file)) {
            for (draft of scan.requests.items) {
                let req = ModuleRequest.importRequest(draft.target);
                req.phase = draft.phase;
                if (!draft.is_star_export) { req.star_export = .None; } else if (follows_every_star || tables.hasDynamicNames(draft.target)) { req.star_export = .Dynamic; } else { req.star_export = .Static; }
                req.star_place = if (is_any_mock_named) draft.star_place else NO_STAR_PLACE;
                reqs.append(req)?;
            }
        }
        files_out.append(move reqs)?;
    }
    let inner_out = std.array_list.Managed(InnerModuleRequests).init(allocator);
    errdefer { for (*m of inner_out.items) m.~init(); inner_out.deinit(); }
    for (im of inner_modules) {
        inner_out.append(InnerModuleRequests{
            module: ModuleRef{ .Inner = .{ file: im.file, callback: im.callback } },
            requests: std.array_list.Managed(ModuleRequest).init(allocator),
        })?;
    }
    let late_stars = std.array_list.Managed(FileId).init(allocator);
    errdefer late_stars.deinit();
    if (is_any_mock_named) {
        let i: usize = 0;
        while (i < record_files.len) : (i += 1) {
            if (hasLateStar(files_out.items[i].items)) { late_stars.append(record_files[i])?; }
        }
        const empty_ctx: void = undefined;
        std.mem.sort(FileId, late_stars.items, empty_ctx, lessThanFileId);
    }
    let seen_ref = std.array_list.Managed(ModuleRef).init(allocator);
    defer seen_ref.deinit();
    let seen_tgt = std.array_list.Managed(ModuleRef).init(allocator);
    defer seen_tgt.deinit();
    let ri: usize = 0;
    while (ri < record_files.len) : (ri += 1) {
        const file = record_files[ri]; const fidx = @as(usize, file.raw);
        if (fidx >= planned_by_file.len) continue;
        seen_ref.clearRetainingCapacity(); seen_tgt.clearRetainingCapacity(); const planned = planned_by_file[fidx]; let pass: u8 = 0;
        while (pass < 2) : (pass += 1) {
            const slice = if (pass == 0) planned.sites else planned.candidates;
            for (edge of slice) {
                if (pass == 0 && !edge.evaluates) continue;
                let dup = false; let si: usize = 0;
                while (si < seen_ref.items.len) : (si += 1) {
                    if (modRefEql(seen_ref.items[si], edge.referrer) && modRefEql(seen_tgt.items[si], edge.target)) { dup = true; break; }
                }
                if (dup) continue;
                seen_ref.append(edge.referrer)?; seen_tgt.append(edge.target)?; const completes = !order.half(edge.target);
                const req = ModuleRequest.requireRequest(edge.target, completes);
                switch (edge.referrer) {
                    .Inner inner => {
                        let pos: usize = 0;
                        while (pos < inner_modules.len) : (pos += 1) {
                            if (inner_modules[pos].file.raw == inner.file.raw && inner_modules[pos].callback == inner.callback) {
                                inner_out.items[pos].requests.append(req)?;
                                break;
                            }
                        }
                    },
                    else => { files_out.items[ri].append(req)?; },
                }
            }
        }
    }
    return FinishedRequests{
        files: move files_out,
        inner_modules: move inner_out,
        files_with_late_stars: move late_stars,
    };
}

pub fn finishSiteAnswers(allocator: std.mem.Allocator, sites: []const ImportSite, scans: *const Scans, file: FileId, failures: *const NumberedFailures): (std.array_list.Managed(SiteEntry))! {
    const scan = scans.of(file);
    std.debug.assert(sites.len == scan.sites.items.len);
    let out = std.array_list.Managed(SiteEntry).init(allocator);
    errdefer out.deinit();
    out.ensureTotalCapacity(sites.len)?;
    let idx: u32 = 0;
    while (idx < sites.len) : (idx += 1) {
        const stored = switch (scan.sites.items[idx]) {
            .Module m => StoredSiteAnswer{ .Module = m },
            .Unresolved => finishUnresolvedSite(scan, file, idx, failures),
            .AllModules => StoredSiteAnswer{ .AllModules = {} },
            .Candidates range => StoredSiteAnswer{ .Candidates = range },
            .Erased => StoredSiteAnswer{ .Erased = {} },
        };
        out.append(SiteEntry{ site: sites[idx].kind, answer: stored })?;
    }
    return move out;
}

fn finishUnresolvedSite(scan: *const FileScan, file: FileId, index: u32, failures: *const NumberedFailures): StoredSiteAnswer {
    const order = FailureOrder{ site: index, part: .Specifier };
    const list = scan.failures.items;
    let lo: usize = 0;
    let hi: usize = list.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        switch (list[mid].order.order(order)) {
            .eq => {
                return switch (list[mid].failure.effect()) {
                    .ThrowsAtSite => {
                        const fid = failures.idOf(file, order) ?? @panic("missing failure id");
                        return StoredSiteAnswer{ .Failed = fid };
                    },
                    .StopsBuild => StoredSiteAnswer{ .Erased = {} },
                };
            },
            .lt => lo = mid + 1,
            .gt => hi = mid,
        }
    }
    @panic("an unresolved site without a failure");
}
