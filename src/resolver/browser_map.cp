// Source: bun-v1.5.0 src/resolver/browser_map.rs | Eco: decouple

pub enum BrowserPathKind: u8 { AbsolutePath, PackagePath }
pub struct BrowserMapEntry { key: []const u8, value: []const u8 }
pub struct BrowserMap {
    entries: []const BrowserMapEntry,
    fn get(key: []const u8): ([]const u8)? { for (entry of _.entries) { if (std.mem.eql(u8, entry.key, key)) return entry.value; } return null; }
}
pub struct BrowserScope { abs_path: []const u8, browser_map: BrowserMap? }
pub struct BrowserDirInfo {
    abs_path: []const u8, enclosing_scope: (*const BrowserScope)?,
    fn getEnclosingBrowserScope(): (*const BrowserScope)? { return _.enclosing_scope; }
}
pub struct RemappedTarget { scope: *const BrowserScope, path: []const u8 }
/// `"./file.js": false` -> Disabled; otherwise `path` resolved from `scope`.
pub union(enum) Remapped { Disabled, To: RemappedTarget }

/// RAII owned byte buffer isolating heap allocation inside `unsafe {}`.
pub struct OwnedPathBuf {
    ptr: ([*]u8!)? = null, len_val: usize = 0, cap: usize = 0,
    static fn empty(): OwnedPathBuf { return OwnedPathBuf{ ptr: null, len_val: 0, cap: 0 }; }
    static fn fromSlice(s: []const u8): OwnedPathBuf { let out = OwnedPathBuf.empty(); out.appendSlice(s); return move out; }
    fn slice(): []const u8 { if (p := _.ptr) return unsafe { p[0.._.len_val] }; return []; }
    fn reserve(*_, extra: usize) {
        const needed = _.len_val + extra; if (needed <= _.cap) return;
        let new_cap: usize = if (_.cap == 0) 64 else _.cap * 2; while (new_cap < needed) { new_cap *= 2; }
        unsafe {
            let mem = std.heap.c_allocator.alloc(u8, new_cap) catch @panic("OOM");
            if (_.len_val > 0) { if (old := _.ptr) { @memcpy(mem[0.._.len_val], old[0.._.len_val]); std.heap.c_allocator.free(old[0.._.cap]); } }
            _.ptr = mem.ptr; _.cap = new_cap;
        }
    }
    fn appendByte(*_, b: u8) { _.reserve(1); if (*p := _.ptr) { unsafe { p[_.len_val] = b; } _.len_val += 1; } }
    fn appendSlice(*_, s: []const u8) { if (s.len == 0) return; _.reserve(s.len); if (*p := _.ptr) { unsafe { @memcpy(p[_.len_val.._.len_val + s.len], s); } _.len_val += s.len; } }
    fn truncate(*_, new_len: usize) { if (new_len < _.len_val) _.len_val = new_len; }
    fn popIfSlash(*_) { if (_.len_val > 0) { if (p := _.ptr) { if (unsafe { p[_.len_val - 1] } == '/') _.len_val -= 1; } } }
    ~init() { if (_.cap > 0) { if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap]); } } _.ptr = null; _.len_val = 0; _.cap = 0; } }
}

fn bmIsSep(b: u8): bool { return b == '/' || b == '\\'; }
fn bmIsPackagePath(p: []const u8): bool {
    if (p.len == 0 || bmIsSep(p[0])) return false;
    if (p[0] == '.' && (p.len == 1 || bmIsSep(p[1]) || (p[1] == '.' && (p.len == 2 || bmIsSep(p[2]))))) return false;
    return !(p.len >= 2 && p[1] == ':');
}
fn bmWithoutTrailingSep(p: []const u8): []const u8 { let end = p.len; while (end > 1 && bmIsSep(p[end - 1])) { end -= 1; } return p[0..end]; }
fn bmToPortable(p: []const u8): OwnedPathBuf { let out = OwnedPathBuf.empty(); out.reserve(p.len); for (b of p) { out.appendByte(if (b == '\\') '/' else b); } return move out; }
fn bmExtension(file: []const u8): []const u8 { let i = file.len; while (i > 0) { i -= 1; if (bmIsSep(file[i])) return ""; if (file[i] == '.') return if (i == 0 || bmIsSep(file[i - 1])) "" else file[i..file.len]; } return ""; }
fn bmStripPrefix(file: []const u8, prefix: []const u8): ([]const u8)? {
    const clean = bmWithoutTrailingSep(prefix);
    if (file.len < clean.len || !std.mem.eql(u8, file[0..clean.len], clean)) return null;
    if (file.len == clean.len) return "";
    return if (bmIsSep(file[clean.len])) file[clean.len + 1..file.len] else null;
}
fn bmPathRelativePortable(from_dir: []const u8, to_path: []const u8): OwnedPathBuf {
    const a = bmToPortable(bmWithoutTrailingSep(from_dir)); const b = bmToPortable(bmWithoutTrailingSep(to_path));
    const sa = a.slice(); const sb = b.slice();
    if (std.mem.eql(u8, sa, sb)) return OwnedPathBuf.empty();
    if (sb.len > sa.len && std.mem.startsWith(u8, sb, sa) && sb[sa.len] == '/') return OwnedPathBuf.fromSlice(sb[sa.len + 1..sb.len]);
    let common: usize = 0; let i: usize = 0;
    const min_len = if (sa.len < sb.len) sa.len else sb.len;
    while (i < min_len && sa[i] == sb[i]) : (i += 1) { if (sa[i] == '/') common = i; }
    let out = OwnedPathBuf.empty(); let j = common;
    while (j < sa.len) : (j += 1) { if (sa[j] == '/') out.appendSlice("../"); }
    out.appendSlice(if (common < sb.len && sb[common] == '/') sb[common + 1..sb.len] else sb[common..sb.len]);
    return move out;
}

