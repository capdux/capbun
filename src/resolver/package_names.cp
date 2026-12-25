// Source: bun-v1.5.0 src/resolver/package_names.rs | Eco: decouple

import { OwnedPathBuf } from "./browser_map.cp";
import { TsConfigPathEntry } from "./import_meta_glob.cp";

pub const ENDS_SEARCH: []const u8 = "//";
pub const LEADS_OUTSIDE: []const u8 = "//.";
pub const LEADS_OUTSIDE_AS_FOLDER: []const u8 = "///.";
pub const NODE_MODULES: []const u8 = "node_modules";

/// What may stand behind the name of a file where a program writes the name without it.
pub const SPELLINGS: [11][]const u8 = [
    "", ".tsx", ".ts", ".mts", ".cts", ".jsx", ".js", ".mjs", ".cjs", ".json", ".node",
];

pub enum AliasKind: u8 { Paths, BaseUrl }
pub enum LoadKind: u8 { Import, Require }
pub enum PathKind: u8 { File, Folder }
pub enum PnImportKind: u8 { Require, Dynamic }

/// A file or a folder: where it is on the disk of the build, and where in the executable.
pub struct BuildPaths {
    source_path: []const u8, public_path: []const u8,
    fn cmp(other: BuildPaths): std.math.Order { const s = std.mem.order(u8, _.source_path, other.source_path); return if (s != .eq) s else std.mem.order(u8, _.public_path, other.public_path); }
    fn eql(other: BuildPaths): bool { return std.mem.eql(u8, _.source_path, other.source_path) && std.mem.eql(u8, _.public_path, other.public_path); }
}

/// `compiled_program::CompiledPackageName`, with positions in the list of entry points asked about.
pub struct PackageName {
    public_path: OwnedPathBuf, required: u32?, imported: u32?,
    hides_other_paths: bool, is_hidden_from_require: bool, is_hidden_from_import: bool,
    ~init() { _.public_path.~init(); }
}

/// A name that the build asked for from `directory`, and that the "exports" of its package turned away.
pub struct RefusedName {
    directory: OwnedPathBuf, specifier: OwnedPathBuf, load_kind: LoadKind,
    ~init() { _.directory.~init(); _.specifier.~init(); }
}

/// `compiled_program::CompiledPathAlias`
pub struct PathAlias {
    folder: OwnedPathBuf, key: OwnedPathBuf, target: OwnedPathBuf, kind: AliasKind,
    ~init() { _.folder.~init(); _.key.~init(); _.target.~init(); }
}

/// A name that leads to a file of the program, which need not be an entry point: public paths.
pub struct FurtherPackageName {
    path: OwnedPathBuf, required: OwnedPathBuf?, imported: OwnedPathBuf?, hides_other_paths: bool,
    ~init() {
        _.path.~init();
        if (_.required != null) { _.required.?.~init(); _.required = null; }
        if (_.imported != null) { _.imported.?.~init(); _.imported = null; }
    }
}

/// RAII list of `OwnedPathBuf` isolating heap allocation inside `unsafe {}`.
pub struct OwnedBytesList {
    ptr: ([*]OwnedPathBuf!)? = null, len_val: usize = 0, cap: usize = 0,
    static fn empty(): OwnedBytesList { return OwnedBytesList{ ptr: null, len_val: 0, cap: 0 }; }
    fn len(): usize { return _.len_val; }
    fn slice(): []const OwnedPathBuf { if (p := _.ptr) return unsafe { p[0.._.len_val] }; return []; }
    fn reserve(*_, extra: usize) {
        const needed = _.len_val + extra; if (needed <= _.cap) return;
        let new_cap: usize = if (_.cap == 0) 8 else _.cap * 2; while (new_cap < needed) { new_cap *= 2; }
        unsafe {
            let mem = std.heap.c_allocator.alloc(OwnedPathBuf, new_cap) catch @panic("OOM");
            if (_.len_val > 0) { if (old := _.ptr) { @memcpy(mem[0.._.len_val], old[0.._.len_val]); std.heap.c_allocator.free(old[0.._.cap]); } }
            _.ptr = mem.ptr; _.cap = new_cap;
        }
    }
    fn push(*_, move item: OwnedPathBuf) { _.reserve(1); if (*p := _.ptr) { unsafe { p[_.len_val] = move item; } _.len_val += 1; } }
    fn cloneAll(): OwnedBytesList { let out = OwnedBytesList.empty(); out.reserve(_.len_val); for (item of _.slice()) { out.push(OwnedPathBuf.fromSlice(item.slice())); } return move out; }
    fn sortAndDedup(*_) {
        if (_.len_val <= 1) return;
        if (*p := _.ptr) {
            let i: usize = 1;
            while (i < _.len_val) : (i += 1) {
                let j = i;
                while (j > 0) : (j -= 1) {
                    if (std.mem.order(u8, unsafe { p[j - 1].slice() }, unsafe { p[j].slice() }) != .gt) break;
                    unsafe { const tmp = p[j - 1]; p[j - 1] = p[j]; p[j] = tmp; }
                }
            }
            let w: usize = 1; let k: usize = 1;
            while (k < _.len_val) : (k += 1) {
                if (std.mem.eql(u8, unsafe { p[w - 1].slice() }, unsafe { p[k].slice() })) { unsafe { p[k].~init(); } }
                else { if (w != k) { unsafe { p[w] = p[k]; } } w += 1; }
            }
            _.len_val = w;
        }
    }
    fn partitionPoint(needle: []const u8): usize {
        let lo: usize = 0; let hi = _.len_val; const items = _.slice();
        while (lo < hi) { const mid = lo + (hi - lo) / 2; if (std.mem.order(u8, items[mid].slice(), needle) == .lt) { lo = mid + 1; } else { hi = mid; } }
        return lo;
    }
    fn binarySearch(needle: []const u8): bool { const pos = _.partitionPoint(needle); const items = _.slice(); return pos < items.len && std.mem.eql(u8, items[pos].slice(), needle); }
    ~init() { if (_.cap > 0) { if (*p := _.ptr) { let i: usize = 0; while (i < _.len_val) : (i += 1) { unsafe { p[i].~init(); } } unsafe { std.heap.c_allocator.free(p[0.._.cap]); } } _.ptr = null; _.len_val = 0; _.cap = 0; } }
}

/// RAII list of `BuildPaths`.
pub struct BuildPathsList {
    ptr: ([*]BuildPaths!)? = null, len_val: usize = 0, cap: usize = 0,
    static fn empty(): BuildPathsList { return BuildPathsList{ ptr: null, len_val: 0, cap: 0 }; }
    fn len(): usize { return _.len_val; }
    fn slice(): []const BuildPaths { if (p := _.ptr) return unsafe { p[0.._.len_val] }; return []; }
    fn reserve(*_, extra: usize) {
        const needed = _.len_val + extra; if (needed <= _.cap) return;
        let new_cap: usize = if (_.cap == 0) 8 else _.cap * 2; while (new_cap < needed) { new_cap *= 2; }
        unsafe {
            let mem = std.heap.c_allocator.alloc(BuildPaths, new_cap) catch @panic("OOM");
            if (_.len_val > 0) { if (old := _.ptr) { @memcpy(mem[0.._.len_val], old[0.._.len_val]); std.heap.c_allocator.free(old[0.._.cap]); } }
            _.ptr = mem.ptr; _.cap = new_cap;
        }
    }
    fn push(*_, item: BuildPaths) { _.reserve(1); if (*p := _.ptr) { unsafe { p[_.len_val] = item; } _.len_val += 1; } }
    fn sortAndDedup(*_) {
        if (_.len_val <= 1) return;
        if (*p := _.ptr) {
            let i: usize = 1;
            while (i < _.len_val) : (i += 1) { let j = i; while (j > 0) : (j -= 1) { const a = unsafe { p[j - 1] }; const b = unsafe { p[j] }; if (a.cmp(b) != .gt) break; unsafe { p[j - 1] = b; p[j] = a; } } }
            let w: usize = 1; let k: usize = 1;
            while (k < _.len_val) : (k += 1) { const a = unsafe { p[w - 1] }; const b = unsafe { p[k] }; if (!a.eql(b)) { if (w != k) { unsafe { p[w] = b; } } w += 1; } }
            _.len_val = w;
        }
    }
    fn sortBySourcePath(*_) {
        if (_.len_val <= 1) return;
        if (*p := _.ptr) {
            let i: usize = 1;
            while (i < _.len_val) : (i += 1) { let j = i; while (j > 0) : (j -= 1) { const a = unsafe { p[j - 1] }; const b = unsafe { p[j] }; if (compareSourcePaths(a.source_path, b.source_path) != .gt) break; unsafe { p[j - 1] = b; p[j] = a; } } }
        }
    }
    fn binarySearchSourcePath(path: []const u8): usize? {
        let lo: usize = 0; let hi = _.len_val; const items = _.slice();
        while (lo < hi) { const mid = lo + (hi - lo) / 2; const ord = compareSourcePaths(items[mid].source_path, path); if (ord == .eq) return mid; if (ord == .lt) { lo = mid + 1; } else { hi = mid; } }
        return null;
    }
    fn binarySearchExactSource(path: []const u8): usize? {
        let lo: usize = 0; let hi = _.len_val; const items = _.slice();
        while (lo < hi) { const mid = lo + (hi - lo) / 2; const ord = std.mem.order(u8, items[mid].source_path, path); if (ord == .eq) return mid; if (ord == .lt) { lo = mid + 1; } else { hi = mid; } }
        return null;
    }
    ~init() { if (_.cap > 0) { if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap]); } } _.ptr = null; _.len_val = 0; _.cap = 0; } }
}

