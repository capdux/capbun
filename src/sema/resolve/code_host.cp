// Source: bun-v1.5.0 src/sema/resolve/code_host.rs | Eco: standalone
//! Host interface and request/response structures bridging module resolution,
//! loader selection, parsing, macro execution, and AST transformations.

pub type ExprId = u32;
pub type CallId = u32;
pub type HostModuleId = u32;

pub const DropPayloadFn = *const fn (*!) void;

pub struct HostPayload {
    ptr: *!?,
    drop_fn: DropPayloadFn?,

    static fn empty(): HostPayload {
        return HostPayload{ ptr: null, drop_fn: null };
    }

    ~init() {
        if (p := _.ptr) {
            if (df := _.drop_fn) {
                unsafe { df(p); }
            }
            _.ptr = null;
        }
    }
}

pub struct OwnedBytes {
    ptr: ([*]u8!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn empty(): OwnedBytes {
        return OwnedBytes{};
    }

    static fn fromSlice(slice: []const u8): OwnedBytes {
        let out = OwnedBytes{};
        out.appendSlice(slice);
        return out;
    }

    fn ensureCap(*_, need: usize) {
        if (need <= _.cap_val) return;
        const nc = if (_.cap_val == 0) need else if (_.cap_val * 2 > need) _.cap_val * 2 else need;
        unsafe {
            const mem = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
                else std.heap.c_allocator.alloc(u8, nc) catch @panic("OOM");
            _.ptr = mem.ptr;
            _.cap_val = mem.len;
        }
    }

    fn push(*_, b: u8) {
        _.ensureCap(_.len_val + 1);
        unsafe {
            let p = _.ptr.?;
            p[_.len_val] = b;
        }
        _.len_val += 1;
    }

    fn appendSlice(*_, slice: []const u8) {
        if (slice.len == 0) return;
        _.ensureCap(_.len_val + slice.len);
        unsafe {
            let p = _.ptr.?;
            let i: usize = 0;
            while (i < slice.len) : (i += 1) {
                p[_.len_val + i] = slice[i];
            }
        }
        _.len_val += slice.len;
    }

    ~init() {
        unsafe {
            if (p := _.ptr) std.heap.c_allocator.free(p[0.._.cap_val]);
        }
        _.ptr = null;
        _.len_val = 0;
        _.cap_val = 0;
    }

    fn asSlice(): []const u8 {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        return "";
    }
}

pub union(enum) CowBytes {
    Borrowed: []const u8,
    Owned: OwnedBytes,

    fn asSlice(): []const u8 {
        return switch (_) {
            .Borrowed s => s,
            .Owned o => o.asSlice(),
        };
    }
}

pub enum CodeImportKind: u8 { Import, Require, DynamicImport, RequireResolve, EntryPoint }
pub enum CodeImportForm: u8 { Static, Dynamic, TypeOnly }
pub enum ExternalKind: u8 { External, Runtime, Builtin }
pub enum CodeFailure: u8 { ModuleNotFound, InvalidSpecifier, PackagePathNotExported, ReadError }
pub enum HostLoader: u8 { Js, Jsx, Ts, Tsx, Json, Text, File, Wasm, Napi, Css, Toml, Yaml }
pub enum DeclaredModuleType: u8 { Unspecified, CommonJs, Module }
pub enum ModuleFormat: u8 { Unknown, CommonJs, Esm }
pub enum ImportPhase: u8 { Evaluation, Source, Defer }
pub enum TreeChange: u8 { Unchanged, Changed, ChangedAndUnfinished }

pub struct ParseOptions {
    keeps_comments: bool = false,
    jsx: bool = false,
    typescript: bool = false,
}

pub struct JsDocComments { count: u32 = 0 }
pub struct TranspileSettings { minify: bool = false, target_bun: bool = true }
pub struct AttrPair { key: []const u8, value: []const u8 }
pub struct CodeRequest { importer: []const u8, specifier: []const u8, kind: CodeImportKind }
pub struct ComputedCodeRequest { importer: []const u8, prefix: []const u8, suffix: []const u8, kind: CodeImportKind }
pub struct CodeResolution { path: []const u8, external: bool = false }
pub struct SiteResolution { site: u32, target: CodeResolution }
pub struct HostValue { expr: ExprId, tag: u8 = 0 }
pub struct BunTypesError { path: []const u8, line: u32 }
pub struct ImportChoice { file_index: u32, specifier: []const u8 }
pub struct DeferredRead { path: []const u8, contents: []const u8 }
pub struct ImportItem { specifier: []const u8, kind: CodeImportKind, form: CodeImportForm }

pub struct EnclosingPackage {
    directory: []const u8,
    name: []const u8,
    version: []const u8,

