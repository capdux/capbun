// Source: bun-v1.5.0 src/bundler/aot/options.rs | Eco: decouple
//! Translates bundler options into AOT compilation options, entry-point lists, and path templates.

import builtin from "builtin";
import ism from "../input_source_map.cp";
import aot_paths from "./paths.cp";

pub type OwnedBytes = ism.OwnedBytes;
pub const OwnedList = ism.OwnedList;
pub const MAX_PATH_BYTES = aot_paths.MAX_PATH_BYTES;
pub const NO_SCRIPT_TO_START: []const u8 = "No script entry point to start";
pub const DEFAULT_ENTRY_NAMING: []const u8 = "[dir]/[name].[ext]";

pub err OptionsError { UnsupportedOption, InvalidPath, DuplicateOutput, MissingScript }

pub enum OutputFormat: u8 { Esm = 0, Cjs = 1, Iife = 2, InternalBakeDev = 3 }
pub enum BuildTarget: u8 { Bun = 0, Browser = 1, Node = 2, BunMacro = 3, ServerComponentsSsr = 4 }
pub enum PackagesOption: u8 { Bundle = 0, External = 1 }
pub enum AllowUnresolvedKind: u8 { All = 0, None = 1, Patterns = 2 }
pub enum JsxRuntimeKind: u8 { Classic = 0, Automatic = 1, None = 2 }
pub enum TargetImageForm: u8 { MachO = 0, Elf = 1, Pe = 2 }
pub enum PlaceholderField: u8 { Name = 0, Dir = 1, Ext = 2, Hash = 3, Target = 4 }

pub enum Loader: u8 {
    Js = 0, Jsx = 1, Ts = 2, Tsx = 3, Css = 4, LocalCss = 5, GlobalCss = 6,
    Html = 7, Json = 8, File = 9, Wasm = 10, Napi = 11, Sqlite = 12, SqliteEmbedded = 13, Text = 14,
    fn isCss(): bool { return _ == .Css || _ == .LocalCss || _ == .GlobalCss; }
}

pub struct ExecutableIdentity { bytes: [16]u8 = [ 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 ] }

fn dropBytesList(list: *OwnedList<OwnedBytes>) {
    for (*it of list.sliceMut()) { it.~init(); }
    list.~init();
}

pub struct OptionsLog {
    errors: usize = 0, messages: OwnedList<OwnedBytes> = OwnedList<OwnedBytes>.init(),
    static fn init(): OptionsLog { return OptionsLog{ errors: 0, messages: OwnedList<OwnedBytes>.init() }; }
    fn addError(*_, msg: []const u8) { _.errors += 1; _.messages.append(OwnedBytes.fromSlice(msg)); }
    fn addUnsupported(*_, arg: []const u8) {
        let msg = OwnedBytes.fromSlice("Unsupported option: "); msg.appendSlice(arg);
        _.errors += 1; _.messages.append(move msg);
    }
    fn addLongPath(*_, kind: []const u8, path: []const u8) {
        let msg = OwnedBytes.fromSlice("the ");
        msg.appendSlice(kind); msg.appendSlice(" \""); msg.appendSlice(path); msg.appendSlice("\" is too long");
        _.errors += 1; _.messages.append(move msg);
    }
    ~init() { dropBytesList(*_.messages); }
}

pub struct BytesPair {
    first: OwnedBytes = OwnedBytes.init(), second: OwnedBytes = OwnedBytes.init(),
    static fn fromSlices(a: []const u8, b: []const u8): BytesPair { return BytesPair{ first: OwnedBytes.fromSlice(a), second: OwnedBytes.fromSlice(b) }; }
    ~init() { _.first.~init(); _.second.~init(); }
}

pub struct LoaderEntry { extension: OwnedBytes = OwnedBytes.init(), loader: Loader = .Js, ~init() { _.extension.~init(); } }
pub struct FileMapEntry { key: []const u8 = "", contents: []const u8 = "" }
pub struct FileMap {
    entries: []const FileMapEntry = [],
    fn contains(path: []const u8): bool { for (entry of _.entries) { if (std.mem.eql(u8, entry.key, path)) return true; } return false; }
}
pub struct InMemoryPathEntry { path: OwnedBytes = OwnedBytes.init(), key: []const u8 = "", contents: []const u8 = "", ~init() { _.path.~init(); } }
pub struct JsxPragma {
    runtime: JsxRuntimeKind = .Automatic, development: bool = false, factory: []const []const u8 = [],
    fragment: []const []const u8 = [], package_name: []const u8 = "", side_effects: bool = false,
}
pub struct ApiJsx { runtime: JsxRuntimeKind = .None, factory: []const u8 = "", fragment: []const u8 = "", import_source: []const u8 = "" }
pub struct JsxStated { runtime: bool = false, factory: bool = false, fragment: bool = false, import_source: bool = false }
pub struct JsxSettings {
    runtime: JsxRuntimeKind = .Automatic, is_development: bool = false,
    factory: OwnedList<OwnedBytes> = OwnedList<OwnedBytes>.init(),
    fragment: OwnedList<OwnedBytes> = OwnedList<OwnedBytes>.init(),
    import_source: OwnedBytes = OwnedBytes.init(),
    ~init() { dropBytesList(*_.factory); dropBytesList(*_.fragment); _.import_source.~init(); }
}
pub struct ExtensionOrderGroup { esm: []const []const u8 = [], default_exts: []const []const u8 = [] }
pub struct ExtensionOrderInput { default_group: ExtensionOrderGroup = ExtensionOrderGroup{}, node_modules: ExtensionOrderGroup = ExtensionOrderGroup{} }
pub struct ExtensionOrders {
    import_exts: OwnedList<OwnedBytes> = OwnedList<OwnedBytes>.init(),
    require_exts: OwnedList<OwnedBytes> = OwnedList<OwnedBytes>.init(),
    node_modules_import: OwnedList<OwnedBytes> = OwnedList<OwnedBytes>.init(),
    node_modules_require: OwnedList<OwnedBytes> = OwnedList<OwnedBytes>.init(),
    ~init() { dropBytesList(*_.import_exts); dropBytesList(*_.require_exts); dropBytesList(*_.node_modules_import); dropBytesList(*_.node_modules_require); }
}
pub struct WildcardPattern { prefix: []const u8 = "", suffix: []const u8 = "" }
pub struct ExternalInput { node_modules: []const []const u8 = [], abs_paths: []const []const u8 = [], patterns: []const WildcardPattern = [] }
pub struct Externals {
    are_all_packages: bool = false,
    packages: OwnedList<OwnedBytes> = OwnedList<OwnedBytes>.init(),
    paths: OwnedList<OwnedBytes> = OwnedList<OwnedBytes>.init(),
    patterns: OwnedList<BytesPair> = OwnedList<BytesPair>.init(),
    ~init() { dropBytesList(*_.packages); dropBytesList(*_.paths); for (*r of _.patterns.sliceMut()) { r.~init(); } _.patterns.~init(); }
}
pub struct ReplacedByTests { builtins: []const []const u8 = [], test_files: []const []const u8 = [], preloads: []const []const u8 = [] }
pub struct AotOptions {
    runs_in_place: bool = false, runs_tests: bool = false, checks_only: bool = false,
    omits_builtin_modules: bool = false, has_globals_of_vitest: bool = false,
    missing_tsconfig_override: ([]const u8)? = null, replaced_by_tests: ReplacedByTests = ReplacedByTests{},
}
pub struct LoaderMapping { extension: []const u8 = "", loader: Loader = .Js }