/// RAII list of `PackageName`.
pub struct PackageNameList {
    ptr: ([*]PackageName!)? = null, len_val: usize = 0, cap: usize = 0,
    static fn empty(): PackageNameList { return PackageNameList{ ptr: null, len_val: 0, cap: 0 }; }
    fn len(): usize { return _.len_val; }
    fn slice(): []const PackageName { if (p := _.ptr) return unsafe { p[0.._.len_val] }; return []; }
    fn reserve(*_, extra: usize) {
        const needed = _.len_val + extra; if (needed <= _.cap) return;
        let new_cap: usize = if (_.cap == 0) 8 else _.cap * 2; while (new_cap < needed) { new_cap *= 2; }
        unsafe {
            let mem = std.heap.c_allocator.alloc(PackageName, new_cap) catch @panic("OOM");
            if (_.len_val > 0) { if (old := _.ptr) { @memcpy(mem[0.._.len_val], old[0.._.len_val]); std.heap.c_allocator.free(old[0.._.cap]); } }
            _.ptr = mem.ptr; _.cap = new_cap;
        }
    }
    fn push(*_, move item: PackageName) { _.reserve(1); if (*p := _.ptr) { unsafe { p[_.len_val] = move item; } _.len_val += 1; } }
    fn extendFrom(*_, move other: PackageNameList) {
        _.reserve(other.len_val);
        if (*src := other.ptr) {
            if (*dst := _.ptr) { let i: usize = 0; while (i < other.len_val) : (i += 1) { unsafe { dst[_.len_val] = src[i]; } _.len_val += 1; } }
            unsafe { std.heap.c_allocator.free(src[0..other.cap]); }
        }
    }
    fn sortAndDedup(*_, merge_hidden: bool) {
        if (_.len_val <= 1) return;
        if (*p := _.ptr) {
            let i: usize = 1;
            while (i < _.len_val) : (i += 1) { let j = i; while (j > 0) : (j -= 1) { if (std.mem.order(u8, unsafe { p[j - 1].public_path.slice() }, unsafe { p[j].public_path.slice() }) != .gt) break; unsafe { const tmp = p[j - 1]; p[j - 1] = p[j]; p[j] = tmp; } } }
            let w: usize = 1; let k: usize = 1;
            while (k < _.len_val) : (k += 1) {
                if (std.mem.eql(u8, unsafe { p[w - 1].public_path.slice() }, unsafe { p[k].public_path.slice() })) {
                    if (merge_hidden) { unsafe { p[w - 1].is_hidden_from_require = p[w - 1].is_hidden_from_require || p[k].is_hidden_from_require; p[w - 1].is_hidden_from_import = p[w - 1].is_hidden_from_import || p[k].is_hidden_from_import; } }
                    unsafe { p[k].~init(); }
                } else { if (w != k) { unsafe { p[w] = p[k]; } } w += 1; }
            }
            _.len_val = w;
        }
    }
    ~init() { if (_.cap > 0) { if (*p := _.ptr) { let i: usize = 0; while (i < _.len_val) : (i += 1) { unsafe { p[i].~init(); } } unsafe { std.heap.c_allocator.free(p[0.._.cap]); } } _.ptr = null; _.len_val = 0; _.cap = 0; } }
}

/// RAII list of `FurtherPackageName`.
pub struct FurtherPackageNameList {
    ptr: ([*]FurtherPackageName!)? = null, len_val: usize = 0, cap: usize = 0,
    static fn empty(): FurtherPackageNameList { return FurtherPackageNameList{ ptr: null, len_val: 0, cap: 0 }; }
    fn len(): usize { return _.len_val; }
    fn slice(): []const FurtherPackageName { if (p := _.ptr) return unsafe { p[0.._.len_val] }; return []; }
    fn reserve(*_, extra: usize) {
        const needed = _.len_val + extra; if (needed <= _.cap) return;
        let new_cap: usize = if (_.cap == 0) 8 else _.cap * 2; while (new_cap < needed) { new_cap *= 2; }
        unsafe {
            let mem = std.heap.c_allocator.alloc(FurtherPackageName, new_cap) catch @panic("OOM");
            if (_.len_val > 0) { if (old := _.ptr) { @memcpy(mem[0.._.len_val], old[0.._.len_val]); std.heap.c_allocator.free(old[0.._.cap]); } }
            _.ptr = mem.ptr; _.cap = new_cap;
        }
    }
    fn push(*_, move item: FurtherPackageName) { _.reserve(1); if (*p := _.ptr) { unsafe { p[_.len_val] = move item; } _.len_val += 1; } }
    fn sortAndDedup(*_) {
        if (_.len_val <= 1) return;
        if (*p := _.ptr) {
            let i: usize = 1;
            while (i < _.len_val) : (i += 1) { let j = i; while (j > 0) : (j -= 1) { if (std.mem.order(u8, unsafe { p[j - 1].path.slice() }, unsafe { p[j].path.slice() }) != .gt) break; unsafe { const tmp = p[j - 1]; p[j - 1] = p[j]; p[j] = tmp; } } }
            let w: usize = 1; let k: usize = 1;
            while (k < _.len_val) : (k += 1) { if (std.mem.eql(u8, unsafe { p[w - 1].path.slice() }, unsafe { p[k].path.slice() })) { unsafe { p[k].~init(); } } else { if (w != k) { unsafe { p[w] = p[k]; } } w += 1; } }
            _.len_val = w;
        }
    }
    ~init() { if (_.cap > 0) { if (*p := _.ptr) { let i: usize = 0; while (i < _.len_val) : (i += 1) { unsafe { p[i].~init(); } } unsafe { std.heap.c_allocator.free(p[0.._.cap]); } } _.ptr = null; _.len_val = 0; _.cap = 0; } }
}

/// RAII list of `PathAlias`.
pub struct PathAliasList {
    ptr: ([*]PathAlias!)? = null, len_val: usize = 0, cap: usize = 0,
    static fn empty(): PathAliasList { return PathAliasList{ ptr: null, len_val: 0, cap: 0 }; }
    fn len(): usize { return _.len_val; }
    fn slice(): []const PathAlias { if (p := _.ptr) return unsafe { p[0.._.len_val] }; return []; }
    fn push(*_, move item: PathAlias) {
        if (_.len_val + 1 > _.cap) {
            const new_cap: usize = if (_.cap == 0) 8 else _.cap * 2;
            unsafe {
                let mem = std.heap.c_allocator.alloc(PathAlias, new_cap) catch @panic("OOM");
                if (_.len_val > 0) { if (old := _.ptr) { @memcpy(mem[0.._.len_val], old[0.._.len_val]); std.heap.c_allocator.free(old[0.._.cap]); } }
                _.ptr = mem.ptr; _.cap = new_cap;
            }
        }
        if (*p := _.ptr) { unsafe { p[_.len_val] = move item; } _.len_val += 1; }
    }
    ~init() { if (_.cap > 0) { if (*p := _.ptr) { let i: usize = 0; while (i < _.len_val) : (i += 1) { unsafe { p[i].~init(); } } unsafe { std.heap.c_allocator.free(p[0.._.cap]); } } _.ptr = null; _.len_val = 0; _.cap = 0; } }
}

