// Source: bun-v1.5.0 src/sema/driver/compile/load.rs | Eco: standalone
//! Loads and configures a compilation program: resolves entry points, projects, libraries, and exclusions.

pub type FileId = u32;
pub const FILES_FREED_IN_A_RUN: usize = 32;
pub const NO_INDEX: usize = 0xFFFF_FFFF;

pub enum FileOrigin: u8 {
    Runtime,
    NoFile,
    ProgramSource,
    TestedSource,
    ProgramJavaScript,
    DependencySource,
    DependencyJavaScript,
    Declarations,
    EvaluatedText,
}

pub enum FileKind: u8 { Code, Declaration, Json }
pub enum CodeImportForm: u8 { Static, Macro, Guess }
pub enum CodeImportKind: u8 { EntryPoint, Import, Require }
pub enum ExternalKind: u8 { UncompiledCode, Other }
pub enum HostResolution: u8 { Unclaimed, Claimed }
pub enum CodeFailure: u8 { ModuleNotFound, Other }
pub enum JsxRuntime: u8 { Automatic, Classic }
pub enum CaseSensitivity: u8 { Sensitive, Insensitive }
pub enum RootFileMode: u8 { Unlisted, ListedAndFound, Listed }

pub union(enum) EntryPointFailure {
    BuiltinModule,
    External,
    NotFound: CodeFailure,
}

pub struct UnresolvedEntry {
    index: usize = 0,
    failure: EntryPointFailure = .BuiltinModule,
}

pub struct Diagnostic {
    file: FileId? = null,
    code: u32 = 0,
    start: u32 = 0,
    end: u32 = 0,
    message: []const u8 = "",
}

pub struct ConfigError {
    code: u32 = 0,
    first_arg: []const u8 = "",
}

pub struct WithoutBunTypes {
    incomplete_count: usize = 0,
    has_errors_with_bun_types: bool = false,
}

pub union(enum) BunTypes {
    Installed,
    InstalledAndNotNamed,
    Brought,
    Missing: WithoutBunTypes,
}

pub struct JsxSettings {
    runtime: JsxRuntime = .Automatic,
    import_source: []const u8 = "react",
    factory: []const []const u8 = [],
    fragment: []const []const u8 = [],
}

pub struct JsxOptionPair {
    name: []const u8 = "",
    value: []const u8 = "",
}

pub struct Buf<T> {
    ptr: ([*]T)? = null,
    len: usize = 0,
    cap: usize = 0,

    ~init() {
        if (p := _.ptr) {
            unsafe { std.heap.c_allocator.free(p[0.._.cap]); }
            _.ptr = null;
            _.len = 0;
            _.cap = 0;
        }
    }

    fn slice(): []const T {
        if (p := _.ptr) return unsafe { p[0.._.len] };
        let empty: [0]T = undefined;
        return empty[0..0];
    }

    fn mutSlice(*_): []T {
        if (p := _.ptr) return unsafe { p[0.._.len] };
        let empty: [0]T = undefined;
        return empty[0..0];
    }

    fn push(*_, val: T) {
        if (_.len == _.cap) {
            const nc: usize = if (_.cap == 0) 8 else _.cap * 2;
            unsafe {
                const mem = if (_.ptr != null)
                    std.heap.c_allocator.realloc(_.ptr.?[0.._.cap], nc) catch @panic("OOM")
                else
                    std.heap.c_allocator.alloc(T, nc) catch @panic("OOM");
                _.ptr = mem.ptr;
                _.cap = mem.len;
            }
        }
        if (_.ptr != null) {
            let p = _.ptr.?;
            unsafe { p[_.len] = val; }
            _.len += 1;
        }
    }

    fn pop(*_): T? {
        if (_.len == 0) return null;
        _.len -= 1;
        if (p := _.ptr) return unsafe { p[_.len] };
        return null;
    }

    fn clear(*_) { _.len = 0; }
    fn extendSlice(*_, items: []const T) { for (it of items) _.push(it); }
    fn fill(*_, count: usize, val: T) { let i: usize = 0; while (i < count) : (i += 1) _.push(val); }
}