pub struct BundleOptions {
    banner: []const u8 = "", footer: []const u8 = "",
    output_format: OutputFormat = .Esm, target: BuildTarget = .Bun,
    bytecode: bool = false, transform_only: bool = false, has_tsconfig_raw: bool = false,
    abs_paths_metafile: bool = false, metafile: bool = false, legal_comments_external: bool = false,
    server_components: bool = false, allow_unresolved: AllowUnresolvedKind = .All,
    has_macro_remap: bool = false, has_inject: bool = false, react_compiler_parse_test_pragmas: bool = false,
    has_framework: bool = false, has_dev_server: bool = false, hot_module_reloading: bool = false,
    ignore_module_resolution_errors: bool = false, disable_transpilation: bool = false, repl_mode: bool = false,
    preserve_symlinks: bool = false, ignore_dce_annotations: bool = false, minify_syntax: bool = false,
    is_library: bool = false, keep_names: bool = false, minify_identifiers: bool = false,
    minify_whitespace: bool = false, react_compiler: bool = false, react_compiler_filter: ([]const u8)? = null,
    allow_addons: bool? = null, forced_jsx_dev: bool = false, root_dir: []const u8 = "",
    entry_naming: []const u8 = "", compile_entry_point_name: []const u8 = "",
    tsconfig_override: ([]const u8)? = null, custom_conditions: []const []const u8 = [],
    extension_order: ExtensionOrderInput = ExtensionOrderInput{}, jsx: JsxPragma = JsxPragma{},
    transform_jsx: ApiJsx? = null, packages: PackagesOption = .Bundle,
    external: ExternalInput = ExternalInput{}, loaders: []const LoaderMapping = [],

    fn loaderForExt(ext: []const u8): Loader {
        for (m of _.loaders) { if (std.mem.eql(u8, m.extension, ext)) return m.loader; }
        if (std.mem.eql(u8, ext, ".css")) return .Css;
        if (std.mem.eql(u8, ext, ".html") || std.mem.eql(u8, ext, ".htm")) return .Html;
        if (std.mem.eql(u8, ext, ".json")) return .Json;
        if (std.mem.eql(u8, ext, ".ts")) return .Ts;
        if (std.mem.eql(u8, ext, ".tsx")) return .Tsx;
        if (std.mem.eql(u8, ext, ".jsx")) return .Jsx;
        return .Js;
    }
}

pub struct OptionsInput {
    bundle_options: *const BundleOptions!,
    entry_points: []const []const u8 = [], assets: []const []const u8 = [],
    aot: *const AotOptions!, executable_identity: ExecutableIdentity = ExecutableIdentity{},
    image_form: TargetImageForm? = null, module_prefix: []const u8 = "",
    file_map: (*const FileMap!)? = null, working_directory: []const u8 = "", node_path: ([]const u8)? = null,
}

pub struct CodeOptions {
    working_directory: OwnedBytes = OwnedBytes.init(),
    conditions: OwnedList<OwnedBytes> = OwnedList<OwnedBytes>.init(),
    prefers_module_field: bool = false, builds_executable: bool = false,
    preserves_symlinks: bool = false, ignores_declared_side_effects: bool = false,
    transpiles_by_working_directory: bool = false, allows_es_module_mark: bool = false,
    entry_points_that_run_first: OwnedList<OwnedBytes> = OwnedList<OwnedBytes>.init(),
    tsconfig_override: OwnedBytes? = null,
    extension_orders: ExtensionOrders = ExtensionOrders{},
    node_paths: OwnedList<OwnedBytes> = OwnedList<OwnedBytes>.init(),
    jsx: JsxSettings = JsxSettings{}, jsx_stated: JsxStated = JsxStated{},
    forced_jsx_development: bool? = null,

