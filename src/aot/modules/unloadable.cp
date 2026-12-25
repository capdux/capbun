// Source: bun-v1.5.0 src/aot/modules/unloadable.rs | Eco: decouple

import load_proj from "../load/project.cp";
import load_sources from "../load/sources.cp";
import mod_interop from "./interop.cp";

pub const FileId = load_proj.FileId;
pub const SourceKind = load_sources.SourceKind;
pub const ImportPhase = mod_interop.ImportPhase;
pub const ModuleKind = mod_interop.ModuleKind;

pub const Atom = u32;
pub const ExportId = u32;
pub const ExportSpecId = u32;
pub const ImportId = u32;
pub const ExprId = u32;
pub const SymbolId = u32;
pub const NO_STAR_PLACE: u32 = 0xFFFF_FFFF;
pub const U32_MAX: u32 = 0xFFFF_FFFF;

pub union(enum) ModuleRef {
    File: FileId,
    Other: void,
    fn eql(other: ModuleRef): bool { return std.meta.eql(_, other); }
}

pub enum CodeFailure: u8 { ModuleNotFound = 0, CompilerRefusal = 1, Other = 2, }
pub enum FailureEffect: u8 { StopsBuild = 0, ThrowsAtLoad = 1, Ignored = 2, }
pub union(enum) SitePart {
    Specifier: void,
    Name: u32,
    Default: void,
    fn eql(other: SitePart): bool { return std.meta.eql(_, other); }
}

pub struct FailureOrder { site: u32, part: SitePart, }
pub struct ExportStatement { export_name: Atom, specifier: Atom, }
pub struct UnresolvedInfo { specifier: Atom, reason: CodeFailure, }
pub struct NotAProgramInfo { is_loaded_at_start: bool, is_silent: bool, }
pub struct MissingExportInfo { exporter: ModuleRef, name: Atom, }
pub struct MayBeAbsentInfo { exporter: ModuleRef, name: Atom, asked_by: ExportStatement?, }
pub union(enum) ModuleFailureKind {
    Unresolved: UnresolvedInfo,
    UnresolvedAtLoad: UnresolvedInfo,
    NotAProgram: NotAProgramInfo,
    ExportNotFound: MissingExportInfo,
    ExportAmbiguous: MissingExportInfo,
    ExportMayBeAbsent: MayBeAbsentInfo,
}

pub union(enum) ImportSiteKind {
    Import: ImportId,
    ExportFrom: ExportId,
    ExportStar: u32,
    ImportCall: ExprId,
    Require: ExprId,
    ImportMetaRequire: ExprId,
    RequireResolve: ExprId,
    ImportMetaResolve: ExprId,
    JsxRuntime: void,
    JsxPackage: void,
    Other: void,
    fn isJsx(): bool {
        return switch (_) {
            .JsxRuntime, .JsxPackage => true,
            .Import, .ExportFrom, .ExportStar, .ImportCall, .Require, .ImportMetaRequire, .RequireResolve, .ImportMetaResolve, .Other => false,
        };
    }
    fn answersPathAlone(): bool {
        return switch (_) {
            .RequireResolve, .ImportMetaResolve => true,
            .Import, .ExportFrom, .ExportStar, .ImportCall, .Require, .ImportMetaRequire, .JsxRuntime, .JsxPackage, .Other => false,
        };
    }
}

pub struct ModuleFailure {
    importer: FileId,
    site: ImportSiteKind,
    kind: ModuleFailureKind,
    fn isRefusalOfCompiler(): bool {
        return switch (_.kind) {
            .Unresolved info => info.reason == .CompilerRefusal,
            .UnresolvedAtLoad, .NotAProgram, .ExportNotFound, .ExportAmbiguous, .ExportMayBeAbsent => false,
        };
    }
    fn effect(): FailureEffect {
        return switch (_.kind) {
            .Unresolved, .ExportNotFound, .ExportAmbiguous => .StopsBuild,
            .NotAProgram info => if (info.is_loaded_at_start) .StopsBuild else .ThrowsAtLoad,
            .UnresolvedAtLoad, .ExportMayBeAbsent => .ThrowsAtLoad,
        };
    }
}

pub struct PendingFailure { order: FailureOrder, failure: ModuleFailure, }
pub struct RequiredName { exporter: ModuleRef, name: Atom, asked_by: ExportStatement?, drops_if_absent: bool, }
pub struct UnloadableModule { file: FileId, importer: FileId, order: FailureOrder, through: FileId?, }

fn lessThanUnloadable(ctx: void, a: UnloadableModule, b: UnloadableModule): bool {
    * = ctx;
    return a.file < b.file;
}