struct AskedEntry {
    folder: BuildPaths, name: OwnedPathBuf, kind: PathKind,
    fn cmp(other: AskedEntry): std.math.Order {
        const fc = _.folder.cmp(other.folder); if (fc != .eq) return fc;
        const nc = std.mem.order(u8, _.name.slice(), other.name.slice()); if (nc != .eq) return nc;
        return std.math.order(@intFromEnum(_.kind), @intFromEnum(other.kind));
    }
    ~init() { _.name.~init(); }
}

struct AskedList {
    ptr: ([*]AskedEntry!)? = null, len_val: usize = 0, cap: usize = 0,
    static fn empty(): AskedList { return AskedList{ ptr: null, len_val: 0, cap: 0 }; }
    fn slice(): []const AskedEntry { if (p := _.ptr) return unsafe { p[0.._.len_val] }; return []; }
    fn push(*_, move item: AskedEntry) {
        if (_.len_val + 1 > _.cap) {
            const new_cap: usize = if (_.cap == 0) 16 else _.cap * 2;
            unsafe {
                let mem = std.heap.c_allocator.alloc(AskedEntry, new_cap) catch @panic("OOM");
                if (_.len_val > 0) { if (old := _.ptr) { @memcpy(mem[0.._.len_val], old[0.._.len_val]); std.heap.c_allocator.free(old[0.._.cap]); } }
                _.ptr = mem.ptr; _.cap = new_cap;
            }
        }
        if (*p := _.ptr) { unsafe { p[_.len_val] = move item; } _.len_val += 1; }
    }
    fn sortAndDedup(*_) {
        if (_.len_val <= 1) return;
        if (*p := _.ptr) {
            let i: usize = 1;
            while (i < _.len_val) : (i += 1) { let j = i; while (j > 0) : (j -= 1) { if (unsafe { p[j - 1].cmp(p[j]) } != .gt) break; unsafe { const tmp = p[j - 1]; p[j - 1] = p[j]; p[j] = tmp; } } }
            let w: usize = 1; let k: usize = 1;
            while (k < _.len_val) : (k += 1) { if (unsafe { p[w - 1].cmp(p[k]) } == .eq) { unsafe { p[k].~init(); } } else { if (w != k) { unsafe { p[w] = p[k]; } } w += 1; } }
            _.len_val = w;
        }
    }
    ~init() { if (_.cap > 0) { if (*p := _.ptr) { let i: usize = 0; while (i < _.len_val) : (i += 1) { unsafe { p[i].~init(); } } unsafe { std.heap.c_allocator.free(p[0.._.cap]); } } _.ptr = null; _.len_val = 0; _.cap = 0; } }
}

struct LowerWrittenPair { lower: OwnedPathBuf, written: OwnedPathBuf, ~init() { _.lower.~init(); _.written.~init(); } }

struct LowerWrittenList {
    ptr: ([*]LowerWrittenPair!)? = null, len_val: usize = 0, cap: usize = 0,
    static fn empty(): LowerWrittenList { return LowerWrittenList{ ptr: null, len_val: 0, cap: 0 }; }
    fn slice(): []const LowerWrittenPair { if (p := _.ptr) return unsafe { p[0.._.len_val] }; return []; }
    fn push(*_, move item: LowerWrittenPair) {
        if (_.len_val + 1 > _.cap) {
            const new_cap: usize = if (_.cap == 0) 16 else _.cap * 2;
            unsafe {
                let mem = std.heap.c_allocator.alloc(LowerWrittenPair, new_cap) catch @panic("OOM");
                if (_.len_val > 0) { if (old := _.ptr) { @memcpy(mem[0.._.len_val], old[0.._.len_val]); std.heap.c_allocator.free(old[0.._.cap]); } }
                _.ptr = mem.ptr; _.cap = new_cap;
            }
        }
        if (*p := _.ptr) { unsafe { p[_.len_val] = move item; } _.len_val += 1; }
    }
    fn sortAndDedup(*_) {
        if (_.len_val <= 1) return;
        if (*p := _.ptr) {
            let i: usize = 1;
            while (i < _.len_val) : (i += 1) {
                let j = i;
                while (j > 0) : (j -= 1) {
                    let ord = std.mem.order(u8, unsafe { p[j - 1].lower.slice() }, unsafe { p[j].lower.slice() });
                    if (ord == .eq) ord = std.mem.order(u8, unsafe { p[j - 1].written.slice() }, unsafe { p[j].written.slice() });
                    if (ord != .gt) break;
                    unsafe { const tmp = p[j - 1]; p[j - 1] = p[j]; p[j] = tmp; }
                }
            }
            let w: usize = 1; let k: usize = 1;
            while (k < _.len_val) : (k += 1) {
                const same = std.mem.eql(u8, unsafe { p[w - 1].lower.slice() }, unsafe { p[k].lower.slice() }) && std.mem.eql(u8, unsafe { p[w - 1].written.slice() }, unsafe { p[k].written.slice() });
                if (same) { unsafe { p[k].~init(); } } else { if (w != k) { unsafe { p[w] = p[k]; } } w += 1; }
            }
            _.len_val = w;
        }
    }
    fn partitionPoint(needle: []const u8): usize {
        let lo: usize = 0; let hi = _.len_val; const items = _.slice();
        while (lo < hi) { const mid = lo + (hi - lo) / 2; if (std.mem.order(u8, items[mid].lower.slice(), needle) == .lt) { lo = mid + 1; } else { hi = mid; } }
        return lo;
    }
    ~init() { if (_.cap > 0) { if (*p := _.ptr) { let i: usize = 0; while (i < _.len_val) : (i += 1) { unsafe { p[i].~init(); } } unsafe { std.heap.c_allocator.free(p[0.._.cap]); } } _.ptr = null; _.len_val = 0; _.cap = 0; } }
}

// ============================================================================
// Pure path & package-name helpers
// ============================================================================

fn pnIsSep(b: u8): bool { return b == '/' || b == '\\'; }
fn pnNormSep(b: u8): u8 { return if (b == '\\') '/' else b; }
pub fn compareSourcePaths(a: []const u8, b: []const u8): std.math.Order {
    const min_len = if (a.len < b.len) a.len else b.len; let i: usize = 0;
    while (i < min_len) : (i += 1) { const ca = pnNormSep(a[i]); const cb = pnNormSep(b[i]); if (ca != cb) return if (ca < cb) .lt else .gt; }
    return std.math.order(a.len, b.len);
}
fn pnToPortable(s: []const u8): OwnedPathBuf { let out = OwnedPathBuf.empty(); out.reserve(s.len); for (b of s) { out.appendByte(if (b == '\\') '/' else b); } return move out; }
fn pnToLowerAscii(s: []const u8): OwnedPathBuf { let out = OwnedPathBuf.empty(); out.reserve(s.len); for (b of s) { out.appendByte(if (b >= 'A' && b <= 'Z') b + 32 else b); } return move out; }
fn pnWithoutTrailingSep(p: []const u8): []const u8 { let end = p.len; while (end > 1 && pnIsSep(p[end - 1])) { end -= 1; } return p[0..end]; }
fn pnHasTrailingSep(p: []const u8): bool { return p.len > 0 && pnIsSep(p[p.len - 1]); }
fn pnExtension(p: []const u8): []const u8 {
    let i = p.len;
    while (i > 0) { i -= 1; if (pnIsSep(p[i])) return ""; if (p[i] == '.') return if (i == 0 || pnIsSep(p[i - 1])) "" else p[i..p.len]; }
    return "";
}
fn pnJoinParts(parts: []const []const u8): OwnedPathBuf {
    let out = OwnedPathBuf.empty();
    for (part of parts) { if (part.len == 0) continue; if (out.len_val > 0 && !pnIsSep(out.slice()[out.len_val - 1]) && !pnIsSep(part[0])) out.appendByte('/'); out.appendSlice(part); }
    return move out;
}
pub fn lastComponent(path: []const u8): []const u8 { let i = path.len; while (i > 0) { i -= 1; if (pnIsSep(path[i])) return path[i + 1..path.len]; } return path; }
pub fn parentDir(path: []const u8): ([]const u8)? { let i = path.len; while (i > 0) { i -= 1; if (pnIsSep(path[i])) return if (i > 0) path[0..i] else null; } return null; }

