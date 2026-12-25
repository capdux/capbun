// Source: bun-v1.5.0 src/aot/load/source_provider.rs | Eco: decouple

pub const FILE_NAMESPACE: []const u8 = "file";

pub err ProviderError { Failed, InvalidText, Build, OutOfMemory }
pub enum DataFailure: u8 { InvalidText, Build }
pub enum ImportKind: u8 { EntryPoint, Stmt, Require, Dynamic, RequireResolve, At, Url, Internal }
pub enum Loader: u8 {
    Js, Jsx, Ts, Tsx, Json, Jsonc, Toml, Yaml, Css, Text, File, Base64, Dataurl, Wasm, Html, Other,
    fn is_typescript(): bool { return _ == .Ts || _ == .Tsx; }
    fn name(): []const u8 {
        return switch (_) {
            .Js => "js", .Jsx => "jsx", .Ts => "ts", .Tsx => "tsx", .Json => "json", .Jsonc => "jsonc",
            .Toml => "toml", .Yaml => "yaml", .Css => "css", .Text => "text", .File => "file",
            .Base64 => "base64", .Dataurl => "dataurl", .Wasm => "wasm", .Html => "html", .Other => "other",
        };
    }
}
pub enum ReactCompilerMode: u8 { Disabled, Enabled, All }
pub enum JsxRuntime: u8 { Classic, Automatic }
pub enum SourceOrigin: u8 { File, Plugin }
pub enum FoundCode: u8 { NotFound, Found }
pub enum ImportMetaGlobMode: u8 { LeaveAsWritten, ExpandAndRecord }

pub struct ModuleName { namespace: []const u8, path: []const u8 }
pub struct AttrPair { key: []const u8, value: []const u8 }
pub struct ResolveRequest {
    specifier: []const u8,
    importer: ModuleName,
    is_importer_from_plugin: bool,
    resolve_dir: ([]const u8)?,
    kind: ImportKind,
    attributes: []const AttrPair,
}

pub union(enum) Resolution {
    NotHandled: void,
    Module: struct { namespace: std.array_list.Managed(u8), path: std.array_list.Managed(u8) },
    External: std.array_list.Managed(u8),
    ~init() {
        switch (_) {
            .Module m => { m.namespace.deinit(); m.path.deinit(); },
            .External s => s.deinit(),
            .NotHandled => {},
        }
    }
}

pub struct LoadRequest {
    module: ModuleName,
    default_loader: Loader,
    file_bytes: ([]const u8)? = null,
    attributes: []const AttrPair,
}

pub struct LoadedSource {
    contents: std.array_list.Managed(u8),
    loader: Loader,
    origin: SourceOrigin,
    resolve_dir: std.array_list.Managed(u8)? = null,
    ~init() { _.contents.deinit(); if (rd := _.resolve_dir) rd.deinit(); }
}

pub union(enum) Loaded {
    Source: LoadedSource,
    Deferred: void,
    NotFound: void,

    ~init() { switch (_) { .Source s => s.~init(), else => {} } }

    static fn from_file(allocator: std.mem.Allocator, file: ([]const u8)?, default_loader: Loader): Loaded! {
        if (bytes := file) {
            let buf = std.array_list.Managed(u8).init(allocator);
            errdefer buf.deinit();
            buf.appendSlice(bytes)?;
            return Loaded{ Source: LoadedSource{ contents: buf, loader: default_loader, origin: .File, resolve_dir: null } };
        }
        return Loaded{ NotFound: {} };
    }
}

pub struct DeferredLoad {
    namespace: std.array_list.Managed(u8),
    path: std.array_list.Managed(u8),
    answer: Loaded?,
    failed: bool = false,
    ~init() { _.namespace.deinit(); _.path.deinit(); if (a := _.answer) a.~init(); }
}