pub struct RequestDraft { target: ModuleRef, phase: ImportPhase, is_star_export: bool, star_place: u32, }
pub struct SiteRange { start: u32, end: u32, }
pub union(enum) ScannedSite { Module: ModuleRef, Candidates: SiteRange, AllModules: void, Unresolved: void, Erased: void, }
pub struct FileScanData {
    kind: ModuleKind,
    requests: std.array_list.Managed(RequestDraft),
    sites: std.array_list.Managed(ScannedSite),
    candidates: std.array_list.Managed(ModuleRef),
    spellings: std.array_list.Managed(ModuleRef),
    failures: std.array_list.Managed(PendingFailure),
    static fn init(allocator: std.mem.Allocator, kind: ModuleKind): FileScanData {
        return FileScanData{
            kind: kind,
            requests: std.array_list.Managed(RequestDraft).init(allocator),
            sites: std.array_list.Managed(ScannedSite).init(allocator),
            candidates: std.array_list.Managed(ModuleRef).init(allocator),
            spellings: std.array_list.Managed(ModuleRef).init(allocator),
            failures: std.array_list.Managed(PendingFailure).init(allocator),
        };
    }
    ~init() {
        _.requests.deinit();
        _.sites.deinit();
        _.candidates.deinit();
        _.spellings.deinit();
        _.failures.deinit();
    }
}

pub struct FilePendingFailures {
    file: FileId,
    failures: std.array_list.Managed(PendingFailure),
    ~init() { _.failures.deinit(); }
}

pub struct FileRequiredNames {
    required_names: std.array_list.Managed(RequiredName),
    ~init() { _.required_names.deinit(); }
}

pub struct NamedByMocks {
    any_file: bool,
    files: (*const std.AutoHashMap(FileId, void))?,
    fn names(file: FileId): bool {
        if (_.any_file) return true;
        if (set := _.files) return set.contains(file);
        return false;
    }
}

pub struct UnloadableView {
    ctx: *!?,
    file_count: usize,
    compiled_files: []const FileId,
    entry_points: []const FileId,
    written_entry_point_count: usize,
    runs_tests: bool,
    mocks_any_module: bool,
    typescript_drops_absent_exports: bool,
    source_kind_fn: *const fn (*!?, FileId): SourceKind,
    is_text_entry_fn: *const fn (*!?, FileId): bool,
    is_computed_entry_fn: *const fn (*!?, FileId): bool,
    is_js_fn: *const fn (*!?, FileId): bool,
    import_sites_fn: *const fn (*!?, FileId): []const ImportSiteKind,
    is_load_found_late_fn: *const fn (*!?, FileId, ExprId): bool,
    has_analysis_errors_fn: *const fn (*!?, FileId): bool,
    has_live_top_level_await_fn: *const fn (*!?, FileId): bool,
    has_parse_failure_fn: *const fn (*!?, FileId): bool,
    has_refused_at_fn: *const fn (*!?, FileId): bool,
    is_language_assumed_fn: *const fn (*!?, FileId): bool,
    find_failing_export_stmt_fn: *const fn (*!?, FileId, FailureOrder, ImportSiteKind): ExportStatement?,
    find_mocked_files_fn: *const fn (*!?, std.mem.Allocator): (std.AutoHashMap(FileId, void))!std.mem.Allocator.Error,
}

pub fn failsLoad(pending: PendingFailure, takes_link_failures: bool): bool {
    const found_at_load: bool = switch (pending.failure.kind) {
        .Unresolved, .NotAProgram => true,
        .ExportNotFound, .ExportAmbiguous => takes_link_failures,
        .UnresolvedAtLoad, .ExportMayBeAbsent => false,
    };
    return found_at_load && !pending.failure.isRefusalOfCompiler() && pending.failure.effect() == .StopsBuild;
}

pub fn findMissingName(kind: ModuleFailureKind): RequiredName? {
    return switch (kind) {
        .ExportNotFound info => RequiredName{ exporter: info.exporter, name: info.name, asked_by: null, drops_if_absent: false },
        .ExportAmbiguous info => RequiredName{ exporter: info.exporter, name: info.name, asked_by: null, drops_if_absent: false },
        .Unresolved, .UnresolvedAtLoad, .NotAProgram, .ExportMayBeAbsent => null,
    };
}

pub fn kindThrownAtLoad(kind: ModuleFailureKind, build_says_nothing: bool, asked_by: ExportStatement?): ModuleFailureKind {
    return switch (kind) {
        .Unresolved info => ModuleFailureKind{ UnresolvedAtLoad: info },
        .NotAProgram info => ModuleFailureKind{
            NotAProgram: NotAProgramInfo{
                is_loaded_at_start: false,
                is_silent: info.is_silent || build_says_nothing,
            },
        },
        .ExportNotFound info => ModuleFailureKind{
            ExportMayBeAbsent: MayBeAbsentInfo{
                exporter: info.exporter,
                name: info.name,
                asked_by: asked_by,
            },
        },
        .ExportAmbiguous info => ModuleFailureKind{
            ExportMayBeAbsent: MayBeAbsentInfo{
                exporter: info.exporter,
                name: info.name,
                asked_by: asked_by,
            },
        },
        .UnresolvedAtLoad, .ExportMayBeAbsent => kind,
    };
}

fn findScan(scans: []const FileScanData?, file: FileId): (*const FileScanData)? {
    if ((file as usize) >= scans.len) return null;
    if (scans[file as usize] != null) return &(scans[file as usize].?);
    return null;
}

pub fn findLoadFailure(scans: []const FileScanData?, file: FileId): FailureOrder? {
    if ((file as usize) >= scans.len) return null;
    if (scans[file as usize] == null) return null;
    const scan = &(scans[file as usize].?);
    if (scan.kind != .SourceText) return null;
    for (pending of scan.failures.items) { if (failsLoad(pending, false)) return pending.order; }
    return null;
}