/// The name of the package that the file belongs to by its place below the innermost `node_modules`.
pub fn findNameOfPackage(file: []const u8): OwnedPathBuf? {
    let b0_s: usize = 0; let b0_e: usize = 0;
    let b1_s: usize = 0; let b1_e: usize = 0;
    let f_end: usize = file.len;
    while (f_end > 0) { f_end -= 1; if (pnIsSep(file[f_end])) break; }
    if (f_end == 0) return null;
    while (true) {
        let seg_s = f_end;
        while (seg_s > 0 && !pnIsSep(file[seg_s - 1])) { seg_s -= 1; }
        if (std.mem.eql(u8, file[seg_s..f_end], NODE_MODULES)) break;
        b1_s = b0_s; b1_e = b0_e;
        b0_s = seg_s; b0_e = f_end;
        if (seg_s <= 1) return null;
        f_end = seg_s - 1;
    }
    if (b0_s == b0_e) return null;
    const below0 = file[b0_s..b0_e];
    if (below0[0] == '@') {
        if (b1_s == b1_e) return null;
        let out = OwnedPathBuf.fromSlice(below0);
        out.appendByte('/');
        out.appendSlice(file[b1_s..b1_e]);
        return move out;
    }
    return OwnedPathBuf.fromSlice(below0);
}

/// What is left of `path` behind `folder`.
pub fn stripFolder(path: []const u8, folder: []const u8): ([]const u8)? {
    if (path.len < folder.len) return null;
    if (compareSourcePaths(path[0..folder.len], folder) != .eq) return null;
    return path[folder.len..path.len];
}

/// The folder and those above it for as long as both of its paths go up together.
pub fn withFoldersAbove(folder: BuildPaths): BuildPathsList {
    let out = BuildPathsList.empty();
    let cur = folder;
    while (true) {
        out.push(cur);
        if (!std.mem.eql(u8, lastComponent(cur.source_path), lastComponent(cur.public_path))) break;
        const ps = parentDir(cur.source_path);
        const pp = parentDir(cur.public_path);
        if (ps == null || pp == null) break;
        cur = BuildPaths{ source_path: ps.?, public_path: pp.? };
    }
    return move out;
}

/// The folders and those above them, but for `node_modules` folders. A folder comes after those above it.
pub fn listPlaces(folders: []const BuildPaths): BuildPathsList {
    let places = BuildPathsList.empty();
    for (folder of folders) {
        const above = withFoldersAbove(folder);
        for (place of above.slice()) {
            if (!std.mem.eql(u8, lastComponent(place.source_path), NODE_MODULES)) places.push(place);
        }
    }
    places.sortAndDedup();
    return move places;
}

pub fn isInsideNodeModules(folder: []const u8): bool {
    let start: usize = 0;
    let i: usize = 0;
    while (i <= folder.len) : (i += 1) {
        if (i == folder.len || pnIsSep(folder[i])) {
            if (std.mem.eql(u8, folder[start..i], NODE_MODULES)) return true;
            start = i + 1;
        }
    }
    return false;
}

fn pnIsAbsolute(p: []const u8): bool {
    return (p.len > 0 && pnIsSep(p[0])) || (p.len >= 2 && p[1] == ':');
}

/// `path` as a specifier relative to `folder`. Both are absolute.
pub fn toRelativeSpecifier(folder: []const u8, path: []const u8): OwnedPathBuf? {
    const a = pnToPortable(pnWithoutTrailingSep(folder));
    const b = pnToPortable(pnWithoutTrailingSep(path));
    const sa = a.slice(); const sb = b.slice();
    if (std.mem.eql(u8, sa, sb)) return OwnedPathBuf.fromSlice("./");
    let rel = OwnedPathBuf.empty();
    if (sb.len > sa.len && std.mem.startsWith(u8, sb, sa) && sb[sa.len] == '/') {
        rel.appendSlice(sb[sa.len + 1..sb.len]);
    } else {
        let common: usize = 0; let i: usize = 0;
        const min_len = if (sa.len < sb.len) sa.len else sb.len;
        while (i < min_len && sa[i] == sb[i]) : (i += 1) { if (sa[i] == '/') common = i; }
        let j = common;
        while (j < sa.len) : (j += 1) { if (sa[j] == '/') rel.appendSlice("../"); }
        const rest = if (common < sb.len && sb[common] == '/') sb[common + 1..sb.len] else sb[common..sb.len];
        rel.appendSlice(rest);
    }
    const rs = rel.slice();
    if (pnIsAbsolute(rs)) return null;
    if (std.mem.startsWith(u8, rs, "../") || std.mem.eql(u8, rs, "..")) return move rel;
    let prefixed = OwnedPathBuf.fromSlice("./");
    prefixed.appendSlice(rs);
    return move prefixed;
}

pub fn parsePackageName(specifier: []const u8): ([]const u8)? {
    if (specifier.len == 0 || specifier[0] == '.' || pnIsSep(specifier[0])) return null;
    let first_slash: usize? = null;
    let i: usize = 0;
    while (i < specifier.len) : (i += 1) { if (specifier[i] == '/') { first_slash = i; break; } }
    if (specifier[0] == '@') {
        if (first_slash == null) return null;
        let j = first_slash.? + 1;
        while (j < specifier.len) : (j += 1) { if (specifier[j] == '/') return specifier[0..j]; }
        return if (first_slash.? + 1 < specifier.len) specifier else null;
    }
    return if (s := first_slash) specifier[0..s] else specifier;
}

pub fn publicPathFromRoot(public_root: []const u8, levels_above_root: usize, relative: []const u8): OwnedPathBuf {
    * = levels_above_root;
    let out = OwnedPathBuf.fromSlice(pnWithoutTrailingSep(public_root));
    if (!(std.mem.eql(u8, relative, "./") || relative.len == 0)) {
        let rest = relative;
        if (std.mem.startsWith(u8, rest, "./")) rest = rest[2..rest.len];
        if (rest.len > 0) {
            if (!pnHasTrailingSep(out.slice())) out.appendByte('/');
            out.appendSlice(rest);
        }
    }
    return move out;
}

pub fn rewrittenFileExtensions(ext: []const u8): []const []const u8 {
    const js_exts: [2][]const u8 = [".ts", ".tsx"];
    const jsx_exts: [1][]const u8 = [".tsx"];
    const mjs_exts: [1][]const u8 = [".mts"];
    const cjs_exts: [1][]const u8 = [".cts"];
    if (std.mem.eql(u8, ext, ".js")) return js_exts[0..2];
    if (std.mem.eql(u8, ext, ".jsx")) return jsx_exts[0..1];
    if (std.mem.eql(u8, ext, ".mjs")) return mjs_exts[0..1];
    if (std.mem.eql(u8, ext, ".cjs")) return cjs_exts[0..1];
    return [];
}

/// `names` and the names that the program itself writes for `entry_points`.
pub fn addWrittenNames(move names_in: PackageNameList, written: []const BuildPaths, entry_points: []const BuildPaths): PackageNameList {
    let names = move names_in;
    for (name of written) {
        let pos: u32? = null;
        let idx: usize = 0;
        for (ep of entry_points) {
            if (compareSourcePaths(ep.source_path, name.source_path) == .eq) { pos = @as(u32, @intCast(idx)); break; }
            idx += 1;
        }
        if (pos == null) continue;
        names.push(PackageName{
            public_path: pnToPortable(name.public_path),
            required: pos,
            imported: pos,
            hides_other_paths: false,
            is_hidden_from_require: false,
            is_hidden_from_import: false,
        });
    }
    names.sortAndDedup(false);
    return move names;
}