pub struct PathBuf {
    bytes: Buf<u8> = Buf<u8>{},

    static fn fromSlice(s: []const u8): PathBuf {
        let p = PathBuf{};
        p.bytes.extendSlice(s);
        return p;
    }

    fn slice(): []const u8 { return _.bytes.slice(); }
    fn isEmpty(): bool { return _.bytes.len == 0; }
    fn setFrom(*_, s: []const u8) { _.bytes.clear(); _.bytes.extendSlice(s); }
    fn appendSlice(*_, s: []const u8) { _.bytes.extendSlice(s); }

    ~init() {}
}

pub struct Options {
    emit_decorator_metadata: bool = false,
    experimental_decorators: bool = false,
    allows_es_module_mark: bool = false,
    builds_executable: bool = false,
    specifies_lib: bool = false,
    orders_files_as_listed: bool = false,
    emits_declarations: bool = false,
    allow_js: bool = false,
    resolve_json_module: bool = false,
    names_bun_types_by_itself: bool = false,
    own_roots: usize? = null,
    current_directory: []const u8 = "",
    lib_dir: []const u8 = "",
    declarations_of_last_resort: []const u8 = "",
    type_root_of_last_resort: ([]const u8)? = null,
    libs: Buf<[]const u8> = Buf<[]const u8>{},
    custom_conditions: Buf<[]const u8> = Buf<[]const u8>{},
    type_roots: Buf<[]const u8> = Buf<[]const u8>{},
    types_list: Buf<[]const u8> = Buf<[]const u8>{},
    has_types: bool = false,
    files: Buf<[]const u8> = Buf<[]const u8>{},

    fn transpileAs(*_, other: Options) {
        _.experimental_decorators = other.experimental_decorators;
        _.emit_decorator_metadata = other.emit_decorator_metadata;
    }

    fn effectiveTypeRoots(): []const []const u8 {
        return _.type_roots.slice();
    }

    ~init() {}
}

pub struct Project {
    config_path: []const u8 = "",
    options: Options = Options{},
    files: Buf<[]const u8> = Buf<[]const u8>{},
    errors: Buf<ConfigError> = Buf<ConfigError>{},
    has_unlisted_files: bool = false,
    only_references: bool = false,

    fn onlyHasReferences(): bool { return _.only_references; }

    ~init() {}
}

pub struct CodeOptions {
    working_directory: []const u8 = "",
    tsconfig_override: ([]const u8)? = null,
    transpiles_by_working_directory: bool = false,
    allows_es_module_mark: bool = false,
    builds_executable: bool = false,
    custom_conditions: []const []const u8 = [],
    jsx: JsxSettings = JsxSettings{},
}

pub union(enum) Libs {
    Bundled,
    Directory: []const u8,
}

pub union(enum) EntryPoints {
    Written: []const []const u8,
    WrittenAndFound: []const []const u8,
    Resolved: []const []const u8,
}

pub struct CompileRequest {
    entry_points: EntryPoints = EntryPoints{ Resolved: [] },
    code: CodeOptions = CodeOptions{},
    libs: Libs = .Bundled,
    project_origin: FileOrigin = .ProgramSource,
}

pub struct CodeRequest {
    specifier: []const u8 = "",
    importer: []const u8 = "",
    directory: []const u8 = "",
    kind: CodeImportKind = .EntryPoint,
    form: CodeImportForm = .Static,
}

pub struct ResolvedFile {
    path: []const u8 = "",
    has_host_module: bool = false,
}

pub union(enum) CodeResolution {
    File: ResolvedFile,
    HostModule,
    External: []const u8,
    ExternalUncompiled: []const u8,
    NotFound: CodeFailure,
    Erased,
}

pub struct ComputedName {
    prefix: []const u8 = "",
    suffix: ([]const u8)? = null,
}

pub struct LoadFailure {
    unresolved_entry_points: Buf<UnresolvedEntry> = Buf<UnresolvedEntry>{},
    diagnostics: Buf<Diagnostic> = Buf<Diagnostic>{},

    ~init() {}
}