pub struct SourceFile { namespace: []const u8, path: []const u8, contents: []const u8, loader: Loader }
pub struct JsxSettings {
    runtime: JsxRuntime = .Automatic, is_development: bool = false,
    factory: []const []const u8 = "", fragment: []const []const u8 = "", import_source: []const u8 = "react",
}
pub struct TranspileSettings {
    jsx: JsxSettings = JsxSettings{},
    emits_decorator_metadata: bool = false,
    experimental_decorators: bool = false,
    use_define_for_class_fields: bool? = null,
}
pub struct ComponentFile {
    module: ModuleName, resolve_dir: ([]const u8)?, contents: []const u8,
    loader: Loader, mode: ReactCompilerMode, settings: *const TranspileSettings, is_entry_point: bool,
}
pub struct EntryPointPaths { source: []const u8, output: []const u8 }
pub struct FolderPaths { root: []const u8 }
pub struct PathsOfProgram { entry_points: []const EntryPointPaths, folders: []const FolderPaths, program_files: []const EntryPointPaths }
pub struct RefusedText { path: []const u8, is_syntax_error: bool, message: []const u8, line: i32, column: i32, offset: usize, length: usize }
pub struct FoldOptions { enabled: bool = false }
pub struct Define { omit_unused_global_calls: bool = true }
pub struct FileSearch { path: []const u8 }
pub struct Msg { text: []const u8 }
pub struct ExpandedImportMetaGlob { start: i32, matched_count: usize }

pub struct Log {
    allocator: std.mem.Allocator,
    errors: std.array_list.Managed(std.array_list.Managed(u8)),
    static fn init(allocator: std.mem.Allocator): Log { return Log{ allocator: allocator, errors: std.array_list.Managed(std.array_list.Managed(u8)).init(allocator) }; }
    ~init() { for (*e of _.errors.items) e.deinit(); _.errors.deinit(); }
    fn has_errors(): bool { return _.errors.items.len > 0; }
    fn add_error(*_, msg: []const u8)! {
        let copy = std.array_list.Managed(u8).init(_.allocator);
        errdefer copy.deinit();
        copy.appendSlice(msg)?;
        _.errors.append(copy)?;
    }
}

pub union(enum) DataValue { EmptyObject: void, JsonText: std.array_list.Managed(u8), PlainString: std.array_list.Managed(u8) }
pub struct DataModule {
    value: DataValue,
    exports_keys: bool,
    ~init() {
        switch (_.value) {
            .JsonText s => s.deinit(),
            .PlainString s => s.deinit(),
            .EmptyObject => {},
        }
    }
}

pub struct JsxPragma {
    runtime: JsxRuntime = .Automatic,
    development: bool = false,
    factory: []const []const u8 = "",
    fragment: []const []const u8 = "",
    package_name: []const u8 = "react",
    classic_import_source: []const u8 = "react",
    import_source_ready: bool = false,
    fn set_import_source(*_) { _.import_source_ready = true; }
}

pub struct TSConfig {
    emit_decorator_metadata: bool? = null,
    experimental_decorators: bool? = null,
    use_define_for_class_fields: bool? = null,
}

pub struct ParserFeatures {
    allow_runtime: bool = false,
    trim_unused_imports: bool = false,
    no_macros: bool = false,
    top_level_await: bool = false,
    react_compiler: ReactCompilerMode = .Disabled,
    auto_import_jsx: bool = false,
    dead_code_elimination: bool = false,
}

pub struct ParserOptions {
    pragma: JsxPragma = JsxPragma{},
    loader: Loader = .Js,
    warn_about_unbundled_modules: bool = true,
    tree_shaking: bool = false,
    bundle: bool = false,
    is_entry_point: bool = false,
    import_meta_main_value: bool? = null,
    import_meta_glob: ImportMetaGlobMode = .LeaveAsWritten,
    resolve_dir: ([]const u8)? = null,
    ts_config: TSConfig = TSConfig{},
    features: ParserFeatures = ParserFeatures{},

    static fn init(pragma: JsxPragma, loader: Loader): ParserOptions { return ParserOptions{ pragma: pragma, loader: loader }; }
    fn apply_ts_config(*_, cfg: TSConfig) { _.ts_config = cfg; }
}

pub struct ResolveOutcome { resolution: Resolution, log: Log, ~init() { _.resolution.~init(); _.log.~init(); } }

pub fn is_short_blank_text(text: []const u8): bool {
    if (text.len >= 33) return false;
    for (b of text) { if (b != '\n' && b != '\r' && b != ' ') return false; }
    return true;
}