    fn addCustomCondition(*_, cond: []const u8) {
        for (existing of _.conditions.slice()) { if (std.mem.eql(u8, existing.slice(), cond)) return; }
        _.conditions.append(OwnedBytes.fromSlice(cond));
    }
    fn removeCondition(*_, cond: []const u8) {
        let out = OwnedList<OwnedBytes>.init();
        for (existing of _.conditions.slice()) {
            if (!std.mem.eql(u8, existing.slice(), cond)) out.append(OwnedBytes.fromSlice(existing.slice()));
        }
        for (*c of _.conditions.sliceMut()) { c.~init(); } _.conditions.~init();
        _.conditions = move out;
    }
    ~init() {
        _.working_directory.~init(); dropBytesList(*_.conditions); dropBytesList(*_.entry_points_that_run_first);
        if (_.tsconfig_override != null) { let ov = _.tsconfig_override.?; ov.~init(); _.tsconfig_override = null; }
        _.extension_orders.~init(); dropBytesList(*_.node_paths); _.jsx.~init();
    }
}
pub struct TestRunOptions { has_globals_of_vitest: bool = false, entry_point_imports_vitest: bool = true }
pub struct LoadOptions {
    project_root: OwnedBytes = OwnedBytes.init(), loaders: OwnedList<LoaderEntry> = OwnedList<LoaderEntry>.init(),
    externals: Externals = Externals{}, react_compiler: bool = false, react_compiler_filter: ([]const u8)? = null,
    in_memory_files: OwnedList<BytesPair> = OwnedList<BytesPair>.init(),
    in_memory_file_keys: OwnedList<BytesPair> = OwnedList<BytesPair>.init(),
    omits_builtin_modules: bool = false, test_run: TestRunOptions? = null,
    replaced_builtins: OwnedList<OwnedBytes> = OwnedList<OwnedBytes>.init(),
    test_files: OwnedList<OwnedBytes> = OwnedList<OwnedBytes>.init(),
    paths_of_preloads: OwnedList<OwnedBytes> = OwnedList<OwnedBytes>.init(),
    ~init() {
        _.project_root.~init(); for (*l of _.loaders.sliceMut()) { l.~init(); } _.loaders.~init(); _.externals.~init();
        for (*f of _.in_memory_files.sliceMut()) { f.~init(); } _.in_memory_files.~init();
        for (*k of _.in_memory_file_keys.sliceMut()) { k.~init(); } _.in_memory_file_keys.~init();
        dropBytesList(*_.replaced_builtins); dropBytesList(*_.test_files); dropBytesList(*_.paths_of_preloads);
    }
}
pub struct PathOptions {
    module_prefix: OwnedBytes = OwnedBytes.init(), root_directory: OwnedBytes = OwnedBytes.init(),
    entry_point_names: OwnedList<OwnedBytes> = OwnedList<OwnedBytes>.init(),
    entry_point_file_names: OwnedList<OwnedBytes> = OwnedList<OwnedBytes>.init(),
    ~init() { _.module_prefix.~init(); _.root_directory.~init(); dropBytesList(*_.entry_point_names); dropBytesList(*_.entry_point_file_names); }
}
pub struct RemovableOptions {
    ignores_pure_annotations: bool = false, jsx_has_side_effects: bool = false,
    has_no_bundle: bool = false, is_told_to_minify_syntax: bool = false, keeps_names: bool = false,
}
pub struct AotCompiledOptions {
    executable_identity: ExecutableIdentity = ExecutableIdentity{}, image_form: TargetImageForm? = null,
    entry_points: OwnedList<OwnedBytes> = OwnedList<OwnedBytes>.init(),
    code: CodeOptions = CodeOptions{}, load: LoadOptions = LoadOptions{},
    paths: PathOptions = PathOptions{}, removable: RemovableOptions = RemovableOptions{},
    lists_modules: bool = false, minifies_identifiers: bool = false, minifies_whitespace: bool = false,
    ~init() { dropBytesList(*_.entry_points); _.code.~init(); _.load.~init(); _.paths.~init(); }
}

pub struct PathTemplate {
    data: []const u8 = DEFAULT_ENTRY_NAMING, name: []const u8 = "", dir: []const u8 = "",
    ext: []const u8 = "js", target: []const u8 = "bun",

    fn needs(field: PlaceholderField): bool {
        const needle: []const u8 = switch (field) {
            .Name => "[name]", .Dir => "[dir]", .Ext => "[ext]", .Hash => "[hash]", .Target => "[target]",
        };
        return std.mem.indexOf(u8, _.data, needle) != null;
    }

    fn render(): OwnedBytes {
        let out = OwnedBytes.init();
        let i: usize = 0;
        const src = _.data;
        while (i < src.len) {
            if (std.mem.startsWith(u8, src[i..], "[dir]")) { out.appendSlice(_.dir); i += 5; }
            else if (std.mem.startsWith(u8, src[i..], "[name]")) { out.appendSlice(_.name); i += 6; }
            else if (std.mem.startsWith(u8, src[i..], "[ext]")) { out.appendSlice(_.ext); i += 5; }
            else if (std.mem.startsWith(u8, src[i..], "[target]")) { out.appendSlice(_.target); i += 8; }
            else { out.push(src[i]); i += 1; }
        }
        return move out;
    }
}

pub fn isAtOrBelow(path: []const u8, ancestor: []const u8): bool {
    if (ancestor.len == 0 || path.len < ancestor.len) return false;
    if (!std.mem.eql(u8, path[0..ancestor.len], ancestor)) return false;
    if (path.len == ancestor.len) return true;
    const next = path[ancestor.len];
    return next == '/' || next == '\\';
}

fn isSep(ch: u8): bool { return ch == '/' || ch == '\\'; }

pub fn withoutTrailingSep(path: []const u8): []const u8 {
    let end = path.len;
    while (end > 1 && isSep(path[end - 1])) : (end -= 1) {}
    return path[0..end];
}

pub fn withoutLeadingDotSlash(path: []const u8): []const u8 {
    if (path.len >= 2 && path[0] == '.' && isSep(path[1])) return path[2..];
    return path;
}