pub struct LoadedProgram {
    project_origin: FileOrigin = .ProgramSource,
    bun_types: BunTypes = .Installed,
    has_configuration_file: bool = false,
    root_mode: RootFileMode = .Listed,
    files_that_project_excludes: Buf<FileId> = Buf<FileId>{},
    diagnostics: Buf<Diagnostic> = Buf<Diagnostic>{},
    origins: Buf<FileOrigin> = Buf<FileOrigin>{},

    ~init() {}
}

pub union(enum) LoadOutcome {
    Ok: LoadedProgram,
    Err: LoadFailure,
}

pub struct ModuleInfo {
    file_name: []const u8 = "",
    kind: FileKind = .Code,
    is_leaf: bool = false,
    imports: []const FileId = [],
}

pub struct FilesView {
    ctx: *!? = null,
    modules_len: usize = 0,
    brings_declarations_flag: bool = false,
    module_fn: (*const fn (*!?, FileId) ModuleInfo)? = null,
    is_compiled_fn: (*const fn (*!?, FileId) bool)? = null,
    free_tree_fn: (*const fn (*!?, FileId))? = null,
    settle_text_fn: (*const fn (*!?, FileId, bool))? = null,

    fn module(file: FileId): ModuleInfo {
        if (f := _.module_fn) return f(_.ctx, file);
        return ModuleInfo{};
    }
    fn isCompiled(file: FileId): bool {
        if (f := _.is_compiled_fn) return f(_.ctx, file);
        return false;
    }
    fn freeTree(file: FileId) {
        if (f := _.free_tree_fn) f(_.ctx, file);
    }
    fn settleText(file: FileId, keep: bool) {
        if (f := _.settle_text_fn) f(_.ctx, file, keep);
    }
}

pub type OptSlice = ([]const u8)?;

pub struct CodeHostView {
    ctx: *!? = null,
    case_sensitivity: CaseSensitivity = .Sensitive,
    compiler_decls: []const []const u8 = [],
    decls_beside_bun_types: []const []const u8 = [],
    decls_in_place_of_bun_types: ([]const u8)? = null,
    type_root_in_place_of_bun_types: ([]const u8)? = null,
    is_file_fn: (*const fn (*!?, []const u8) bool)? = null,
    is_dir_fn: (*const fn (*!?, []const u8) bool)? = null,
    resolve_runtime_fn: (*const fn (*!?, []const u8) HostResolution)? = null,
    resolve_code_fn: (*const fn (*!?, CodeRequest) CodeResolution)? = null,
    find_config_fn: (*const fn (*!?, []const u8) OptSlice)? = null,
    find_config_in_fn: (*const fn (*!?, []const u8) OptSlice)? = null,
    diagnostic_fn: (*const fn (*!?, []const u8, ConfigError) Diagnostic)? = null,
    loaded_fn: (*const fn (*!?))? = null,

    fn isFile(path: []const u8): bool {
        if (f := _.is_file_fn) return f(_.ctx, path);
        return false;
    }
    fn isDir(path: []const u8): bool {
        if (f := _.is_dir_fn) return f(_.ctx, path);
        return false;
    }
    fn resolveRuntimeModule(spec: []const u8): HostResolution {
        if (f := _.resolve_runtime_fn) return f(_.ctx, spec);
        return .Unclaimed;
    }
    fn resolveCode(req: CodeRequest): CodeResolution {
        if (f := _.resolve_code_fn) return f(_.ctx, req);
        return .Erased;
    }
    fn findConfig(dir: []const u8): ([]const u8)? {
        if (f := _.find_config_fn) return f(_.ctx, dir);
        return null;
    }
    fn findConfigIn(dir: []const u8): ([]const u8)? {
        if (f := _.find_config_in_fn) return f(_.ctx, dir);
        return null;
    }
    fn diagnosticFromConfig(config_path: []const u8, ce: ConfigError): Diagnostic {
        if (f := _.diagnostic_fn) return f(_.ctx, config_path, ce);
        return Diagnostic{ code: ce.code, message: ce.first_arg };
    }
    fn notifyLoaded() {
        if (f := _.loaded_fn) f(_.ctx);
    }
}

