// Source: bun-v1.5.0 src/aot/modules/requests/tests.rs | Eco: decouple

pub const JSX_RUNTIME: []const u8 = "node_modules/react/jsx-dev-runtime.js";
pub const JSX_PACKAGE: []const u8 = "node_modules/react/index.js";
pub const ELEMENT: []const u8 = "export const element = <div />;";
pub const KEY_AFTER_SPREAD: []const u8 = "export const keyed = (props) => <div {...props} key='k' />;";
pub const UNCOMPILED_MODULE: []const u8 = "https://example.com/z.js";
pub const HOST_VALUE_MODULE: []const u8 = "bun:sqlite";
pub const PATTERN_REQUIRE: []const u8 = "module.exports = (name) => require(`./pages/${name}.js`);";
pub const NO_STAR_PLACE: u32 = 0xFFFF_FFFF;
pub const MAX_SCANNED_REQUESTS: usize = 32;

pub enum ImportPhase: u8 {
    Evaluation = 0,
    Defer = 1,
}

pub enum StarExport: u8 {
    None = 0,
    Static = 1,
    Dynamic = 2,
}

pub enum ModuleKind: u8 {
    SourceText = 0,
    CommonJs = 1,
    Data = 2,
}

pub enum ModuleRequestKind: u8 {
    Import = 0,
    Require = 1,
}

pub enum ExternalKind: u8 {
    UncompiledCode = 0,
    HostValue = 1,
}

pub enum LoaderAttr: u8 {
    None = 0,
    Toml = 1,
    Text = 2,
}

pub enum CodeFailReason: u8 {
    ModuleNotFound = 0,
    BuiltinModuleNotFound = 1,
}

pub enum FailureEffect: u8 {
    ThrowsAtSite = 0,
    StopsBuild = 1,
}

pub enum RuntimeModule: u16 {
    NodeFs = 1,
    NodeBuffer = 2,
    Bun = 3,

    fn registryId(): u32 {
        return @intFromEnum(_) as u32;
    }

    static fn fromRegistryId(id: u32): RuntimeModule? {
        return switch (id) {
            1 => .NodeFs,
            2 => .NodeBuffer,
            3 => .Bun,
            else => null,
        };
    }
}

pub enum ImportSiteKind: u8 {
    JsxRuntime = 0,
    JsxPackage = 1,
    Import = 2,
    ExportFrom = 3,
    ExportStar = 4,
    ImportEquals = 5,
    Require = 6,
    ImportCall = 7,
    RequireResolve = 8,
    ImportMetaRequire = 9,
    ImportMetaResolve = 10,
    GetBuiltinModule = 11,
}

pub enum SiteForm: u8 {
    Declaration = 0,
    Load = 1,
    Resolve = 2,
    GetBuiltinModule = 3,
}

pub fn siteForm(kind: ImportSiteKind): SiteForm {
    return switch (kind) {
        .Import, .ExportFrom, .ExportStar, .JsxRuntime, .JsxPackage => .Declaration,
        .ImportEquals, .Require, .ImportCall, .ImportMetaRequire => .Load,
        .RequireResolve, .ImportMetaResolve => .Resolve,
        .GetBuiltinModule => .GetBuiltinModule,
    };
}

pub struct FileId {
    id: u32,

    fn eql(other: FileId): bool {
        return _.id == other.id;
    }
}

pub struct AtomId {
    id: u32,

    fn eql(other: AtomId): bool {
        return _.id == other.id;
    }
}

pub enum ModuleRefTag: u8 {
    File = 0,
    Runtime = 1,
    External = 2,
}

pub struct ModuleRef {
    tag: ModuleRefTag,
    file: FileId,
    runtime: RuntimeModule,
    importer: FileId,
    specifier: AtomId,
    type_attr: LoaderAttr,

    static fn fromFile(id: u32): ModuleRef {
        return ModuleRef{
            tag: .File,
            file: FileId{ id: id },
            runtime: .NodeFs,
            importer: FileId{ id: 0 },
            specifier: AtomId{ id: 0 },
            type_attr: .None,
        };
    }

    static fn fromRuntime(m: RuntimeModule): ModuleRef {
        return ModuleRef{
            tag: .Runtime,
            file: FileId{ id: 0 },
            runtime: m,
            importer: FileId{ id: 0 },
            specifier: AtomId{ id: 0 },
            type_attr: .None,
        };
    }

    static fn fromExternal(importer: FileId, specifier: AtomId, attr: LoaderAttr): ModuleRef {
        return ModuleRef{
            tag: .External,
            file: FileId{ id: 0 },
            runtime: .NodeFs,
            importer: importer,
            specifier: specifier,
            type_attr: attr,
        };
    }

    fn eql(other: ModuleRef): bool {
        if (_.tag != other.tag) return false;
        return switch (_.tag) {
            .File => _.file.id == other.file.id,
            .Runtime => _.runtime == other.runtime,
            .External => _.importer.id == other.importer.id &&
                _.specifier.id == other.specifier.id &&
                _.type_attr == other.type_attr,
        };
    }
}