    fn relativePath(path: []const u8): []const u8 {
        let rel = path;
        if (std.mem.startsWith(u8, rel, _.directory)) {
            rel = rel[_.directory.len..];
        }
        if (rel.len > 0 && rel[0] == '/') {
            rel = rel[1..];
        }
        return rel;
    }
}

pub union(enum) DeclaredSideEffects {
    Unspecified: void,
    None: void,
    Listed: SideEffectsList,
}

pub struct SideEffectsList {
    directory: []const u8,
    entries: []const []const u8,
}

pub union(enum) CodeRead {
    Text: []const u8,
    Deferred: void,
}

pub struct FileSearch {
    directory: []const u8,
    specifier: []const u8,
    kind: CodeImportKind,
    prefers_module_field: bool = false,
}

pub struct FoundFile {
    path: []const u8,
    required: ([]const u8)? = null,
    links_followed: bool = false,
    has_side_effects: bool = true,
}

pub union(enum) FoundCode {
    File: FoundFile,
    External: []const u8,
    NotFound: CodeFailure,

    static fn notFound(): FoundCode {
        return FoundCode{ .NotFound = .ModuleNotFound };
    }
}

pub struct ModuleSourceRes {
    module: HostModuleId,
    path: []const u8,
}

pub struct ExternalRes {
    specifier: []const u8,
    kind: ExternalKind,
}

pub union(enum) HostResolution {
    Unclaimed: void,
    Path: []const u8,
    ModuleSource: ModuleSourceRes,
    Module: HostModuleId,
    External: ExternalRes,
    Erased: void,
}

pub struct LoaderRequest {
    path: []const u8,
    kind: CodeImportKind,
    is_linked_by_bundler: bool = false,
    type_attribute: ([]const u8)? = null,
    embed_attribute: ([]const u8)? = null,
    settings: TranspileSettings = TranspileSettings{},
    declared_module_type: DeclaredModuleType = .Unspecified,
}

pub struct CodeParseRequest {
    path: []const u8,
    loader: HostLoader = .Js,
    options: ParseOptions = ParseOptions{},
    jsdoc: JsDocComments = JsDocComments{},
    settings: TranspileSettings = TranspileSettings{},
    declared_module_type: DeclaredModuleType = .Unspecified,
}

pub struct ParsedCode {
    hir_handle: *!?,
    host_values: []const HostValue = [],
    payload: HostPayload? = null,
}

pub struct MacroRequest {
    importer: []const u8,
    hir_handle: *!?,
    bound_handle: *!?,
    analysis_handle: *!?,
}

pub struct EarlyTransformRequest {
    path: []const u8,
    hir_handle: *!?,
    module_format: ModuleFormat = .Unknown,
    takes_import_statements: bool = false,
    settings: TranspileSettings = TranspileSettings{},
    import_meta_main: bool? = null,
}

pub struct TransformRequest {
    path: []const u8,
    hir_handle: *!?,
    bound_handle: *!?,
    analysis_handle: *!?,
    settings: TranspileSettings = TranspileSettings{},
    import_meta_main: bool? = null,
}

pub struct FinishedFile {
    path: []const u8,
    loader: HostLoader = .Js,
    hir_handle: *!?,
    bound_handle: *!?,
    analysis_handle: *!?,
    resolutions: []const SiteResolution = [],
}

pub struct PhaseRequest {
    phase: ImportPhase,
    importer: []const u8,
    specifier: []const u8,
    target: CodeResolution,
    type_attribute: ([]const u8)? = null,
    embed_attribute: ([]const u8)? = null,
}

pub struct ParsedFile {
    file: FinishedFile,
    has_payload: bool = false,
    version: u32 = 0,
}

pub fn parentDirectory(path: []const u8): []const u8 {
    let end = path.len;
    while (end > 1 && path[end - 1] == '/') : (end -= 1) {}
    let idx = end;
    while (idx > 0) {
        idx -= 1;
        if (path[idx] == '/') {
            if (idx == 0) return path[0..1];
            return path[0..idx];
        }
    }
    return "";
}

pub fn normalizeSlashes(entry: []const u8): OwnedBytes {
    let out = OwnedBytes.empty();
    out.ensureCap(entry.len);
    for (b of entry) {
        out.push(if (b == '\\') '/' else b);
    }
    return out;
}

pub fn joinUnrooted(directory: []const u8, entry: []const u8): OwnedBytes {
    let trimmed = entry;
    if (trimmed.len >= 2 && trimmed[0] == '.' && trimmed[1] == '/') {
        trimmed = trimmed[2..];
    }
    let out = OwnedBytes.empty();
    out.ensureCap(directory.len + 1 + trimmed.len);
    out.appendSlice(directory);
    if (directory.len > 0 && directory[directory.len - 1] != '/' && trimmed.len > 0) {
        out.push('/');
    }
    out.appendSlice(trimmed);
    return out;
}

pub const ReadSourceFn = *const fn (*!?, []const u8) []const u8;
pub const ResolveCodeFn = *const fn (*!?, CodeRequest) HostResolution;
pub const FindCodeFileFn = *const fn (*!?, FileSearch) FoundCode;
pub const LoaderOfFn = *const fn (*!?, LoaderRequest) HostLoader;
pub const ParseCodeFn = *const fn (*!?, CodeParseRequest, []const u8) ParsedCode;
pub const TransformFn = *const fn (*!?, *TransformRequest) TreeChange;

pub struct CodeHostVTable {
    read_source: ReadSourceFn? = null,
    resolve_code: ResolveCodeFn? = null,
    find_code_file: FindCodeFileFn? = null,
    loader_of: LoaderOfFn? = null,
    parse_code: ParseCodeFn? = null,
    transform_tree: TransformFn? = null,
}

pub struct CodeHost {
    ctx: *!? = null,
    vtable: CodeHostVTable = CodeHostVTable{},