pub fn pathBasename(path: []const u8): []const u8 {
    const trimmed = withoutTrailingSep(path);
    let i = trimmed.len;
    while (i > 0) : (i -= 1) { if (isSep(trimmed[i - 1])) return trimmed[i..]; }
    return trimmed;
}

pub fn pathDirname(path: []const u8): ([]const u8)? {
    const trimmed = withoutTrailingSep(path);
    let i = trimmed.len;
    while (i > 0) : (i -= 1) {
        if (isSep(trimmed[i - 1])) return if (i == 1) trimmed[0..1] else trimmed[0..i - 1];
    }
    return null;
}

pub fn pathExtension(path: []const u8): []const u8 {
    const base = pathBasename(path);
    let i = base.len;
    while (i > 0) : (i -= 1) {
        if (base[i - 1] == '.') return if (i == 1) "" else base[i - 1..];
    }
    return "";
}

fn pathStem(path: []const u8): []const u8 {
    const base = pathBasename(path);
    const ext = pathExtension(base);
    return base[0..base.len - ext.len];
}

fn toPortableInPlace(buf: []u8) {
    for (*b of buf) { if (b.* == '\\') b.* = '/'; }
}

pub fn optionsFromBundler(input: OptionsInput, log: *OptionsLog): AotCompiledOptions? {
    const opts = unsafe { input.bundle_options.* };
    const aot = unsafe { input.aot.* };
    const is_supported = reportUnsupportedOptions(opts, log);
    let expanded_opt = expandEntryPoints(input.entry_points, input.working_directory, input.file_map, log);
    if (expanded_opt == null) return null;
    let followed = followLinks(input, move expanded_opt.?);
    let ordered_opt = startWithFirstScript(opts, move followed, log);
    if (ordered_opt == null) return null;
    let entry_points = move ordered_opt.?;
    let paths_opt = pathOptions(input, entry_points.slice(), log);
    if (!is_supported || paths_opt == null) {
        if (paths_opt != null) { let p_drop = move paths_opt.?; p_drop.~init(); }
        return null;
    }
    let out = AotCompiledOptions{
        executable_identity: input.executable_identity, image_form: input.image_form,
        entry_points: move entry_points, code: codeOptions(input),
        load: loadOptions(input), paths: move paths_opt.?,
        removable: RemovableOptions{
            ignores_pure_annotations: opts.ignore_dce_annotations,
            jsx_has_side_effects: opts.jsx.side_effects,
            has_no_bundle: aot.runs_tests || aot.runs_in_place,
            is_told_to_minify_syntax: opts.minify_syntax && !opts.is_library,
            keeps_names: opts.keep_names,
        },
        lists_modules: opts.metafile,
        minifies_identifiers: opts.minify_identifiers && !opts.keep_names,
        minifies_whitespace: opts.minify_whitespace,
    };
    return move out;
}

pub fn reportUnsupportedOptions(options: BundleOptions, log: *OptionsLog): bool {
    const is_dev_server = options.has_framework || options.has_dev_server || options.hot_module_reloading;
    const is_other_cmd = options.ignore_module_resolution_errors || options.disable_transpilation || options.repl_mode;
    const candidates: [16]([]const u8)? = [
        if (hasCode(options.banner)) "--banner with code" else null,
        if (hasCode(options.footer)) "--footer with code" else null,
        formatArgument(options.output_format),
        targetArgument(options.target),
        if (options.bytecode) "--bytecode" else null,
        if (options.transform_only) "--no-bundle" else null,
        if (options.has_tsconfig_raw) "--tsconfig-raw" else null,
        if (options.abs_paths_metafile && options.metafile) "--abs-paths=metafile" else null,
        if (options.legal_comments_external) "--legal-comments in a separate file" else null,
        if (options.server_components) "--server-components" else null,
        unresolvedArgument(options.allow_unresolved),
        if (options.has_macro_remap) "the \"macros\" map of bunfig.toml" else null,
        if (options.has_inject) "inject" else null,
        if (options.react_compiler_parse_test_pragmas) "reactCompilerParseTestPragmas" else null,
        if (is_dev_server) "a development server" else null,
        if (is_other_cmd) "this command" else null,
    ];
    let reported = OwnedList<[]const u8>.init();
    for (cand of candidates) {
        if (arg := cand) {
            let dup = false;
            for (prev of reported.slice()) { if (std.mem.eql(u8, prev, arg)) { dup = true; break; } }
            if (!dup) { log.addUnsupported(arg); reported.append(arg); }
        }
    }
    return reported.len() == 0;
}

pub fn unresolvedArgument(kind: AllowUnresolvedKind): ([]const u8)? {
    return switch (kind) { .All => null, .None => "--reject-unresolved", .Patterns => "--allow-unresolved" };
}

pub fn formatArgument(fmt: OutputFormat): ([]const u8)? {
    return switch (fmt) { .Esm => null, .Cjs => "--format=cjs", .Iife => "--format=iife", .InternalBakeDev => "a development server" };
}

pub fn targetArgument(target: BuildTarget): ([]const u8)? {
    return switch (target) { .Bun => null, .Browser => "--target=browser", .Node => "--target=node", .BunMacro, .ServerComponentsSsr => "this target" };
}

pub fn hasCode(text: []const u8): bool {
    let rest = if (std.mem.startsWith(u8, text, "#!")) skipLine(text) else text;
    while (true) {
        let trim_idx: usize = 0;
        while (trim_idx < rest.len && (rest[trim_idx] == ' ' || rest[trim_idx] == '\t' || rest[trim_idx] == '\n' || rest[trim_idx] == '\r' || rest[trim_idx] == 0x0C)) : (trim_idx += 1) {}
        rest = rest[trim_idx..];
        if (std.mem.startsWith(u8, rest, "\xEF\xBB\xBF")) { rest = rest[3..]; }
        else if (std.mem.startsWith(u8, rest, "//")) { rest = skipLine(rest); }
        else if (std.mem.startsWith(u8, rest, "/*")) {
            const after = rest[2..];
            if (end := std.mem.indexOf(u8, after, "*/")) { rest = after[end + 2..]; } else return true;
        } else return rest.len > 0;
    }
}