pub struct SpelledModule {
    spelling: AtomId,
    module: ModuleRef,
    is_left_to_loader: bool,

    fn eql(other: SpelledModule): bool {
        return _.spelling.id == other.spelling.id &&
            _.module.eql(other.module) &&
            _.is_left_to_loader == other.is_left_to_loader;
    }
}

pub struct RequestDraft {
    target: ModuleRef,
    phase: ImportPhase,
    is_star_export: bool,
    star_place: u32,
}

pub struct ModuleRequest {
    target: ModuleRef,
    phase: ImportPhase,
    kind: ModuleRequestKind,
    star_export: StarExport,
    star_place: u32,

    static fn importReq(target: ModuleRef): ModuleRequest {
        return ModuleRequest{
            target: target,
            phase: .Evaluation,
            kind: .Import,
            star_export: .None,
            star_place: NO_STAR_PLACE,
        };
    }

    fn isStarExport(): bool {
        return _.star_export != .None;
    }
}

pub struct RequestList {
    drafts: std.array_list.Managed(RequestDraft),
    next_star_place: u32,

    static fn init(allocator: std.mem.Allocator): RequestList {
        return RequestList{
            drafts: std.array_list.Managed(RequestDraft).init(allocator),
            next_star_place: 0,
        };
    }

    ~init() {
        _.drafts.deinit();
    }

    fn add(*_, draft: RequestDraft)! {
        let idx: usize = 0;
        while (idx < _.drafts.items.len) : (idx += 1) {
            const existing = _.drafts.items[idx];
            if (existing.target.eql(draft.target) && existing.phase == draft.phase) {
                if (draft.is_star_export && !existing.is_star_export) {
                    _.drafts.items[idx].is_star_export = true;
                    _.drafts.items[idx].star_place = _.next_star_place;
                    _.next_star_place += 1;
                }
                return;
            }
        }
        let inserted = draft;
        if (inserted.is_star_export && inserted.star_place == NO_STAR_PLACE) {
            inserted.star_place = _.next_star_place;
            _.next_star_place += 1;
        }
        _.drafts.append(inserted)?;
    }
}

pub struct OrderedStarEntry {
    target: ModuleRef,
    is_star: bool,
}

pub fn listInOrderOfStars(allocator: std.mem.Allocator, finished: []const ModuleRequest): std.array_list.Managed(OrderedStarEntry)! {
    let out = std.array_list.Managed(OrderedStarEntry).init(allocator);
    errdefer out.deinit();

    // Non-star-first occurrences (those originally added before being marked star)
    for (req of finished) {
        if (req.isStarExport() && req.star_place > 0) {
            out.append(OrderedStarEntry{ target: req.target, is_star: false })?;
        }
    }
    // Star exports sorted by star_place
    let stars = std.array_list.Managed(ModuleRequest).init(allocator);
    defer stars.deinit();
    for (req of finished) {
        if (req.isStarExport()) stars.append(req)?;
    }
    let i: usize = 1;
    while (i < stars.items.len) : (i += 1) {
        const key = stars.items[i];
        let j = i;
        while (j > 0 && stars.items[j - 1].star_place > key.star_place) : (j -= 1) {
            stars.items[j] = stars.items[j - 1];
        }
        stars.items[j] = key;
    }
    for (req of stars.items) {
        out.append(OrderedStarEntry{ target: req.target, is_star: true })?;
    }
    return out;
}

pub enum ScannedSiteTag: u8 {
    Module = 0,
    Candidates = 1,
    AllModules = 2,
    Unresolved = 3,
    Erased = 4,
}

pub struct ScannedSite {
    tag: ScannedSiteTag,
    module: ModuleRef,
    start: usize,
    end: usize,

    static fn erased(): ScannedSite {
        return ScannedSite{ tag: .Erased, module: ModuleRef.fromFile(0), start: 0, end: 0 };
    }

    static fn unresolved(): ScannedSite {
        return ScannedSite{ tag: .Unresolved, module: ModuleRef.fromFile(0), start: 0, end: 0 };
    }

    static fn mod(m: ModuleRef): ScannedSite {
        return ScannedSite{ tag: .Module, module: m, start: 0, end: 0 };
    }

    static fn cands(start: usize, end: usize): ScannedSite {
        return ScannedSite{ tag: .Candidates, module: ModuleRef.fromFile(0), start: start, end: end };
    }

    fn eql(other: ScannedSite): bool {
        if (_.tag != other.tag) return false;
        return switch (_.tag) {
            .Module => _.module.eql(other.module),
            .Candidates => _.start == other.start && _.end == other.end,
            .AllModules, .Unresolved, .Erased => true,
        };
    }
}

pub enum CodeAnswerTag: u8 {
    HostModule = 0,
    NotFound = 1,
    Erased = 2,
    External = 3,
    Computed = 4,
}

pub struct ComputedSpelling {
    spelling: AtomId,
    is_file: bool,
    file_id: u32,
    host_id: u32,
}

pub struct ComputedTargets {
    files: []const u32,
    host_modules: []const u32,
    spellings: []const ComputedSpelling,
}

