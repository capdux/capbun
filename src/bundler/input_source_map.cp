// Source: bun-v1.5.0 src/bundler/input_source_map.rs | Eco: decouple
//! Follows the `sourceMappingURL` comment of an input file with path-confinement and memory budget.

pub err BudgetError { BudgetExceeded }
pub err LoadMapError { InvalidDataUrl, InvalidSourceMap, BudgetExceeded }

pub const SOURCE_EXTENSIONS: [18][]const u8 = [
    ".js", ".jsx", ".mjs", ".cjs", ".ts", ".tsx", ".mts", ".cts", ".coffee", ".vue",
    ".svelte", ".astro", ".css", ".scss", ".sass", ".less", ".styl", ".pcss",
];

/// Tracks remaining bytes allowed when loading an input source map and its referenced sources.
pub struct Budget {
    remaining: usize = 0,
    fn spend(*_, amount: usize)!BudgetError { if (amount > _.remaining) return error.BudgetExceeded; _.remaining -= amount; }
}

/// In proportion to the file, because any number of files can link to one map.
pub fn budgetFor(source_len: usize, is_dependency: bool): Budget {
    const base: usize = if (is_dependency) (@as(usize, 64) << 10) else (@as(usize, 16) << 20);
    return Budget{ remaining: base +| @min(source_len *| 32, @as(usize, 512) << 20) };
}

/// RAII owned byte buffer isolating `std.heap.c_allocator` inside `unsafe {}`.
pub struct OwnedBytes {
    ptr: [*]u8! = undefined, len_val: usize = 0, cap_val: usize = 0,
    static fn init(): OwnedBytes { return OwnedBytes{ ptr: undefined, len_val: 0, cap_val: 0 }; }
    static fn fromSlice(data: []const u8): OwnedBytes { let b = OwnedBytes.init(); b.appendSlice(data); return b; }
    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }
    fn slice(): []const u8 { return if (_.len_val == 0) "" else unsafe { _.ptr[0.._.len_val] }; }
    fn reserve(*_, additional: usize) {
        const needed = _.len_val + additional;
        if (needed <= _.cap_val) return;
        let new_cap: usize = if (_.cap_val == 0) 64 else _.cap_val * 2;
        while (new_cap < needed) { new_cap *= 2; }
        unsafe {
            const mem = if (_.cap_val == 0) std.heap.c_allocator.alloc(u8, new_cap) catch @panic("OOM")
                else std.heap.c_allocator.realloc(_.ptr[0.._.cap_val], new_cap) catch @panic("OOM");
            _.ptr = mem.ptr; _.cap_val = mem.len;
        }
    }
    fn push(*_, byte: u8) { _.reserve(1); unsafe { _.ptr[_.len_val] = byte; } _.len_val += 1; }
    fn appendSlice(*_, data: []const u8) {
        if (data.len == 0) return;
        _.reserve(data.len);
        unsafe { @memcpy(_.ptr[_.len_val.._.len_val + data.len], data); }
        _.len_val += data.len;
    }
    ~init() { if (_.cap_val > 0) { unsafe { std.heap.c_allocator.free(_.ptr[0.._.cap_val]); } _.len_val = 0; _.cap_val = 0; } }
}

/// RAII growable list isolating `std.heap.c_allocator` inside `unsafe {}`.
pub struct OwnedList<T> {
    ptr: [*]T! = undefined, len_val: usize = 0, cap_val: usize = 0,
    static fn init(): OwnedList<T> { return OwnedList<T>{ ptr: undefined, len_val: 0, cap_val: 0 }; }
    fn len(): usize { return _.len_val; }
    fn slice(): []const T {
        if (_.len_val == 0) { let empty: [0]T = undefined; return empty[0..0]; }
        return unsafe { _.ptr[0.._.len_val] };
    }
    fn sliceMut(*_): []T {
        if (_.len_val == 0) { let empty: [0]T = undefined; return empty[0..0]; }
        return unsafe { _.ptr[0.._.len_val] };
    }
    fn reserve(*_, additional: usize) {
        const needed = _.len_val + additional;
        if (needed <= _.cap_val) return;
        let new_cap: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
        while (new_cap < needed) { new_cap *= 2; }
        unsafe {
            const mem = if (_.cap_val == 0) std.heap.c_allocator.alloc(T, new_cap) catch @panic("OOM")
                else std.heap.c_allocator.realloc(_.ptr[0.._.cap_val], new_cap) catch @panic("OOM");
            _.ptr = mem.ptr; _.cap_val = mem.len;
        }
    }
    fn append(*_, item: T) { _.reserve(1); unsafe { _.ptr[_.len_val] = item; } _.len_val += 1; }
    fn pop(*_): T? { if (_.len_val == 0) return null; _.len_val -= 1; return unsafe { _.ptr[_.len_val] }; }
    ~init() { if (_.cap_val > 0) { unsafe { std.heap.c_allocator.free(_.ptr[0.._.cap_val]); } _.len_val = 0; _.cap_val = 0; } }
}