pub fn directoryOf(path: []const u8): []const u8 {
    if (slash := std.mem.lastIndexOfScalar(u8, path, '/')) {
        return path[0..slash];
    }
    return "";
}

pub fn isTypeScriptFileName(path: []const u8): bool {
    return std.mem.endsWith(u8, path, ".ts")
        || std.mem.endsWith(u8, path, ".tsx")
        || std.mem.endsWith(u8, path, ".mts")
        || std.mem.endsWith(u8, path, ".cts");
}

pub fn isJavaScriptFileName(path: []const u8): bool {
    return std.mem.endsWith(u8, path, ".js")
        || std.mem.endsWith(u8, path, ".jsx")
        || std.mem.endsWith(u8, path, ".mjs")
        || std.mem.endsWith(u8, path, ".cjs");
}

pub fn isSamePath(a: []const u8, b: []const u8, cs: CaseSensitivity): bool {
    if (cs == .Sensitive) return std.mem.eql(u8, a, b);
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (std.ascii.toLower(a[i]) != std.ascii.toLower(b[i])) return false;
    }
    return true;
}

fn containsSlice(list: []const []const u8, needle: []const u8): bool {
    for (item of list) {
        if (std.mem.eql(u8, item, needle)) return true;
    }
    return false;
}

fn joinTwo(a: []const u8, b: []const u8, out: *PathBuf) {
    out.setFrom(a);
    if (a.len > 0 && b.len > 0 && a[a.len - 1] != '/' && b[0] != '/') {
        out.bytes.push('/');
    }
    out.appendSlice(b);
}

pub fn reachByImports(files: FilesView, seeds: []const FileId): Buf<bool> {
    let is_reached = Buf<bool>{};
    is_reached.fill(files.modules_len, false);
    let pending = Buf<FileId>{};
    pending.extendSlice(seeds);
    let reached_sl = is_reached.mutSlice();
    while (file := pending.pop()) {
        const idx: usize = @intCast(file);
        if (idx >= reached_sl.len || reached_sl[idx]) continue;
        reached_sl[idx] = true;
        const mod = files.module(file);
        pending.extendSlice(mod.imports);
    }
    return is_reached;
}

pub fn findFilesThatOnlyLeadFrom(files: FilesView, excluded: []const []const u8): Buf<FileId> {
    let result = Buf<FileId>{};
    if (excluded.len == 0) return result;
    let excl_roots = Buf<FileId>{};
    let i: usize = 0;
    while (i < files.modules_len) : (i += 1) {
        const fid: FileId = @intCast(i);
        const name = files.module(fid).file_name;
        if (containsSlice(excluded, name)) excl_roots.push(fid);
    }
    const from_excluded = reachByImports(files, excl_roots.slice());
    const from_excl_sl = from_excluded.slice();
    let rest_roots = Buf<FileId>{};
    let j: usize = 0;
    while (j < files.modules_len) : (j += 1) {
        if (!from_excl_sl[j]) rest_roots.push(@intCast(j));
    }
    const from_rest = reachByImports(files, rest_roots.slice());
    const from_rest_sl = from_rest.slice();
    let k: usize = 0;
    while (k < files.modules_len) : (k += 1) {
        if (from_excl_sl[k] && !from_rest_sl[k]) {
            result.push(@intCast(k));
        }
    }
    return result;
}

pub fn freeUnreadLeaves(files: FilesView) {
    let start: usize = 0;
    while (start < files.modules_len) : (start += FILES_FREED_IN_A_RUN) {
        const end = if (start + FILES_FREED_IN_A_RUN <= files.modules_len) start + FILES_FREED_IN_A_RUN else files.modules_len;
        let idx = start;
        while (idx < end) : (idx += 1) {
            const fid: FileId = @intCast(idx);
            const mod = files.module(fid);
            const is_unread = mod.is_leaf && mod.kind == .Code && !files.isCompiled(fid);
            if (is_unread) {
                files.freeTree(fid);
            }
            files.settleText(fid, !is_unread);
        }
    }
}