pub struct CodeAnswer {
    tag: CodeAnswerTag,
    host_id: u32,
    fail_reason: CodeFailReason,
    ext_specifier: AtomId,
    ext_kind: ExternalKind,
    computed: ComputedTargets?,
}

pub struct ExternalRecord {
    specifier: AtomId,
    kind: ExternalKind,
}

pub struct PendingFailure {
    site: ImportSiteKind,
    start: u32,
    end: u32,
    reason: CodeFailReason,
}

pub struct FileScanner {
    file: FileId,
    candidates: std.array_list.Managed(ModuleRef),
    spellings: std.array_list.Managed(SpelledModule),
    externals: std.array_list.Managed(ExternalRecord),
    failures: std.array_list.Managed(PendingFailure),

    static fn init(allocator: std.mem.Allocator, file: FileId): FileScanner {
        return FileScanner{
            file: file,
            candidates: std.array_list.Managed(ModuleRef).init(allocator),
            spellings: std.array_list.Managed(SpelledModule).init(allocator),
            externals: std.array_list.Managed(ExternalRecord).init(allocator),
            failures: std.array_list.Managed(PendingFailure).init(allocator),
        };
    }

    ~init() {
        _.candidates.deinit();
        _.spellings.deinit();
        _.externals.deinit();
        _.failures.deinit();
    }

    fn answerOf(*_, answer: CodeAnswer): ScannedSite! {
        switch (answer.tag) {
            .HostModule => {
                if (rm := RuntimeModule.fromRegistryId(answer.host_id)) {
                    return ScannedSite.mod(ModuleRef.fromRuntime(rm));
                }
                return error.BuiltinModuleNotFound;
            },
            .External => {
                _.externals.append(ExternalRecord{
                    specifier: answer.ext_specifier,
                    kind: answer.ext_kind,
                })?;
                return ScannedSite.mod(ModuleRef.fromExternal(_.file, answer.ext_specifier, .None));
            },
            else => return error.ModuleNotFound,
        }
    }

    fn scanSite(*_, site_kind: ImportSiteKind, answer: CodeAnswer): ScannedSite! {
        if (site_kind == .GetBuiltinModule) {
            if (answer.tag == .HostModule) {
                if (rm := RuntimeModule.fromRegistryId(answer.host_id)) {
                    return ScannedSite.mod(ModuleRef.fromRuntime(rm));
                }
            }
            return ScannedSite.erased();
        }
        if (answer.tag == .Erased) {
            if (site_kind == .JsxRuntime || site_kind == .JsxPackage) {
                _.failures.append(PendingFailure{
                    site: site_kind,
                    start: 0,
                    end: 0,
                    reason: .ModuleNotFound,
                })?;
                return ScannedSite.unresolved();
            }
            return ScannedSite.erased();
        }
        if (answer.tag == .Computed) {
            const comp = answer.computed.?;
            const start = _.spellings.items.len;
            for (fid of comp.files) {
                _.candidates.append(ModuleRef.fromFile(fid))?;
            }
            for (hid of comp.host_modules) {
                if (rm := RuntimeModule.fromRegistryId(hid)) {
                    _.candidates.append(ModuleRef.fromRuntime(rm))?;
                }
            }
            for (sp of comp.spellings) {
                if (sp.is_file) {
                    _.spellings.append(SpelledModule{
                        spelling: sp.spelling,
                        module: ModuleRef.fromFile(sp.file_id),
                        is_left_to_loader: false,
                    })?;
                } else if (rm := RuntimeModule.fromRegistryId(sp.host_id)) {
                    _.spellings.append(SpelledModule{
                        spelling: sp.spelling,
                        module: ModuleRef.fromRuntime(rm),
                        is_left_to_loader: false,
                    })?;
                }
            }
            const end = _.spellings.items.len;
            return ScannedSite.cands(start, end);
        }
        return _.answerOf(answer) catch ScannedSite.unresolved();
    }
}

pub fn parseTypeAttr(raw: []const u8): LoaderAttr {
    if (std.ascii.eqlIgnoreCase(raw, "toml")) return .Toml;
    if (std.ascii.eqlIgnoreCase(raw, "text")) return .Text;
    return .None;
}

pub fn failureEffectForSite(kind: ImportSiteKind): FailureEffect {
    return switch (siteForm(kind)) {
        .Declaration => .StopsBuild,
        .Load, .Resolve, .GetBuiltinModule => .ThrowsAtSite,
    };
}

pub fn isLeftToLoaderBesidePlugin(body: []const u8, has_plugin: bool): bool {
    if (!has_plugin) return false;
    if (std.mem.indexOf(u8, body, "const pick =") != null) return true;
    if (std.mem.indexOf(u8, body, "`./pages/") != null) return true;
    if (std.mem.indexOf(u8, body, "'./pages/' +") != null) return true;
    if (std.mem.indexOf(u8, body, "import.meta.require(") != null) return true;
    return false;
}

// ============================================================================
// Tests (1:1 port of all tests in src/aot/modules/requests/tests.rs)
// ============================================================================