pub enum SourceLocationKind: u8 { Url = 0, File = 1 }
pub struct SourceEntry {
    location_kind: SourceLocationKind = .Url, location: OwnedBytes, has_quoted_contents: bool = false, quoted_contents: OwnedBytes,
    fn setContents(*_, raw: []const u8) {
        _.quoted_contents.~init();
        _.quoted_contents = OwnedBytes.init();
        _.quoted_contents.push('"');
        for (b of raw) {
            switch (b) {
                '"' => _.quoted_contents.appendSlice("\\\""), '\\' => _.quoted_contents.appendSlice("\\\\"),
                '\n' => _.quoted_contents.appendSlice("\\n"), '\r' => _.quoted_contents.appendSlice("\\r"),
                '\t' => _.quoted_contents.appendSlice("\\t"), else => _.quoted_contents.push(b),
            }
        }
        _.quoted_contents.push('"');
        _.has_quoted_contents = true;
    }
    ~init() { _.location.~init(); _.quoted_contents.~init(); }
}

pub struct InputSourceMap {
    sources: OwnedList<SourceEntry>,
    static fn init(): InputSourceMap { return InputSourceMap{ sources: OwnedList<SourceEntry>.init() }; }
    ~init() { for (*s of _.sources.sliceMut()) { s.~init(); } _.sources.~init(); }
}

pub struct SourceInput { path_text: []const u8 = "", contents: []const u8 = "", is_file: bool = true, is_dependency: bool = false, is_data_url: bool = false }
pub struct TextRange { loc: u32 = 0, len: u32 = 0 }
pub type ParseDataUrlFn = *const fn (*!?, []const u8, *OwnedBytes) i8;
pub type ParseMapJsonFn = *const fn (*!?, []const u8, *Budget, *InputSourceMap) i8;
pub type WarnFn = *const fn (*!?, u32, []const u8) void;
pub struct LoadHooks {
    ctx: *!? = null, cwd: []const u8 = "",
    parse_data_url_fn: ParseDataUrlFn? = null, parse_map_json_fn: ParseMapJsonFn? = null, warn_fn: WarnFn? = null,
}

fn stripPathPrefix(path: []const u8, prefix: []const u8): ([]const u8)? {
    if (prefix.len == 0 || path.len < prefix.len || !std.mem.eql(u8, path[0..prefix.len], prefix)) return null;
    if (path.len == prefix.len) return "";
    if (prefix[prefix.len - 1] == '/' || path[prefix.len] == '/') return path[if (path[prefix.len] == '/') prefix.len + 1 else prefix.len..];
    return null;
}

fn dirnameOrRoot(path: []const u8): []const u8 { return std.fs.path.dirname(path) ?? "/"; }

fn pathExists(dir: []const u8, child: []const u8): bool {
    let joined = OwnedBytes.fromSlice(dir);
    if (dir.len > 0 && dir[dir.len - 1] != '/') joined.push('/');
    joined.appendSlice(child);
    std.fs.cwd().access(joined.slice(), .{}) catch return false;
    return true;
}