pub fn apply_jsx_settings(pragma: *JsxPragma, settings: *const JsxSettings) {
    pragma.runtime = settings.runtime;
    pragma.development = settings.is_development;
    if (settings.factory.len > 0) pragma.factory = settings.factory;
    if (settings.fragment.len > 0) pragma.fragment = settings.fragment;
    pragma.package_name = settings.import_source;
    pragma.classic_import_source = settings.import_source;
    pragma.set_import_source();
}

pub fn ts_config_of(settings: *const TranspileSettings): TSConfig {
    return TSConfig{
        emit_decorator_metadata: settings.emits_decorator_metadata,
        experimental_decorators: settings.experimental_decorators,
        use_define_for_class_fields: settings.use_define_for_class_fields,
    };
}

pub fn create_parser_options(loader: Loader, settings: *const TranspileSettings): ParserOptions {
    let pragma = JsxPragma{};
    apply_jsx_settings(&pragma, &settings.jsx);
    let options = ParserOptions.init(pragma, loader);
    options.warn_about_unbundled_modules = false;
    options.tree_shaking = true;
    options.apply_ts_config(ts_config_of(settings));
    options.features.allow_runtime = true;
    options.features.trim_unused_imports = loader.is_typescript();
    options.features.no_macros = true;
    options.features.top_level_await = true;
    return options;
}

fn parse_without_bundler(allocator: std.mem.Allocator, file: *const ComponentFile, define: (*const Define)?, import_meta_glob: ImportMetaGlobMode): bool! {
    let options = create_parser_options(file.loader, file.settings);
    options.bundle = true;
    options.is_entry_point = file.is_entry_point;
    options.import_meta_main_value = if (!file.is_entry_point) false else null;
    options.import_meta_glob = import_meta_glob;
    options.resolve_dir = file.resolve_dir;
    options.features.react_compiler = file.mode;
    options.features.auto_import_jsx = true;
    options.features.dead_code_elimination = true;
    const default_define = Define{ omit_unused_global_calls: true };
    const active_define = define ?? &default_define;
    * = active_define;
    let log = Log.init(allocator);
    defer log.~init();
    return !log.has_errors() && (file.contents.len > 0 || options.loader != .Wasm);
}

pub fn compile_components_without_bundler(allocator: std.mem.Allocator, file: *const ComponentFile, define: (*const Define)?): bool! {
    return parse_without_bundler(allocator, file, define, .LeaveAsWritten);
}

pub fn expand_globs_without_bundler(allocator: std.mem.Allocator, file: *const ComponentFile, define: (*const Define)?): std.array_list.Managed(ExpandedImportMetaGlob)! {
    let expanded = std.array_list.Managed(ExpandedImportMetaGlob).init(allocator);
    errdefer expanded.deinit();
    * = parse_without_bundler(allocator, file, define, .ExpandAndRecord)?;
    return expanded;
}

fn report_unsupported(log: *Log, feature: []const u8): ProviderError {
    log.add_error(feature) catch {};
    return error.Failed;
}

fn is_valid_json_text(bytes: []const u8): bool {
    let i: usize = 0;
    while (i < bytes.len && std.ascii.isWhitespace(bytes[i])) : (i += 1) {}
    if (i >= bytes.len) return true;
    const c = bytes[i];
    return c == '{' || c == '[' || c == '"' || c == 't' || c == 'f' || c == 'n' || c == '-' || (c >= '0' && c <= '9');
}

pub struct WithoutServices {
    allocator: std.mem.Allocator,

    fn work_beside_engine(paths: *const PathsOfProgram) { * = paths; }
    fn fold_options(): FoldOptions { return FoldOptions{}; }
    fn define(): (*const Define)? { return null; }
    fn outfile(): ([]const u8)? { return null; }

    fn resolve(request: *const ResolveRequest, log: *Log): Resolution!ProviderError {
        * = request; * = log;
        return Resolution{ NotHandled: {} };
    }

    fn resolve_all(requests: []const ResolveRequest): std.array_list.Managed(ResolveOutcome)! {
        let out = std.array_list.Managed(ResolveOutcome).init(_.allocator);
        errdefer { for (*r of out.items) r.~init(); out.deinit(); }
        for (req of requests) {
            let log = Log.init(_.allocator);
            errdefer log.~init();
            const res = _.resolve(&req, &log) catch Resolution{ NotHandled: {} };
            out.append(ResolveOutcome{ resolution: res, log: log })?;
        }
        return out;
    }