    fn readSource(path: []const u8): []const u8 {
        if (f := _.vtable.read_source) return f(_.ctx, path);
        return "";
    }

    fn parseRuntimePackageJson(text: []const u8): ([]const u8)? {
        if (text.len == 0) return null;
        return text;
    }

    fn parseRuntimeTsconfig(text: []const u8): ([]const u8)? {
        * = text;
        return null;
    }

    fn resolveCode(request: CodeRequest): HostResolution {
        if (f := _.vtable.resolve_code) return f(_.ctx, request);
        return .Unclaimed;
    }

    fn noteImportAttributes(path: []const u8, attributes: []const AttrPair) {
        * = path;
        * = attributes;
    }

    fn prepareToResolve(importer: []const u8, imports: []const ImportItem) {
        * = importer;
        * = imports;
    }

    fn findCodeFile(search: FileSearch): FoundCode {
        if (f := _.vtable.find_code_file) return f(_.ctx, search);
        return FoundCode.notFound();
    }

    fn resolveRuntimeModule(specifier: []const u8): HostResolution {
        * = specifier;
        return .Unclaimed;
    }

    fn isNameForTranspilerAlone(specifier: []const u8): bool {
        * = specifier;
        return false;
    }

    fn leavesToRunTime(path: []const u8): bool {
        * = path;
        return false;
    }

