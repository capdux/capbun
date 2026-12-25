// Source: bun-v1.5.0 src/sema/resolve/code/search.rs | Eco: standalone
//! Code module resolution, package.json `exports`/`main` lookup, and subpath validation.
pub type HostModuleId = u32;
pub const MAX_PATH_BYTES: usize = 4096;
pub const PACKAGE_URL: []const u8 = "/";
pub const SEPARATORS: []const u8 = "/\\";
pub const JOIN_HEADROOM: usize = 8;
pub const SUBPATH_CAPACITY: usize = 512;
pub const AOT_CONDITION: []const u8 = "bun-aot";
pub const MAX_EXPORTS_DEPTH: usize = 64;
pub const ENCODED_SLASHES: [4][]const u8 = [ "%2f", "%2F", "%5c", "%5C" ];
pub const MAIN_FIELDS: [3][]const u8 = [ "module", "main", "jsnext:main" ];
pub const MAIN_FIELD_EXTENSIONS: [7][]const u8 = [ ".js", ".cjs", ".cts", ".tsx", ".ts", ".jsx", ".json" ];
pub struct ByteBuf {
    ptr: ([*]u8!)? = null, len_val: usize = 0, cap_val: usize = 0,
    static fn fromSlice(s: []const u8): ByteBuf {
        let b = ByteBuf{};
        b.appendSlice(s);
        return b;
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
        unsafe { let p = _.ptr.?; p[_.len_val] = b; }
        _.len_val += 1;
    }
    fn appendSlice(*_, s: []const u8) {
        if (s.len == 0) return;
        _.ensureCap(_.len_val + s.len);
        unsafe {
            let p = _.ptr.?;
            let i: usize = 0;
            while (i < s.len) : (i += 1) p[_.len_val + i] = s[i];
        }
        _.len_val += s.len;
    }
    fn truncate(*_, n: usize) { if (n < _.len_val) _.len_val = n; }
    fn slice(): []const u8 {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        let empty: [0]u8 = undefined;
        return empty[0..0];
    }
    fn clone(): ByteBuf { return ByteBuf.fromSlice(_.slice()); }
    fn isEmpty(): bool { return _.len_val == 0; }
    fn clear(*_) { _.len_val = 0; }
    ~init() {
        unsafe { if (p := _.ptr) std.heap.c_allocator.free(p[0.._.cap_val]); }
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
    }
}
pub struct List<T> {
    ptr: ([*]T!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn ensureCap(*_, need: usize) {
        if (need <= _.cap_val) return;
        const nc = if (_.cap_val == 0) need else if (_.cap_val * 2 > need) _.cap_val * 2 else need;
        unsafe {
            const mem = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
                else std.heap.c_allocator.alloc(T, nc) catch @panic("OOM");
            _.ptr = mem.ptr;
            _.cap_val = mem.len;
        }
    }
    fn push(*_, val: T) {
        _.ensureCap(_.len_val + 1);
        unsafe { let p = _.ptr.?; p[_.len_val] = val; }
        _.len_val += 1;
    }
    fn slice(): []const T {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        let empty: [0]T = undefined;
        return empty[0..0];
    }
    fn isEmpty(): bool { return _.len_val == 0; }
    fn clear(*_) { _.len_val = 0; }
    ~init() {
        unsafe { if (p := _.ptr) std.heap.c_allocator.free(p[0.._.cap_val]); }
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
    }
}
pub struct ByteSpan { start: usize = 0, end: usize = 0, }
pub struct ArenaPool {
    buf: ByteBuf = ByteBuf{},
    fn keep(*_, s: []const u8): ByteSpan {
        const start = _.buf.len_val;
        _.buf.appendSlice(s);
        return ByteSpan{ start: start, end: _.buf.len_val };
    }
    fn get(span: ByteSpan): []const u8 { return _.buf.slice()[span.start..span.end]; }
    ~init() {}
}
pub enum DeclaredModuleType: u8 { Unknown, Esm, CommonJs, }
pub enum CodeImportKind: u8 { EntryPoint, Import, Require, }
pub enum ExternalKind: u8 { UncompiledCode, HostValue, Package, }
pub enum CodeFailure: u8 {
    ModuleNotFound,
    PackageNotFound,
    BuiltinModuleNotFound,
    QueryString,
    InvalidPackageConfiguration,
    InvalidPackageTarget,
    InvalidModuleSpecifier,
    PackagePathNotExported,
    UnsupportedDirectoryImport,
}
pub enum DeclaredSideEffects: u8 { Unspecified, False, True, }
pub enum CaseSensitivity: u8 { Sensitive, Insensitive, }
pub enum KeyKind: u8 { Exact, Directory, Pattern, }
pub enum TargetKind: u8 { Exact, Wildcard, }
pub struct CodeRequest { directory: []const u8 = "", specifier: []const u8 = "", kind: CodeImportKind = .Import, }
pub struct FileSearch {
    directory: []const u8 = "", specifier: []const u8 = "", kind: CodeImportKind = .Import,
    prefers_module_field: bool = false,
}
pub struct CodeFile {
    path: ByteSpan = ByteSpan{},
    host_module: HostModuleId? = null, required: ByteSpan? = null,
}
pub struct ExternalResolution {
    specifier: ByteSpan = ByteSpan{},
    kind: ExternalKind = .Package,
}
pub union(enum) CodeResolution {
    File: CodeFile, HostModule: HostModuleId, External: ExternalResolution, Erased: void, NotFound: CodeFailure,
}
pub struct FoundFileData {
    path: ByteBuf = ByteBuf{},
    required: ByteBuf? = null, links_followed: bool = false, has_side_effects: bool = false,
    ~init() {}
}
pub union(enum) FoundCode {
    File: FoundFileData, External: ByteBuf, NotFound: CodeFailure,
    static fn notFound(): FoundCode {
        return FoundCode{ .NotFound = .ModuleNotFound };
    }
}
pub struct HostModuleSource {
    module: HostModuleId = 0,
    path: ByteBuf = ByteBuf{},
    ~init() {}
}
pub struct HostExternal {
    specifier: ByteBuf = ByteBuf{},
    kind: ExternalKind = .Package,
    ~init() {}
}
pub union(enum) HostResolution {
    Unclaimed: void, Path: ByteBuf, ModuleSource: HostModuleSource, Module: HostModuleId, External: HostExternal,
    Erased: void,
}
pub struct TranspileSettings { jsx_runtime: u8 = 0, keep_names: bool = false, }
pub struct LoaderRequest {
    path: []const u8 = "", kind: CodeImportKind = .Import, is_linked_by_bundler: bool = true,
    type_attribute: ([]const u8)? = null, embed_attribute: ([]const u8)? = null,
    settings: TranspileSettings = TranspileSettings{},
    declared_module_type: DeclaredModuleType = .Unknown,
}
pub struct ExportsKeyVal { key: []const u8 = "", val_idx: u32 = 0, }
pub struct ExportsMap { entries: []const ExportsKeyVal = [], expansion_keys: []const ExportsKeyVal = [], }
pub union(enum) ExportsEntry { Null: void, Invalid: void, Target: []const u8, Array: []const u32, Map: ExportsMap, }
pub struct ExportsGraph { nodes: []const ExportsEntry = [], root: u32 = 0, valid: bool = false, }
pub struct ManifestHandle { id: u32 = 0, module_type: DeclaredModuleType = .Unknown, }
pub struct ExtensionOrders {
    import_project: []const []const u8 = [], import_node_modules: []const []const u8 = [],
    require_project: []const []const u8 = [], require_node_modules: []const []const u8 = [],
    fn forKind(kind: CodeImportKind, in_nm: bool): []const []const u8 {
        if (kind == .Require) { return if (in_nm) _.require_node_modules else _.require_project; }
        return if (in_nm) _.import_node_modules else _.import_project;
    }
}
pub struct ResolutionCacheEntry {
    key: ByteSpan = ByteSpan{},
    val: CodeResolution = CodeResolution{ .NotFound = .ModuleNotFound },
}
pub struct ModuleTypeCacheEntry {
    dir: ByteSpan = ByteSpan{},
    val: DeclaredModuleType = .Unknown,
}
// Pure byte & path utilities
pub fn bytesEql(a: []const u8, b: []const u8): bool { return std.mem.eql(u8, a, b); }
pub fn bytesHasPrefix(s: []const u8, p: []const u8): bool { return s.len >= p.len && std.mem.eql(u8, s[0..p.len], p); }
pub fn bytesHasSuffix(s: []const u8, suf: []const u8): bool { return s.len >= suf.len && std.mem.eql(u8, s[s.len - suf.len..], suf); }
pub fn bytesContains(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0) return true;
    if (needle.len > haystack.len) return false;
    let i: usize = 0;
    while (i + needle.len <= haystack.len) : (i += 1) { if (std.mem.eql(u8, haystack[i..i + needle.len], needle)) return true; }
    return false;
}
pub fn bytesContainsChar(s: []const u8, ch: u8): bool {
    for (c of s) { if (c == ch) return true; }
    return false;
}
pub fn indexOfChar(s: []const u8, ch: u8): usize? {
    let i: usize = 0;
    while (i < s.len) : (i += 1) { if (s[i] == ch) return i; }
    return null;
}
pub fn lastIndexOfChar(s: []const u8, ch: u8): usize? {
    let i: usize = s.len;
    while (i > 0) { i -= 1; if (s[i] == ch) return i; }
    return null;
}
pub fn indexOfAny(s: []const u8, chars: []const u8): usize? {
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        for (c of chars) { if (s[i] == c) return i; }
    }
    return null;
}
pub fn eqIgnoreAsciiCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) { if (std.ascii.toLower(a[i]) != std.ascii.toLower(b[i])) return false; }
    return true;
}
pub fn isSamePath(a: []const u8, b: []const u8, cs: CaseSensitivity): bool {
    return if (cs == .Sensitive) bytesEql(a, b) else eqIgnoreAsciiCase(a, b);
}
pub fn withoutTrailingSlash(path: []const u8): []const u8 {
    let end = path.len;
    while (end > 1 && path[end - 1] == '/') : (end -= 1) {}
    return path[0..end];
}
pub fn basename(path: []const u8): []const u8 {
    const trimmed = withoutTrailingSlash(path);
    if (slash := lastIndexOfChar(trimmed, '/')) { return trimmed[slash + 1..]; }
    return trimmed;
}
pub fn parentDirectory(path: []const u8): []const u8 {
    const trimmed = withoutTrailingSlash(path);
    if (slash := lastIndexOfChar(trimmed, '/')) { return if (slash == 0) "/" else trimmed[0..slash]; }
    return "";
}
pub fn pathExtension(path: []const u8): []const u8 {
    const base = basename(path);
    if (dot := lastIndexOfChar(base, '.')) { if (dot > 0) return base[dot..]; }
    return "";
}
pub fn isAbsolutePath(path: []const u8): bool { return path.len > 0 && path[0] == '/'; }
pub fn isPackagePathNotAbsolute(specifier: []const u8): bool {
    if (specifier.len == 0) return false;
    if (specifier[0] == '/' || specifier[0] == '\\') return false;
    if (bytesHasPrefix(specifier, "./") || bytesHasPrefix(specifier, "../") || bytesEql(specifier, ".") || bytesEql(specifier, "..")) {
        return false;
    }
    return true;
}
pub fn isPackagePath(specifier: []const u8): bool { return !isAbsolutePath(specifier) && isPackagePathNotAbsolute(specifier); }
pub fn hasTrailingDirSep(s: []const u8): bool { return s.len > 0 && (s[s.len - 1] == '/' || s[s.len - 1] == '\\'); }
pub fn insidePath(dir: []const u8, child: []const u8): ByteBuf {
    let out = ByteBuf.fromSlice(dir);
    if (out.len_val > 0 && out.slice()[out.len_val - 1] != '/') out.push('/');
    out.appendSlice(child);
    return out;
}
pub fn normalizeSlashes(s: []const u8): ByteBuf {
    let out = ByteBuf{};
    out.ensureCap(s.len);
    for (c of s) { out.push(if (c == '\\') '/' else c); }
    return out;
}
pub fn joinNormalized(base: []const u8, rel: []const u8): ByteBuf {
    let raw = ByteBuf{};
    if (rel.len > 0 && (rel[0] == '/' || rel[0] == '\\')) {
        raw.appendSlice(rel);
    } else {
        raw.appendSlice(base);
        if (raw.len_val > 0 && raw.slice()[raw.len_val - 1] != '/') raw.push('/');
        raw.appendSlice(rel);
    }
    let norm = normalizeSlashes(raw.slice());
    let parts = List<ByteSpan>{};
    const ns = norm.slice();
    const rooted = ns.len > 0 && ns[0] == '/';
    let i: usize = 0;
    while (i < ns.len) {
        while (i < ns.len && ns[i] == '/') : (i += 1) {}
        if (i >= ns.len) break;
        const start = i;
        while (i < ns.len && ns[i] != '/') : (i += 1) {}
        const seg = ns[start..i];
        if (bytesEql(seg, ".")) continue;
        if (bytesEql(seg, "..")) {
            if (parts.len_val > 0) {
                const last = parts.slice()[parts.len_val - 1];
                if (!bytesEql(ns[last.start..last.end], "..")) { parts.len_val -= 1; continue; }
            }
            if (!rooted) parts.push(ByteSpan{ start: start, end: i });
        } else {
            parts.push(ByteSpan{ start: start, end: i });
        }
    }
    let out = ByteBuf{};
    if (rooted) out.push('/');
    let pi: usize = 0;
    while (pi < parts.len_val) : (pi += 1) {
        if (pi > 0) out.push('/');
        const sp = parts.slice()[pi];
        out.appendSlice(ns[sp.start..sp.end]);
    }
    if (out.isEmpty()) out.push(if (rooted) '/' else '.');
    return out;
}
pub fn namesFileFromFolder(specifier: []const u8): bool {
    return (bytesHasPrefix(specifier, "./") || bytesHasPrefix(specifier, "../"))
        && !isDirectorySpecifier(specifier)
        && !bytesContainsChar(specifier, '\\');
}
pub fn codeResolutionKey(directory: []const u8, kind: CodeImportKind, specifier: []const u8): ByteBuf {
    if (namesFileFromFolder(specifier)) {
        const is_asked_by_pkg = isInNodeModules(directory) || bytesHasSuffix(directory, "/node_modules");
        let sep: []const u8 = "//a";
        if (!is_asked_by_pkg) {
            if (kind == .Import) { sep = "//b"; } else if (kind == .Require) { sep = "//c"; }
        } else {
            if (kind == .EntryPoint) { sep = "//d"; } else if (kind == .Import) { sep = "//e"; } else { sep = "//f"; }
        }
        let key = joinNormalized(directory, specifier);
        key.appendSlice(sep);
        return key;
    }
    const sep: []const u8 = if (kind == .EntryPoint) "//0" else if (kind == .Import) "//1" else "//2";
    let key = ByteBuf.fromSlice(directory);
    key.appendSlice(sep);
    key.appendSlice(specifier);
    return key;
}
pub fn refineFailure(failure: CodeFailure, specifier: []const u8, kind: CodeImportKind): CodeFailure {
    if (failure != .ModuleNotFound) return failure;
    if (bytesHasPrefix(specifier, "node:")) return .BuiltinModuleNotFound;
    const is_pkg = kind != .EntryPoint && isPackagePath(specifier) && !bytesContainsChar(specifier, '/');
    return if (is_pkg) .PackageNotFound else .ModuleNotFound;
}
pub fn moduleTypeFromExtension(path: []const u8, pkg_type: DeclaredModuleType): DeclaredModuleType {
    const name = basename(path);
    const dot = lastIndexOfChar(name, '.') ?? name.len;
    const ext = name[dot..];
    if (bytesEql(ext, ".mjs") || bytesEql(ext, ".mts")) return .Esm;
    if (bytesEql(ext, ".cjs") || bytesEql(ext, ".cts")) return .CommonJs;
    if (bytesEql(ext, ".js") || bytesEql(ext, ".ts")) return pkg_type;
    return .Unknown;
}
/// `join`, but `rest` never replaces `base`, and a `/` at its end is kept.
pub fn joinUnrooted(base: []const u8, rest: []const u8): ByteBuf {
    let trimmed = rest;
    while (trimmed.len > 0 && trimmed[0] == '/') trimmed = trimmed[1..];
    let combined = insidePath(base, trimmed);
    let joined = joinNormalized("/", combined.slice());
    return preserveTrailingSlash(move joined, rest);
}
pub fn preserveTrailingSlash(move joined: ByteBuf, written: []const u8): ByteBuf {
    let out = move joined;
    if (bytesHasSuffix(written, "/") && !bytesHasSuffix(out.slice(), "/")) { out.push('/'); }
    return out;
}
pub fn isInNodeModules(path: []const u8): bool { return bytesContains(path, "/node_modules/"); }
pub fn isDirectorySpecifier(specifier: []const u8): bool {
    if (hasTrailingDirSep(specifier)) return true;
    let before: ([]const u8)? = null;
    if (bytesHasSuffix(specifier, "..")) {
        before = specifier[0..specifier.len - 2];
    } else if (bytesHasSuffix(specifier, ".")) { before = specifier[0..specifier.len - 1]; }
    if (b := before) return b.len == 0 || hasTrailingDirSep(b);
    return false;
}
pub fn restoreDirectorySeparator(move joined: ByteBuf, specifier: []const u8): ByteBuf {
    let out = move joined;
    if (isDirectorySpecifier(specifier) && !bytesHasSuffix(out.slice(), "/")) { out.push('/'); }
    return out;
}
pub fn hexNibble(c: u8): u8? {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return null;
}
pub fn hexPairValue(high: u8, low: u8): u8? {
    const h = hexNibble(high);
    const l = hexNibble(low);
    if (h == null || l == null) return null;
    return (h.? << 4) | l.?;
}
pub fn installedName(specifier: []const u8): ([]const u8)? {
    if (specifier.len == 0 || specifier[0] == '.') return null;
    if (specifier[0] == '@') {
        const first = indexOfChar(specifier, '/');
        if (first == null || first.? + 1 >= specifier.len) return null;
        const rest = specifier[first.? + 1..];
        if (second := indexOfChar(rest, '/')) { return specifier[0..first.? + 1 + second]; }
        return specifier;
    }
    if (slash := indexOfChar(specifier, '/')) return specifier[0..slash];
    return specifier;
}
pub fn writtenPackageName(specifier: []const u8): ([]const u8)? {
    const name = installedName(specifier);
    if (name == null) return null;
    const n = name.?;
    if (n.len > 0 && n[0] == '@') return n;
    if (at := indexOfChar(n, '@')) return if (at > 0) n[0..at] else null;
    return n;
}
pub fn rewrittenExtensions(ext: []const u8): []const []const u8 {
    const js_rewrites: [5][]const u8 = [ ".ts", ".tsx", ".d.ts", ".js", ".jsx" ];
    const mjs_rewrites: [3][]const u8 = [ ".mts", ".d.mts", ".mjs" ];
    const cjs_rewrites: [3][]const u8 = [ ".cts", ".d.cts", ".cjs" ];
    const jsx_rewrites: [2][]const u8 = [ ".tsx", ".jsx" ];
    if (bytesEql(ext, ".js")) return js_rewrites[0..];
    if (bytesEql(ext, ".mjs")) return mjs_rewrites[0..];
    if (bytesEql(ext, ".cjs")) return cjs_rewrites[0..];
    if (bytesEql(ext, ".jsx")) return jsx_rewrites[0..];
    let empty: [0][]const u8 = undefined;
    return empty[0..0];
}
pub struct ParsedPkgSpec {
    name: []const u8 = "",
    subpath: ByteBuf = ByteBuf{},
    ~init() {}
}
pub fn parsePackageSpecifier(specifier: []const u8): ParsedPkgSpec? {
    const opt_name = installedName(specifier);
    if (opt_name == null) return null;
    const name = opt_name.?;
    let rest = specifier[name.len..];
    if (bytesHasPrefix(rest, "@")) {
        const versioned = rest[1..];
        if (slash := indexOfChar(versioned, '/')) {
            rest = if (slash == 0) "" else versioned[slash..];
        } else { rest = ""; }
    }
    if (rest.len + 1 > SUBPATH_CAPACITY) {
        return ParsedPkgSpec{ name: name, subpath: ByteBuf{} };
    }
    let sub = ByteBuf.fromSlice(".");
    sub.appendSlice(rest);
    return ParsedPkgSpec{ name: name, subpath: move sub };
}
// Host callbacks for CodeResolver & PlainSearch
pub struct SearchHost {
    ctx: *!? = null, working_directory: []const u8 = "/", prefers_module_field: bool = false,
    preserves_symlinks: bool = false, case_sensitivity: CaseSensitivity = .Sensitive,
    orders: ExtensionOrders = ExtensionOrders{},
    is_dir_fn: *const fn (*!?, []const u8) bool,
    is_file_fn: *const fn (*!?, []const u8) bool,
    realpath_fn: *const fn (*!?, []const u8, *ByteBuf) void,
    entries_fn: *const fn (*!?, []const u8) []const []const u8,
    read_manifest_fn: *const fn (*!?, []const u8) ManifestHandle?,
    manifest_str_fn: *const fn (*!?, ManifestHandle, []const u8) ([]const u8)?,
    read_exports_fn: *const fn (*!?, ManifestHandle) ExportsGraph,
    matches_condition_fn: *const fn (*!?, []const u8, CodeImportKind) bool,
    resolve_code_fn: *const fn (*!?, CodeRequest) HostResolution,
    resolve_runtime_module_fn: *const fn (*!?, []const u8) HostResolution,
    find_code_file_fn: *const fn (*!?, FileSearch) FoundCode,
    leaves_to_runtime_fn: *const fn (*!?, []const u8) bool,
    declared_side_effects_fn: *const fn (*!?, []const u8) DeclaredSideEffects,
    holds_queries_fn: *const fn (*!?) bool,
    add_query_module_fn: *const fn (*!?, []const u8, []const u8, CodeImportKind, *ByteBuf) bool,
    transpile_settings_fn: *const fn (*!?, []const u8) TranspileSettings,
}
pub struct CodeResolver {
    host: SearchHost,
    pool: ArenaPool = ArenaPool{},
    resolutions: List<ResolutionCacheEntry> = List<ResolutionCacheEntry>{},
    package_module_types: List<ModuleTypeCacheEntry> = List<ModuleTypeCacheEntry>{},
    files_with_side_effects: List<ByteSpan> = List<ByteSpan>{},
    required_files: List<ByteSpan> = List<ByteSpan>{},
    fn resolveCode(*_, request: CodeRequest): CodeResolution {
        if (request.specifier.len == 0) return CodeResolution{ .NotFound = .ModuleNotFound };
        if (ans := _.resolveClaim(_.host.resolve_code_fn(_.host.ctx, request))) return ans;
        return _.resolveUnclaimedCode(request);
    }
    fn resolveUnclaimedCode(*_, request: CodeRequest): CodeResolution {
        if (ans := _.resolveNonPathSpecifier(request)) return ans;
        const dir_raw = if (bytesHasPrefix(request.directory, "/")) request.directory else _.host.working_directory;
        const directory = withoutTrailingSlash(dir_raw);
        let key = codeResolutionKey(directory, request.kind, request.specifier);
        for (entry of _.resolutions.slice()) { if (bytesEql(_.pool.get(entry.key), key.slice())) return entry.val; }
        const key_span = _.pool.keep(key.slice());
        const search = FileSearch{
            directory: directory, specifier: request.specifier, kind: request.kind,
            prefers_module_field: _.host.prefers_module_field,
        };
        let answer = CodeResolution{ .NotFound = .ModuleNotFound };
        const found = _.findCodeFile(search);
        switch (found) {
            .External => |target| {
                if (rt := _.resolveRuntimeModule(target.slice())) {
                    answer = rt;
                } else {
                    const kept_target = _.pool.keep(target.slice());
                    const pkg_search = FileSearch{
                        directory: search.directory, specifier: _.pool.get(kept_target), kind: search.kind,
                        prefers_module_field: search.prefers_module_field,
                    };
                    answer = _.answerSearch(search, _.host.find_code_file_fn(_.host.ctx, pkg_search));
                }
            }
            else => { answer = _.answerSearch(search, found); }
        }
        switch (answer) {
            .File => |cf| {
                const path_bytes = _.pool.get(cf.path);
                if (request.kind != .EntryPoint && _.host.leaves_to_runtime_fn(_.host.ctx, path_bytes)) {
                    answer = CodeResolution{ .External = ExternalResolution{ specifier: cf.path, kind: .HostValue, } }; }
            }
            else => {}
        }
        _.resolutions.push(ResolutionCacheEntry{ key: key_span, val: answer });
        return answer;
    }
    fn answerSearch(*_, search: FileSearch, found: FoundCode): CodeResolution {
        let failure = CodeFailure.ModuleNotFound;
        switch (found) {
            .File => |fd| {
                let path = if (fd.links_followed) fd.path.clone() else _.modulePath(fd.path.slice());
                let req_opt: ByteBuf? = null;
                if (r := fd.required) { req_opt = if (fd.links_followed) r.clone() else _.modulePath(r.slice()); }
                if (fd.has_side_effects) {
                    if (_.host.declared_side_effects_fn(_.host.ctx, path.slice()) != .Unspecified) {
                        _.files_with_side_effects.push(_.pool.keep(path.slice()));
                    }
                    if (rq := req_opt) {
                        if (_.host.declared_side_effects_fn(_.host.ctx, rq.slice()) != .Unspecified) {
                            _.files_with_side_effects.push(_.pool.keep(rq.slice()));
                        }
                    }
                }
                let req_span: ByteSpan? = null;
                if (rq := req_opt) {
                    if (!bytesEql(rq.slice(), path.slice())) {
                        const sp = _.pool.keep(rq.slice());
                        _.required_files.push(sp);
                        req_span = sp;
                    }
                }
                let cf = _.codeFile(path.slice(), null);
                cf.required = req_span;
                return CodeResolution{ .File = cf };
            }
            .External => { failure = .ModuleNotFound; }
            .NotFound => |f| { failure = f; }
        }
        return CodeResolution{ .NotFound = refineFailure(failure, search.specifier, search.kind) };
    }
    fn resolveRuntimeModule(*_, specifier: []const u8): CodeResolution? {
        const claim = _.host.resolve_runtime_module_fn(_.host.ctx, specifier);
        switch (claim) {
            .Unclaimed, .Path, .Erased => { return null; }
            else => { return _.resolveClaim(claim); }
        }
    }
    fn findCodeFile(*_, search: FileSearch): FoundCode {
        const found = _.host.find_code_file_fn(_.host.ctx, search);
        const written_like_pkg = search.kind == .EntryPoint
            && !isAbsolutePath(search.specifier)
            && isPackagePathNotAbsolute(search.specifier);
        if (!written_like_pkg) return found;
        switch (found) {
            .File => { return found; }
            else => {}
        }
        let rel = ByteBuf.fromSlice("./");
        rel.appendSlice(search.specifier);
        const kept = _.pool.keep(rel.slice());
        const retry = _.host.find_code_file_fn(_.host.ctx, FileSearch{
            directory: search.directory, specifier: _.pool.get(kept), kind: search.kind,
            prefers_module_field: search.prefers_module_field,
        });
        switch (retry) {
            .File => { return retry; }
            else => { return found; }
        }
    }
    fn declaredModuleType(*_, path: []const u8): DeclaredModuleType { return moduleTypeFromExtension(path, _.packageModuleType(path)); }
    fn loaderRequest(*_, path: []const u8, kind: CodeImportKind, type_attr: ([]const u8)?, embed_attr: ([]const u8)?): LoaderRequest {
        return LoaderRequest{
            path: path, kind: kind, is_linked_by_bundler: true, type_attribute: type_attr, embed_attribute: embed_attr,
            settings: _.host.transpile_settings_fn(_.host.ctx, path),
            declared_module_type: _.declaredModuleType(path),
        };
    }
    fn isPackageTypeModule(*_, path: []const u8): bool { return _.packageModuleType(path) == .Esm; }
    fn packageModuleType(*_, path: []const u8): DeclaredModuleType {
        if (!bytesHasPrefix(path, "/")) return .Unknown;
        const dir = parentDirectory(path);
        for (entry of _.package_module_types.slice()) { if (bytesEql(_.pool.get(entry.dir), dir)) return entry.val; }
        let declared = DeclaredModuleType.Unknown;
        let cur = dir;
        while (cur.len > 0) {
            if (m := _.host.read_manifest_fn(_.host.ctx, cur)) { declared = m.module_type; break; }
            const next = parentDirectory(cur);
            if (bytesEql(next, cur)) break;
            cur = next;
        }
        _.package_module_types.push(ModuleTypeCacheEntry{ dir: _.pool.keep(dir), val: declared });
        return declared;
    }
    fn moduleTypeWhereImported(*_, path: []const u8): DeclaredModuleType {
        const of_pkg = _.packageModuleType(path);
        if (of_pkg == .CommonJs && _.declaredModuleType(path) == .Esm) return .Unknown;
        return of_pkg;
    }
    fn findNodeModules(directory: []const u8): ByteBuf? {
        if (bytesEql(basename(directory), "node_modules")) return null;
        let cand = insidePath(directory, "node_modules");
        if (_.host.is_dir_fn(_.host.ctx, cand.slice())) return cand;
        return null;
    }
    fn modulePath(found: []const u8): ByteBuf {
        let real = ByteBuf{};
        _.host.realpath_fn(_.host.ctx, found, *real);
        if (!_.host.preserves_symlinks) return real;
        let real_dir = ByteBuf{};
        _.host.realpath_fn(_.host.ctx, parentDirectory(found), *real_dir);
        let expected = insidePath(real_dir.slice(), basename(found));
        if (isSamePath(real.slice(), expected.slice(), _.host.case_sensitivity)) { return ByteBuf.fromSlice(found); }
        return real;
    }
    fn codeFile(*_, path: []const u8, host_module: HostModuleId?): CodeFile {
        return CodeFile{ path: _.pool.keep(path), host_module: host_module, required: null };
    }
    fn resolveClaim(*_, claim: HostResolution): CodeResolution? {
        switch (claim) {
            .Unclaimed => { return null; }
            .Path => |p| { return CodeResolution{ .File = _.codeFile(p.slice(), null) }; }
            .ModuleSource => |ms| { return CodeResolution{ .File = _.codeFile(ms.path.slice(), ms.module) }; }
            .Module => |m| { return CodeResolution{ .HostModule = m }; }
            .External => |ex| {
                return CodeResolution{ .External = ExternalResolution{
                    specifier: _.pool.keep(ex.specifier.slice()), kind: ex.kind,
                } };
            }
            .Erased => { return CodeResolution{ .Erased = {} }; }
        }
    }
    fn resolveNonPathSpecifier(*_, request: CodeRequest): CodeResolution? {
        const spec = request.specifier;
        const is_entry = request.kind == .EntryPoint;
        const is_url = bytesHasPrefix(spec, "http://") || bytesHasPrefix(spec, "https://") || bytesHasPrefix(spec, "//");
        if ((is_url && !is_entry) || bytesHasPrefix(spec, "data:")) {
            return CodeResolution{ .External = ExternalResolution{ specifier: _.pool.keep(spec), kind: .UncompiledCode, } }; }
        if (!is_entry) { if (q := indexOfChar(spec, '?')) return _.resolveSpecifierWithQuery(request, q); }
        if (bytesContainsChar(spec, 0)) return CodeResolution{ .NotFound = .ModuleNotFound };
        return null;
    }
    fn resolveSpecifierWithQuery(*_, request: CodeRequest, start: usize): CodeResolution {
        if (!_.host.holds_queries_fn(_.host.ctx)) return CodeResolution{ .NotFound = .QueryString };
        const spec = request.specifier[0..start];
        const query = request.specifier[start..];
        if (spec.len == 0) return CodeResolution{ .NotFound = .ModuleNotFound };
        const found = _.resolveUnclaimedCode(CodeRequest{ directory: request.directory, specifier: spec, kind: request.kind, });
        switch (found) {
            .File => |cf| {
                if (cf.host_module != null) return CodeResolution{ .NotFound = .QueryString };
                let out_path = ByteBuf{};
                if (_.host.add_query_module_fn(_.host.ctx, _.pool.get(cf.path), query, request.kind, *out_path)) {
                    return CodeResolution{ .File = _.codeFile(out_path.slice(), null) };
                }
                return CodeResolution{ .NotFound = .QueryString };
            }
            .NotFound => |f| { return CodeResolution{ .NotFound = f }; }
            else => { return CodeResolution{ .NotFound = .QueryString }; }
        }
    }
    ~init() {}
}
pub fn foundFile(move path: ByteBuf): FoundCode {
    return FoundCode{ .File = FoundFileData{ path: move path, required: null, links_followed: false, has_side_effects: false, } }; }