pub fn configurationDiagnostics(
    host: CodeHostView,
    config_path: []const u8,
    errors: []const ConfigError,
): Buf<Diagnostic> {
    let out = Buf<Diagnostic>{};
    for (ce of errors) {
        out.push(host.diagnosticFromConfig(config_path, ce));
    }
    return out;
}

pub struct FileFinder {
    host: CodeHostView = CodeHostView{},
    code: CodeOptions = CodeOptions{},

    static fn create(host: CodeHostView, code: CodeOptions): FileFinder {
        return FileFinder{ host: host, code: code };
    }

    fn findEntryPoint(specifier: []const u8): ([]const u8)? {
        return _.findEntryPointAs(specifier, .Static);
    }

    fn findEntryPointOnDisk(specifier: []const u8): ([]const u8)? {
        return _.findEntryPointAs(specifier, .Macro);
    }

    fn findGuessedEntryPoint(specifier: []const u8): ([]const u8)? {
        return _.findEntryPointAs(specifier, .Guess);
    }

    fn findEntryPointAs(specifier: []const u8, form: CodeImportForm): ([]const u8)? {
        const res = _.host.resolveCode(CodeRequest{
            specifier: specifier,
            importer: "",
            directory: _.code.working_directory,
            kind: .EntryPoint,
            form: form,
        });
        return switch (res) {
            .File f => if (!f.has_host_module) f.path else null,
            else => null,
        };
    }

    fn findImport(importer: []const u8, specifier: []const u8): ([]const u8)? {
        return _.findLoaded(importer, specifier, .Import);
    }

    fn findRequired(importer: []const u8, specifier: []const u8): ([]const u8)? {
        return _.findLoaded(importer, specifier, .Require);
    }

    fn findLoaded(importer: []const u8, specifier: []const u8, kind: CodeImportKind): ([]const u8)? {
        const res = _.host.resolveCode(CodeRequest{
            specifier: specifier,
            importer: importer,
            directory: directoryOf(importer),
            kind: kind,
            form: .Macro,
        });
        return switch (res) {
            .File f => if (!f.has_host_module) f.path else null,
            .ExternalUncompiled p => p,
            else => null,
        };
    }
}

pub fn resolveNamesKnownInPart(
    host: CodeHostView,
    directory: []const u8,
    names: []const ComputedName,
): Buf<[]const u8> {
    let out = Buf<[]const u8>{};
    for (entry of names) {
        const res = host.resolveCode(CodeRequest{
            specifier: entry.prefix,
            importer: "",
            directory: directory,
            kind: .EntryPoint,
            form: .Static,
        });
        switch (res) {
            .File f => { if (!f.has_host_module) out.push(f.path); },
            else => {},
        }
    }
    return out;
}

pub fn resolveEntryPoints(
    host: CodeHostView,
    code: CodeOptions,
    specifiers: []const []const u8,
    out_paths: *Buf<[]const u8>,
    out_failures: *Buf<UnresolvedEntry>,
): bool {
    out_paths.clear();
    out_failures.clear();
    let idx: usize = 0;
    while (idx < specifiers.len) : (idx += 1) {
        const spec = specifiers[idx];
        const res = host.resolveCode(CodeRequest{
            specifier: spec,
            importer: "",
            directory: code.working_directory,
            kind: .EntryPoint,
            form: .Static,
        });
        switch (res) {
            .File f => {
                if (!f.has_host_module) {
                    out_paths.push(f.path);
                    continue;
                }
                out_failures.push(UnresolvedEntry{ index: idx, failure: .BuiltinModule });
            },
            .HostModule => out_failures.push(UnresolvedEntry{ index: idx, failure: .BuiltinModule }),
            .External, .ExternalUncompiled => out_failures.push(UnresolvedEntry{ index: idx, failure: .External }),
            .NotFound nf => {
                if (host.resolveRuntimeModule(spec) != .Unclaimed) {
                    out_failures.push(UnresolvedEntry{ index: idx, failure: .BuiltinModule });
                } else {
                    out_failures.push(UnresolvedEntry{ index: idx, failure: EntryPointFailure{ NotFound: nf } });
                }
            },
            .Erased => out_failures.push(UnresolvedEntry{ index: idx, failure: EntryPointFailure{ NotFound: .ModuleNotFound } }),
        }
    }
    return out_failures.len == 0;
}