pub fn skipLine(text: []const u8): []const u8 {
    let i: usize = 0;
    while (i < text.len) : (i += 1) {
        const b = text[i];
        if (b == '\n' || b == '\r') return text[i + 1..];
        if (b == 0xE2 && i + 2 < text.len && text[i + 1] == 0x80 && (text[i + 2] == 0xA8 || text[i + 2] == 0xA9)) {
            return text[i + 3..];
        }
    }
    return "";
}

fn ownedSliceList(items: []const []const u8): OwnedList<OwnedBytes> {
    let out = OwnedList<OwnedBytes>.init();
    for (it of items) { out.append(OwnedBytes.fromSlice(it)); }
    return move out;
}

pub fn jsxStated(user: ApiJsx): JsxStated {
    return JsxStated{
        runtime: user.runtime != .None, factory: user.factory.len > 0,
        fragment: user.fragment.len > 0, import_source: user.import_source.len > 0,
    };
}

pub fn jsxSettings(pragma: JsxPragma): JsxSettings {
    return JsxSettings{
        runtime: if (pragma.runtime == .Classic) .Classic else .Automatic,
        is_development: pragma.development, factory: ownedSliceList(pragma.factory),
        fragment: ownedSliceList(pragma.fragment), import_source: OwnedBytes.fromSlice(pragma.package_name),
    };
}

fn codeOptions(input: OptionsInput): CodeOptions {
    const opts = unsafe { input.bundle_options.* };
    const aot = unsafe { input.aot.* };
    let code = CodeOptions{
        working_directory: OwnedBytes.fromSlice(input.working_directory),
        prefers_module_field: !aot.runs_in_place, builds_executable: !aot.runs_in_place,
        preserves_symlinks: opts.preserve_symlinks, ignores_declared_side_effects: opts.ignore_dce_annotations,
        transpiles_by_working_directory: aot.runs_in_place, allows_es_module_mark: aot.checks_only || aot.runs_tests,
        jsx: jsxSettings(opts.jsx), jsx_stated: if (u := opts.transform_jsx) jsxStated(u) else JsxStated{},
        forced_jsx_development: opts.forced_jsx_dev,
    };
    code.addCustomCondition("bun"); code.addCustomCondition("node"); code.addCustomCondition("node-addons");
    for (cond of opts.custom_conditions) { code.addCustomCondition(cond); }
    if (allow := opts.allow_addons) { if (!allow) code.removeCondition("node-addons"); }
    let preloads = pathsOfPreloads(input);
    for (p of preloads.slice()) {
        code.entry_points_that_run_first.append(aot_paths.absolutePath(input.working_directory, p.slice()));
    }
    for (*p of preloads.sliceMut()) { p.~init(); }
    let tsconfig = opts.tsconfig_override;
    if (tsconfig == null) tsconfig = aot.missing_tsconfig_override;
    if (tc := tsconfig) { code.tsconfig_override = aot_paths.absolutePath(input.working_directory, tc); }
    code.extension_orders = ExtensionOrders{
        import_exts: ownedSliceList(opts.extension_order.default_group.esm),
        require_exts: ownedSliceList(opts.extension_order.default_group.default_exts),
        node_modules_import: ownedSliceList(opts.extension_order.node_modules.esm),
        node_modules_require: ownedSliceList(opts.extension_order.node_modules.default_exts),
    };
    if (np := input.node_path) {
        const delim: u8 = if (builtin.os.tag == .windows) ';' else ':';
        let start: usize = 0;
        let idx: usize = 0;
        while (idx <= np.len) : (idx += 1) {
            if (idx == np.len || np[idx] == delim) {
                const seg = np[start..idx];
                if (seg.len > 0) code.node_paths.append(aot_paths.absolutePath(input.working_directory, seg));
                start = idx + 1;
            }
        }
    }
    return move code;
}

fn loadOptions(input: OptionsInput): LoadOptions {
    const opts = unsafe { input.bundle_options.* };
    const aot = unsafe { input.aot.* };
    let loaders = OwnedList<LoaderEntry>.init();
    for (m of opts.loaders) { loaders.append(LoaderEntry{ extension: OwnedBytes.fromSlice(m.extension), loader: m.loader }); }
    sortLoaderEntries(loaders.sliceMut());
    let test_files_in = ownedSliceList(aot.replaced_by_tests.test_files);
    return LoadOptions{
        project_root: OwnedBytes.fromSlice(withoutTrailingSep(input.working_directory)),
        loaders: move loaders, externals: buildExternals(opts),
        react_compiler: opts.react_compiler, react_compiler_filter: opts.react_compiler_filter,
        in_memory_files: inMemoryFiles(input), in_memory_file_keys: inMemoryFileKeys(input),
        omits_builtin_modules: aot.omits_builtin_modules,
        test_run: if (aot.runs_tests) TestRunOptions{
            has_globals_of_vitest: aot.has_globals_of_vitest, entry_point_imports_vitest: true,
        } else null,
        replaced_builtins: sortedUniqueSlices(aot.replaced_by_tests.builtins),
        test_files: followLinks(input, move test_files_in),
        paths_of_preloads: pathsOfPreloads(input),
    };
}

fn pathsOfPreloads(input: OptionsInput): OwnedList<OwnedBytes> {
    const aot = unsafe { input.aot.* };
    let out = OwnedList<OwnedBytes>.init();
    for (preload of aot.replaced_by_tests.preloads) {
        let abs = aot_paths.absolutePath(input.working_directory, preload);
        if (real := realFilePath(abs.slice())) { out.append(move real); }
        out.append(move abs);
    }
    return move out;
}