    fn find_file(search: *const FileSearch): FoundCode { * = search; return .NotFound; }
    fn is_named_by_tsconfig(search: *const FileSearch): bool { * = search; return false; }
    fn has_resolve_plugins(): bool { return false; }

    fn load(request: *const LoadRequest, log: *Log): Loaded!ProviderError {
        * = log;
        return Loaded.from_file(_.allocator, request.file_bytes, request.default_loader) catch return error.Failed;
    }

    fn has_load_plugin(module: ModuleName): bool {
        * = module;
        return false;
    }

    fn finish_deferred_loads(log: *Log): std.array_list.Managed(DeferredLoad) {
        * = log;
        return std.array_list.Managed(DeferredLoad).init(_.allocator);
    }

    /// The loader of a `data:` URL that is written where it is loaded, or `null` if left to runtime.
    fn data_url_loader(url: []const u8): Loader? {
        * = url;
        return null;
    }

    fn decode_data_url(url: []const u8): (std.array_list.Managed(u8)?) {
        * = url;
        return null;
    }

    fn loader_of_blob(mime: ([]const u8)?): Loader? {
        * = mime;
        return null;
    }

    fn write_url(text: []const u8, base: ([]const u8)?): (std.array_list.Managed(u8)?) {
        * = text;
        * = base;
        return null;
    }

    fn asset_paths_ignore_contents(): bool {
        return false;
    }

    fn set_embedded_contents(file: *const SourceFile, log: *Log): void!ProviderError {
        * = file;
        * = log;
    }

    fn keep_where_text_is_refused(refused: *const RefusedText) {
        * = refused;
    }

    /// `source_path`: where the file lies on the disk of the build.
    fn keep_bytes_of_data_file(source_path: []const u8) {
        * = source_path;
    }

    /// A compiled file that `node:fs` finds in the executable.
    fn keep_path_of_code_that_file_system_sees(source_path: []const u8) {
        * = source_path;
    }

    /// Whether `--asset` puts files into the executable.
    fn embeds_assets(): bool {
        return false;
    }

    /// How many folders above the root directory the highest `--asset` lies.
    fn highest_asset_level(): usize {
        return 0;
    }

    /// Whether `source_path` is a file that `node:fs` won't find unless `--asset` embeds it.
    fn is_embeddable_only_by_asset(module_path: []const u8, source_path: []const u8): bool {
        * = module_path;
        * = source_path;
        return false;
    }

    /// Whether an `--asset` names `source_path` or a parent folder.
    fn is_in_asset(source_path: []const u8): bool {
        * = source_path;
        return false;
    }

    /// Whether `module_path` is not a file of an installed package.
    fn is_own_module_of_project(module_path: []const u8): bool {
        * = module_path;
        return false;
    }

    /// Whether `source_path` is a file or folder of the program on build disk.
    fn is_on_disk(module_path: []const u8, source_path: []const u8): bool {
        * = module_path;
        * = source_path;
        return false;
    }

    /// Whether `keep_bytes_of_data_file` was called for `source_path` and `--asset` would embed it.
    fn is_embedding_undecided(module_path: []const u8, source_path: []const u8): bool {
        * = module_path;
        * = source_path;
        return false;
    }

    /// Whether `--asset` embeds `source_path` climbing two or more folders above root.
    fn is_asset_unreachable(module_path: []const u8, source_path: []const u8): bool {
        * = module_path;
        * = source_path;
        return false;
    }

    /// The first link between the innermost `--asset` around `source_path` and that file.
    fn find_symlink_in_asset(source_path: []const u8): (std.array_list.Managed(u8)?) {
        * = source_path;
        return null;
    }

    /// Returns true if `embed_file_implicitly()` has embedded `source_path`.
    fn is_embedded_implicitly(source_path: []const u8): bool {
        * = source_path;
        return false;
    }

    /// The folder of the installed package that `module_path` is a file of.
    fn find_package_folder(module_path: []const u8): (std.array_list.Managed(u8)?) {
        * = module_path;
        return null;
    }

    /// Whether a search from an installed package misses `package.json` in the executable.
    fn search_misses_manifest(module_path: []const u8, folder: []const u8): bool {
        * = module_path;
        * = folder;
        return false;
    }