/// The spelling under which `checkBrowserMap` finds `key`. "./pkg" and "pkg" stay different keys.
pub fn normalizeKey(key: []const u8): OwnedPathBuf {
    let portable = bmToPortable(key);
    if (bmIsPackagePath(portable.slice())) { return move portable; } else {
        let norm = OwnedPathBuf.fromSlice("./");
        const s = bmWithoutTrailingSep(portable.slice());
        let start: usize = 0;
        while (start < s.len && (s[start] == '.' || s[start] == '/')) { if (s[start] == '.' && start + 1 < s.len && s[start + 1] == '.') break; start += 1; }
        norm.appendSlice(s[start..s.len]);
        return move norm;
    }
}

/// `file` without what `specifier` leaves out of it, if that is its path from the "browser" map of `dir`.
pub fn pathAsSpelledInScope(dir: BrowserDirInfo, specifier: []const u8, file: []const u8): ([]const u8)? {
    const scope_opt = dir.getEnclosingBrowserScope(); if (scope_opt == null) return null;
    const stripped_opt = bmStripPrefix(file, scope_opt.?.abs_path); if (stripped_opt == null) return null;
    const in_scope = bmToPortable(stripped_opt.?); const spec_port = bmToPortable(specifier);
    const in_s = in_scope.slice(); const sp_s = spec_port.slice();
    if (!std.mem.startsWith(u8, in_s, sp_s)) return null;
    const left_out = in_s[sp_s.len..in_s.len];
    const ext = if (std.mem.startsWith(u8, left_out, "/index")) left_out[6..left_out.len] else left_out;
    return if (left_out.len == 0 || std.mem.eql(u8, ext, bmExtension(file))) file[0..file.len - left_out.len] else null;
}

fn bmCheckFile(browser_map: BrowserMap, path: *OwnedPathBuf, exts: []const []const u8): ([]const u8)? {
    if (hit := browser_map.get(path.slice())) return hit;
    const base_len = path.len_val;
    for (ext of exts) { path.appendSlice(ext); const hit = browser_map.get(path.slice()); path.truncate(base_len); if (h := hit) return h; }
    return null;
}
fn bmCheckPath(browser_map: BrowserMap, parts: []const []const u8, exts: []const []const u8): ([]const u8)? {
    let path = OwnedPathBuf.empty();
    for (part of parts) { path.appendSlice(part); }
    if (hit := bmCheckFile(browser_map, *path, exts)) return hit;
    path.popIfSlash(); path.appendSlice("/index");
    return bmCheckFile(browser_map, *path, exts);
}
fn bmHasNodeModulesSegment(dir: []const u8): bool { let start: usize = 0; let i: usize = 0; while (i <= dir.len) : (i += 1) { if (i == dir.len || dir[i] == '/') { if (std.mem.eql(u8, dir[start..i], "node_modules")) return true; start = i + 1; } } return false; }
pub struct BrowserMapResolver {
    care_about_browser_field: bool, extensions: []const []const u8,
    fn checkBrowserMap(resolve_dir_info: BrowserDirInfo, input_path: []const u8, kind: BrowserPathKind): Remapped? {
        if (!_.care_about_browser_field) return null;
        const scope_opt = resolve_dir_info.getEnclosingBrowserScope(); if (scope_opt == null) return null;
        const scope = scope_opt.?; const bm_opt = scope.browser_map; if (bm_opt == null) return null;
        const browser_map = bm_opt.?; let remapped: ([]const u8)? = null;
        switch (kind) {
            .AbsolutePath => {
                const rel = bmPathRelativePortable(scope.abs_path, input_path);
                if (rel.slice().len == 0) return null;
                const p1: [1][]const u8 = [rel.slice()];
                if (hit := bmCheckPath(browser_map, p1[0..1], _.extensions)) { remapped = hit; }
                else { const p2: [2][]const u8 = ["./", rel.slice()]; remapped = bmCheckPath(browser_map, p2[0..2], _.extensions); }
            },
            .PackagePath => {
                const port = bmToPortable(input_path); const p1: [1][]const u8 = [port.slice()];
                if (hit := bmCheckPath(browser_map, p1[0..1], _.extensions)) { remapped = hit; } else {
                    const dir = bmPathRelativePortable(scope.abs_path, resolve_dir_info.abs_path);
                    if (bmHasNodeModulesSegment(dir.slice())) return null;
                    const slash: []const u8 = if (dir.slice().len == 0) "" else "/";
                    const p4: [4][]const u8 = ["./", dir.slice(), slash, port.slice()];
                    const no_exts: [0][]const u8 = undefined;
                    remapped = bmCheckPath(browser_map, p4[0..4], no_exts[0..0]);
                }
            },
        }
        if (remapped == null) return null;
        const target = remapped.?;
        return if (target.len == 0) .Disabled else Remapped{ To: RemappedTarget{ scope: scope, path: target } };
    }
}