pub fn inMemoryFilesByPath(file_map: FileMap, working_directory: []const u8): OwnedList<InMemoryPathEntry> {
    let entries = OwnedList<InMemoryPathEntry>.init();
    for (e of file_map.entries) {
        let abs = aot_paths.absolutePath(working_directory, e.key);
        let replaced = false;
        for (*prev of entries.sliceMut()) {
            if (std.mem.eql(u8, prev.path.slice(), abs.slice())) {
                prev.key = e.key; prev.contents = e.contents; replaced = true; break;
            }
        }
        if (!replaced) entries.append(InMemoryPathEntry{ path: move abs, key: e.key, contents: e.contents });
    }
    sortInMemoryEntries(entries.sliceMut());
    return move entries;
}

fn inMemoryFiles(input: OptionsInput): OwnedList<BytesPair> {
    let out = OwnedList<BytesPair>.init();
    if (fm_ptr := input.file_map) {
        let by_path = inMemoryFilesByPath(unsafe { fm_ptr.* }, input.working_directory);
        for (e of by_path.slice()) { out.append(BytesPair.fromSlices(e.path.slice(), e.contents)); }
        for (*e of by_path.sliceMut()) { e.~init(); }
    }
    return move out;
}

fn inMemoryFileKeys(input: OptionsInput): OwnedList<BytesPair> {
    let out = OwnedList<BytesPair>.init();
    if (fm_ptr := input.file_map) {
        let by_path = inMemoryFilesByPath(unsafe { fm_ptr.* }, input.working_directory);
        for (e of by_path.slice()) { out.append(BytesPair.fromSlices(e.key, e.path.slice())); }
        for (*e of by_path.sliceMut()) { e.~init(); }
        sortBytesPairs(out.sliceMut());
    }
    return move out;
}

fn buildExternals(options: BundleOptions): Externals {
    let patterns = OwnedList<BytesPair>.init();
    for (p of options.external.patterns) {
        const is_default = (std.mem.eql(u8, p.prefix, "http://") || std.mem.eql(u8, p.prefix, "https://")) && p.suffix.len == 0;
        if (!is_default) patterns.append(BytesPair.fromSlices(p.prefix, p.suffix));
    }
    sortBytesPairs(patterns.sliceMut());
    return Externals{
        are_all_packages: options.packages == .External,
        packages: sortedUniqueSlices(options.external.node_modules),
        paths: sortedUniqueSlices(options.external.abs_paths),
        patterns: move patterns,
    };
}

fn sortedUniqueSlices(items: []const []const u8): OwnedList<OwnedBytes> {
    let list = ownedSliceList(items);
    sortOwnedBytes(list.sliceMut());
    let deduped = OwnedList<OwnedBytes>.init();
    for (item of list.slice()) {
        const len = deduped.len();
        if (len == 0 || !std.mem.eql(u8, deduped.slice()[len - 1].slice(), item.slice())) {
            deduped.append(OwnedBytes.fromSlice(item.slice()));
        }
    }
    for (*it of list.sliceMut()) { it.~init(); }
    return move deduped;
}

fn pathOptions(input: OptionsInput, entry_points: []const OwnedBytes, log: *OptionsLog): PathOptions? {
    const opts = unsafe { input.bundle_options.* };
    const aot = unsafe { input.aot.* };
    let root_opt = rootDirectory(input, entry_points, log);
    if (root_opt == null) return null;
    let root_dir = move root_opt.?;
    let names_opt = entryPointNames(input, entry_points, root_dir.slice(), log);
    if (names_opt == null) return null;
    let file_names = OwnedList<OwnedBytes>.init();
    if (!aot.runs_in_place) {
        let emb_opt = embeddedEntryPointNames(opts, input.working_directory, entry_points, root_dir.slice(), log);
        if (emb_opt == null) {
            let n_drop = move names_opt.?;
            for (*n of n_drop.sliceMut()) { n.~init(); }
            return null;
        }
        file_names = move emb_opt.?;
    }
    return PathOptions{
        module_prefix: OwnedBytes.fromSlice(input.module_prefix),
        root_directory: move root_dir,
        entry_point_names: move names_opt.?,
        entry_point_file_names: move file_names,
    };
}

fn rootDirectory(input: OptionsInput, entry_points: []const OwnedBytes, log: *OptionsLog): OwnedBytes? {
    const opts = unsafe { input.bundle_options.* };
    const aot = unsafe { input.aot.* };
    if (opts.root_dir.len == 0) {
        let base_dir = commonEntryDirectory(input.working_directory, entry_points);
        let dir = if (!aot.runs_in_place) widenToAssets(input.working_directory, base_dir.slice(), input.assets)
            else OwnedBytes.fromSlice(base_dir.slice());
        if (real := realDirectoryPath(dir.slice())) {
            dir.~init();
            dir = move real;
        }
        return OwnedBytes.fromSlice(widenOutOfPackages(dir.slice()));
    }
    let abs = aot_paths.absolutePath(input.working_directory, opts.root_dir);
    if (abs.len() >= MAX_PATH_BYTES) { log.addLongPath("root directory", opts.root_dir); return null; }
    return move abs;
}

pub fn commonEntryDirectory(working_directory: []const u8, entry_points: []const OwnedBytes): OwnedBytes {
    if (entry_points.len == 0) return OwnedBytes.fromSlice(withoutTrailingSep(working_directory));
    let first_abs = aot_paths.absolutePath(working_directory, entry_points[0].slice());
    let common = OwnedBytes.fromSlice(pathDirname(first_abs.slice()) ?? "/");
    let i: usize = 1;
    while (i < entry_points.len) : (i += 1) {
        let next_abs = aot_paths.absolutePath(working_directory, entry_points[i].slice());
        let shared = commonAncestorPath(common.slice(), next_abs.slice());
        common.~init();
        common = move shared;
    }
    return OwnedBytes.fromSlice(withoutTrailingSep(common.slice()));
}