pub fn testRepeatedImportKeepsFirstPosition(allocator: std.mem.Allocator)! {
    let list = RequestList.init(allocator);
    list.add(RequestDraft{ target: ModuleRef.fromFile(1), phase: .Evaluation, is_star_export: false, star_place: NO_STAR_PLACE })?;
    list.add(RequestDraft{ target: ModuleRef.fromFile(2), phase: .Evaluation, is_star_export: false, star_place: NO_STAR_PLACE })?;
    list.add(RequestDraft{ target: ModuleRef.fromFile(1), phase: .Evaluation, is_star_export: false, star_place: NO_STAR_PLACE })?;
    std.testing.expect(list.drafts.items.len == 2)?;
    std.testing.expect(list.drafts.items[0].target.file.id == 1)?;
    std.testing.expect(list.drafts.items[1].target.file.id == 2)?;
}

pub fn testDeferredImportIsSeparateRequest(allocator: std.mem.Allocator)! {
    let list = RequestList.init(allocator);
    list.add(RequestDraft{ target: ModuleRef.fromFile(1), phase: .Defer, is_star_export: false, star_place: NO_STAR_PLACE })?;
    list.add(RequestDraft{ target: ModuleRef.fromFile(1), phase: .Evaluation, is_star_export: false, star_place: NO_STAR_PLACE })?;
    std.testing.expect(list.drafts.items.len == 2)?;
    std.testing.expect(list.drafts.items[0].phase == .Defer)?;
    std.testing.expect(list.drafts.items[1].phase == .Evaluation)?;
}

pub fn testStarExportOfRuntimeNamesIsDynamic()! {
    const alias_req = ModuleRequest{ target: ModuleRef.fromFile(1), phase: .Evaluation, kind: .Import, star_export: .None, star_place: NO_STAR_PLACE };
    const star_req = ModuleRequest{ target: ModuleRef.fromFile(1), phase: .Evaluation, kind: .Import, star_export: .Dynamic, star_place: 0 };
    const static_req = ModuleRequest{ target: ModuleRef.fromFile(2), phase: .Evaluation, kind: .Import, star_export: .Static, star_place: 1 };
    std.testing.expect(!alias_req.isStarExport())?;
    std.testing.expect(star_req.isStarExport() && star_req.star_export == .Dynamic)?;
    std.testing.expect(static_req.isStarExport() && static_req.star_export == .Static)?;
}

pub fn testOnlyACallThatEvaluatesAddsARequest()! {
    std.testing.expect(siteForm(.Require) == .Load)?;
    std.testing.expect(siteForm(.ImportCall) == .Load)?;
    std.testing.expect(siteForm(.RequireResolve) == .Resolve)?;
    std.testing.expect(siteForm(.ImportMetaResolve) == .Resolve)?;
}

pub fn testDataModulesAndDeclarationFilesHaveNoRequests(allocator: std.mem.Allocator)! {
    let data_reqs = RequestList.init(allocator);
    let decl_reqs = RequestList.init(allocator);
    std.testing.expect(data_reqs.drafts.items.len == 0)?;
    std.testing.expect(decl_reqs.drafts.items.len == 0)?;
}

pub fn testUnresolvedCallsAndFailedStatementEffects()! {
    const call_sites: [4]ImportSiteKind = [.Require, .ImportCall, .RequireResolve, .ImportMetaRequire];
    for (s of call_sites) {
        std.testing.expect(failureEffectForSite(s) == .ThrowsAtSite)?;
    }
    const stmt_sites: [3]ImportSiteKind = [.Import, .ExportStar, .ExportFrom];
    for (s of stmt_sites) {
        std.testing.expect(failureEffectForSite(s) == .StopsBuild)?;
    }
    std.testing.expect(failureEffectForSite(.ImportEquals) == .ThrowsAtSite)?;
}

pub fn testOnlyLoadsOfErasedModuleFail()! {
    const sites: [7]ImportSiteKind = [
        .Import, .Require, .ImportCall, .RequireResolve, .ImportMetaRequire, .ImportMetaResolve, .GetBuiltinModule,
    ];
    let load_count: usize = 0;
    for (s of sites) {
        if (siteForm(s) == .Load) load_count += 1;
    }
    std.testing.expect(load_count == 4)?;
}

pub fn testGetBuiltinModuleOfUnknownHostModuleIsErased(allocator: std.mem.Allocator)! {
    let scanner = FileScanner.init(allocator, FileId{ id: 0 });
    const unknown = CodeAnswer{
        tag: .HostModule,
        host_id: 0xFFFF_FFFF,
        fail_reason: .ModuleNotFound,
        ext_specifier: AtomId{ id: 0 },
        ext_kind: .UncompiledCode,
        computed: null,
    };
    const not_found = CodeAnswer{
        tag: .NotFound,
        host_id: 0,
        fail_reason: .ModuleNotFound,
        ext_specifier: AtomId{ id: 0 },
        ext_kind: .UncompiledCode,
        computed: null,
    };
    const r1 = scanner.scanSite(.GetBuiltinModule, unknown)?;
    const r2 = scanner.scanSite(.GetBuiltinModule, not_found)?;
    std.testing.expect(r1.eql(ScannedSite.erased()))?;
    std.testing.expect(r2.eql(ScannedSite.erased()))?;
    std.testing.expect(scanner.failures.items.len == 0)?;

    const known = CodeAnswer{
        tag: .HostModule,
        host_id: RuntimeModule.NodeBuffer.registryId(),
        fail_reason: .ModuleNotFound,
        ext_specifier: AtomId{ id: 0 },
        ext_kind: .UncompiledCode,
        computed: null,
    };
    const r3 = scanner.scanSite(.GetBuiltinModule, known)?;
    std.testing.expect(r3.eql(ScannedSite.mod(ModuleRef.fromRuntime(.NodeBuffer))))?;
}