/// The names other than its own under which the executable finds a file called `base`.
pub fn listOtherNames(base: []const u8): OwnedBytesList {
    let dot_opt: usize? = null;
    let i = base.len;
    while (i > 0) { i -= 1; if (base[i] == '.') { dot_opt = i; break; } }
    if (dot_opt == null || dot_opt.? == 0) return OwnedBytesList.empty();
    let out = OwnedBytesList.empty();
    const dot = dot_opt.?; const stem = base[0..dot]; const ext = base[dot..base.len];
    if (std.mem.eql(u8, ext, ".ts") || std.mem.eql(u8, ext, ".tsx")) {
        const suffixes: [3][]const u8 = ["", ".js", ".jsx"];
        for (suf of suffixes) { let b = OwnedPathBuf.fromSlice(stem); b.appendSlice(suf); out.push(move b); }
    } else if (std.mem.eql(u8, ext, ".mts")) {
        const suffixes: [4][]const u8 = ["", ".js", ".jsx", ".mjs"];
        for (suf of suffixes) { let b = OwnedPathBuf.fromSlice(stem); b.appendSlice(suf); out.push(move b); }
    } else if (std.mem.eql(u8, ext, ".cts")) {
        const suffixes: [2][]const u8 = ["", ".cjs"];
        for (suf of suffixes) { let b = OwnedPathBuf.fromSlice(stem); b.appendSlice(suf); out.push(move b); }
    } else {
        out.push(OwnedPathBuf.fromSlice(stem));
    }
    return move out;
}

/// `names` and `hidden`, each name once, merging hidden flags.
pub fn addHiddenNames(move names_in: PackageNameList, move hidden: PackageNameList): PackageNameList {
    let names = move names_in;
    names.extendFrom(move hidden);
    names.sortAndDedup(true);
    return move names;
}

// ============================================================================
// Decoupled Resolver Host Interface & RAII Scope Guard
// ============================================================================

pub struct DirInfoView {
    abs_path: []const u8, abs_real_path: []const u8,
    has_node_modules: bool, has_package_json_entry: bool,
    pkg_name: []const u8, pkg_has_main_fields: bool,
    pkg_has_exports: bool, pkg_written_subpaths: []const []const u8,
}
pub struct TsConfigAliasView {
    id: usize, base_url: []const u8, base_url_for_paths: []const u8,
    has_base_url_flag: bool, entries: []const TsConfigPathEntry,
}
pub const ResolvePathFn = *const fn ([]const u8, []const u8, PnImportKind) ([]const u8)?;
pub const ReadDirInfoFn = *const fn ([]const u8) DirInfoView?;
pub const ListDirNamesFn = *const fn ([]const u8) OwnedBytesList;
pub const EnclosingTsConfigFn = *const fn ([]const u8) TsConfigAliasView?;
pub const SubpathsByPatternFn = *const fn ([]const u8, []const u8) OwnedBytesList;
pub struct PackageNameHost {
    top_level_dir: []const u8, resolve_fn: ResolvePathFn?, read_dir_info_fn: ReadDirInfoFn?,
    list_dir_names_fn: ListDirNamesFn?, enclosing_tsconfig_fn: EnclosingTsConfigFn?, subpaths_by_pattern_fn: SubpathsByPatternFn?,
}
/// RAII scope guard replacing Rust's `SetForScope` for `prefer_module_field`.
pub struct MainFieldGuard {
    field_ptr: *bool!, prev_val: bool,
    static fn enter(field: *bool): MainFieldGuard {
        const ptr: *bool! = unsafe { &field.* }; const saved = unsafe { ptr.* }; unsafe { ptr.* = false; }
        return MainFieldGuard{ field_ptr: ptr, prev_val: saved };
    }
    ~init() { unsafe { _.field_ptr.* = _.prev_val; } }
}
fn pnContainsSpelling(spelling: []const u8, start_idx: usize): bool {
    let i = start_idx; while (i < SPELLINGS.len) : (i += 1) { if (std.mem.eql(u8, SPELLINGS[i], spelling)) return true; }
    return false;
}

pub struct PackageNameResolver {
    host: PackageNameHost,
    prefer_module_field: bool = true,
    outfile_of_build_buf: OwnedPathBuf? = null,

    static fn init(host: PackageNameHost): PackageNameResolver {
        return PackageNameResolver{ host: host, prefer_module_field: true, outfile_of_build_buf: null };
    }

    /// What an earlier build left at `path`, where this build writes its executable, is no file of the program.
    fn passOverOutfile(*_, path: []const u8) {
        if (_.outfile_of_build_buf != null) { _.outfile_of_build_buf.?.~init(); }
        _.outfile_of_build_buf = OwnedPathBuf.fromSlice(path);
    }

    fn outfileOfBuild(): ([]const u8)? {
        if (_.outfile_of_build_buf == null) return null;
        return _.outfile_of_build_buf.?.slice();
    }

    fn resolvePrimary(folder: []const u8, specifier: []const u8, kind: PnImportKind): ([]const u8)? {
        if (_.host.resolve_fn == null) return null;
        const f = _.host.resolve_fn.?;
        return f(folder, specifier, kind);
    }

    fn readDirInfo(folder: []const u8): DirInfoView? {
        if (_.host.read_dir_info_fn == null) return null;
        const f = _.host.read_dir_info_fn.?;
        return f(folder);
    }

    fn listNamesIn(folder: []const u8): OwnedBytesList {
        if (_.host.list_dir_names_fn == null) return OwnedBytesList.empty();
        const f = _.host.list_dir_names_fn.?;
        let names = f(folder);
        names.sortAndDedup();
        return move names;
    }

    fn findFolderOfPackage(place: []const u8, package: []const u8): OwnedPathBuf? {
        const parts: [3][]const u8 = [place, NODE_MODULES, package];
        const folder = pnJoinParts(parts[0..3]);
        const dir_opt = _.readDirInfo(folder.slice());
        if (dir_opt == null) return null;
        const directory = dir_opt.?;
        const real_path = if (directory.abs_real_path.len == 0) directory.abs_path else directory.abs_real_path;
        return OwnedPathBuf.fromSlice(pnWithoutTrailingSep(real_path));
    }

    fn findEntryPointNamed(folder: []const u8, specifier: []const u8, kind: PnImportKind, entry_points: []const BuildPaths): u32? {
        const path_opt = _.resolvePrimary(folder, specifier, kind);
        if (path_opt == null) return null;
        const path = path_opt.?;
        let idx: usize = 0;
        for (ep of entry_points) {
            if (compareSourcePaths(ep.source_path, path) == .eq) return @as(u32, @intCast(idx));
            idx += 1;
        }
        return null;
    }

    fn addFurtherEntry(
        names: *FurtherPackageNameList,
        public_paths: BuildPathsList,
        folder: []const u8,
        public_root: []const u8,
        name: []const u8,
        specifier: []const u8,
        hides_other_paths: bool,
    ) {
        let required: OwnedPathBuf? = null;
        if (rp := _.resolvePrimary(folder, specifier, .Require)) {
            if (pos := public_paths.binarySearchSourcePath(rp)) {
                required = OwnedPathBuf.fromSlice(public_paths.slice()[pos].public_path);
            }
        }
        let imported: OwnedPathBuf? = null;
        if (ip := _.resolvePrimary(folder, specifier, .Dynamic)) {
            if (pos := public_paths.binarySearchSourcePath(ip)) {
                imported = OwnedPathBuf.fromSlice(public_paths.slice()[pos].public_path);
            }
        }
        if (required != null || imported != null || hides_other_paths) {
            let full = OwnedPathBuf.fromSlice(public_root);
            full.appendSlice("/node_modules/");
            full.appendSlice(name);
            names.push(FurtherPackageName{
                path: move full,
                required: move required,
                imported: move imported,
                hides_other_paths: hides_other_paths,
            });
        }
    }