fn commonAncestorPath(a: []const u8, b: []const u8): OwnedBytes {
    let limit = @min(a.len, b.len);
    let last_sep: usize = 0;
    let i: usize = 0;
    while (i < limit && a[i] == b[i]) : (i += 1) { if (isSep(a[i])) last_sep = i; }
    if (i == a.len && (i == b.len || isSep(b[i]))) return OwnedBytes.fromSlice(a);
    if (i == b.len && isSep(a[i])) return OwnedBytes.fromSlice(b);
    if (last_sep == 0 && a.len > 0 && isSep(a[0])) return OwnedBytes.fromSlice("/");
    return OwnedBytes.fromSlice(a[0..last_sep]);
}

pub fn widenOutOfPackages(directory: []const u8): []const u8 {
    let cur = withoutTrailingSep(directory);
    let outermost: ([]const u8)? = null;
    while (cur.len > 1) {
        if (std.mem.eql(u8, pathBasename(cur), "node_modules")) {
            if (above := pathDirname(cur)) { if (above.len > 1) outermost = above; }
        }
        if (parent := pathDirname(cur)) {
            if (parent.len >= cur.len) break;
            cur = parent;
        } else break;
    }
    return outermost ?? directory;
}

fn widenToAssets(working_directory: []const u8, entry_directory: []const u8, assets: []const []const u8): OwnedBytes {
    let wd_abs = aot_paths.absolutePath(working_directory, "");
    const wd_clean = withoutTrailingSep(wd_abs.slice());
    if (!isAtOrBelow(entry_directory, wd_clean)) return OwnedBytes.fromSlice(entry_directory);
    let common = OwnedBytes.fromSlice(entry_directory);
    for (asset of assets) {
        let abs = aot_paths.absolutePath(wd_clean, asset);
        if (isAtOrBelow(abs.slice(), wd_clean) && abs.len() > wd_clean.len) {
            if (dir := pathDirname(abs.slice())) {
                let next = commonAncestorPath(common.slice(), dir);
                common.~init();
                common = move next;
            }
        }
    }
    return OwnedBytes.fromSlice(withoutTrailingSep(common.slice()));
}

fn followLinks(input: OptionsInput, move entry_points: OwnedList<OwnedBytes>): OwnedList<OwnedBytes> {
    let followed = OwnedList<OwnedBytes>.init();
    for (entry of entry_points.slice()) {
        let is_mem = false;
        if (fm_ptr := input.file_map) { is_mem = (unsafe { fm_ptr.* }).contains(entry.slice()); }
        let abs = aot_paths.absolutePath(input.working_directory, entry.slice());
        let chosen = OwnedBytes.fromSlice(entry.slice());
        if (!is_mem) {
            if (real := realFilePath(abs.slice())) {
                if (!std.mem.eql(u8, real.slice(), abs.slice())) { chosen.~init(); chosen = move real; }
            }
        }
        let dup = false;
        for (prev of followed.slice()) { if (std.mem.eql(u8, prev.slice(), chosen.slice())) { dup = true; break; } }
        if (!dup) followed.append(move chosen);
    }
    for (*e of entry_points.sliceMut()) { e.~init(); }
    return move followed;
}

fn startWithFirstScript(opts: BundleOptions, move entry_points: OwnedList<OwnedBytes>, log: *OptionsLog): OwnedList<OwnedBytes>? {
    let first_idx: usize? = null;
    let i: usize = 0;
    for (entry of entry_points.slice()) {
        const loader = opts.loaderForExt(pathExtension(entry.slice()));
        if (!loader.isCss() && loader != .Html) { first_idx = i; break; }
        i += 1;
    }
    if (first_idx == null) {
        log.addError(NO_SCRIPT_TO_START);
        for (*e of entry_points.sliceMut()) { e.~init(); }
        return null;
    }
    const target = first_idx.?;
    if (target > 0) {
        let reordered = OwnedList<OwnedBytes>.init();
        reordered.append(OwnedBytes.fromSlice(entry_points.slice()[target].slice()));
        let k: usize = 0;
        for (entry of entry_points.slice()) {
            if (k != target) reordered.append(OwnedBytes.fromSlice(entry.slice()));
            k += 1;
        }
        for (*e of entry_points.sliceMut()) { e.~init(); }
        return move reordered;
    }
    return move entry_points;
}

pub fn realFilePath(path: []const u8): OwnedBytes? {
    let buf: [MAX_PATH_BYTES]u8 = undefined;
    const real = std.fs.cwd().realpath(path, buf[0..]) catch return null;
    return OwnedBytes.fromSlice(real);
}

fn realDirectoryPath(directory: []const u8): OwnedBytes? { return realFilePath(directory); }

fn entryPointNames(input: OptionsInput, entry_points: []const OwnedBytes, root_directory: []const u8, log: *OptionsLog): OwnedList<OwnedBytes>? {
    const opts = unsafe { input.bundle_options.* };
    let tmpl_opt = entryNameTemplate(opts.entry_naming);
    if (t := tmpl_opt) {
        if (t.needs(.Hash)) { log.addUnsupported("[hash] in --entry-naming"); return null; }
    }
    let names = OwnedList<OwnedBytes>.init();
    let failed = false;
    for (entry of entry_points) {
        if (rel := aot_paths.relativePath(input.working_directory, root_directory, entry.slice())) {
            names.append(entryName(tmpl_opt, move rel));
        } else {
            log.addLongPath("entry point", entry.slice());
            failed = true;
        }
    }
    if (failed) { for (*n of names.sliceMut()) { n.~init(); } return null; }
    return withoutEqualNames(move names, log);
}