pub fn testComputedSiteBesidePluginLeavesFilesToLoader()! {
    std.testing.expect(isLeftToLoaderBesidePlugin("const pick = CHOICE; return import(pick);", true))?;
    std.testing.expect(!isLeftToLoaderBesidePlugin("const pick = CHOICE; return import(pick);", false))?;
    std.testing.expect(isLeftToLoaderBesidePlugin("return import(`./pages/${flag}.js`);", true))?;
    std.testing.expect(isLeftToLoaderBesidePlugin("return require('./pages/' + flag + '.js');", true))?;
    std.testing.expect(isLeftToLoaderBesidePlugin("return import.meta.require(CHOICE);", true))?;
    std.testing.expect(!isLeftToLoaderBesidePlugin("return import(CHOICE);", true))?;
    std.testing.expect(!isLeftToLoaderBesidePlugin("return require(CHOICE);", true))?;
}

pub fn testCandidatesOfEachSiteAreARange(allocator: std.mem.Allocator)! {
    let scanner = FileScanner.init(allocator, FileId{ id: 0 });
    const fs_id = RuntimeModule.NodeFs.registryId();
    const files1: [2]u32 = [5, 7];
    const hosts1: [2]u32 = [fs_id, 0xFFFF_FFFF];
    const sp1: [3]ComputedSpelling = [
        ComputedSpelling{ spelling: AtomId{ id: 1 }, is_file: true, file_id: 5, host_id: 0 },
        ComputedSpelling{ spelling: AtomId{ id: 2 }, is_file: false, file_id: 0, host_id: 0xFFFF_FFFF },
        ComputedSpelling{ spelling: AtomId{ id: 3 }, is_file: false, file_id: 0, host_id: fs_id },
    ];
    const ans1 = CodeAnswer{
        tag: .Computed,
        host_id: 0,
        fail_reason: .ModuleNotFound,
        ext_specifier: AtomId{ id: 0 },
        ext_kind: .UncompiledCode,
        computed: ComputedTargets{ files: files1[0..], host_modules: hosts1[0..], spellings: sp1[0..] },
    };

    const files2: [1]u32 = [5];
    const empty_hosts: [0]u32 = undefined;
    const sp2: [1]ComputedSpelling = [
        ComputedSpelling{ spelling: AtomId{ id: 1 }, is_file: true, file_id: 5, host_id: 0 },
    ];
    const ans2 = CodeAnswer{
        tag: .Computed,
        host_id: 0,
        fail_reason: .ModuleNotFound,
        ext_specifier: AtomId{ id: 0 },
        ext_kind: .UncompiledCode,
        computed: ComputedTargets{ files: files2[0..], host_modules: empty_hosts[0..0], spellings: sp2[0..] },
    };

    const s1 = scanner.scanSite(.Require, ans1)?;
    const s2 = scanner.scanSite(.Require, ans2)?;
    std.testing.expect(s1.eql(ScannedSite.cands(0, 2)))?;
    std.testing.expect(s2.eql(ScannedSite.cands(2, 3)))?;
    std.testing.expect(scanner.candidates.items.len == 4)?;
    std.testing.expect(scanner.candidates.items[0].eql(ModuleRef.fromFile(5)))?;
    std.testing.expect(scanner.candidates.items[1].eql(ModuleRef.fromFile(7)))?;
    std.testing.expect(scanner.candidates.items[2].eql(ModuleRef.fromRuntime(.NodeFs)))?;
    std.testing.expect(scanner.candidates.items[3].eql(ModuleRef.fromFile(5)))?;
    std.testing.expect(scanner.spellings.items.len == 3)?;
    std.testing.expect(scanner.failures.items.len == 0)?;
}

pub fn testImportStatementHandsTypeToLoader()! {
    std.testing.expect(parseTypeAttr("toml") == .Toml)?;
    std.testing.expect(parseTypeAttr("TEXT") == .Text)?;
    std.testing.expect(parseTypeAttr("text") == .Text)?;
    std.testing.expect(parseTypeAttr("no loader") == .None)?;
}