pub fn isUnloadable(unloadable: []const UnloadableModule, file: FileId): bool {
    let lo: usize = 0;
    let hi: usize = unloadable.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (unloadable[mid].file < file) {
            lo = mid + 1;
        } else { hi = mid; }
    }
    return lo < unloadable.len && unloadable[lo].file == file;
}

fn isFoundLate(view: *const UnloadableView, file: FileId, kind: ImportSiteKind): bool {
    return switch (kind) {
        .Require call => view.is_load_found_late_fn(view.ctx, file, call),
        .RequireResolve call => view.is_load_found_late_fn(view.ctx, file, call),
        .Import, .ExportFrom, .ExportStar, .ImportCall, .ImportMetaRequire, .ImportMetaResolve, .JsxRuntime, .JsxPackage, .Other => false,
    };
}

fn listWrittenEntryPoints(allocator: std.mem.Allocator, view: *const UnloadableView): (std.array_list.Managed(FileId))! {
    let out = std.array_list.Managed(FileId).init(allocator);
    errdefer out.deinit();
    for (file of view.entry_points) {
        if (!view.is_text_entry_fn(view.ctx, file) && !view.is_computed_entry_fn(view.ctx, file)) { out.append(file)?; }
    }
    return move out;
}

fn findModulesLoadedAtStart(allocator: std.mem.Allocator, view: *const UnloadableView, scans: []const FileScanData?): (std.array_list.Managed(bool))! {
    let given = std.AutoHashMap(FileId, void).init(allocator);
    defer given.deinit();
    const limit = if (view.written_entry_point_count < view.entry_points.len) view.written_entry_point_count else view.entry_points.len;
    let i: usize = 0;
    while (i < limit) : (i += 1) {
        given.put(view.entry_points[i], {})?;
    }
    let pending = listWrittenEntryPoints(allocator, view)?;
    defer pending.deinit();
    let w: usize = 0;
    for (f of pending.items) {
        if (given.contains(f)) {
            pending.items[w] = f;
            w += 1;
        }
    }
    pending.items.len = w;
    let reached = std.array_list.Managed(bool).init(allocator);
    errdefer reached.deinit();
    reached.appendNTimes(false, view.file_count)?;
    while (pending.items.len > 0) {
        const file = pending.pop().?;
        if (reached.items[file as usize]) continue;
        reached.items[file as usize] = true;
        if ((file as usize) < scans.len && scans[file as usize] != null) {
            for (req of scans[file as usize].?.requests.items) {
                switch (req.target) {
                    .File target => pending.append(target)?,
                    .Other => {},
                }
            }
        }
    }
    return move reached;
}

pub fn findFilesThatSitesName(allocator: std.mem.Allocator, view: *const UnloadableView, scans: []const FileScanData?): (std.array_list.Managed(bool))! {
    let pending = listWrittenEntryPoints(allocator, view)?;
    defer pending.deinit();
    let reached = std.array_list.Managed(bool).init(allocator);
    errdefer reached.deinit();
    reached.appendNTimes(false, view.file_count)?;
    while (pending.items.len > 0) {
        const file = pending.pop().?;
        if (reached.items[file as usize]) continue;
        reached.items[file as usize] = true;
        if ((file as usize) >= scans.len || scans[file as usize] == null) continue;
        const answers = scans[file as usize].?.sites.items;
        const written = view.import_sites_fn(view.ctx, file);
        const n = if (answers.len < written.len) answers.len else written.len;
        let i: usize = 0;
        while (i < n) : (i += 1) {
            switch (answers[i]) {
                .Module mod => {
                    switch (mod) {
                        .File target => {
                            if (!written[i].answersPathAlone() && !isFoundLate(view, file, written[i])) { pending.append(target)?; }
                        },
                        .Other => {},
                    }
                },
                .Candidates, .AllModules, .Unresolved, .Erased => {},
            }
        }
    }
    return move reached;
}

fn mayFailWhereLoaded(view: *const UnloadableView, is_named_by_sites: []const bool, file: FileId): bool {
    return view.source_kind_fn(view.ctx, file) == .Program
        && (view.runs_tests || !is_named_by_sites[file as usize]);
}

fn lacksJsxModule(pending: PendingFailure): bool {
    const is_unresolved = switch (pending.failure.kind) {
        .Unresolved => true,
        .UnresolvedAtLoad, .NotAProgram, .ExportNotFound, .ExportAmbiguous, .ExportMayBeAbsent => false,
    };
    return is_unresolved && pending.failure.site.isJsx();
}

