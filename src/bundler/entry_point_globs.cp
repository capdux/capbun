// Source: bun-v1.5.0 src/bundler/entry_point_globs.rs | Eco: decouple

import bmap from "../resolver/browser_map.cp";

const OwnedPathBuf = bmap.OwnedPathBuf;

pub enum GlobstarMode: u8 { Disabled, Enabled }

pub struct SplitEntryPattern {
    dir: []const u8,
    escaped_pattern: OwnedPathBuf,

    ~init() { _.escaped_pattern.~init(); }
}

fn isPathSep(c: u8): bool { return c == '/' || c == '\\'; }

/// Detects whether `entry` contains glob metacharacters (`*`, `?`, `[`, `{`, `!`).
pub fn detectGlobSyntax(entry: []const u8): bool {
    return std.mem.indexOfAny(u8, entry, "*?[{!") != null;
}

/// `onResolve` callbacks receive a `*` entry pattern as written; the bundler expands it if they decline.
pub fn isForPlugins(entry: []const u8, plugin_has_resolve_matches: bool): bool {
    return std.mem.indexOfScalar(u8, entry, '*') != null && plugin_has_resolve_matches;
}

/// Returns `true` when `entry` uses glob syntax and does not refer to an existing literal file.
pub fn isEntryPattern(in_file_map: bool, exists_on_disk: bool, entry: []const u8): bool {
    return detectGlobSyntax(entry) && !(in_file_map || exists_on_disk);
}

/// Splits an entry point containing `*` into `(dir, escaped_pattern)` where `[id]` and `(group)`
/// are escaped as literal path characters while `*` remains a wildcard.
pub fn prepareEntryPattern(entry: []const u8, is_existing_file: bool): SplitEntryPattern? {
    const star_idx = std.mem.indexOfScalar(u8, entry, '*') ?? return null;
    if (is_existing_file) return null;

    let split_at: usize = 0;
    let i: usize = star_idx;
    while (i > 0) {
        i -= 1;
        if (isPathSep(entry[i])) { split_at = i + 1; break; }
    }
    const dir = entry[0..split_at];
    const rest = entry[split_at..];

    // "[id]" and "(group)" are literal directory/file names, not glob character classes.
    let pattern = OwnedPathBuf.init();
    for (raw_c of rest) {
        const c: u8 = if (raw_c == '\\') '/' else raw_c;
        switch (c) {
            '[', '{', '(', '?' => { pattern.push('['); pattern.push(c); pattern.push(']'); },
            '!' => pattern.appendSlice("{!}"),
            else => pattern.push(c),
        }
    }
    return SplitEntryPattern{ dir: dir, escaped_pattern: move pattern };
}

/// RAII list of expanded entry point paths.
pub struct ExpandedEntries {
    ptr: ([*]OwnedPathBuf!)? = null,
    len_val: usize = 0,
    cap: usize = 0,

    static fn init(): ExpandedEntries { return ExpandedEntries{ ptr: null, len_val: 0, cap: 0 }; }
    fn len(): usize { return _.len_val; }
    fn slice(): []const OwnedPathBuf {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        return [];
    }
    fn push(*_, move item: OwnedPathBuf) {
        if (_.len_val == _.cap) {
            const new_cap: usize = if (_.cap == 0) 8 else _.cap * 2;
            unsafe {
                let mem = std.heap.c_allocator.alloc(OwnedPathBuf, new_cap) catch @panic("OOM");
                if (_.len_val > 0) {
                    if (old := _.ptr) {
                        @memcpy(mem[0.._.len_val], old[0.._.len_val]);
                        std.heap.c_allocator.free(old[0.._.cap]);
                    }
                }
                _.ptr = mem.ptr;
                _.cap = new_cap;
            }
        }
        if (*p := _.ptr) { unsafe { p[_.len_val] = move item; } _.len_val += 1; }
    }
    fn pushJoined(*_, dir: []const u8, rel: []const u8) {
        let joined = OwnedPathBuf.init();
        joined.appendSlice(dir);
        joined.appendSlice(rel);
        _.push(move joined);
    }
    ~init() {
        if (_.cap > 0) {
            if (*p := _.ptr) {
                let i: usize = 0;
                while (i < _.len_val) : (i += 1) { unsafe { p[i].~init(); } }
                unsafe { std.heap.c_allocator.free(p[0.._.cap]); }
            }
            _.ptr = null;
            _.len_val = 0;
            _.cap = 0;
        }
    }
}
