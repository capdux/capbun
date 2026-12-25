// Source: bun-v1.5.0 src/bundler/resolve_import.rs | Eco: decouple
//! What the bundler adds to the resolver, which it shares with the runtime.

import ism from "./input_source_map.cp";
pub type OwnedBytes = ism.OwnedBytes;
pub err ResolveError { ModuleNotFound, ResolveFailed }
pub const DISABLED_NAMESPACE: []const u8 = "(disabled)";
pub const DISABLED_URL: []const u8 = "data:text/javascript;disabled,";

pub enum ImportKind: u8 {
    Stmt = 0, Require = 1, Dynamic = 2, RequireResolve = 3, At = 4, Url = 5, Composes = 6, EntryPointRun = 7, EntryPointBuild = 8,
    fn isFromCss(): bool { return _ == .At || _ == .Url || _ == .Composes; }
}
pub enum Loader: u8 {
    Js = 0, Jsx = 1, Ts = 2, Tsx = 3, Json = 4, Css = 5, Html = 6, Empty = 7, File = 8, Copy = 9, Wasm = 10, Other = 11,
    fn isCss(): bool { return _ == .Css; }
}
pub enum SideEffects: u8 { HasSideEffects = 0, NoSideEffectsPureData = 1 }
pub enum ModuleType: u8 { Unknown = 0, Esm = 1, Cjs = 2 }

pub struct FsPath {
    text: []const u8 = "", namespace: []const u8 = "file", ignored_suffix_len: u32 = 0,
    is_disabled: bool = false, is_node_module_flag: bool = false,
    static fn initWithNamespace(text: []const u8, namespace: []const u8): FsPath { return FsPath{ text: text, namespace: namespace }; }
    fn isFile(): bool { return std.mem.eql(u8, _.namespace, "file"); }
    fn isNodeModule(): bool { return _.is_node_module_flag || std.mem.indexOf(u8, _.text, "node_modules") != null; }
    fn filename(): []const u8 { return std.fs.path.basename(_.text); }
    fn setIgnoredSuffix(*_, suffix: []const u8) { _.ignored_suffix_len = @as(u32, @intCast(suffix.len)); }
}

pub struct ImportRecord { path: FsPath = FsPath{}, kind: ImportKind = .Stmt, loader: Loader? = null }
pub struct ResolveFlags { is_external: bool = false }
pub struct PathPair { primary: FsPath = FsPath{}, secondary: FsPath? = null }
pub struct SuffixSplit { prefix: []const u8 = "", suffix: []const u8 = "" }
pub struct FileUrlSplit { path: OwnedBytes, query: []const u8 = "", ~init() { _.path.~init(); } }

/// Owned resolution outcome; releases any normalized path buffer deterministically on drop.
pub struct ResolveResult {
    path_pair: PathPair = PathPair{}, primary_side_effects_data: SideEffects = .HasSideEffects,
    module_type: ModuleType = .Unknown, flags: ResolveFlags = ResolveFlags{}, owned_path: OwnedBytes = OwnedBytes.init(),
    static fn initDefault(): ResolveResult { return ResolveResult{ owned_path: OwnedBytes.init() }; }
    ~init() { _.owned_path.~init(); }
}

pub type ResolveFn = *const fn (*!?, []const u8, []const u8, ImportKind, *ResolveResult) i8;
pub type PathLoaderFn = *const fn (*!?, FsPath) i16;
pub type CanIgnoreSuffixFn = *const fn (*!?, FsPath, []const u8) bool;
pub type ParseJsModuleFn = *const fn (*!?, []const u8, []const u8) bool;

pub struct ResolveHooks {
    ctx: *!? = null, top_level_dir: []const u8 = "", has_dev_server: bool = false, esm_failure_cleared: bool = false,
    resolve_with_framework_fn: ResolveFn? = null, resolve_plain_fn: ResolveFn? = null,
    path_loader_fn: PathLoaderFn? = null, can_ignore_suffix_fn: CanIgnoreSuffixFn? = null,
    parse_js_module_fn: ParseJsModuleFn? = null,
    fn pathLoader(path: FsPath): Loader? {
        if (loader_fn := _.path_loader_fn) {
            const raw = loader_fn(_.ctx, path);
            if (raw >= 0) return @as(Loader, @enumFromInt(@as(u8, @intCast(raw))));
        }
        return null;
    }
}