fn dropTargetsOfRefusedNames(allocator: std.mem.Allocator, view: *const UnloadableView, scans: []FileScanData?)! {
    if (view.runs_tests) return;
    let refusing = std.array_list.Managed(FileId).init(allocator);
    defer refusing.deinit();
    for (file of view.compiled_files) {
        if ((file as usize) >= scans.len || scans[file as usize] == null) continue;
        for (p of scans[file as usize].?.failures.items) {
            if (p.failure.isRefusalOfCompiler()) {
                refusing.append(file)?;
                break;
            }
        }
    }
    if (refusing.items.len == 0) return;
    let is_written = findFilesThatSitesName(allocator, view, scans)?;
    defer is_written.deinit();
    for (file of refusing.items) {
        if (is_written.items[file as usize]) continue;
        if (*scan := scans[file as usize]) {
            for (*p of scan.failures.items) {
                if (p.failure.isRefusalOfCompiler()) {
                    switch (p.failure.kind) {
                        .Unresolved info => {
                            p.failure.kind = ModuleFailureKind{
                                Unresolved: UnresolvedInfo{ specifier: info.specifier, reason: .ModuleNotFound },
                            };
                        },
                        .UnresolvedAtLoad, .NotAProgram, .ExportNotFound, .ExportAmbiguous, .ExportMayBeAbsent => {},
                    }
                }
            }
        }
    }
}

pub fn letLateCommonJsFilesFailAtLoad(allocator: std.mem.Allocator, view: *const UnloadableView, scans: []FileScanData?)! {
    dropTargetsOfRefusedNames(allocator, view, scans)?;
    let lacking = std.array_list.Managed(FileId).init(allocator);
    defer lacking.deinit();
    for (file of view.compiled_files) {
        if ((file as usize) >= scans.len || scans[file as usize] == null) continue;
        const scan = &(scans[file as usize].?);
        if (scan.kind != .CommonJs) continue;
        for (p of scan.failures.items) {
            if (lacksJsxModule(p)) {
                lacking.append(file)?;
                break;
            }
        }
    }
    if (lacking.items.len == 0) return;
    let is_written = findFilesThatSitesName(allocator, view, scans)?;
    defer is_written.deinit();
    for (file of lacking.items) {
        if (is_written.items[file as usize] && !view.runs_tests) continue;
        if (*scan := scans[file as usize]) {
            for (*p of scan.failures.items) {
                if (lacksJsxModule(p.*)) {
                    switch (p.failure.kind) {
                        .Unresolved info => {
                            p.failure.kind = ModuleFailureKind{ UnresolvedAtLoad: info };
                        },
                        .UnresolvedAtLoad, .NotAProgram, .ExportNotFound, .ExportAmbiguous, .ExportMayBeAbsent => {},
                    }
                }
            }
        }
    }
}

fn letFilesWithFoldErrorsFailAtLoad(allocator: std.mem.Allocator, view: *const UnloadableView, scans: []FileScanData?)! {
    let refused = std.array_list.Managed(FileId).init(allocator);
    defer refused.deinit();
    for (file of view.compiled_files) {
        if (view.has_analysis_errors_fn(view.ctx, file)) { refused.append(file)?; }
    }
    if (refused.items.len == 0) return;
    let is_named = findFilesThatSitesName(allocator, view, scans)?;
    defer is_named.deinit();
    for (file of refused.items) {
        if ((file as usize) >= scans.len || scans[file as usize] == null) continue;
        if (scans[file as usize].?.kind != .SourceText) continue;
        if (!mayFailWhereLoaded(view, is_named.items, file)) continue;
        if (findLoadFailure(scans, file) != null) continue;
        if (*scan := scans[file as usize]) {
            scan.failures.append(PendingFailure{
                order: FailureOrder{ site: U32_MAX, part: SitePart{ Specifier: {} } },
                failure: ModuleFailure{
                    importer: file,
                    site: ImportSiteKind{ ExportFrom: 0 },
                    kind: ModuleFailureKind{ NotAProgram: NotAProgramInfo{ is_loaded_at_start: true, is_silent: true } },
                },
            })?;
        }
    }
}

fn addTransitiveImporters(
    allocator: std.mem.Allocator,
    view: *const UnloadableView,
    scans: []const FileScanData?,
    named_by_mocks: NamedByMocks,
    is_found: []bool,
    found: *std.array_list.Managed(UnloadableModule),
)! {
    let importers = std.array_list.Managed(std.array_list.Managed(FileId)).init(allocator);
    defer {
        for (*list of importers.items) { list.deinit(); }
        importers.deinit();
    }
    let idx: usize = 0;
    while (idx < is_found.len) : (idx += 1) { importers.append(std.array_list.Managed(FileId).init(allocator))?; }
    for (file of view.compiled_files) {
        if ((file as usize) >= scans.len || scans[file as usize] == null) continue;
        for (req of scans[file as usize].?.requests.items) {
            switch (req.target) {
                .File target => importers.items[target as usize].append(file)?,
                .Other => {},
            }
        }
    }
    let next: usize = 0;
    while (next < found.items.len) : (next += 1) {
        const mod = found.items[next];
        const may_be_replaced = view.runs_tests
            && view.source_kind_fn(view.ctx, mod.file) == .Program
            && named_by_mocks.names(mod.file);
        if (may_be_replaced) continue;
        for (imp of importers.items[mod.file as usize].items) {
            if (!is_found[imp as usize]) {
                is_found[imp as usize] = true;
                found.append(UnloadableModule{ file: imp, importer: mod.importer, order: mod.order, through: mod.file, })?;
            }
        }
    }
}

fn isRefusedData(view: *const UnloadableView, file: FileId): bool {
    return view.has_parse_failure_fn(view.ctx, file) && view.has_refused_at_fn(view.ctx, file);
}