fn embeddedEntryPointNames(
    opts: BundleOptions, working_directory: []const u8, entry_points: []const OwnedBytes,
    root_directory: []const u8, log: *OptionsLog,
): OwnedList<OwnedBytes>? {
    let tmpl = outputNameTemplate(opts.entry_naming);
    let names = OwnedList<OwnedBytes>.init();
    let idx: usize = 0;
    for (entry of entry_points) {
        if (idx == 0 && opts.compile_entry_point_name.len > 0) {
            names.append(OwnedBytes.fromSlice(opts.compile_entry_point_name));
        } else if (rel := aot_paths.relativePath(working_directory, root_directory, entry.slice())) {
            const loader = opts.loaderForExt(pathExtension(entry.slice()));
            tmpl.ext = if (loader.isCss()) "css" else if (loader == .Html) "html" else "js";
            names.append(entryName(tmpl, move rel));
        } else {
            for (*n of names.sliceMut()) { n.~init(); }
            return null;
        }
        idx += 1;
    }
    return withoutEqualNames(move names, log);
}

pub fn withoutEqualNames(move names: OwnedList<OwnedBytes>, log: *OptionsLog): OwnedList<OwnedBytes>? {
    let has_dup = false;
    const items = names.slice();
    let i: usize = 0;
    while (i < items.len) : (i += 1) {
        let j = i + 1;
        while (j < items.len) : (j += 1) {
            if (std.mem.eql(u8, items[i].slice(), items[j].slice())) {
                let msg = OwnedBytes.fromSlice("Multiple files share the same output path: ");
                msg.appendSlice(items[i].slice());
                log.addError(msg.slice());
                has_dup = true;
                break;
            }
        }
    }
    if (has_dup) { for (*n of names.sliceMut()) { n.~init(); } return null; }
    return move names;
}

pub fn entryNameTemplate(entry_naming: []const u8): PathTemplate? {
    if (entry_naming.len == 0 || std.mem.eql(u8, entry_naming, DEFAULT_ENTRY_NAMING)) return null;
    return outputNameTemplate(entry_naming);
}
pub fn outputNameTemplate(entry_naming: []const u8): PathTemplate {
    return PathTemplate{ data: if (entry_naming.len > 0) entry_naming else DEFAULT_ENTRY_NAMING, ext: "js", target: "bun" };
}
pub fn entryName(tmpl_opt: PathTemplate?, move relative: OwnedBytes): OwnedBytes {
    let name = OwnedBytes.init();
    if (t := tmpl_opt) {
        let tmpl = t; const rel_slice = relative.slice();
        tmpl.name = pathStem(rel_slice); tmpl.dir = pathDirname(rel_slice) ?? ".";
        name = tmpl.render();
    } else name = move relative;
    let buf = OwnedBytes.fromSlice(name.slice());
    if (buf.len() > 0) toPortableInPlace(unsafe { buf.ptr[0..buf.len_val] });
    return OwnedBytes.fromSlice(withoutLeadingDotSlash(buf.slice()));
}
pub fn expandEntryPoints(entry_points: []const []const u8, working_directory: []const u8, file_map: (*const FileMap!)?, log: *OptionsLog): OwnedList<OwnedBytes>? {
    let expanded = OwnedList<OwnedBytes>.init();
    let seen_abs = OwnedList<OwnedBytes>.init();
    let has_failed = false;
    for (entry of entry_points) {
        let abs = aot_paths.absolutePath(working_directory, entry);
        if (abs.len() >= MAX_PATH_BYTES) { has_failed = true; log.addLongPath("entry point", entry); continue; }
        let is_mem = false;
        if (fm_ptr := file_map) { const fm = unsafe { fm_ptr.* }; is_mem = fm.contains(entry) || fm.contains(abs.slice()); }
        if (entry.len == 0 && !is_mem) {
            has_failed = true;
            let msg = OwnedBytes.fromSlice("no file matches the entry point \""); msg.appendSlice(entry); msg.push('"');
            log.addError(msg.slice()); continue;
        }
        let dup = false;
        for (prev of seen_abs.slice()) { if (std.mem.eql(u8, prev.slice(), abs.slice())) { dup = true; break; } }
        if (!dup) { seen_abs.append(move abs); expanded.append(OwnedBytes.fromSlice(entry)); }
    }
    dropBytesList(*seen_abs);
    if (has_failed) { dropBytesList(*expanded); return null; }
    return move expanded;
}
fn sortOwnedBytes(items: []OwnedBytes) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        let j = i;
        while (j > 0 && std.mem.order(u8, items[j].slice(), items[j - 1].slice()) == .lt) : (j -= 1) { const tmp = items[j - 1]; items[j - 1] = items[j]; items[j] = tmp; }
    }
}
fn sortLoaderEntries(items: []LoaderEntry) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        let j = i;
        while (j > 0 && std.mem.order(u8, items[j].extension.slice(), items[j - 1].extension.slice()) == .lt) : (j -= 1) { const tmp = items[j - 1]; items[j - 1] = items[j]; items[j] = tmp; }
    }
}
fn sortBytesPairs(items: []BytesPair) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        let j = i;
        while (j > 0) : (j -= 1) {
            const ord = std.mem.order(u8, items[j].first.slice(), items[j - 1].first.slice());
            if (!(ord == .lt || (ord == .eq && std.mem.order(u8, items[j].second.slice(), items[j - 1].second.slice()) == .lt))) break;
            const tmp = items[j - 1]; items[j - 1] = items[j]; items[j] = tmp;
        }
    }
}
fn sortInMemoryEntries(items: []InMemoryPathEntry) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        let j = i;
        while (j > 0 && std.mem.order(u8, items[j].path.slice(), items[j - 1].path.slice()) == .lt) : (j -= 1) { const tmp = items[j - 1]; items[j - 1] = items[j]; items[j] = tmp; }
    }
}