pub fn findConfigOfProgram(host: CodeHostView, code: CodeOptions, directory: []const u8): ([]const u8)? {
    const found_opt = host.findConfig(directory);
    if (found_opt == null) return null;
    const found = found_opt.?;
    const found_dir = directoryOf(found);
    let is_of_project = false;
    if (std.mem.startsWith(u8, code.working_directory, found_dir)) {
        const rest = code.working_directory[found_dir.len..];
        is_of_project = rest.len == 0 || rest[0] == '/';
    }
    const is_of_dep = !is_of_project && (std.mem.indexOf(u8, found, "/node_modules/") != null);
    return if (!is_of_dep) found else null;
}

struct ProjectBucket {
    config_path: ([]const u8)? = null,
    first: usize = 0,
    count: usize = 0,
}

fn optSliceEql(a: ([]const u8)?, b: ([]const u8)?): bool {
    if (a == null && b == null) return true;
    if (a == null || b == null) return false;
    return std.mem.eql(u8, a.?, b.?);
}

pub fn firstEntryPointOfLargestProject(
    host: CodeHostView,
    code: CodeOptions,
    entry_paths: []const []const u8,
): usize {
    let projects = Buf<ProjectBucket>{};
    let pos: usize = 0;
    while (pos < entry_paths.len) : (pos += 1) {
        const folder = directoryOf(entry_paths[pos]);
        const cfg = findConfigOfProgram(host, code, folder);
        let found_idx: usize? = null;
        const psl = projects.slice();
        let i: usize = 0;
        while (i < psl.len) : (i += 1) {
            if (optSliceEql(psl[i].config_path, cfg)) {
                found_idx = i;
                break;
            }
        }
        if (idx := found_idx) {
            let mut_sl = projects.mutSlice();
            mut_sl[idx].count += 1;
        } else {
            projects.push(ProjectBucket{ config_path: cfg, first: pos, count: 1 });
        }
    }
    let best_first: usize = 0;
    let best_count: usize = 0;
    let has_best = false;
    for (p of projects.slice()) {
        if (p.config_path != null) {
            if (!has_best || p.count > best_count) {
                best_count = p.count;
                best_first = p.first;
                has_best = true;
            }
        }
    }
    return best_first;
}

pub fn optionsOfJsx(settings: JsxSettings): Buf<JsxOptionPair> {
    let out = Buf<JsxOptionPair>{};
    const default = JsxSettings{};
    switch (settings.runtime) {
        .Automatic => {
            if (!std.mem.eql(u8, settings.import_source, default.import_source)) {
                out.push(JsxOptionPair{ name: "jsxImportSource", value: settings.import_source });
            }
        },
        .Classic => {
            out.push(JsxOptionPair{ name: "jsx", value: "react" });
            if (settings.factory.len > 0) {
                out.push(JsxOptionPair{ name: "jsxFactory", value: settings.factory[0] });
            }
            if (settings.fragment.len > 0) {
                out.push(JsxOptionPair{ name: "jsxFragmentFactory", value: settings.fragment[0] });
            }
        },
    }
    return out;
}

pub fn defaultProject(code: CodeOptions, entry_paths: []const []const u8): Project {
    let proj = Project{};
    proj.options.current_directory = code.working_directory;
    for (path of entry_paths) {
        if (isTypeScriptFileName(path)) proj.files.push(path);
    }
    return proj;
}

pub fn chooseLibraries(host: CodeHostView, options: *Options, libs: Libs): bool {
    options.lib_dir = switch (libs) {
        .Bundled => "/$bunfs/libs",
        .Directory dir => dir,
    };
    let tmp = PathBuf{};
    let has_bun_types = false;
    for (root of options.effectiveTypeRoots()) {
        joinTwo(root, "bun/package.json", *tmp);
        if (host.isFile(tmp.slice())) {
            has_bun_types = true;
            break;
        }
    }
    if (has_bun_types) {
        nameBunTypes(options);
    }
    return has_bun_types;
}