fn isRefusedText(view: *const UnloadableView, scans: []const FileScanData?, file: FileId): bool {
    const is_mod = (file as usize) < scans.len && scans[file as usize] != null && scans[file as usize].?.kind == .SourceText;
    return view.has_parse_failure_fn(view.ctx, file) || (is_mod && view.has_analysis_errors_fn(view.ctx, file));
}

fn countPrecedingRequests(allocator: std.mem.Allocator, view: *const UnloadableView, scans: []const FileScanData?, file: FileId): (usize?)! {
    if ((file as usize) >= scans.len || scans[file as usize] == null) return null;
    if (isRefusedText(view, scans, file)) return @as(usize, 0);
    const scan = &(scans[file as usize].?);
    let refused: usize? = null;
    let ri: usize = 0;
    while (ri < scan.requests.items.len) : (ri += 1) {
        switch (scan.requests.items[ri].target) {
            .File target => {
                if (isRefusedText(view, scans, target)) {
                    refused = ri;
                    break;
                }
            },
            .Other => {},
        }
    }
    let first_opt: PendingFailure? = null;
    for (p of scan.failures.items) {
        if (failsLoad(p, false)) {
            first_opt = p;
            break;
        }
    }
    const first = first_opt ?? return refused;
    const is_unresolved = switch (first.failure.kind) {
        .Unresolved => true,
        .UnresolvedAtLoad, .NotAProgram, .ExportNotFound, .ExportAmbiguous, .ExportMayBeAbsent => false,
    };
    if (!is_unresolved) return @as(usize, 0);
    let targets = std.array_list.Managed(ModuleRef).init(allocator);
    defer targets.deinit();
    const sites = view.import_sites_fn(view.ctx, file);
    const limit_a = first.order.site as usize;
    const limit_b = if (sites.len < scan.sites.items.len) sites.len else scan.sites.items.len;
    const limit = if (limit_a < limit_b) limit_a else limit_b;
    let si: usize = 0;
    while (si < limit) : (si += 1) {
        const is_static_req = switch (sites[si]) {
            .Import, .ExportFrom, .ExportStar => true,
            .ImportCall, .Require, .ImportMetaRequire, .RequireResolve, .ImportMetaResolve, .JsxRuntime, .JsxPackage, .Other => false,
        };
        if (!is_static_req) continue;
        switch (scan.sites.items[si]) {
            .Module target => targets.append(target)?,
            .Candidates, .AllModules, .Unresolved, .Erased => {},
        }
    }
    let unresolved = scan.requests.items.len;
    let qi: usize = 0;
    while (qi < scan.requests.items.len) : (qi += 1) {
        let in_targets = false;
        for (t of targets.items) {
            if (t.eql(scan.requests.items[qi].target)) {
                in_targets = true;
                break;
            }
        }
        if (!in_targets) {
            unresolved = qi;
            break;
        }
    }
    if (r := refused) { return if (r < unresolved) r else unresolved; }
    return unresolved;
}

fn collectCommonJsRunFirst(
    allocator: std.mem.Allocator,
    view: *const UnloadableView,
    scans: []const FileScanData?,
    root: FileId,
): (std.array_list.Managed(FileId))! {
    let made = std.array_list.Managed(FileId).init(allocator);
    errdefer made.deinit();
    let loaded = std.array_list.Managed(FileId).init(allocator);
    defer loaded.deinit();
    loaded.append(root)?;
    let seen = std.AutoHashMap(FileId, void).init(allocator);
    defer seen.deinit();
    seen.put(root, {})?;
    let next: usize = 0;
    while (next < loaded.items.len) : (next += 1) {
        const file = loaded.items[next];
        if ((file as usize) >= scans.len || scans[file as usize] == null) continue;
        const requests = scans[file as usize].?.requests.items;
        const count_opt = countPrecedingRequests(allocator, view, scans, file)?;
        const count = count_opt ?? requests.len;
        let ri: usize = 0;
        while (ri < count && ri < requests.len) : (ri += 1) {
            const req = requests[ri];
            const target: FileId = switch (req.target) { .File f => f, .Other => continue, };
            if (req.phase != .Evaluation || seen.contains(target)) continue;
            seen.put(target, {})?;
            if ((target as usize) < scans.len && scans[target as usize] != null) {
                const k = scans[target as usize].?.kind;
                if (k == .CommonJs) {
                    made.append(target)?;
                } else if (k == .SourceText) { loaded.append(target)?; }
            }
        }
    }
    return move made;
}

struct RequireOnlyFilter {
    required: std.AutoHashMap(FileId, void),
    imported: std.AutoHashMap(FileId, void),
    requires_any_only: bool,
    ~init() {
        _.required.deinit();
        _.imported.deinit();
    }
    fn matches(file: FileId): bool { return !_.imported.contains(file) && (_.requires_any_only || _.required.contains(file)); }
}