    /// Embeds `source_path` read through a build-time known path when eligible.
    fn embed_file_implicitly(entry_path: []const u8, module_path: []const u8, source_path: []const u8): bool {
        * = entry_path;
        * = module_path;
        * = source_path;
        return false;
    }

    /// The bytes of the file at `source_path`, if it holds WebAssembly.
    fn read_web_assembly(source_path: []const u8): (std.array_list.Managed(u8)?) {
        * = source_path;
        return null;
    }

    /// Embeds `source_path` if it lies in an installed package or is WebAssembly.
    fn embed_named_file(module_path: []const u8, source_path: []const u8): bool {
        * = module_path;
        * = source_path;
        return false;
    }

    fn list_files_to_embed(folder: []const u8, reaches_below: bool): std.array_list.Managed(std.array_list.Managed(u8)) {
        * = folder;
        * = reaches_below;
        return std.array_list.Managed(std.array_list.Managed(u8)).init(_.allocator);
    }

    fn list_addons_of_package(folder: []const u8): std.array_list.Managed(std.array_list.Managed(u8)) {
        * = folder;
        return std.array_list.Managed(std.array_list.Managed(u8)).init(_.allocator);
    }

    fn list_libraries_beside_addon(addon: []const u8): std.array_list.Managed(std.array_list.Managed(u8)) {
        * = addon;
        return std.array_list.Managed(std.array_list.Managed(u8)).init(_.allocator);
    }

    fn list_excluded_folder(folder: []const u8): (std.array_list.Managed(std.array_list.Managed(u8))?) {
        * = folder;
        return null;
    }

    fn warn_if_not_embedded(source_path: []const u8, warning: Msg) {
        * = source_path;
        * = warning;
    }

    fn parse_data_noting_files(file: *const SourceFile, log: *Log, note_file_read: *const fn ([]const u8, usize) void): DataModule!ProviderError {
        * = note_file_read;
        return _.parse_data(file, log);
    }

    fn parse_data(file: *const SourceFile, log: *Log): DataModule!ProviderError {
        if (file.loader == .Json || file.loader == .Jsonc) {
            let all_ws = true;
            for (b of file.contents) { if (!std.ascii.isWhitespace(b)) { all_ws = false; break; } }
            if (all_ws) return DataModule{ value: DataValue{ EmptyObject: {} }, exports_keys: true };
            if (is_valid_json_text(file.contents)) {
                let copy = std.array_list.Managed(u8).init(_.allocator);
                errdefer copy.deinit();
                copy.appendSlice(file.contents)?;
                return DataModule{ value: DataValue{ JsonText: copy }, exports_keys: true };
            }
            let msg = std.array_list.Managed(u8).init(_.allocator);
            defer msg.deinit();
            msg.append('"')?; msg.appendSlice(file.path)?; msg.appendSlice("\" is not valid JSON")?;
            log.add_error(msg.items)?;
            return error.InvalidText;
        }
        if (file.loader == .Text) {
            let copy = std.array_list.Managed(u8).init(_.allocator);
            errdefer copy.deinit();
            copy.appendSlice(file.contents)?;
            return DataModule{ value: DataValue{ PlainString: copy }, exports_keys: false };
        }
        let feature = std.array_list.Managed(u8).init(_.allocator);
        defer feature.deinit();
        feature.appendSlice("the \"")?;
        feature.appendSlice(file.loader.name())?;
        feature.appendSlice("\" loader without the bundler")?;
        * = report_unsupported(log, feature.items);
        return error.Build;
    }

    fn bundle_pages(pages: []const []const u8, log: *Log): std.array_list.Managed(std.array_list.Managed(u8))!ProviderError {
        if (pages.len == 0) return std.array_list.Managed(std.array_list.Managed(u8)).init(_.allocator);
        return report_unsupported(log, "an import of an HTML page without the bundler");
    }

    fn compile_components(file: *const ComponentFile): bool! { return compile_components_without_bundler(_.allocator, file, _.define()); }
    fn expand_globs(file: *const ComponentFile): std.array_list.Managed(ExpandedImportMetaGlob)! { return expand_globs_without_bundler(_.allocator, file, _.define()); }
    fn check_embedded_files(log: *Log): void!ProviderError { * = log; }
}