/// Restricts source-map disk reads to the package, project, or own directory.
pub struct Reader {
    root: []const u8, is_in_project: bool,
    static fn init(dir: []const u8, cwd: []const u8, is_dependency: bool): Reader? {
        const is_in_project = stripPathPrefix(dir, cwd) != null && !std.mem.eql(u8, cwd, "/");
        let cur = dir;
        let found_root: ([]const u8)? = null;
        while (true) {
            const parent = dirnameOrRoot(cur);
            const grand = if (std.mem.startsWith(u8, std.fs.path.basename(parent), "@")) dirnameOrRoot(parent) else parent;
            const is_pkg = std.mem.eql(u8, std.fs.path.basename(grand), "node_modules")
                || (is_dependency && std.mem.indexOf(u8, cur, "node_modules") == null);
            const contains_cwd = stripPathPrefix(cwd, cur) != null;
            if (is_pkg || contains_cwd) { if (is_in_project || is_pkg) found_root = cur; break; }
            if (std.mem.eql(u8, parent, cur)) break;
            cur = parent;
        }
        if (found_root == null) {
            cur = dir;
            while (stripPathPrefix(cwd, cur) == null) {
                if (pathExists(cur, "package.json")) { found_root = cur; break; }
                const parent = dirnameOrRoot(cur);
                if (std.mem.eql(u8, parent, cur)) break;
                cur = parent;
            }
        }
        const final_root = found_root ?? (if (stripPathPrefix(cwd, dir) == null) dir else return null);
        return Reader{ root: final_root, is_in_project: is_in_project };
    }
    fn nameInsideRoot(path: []const u8): OwnedBytes {
        let out = OwnedBytes.fromSlice(_.root);
        if (rel := stripPathPrefix(path, _.root)) {
            if (rel.len > 0) { if (out.len() > 0 && out.slice()[out.len() - 1] != '/') out.push('/'); out.appendSlice(rel); }
        }
        return move out;
    }
    fn read(path: []const u8, budget: *Budget): OwnedBytes? {
        const rel = stripPathPrefix(path, _.root) ?? return null;
        if (std.mem.indexOfScalar(u8, rel, 0) != null) return null;
        let file = std.fs.cwd().openFile(path, .{}) catch return null;
        defer file.close();
        const st = file.stat() catch return null;
        if (st.kind != .file || !_.reallyContains(path)) return null;
        const size = @as(usize, @intCast(st.size));
        budget.spend(size) catch return null;
        let buf = OwnedBytes.init();
        buf.reserve(size);
        let chunk: [4096]u8 = undefined;
        while (true) { const n = file.read(&chunk) catch return null; if (n == 0) break; buf.appendSlice(chunk[0..n]); }
        return move buf;
    }
    fn reallyContains(path: []const u8): bool {
        let real_buf: [std.fs.max_path_bytes]u8 = undefined;
        const real_path = std.fs.cwd().realpath(path, &real_buf) catch return false;
        if (stripPathPrefix(real_path, _.root) != null) return true;
        let root_buf: [std.fs.max_path_bytes]u8 = undefined;
        const real_root = std.fs.cwd().realpath(_.root, &root_buf) catch return false;
        return stripPathPrefix(real_path, real_root) != null;
    }
}

fn hexVal(c: u8): u8? {
    return switch (c) { '0'..='9' => c - '0', 'a'..='f' => c - 'a' + 10, 'A'..='F' => c - 'A' + 10, else => null };
}

/// Resolves a source-map URL relative to `dir`, rejecting non-file schemes and UNC paths.
pub fn filePathFromUrl(dir: []const u8, url: []const u8): OwnedBytes? {
    let raw = url;
    if (std.mem.startsWith(u8, url, "file://")) {
        const rest = url[7..];
        const trimmed = if (std.mem.startsWith(u8, rest, "localhost")) rest[9..] else rest;
        if (!std.mem.startsWith(u8, trimmed, "/")) return null;
        raw = trimmed;
    } else {
        for (b of url) { if (b == '/') break; if (b == ':') return null; }
    }
    let decoded = OwnedBytes.init();
    let i: usize = 0;
    while (i < raw.len) {
        if (raw[i] == '%' && i + 2 < raw.len) {
            const hi = hexVal(raw[i + 1]); const lo = hexVal(raw[i + 2]);
            if (hi != null && lo != null) { decoded.push((hi.? << 4) | lo.?); i += 3; continue; }
        }
        decoded.push(raw[i]); i += 1;
    }
    const p = decoded.slice();
    if (p.len == 0 || !std.unicode.utf8ValidateSlice(p)) return null;
    if (p.len >= 2 && (p[0] == '/' || p[0] == '\\') && (p[1] == '/' || p[1] == '\\')) return null;
    if (p[0] == '/') return move decoded;
    let joined = OwnedBytes.fromSlice(dir);
    if (joined.len() > 0 && joined.slice()[joined.len() - 1] != '/') joined.push('/');
    joined.appendSlice(p);
    return move joined;
}