fn buildRequireOnlyFilter(allocator: std.mem.Allocator, view: *const UnloadableView, scans: []const FileScanData?): RequireOnlyFilter! {
    let required = std.AutoHashMap(FileId, void).init(allocator);
    errdefer required.deinit();
    let imported = std.AutoHashMap(FileId, void).init(allocator);
    errdefer imported.deinit();
    let requires_any = false;
    let imports_any = false;
    for (file of view.compiled_files) {
        if ((file as usize) >= scans.len || scans[file as usize] == null) continue;
        const scan = &(scans[file as usize].?);
        const sites = view.import_sites_fn(view.ctx, file);
        const n = if (sites.len < scan.sites.items.len) sites.len else scan.sites.items.len;
        let i: usize = 0;
        while (i < n) : (i += 1) {
            const is_req = switch (sites[i]) {
                .Require, .ImportMetaRequire => true,
                .Import, .ExportFrom, .ExportStar, .ImportCall, .RequireResolve, .ImportMetaResolve, .JsxRuntime, .JsxPackage, .Other => false,
            };
            const is_imp = switch (sites[i]) {
                .ImportCall => true,
                .Import, .ExportFrom, .ExportStar, .Require, .ImportMetaRequire, .RequireResolve, .ImportMetaResolve, .JsxRuntime, .JsxPackage, .Other => false,
            };
            if (!is_req && !is_imp) continue;
            switch (scan.sites.items[i]) {
                .Module mod => {
                    switch (mod) {
                        .File t => {
                            if (is_req) required.put(t, {})? else imported.put(t, {})?;
                        },
                        .Other => {},
                    }
                },
                .Candidates range => {
                    if (!view.runs_tests) {
                        let s: usize = range.start as usize;
                        const end: usize = range.end as usize;
                        while (s < end && s < scan.spellings.items.len) : (s += 1) {
                            switch (scan.spellings.items[s]) {
                                .File t => {
                                    if (is_req) required.put(t, {})? else imported.put(t, {})?;
                                },
                                .Other => {},
                            }
                        }
                    }
                },
                .AllModules => {
                    if (!view.runs_tests) { if (is_req) requires_any = true else imports_any = true; }
                },
                .Unresolved, .Erased => {},
            }
        }
    }
    return RequireOnlyFilter{ required: move required, imported: move imported, requires_any_only: requires_any && !imports_any, };
}

fn findMockableRequests(
    allocator: std.mem.Allocator,
    view: *const UnloadableView,
    scans: []const FileScanData?,
    named_by_mocks: NamedByMocks,
    module: UnloadableModule,
): (std.array_list.Managed(FileId))! {
    if (named_by_mocks.any_file) return std.array_list.Managed(FileId).init(allocator);
    const set = named_by_mocks.files ?? return std.array_list.Managed(FileId).init(allocator);
    if (!view.runs_tests || set.count() == 0) return std.array_list.Managed(FileId).init(allocator);
    const through = module.through ?? return std.array_list.Managed(FileId).init(allocator);
    if (!isRefusedText(view, scans, through)) return std.array_list.Managed(FileId).init(allocator);
    if ((module.file as usize) >= scans.len || scans[module.file as usize] == null) return std.array_list.Managed(FileId).init(allocator);
    let out = std.array_list.Managed(FileId).init(allocator);
    errdefer out.deinit();
    for (req of scans[module.file as usize].?.requests.items) {
        const target: FileId = switch (req.target) { .File f => f, .Other => continue, };
        const is_mod = (target as usize) < scans.len && scans[target as usize] != null && scans[target as usize].?.kind == .SourceText;
        if (is_mod && named_by_mocks.names(target) && !view.has_live_top_level_await_fn(view.ctx, target)) { out.append(target)?; }
    }
    return move out;
}

fn containsFile(slice: []const FileId, file: FileId): bool {
    for (f of slice) { if (f == file) return true; }
    return false;
}

fn limitUnloadableRequests(allocator: std.mem.Allocator, scan: *FileScanData, through: FileId?, run_first: []const FileId, mockable: []const FileId)! {
    let is_first = true;
    let kept = std.array_list.Managed(RequestDraft).init(allocator);
    errdefer kept.deinit();
    for (f of run_first) {
        kept.append(RequestDraft{
            target: ModuleRef{ File: f },
            phase: .Evaluation,
            is_star_export: false,
            star_place: NO_STAR_PLACE,
        })?;
    }
    for (req of scan.requests.items) {
        let is_mock_defer = false;
        switch (req.target) {
            .File f => {
                const is_through = through != null && through.? == f;
                if (containsFile(mockable, f) && !is_through && req.phase == .Evaluation) {
                    kept.append(RequestDraft{ target: req.target, phase: .Defer, is_star_export: false, star_place: NO_STAR_PLACE, })?;
                    is_mock_defer = true;
                }
            },
            .Other => {},
        }
        if (is_mock_defer) continue;
        const leads_to_failure = if (t := through) req.target.eql(ModuleRef{ File: t }) else false;
        if (leads_to_failure && is_first) {
            is_first = false;
            kept.append(req)?;
        }
    }
    scan.requests.deinit();
    scan.requests = move kept;
    scan.candidates.items.len = 0;
    scan.spellings.items.len = 0;
    for (*s of scan.sites.items) {
        s.* = ScannedSite{ Erased: {} };
    }
}