pub fn nameBunTypes(options: *Options) {
    options.has_types = true;
    for (name of options.types_list.slice()) {
        if (std.mem.eql(u8, name, "bun") || std.mem.eql(u8, name, "bun-types") || std.mem.eql(u8, name, "*")) {
            return;
        }
    }
    options.types_list.push("bun");
    options.names_bun_types_by_itself = true;
}

pub fn takeBunTypesOfHost(host: CodeHostView, options: *Options): bool {
    if (root := host.type_root_in_place_of_bun_types) {
        takeBunTypesBelow(root, host, options);
        return true;
    }
    return false;
}

pub fn takeBunTypesBelow(root: []const u8, host: CodeHostView, options: *Options) {
    let tmp = PathBuf{};
    let has_bun_types_pkg = false;
    for (r of options.effectiveTypeRoots()) {
        joinTwo(r, "bun-types/package.json", *tmp);
        if (host.isFile(tmp.slice())) {
            has_bun_types_pkg = true;
            break;
        }
        if (std.mem.endsWith(u8, r, "/@types")) {
            const parent = r[0 .. r.len - "/@types".len];
            joinTwo(parent, "bun-types/package.json", *tmp);
            if (host.isFile(tmp.slice())) {
                has_bun_types_pkg = true;
                break;
            }
        }
    }
    options.type_root_of_last_resort = root;
    const named: []const u8 = if (has_bun_types_pkg) "bun-types" else "bun";
    const other: []const u8 = if (has_bun_types_pkg) "bun" else "bun-types";
    options.has_types = true;
    let kept = Buf<[]const u8>{};
    let has_named = false;
    for (name of options.types_list.slice()) {
        if (!std.mem.eql(u8, name, other)) {
            if (std.mem.eql(u8, name, named)) has_named = true;
            kept.push(name);
        }
    }
    if (!has_named) kept.push(named);
    options.types_list.clear();
    options.types_list.extendSlice(kept.slice());
}

fn filterProjectErrors(project: *Project) {
    if (project.options.emit_decorator_metadata && !project.options.experimental_decorators) {
        project.options.experimental_decorators = true;
        let kept = Buf<ConfigError>{};
        for (ce of project.errors.slice()) {
            if (ce.code == 5052 && std.mem.eql(u8, ce.first_arg, "emitDecoratorMetadata")) continue;
            kept.push(ce);
        }
        project.errors.clear();
        project.errors.extendSlice(kept.slice());
    }
    let kept2 = Buf<ConfigError>{};
    for (ce of project.errors.slice()) {
        if (ce.code == 18003 || ce.code == 18002) continue;
        kept2.push(ce);
    }
    project.errors.clear();
    project.errors.extendSlice(kept2.slice());
}

pub fn addRootFilesFromProject(program: *Project, other_files: []const []const u8) {
    const allows_js = program.options.allow_js;
    const resolves_json = program.options.resolve_json_module;
    for (path of other_files) {
        const ok_js = allows_js || !isJavaScriptFileName(path);
        const ok_json = resolves_json || !std.mem.endsWith(u8, path, ".json");
        if (ok_js && ok_json && !containsSlice(program.files.slice(), path)) {
            program.files.push(path);
        }
    }
}

pub struct ReferencedProjectEntry {
    files: []const []const u8 = [],
    taken: bool = false,
}

pub struct ReferencedProjects {
    entries: Buf<ReferencedProjectEntry> = Buf<ReferencedProjectEntry>{},

    fn add(*_, files: []const []const u8) {
        _.entries.push(ReferencedProjectEntry{ files: files, taken: false });
    }

    fn takeProjectOf(*_, path: []const u8): ([]const []const u8)? {
        let sl = _.entries.mutSlice();
        let i: usize = 0;
        while (i < sl.len) : (i += 1) {
            if (sl[i].taken) continue;
            if (containsSlice(sl[i].files, path)) {
                sl[i].taken = true;
                return sl[i].files;
            }
        }
        return null;
    }