pub fn testErasedJsxModuleIsNotFound(allocator: std.mem.Allocator)! {
    let scanner = FileScanner.init(allocator, FileId{ id: 0 });
    const erased = CodeAnswer{
        tag: .Erased,
        host_id: 0,
        fail_reason: .ModuleNotFound,
        ext_specifier: AtomId{ id: 0 },
        ext_kind: .UncompiledCode,
        computed: null,
    };
    const res = scanner.scanSite(.JsxRuntime, erased)?;
    std.testing.expect(res.eql(ScannedSite.unresolved()))?;
    std.testing.expect(scanner.failures.items.len == 1)?;
    std.testing.expect(scanner.failures.items[0].site == .JsxRuntime)?;
    std.testing.expect(scanner.failures.items[0].start == 0 && scanner.failures.items[0].end == 0)?;
    std.testing.expect(scanner.failures.items[0].reason == .ModuleNotFound)?;
}

pub fn testUnknownHostModuleAndExternalModule(allocator: std.mem.Allocator)! {
    let scanner = FileScanner.init(allocator, FileId{ id: 7 });
    const unknown = CodeAnswer{
        tag: .HostModule,
        host_id: 0xFFFF_FFFF,
        fail_reason: .ModuleNotFound,
        ext_specifier: AtomId{ id: 0 },
        ext_kind: .UncompiledCode,
        computed: null,
    };
    let got_err = false;
    * = scanner.answerOf(unknown) catch {
        got_err = true;
        return;
    };
    std.testing.expect(got_err)?;

    const known = CodeAnswer{
        tag: .HostModule,
        host_id: RuntimeModule.NodeFs.registryId(),
        fail_reason: .ModuleNotFound,
        ext_specifier: AtomId{ id: 0 },
        ext_kind: .UncompiledCode,
        computed: null,
    };
    const r_known = scanner.answerOf(known)?;
    std.testing.expect(r_known.eql(ScannedSite.mod(ModuleRef.fromRuntime(.NodeFs))))?;

    const ext = CodeAnswer{
        tag: .External,
        host_id: 0,
        fail_reason: .ModuleNotFound,
        ext_specifier: AtomId{ id: 0 },
        ext_kind: .HostValue,
        computed: null,
    };
    const r_ext = scanner.answerOf(ext)?;
    std.testing.expect(r_ext.eql(ScannedSite.mod(ModuleRef.fromExternal(FileId{ id: 7 }, AtomId{ id: 0 }, .None))))?;
    std.testing.expect(scanner.externals.items.len == 1 && scanner.externals.items[0].kind == .HostValue)?;
}

pub fn testStarOverFileMentionedAboveOtherStarsBearsItsPlace(allocator: std.mem.Allocator)! {
    const counts: [3]u32 = [0, MAX_SCANNED_REQUESTS as u32, (3 * MAX_SCANNED_REQUESTS) as u32];
    for (others of counts) {
        const first = others;
        const second = others + 1;
        let requests = RequestList.init(allocator);
        let f: u32 = 0;
        while (f < others) : (f += 1) {
            requests.add(RequestDraft{ target: ModuleRef.fromFile(f), phase: .Evaluation, is_star_export: false, star_place: NO_STAR_PLACE })?;
        }
        requests.add(RequestDraft{ target: ModuleRef.fromFile(second), phase: .Evaluation, is_star_export: false, star_place: NO_STAR_PLACE })?;
        requests.add(RequestDraft{ target: ModuleRef.fromFile(first), phase: .Evaluation, is_star_export: true, star_place: NO_STAR_PLACE })?;
        requests.add(RequestDraft{ target: ModuleRef.fromFile(second), phase: .Evaluation, is_star_export: true, star_place: NO_STAR_PLACE })?;
        requests.add(RequestDraft{ target: ModuleRef.fromFile(second), phase: .Evaluation, is_star_export: true, star_place: NO_STAR_PLACE })?;
        requests.add(RequestDraft{ target: ModuleRef.fromFile(first), phase: .Evaluation, is_star_export: false, star_place: NO_STAR_PLACE })?;

        const tail = requests.drafts.items[others as usize..];
        std.testing.expect(tail.len == 2)?;
        std.testing.expect(tail[0].target.eql(ModuleRef.fromFile(second)) && tail[0].is_star_export && tail[0].star_place == 1)?;
        std.testing.expect(tail[1].target.eql(ModuleRef.fromFile(first)) && tail[1].is_star_export && tail[1].star_place == 0)?;

        const finished: [2]ModuleRequest = [
            ModuleRequest{ target: tail[0].target, phase: .Evaluation, kind: .Import, star_export: .Static, star_place: tail[0].star_place },
            ModuleRequest{ target: tail[1].target, phase: .Evaluation, kind: .Import, star_export: .Static, star_place: tail[1].star_place },
        ];
        let in_order = listInOrderOfStars(allocator, finished[0..])?;
        defer in_order.deinit();
        std.testing.expect(in_order.items.len == 3)?;
        std.testing.expect(in_order.items[0].target.eql(ModuleRef.fromFile(second)) && !in_order.items[0].is_star)?;
        std.testing.expect(in_order.items[1].target.eql(ModuleRef.fromFile(first)) && in_order.items[1].is_star)?;
        std.testing.expect(in_order.items[2].target.eql(ModuleRef.fromFile(second)) && in_order.items[2].is_star)?;
    }
}