fn findRefusedDataImporters(
    allocator: std.mem.Allocator,
    view: *const UnloadableView,
    scans: []const FileScanData?,
    unloadable: []const UnloadableModule,
): (std.array_list.Managed(UnloadableModule))! {
    if (view.runs_tests) return std.array_list.Managed(UnloadableModule).init(allocator);
    let found = std.array_list.Managed(UnloadableModule).init(allocator);
    errdefer found.deinit();
    for (file of view.compiled_files) {
        if (isRefusedData(view, file)) {
            found.append(UnloadableModule{
                file: file,
                importer: file,
                order: FailureOrder{ site: 0, part: SitePart{ Specifier: {} } },
                through: null,
            })?;
        }
    }
    const data_count = found.items.len;
    if (data_count == 0) {
        found.deinit();
        return std.array_list.Managed(UnloadableModule).init(allocator);
    }
    let is_found = std.array_list.Managed(bool).init(allocator);
    defer is_found.deinit();
    is_found.appendNTimes(false, view.file_count)?;
    for (m of unloadable) { is_found.items[m.file as usize] = true; }
    for (m of found.items) { is_found.items[m.file as usize] = true; }
    let empty_mocks = std.AutoHashMap(FileId, void).init(allocator);
    defer empty_mocks.deinit();
    const mocks = NamedByMocks{ any_file: false, files: &empty_mocks };
    addTransitiveImporters(allocator, view, scans, mocks, is_found.items, &found)?;
    let loaded_at_start = findModulesLoadedAtStart(allocator, view, scans)?;
    defer loaded_at_start.deinit();
    let out = std.array_list.Managed(UnloadableModule).init(allocator);
    errdefer out.deinit();
    let i = data_count;
    while (i < found.items.len) : (i += 1) {
        if (!loaded_at_start.items[found.items[i].file as usize]) { out.append(found.items[i])?; }
    }
    found.deinit();
    return move out;
}

pub fn findUnloadableModules(allocator: std.mem.Allocator, view: *const UnloadableView, scans: []FileScanData?): (std.array_list.Managed(UnloadableModule))! {
    letFilesWithFoldErrorsFailAtLoad(allocator, view, scans)?;
    let found = std.array_list.Managed(UnloadableModule).init(allocator);
    errdefer found.deinit();
    for (file of view.compiled_files) {
        if (order := findLoadFailure(scans, file)) {
            found.append(UnloadableModule{ file: file, importer: file, order: order, through: null, })?;
        }
    }
    let refused_data = findRefusedDataImporters(allocator, view, scans, found.items)?;
    defer refused_data.deinit();
    if (found.items.len == 0 && refused_data.items.len == 0) {
        found.deinit();
        return std.array_list.Managed(UnloadableModule).init(allocator);
    }
    let is_found = std.array_list.Managed(bool).init(allocator);
    defer is_found.deinit();
    is_found.appendNTimes(false, view.file_count)?;
    for (m of found.items) { is_found.items[m.file as usize] = true; }
    let mocked_set = std.AutoHashMap(FileId, void).init(allocator);
    defer mocked_set.deinit();
    let named_by_mocks = NamedByMocks{ any_file: false, files: &mocked_set };
    if (view.runs_tests && !view.mocks_any_module) {
        let computed = view.find_mocked_files_fn(view.ctx, allocator)?;
        mocked_set.deinit();
        mocked_set = move computed;
        named_by_mocks = NamedByMocks{ any_file: false, files: &mocked_set };
    } else if (view.runs_tests) {
        named_by_mocks = NamedByMocks{ any_file: true, files: null };
    }
    addTransitiveImporters(allocator, view, scans, named_by_mocks, is_found.items, &found)?;
    let is_named = std.array_list.Managed(bool).init(allocator);
    defer is_named.deinit();
    is_named.appendNTimes(false, view.file_count)?;
    for (file of view.compiled_files) {
        if ((file as usize) >= scans.len || scans[file as usize] == null) continue;
        for (site of scans[file as usize].?.sites.items) {
            switch (site) {
                .Module mod => {
                    switch (mod) {
                        .File target => { is_named.items[target as usize] = true; },
                        .Other => {},
                    }
                },
                .Candidates, .AllModules, .Unresolved, .Erased => {},
            }
        }
    }
    let loaded_at_start = findModulesLoadedAtStart(allocator, view, scans)?;
    defer loaded_at_start.deinit();
    if (!view.runs_tests) {
        let w: usize = 0;
        for (m of found.items) {
            if (!loaded_at_start.items[m.file as usize] && !loaded_at_start.items[m.importer as usize]) {
                found.items[w] = m;
                w += 1;
            }
        }
        found.items.len = w;
    }
    let req_filter = buildRequireOnlyFilter(allocator, view, scans)?;
    let run_first_map = std.AutoHashMap(FileId, std.array_list.Managed(FileId)).init(allocator);
    defer {
        let it = run_first_map.valueIterator();
        while (list := it.next()) { list.deinit(); }
        run_first_map.deinit();
    }
    for (m of found.items) {
        if (req_filter.matches(m.file) && !run_first_map.contains(m.file)) {
            let list = collectCommonJsRunFirst(allocator, view, scans, m.file)?;
            run_first_map.put(m.file, move list)?;
        }
    }
    for (m of refused_data.items) {
        if (req_filter.matches(m.file) && !run_first_map.contains(m.file)) {
            let list = collectCommonJsRunFirst(allocator, view, scans, m.file)?;
            run_first_map.put(m.file, move list)?;
        }
    }
    for (m of refused_data.items) {
        let in_found = false;
        for (fm of found.items) {
            if (fm.file == m.file) {
                in_found = true;
                break;
            }
        }
        if (in_found) continue;
        if (*scan := scans[m.file as usize]) {
            const rf: []const FileId = if (list := run_first_map.get(m.file)) list.items else [];
            limitUnloadableRequests(allocator, scan, m.through, rf, [])?;
        }
    }
    let mockables = std.array_list.Managed(std.array_list.Managed(FileId)).init(allocator);
    defer {
        for (*ml of mockables.items) { ml.deinit(); }
        mockables.deinit();
    }
    for (m of found.items) {
        let ml = findMockableRequests(allocator, view, scans, named_by_mocks, m)?;
        mockables.append(move ml)?;
    }
    let mi: usize = 0;
    while (mi < found.items.len) : (mi += 1) {
        const m = found.items[mi];
        const build_says_nothing = !is_named.items[m.file as usize] || !view.is_language_assumed_fn(view.ctx, m.file);
        if (*scan := scans[m.file as usize]) {
            const rf: []const FileId = if (list := run_first_map.get(m.file)) list.items else [];
            limitUnloadableRequests(allocator, scan, m.through, rf, mockables.items[mi].items)?;
            for (*p of scan.failures.items) {
                if (failsLoad(p.*, false)) { p.failure.kind = kindThrownAtLoad(p.failure.kind, build_says_nothing, null); }
            }
        }
    }
    const empty_ctx: void = undefined;
    std.sort.pdq(UnloadableModule, found.items, empty_ctx, lessThanUnloadable);
    return move found;
}