    /// What code from disk finds by the name of a package of the program, and by the name of the program itself.
    fn findFurtherPackageNames(*_, files: []const BuildPaths, root: BuildPaths): FurtherPackageNameList {
        let public_paths = BuildPathsList.empty();
        for (file of files) { public_paths.push(file); }
        public_paths.sortBySourcePath();
        let packages = OwnedBytesList.empty();
        for (file of files) { if (pkg := findNameOfPackage(file.source_path)) packages.push(move pkg); }
        packages.sortAndDedup();
        const folder = pnWithoutTrailingSep(root.source_path);
        const public_root = pnWithoutTrailingSep(root.public_path);
        const _guard = MainFieldGuard.enter(*_.prefer_module_field);
        * = _guard;
        let names = FurtherPackageNameList.empty();
        for (pkg of packages.slice()) {
            const p3: [3][]const u8 = [folder, NODE_MODULES, pkg.slice()];
            const dir_buf = pnJoinParts(p3[0..3]);
            const dir_opt = _.readDirInfo(dir_buf.slice());
            const has_exports = dir_opt != null && dir_opt.?.pkg_has_exports;
            _.addFurtherEntry(*names, public_paths, folder, public_root, pkg.slice(), pkg.slice(), has_exports);
            if (dir_opt != null && dir_opt.?.pkg_has_exports) {
                for (sub of dir_opt.?.pkg_written_subpaths) {
                    let sub_name = OwnedPathBuf.fromSlice(pkg.slice());
                    sub_name.appendSlice(sub);
                    _.addFurtherEntry(*names, public_paths, folder, public_root, sub_name.slice(), sub_name.slice(), false);
                }
            }
        }
        // `import "my-app"`, from a plug-in that lies outside the program's package.
        let own_folder: ([]const u8)? = folder;
        while (place := own_folder) {
            if (dir := _.readDirInfo(place)) {
                if (dir.pkg_name.len > 0) {
                    if (dir.pkg_has_exports) {
                        _.addFurtherEntry(*names, public_paths, folder, public_root, dir.pkg_name, dir.pkg_name, true);
                        for (sub of dir.pkg_written_subpaths) {
                            let sub_name = OwnedPathBuf.fromSlice(dir.pkg_name);
                            sub_name.appendSlice(sub);
                            _.addFurtherEntry(*names, public_paths, folder, public_root, sub_name.slice(), sub_name.slice(), false);
                        }
                    } else {
                        let main_spec = OwnedPathBuf.fromSlice(place);
                        main_spec.appendSlice("/.");
                        _.addFurtherEntry(*names, public_paths, folder, public_root, dir.pkg_name, main_spec.slice(), false);
                    }
                    break;
                }
            }
            own_folder = parentDir(place);
        }
        names.sortAndDedup();
        return move names;
    }

    /// The folders of the program whose package.json names their main file.
    fn findMainFilesOfFolders(*_, files: []const BuildPaths): FurtherPackageNameList {
        let folders = BuildPathsList.empty();
        for (file of files) {
            const ps = parentDir(file.source_path);
            const pp = parentDir(file.public_path);
            if (ps == null || pp == null) continue;
            const above = withFoldersAbove(BuildPaths{ source_path: ps.?, public_path: pp.? });
            for (f of above.slice()) { if (!isInsideNodeModules(f.source_path)) folders.push(f); }
        }
        folders.sortAndDedup();
        const _guard = MainFieldGuard.enter(*_.prefer_module_field);
        * = _guard;
        let names = FurtherPackageNameList.empty();
        for (folder of folders.slice()) {
            const dir_opt = _.readDirInfo(folder.source_path);
            if (dir_opt == null || !dir_opt.?.pkg_has_main_fields) continue;
            let req: OwnedPathBuf? = null;
            if (r := _.findEntryPointNamed(folder.source_path, "./", .Require, files)) {
                req = OwnedPathBuf.fromSlice(files[r].public_path);
            }
            let imp: OwnedPathBuf? = null;
            if (im := _.findEntryPointNamed(folder.source_path, "./", .Dynamic, files)) {
                imp = OwnedPathBuf.fromSlice(files[im].public_path);
            }
            if (req != null || imp != null) {
                let path = pnToPortable(folder.public_path);
                path.appendByte('/');
                names.push(FurtherPackageName{ path: move path, required: move req, imported: move imp, hides_other_paths: false });
            }
        }
        return move names;
    }

    /// Marks each place whose copy of a compiled package differs from the next place further up.
    fn findNearerPackages(*_, folders: []const BuildPaths): PackageNameList {
        let compiled = LowerWrittenList.empty();
        for (it of folders) {
            let probe = OwnedPathBuf.fromSlice(it.source_path);
            probe.appendSlice("/.");
            if (name := findNameOfPackage(probe.slice())) {
                let lower = pnToLowerAscii(name.slice());
                compiled.push(LowerWrittenPair{ lower: move lower, written: move name });
            }
        }
        compiled.sortAndDedup();
        const _guard = MainFieldGuard.enter(*_.prefer_module_field);
        * = _guard;
        const all_places = listPlaces(folders);
        let places = BuildPathsList.empty();
        for (place of all_places.slice()) {
            if (dir := _.readDirInfo(place.source_path)) { if (dir.has_node_modules) places.push(place); }
        }
        let names = PackageNameList.empty();
        for (place of places.slice()) {
            const above_all = withFoldersAbove(place);
            let above = BuildPathsList.empty();
            let ai: usize = 1;
            while (ai < above_all.len()) : (ai += 1) {
                const cand = above_all.slice()[ai];
                if (places.binarySearchExactSource(cand.source_path) != null) above.push(cand);
            }
            if (above.len() == 0) continue;
            const nm_parts: [2][]const u8 = [place.source_path, NODE_MODULES];
            const node_modules = pnJoinParts(nm_parts[0..2]);
            let installed = _.listNamesIn(node_modules.slice());
            const snapshot = installed.cloneAll();
            for (scope of snapshot.slice()) {
                const ss = scope.slice();
                if (ss.len == 0 || ss[0] != '@') continue;
                let start_of_names = OwnedPathBuf.fromSlice(ss);
                start_of_names.appendByte('/');
                const start_idx = compiled.partitionPoint(start_of_names.slice());
                let scopes_written = OwnedBytesList.empty();
                let ci = start_idx;
                const comp_slice = compiled.slice();
                while (ci < comp_slice.len && std.mem.startsWith(u8, comp_slice[ci].lower.slice(), start_of_names.slice())) : (ci += 1) {
                    const ws = comp_slice[ci].written.slice();
                    if (ws.len >= ss.len) scopes_written.push(OwnedPathBuf.fromSlice(ws[0..ss.len]));
                }
                scopes_written.sortAndDedup();
                for (w of scopes_written.slice()) {
                    const sc_parts: [2][]const u8 = [node_modules.slice(), w.slice()];
                    const sc_dir = pnJoinParts(sc_parts[0..2]);
                    const inside = _.listNamesIn(sc_dir.slice());
                    for (entry of inside.slice()) {
                        let combined = OwnedPathBuf.fromSlice(start_of_names.slice());
                        combined.appendSlice(entry.slice());
                        installed.push(move combined);
                    }
                }
            }
            for (listed of installed.slice()) {
                const start_idx = compiled.partitionPoint(listed.slice());
                const comp_slice = compiled.slice();
                let ci = start_idx;
                while (ci < comp_slice.len && std.mem.eql(u8, comp_slice[ci].lower.slice(), listed.slice())) : (ci += 1) {
                    const pkg = comp_slice[ci].written.slice();
                    const nearer_opt = _.findFolderOfPackage(place.source_path, pkg);
                    if (nearer_opt == null) continue;
                    let further_opt: OwnedPathBuf? = null;
                    for (ab of above.slice()) {
                        if (found := _.findFolderOfPackage(ab.source_path, pkg)) { further_opt = move found; break; }
                    }
                    if (further_opt == null) continue;
                    if (std.mem.eql(u8, nearer_opt.?.slice(), further_opt.?.slice())) continue;
                    const further_s = further_opt.?.slice();
                    let hidden_req = false;
                    if (rp := _.resolvePrimary(place.source_path, pkg, .Require)) { hidden_req = stripFolder(rp, further_s) == null; }
                    let hidden_imp = false;
                    if (ip := _.resolvePrimary(place.source_path, pkg, .Dynamic)) { hidden_imp = stripFolder(ip, further_s) == null; }
                    let raw_pub = OwnedPathBuf.fromSlice(place.public_path);
                    raw_pub.appendSlice("/node_modules/");
                    raw_pub.appendSlice(pkg);
                    raw_pub.appendSlice(ENDS_SEARCH);
                    names.push(PackageName{
                        public_path: pnToPortable(raw_pub.slice()),
                        required: null,
                        imported: null,
                        hides_other_paths: false,
                        is_hidden_from_require: hidden_req,
                        is_hidden_from_import: hidden_imp,
                    });
                }
            }
        }
        return move names;
    }