fn hasSourceExtension(path: []const u8): bool {
    const ext = std.fs.path.extension(path);
    for (allowed of SOURCE_EXTENSIONS) { if (std.mem.eql(u8, ext, allowed)) return true; }
    return false;
}

/// Loads and validates an input source map from a `sourceMappingURL` comment range.
pub fn load(source: SourceInput, comment: TextRange, hooks: LoadHooks): (InputSourceMap?)!LoadMapError {
    const start = @as(usize, comment.loc);
    const url = source.contents[start..@min(start + @as(usize, comment.len), source.contents.len)];
    let budget = budgetFor(source.contents.len, source.is_dependency);
    let reader_opt: Reader? = null;
    let map_dir = OwnedBytes.init();
    if (source.is_file && std.fs.path.isAbsolute(source.path_text)) {
        const dir = dirnameOrRoot(source.path_text);
        reader_opt = Reader.init(dir, hooks.cwd, source.is_dependency) ?? return null;
        map_dir = OwnedBytes.fromSlice(dir);
    }
    let json_buf = OwnedBytes.init();
    let has_json = false;
    if (parse_data := hooks.parse_data_url_fn) {
        const rc = parse_data(hooks.ctx, url, &json_buf);
        if (rc < 0) return error.InvalidDataUrl;
        if (rc > 0) has_json = true;
    }
    if (!has_json) {
        if (reader := reader_opt) {
            const q_idx = std.mem.indexOfAny(u8, url, "?#") ?? url.len;
            const path = filePathFromUrl(map_dir.slice(), url[0..q_idx]) ?? return null;
            map_dir.~init(); map_dir = OwnedBytes.fromSlice(dirnameOrRoot(path.slice()));
            if (disk := reader.read(path.slice(), &budget)) { json_buf = move disk; has_json = true; }
        }
    }
    if (!has_json) return null;
    let map = InputSourceMap.init();
    if (parse_json := hooks.parse_map_json_fn) {
        const rc = parse_json(hooks.ctx, json_buf.slice(), &budget, &map);
        if (rc < 0) return error.InvalidSourceMap;
        if (rc == 0) return null;
    } else return null;
    if (reader := reader_opt) {
        for (*orig of map.sources.sliceMut()) {
            if (orig.location_kind != .Url) continue;
            let resolved = if (orig.location.len() == 0) OwnedBytes.fromSlice(source.path_text)
                else (filePathFromUrl(map_dir.slice(), orig.location.slice()) ?? continue);
            budget.spend(resolved.len()) catch return error.BudgetExceeded;
            if (!orig.has_quoted_contents && hasSourceExtension(resolved.slice())) {
                if (disk := reader.read(resolved.slice(), &budget)) {
                    if (!std.mem.eql(u8, disk.slice(), source.contents)) {
                        const raw = disk.slice();
                        orig.setContents(if (raw.len >= 3 && raw[0] == 0xEF && raw[1] == 0xBB && raw[2] == 0xBF) raw[3..] else raw);
                        budget.spend(orig.quoted_contents.len() -| raw.len) catch return error.BudgetExceeded;
                    }
                }
            }
            if (source.is_dependency) resolved = reader.nameInsideRoot(resolved.slice());
            orig.location.~init(); orig.location = move resolved; orig.location_kind = .File;
        }
    }
    const is_own = !source.is_dependency && !source.is_data_url && (if (r := reader_opt) r.is_in_project else true);
    if (!is_own) {
        for (*orig of map.sources.sliceMut()) {
            if (!orig.has_quoted_contents) return null;
            if (std.mem.eql(u8, orig.quoted_contents.slice(), "\"\"")) orig.setContents("\n");
        }
    }
    return move map;
}

pub fn warnAboutInvalidMap(hooks: LoadHooks, is_dependency: bool, loc: u32, reason: []const u8) {
    if (!is_dependency) { if (w := hooks.warn_fn) { w(hooks.ctx, loc, reason); } }
}