pub struct PlainSearch {
    host: SearchHost, kind: CodeImportKind = .Import, prefers_module_field: bool = false,
    fn find(specifier: []const u8, directory: []const u8): FoundCode {
        if (isAbsolutePath(specifier)) {
            let cand = restoreDirectorySeparator(joinNormalized("/", specifier), specifier);
            if (f := _.loadAsFileOrDirectory(cand.slice(), _.host.orders.forKind(_.kind, false))) return f;
            return FoundCode.notFound();
        }
        if (!isPackagePathNotAbsolute(specifier)) {
            let joined = joinNormalized(directory, specifier);
            const order = _.host.orders.forKind(_.kind, isInNodeModules(joined.slice()));
            let cand = restoreDirectorySeparator(move joined, specifier);
            if (f := _.loadAsFileOrDirectory(cand.slice(), order)) return f;
            return FoundCode.notFound();
        }
        return _.loadNodeModules(specifier, directory);
    }
    fn loadNodeModules(specifier: []const u8, directory: []const u8): FoundCode {
        let start = directory;
        while (start.len > 0 && !_.host.is_dir_fn(_.host.ctx, start)) {
            const next = parentDirectory(start);
            if (bytesEql(next, start)) return FoundCode.notFound();
            start = next;
        }
        if (start.len == 0) return FoundCode.notFound();
        let self_ref_dir: ([]const u8)? = null;
        let anc = start;
        while (anc.len > 0) {
            if (m := _.readManifest(anc)) {
                const pkg_name = _.host.manifest_str_fn(_.host.ctx, m, "name") ?? "";
                const ex = _.host.read_exports_fn(_.host.ctx, m);
                if (ex.valid) {
                    if (wn := writtenPackageName(specifier)) { if (bytesEql(wn, pkg_name)) self_ref_dir = anc; }
                }
                break;
            }
            const next = parentDirectory(anc);
            if (bytesEql(next, anc)) break;
            anc = next;
        }
        const is_self_ref = self_ref_dir != null;
        const parsed = parsePackageSpecifier(specifier);
        const walk_base = self_ref_dir ?? start;
        let walk_len = walk_base.len;
        while (walk_len > 0) {
            const cur = walk_base[0..walk_len];
            if (res := _.loadFromPackageDirectory(specifier, parsed, is_self_ref, cur)) return res;
            const next = parentDirectory(cur);
            if (next.len == walk_len) break;
            walk_len = next.len;
        }
        return FoundCode.notFound();
    }
    fn loadFromPackageDirectory(
        specifier: []const u8, parsed: ParsedPkgSpec?, is_self_ref: bool, directory: []const u8,
    ): FoundCode? {
        let nm_opt: ByteBuf? = null;
        if (!is_self_ref) {
            const found_nm = _.findNodeModules(directory);
            if (found_nm == null) return null;
            nm_opt = found_nm;
        }
        let has_pkg_dir = false;
        if (p := parsed) {
            let pkg_dir = ByteBuf{};
            if (nm := nm_opt) { pkg_dir = joinUnrooted(nm.slice(), p.name); } else { pkg_dir = ByteBuf.fromSlice(directory); }
            if (_.host.is_dir_fn(_.host.ctx, pkg_dir.slice())) {
                has_pkg_dir = true;
                if (m := _.readManifest(pkg_dir.slice())) {
                    const ex = _.host.read_exports_fn(_.host.ctx, m);
                    if (ex.valid) { return _.findInExports(pkg_dir.slice(), ex, p.subpath.slice()); }
                }
            }
        }
        let candidate = ByteBuf{};
        if (nm := nm_opt) { candidate = joinUnrooted(nm.slice(), specifier); } else { candidate = ByteBuf.fromSlice(directory); }
        const order = _.host.orders.forKind(_.kind, has_pkg_dir);
        return _.loadAsFileOrDirectory(candidate.slice(), order);
    }
    fn findNodeModules(directory: []const u8): ByteBuf? {
        if (bytesEql(basename(directory), "node_modules")) return null;
        let cand = insidePath(directory, "node_modules");
        if (_.host.is_dir_fn(_.host.ctx, cand.slice())) return cand;
        return null;
    }
    fn readManifest(directory: []const u8): ManifestHandle? {
        let path = insidePath(directory, "package.json");
        if (!_.host.is_file_fn(_.host.ctx, path.slice())) return null;
        return _.host.read_manifest_fn(_.host.ctx, directory);
    }
    fn findInExports(directory: []const u8, exports: ExportsGraph, subpath: []const u8): FoundCode {
        const first = _.loadExported(directory, exports, subpath);
        switch (first) {
            .File => { return first; }
            else => {}
        }
        if (bytesEql(pathExtension(subpath), ".js") && subpath.len > 3) {
            const stripped = _.loadExported(directory, exports, subpath[0..subpath.len - 3]);
            switch (stripped) {
                .File => { return stripped; }
                else => {}
            }
        }
        if (bytesEql(subpath, "./package.json")) { return foundFile(insidePath(directory, "package.json")); }
        return first;
    }
    fn loadExported(directory: []const u8, exports: ExportsGraph, subpath: []const u8): FoundCode {
        let resolved = resolveExports(exports, subpath, _.host.matches_condition_fn, _.host.ctx, _.kind);
        if (!resolved.ok) return FoundCode{ .NotFound = resolved.failure };
        const rpath = resolved.path.slice();
        if (!bytesHasPrefix(rpath, PACKAGE_URL)) return FoundCode.notFound();
        const relative = rpath[PACKAGE_URL.len..];
        let target = joinUnrooted(directory, relative);
        if (resolved.key_kind == .Directory) {
            const order = _.host.orders.forKind(_.kind, true);
            if (f := _.loadAsFileOrDirectory(target.slice(), order)) return f;
            return FoundCode.notFound();
        }
        const tkind = if (resolved.key_kind == .Exact) TargetKind.Exact else TargetKind.Wildcard;
        return _.loadTargetFile(target.slice(), tkind);
    }
    fn loadTargetFile(target: []const u8, tkind: TargetKind): FoundCode {
        const directory = parentDirectory(target);
        if (!_.host.is_dir_fn(_.host.ctx, directory)) return FoundCode{ .NotFound = .ModuleNotFound };
        if (_.host.is_file_fn(_.host.ctx, target)) return foundFile(ByteBuf.fromSlice(target));
        const order = _.host.orders.forKind(_.kind, isInNodeModules(directory));
        const is_dir = _.host.is_dir_fn(_.host.ctx, target);
        if (is_dir && tkind == .Exact) return FoundCode{ .NotFound = .UnsupportedDirectoryImport };
        if (probed := _.probeTargetExtensions(target, order, tkind)) return foundFile(move probed);
        return FoundCode{ .NotFound = if (is_dir) .UnsupportedDirectoryImport else .ModuleNotFound };
    }
    fn probeTargetExtensions(path: []const u8, extensions: []const []const u8, target: TargetKind): ByteBuf? {
        if (target == .Wildcard && pathExtension(path).len == 0) { if (f := _.findFileWithExtension(path, extensions)) return f; }
        return _.findRewrittenFile(path);
    }
    fn loadAsFileOrDirectory(path: []const u8, extensions: []const []const u8): FoundCode? {
        if (file := _.loadAsFile(path, extensions)) return foundFile(move file);
        const directory = withoutTrailingSlash(path);
        if (!_.host.is_dir_fn(_.host.ctx, directory)) return null;
        if (m := _.readManifest(directory)) { if (from_main := _.loadFromMainFields(directory, m, extensions)) return from_main; }
        if (idx := _.loadAsIndex(directory, extensions)) return foundFile(move idx);
        return null;
    }
    fn loadAsFile(path: []const u8, extensions: []const []const u8): ByteBuf? {
        const trimmed = withoutTrailingSlash(path);
        if (trimmed.len == 0 || bytesHasSuffix(trimmed, "/")) return null;
        if (!_.host.is_dir_fn(_.host.ctx, parentDirectory(trimmed))) return null;
        if (_.host.is_file_fn(_.host.ctx, trimmed)) return ByteBuf.fromSlice(trimmed);
        const has_trailing = trimmed.len != path.len;
        if (!has_trailing) { if (f := _.findFileWithExtension(trimmed, extensions)) return f; }
        if (rw := _.findRewrittenFile(trimmed)) return rw;
        return _.findFileInAnotherCase(trimmed);
    }
    fn findFileInAnotherCase(path: []const u8): ByteBuf? {
        const directory = parentDirectory(path);
        const slash = lastIndexOfChar(path, '/');
        if (slash == null) return null;
        const name = path[slash.? + 1..];
        const files = _.host.entries_fn(_.host.ctx, directory);
        for (f of files) { if (eqIgnoreAsciiCase(f, name)) return insidePath(directory, f); }
        return null;
    }
    fn loadAsIndex(directory: []const u8, extensions: []const []const u8): ByteBuf? {
        let stem = insidePath(directory, "index");
        return _.findFileWithExtension(stem.slice(), extensions);
    }
    fn loadFromMainFields(directory: []const u8, manifest: ManifestHandle, extensions: []const []const u8): FoundCode? {
        const prefers_main = !(_.prefers_module_field && _.kind != .Require);
        for (field of MAIN_FIELDS) {
            const opt_val = _.host.manifest_str_fn(_.host.ctx, manifest, field);
            if (opt_val == null || opt_val.?.len == 0) continue;
            const val = opt_val.?;
            const is_main = bytesEql(field, "main");
            const found = if (is_main)
                _.loadFromMainField(directory, val, MAIN_FIELD_EXTENSIONS[0..])
            else
                _.loadFromMainField(directory, val, extensions);
            if (found == null) continue;
            if (is_main) return foundFile(move found.?);
            const main_val = _.host.manifest_str_fn(_.host.ctx, manifest, "main");
            let main_found: ByteBuf? = null;
            if (mv := main_val) {
                if (mv.len > 0) {
                    main_found = _.loadFromMainField(directory, mv, MAIN_FIELD_EXTENSIONS[0..]);
                } else { main_found = _.loadAsIndex(directory, MAIN_FIELD_EXTENSIONS[0..]); }
            } else { main_found = _.loadAsIndex(directory, MAIN_FIELD_EXTENSIONS[0..]); }
            if (prefers_main) { if (mf := main_found) return foundFile(move mf); return foundFile(move found.?); }
            return FoundCode{ .File = FoundFileData{
                path: move found.?, required: move main_found, links_followed: false, has_side_effects: false,
            } };
        }
        return null;
    }
    fn loadFromMainField(directory: []const u8, val: []const u8, extensions: []const []const u8): ByteBuf? {
        let target = preserveTrailingSlash(joinNormalized(directory, val), val);
        if (f := _.loadAsFile(target.slice(), extensions)) return f;
        if (!_.host.is_dir_fn(_.host.ctx, target.slice())) return null;
        return _.loadAsIndex(target.slice(), extensions);
    }
    fn findRewrittenFile(path: []const u8): ByteBuf? {
        let base_start: usize = 0;
        if (slash := lastIndexOfChar(path, '/')) base_start = slash + 1;
        const rel_dot = lastIndexOfChar(path[base_start..], '.');
        if (rel_dot == null) return null;
        const dot = base_start + rel_dot.?;
        const stem = path[0..dot];
        const ext = path[dot..];
        const keeps_mod_ext = isInNodeModules(path) && !_.host.matches_condition_fn(_.host.ctx, AOT_CONDITION, _.kind);
        if (keeps_mod_ext && (bytesEql(ext, ".mjs") || bytesEql(ext, ".cjs"))) return null;
        return _.findFileWithExtension(stem, rewrittenExtensions(ext));
    }
    fn findFileWithExtension(stem: []const u8, extensions: []const []const u8): ByteBuf? {
        if (extensions.len == 0) return null;
        let longest: usize = 0;
        for (ext of extensions) { if (ext.len > longest) longest = ext.len; }
        let cand = ByteBuf{};
        cand.ensureCap(stem.len + longest);
        cand.appendSlice(stem);
        for (ext of extensions) {
            cand.appendSlice(ext);
            if (_.host.is_file_fn(_.host.ctx, cand.slice())) return cand;
            cand.truncate(stem.len);
        }
        return null;
    }
}
// Package.json `exports` resolution
pub struct ExportsMatch { node_idx: u32 = 0, key_kind: KeyKind = .Exact, matched: []const u8 = "", }
pub struct ExportsResolveResult {
    ok: bool = false, key_kind: KeyKind = .Exact,
    path: ByteBuf = ByteBuf{},
    failure: CodeFailure = .PackagePathNotExported,
    ~init() {}
}
pub struct PickResult { found: bool = false, ok: bool = false, target: []const u8 = "", failure: CodeFailure = .PackagePathNotExported, }
pub fn keysStartWithDot(map: ExportsMap): bool { return map.entries.len > 0 && bytesHasPrefix(map.entries[0].key, "."); }
pub fn valueForKey(map: ExportsMap, key: []const u8): u32? {
    for (entry of map.entries) { if (bytesEql(entry.key, key)) return entry.val_idx; }
    return null;
}
pub fn mainExport(graph: ExportsGraph, idx: u32): u32? {
    const entry = graph.nodes[idx];
    switch (entry) {
        .Target, .Array => { return idx; }
        .Map => |m| { if (keysStartWithDot(m)) return valueForKey(m, "."); return idx; }
        .Null, .Invalid => { return null; }
    }
}
pub struct ExpansionMatch { kind: KeyKind = .Directory, subpath: []const u8 = "", }
pub fn matchExpansionKey(key: []const u8, match_key: []const u8): ExpansionMatch? {
    const star = indexOfChar(key, '*');
    if (star == null) {
        if (bytesHasPrefix(match_key, key)) {
            return ExpansionMatch{ kind: .Directory, subpath: match_key[key.len..] };
        }
        return null;
    }
    const base = key[0..star.?];
    const trailer = key[star.? + 1..];
    if (!bytesHasPrefix(match_key, base)) return null;
    const after_base = match_key[base.len..];
    if (!bytesHasSuffix(after_base, trailer)) return null;
    const subpath = after_base[0..after_base.len - trailer.len];
    if (trailer.len == 0 || subpath.len > 0) {
        return ExpansionMatch{ kind: .Pattern, subpath: subpath };
    }
    return null;
}
pub fn findTableEntry(match_key: []const u8, map: ExportsMap): ExportsMatch? {
    if (!bytesHasSuffix(match_key, "/") && !bytesContainsChar(match_key, '*')) {
        if (target := valueForKey(map, match_key)) {
            return ExportsMatch{ node_idx: target, key_kind: .Exact, matched: "" };
        }
    }
    for (kv of map.expansion_keys) {
        if (m := matchExpansionKey(kv.key, match_key)) {
            return ExportsMatch{ node_idx: kv.val_idx, key_kind: m.kind, matched: m.subpath };
        }
    }
    return null;
}
pub fn pickTarget(
    graph: ExportsGraph, idx: u32,
    holds_fn: *const fn (*!?, []const u8, CodeImportKind) bool,
    ctx: *!?, kind: CodeImportKind, depth: usize,
): PickResult {
    if (depth >= MAX_EXPORTS_DEPTH) {
        return PickResult{ found: true, ok: false, failure: .InvalidPackageConfiguration };
    }
    const entry = graph.nodes[idx];
    switch (entry) {
        .Target => |t| { return PickResult{ found: true, ok: true, target: t }; }
        .Null => { return PickResult{ found: true, ok: false, failure: .PackagePathNotExported }; }
        .Invalid => { return PickResult{ found: true, ok: false, failure: .InvalidPackageTarget }; }
        .Map => |m| {
            for (kv of m.entries) {
                if (!holds_fn(ctx, kv.key, kind)) continue;
                const r = pickTarget(graph, kv.val_idx, holds_fn, ctx, kind, depth + 1);
                if (r.found) return r;
            }
            return PickResult{ found: false };
        }
        .Array => |items| {
            if (items.len == 0) return PickResult{ found: true, ok: false, failure: .PackagePathNotExported };
            for (item of items) { const r = pickTarget(graph, item, holds_fn, ctx, kind, depth + 1); if (r.found) return r; }
            return PickResult{ found: false };
        }
    }
}
pub fn resolveExports(
    graph: ExportsGraph, subpath: []const u8,
    holds_fn: *const fn (*!?, []const u8, CodeImportKind) bool,
    ctx: *!?, kind: CodeImportKind,
): ExportsResolveResult {
    if (!graph.valid || graph.root >= graph.nodes.len) {
        return ExportsResolveResult{ ok: false, failure: .InvalidPackageConfiguration };
    }
    const root_node = graph.nodes[graph.root];
    switch (root_node) {
        .Invalid => { return ExportsResolveResult{ ok: false, failure: .InvalidPackageConfiguration }; }
        else => {}
    }
    let matched: ExportsMatch? = null;
    if (bytesEql(subpath, ".")) {
        if (m_idx := mainExport(graph, graph.root)) {
            matched = ExportsMatch{ node_idx: m_idx, key_kind: .Exact, matched: "" };
        }
    } else {
        switch (root_node) {
            .Map => |m| { if (keysStartWithDot(m)) matched = findTableEntry(subpath, m); }
            else => {}
        }
    }
    if (matched == null) return ExportsResolveResult{ ok: false, failure: .PackagePathNotExported };
    const em = matched.?;
    const picked = pickTarget(graph, em.node_idx, holds_fn, ctx, kind, 0);
    if (!picked.found) return ExportsResolveResult{ ok: false, failure: .PackagePathNotExported };
    if (!picked.ok) return ExportsResolveResult{ ok: false, failure: picked.failure };
    let resolved_text = resolveTargetText(picked.target, em.key_kind, em.matched);
    if (!resolved_text.ok) return ExportsResolveResult{ ok: false, failure: resolved_text.failure };
    let decoded = decodeTargetPath(move resolved_text.path);
    if (!decoded.ok) return ExportsResolveResult{ ok: false, failure: decoded.failure };
    return ExportsResolveResult{ ok: true, key_kind: em.key_kind, path: move decoded.path };
}
pub fn resolveTargetText(target: []const u8, key: KeyKind, subpath: []const u8): ExportsResolveResult {
    if (PACKAGE_URL.len + target.len + subpath.len + JOIN_HEADROOM > MAX_PATH_BYTES) {
        return ExportsResolveResult{ ok: false, failure: .InvalidPackageTarget };
    }
    if (key != .Pattern && subpath.len > 0 && !bytesHasSuffix(target, "/")) {
        return ExportsResolveResult{ ok: false, failure: .InvalidModuleSpecifier };
    }
    if (hasInvalidSubpathSegment(subpath)) {
        return ExportsResolveResult{ ok: false, failure: .InvalidModuleSpecifier };
    }
    if (!bytesHasPrefix(target, "./") || hasInvalidSegment(target)) {
        return ExportsResolveResult{ ok: false, failure: .InvalidPackageTarget };
    }
    let norm_target = normalizeSlashes(target);
    let norm_sub = normalizeSlashes(subpath);
    let resolved = joinUnrooted(PACKAGE_URL, norm_target.slice());
    if (hasInvalidSegment(resolved.slice())) {
        return ExportsResolveResult{ ok: false, failure: .InvalidModuleSpecifier };
    }
    if (key == .Exact || key == .Directory) {
        let cat = ByteBuf.fromSlice(norm_target.slice());
        cat.appendSlice(norm_sub.slice());
        return ExportsResolveResult{ ok: true, key_kind: key, path: joinUnrooted(PACKAGE_URL, cat.slice()) };
    }
    let subbed = substituteSubpath(resolved.slice(), norm_sub.slice());
    if (subbed == null) return ExportsResolveResult{ ok: false, failure: .InvalidModuleSpecifier };
    if (hasInvalidSegment(subbed.?.slice())) {
        return ExportsResolveResult{ ok: false, failure: .InvalidModuleSpecifier };
    }
    return ExportsResolveResult{ ok: true, key_kind: key, path: move subbed.? };
}
pub fn substituteSubpath(pattern: []const u8, subpath: []const u8): ByteBuf? {
    let stars: usize = 0;
    for (c of pattern) { if (c == '*') stars += 1; }
    const total = pattern.len - stars + stars * subpath.len;
    if (total > MAX_PATH_BYTES) return null;
    let out = ByteBuf{};
    out.ensureCap(total);
    for (c of pattern) {
        if (c == '*') { out.appendSlice(subpath); } else { out.push(c); }
    }
    return out;
}
pub fn decodeTargetPath(move path: ByteBuf): ExportsResolveResult {
    let out = move path;
    if (bytesContainsChar(out.slice(), '%')) {
        let dec_opt = decodePath(out.slice());
        if (dec_opt == null) return ExportsResolveResult{ ok: false, failure: .InvalidModuleSpecifier };
        out = move dec_opt.?;
    }
    const s = out.slice();
    if (s.len > 0 && (s[s.len - 1] == '/' || s[s.len - 1] == '\\')) {
        return ExportsResolveResult{ ok: false, failure: .UnsupportedDirectoryImport };
    }
    return ExportsResolveResult{ ok: true, path: move out };
}
pub fn decodePath(path: []const u8): ByteBuf? {
    for (es of ENCODED_SLASHES) { if (bytesContains(path, es)) return null; }
    return decodePercent(path);
}
pub fn hasInvalidSegment(path: []const u8): bool {
    if (sep := indexOfAny(path, SEPARATORS)) { return hasInvalidSubpathSegment(path[sep + 1..]); }
    return true;
}
pub fn hasInvalidSubpathSegment(path: []const u8): bool {
    let pos: usize = 0;
    while (pos <= path.len) {
        let end = pos;
        while (end < path.len && path[end] != '/' && path[end] != '\\') : (end += 1) {}
        if (isInvalidSegment(path[pos..end])) return true;
        if (end == path.len) break;
        pos = end + 1;
    }
    return false;
}
pub fn isInvalidSegment(segment: []const u8): bool {
    let decoded: [12]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
    let len: usize = 0;
    let i: usize = 0;
    while (i < segment.len) {
        if (len == 12) return false;
        let ch = segment[i];
        let step: usize = 1;
        if (ch == '%' && i + 2 < segment.len) {
            if (val := hexPairValue(segment[i + 1], segment[i + 2])) { ch = val; step = 3; }
        }
        decoded[len] = std.ascii.toLower(ch);
        len += 1;
        i += step;
    }
    const s = decoded[0..len];
    return bytesEql(s, ".") || bytesEql(s, "..") || bytesEql(s, "node_modules");
}
pub fn decodePercent(text: []const u8): ByteBuf? {
    let out = ByteBuf{};
    out.ensureCap(text.len);
    let i: usize = 0;
    while (i < text.len) {
        if (text[i] == '%') {
            if (i + 2 >= text.len) return null;
            const val = hexPairValue(text[i + 1], text[i + 2]);
            if (val == null) return null;
            out.push(val.?);
            i += 3;
        } else { out.push(text[i]); i += 1; }
    }
    return out;
}