    /// Marks names under which the executable finds a compiled file while `bun run` finds another file on disk.
    fn findNamesThatLeadOutside(*_, files: []const BuildPaths, entry_points: []const BuildPaths): PackageNameList {
        let compiled = BuildPathsList.empty();
        for (file of files) { compiled.push(file); }
        compiled.sortBySourcePath();
        let stems = BuildPathsList.empty();
        for (ep of entry_points) {
            const ext_len = pnExtension(ep.source_path).len;
            stems.push(BuildPaths{ source_path: ep.source_path[0..ep.source_path.len - ext_len], public_path: ep.public_path });
        }
        stems.sortBySourcePath();
        let asked = AskedList.empty();
        for (file of files) {
            const ps = parentDir(file.source_path);
            const pp = parentDir(file.public_path);
            if (ps == null || pp == null) continue;
            const folder = BuildPaths{ source_path: ps.?, public_path: pp.? };
            if (aps := parentDir(folder.source_path)) {
                if (app := parentDir(folder.public_path)) {
                    asked.push(AskedEntry{
                        folder: BuildPaths{ source_path: aps, public_path: app },
                        name: OwnedPathBuf.fromSlice(lastComponent(folder.source_path)),
                        kind: .Folder,
                    });
                }
            }
            const others = listOtherNames(lastComponent(file.source_path));
            for (other of others.slice()) {
                asked.push(AskedEntry{ folder: folder, name: OwnedPathBuf.fromSlice(other.slice()), kind: .File });
            }
        }
        asked.sortAndDedup();
        const _guard = MainFieldGuard.enter(*_.prefer_module_field);
        * = _guard;
        let names = PackageNameList.empty();
        let listed_folder: []const u8 = "";
        let listed_names = OwnedBytesList.empty();
        for (entry of asked.slice()) {
            const folder = entry.folder;
            const name_s = entry.name.slice();
            const is_folder = entry.kind == .Folder;
            if (!std.mem.eql(u8, listed_folder, folder.source_path)) {
                listed_folder = folder.source_path;
                listed_names.~init();
                listed_names = _.listNamesIn(folder.source_path);
            }
            let names_main_file = false;
            if (is_folder) {
                const sub_parts: [2][]const u8 = [folder.source_path, name_s];
                const sub_dir = pnJoinParts(sub_parts[0..2]);
                if (d := _.readDirInfo(sub_dir.slice())) { names_main_file = d.has_package_json_entry; }
            }
            const lower = pnToLowerAscii(name_s);
            const start_idx = listed_names.partitionPoint(lower.slice());
            const items = listed_names.slice();
            let is_stem_of_ep = false;
            if (!is_folder) {
                let asked_path = OwnedPathBuf.fromSlice(folder.source_path);
                asked_path.appendByte('/');
                asked_path.appendSlice(name_s);
                is_stem_of_ep = stems.binarySearchSourcePath(asked_path.slice()) != null;
            }
            let lies_beside = false;
            let li = start_idx;
            const spell_start: usize = if (is_folder) 1 else 0;
            while (li < items.len && std.mem.startsWith(u8, items[li].slice(), lower.slice())) : (li += 1) {
                const spelling = items[li].slice()[lower.slice().len..items[li].slice().len];
                if (!pnContainsSpelling(spelling, spell_start)) continue;
                let probe = OwnedPathBuf.fromSlice(folder.source_path);
                probe.appendByte('/'); probe.appendSlice(name_s); probe.appendSlice(spelling);
                if (compiled.binarySearchSourcePath(probe.slice()) != null) continue;
                lies_beside = true;
                if (is_stem_of_ep && spelling.len > 0) {
                    let pub_buf = OwnedPathBuf.fromSlice(folder.public_path);
                    pub_buf.appendByte('/'); pub_buf.appendSlice(name_s); pub_buf.appendSlice(spelling); pub_buf.appendSlice(LEADS_OUTSIDE);
                    names.push(PackageName{
                        public_path: pnToPortable(pub_buf.slice()),
                        required: null, imported: null, hides_other_paths: false,
                        is_hidden_from_require: true, is_hidden_from_import: true,
                    });
                }
            }
            let is_written_for_ts = false;
            if (is_folder) {
                const ext = pnExtension(name_s);
                const stem_len = name_s.len - ext.len;
                for (rewritten of rewrittenFileExtensions(ext)) {
                    let ts_file = OwnedPathBuf.fromSlice(name_s[0..stem_len]);
                    ts_file.appendSlice(rewritten);
                    const ts_lower = pnToLowerAscii(ts_file.slice());
                    if (listed_names.binarySearch(ts_lower.slice())) {
                        let probe = OwnedPathBuf.fromSlice(folder.source_path);
                        probe.appendByte('/'); probe.appendSlice(ts_file.slice());
                        if (compiled.binarySearchSourcePath(probe.slice()) == null) { is_written_for_ts = true; break; }
                    }
                }
            }
            if (!lies_beside && !names_main_file && !is_written_for_ts) continue;
            const form_count: usize = if (names_main_file || is_written_for_ts) 2 else 1;
            const ends: [2][]const u8 = ["", "/"];
            const marks: [2][]const u8 = [LEADS_OUTSIDE, LEADS_OUTSIDE_AS_FOLDER];
            let fi: usize = 0;
            while (fi < form_count) : (fi += 1) {
                let spec = OwnedPathBuf.fromSlice("./");
                spec.appendSlice(name_s);
                spec.appendSlice(ends[fi]);
                let for_req = false;
                if (rp := _.resolvePrimary(folder.source_path, spec.slice(), .Require)) { for_req = compiled.binarySearchSourcePath(rp) == null; }
                let for_imp = false;
                if (ip := _.resolvePrimary(folder.source_path, spec.slice(), .Dynamic)) { for_imp = compiled.binarySearchSourcePath(ip) == null; }
                if (for_req || for_imp) {
                    let pub_buf = OwnedPathBuf.fromSlice(folder.public_path);
                    pub_buf.appendByte('/'); pub_buf.appendSlice(name_s); pub_buf.appendSlice(marks[fi]);
                    names.push(PackageName{
                        public_path: pnToPortable(pub_buf.slice()),
                        required: null, imported: null, hides_other_paths: false,
                        is_hidden_from_require: for_req, is_hidden_from_import: for_imp,
                    });
                }
            }
        }
        return move names;
    }

    fn pushPathAlias(
        aliases: *PathAliasList,
        place_source: []const u8,
        folder_pub: []const u8,
        base_url: []const u8,
        key: []const u8,
        target: []const u8,
        kind: AliasKind,
    ) {
        const parts: [3][]const u8 = [_.host.top_level_dir, base_url, target];
        const resolved = pnJoinParts(parts[0..3]);
        const names_folder = pnHasTrailingSep(resolved.slice());
        const rel_opt = toRelativeSpecifier(place_source, resolved.slice());
        if (rel_opt == null) return;
        let rel = OwnedPathBuf.fromSlice(rel_opt.?.slice());
        if (names_folder && !std.mem.endsWith(u8, rel.slice(), "/")) rel.appendByte('/');
        aliases.push(PathAlias{
            folder: OwnedPathBuf.fromSlice(folder_pub),
            key: OwnedPathBuf.fromSlice(key),
            target: move rel,
            kind: kind,
        });
    }