pub fn standsForDisabledFile(path: FsPath): bool {
    return std.mem.eql(u8, path.namespace, DISABLED_NAMESPACE) || std.mem.eql(u8, path.text, DISABLED_URL);
}
fn portableRelativePath(base: []const u8, target: []const u8): OwnedBytes {
    let out = OwnedBytes.init(); let rel = target;
    if (base.len > 0 && target.len >= base.len && std.mem.eql(u8, target[0..base.len], base)) {
        rel = target[base.len..];
        if (rel.len > 0 && (rel[0] == '/' || rel[0] == '\\')) rel = rel[1..];
    }
    for (b of rel) { out.push(if (b == '\\') '/' else b); }
    return move out;
}

pub fn resolveImport(hooks: *ResolveHooks, source_dir: []const u8, record: *ImportRecord): ResolveResult!ResolveError {
    hooks.esm_failure_cleared = true;
    let result = ResolveResult.initDefault();
    let status: i8 = -1;
    if (rwf := hooks.resolve_with_framework_fn) { status = rwf(hooks.ctx, source_dir, record.path.text, record.kind, *result); }
    if (status == -1) {
        // The resolver does this itself for CSS, whose printer puts the suffix back on the URL.
        if (!record.kind.isFromCss()) {
            if (fallback := resolveWithoutSuffix(hooks, source_dir, record)) {
                result.~init();
                result = move fallback;
            } else return error.ModuleNotFound;
        } else return error.ModuleNotFound;
    } else if (status != 0) return error.ResolveFailed;

    // Force disabled modules to be empty. The rest is left to the printer: code calls the stub
    // that `require()` returns, and falls back when `import()` fails.
    const path = result.path_pair.primary;
    const is_non_empty_kind = record.kind == .Composes || record.kind == .Require || record.kind == .Dynamic;
    if (path.is_disabled && path.isFile() && !is_non_empty_kind) {
        let disabled = ResolveResult.initDefault();
        if (std.fs.path.isAbsolute(path.text)) {
            disabled.owned_path = portableRelativePath(hooks.top_level_dir, path.text);
            disabled.path_pair.primary = FsPath.initWithNamespace(disabled.owned_path.slice(), DISABLED_NAMESPACE);
        } else {
            disabled.path_pair.primary = FsPath.initWithNamespace(path.text, DISABLED_NAMESPACE);
        }
        disabled.primary_side_effects_data = .NoSideEffectsPureData;
        record.loader = .Empty;
        return move disabled;
    }

    // `require("yargs/yargs")`. Unlike in esbuild, "./CNAME" or "pkg/LICENSE" is an asset.
    if (record.kind == .Require && record.loader == null && !result.flags.is_external && path.isFile()
        && std.mem.indexOfScalar(u8, path.filename(), '.') == null && hooks.pathLoader(path) == null
        && path.isNodeModule() && isJavascriptModule(hooks, path.text))
    {
        record.loader = .Js;
        // The "type" of its package is only for ".js" files.
        result.module_type = .Unknown;
    }
    return move result;
}

/// Parsing is not enough: "1.0" and "example.com" are valid JavaScript.
fn isJavascriptModule(hooks: *ResolveHooks, path: []const u8): bool {
    if (isBinaryFile(path)) return false;
    let file = std.fs.cwd().openFile(path, .{}) catch return false;
    defer file.close();
    let contents = OwnedBytes.init();
    let chunk: [4096]u8 = undefined;
    while (true) {
        const n = file.read(&chunk) catch return false;
        if (n == 0) break;
        contents.appendSlice(chunk[0..n]);
    }
    const text = contents.slice();
    // Saves parsing a big data file. A top-level `this` and a direct `eval` use `exports` too.
    const signs: [5][]const u8 = [ "export", "module", "this", "eval", "\\u" ];
    let has_sign = false;
    for (sign of signs) { if (std.mem.indexOf(u8, text, sign) != null) { has_sign = true; break; } }
    if (!has_sign) return false;
    if (parse_fn := hooks.parse_js_module_fn) return parse_fn(hooks.ctx, path, text);
    return false;
}