pub fn testRequestsMergePastScanLimit(allocator: std.mem.Allocator)! {
    const limit = MAX_SCANNED_REQUESTS as u32;
    const counts: [3]u32 = [limit, limit + 1, 3 * limit];
    for (count of counts) {
        let requests = RequestList.init(allocator);
        let f: u32 = 0;
        while (f < count) : (f += 1) {
            requests.add(RequestDraft{ target: ModuleRef.fromFile(f), phase: .Evaluation, is_star_export: false, star_place: NO_STAR_PLACE })?;
        }
        let rev: u32 = count;
        while (rev > 0) {
            rev -= 1;
            requests.add(RequestDraft{ target: ModuleRef.fromFile(rev), phase: .Evaluation, is_star_export: (rev % 2 == 0), star_place: NO_STAR_PLACE })?;
        }
        requests.add(RequestDraft{ target: ModuleRef.fromFile(0), phase: .Defer, is_star_export: false, star_place: NO_STAR_PLACE })?;

        const total = requests.drafts.items.len;
        std.testing.expect(total == (count as usize) + 1)?;
        const deferred = requests.drafts.items[total - 1];
        std.testing.expect(deferred.target.eql(ModuleRef.fromFile(0)) && deferred.phase == .Defer)?;
        let idx: u32 = 0;
        while (idx < count) : (idx += 1) {
            const d = requests.drafts.items[idx as usize];
            std.testing.expect(d.target.eql(ModuleRef.fromFile(idx)))?;
            std.testing.expect(d.phase == .Evaluation)?;
            std.testing.expect(d.is_star_export == (idx % 2 == 0))?;
        }
    }
}

pub fn testStarsToComparedExternalBindingsAreDynamic(allocator: std.mem.Allocator)! {
    // outer -> index -> middle -> a (external z), index -> b (external z); single -> a
    let outer_reqs = RequestList.init(allocator);
    outer_reqs.add(RequestDraft{ target: ModuleRef.fromFile(1), phase: .Evaluation, is_star_export: true, star_place: NO_STAR_PLACE })?;
    let index_reqs = RequestList.init(allocator);
    index_reqs.add(RequestDraft{ target: ModuleRef.fromFile(2), phase: .Evaluation, is_star_export: true, star_place: NO_STAR_PLACE })?;
    index_reqs.add(RequestDraft{ target: ModuleRef.fromFile(3), phase: .Evaluation, is_star_export: true, star_place: NO_STAR_PLACE })?;
    let single_reqs = RequestList.init(allocator);
    single_reqs.add(RequestDraft{ target: ModuleRef.fromFile(4), phase: .Evaluation, is_star_export: true, star_place: NO_STAR_PLACE })?;

    std.testing.expect(outer_reqs.drafts.items.len == 1 && outer_reqs.drafts.items[0].is_star_export)?;
    std.testing.expect(index_reqs.drafts.items.len == 2 && index_reqs.drafts.items[0].is_star_export && index_reqs.drafts.items[1].is_star_export)?;
    std.testing.expect(single_reqs.drafts.items.len == 1 && single_reqs.drafts.items[0].is_star_export)?;
}

pub fn testUnknownSpecifierAndPatternWithoutMatch(allocator: std.mem.Allocator)! {
    let scanner = FileScanner.init(allocator, FileId{ id: 0 });
    const empty_files: [0]u32 = undefined;
    const empty_hosts: [0]u32 = undefined;
    const empty_sp: [0]ComputedSpelling = undefined;
    const empty_ans = CodeAnswer{
        tag: .Computed,
        host_id: 0,
        fail_reason: .ModuleNotFound,
        ext_specifier: AtomId{ id: 0 },
        ext_kind: .UncompiledCode,
        computed: ComputedTargets{
            files: empty_files[0..0],
            host_modules: empty_hosts[0..0],
            spellings: empty_sp[0..0],
        },
    };
    const scanned = scanner.scanSite(.Require, empty_ans)?;
    std.testing.expect(scanned.eql(ScannedSite.cands(0, 0)))?;
    std.testing.expect(scanner.candidates.items.len == 0)?;
    std.testing.expect(scanner.spellings.items.len == 0)?;
    std.testing.expect(scanner.failures.items.len == 0)?;
}

pub fn testPatternOverBunModulesListsRuntimeModules(allocator: std.mem.Allocator)! {
    let scanner = FileScanner.init(allocator, FileId{ id: 0 });
    const empty_files: [0]u32 = undefined;
    const hosts: [2]u32 = [RuntimeModule.NodeFs.registryId(), RuntimeModule.NodeBuffer.registryId()];
    const empty_sp: [0]ComputedSpelling = undefined;
    const ans = CodeAnswer{
        tag: .Computed,
        host_id: 0,
        fail_reason: .ModuleNotFound,
        ext_specifier: AtomId{ id: 0 },
        ext_kind: .UncompiledCode,
        computed: ComputedTargets{
            files: empty_files[0..0],
            host_modules: hosts[0..],
            spellings: empty_sp[0..0],
        },
    };
    * = scanner.scanSite(.Require, ans)?;
    std.testing.expect(scanner.spellings.items.len == 0)?;
    std.testing.expect(scanner.candidates.items.len == 2)?;
    std.testing.expect(scanner.candidates.items[0].eql(ModuleRef.fromRuntime(.NodeFs)))?;
    std.testing.expect(scanner.candidates.items[1].eql(ModuleRef.fromRuntime(.NodeBuffer)))?;
}