    fn leavesTypeToRunTime(type_attribute: []const u8): bool {
        * = type_attribute;
        return false;
    }

    fn namesFileWithSideEffects(directory: []const u8, entry: []const u8, path: []const u8): bool {
        const norm = normalizeSlashes(entry);
        const joined = joinUnrooted(directory, norm.asSlice());
        return std.mem.eql(u8, joined.asSlice(), path);
    }

    fn leavesPackagesOutside(): bool { return false; }

    fn noteGuessesLeftOut(file: ([]const u8)?) {
        * = file;
    }

    fn notesUnreachedFiles(): bool { return false; }

    fn noteUnreachedFile(path: []const u8, loads: []const []const u8, asked_for_by: []const []const u8) {
        * = path;
        * = loads;
        * = asked_for_by;
    }

    fn noteValueSource(user: []const u8, source: []const u8) {
        * = user;
        * = source;
    }

    fn isCode(path: []const u8): bool {
        * = path;
        return true;
    }

    fn isDataFile(path: []const u8, kind: CodeImportKind, type_attribute: ([]const u8)?): bool {
        * = path;
        * = kind;
        * = type_attribute;
        return false;
    }

    fn noteFileLeftOut(request: ComputedCodeRequest, path: []const u8, needs_extension: bool) {
        * = request;
        * = path;
        * = needs_extension;
    }

    fn noteTypedFile(request: ComputedCodeRequest, path: []const u8) {
        * = request;
        * = path;
    }

    fn standsForTextThatCannotBeRead(has_payload: bool): bool {
        * = has_payload;
        return false;
    }

    fn kindOfFileMissingAtBuild(): ExternalKind? { return null; }

    fn createModuleFromDataUrl(url: []const u8): ([]const u8)? {
        * = url;
        return null;
    }

    fn createModuleOfPhase(request: PhaseRequest): ([]const u8)? {
        * = request;
        return null;
    }

    fn createFileOfDatabase(specifier: []const u8): ([]const u8)? {
        * = specifier;
        return null;
    }

    fn holdsModulesWithQueries(): bool { return false; }
    fn hasLoaderAtRunTime(): bool { return false; }

    fn typesAskedWhereOptionsAreUnread(path: []const u8): []const []const u8 {
        * = path;
        return [];
    }

    fn addModuleWithQuery(path: []const u8, query: []const u8, kind: CodeImportKind): ([]const u8)? {
        * = path;
        * = query;
        * = kind;
        return null;
    }

    fn fileOfModule(path: []const u8): []const u8 { return path; }
    fn directoryOf(path: []const u8): []const u8 { return parentDirectory(path); }

    fn resolveDirOf(path: []const u8): ([]const u8)? {
        * = path;
        return null;
    }

    fn isGivenInMemory(path: []const u8): bool {
        * = path;
        return false;
    }

    fn directoryOfDynamicImports(path: []const u8): []const u8 {
        return _.directoryOf(path);
    }

    fn findRuntimeModules(prefix: []const u8, suffix: []const u8): []const HostResolution {
        * = prefix;
        * = suffix;
        return [];
    }

    fn compilerDeclarations(): []const []const u8 { return []; }

    fn declarationsBesideBunTypes(are_installed: bool): []const []const u8 {
        * = are_installed;
        return [];
    }

    fn declarationsInPlaceOfBunTypes(): ([]const u8)? { return null; }
    fn typeRootInPlaceOfBunTypes(): ([]const u8)? { return null; }
    fn errorsWithBunTypes(): ([]const BunTypesError)? { return null; }

    fn loaderOf(request: LoaderRequest): HostLoader {
        if (f := _.vtable.loader_of) return f(_.ctx, request);
        return .Js;
    }