fn isBinaryFile(path: []const u8): bool {
    let start: [64]u8 = undefined; @memset(&start, ' ');
    let file = std.fs.cwd().openFile(path, .{}) catch return false;
    defer file.close();
    let read_total: usize = 0;
    while (read_total < start.len) { const n = file.read(start[read_total..]) catch return false; if (n == 0) break; read_total += n; }
    return std.mem.indexOfScalar(u8, start[0..read_total], 0) != null;
}

/// For a "file://" URL, what `bun run` takes it for: the path, and the query with its `?`.
pub fn splitFileUrl(specifier: []const u8): FileUrlSplit? {
    if (!std.mem.startsWith(u8, specifier, "file://")) return null;
    const end = std.mem.indexOfScalar(u8, specifier, '#') ?? specifier.len;
    const url = specifier[0..end];
    const query_idx = std.mem.indexOfScalar(u8, url, '?');
    const path_url = if (q := query_idx) url[0..q] else url;
    const query = if (q := query_idx) url[q..] else "";
    if (decoded := ism.filePathFromUrl("/", path_url)) { if (!decoded.isEmpty()) return FileUrlSplit{ path: move decoded, query: query }; }
    return null;
}

pub fn splitSuffix(top_level_dir: []const u8, specifier: []const u8): SuffixSplit? {
    // "/a.js" in a page was joined to the project's directory, whose name can have these characters.
    const start: usize = if (top_level_dir.len > 0 && std.mem.startsWith(u8, specifier, top_level_dir)) top_level_dir.len else 1;
    if (start >= specifier.len) return null;
    if (offset := std.mem.indexOfAny(u8, specifier[start..], "?#")) {
        const split_at = start + offset;
        return SuffixSplit{ prefix: specifier[0..split_at], suffix: specifier[split_at..] };
    }
    return null;
}

/// Vite's suffixes mean something in `bun run`, so a bundle that ignored them would be wrong.
pub fn canIgnoreSuffix(hooks: *ResolveHooks, path: FsPath, suffix: []const u8): bool {
    if (check_fn := hooks.can_ignore_suffix_fn) return check_fn(hooks.ctx, path, suffix);
    return true;
}

/// Tries again with the URL query and/or hash removed, and with the path of a "file://" URL.
fn resolveWithoutSuffix(hooks: *ResolveHooks, source_dir: []const u8, record: *ImportRecord): ResolveResult? {
    let url_owned = OwnedBytes.init();
    let import_path: []const u8 = "";
    let suffix: []const u8 = "";
    if (url_split := splitFileUrl(record.path.text)) {
        url_owned = move url_split.path;
        import_path = url_owned.slice();
        suffix = url_split.query;
    } else if (suf_split := splitSuffix(hooks.top_level_dir, record.path.text)) {
        import_path = suf_split.prefix;
        suffix = suf_split.suffix;
    } else return null;

    let result = ResolveResult.initDefault();
    if (resolve_fn := hooks.resolve_plain_fn) {
        if (resolve_fn(hooks.ctx, source_dir, import_path, record.kind, *result) != 0) return null;
    } else return null;
    if (suffix.len == 0) {
        return move result;
    } else {
        const path_val = result.path_pair.primary;
        if (result.flags.is_external || !path_val.isFile() || record.kind == .RequireResolve
            || !canIgnoreSuffix(hooks, path_val, suffix)) return null;
        // The modules of the dev server, pages and style sheets are known by their path alone.
        if (hooks.has_dev_server) {
            if (std.mem.indexOfScalar(u8, suffix, '#') != null) return null;
        } else {
            let is_html_or_css = false;
            if (loader := hooks.pathLoader(path_val)) is_html_or_css = loader == .Html || loader.isCss();
            if (!is_html_or_css) {
                result.path_pair.primary.setIgnoredSuffix(suffix);
                result.path_pair.secondary = null;
            }
        }
        return move result;
    }
}