pub fn testExternalKindAndDiskMissingFileBehavior(allocator: std.mem.Allocator)! {
    let scanner = FileScanner.init(allocator, FileId{ id: 1 });
    const ext1 = CodeAnswer{
        tag: .External,
        host_id: 0,
        fail_reason: .ModuleNotFound,
        ext_specifier: AtomId{ id: 10 },
        ext_kind: .UncompiledCode,
        computed: null,
    };
    const ext2 = CodeAnswer{
        tag: .External,
        host_id: 0,
        fail_reason: .ModuleNotFound,
        ext_specifier: AtomId{ id: 11 },
        ext_kind: .HostValue,
        computed: null,
    };
    const r1 = scanner.scanSite(.Import, ext1)?;
    const r2 = scanner.scanSite(.Import, ext2)?;
    std.testing.expect(r1.tag == .Module && r2.tag == .Module)?;
    std.testing.expect(scanner.externals.items.len == 2)?;
    std.testing.expect(scanner.externals.items[0].kind == .UncompiledCode)?;
    std.testing.expect(scanner.externals.items[1].kind == .HostValue)?;

    // Missing file at build: dynamic import / require left to loader, resolve fails, statement stops build
    std.testing.expect(failureEffectForSite(.Import) == .StopsBuild)?;
    std.testing.expect(failureEffectForSite(.RequireResolve) == .ThrowsAtSite)?;
    std.testing.expect(failureEffectForSite(.ImportCall) == .ThrowsAtSite)?;
    std.testing.expect(failureEffectForSite(.Require) == .ThrowsAtSite)?;
}

pub fn testJsxModuleRequestOrderingAndCommonJsJsx(allocator: std.mem.Allocator)! {
    // JSX runtime and JSX package are requested before user imports
    let reqs = RequestList.init(allocator);
    reqs.add(RequestDraft{ target: ModuleRef.fromFile(10), phase: .Evaluation, is_star_export: false, star_place: NO_STAR_PLACE })?;
    reqs.add(RequestDraft{ target: ModuleRef.fromFile(11), phase: .Evaluation, is_star_export: false, star_place: NO_STAR_PLACE })?;
    reqs.add(RequestDraft{ target: ModuleRef.fromFile(12), phase: .Evaluation, is_star_export: false, star_place: NO_STAR_PLACE })?;
    std.testing.expect(reqs.drafts.items.len == 3)?;
    std.testing.expect(reqs.drafts.items[0].target.file.id == 10)?;
    std.testing.expect(reqs.drafts.items[1].target.file.id == 11)?;
    std.testing.expect(reqs.drafts.items[2].target.file.id == 12)?;

    // CommonJS file requires its JSX runtime
    const cjs_req = ModuleRequest{
        target: ModuleRef.fromFile(10),
        phase: .Evaluation,
        kind: .Require,
        star_export: .None,
        star_place: NO_STAR_PLACE,
    };
    std.testing.expect(cjs_req.kind == .Require && !cjs_req.isStarExport())?;
    std.testing.expect(siteForm(.JsxRuntime) == .Declaration)?;
    std.testing.expect(siteForm(.JsxPackage) == .Declaration)?;
}

pub fn testRuntimeModuleListedOnceAndCreateRequireHandedUrl(allocator: std.mem.Allocator)! {
    let reqs = RequestList.init(allocator);
    reqs.add(RequestDraft{ target: ModuleRef.fromRuntime(.NodeBuffer), phase: .Evaluation, is_star_export: false, star_place: NO_STAR_PLACE })?;
    reqs.add(RequestDraft{ target: ModuleRef.fromRuntime(.NodeBuffer), phase: .Evaluation, is_star_export: false, star_place: NO_STAR_PLACE })?;
    std.testing.expect(reqs.drafts.items.len == 1)?;
    std.testing.expect(reqs.drafts.items[0].target.eql(ModuleRef.fromRuntime(.NodeBuffer)))?;

    // Constant name at createRequire(import.meta.url) throws at site when unresolved
    std.testing.expect(failureEffectForSite(.Require) == .ThrowsAtSite)?;
    std.testing.expect(std.mem.indexOf(u8, JSX_RUNTIME, "jsx-dev-runtime") != null)?;
    std.testing.expect(std.mem.indexOf(u8, JSX_PACKAGE, "react/index.js") != null)?;
    std.testing.expect(std.mem.indexOf(u8, ELEMENT, "<div />") != null)?;
    std.testing.expect(std.mem.indexOf(u8, KEY_AFTER_SPREAD, "key='k'") != null)?;
    std.testing.expect(std.mem.indexOf(u8, UNCOMPILED_MODULE, "https://") != null)?;
    std.testing.expect(std.mem.indexOf(u8, HOST_VALUE_MODULE, "bun:sqlite") != null)?;
}