    fn loadsAsCode(path: []const u8, loader: HostLoader): bool {
        * = path;
        * = loader;
        return true;
    }

    fn isIgnoredByReExport(type_attribute: []const u8, specifier: []const u8): bool {
        * = type_attribute;
        * = specifier;
        return false;
    }

    fn isImpliedByExtension(path: []const u8, loader: HostLoader): bool {
        * = path;
        * = loader;
        return false;
    }

    fn readCode(path: []const u8): CodeRead {
        return CodeRead{ .Text = _.readSource(path) };
    }

    fn isReadByPlugin(path: []const u8): bool {
        * = path;
        return false;
    }

    fn finishDeferredReads(): []const DeferredRead { return []; }

    fn canReadInBackground(path: []const u8, loader: HostLoader): bool {
        * = path;
        * = loader;
        return false;
    }

    fn startBackgroundReads(paths: []const []const u8): bool {
        * = paths;
        return false;
    }

    fn readsInBackgroundAfterLoad(): bool { return false; }

    fn readInBackground(path: []const u8) {
        * = path;
    }

    fn isPluginSource(path: []const u8): bool {
        * = path;
        return false;
    }

    fn loaderOfCodeInPlaceOfTypedFile(path: []const u8): HostLoader? {
        * = path;
        return null;
    }

    fn mayLoadFilesAgain(): bool { return false; }

    fn loaderOfModuleForm(path: []const u8): HostLoader? {
        * = path;
        return null;
    }

    fn isLibraryFile(path: []const u8): bool {
        * = path;
        return false;
    }

    fn mayAnyFileBecomeMainModule(): bool { return false; }
    fn mayStartWorkers(): bool { return false; }

    fn isSeenOnlyByName(path: []const u8): bool {
        * = path;
        return false;
    }

    fn objectPrototypeTakesNames(): bool { return false; }

    fn hoistsTopLevelVariables(path: []const u8): bool {
        * = path;
        return false;
    }

    fn isEvaluatedText(path: []const u8): bool {
        * = path;
        return false;
    }

    fn parseCode(request: CodeParseRequest, text: []const u8): ParsedCode {
        let req = request;
        req.options.keeps_comments = true;
        if (f := _.vtable.parse_code) return f(_.ctx, req, text);
        return ParsedCode{ hir_handle: null, host_values: [], payload: null };
    }

    fn runMacros(request: MacroRequest): []const HostValue {
        * = request;
        return [];
    }

    fn transformTreeBeforeBinding(request: *EarlyTransformRequest): bool {
        * = request;
        return false;
    }

    fn transformTree(request: *TransformRequest): TreeChange {
        if (f := _.vtable.transform_tree) return f(_.ctx, request);
        return .Unchanged;
    }

    fn findSettledEvals(): []const CallId { return []; }

    fn writeDefinedPaths(request: *TransformRequest, defined_this: []const ExprId): TreeChange {
        * = request;
        * = defined_this;
        return .Unchanged;
    }

    fn declareConstants(): TreeChange { return .Unchanged; }
    fn copyFactories(): TreeChange { return .Unchanged; }

    fn finishFile(request: FinishedFile): []const HostResolution {
        * = request;
        return [];
    }

    fn followsImportsOnRequest(): bool { return false; }

    fn chooseImportsToFollow(files: []const ParsedFile): []const ImportChoice {
        * = files;
        return [];
    }
}

pub fn verifyEnclosingPackagePaths(): bool {
    const dep = EnclosingPackage{
        directory: "/app/node_modules/dep",
        name: "dep",
        version: "1.0.0",
    };
    const rel1 = dep.relativePath("/app/node_modules/dep/lib/index.js");
    const root = EnclosingPackage{
        directory: "/",
        name: "root",
        version: "1.0.0",
    };
    const rel2 = root.relativePath("/index.js");
    return std.mem.eql(u8, rel1, "lib/index.js") && std.mem.eql(u8, rel2, "index.js");
}