    ~init() {}
}

pub fn loadProgram(host: CodeHostView, request: CompileRequest, files_view: FilesView): LoadOutcome {
    let entry_paths = Buf<[]const u8>{};
    let failures = Buf<UnresolvedEntry>{};
    switch (request.entry_points) {
        .Written specs, .WrittenAndFound specs => {
            if (!resolveEntryPoints(host, request.code, specs, *entry_paths, *failures)) {
                return LoadOutcome{ Err: LoadFailure{ unresolved_entry_points: move failures } };
            }
        },
        .Resolved paths => entry_paths.extendSlice(paths),
    }

    let project = defaultProject(request.code, entry_paths.slice());
    const first_idx = if (request.code.tsconfig_override != null)
        0
    else
        firstEntryPointOfLargestProject(host, request.code, entry_paths.slice());
    if (first_idx < entry_paths.len) {
        const dir = directoryOf(entry_paths.slice()[first_idx]);
        if (cfg := findConfigOfProgram(host, request.code, dir)) {
            project.config_path = cfg;
        }
    }
    filterProjectErrors(*project);

    project.options.allows_es_module_mark = request.code.allows_es_module_mark;
    project.options.builds_executable = request.code.builds_executable;
    project.options.current_directory = request.code.working_directory;
    project.options.custom_conditions.extendSlice(request.code.custom_conditions);

    const has_bun_types_installed = chooseLibraries(host, *project.options, request.libs);
    const is_application = request.project_origin != .Runtime;
    const brings_bun_types = is_application && !has_bun_types_installed && takeBunTypesOfHost(host, *project.options);
    const has_bun_types = has_bun_types_installed || brings_bun_types;
    const is_after_bun_init = is_application && has_bun_types && project.config_path.len == 0;
    if (is_after_bun_init && !project.options.specifies_lib) {
        project.options.libs.clear();
        project.options.libs.push("esnext");
    }
    project.options.orders_files_as_listed = !is_application;

    let last_files = Buf<[]const u8>{};
    if (is_application && has_bun_types) {
        last_files.extendSlice(host.decls_beside_bun_types);
    }
    if (is_application && !has_bun_types_installed) {
        if (p := host.decls_in_place_of_bun_types) {
            project.options.declarations_of_last_resort = p;
            last_files.push(p);
        }
    }

    let listed_files = Buf<[]const u8>{};
    listed_files.extendSlice(host.compiler_decls);
    listed_files.extendSlice(project.files.slice());
    listed_files.extendSlice(last_files.slice());

    const finds_entry_points = switch (request.entry_points) {
        .WrittenAndFound => true,
        else => false,
    };
    let root_mode: RootFileMode = .Listed;
    if (project.has_unlisted_files) {
        project.options.own_roots = 0xFFFF_FFFF_FFFF_FFFF;
        root_mode = .Unlisted;
    } else if (finds_entry_points) {
        project.options.own_roots = 0xFFFF_FFFF_FFFF_FFFF;
        project.options.files.extendSlice(listed_files.slice());
        root_mode = .ListedAndFound;
    } else {
        project.options.own_roots = listed_files.len;
        project.options.files.extendSlice(listed_files.slice());
        root_mode = .Listed;
    }
    project.options.emits_declarations = false;

    host.notifyLoaded();
    freeUnreadLeaves(files_view);

    const bun_types: BunTypes = if (has_bun_types_installed && files_view.brings_declarations_flag && is_application)
        .InstalledAndNotNamed
    else if (!is_application || has_bun_types_installed)
        .Installed
    else if (brings_bun_types)
        .Brought
    else
        BunTypes{ Missing: WithoutBunTypes{} };

    const diags = configurationDiagnostics(host, project.config_path, project.errors.slice());
    return LoadOutcome{
        Ok: LoadedProgram{
            project_origin: request.project_origin,
            bun_types: bun_types,
            has_configuration_file: project.config_path.len > 0,
            root_mode: root_mode,
            diagnostics: move diags,
        },
    };
}