    /// "paths" and "baseUrl" of each tsconfig.json that applies in one of `folders`.
    fn findPathAliases(folders: []const BuildPaths): PathAliasList {
        let aliases = PathAliasList.empty();
        if (_.host.enclosing_tsconfig_fn == null) return PathAliasList.empty();
        const get_tc = _.host.enclosing_tsconfig_fn.?;
        const all_places = listPlaces(folders);
        let configured_places = BuildPathsList.empty();
        for (place of all_places.slice()) {
            if (isInsideNodeModules(place.source_path)) continue;
            if (get_tc(place.source_path) != null) configured_places.push(place);
        }
        for (place of configured_places.slice()) {
            const tc_opt = get_tc(place.source_path);
            if (tc_opt == null) continue;
            const tsconfig = tc_opt.?;
            let is_below_same = false;
            if (above := parentDir(place.source_path)) {
                if (configured_places.binarySearchExactSource(above) != null) {
                    if (above_tc := get_tc(above)) { is_below_same = above_tc.id == tsconfig.id; }
                }
            }
            if (is_below_same) continue;
            const folder = pnToPortable(place.public_path);
            const count_before = aliases.len();
            const base_url = if (tsconfig.has_base_url_flag) tsconfig.base_url else tsconfig.base_url_for_paths;
            for (entry of tsconfig.entries) {
                for (target of entry.targets) {
                    const is_dts = std.mem.endsWith(u8, target, ".d.ts") || std.mem.endsWith(u8, target, ".d.mts") || std.mem.endsWith(u8, target, ".d.cts");
                    if (!is_dts) _.pushPathAlias(*aliases, place.source_path, folder.slice(), base_url, entry.key, target, .Paths);
                }
            }
            if (tsconfig.has_base_url_flag) {
                _.pushPathAlias(*aliases, place.source_path, folder.slice(), base_url, "*", "*", .BaseUrl);
            }
            let hides_aliases = false;
            if (aliases.len() == count_before) {
                for (existing of aliases.slice()) {
                    if (std.mem.startsWith(u8, folder.slice(), existing.folder.slice())) { hides_aliases = true; break; }
                }
            }
            if (hides_aliases) {
                aliases.push(PathAlias{
                    folder: OwnedPathBuf.fromSlice(folder.slice()),
                    key: OwnedPathBuf.empty(),
                    target: OwnedPathBuf.empty(),
                    kind: .Paths,
                });
            }
        }
        return move aliases;
    }

    /// The names that lead to one of `entry_points` from one of `folders`, plus main files of folders above entry points.
    fn findPackageNames(*_, entry_points: []const BuildPaths, folders: []const BuildPaths): PackageNameList {
        let packages = OwnedBytesList.empty();
        for (file of entry_points) { if (pkg := findNameOfPackage(file.source_path)) packages.push(move pkg); }
        packages.sortAndDedup();
        const places = listPlaces(folders);
        const _guard = MainFieldGuard.enter(*_.prefer_module_field);
        * = _guard;
        let names = PackageNameList.empty();
        let ep_folders = BuildPathsList.empty();
        for (file of entry_points) {
            const ps = parentDir(file.source_path);
            const pp = parentDir(file.public_path);
            if (ps == null || pp == null) continue;
            const above = withFoldersAbove(BuildPaths{ source_path: ps.?, public_path: pp.? });
            for (a of above.slice()) { ep_folders.push(a); }
        }
        ep_folders.sortAndDedup();
        for (place of ep_folders.slice()) {
            const dir_opt = _.readDirInfo(place.source_path);
            if (dir_opt == null || !dir_opt.?.pkg_has_main_fields) continue;
            let pub_buf = OwnedPathBuf.fromSlice(place.public_path);
            pub_buf.appendByte('/');
            names.push(PackageName{
                public_path: pnToPortable(pub_buf.slice()),
                required: _.findEntryPointNamed(place.source_path, "./", .Require, entry_points),
                imported: _.findEntryPointNamed(place.source_path, "./", .Dynamic, entry_points),
                hides_other_paths: false,
                is_hidden_from_require: false,
                is_hidden_from_import: false,
            });
        }
        for (place of places.slice()) {
            for (pkg of packages.slice()) {
                const pkg_s = pkg.slice();
                const d_parts: [3][]const u8 = [place.source_path, NODE_MODULES, pkg_s];
                const dir_path = pnJoinParts(d_parts[0..3]);
                const dir_opt = _.readDirInfo(dir_path.slice());
                if (dir_opt == null) continue;
                const directory = dir_opt.?;
                const real_dir = pnWithoutTrailingSep(if (directory.abs_real_path.len == 0) directory.abs_path else directory.abs_real_path);
                let subpaths = OwnedBytesList.empty();
                subpaths.push(OwnedPathBuf.empty());
                if (directory.pkg_has_exports) {
                    for (ws of directory.pkg_written_subpaths) { subpaths.push(OwnedPathBuf.fromSlice(ws)); }
                    for (ep of entry_points) {
                        if (stripped := stripFolder(ep.source_path, real_dir)) {
                            if (stripped.len > 0 && pnIsSep(stripped[0])) {
                                const port = pnToPortable(stripped);
                                if (pat_fn := _.host.subpaths_by_pattern_fn) {
                                    const matched = pat_fn(dir_path.slice(), port.slice());
                                    for (m of matched.slice()) { subpaths.push(OwnedPathBuf.fromSlice(m.slice())); }
                                }
                                subpaths.push(OwnedPathBuf.fromSlice(port.slice()));
                            }
                        }
                    }
                    subpaths.sortAndDedup();
                }
                for (sub of subpaths.slice()) {
                    let spec = OwnedPathBuf.fromSlice(pkg_s);
                    spec.appendSlice(sub.slice());
                    const req = _.findEntryPointNamed(place.source_path, spec.slice(), .Require, entry_points);
                    const imp = _.findEntryPointNamed(place.source_path, spec.slice(), .Dynamic, entry_points);
                    const hides = sub.slice().len == 0 && directory.pkg_has_exports;
                    if (req != null || imp != null || hides) {
                        let pub_buf = OwnedPathBuf.fromSlice(place.public_path);
                        pub_buf.appendSlice("/node_modules/");
                        pub_buf.appendSlice(spec.slice());
                        names.push(PackageName{
                            public_path: pnToPortable(pub_buf.slice()),
                            required: req,
                            imported: imp,
                            hides_other_paths: hides,
                            is_hidden_from_require: false,
                            is_hidden_from_import: false,
                        });
                    }
                }
            }
        }
        names.sortAndDedup(false);
        return move names;
    }

    /// `refused`, each under the public path that it would have as a file below the `node_modules` holding its package.
    fn findHiddenNames(refused: []const RefusedName, root: BuildPaths, levels_above_root: usize): PackageNameList {
        const root_dir = pnWithoutTrailingSep(root.source_path);
        let names = PackageNameList.empty();
        for (name of refused) {
            const pkg_opt = parsePackageName(name.specifier.slice());
            if (pkg_opt == null) continue;
            const pkg = pkg_opt.?;
            let cur_opt: ([]const u8)? = pnWithoutTrailingSep(name.directory.slice());
            let found_place: ([]const u8)? = null;
            while (cur := cur_opt) {
                if (!std.mem.eql(u8, lastComponent(cur), NODE_MODULES)) {
                    const inst_parts: [3][]const u8 = [cur, NODE_MODULES, pkg];
                    const inst = pnJoinParts(inst_parts[0..3]);
                    if (_.readDirInfo(inst.slice()) != null) { found_place = cur; break; }
                }
                cur_opt = parentDir(cur);
            }
            if (found_place == null) continue;
            const rel_opt = toRelativeSpecifier(root_dir, found_place.?);
            if (rel_opt == null) continue;
            const pub_place = publicPathFromRoot(root.public_path, levels_above_root, rel_opt.?.slice());
            let pub_buf = OwnedPathBuf.fromSlice(pub_place.slice());
            pub_buf.appendSlice("/node_modules/");
            pub_buf.appendSlice(name.specifier.slice());
            names.push(PackageName{
                public_path: pnToPortable(pub_buf.slice()),
                required: null,
                imported: null,
                hides_other_paths: false,
                is_hidden_from_require: name.load_kind == .Require,
                is_hidden_from_import: name.load_kind == .Import,
            });
        }
        return move names;
    }

    ~init() {
        if (_.outfile_of_build_buf != null) {
            _.outfile_of_build_buf.?.~init();
            _.outfile_of_build_buf = null;
        }
    }
}