pub fn letUnlinkableModulesFailAtLoad(
    allocator: std.mem.Allocator,
    view: *const UnloadableView,
    scans: []const FileScanData?,
    is_named_by_sites: []const bool,
    pending: []FilePendingFailures,
    imports: []FileRequiredNames,
    named_by_mocks: NamedByMocks,
    unloadable: *std.array_list.Managed(UnloadableModule),
)! {
    let found = std.array_list.Managed(UnloadableModule).init(allocator);
    defer found.deinit();
    const count = if (pending.len < imports.len) pending.len else imports.len;
    let i: usize = 0;
    while (i < count) : (i += 1) {
        const file = pending[i].file;
        if (pending[i].failures.items.len == 0 || isUnloadable(unloadable.items, file) || !mayFailWhereLoaded(view, is_named_by_sites, file)) {
            continue;
        }
        if ((file as usize) >= scans.len || scans[file as usize] == null) continue;
        const kind = scans[file as usize].?.kind;
        if (kind == .CommonJs) {
            let w: usize = 0;
            for (p of pending[i].failures.items) {
                if (findMissingName(p.failure.kind) == null) {
                    pending[i].failures.items[w] = p;
                    w += 1;
                }
            }
            pending[i].failures.items.len = w;
            continue;
        }
        if (kind != .SourceText) continue;
        let first_idx: usize? = null;
        let fi: usize = 0;
        while (fi < pending[i].failures.items.len) : (fi += 1) {
            if (failsLoad(pending[i].failures.items[fi], true)) {
                first_idx = fi;
                break;
            }
        }
        const fidx = first_idx ?? continue;
        const first_p = pending[i].failures.items[fidx];
        const asked_by = view.find_failing_export_stmt_fn(view.ctx, first_p.failure.importer, first_p.order, first_p.failure.site);
        if (missing := findMissingName(first_p.failure.kind)) {
            imports[i].required_names.append(RequiredName{
                exporter: missing.exporter,
                name: missing.name,
                asked_by: asked_by,
                drops_if_absent: false,
            })?;
        }
        pending[i].failures.items[fidx].failure.kind = kindThrownAtLoad(first_p.failure.kind, true, asked_by);
        found.append(UnloadableModule{ file: file, importer: file, order: first_p.order, through: null, })?;
    }
    if (found.items.len == 0) return;
    let is_found = std.array_list.Managed(bool).init(allocator);
    defer is_found.deinit();
    is_found.appendNTimes(false, view.file_count)?;
    for (m of unloadable.items) { is_found.items[m.file as usize] = true; }
    for (m of found.items) { is_found.items[m.file as usize] = true; }
    addTransitiveImporters(allocator, view, scans, named_by_mocks, is_found.items, &found)?;
    unloadable.appendSlice(found.items)?;
    const empty_ctx: void = undefined;
    std.sort.pdq(UnloadableModule, unloadable.items, empty_ctx, lessThanUnloadable);
}

pub fn dropErrorsOfUnloadableModules(pending: []FilePendingFailures, unloadable: []const UnloadableModule) {
    for (*entry of pending) {
        if (isUnloadable(unloadable, entry.file)) {
            let w: usize = 0;
            for (p of entry.failures.items) {
                if (p.failure.effect() != .StopsBuild) {
                    entry.failures.items[w] = p;
                    w += 1;
                }
            }
            entry.failures.items.len = w;
        }
    }
}
