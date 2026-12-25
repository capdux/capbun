// Source: bun-v1.5.0 src/resolver/compiled_program.rs | Eco: decouple

import builtin from "builtin";
import { OwnedPathBuf } from "./browser_map.cp";

const SHARED_LIBRARY_EXTENSIONS: [3][]const u8 = [".dylib", ".dll", ".so"];
const VERSIONED_SHARED_LIBRARY_EXTENSION: []const u8 = ".so.";

/// The files that lay above the root directory of the build have a mount of their own beside the root,
/// `/$bunfs/_.._`. It stands for a folder above them all, and each folder on the way down from there
/// to the root directory is spelled `_.._` too.
const PARENT_OF_ROOT: []const u8 = "_.._";

/// Behind the public path of the folder of a package: the disk of the build held that folder,
/// so `bun run` finds no copy of the package further up.
pub const ENDS_SEARCH: []const u8 = "//";

/// Behind a public path without its extension, or that of a folder: on the disk of the build
/// `bun run` finds a file under it that was not compiled.
pub const LEADS_OUTSIDE: []const u8 = "//.";

/// The same for the name written as that of a folder, `./tool/`.
pub const LEADS_OUTSIDE_AS_FOLDER: []const u8 = "///.";

const FILE_FOR_FILE_SYSTEM_RECORD: usize = @as(usize, 4) * @sizeOf(u32) + @sizeOf(i64);
const MAX_PATH_BYTES: usize = 4096;
const PATH_SEP: u8 = if (builtin.os.tag == .windows) '\\' else '/';

pub struct ImageFile { descriptor: isize, offset: i64 }
pub struct CompiledEntryPoint { file_index: u32, module_id: u32, source_path: []const u8, module_path: []const u8 }
pub struct CompiledPackageName {
    path: []const u8, required: u32?, imported: u32?,
    hides_other_paths: bool, is_hidden_from_require: bool, is_hidden_from_import: bool,
}
pub struct CompiledFurtherPackageName { path: []const u8, required: ([]const u8)?, imported: ([]const u8)?, hides_other_paths: bool }
pub enum AliasKind: u8 { Paths, BaseUrl }
pub struct CompiledPathAlias { folder: []const u8, key: []const u8, target: []const u8, kind: AliasKind }
pub enum ProgramFileStart: u8 { ByFlag = 0, ByLauncher = 1 }
pub struct FileInPlaceOfExecutable {
    path: OwnedPathBuf, start: ProgramFileStart,
    ~init() { _.path.~init(); }
}
pub let file_in_place_of_executable: FileInPlaceOfExecutable? = null;
pub fn setFileInPlaceOfExecutable(move info: FileInPlaceOfExecutable): bool {
    if (file_in_place_of_executable != null) return false;
    file_in_place_of_executable = move info;
    return true;
}
pub enum LoadKind: u8 { Import, Require }
pub struct HowNamed { names_directory: bool, load_kind: LoadKind }
pub union(enum) PackageLookup {
    Found: []const u8, Hidden, Unknown,
    fn eql(other: PackageLookup): bool {
        switch (_) {
            .Found a => { switch (other) { .Found b => return std.mem.eql(u8, a, b), .Hidden => return false, .Unknown => return false } },
            .Hidden => { switch (other) { .Hidden => return true, else => return false } },
            .Unknown => { switch (other) { .Unknown => return true, else => return false } },
        }
    }
}
pub enum CpImportKind: u8 { Require, Stmt }
pub enum WrittenIn: u8 { Code, Config }
pub struct RefusedData { is_syntax_error: bool, message: []const u8, line: i32, column: i32, offset: u32, length: u32 }
pub struct ReadRefusedResult { path: []const u8, refused: RefusedData, rest: []const u8 }
pub enum PathKind: u8 { File, Folder }
pub struct PathForFileSystemAlone {
    path_below_root: OwnedPathBuf, modified_at: i64, kind: PathKind, is_asset: bool,
    fn cmp(other: PathForFileSystemAlone): std.math.Order {
        const p = std.mem.order(u8, _.path_below_root.slice(), other.path_below_root.slice());
        if (p != .eq) return p;
        if (_.modified_at < other.modified_at) return .lt;
        if (_.modified_at > other.modified_at) return .gt;
        const ka: u8 = @intFromEnum(_.kind); const kb: u8 = @intFromEnum(other.kind);
        if (ka < kb) return .lt;
        if (ka > kb) return .gt;
        const aa: u8 = if (_.is_asset) 1 else 0; const ab: u8 = if (other.is_asset) 1 else 0;
        return if (aa < ab) .lt else if (aa > ab) .gt else .eq;
    }
    ~init() { _.path_below_root.~init(); }
}
pub struct FoundForFileSystemAlone { number: u32, modified_at: i64, kind: PathKind, is_asset: bool }
pub struct FsRecordEntry { listed: []const u8, found: FoundForFileSystemAlone }
pub struct SplitPair { before: []const u8, after: []const u8 }
pub const ModuleLookupFn = *const fn ([]const u8) ([]const u8)?;
pub const TestOfPathStartFn = *const fn ([]const u8) bool;
pub const TestOfNamesLeftOutsideFn = *const fn ([]const u8, []const u8) bool;
pub const ModuleListingCallbackFn = *const fn ([]const u8, *!?) bool;
pub const ModuleListingFn = *const fn ([]const u8, ModuleListingCallbackFn, *!?) usize;
pub const RewriteExtFn = *const fn ([]const u8, []const u8) []const []const u8;
pub const PackageNameReaderFn = *const fn ([]const u8, usize) OwnedPackageNameList;
pub const FurtherPackageNameReaderFn = *const fn ([]const u8, usize) OwnedFurtherPackageNameList;
pub struct ExtensionSearch { extensions: []const []const u8, extra_extensions: []const []const u8, rewritten_extensions: RewriteExtFn }

// ============================================================================
// RAII Memory-Safe Containers (isolating heap allocation inside `unsafe {}`)
// ============================================================================

pub struct OwnedEntryPointList {
    ptr: ([*]CompiledEntryPoint!)? = null, len_val: usize = 0, cap: usize = 0,
    static fn empty(): OwnedEntryPointList { return OwnedEntryPointList{ ptr: null, len_val: 0, cap: 0 }; }
    static fn fromSlice(items: []const CompiledEntryPoint): OwnedEntryPointList { let out = OwnedEntryPointList.empty(); out.reserve(items.len); for (item of items) { out.push(item); } return move out; }
    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }
    fn slice(): []const CompiledEntryPoint { if (p := _.ptr) return unsafe { p[0.._.len_val] }; return []; }
    fn reserve(*_, extra: usize) {
        const needed = _.len_val + extra; if (needed <= _.cap) return;
        let new_cap: usize = if (_.cap == 0) 8 else _.cap * 2; while (new_cap < needed) { new_cap *= 2; }
        unsafe {
            let mem = std.heap.c_allocator.alloc(CompiledEntryPoint, new_cap) catch @panic("OOM");
            if (_.len_val > 0) { if (old := _.ptr) { @memcpy(mem[0.._.len_val], old[0.._.len_val]); std.heap.c_allocator.free(old[0.._.cap]); } }
            _.ptr = mem.ptr; _.cap = new_cap;
        }
    }
    fn push(*_, item: CompiledEntryPoint) { _.reserve(1); if (*p := _.ptr) { unsafe { p[_.len_val] = item; } _.len_val += 1; } }
    ~init() { if (_.cap > 0) { if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap]); } } _.ptr = null; _.len_val = 0; _.cap = 0; } }
}

pub struct OwnedU32List {
    ptr: ([*]u32!)? = null, len_val: usize = 0, cap: usize = 0,
    static fn empty(): OwnedU32List { return OwnedU32List{ ptr: null, len_val: 0, cap: 0 }; }
    static fn fromSlice(items: []const u32): OwnedU32List { let out = OwnedU32List.empty(); out.reserve(items.len); for (item of items) { out.push(item); } return move out; }
    fn len(): usize { return _.len_val; }
    fn slice(): []const u32 { if (p := _.ptr) return unsafe { p[0.._.len_val] }; return []; }
    fn reserve(*_, extra: usize) {
        const needed = _.len_val + extra; if (needed <= _.cap) return;
        let new_cap: usize = if (_.cap == 0) 8 else _.cap * 2; while (new_cap < needed) { new_cap *= 2; }
        unsafe {
            let mem = std.heap.c_allocator.alloc(u32, new_cap) catch @panic("OOM");
            if (_.len_val > 0) { if (old := _.ptr) { @memcpy(mem[0.._.len_val], old[0.._.len_val]); std.heap.c_allocator.free(old[0.._.cap]); } }
            _.ptr = mem.ptr; _.cap = new_cap;
        }
    }
    fn push(*_, item: u32) { _.reserve(1); if (*p := _.ptr) { unsafe { p[_.len_val] = item; } _.len_val += 1; } }
    ~init() { if (_.cap > 0) { if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap]); } } _.ptr = null; _.len_val = 0; _.cap = 0; } }
}

pub struct OwnedUsizeList {
    ptr: ([*]usize!)? = null, len_val: usize = 0, cap: usize = 0,
    static fn empty(): OwnedUsizeList { return OwnedUsizeList{ ptr: null, len_val: 0, cap: 0 }; }
    fn len(): usize { return _.len_val; }
    fn slice(): []const usize { if (p := _.ptr) return unsafe { p[0.._.len_val] }; return []; }
    fn reserve(*_, extra: usize) {
        const needed = _.len_val + extra; if (needed <= _.cap) return;
        let new_cap: usize = if (_.cap == 0) 8 else _.cap * 2; while (new_cap < needed) { new_cap *= 2; }
        unsafe {
            let mem = std.heap.c_allocator.alloc(usize, new_cap) catch @panic("OOM");
            if (_.len_val > 0) { if (old := _.ptr) { @memcpy(mem[0.._.len_val], old[0.._.len_val]); std.heap.c_allocator.free(old[0.._.cap]); } }
            _.ptr = mem.ptr; _.cap = new_cap;
        }
    }
    fn push(*_, item: usize) { _.reserve(1); if (*p := _.ptr) { unsafe { p[_.len_val] = item; } _.len_val += 1; } }
    ~init() { if (_.cap > 0) { if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap]); } } _.ptr = null; _.len_val = 0; _.cap = 0; } }
}

pub struct OwnedPackageNameList {
    ptr: ([*]CompiledPackageName!)? = null, len_val: usize = 0, cap: usize = 0,
    static fn empty(): OwnedPackageNameList { return OwnedPackageNameList{ ptr: null, len_val: 0, cap: 0 }; }
    static fn fromSlice(items: []const CompiledPackageName): OwnedPackageNameList { let out = OwnedPackageNameList.empty(); out.reserve(items.len); for (item of items) { out.push(item); } return move out; }
    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }
    fn slice(): []const CompiledPackageName { if (p := _.ptr) return unsafe { p[0.._.len_val] }; return []; }
    fn reserve(*_, extra: usize) {
        const needed = _.len_val + extra; if (needed <= _.cap) return;
        let new_cap: usize = if (_.cap == 0) 8 else _.cap * 2; while (new_cap < needed) { new_cap *= 2; }
        unsafe {
            let mem = std.heap.c_allocator.alloc(CompiledPackageName, new_cap) catch @panic("OOM");
            if (_.len_val > 0) { if (old := _.ptr) { @memcpy(mem[0.._.len_val], old[0.._.len_val]); std.heap.c_allocator.free(old[0.._.cap]); } }
            _.ptr = mem.ptr; _.cap = new_cap;
        }
    }
    fn push(*_, item: CompiledPackageName) { _.reserve(1); if (*p := _.ptr) { unsafe { p[_.len_val] = item; } _.len_val += 1; } }
    ~init() { if (_.cap > 0) { if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap]); } } _.ptr = null; _.len_val = 0; _.cap = 0; } }
}

pub struct OwnedFurtherPackageNameList {
    ptr: ([*]CompiledFurtherPackageName!)? = null, len_val: usize = 0, cap: usize = 0,
    static fn empty(): OwnedFurtherPackageNameList { return OwnedFurtherPackageNameList{ ptr: null, len_val: 0, cap: 0 }; }
    static fn fromSlice(items: []const CompiledFurtherPackageName): OwnedFurtherPackageNameList { let out = OwnedFurtherPackageNameList.empty(); out.reserve(items.len); for (item of items) { out.push(item); } return move out; }
    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }
    fn slice(): []const CompiledFurtherPackageName { if (p := _.ptr) return unsafe { p[0.._.len_val] }; return []; }
    fn reserve(*_, extra: usize) {
        const needed = _.len_val + extra; if (needed <= _.cap) return;
        let new_cap: usize = if (_.cap == 0) 8 else _.cap * 2; while (new_cap < needed) { new_cap *= 2; }
        unsafe {
            let mem = std.heap.c_allocator.alloc(CompiledFurtherPackageName, new_cap) catch @panic("OOM");
            if (_.len_val > 0) { if (old := _.ptr) { @memcpy(mem[0.._.len_val], old[0.._.len_val]); std.heap.c_allocator.free(old[0.._.cap]); } }
            _.ptr = mem.ptr; _.cap = new_cap;
        }
    }
    fn push(*_, item: CompiledFurtherPackageName) { _.reserve(1); if (*p := _.ptr) { unsafe { p[_.len_val] = item; } _.len_val += 1; } }
    ~init() { if (_.cap > 0) { if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap]); } } _.ptr = null; _.len_val = 0; _.cap = 0; } }
}

pub struct OwnedPathAliasList {
    ptr: ([*]CompiledPathAlias!)? = null, len_val: usize = 0, cap: usize = 0,
    static fn empty(): OwnedPathAliasList { return OwnedPathAliasList{ ptr: null, len_val: 0, cap: 0 }; }
    static fn fromSlice(items: []const CompiledPathAlias): OwnedPathAliasList { let out = OwnedPathAliasList.empty(); out.reserve(items.len); for (item of items) { out.push(item); } return move out; }
    fn len(): usize { return _.len_val; }
    fn slice(): []const CompiledPathAlias { if (p := _.ptr) return unsafe { p[0.._.len_val] }; return []; }
    fn reserve(*_, extra: usize) {
        const needed = _.len_val + extra; if (needed <= _.cap) return;
        let new_cap: usize = if (_.cap == 0) 8 else _.cap * 2; while (new_cap < needed) { new_cap *= 2; }
        unsafe {
            let mem = std.heap.c_allocator.alloc(CompiledPathAlias, new_cap) catch @panic("OOM");
            if (_.len_val > 0) { if (old := _.ptr) { @memcpy(mem[0.._.len_val], old[0.._.len_val]); std.heap.c_allocator.free(old[0.._.cap]); } }
            _.ptr = mem.ptr; _.cap = new_cap;
        }
    }
    fn push(*_, item: CompiledPathAlias) { _.reserve(1); if (*p := _.ptr) { unsafe { p[_.len_val] = item; } _.len_val += 1; } }
    ~init() { if (_.cap > 0) { if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap]); } } _.ptr = null; _.len_val = 0; _.cap = 0; } }
}

pub struct OwnedPathBufList {
    ptr: ([*]OwnedPathBuf!)? = null, len_val: usize = 0, cap: usize = 0,
    static fn empty(): OwnedPathBufList { return OwnedPathBufList{ ptr: null, len_val: 0, cap: 0 }; }
    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }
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
    ~init() {
        if (_.cap > 0) {
            if (p := _.ptr) { let i: usize = 0; while (i < _.len_val) : (i += 1) { unsafe { p[i].~init(); } } unsafe { std.heap.c_allocator.free(p[0.._.cap]); } }
            _.ptr = null; _.len_val = 0; _.cap = 0;
        }
    }
}

pub struct OwnedPathForFsList {
    ptr: ([*]PathForFileSystemAlone!)? = null, len_val: usize = 0, cap: usize = 0,
    static fn empty(): OwnedPathForFsList { return OwnedPathForFsList{ ptr: null, len_val: 0, cap: 0 }; }
    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }
    fn slice(): []const PathForFileSystemAlone { if (p := _.ptr) return unsafe { p[0.._.len_val] }; return []; }
    fn reserve(*_, extra: usize) {
        const needed = _.len_val + extra; if (needed <= _.cap) return;
        let new_cap: usize = if (_.cap == 0) 8 else _.cap * 2; while (new_cap < needed) { new_cap *= 2; }
        unsafe {
            let mem = std.heap.c_allocator.alloc(PathForFileSystemAlone, new_cap) catch @panic("OOM");
            if (_.len_val > 0) { if (old := _.ptr) { @memcpy(mem[0.._.len_val], old[0.._.len_val]); std.heap.c_allocator.free(old[0.._.cap]); } }
            _.ptr = mem.ptr; _.cap = new_cap;
        }
    }
    fn push(*_, move item: PathForFileSystemAlone) { _.reserve(1); if (*p := _.ptr) { unsafe { p[_.len_val] = move item; } _.len_val += 1; } }
    fn sortAndDedupByPath(*_) {
        if (_.len_val <= 1) return;
        if (*p := _.ptr) {
            let i: usize = 1;
            while (i < _.len_val) : (i += 1) {
                let j = i;
                while (j > 0) : (j -= 1) {
                    const prev = unsafe { p[j - 1] }; const cur = unsafe { p[j] };
                    if (prev.cmp(cur) == .gt) { unsafe { const tmp = p[j - 1]; p[j - 1] = p[j]; p[j] = tmp; } } else { break; }
                }
            }
            let w: usize = 1; let r: usize = 1;
            while (r < _.len_val) : (r += 1) {
                const same = unsafe { std.mem.eql(u8, p[r].path_below_root.slice(), p[w - 1].path_below_root.slice()) };
                if (same) { unsafe { p[r].~init(); } } else { if (w != r) { unsafe { p[w] = p[r]; } } w += 1; }
            }
            _.len_val = w;
        }
    }
    ~init() {
        if (_.cap > 0) {
            if (p := _.ptr) { let i: usize = 0; while (i < _.len_val) : (i += 1) { unsafe { p[i].~init(); } } unsafe { std.heap.c_allocator.free(p[0.._.cap]); } }
            _.ptr = null; _.len_val = 0; _.cap = 0;
        }
    }
}

/// Non-owning slice view list for path segments and borrowed byte slices.
pub struct SliceViewList {
    ptr: ([*][]const u8!)? = null, len_val: usize = 0, cap: usize = 0,
    static fn empty(): SliceViewList { return SliceViewList{ ptr: null, len_val: 0, cap: 0 }; }
    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }
    fn slice(): []const []const u8 { if (p := _.ptr) return unsafe { p[0.._.len_val] }; return []; }
    fn last(): ([]const u8)? { if (_.len_val == 0) return null; if (p := _.ptr) return unsafe { p[_.len_val - 1] }; return null; }
    fn reserve(*_, extra: usize) {
        const needed = _.len_val + extra; if (needed <= _.cap) return;
        let new_cap: usize = if (_.cap == 0) 8 else _.cap * 2; while (new_cap < needed) { new_cap *= 2; }
        unsafe {
            let mem = std.heap.c_allocator.alloc([]const u8, new_cap) catch @panic("OOM");
            if (_.len_val > 0) { if (old := _.ptr) { @memcpy(mem[0.._.len_val], old[0.._.len_val]); std.heap.c_allocator.free(old[0.._.cap]); } }
            _.ptr = mem.ptr; _.cap = new_cap;
        }
    }
    fn push(*_, s: []const u8) { _.reserve(1); if (*p := _.ptr) { unsafe { p[_.len_val] = s; } _.len_val += 1; } }
    fn pop(*_): ([]const u8)? { if (_.len_val == 0) return null; _.len_val -= 1; if (p := _.ptr) return unsafe { p[_.len_val] }; return null; }
    fn cloneList(): SliceViewList { let out = SliceViewList.empty(); out.reserve(_.len_val); for (item of _.slice()) { out.push(item); } return move out; }
    ~init() { if (_.cap > 0) { if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap]); } } _.ptr = null; _.len_val = 0; _.cap = 0; } }
}

/// Names that are decoded when one is first looked up (`NamesReadLater<CompiledPackageName>`).
pub struct PackageNamesReadLater {
    encoded: []const u8, entry_point_count: usize, read_fn: PackageNameReaderFn?, loaded: bool, names: OwnedPackageNameList,
    static fn empty(): PackageNamesReadLater { return PackageNamesReadLater{ encoded: "", entry_point_count: 0, read_fn: null, loaded: true, names: OwnedPackageNameList.empty() }; }
    static fn initLazy(encoded: []const u8, entry_point_count: usize, read_fn: PackageNameReaderFn): PackageNamesReadLater { return PackageNamesReadLater{ encoded: encoded, entry_point_count: entry_point_count, read_fn: read_fn, loaded: false, names: OwnedPackageNameList.empty() }; }
    static fn fromOwned(move names: OwnedPackageNameList): PackageNamesReadLater { return PackageNamesReadLater{ encoded: "", entry_point_count: 0, read_fn: null, loaded: true, names: move names }; }
    fn isEmpty(): bool { return if (_.loaded) _.names.isEmpty() else _.encoded.len == 0; }
    fn ensureLoaded(*_) { if (_.loaded) return; if (_.encoded.len > 0) { if (reader := _.read_fn) { _.names.~init(); _.names = reader(_.encoded, _.entry_point_count); } } _.loaded = true; }
    fn slice(): []const CompiledPackageName { return if (_.loaded) _.names.slice() else []; }
    ~init() { _.names.~init(); }
}

/// Names that are decoded when one is first looked up (`NamesReadLater<CompiledFurtherPackageName>`).
pub struct FurtherPackageNamesReadLater {
    encoded: []const u8, entry_point_count: usize, read_fn: FurtherPackageNameReaderFn?, loaded: bool, names: OwnedFurtherPackageNameList,
    static fn empty(): FurtherPackageNamesReadLater { return FurtherPackageNamesReadLater{ encoded: "", entry_point_count: 0, read_fn: null, loaded: true, names: OwnedFurtherPackageNameList.empty() }; }
    static fn initLazy(encoded: []const u8, entry_point_count: usize, read_fn: FurtherPackageNameReaderFn): FurtherPackageNamesReadLater { return FurtherPackageNamesReadLater{ encoded: encoded, entry_point_count: entry_point_count, read_fn: read_fn, loaded: false, names: OwnedFurtherPackageNameList.empty() }; }
    static fn fromOwned(move names: OwnedFurtherPackageNameList): FurtherPackageNamesReadLater { return FurtherPackageNamesReadLater{ encoded: "", entry_point_count: 0, read_fn: null, loaded: true, names: move names }; }
    fn isEmpty(): bool { return if (_.loaded) _.names.isEmpty() else _.encoded.len == 0; }
    fn ensureLoaded(*_) { if (_.loaded) return; if (_.encoded.len > 0) { if (reader := _.read_fn) { _.names.~init(); _.names = reader(_.encoded, _.entry_point_count); } } _.loaded = true; }
    fn slice(): []const CompiledFurtherPackageName { return if (_.loaded) _.names.slice() else []; }
    ~init() { _.names.~init(); }
}

// ============================================================================
// Self-Contained Path & String Helpers (Eco: decouple)
// ============================================================================

fn cpIsSep(b: u8): bool { return if (builtin.os.tag == .windows) (b == '/' || b == '\\') else (b == '/'); }
fn cpIsAnySep(b: u8): bool { return b == '/' || b == '\\'; }
fn cpWithoutNtPrefix(path: []const u8): []const u8 {
    if (builtin.os.tag == .windows && path.len >= 4 && std.mem.eql(u8, path[0..4], "\\\\?\\")) return path[4..path.len];
    return path;
}
fn cpIsBunStandaloneFilePath(path: []const u8): bool {
    if (builtin.os.tag == .windows && path.len >= 10) {
        if ((path[0] == 'B' || path[0] == 'b') && path[1] == ':' && cpIsAnySep(path[2])) {
            if (std.mem.eql(u8, path[3..9], "~BUN\\") || std.mem.eql(u8, path[3..8], "~BUN/")) return true;
        }
    }
    return path.len >= 8 && std.mem.eql(u8, path[0..8], "/$bunfs/");
}
fn cpIsAbsolute(path: []const u8): bool {
    if (path.len == 0) return false;
    if (path[0] == '/') return true;
    if (builtin.os.tag == .windows) {
        if (path[0] == '\\') return true;
        if (path.len >= 3 && std.ascii.isAlphabetic(path[0]) && path[1] == ':' && cpIsAnySep(path[2])) return true;
    }
    return false;
}
fn cpIsPackagePath(p: []const u8): bool {
    if (p.len == 0 || cpIsSep(p[0])) return false;
    if (p[0] == '.') {
        if (p.len == 1 || cpIsSep(p[1])) return false;
        if (p[1] == '.' && (p.len == 2 || cpIsSep(p[2]))) return false;
    }
    return !(p.len >= 2 && p[1] == ':');
}
fn cpWithoutTrailingSep(p: []const u8): []const u8 { let end = p.len; while (end > 1 && cpIsSep(p[end - 1])) { end -= 1; } return p[0..end]; }
fn cpStripTrailingSlash(p: []const u8): []const u8 { return if (p.len > 0 && p[p.len - 1] == '/') p[0..p.len - 1] else p; }
fn cpLastIndexOfChar(haystack: []const u8, needle: u8): usize? { let i = haystack.len; while (i > 0) { i -= 1; if (haystack[i] == needle) return i; } return null; }
fn cpLastIndexOfSlice(haystack: []const u8, needle: []const u8): usize? {
    if (needle.len == 0 || needle.len > haystack.len) return null;
    let i = haystack.len - needle.len + 1;
    while (i > 0) { i -= 1; if (std.mem.eql(u8, haystack[i..i + needle.len], needle)) return i; }
    return null;
}
fn cpIndexOfAny(haystack: []const u8, chars: []const u8): usize? {
    let i: usize = 0; while (i < haystack.len) : (i += 1) { for (c of chars) { if (haystack[i] == c) return i; } }
    return null;
}
fn cpContainsChar(haystack: []const u8, needle: u8): bool { for (b of haystack) { if (b == needle) return true; } return false; }
fn cpReplaceChar(input: []const u8, from_ch: u8, to_ch: u8): OwnedPathBuf {
    let out = OwnedPathBuf.empty(); out.reserve(input.len);
    for (b of input) { out.appendByte(if (b == from_ch) to_ch else b); }
    return move out;
}
fn cpToPortable(input: []const u8): OwnedPathBuf { return cpReplaceChar(input, '\\', '/'); }
fn cpToNativeInPlace(buf: *OwnedPathBuf) {
    if (builtin.os.tag != .windows) return;
    if (*p := buf.ptr) { let i: usize = 0; while (i < buf.len_val) : (i += 1) { unsafe { if (p[i] == '/') p[i] = '\\'; } } }
}
fn cpBasename(path: []const u8): []const u8 {
    let end = path.len; while (end > 0 && cpIsSep(path[end - 1])) { end -= 1; }
    let start = end; while (start > 0 && !cpIsSep(path[start - 1])) { start -= 1; }
    return path[start..end];
}
fn cpSplitAtStar(pattern: []const u8): SplitPair? {
    let i: usize = 0;
    while (i < pattern.len) : (i += 1) { if (pattern[i] == '*') return SplitPair{ before: pattern[0..i], after: pattern[i + 1..pattern.len] }; }
    return null;
}
fn cpParsePackageName(specifier: []const u8): ([]const u8)? {
    if (specifier.len == 0) return null;
    if (specifier[0] == '@') {
        let first_slash: usize? = null;
        let i: usize = 1;
        while (i < specifier.len) : (i += 1) { if (specifier[i] == '/') { first_slash = i; break; } }
        if (first_slash == null) return null;
        const slash1 = first_slash.?;
        if (slash1 <= 1 || slash1 + 1 >= specifier.len) return null;
        let j = slash1 + 1;
        while (j < specifier.len) : (j += 1) { if (specifier[j] == '/') return specifier[0..j]; }
        return specifier;
    }
    let k: usize = 0;
    while (k < specifier.len) : (k += 1) { if (specifier[k] == '/') return if (k == 0) null else specifier[0..k]; }
    return specifier;
}
fn cpImportPathNamesDirectory(specifier: []const u8): bool {
    if (specifier.len == 0) return false;
    if (cpIsSep(specifier[specifier.len - 1])) return true;
    if (std.mem.eql(u8, specifier, ".") || std.mem.eql(u8, specifier, "..")) return true;
    if (specifier.len >= 2 && specifier[specifier.len - 1] == '.' && cpIsSep(specifier[specifier.len - 2])) return true;
    if (specifier.len >= 3 && specifier[specifier.len - 1] == '.' && specifier[specifier.len - 2] == '.' && cpIsSep(specifier[specifier.len - 3])) return true;
    return false;
}
fn cpPathInNodeModules(specifier: []const u8, kind: CpImportKind, written_in: WrittenIn): OwnedPathBuf { * = kind; * = written_in; return OwnedPathBuf.fromSlice(specifier); }
fn cpAppendU32Le(out: *OwnedPathBuf, val: u32) { let bytes: [4]u8 = undefined; std.mem.writeInt(u32, &bytes, val, .little); out.appendSlice(bytes[0..4]); }
fn cpAppendI32Le(out: *OwnedPathBuf, val: i32) { let bytes: [4]u8 = undefined; std.mem.writeInt(i32, &bytes, val, .little); out.appendSlice(bytes[0..4]); }
fn cpAppendI64Le(out: *OwnedPathBuf, val: i64) { let bytes: [8]u8 = undefined; std.mem.writeInt(i64, &bytes, val, .little); out.appendSlice(bytes[0..8]); }
fn cpReadU32Le(bytes: []const u8): u32? { if (bytes.len < 4) return null; const arr: [4]u8 = [bytes[0], bytes[1], bytes[2], bytes[3]]; return std.mem.readInt(u32, &arr, .little); }
fn cpReadI64Le(bytes: []const u8): i64? { if (bytes.len < 8) return null; const arr: [8]u8 = [bytes[0], bytes[1], bytes[2], bytes[3], bytes[4], bytes[5], bytes[6], bytes[7]]; return std.mem.readInt(i64, &arr, .little); }
fn cpSplitPathInto(path: []const u8, out: *SliceViewList) {
    const clean = cpWithoutNtPrefix(path); let start: usize = 0; let i: usize = 0;
    while (i <= clean.len) : (i += 1) { if (i == clean.len || cpIsSep(clean[i])) { out.push(clean[start..i]); start = i + 1; } }
}
fn cpPathResolve(parts: []const []const u8): OwnedPathBuf {
    let segs = SliceViewList.empty(); let is_abs = false;
    for (part of parts) {
        if (part.len == 0) continue;
        if (cpIsAbsolute(part)) { segs.len_val = 0; is_abs = true; }
        let raw = SliceViewList.empty(); cpSplitPathInto(part, *raw);
        for (seg of raw.slice()) {
            if (seg.len == 0 || std.mem.eql(u8, seg, ".")) continue;
            if (std.mem.eql(u8, seg, "..")) {
                if (segs.len() > 0 && !std.mem.eql(u8, segs.last().?, "..")) { * = segs.pop(); continue; }
                if (!is_abs) segs.push("..");
            } else { segs.push(seg); }
        }
    }
    let out = OwnedPathBuf.empty(); if (is_abs) out.appendByte('/');
    let i: usize = 0; const sl = segs.slice();
    while (i < sl.len) : (i += 1) { if (i > 0) out.appendByte('/'); out.appendSlice(sl[i]); }
    if (out.len_val == 0) out.appendByte(if (is_abs) '/' else '.');
    return move out;
}
fn cpPathRelative(from_dir: []const u8, to_path: []const u8): OwnedPathBuf {
    const arr_a: [1][]const u8 = [from_dir]; const arr_b: [1][]const u8 = [to_path];
    let a = cpPathResolve(arr_a[0..1]); let b = cpPathResolve(arr_b[0..1]);
    let sa_list = SliceViewList.empty(); let sb_list = SliceViewList.empty();
    let raw_a = SliceViewList.empty(); let raw_b = SliceViewList.empty();
    cpSplitPathInto(a.slice(), *raw_a); cpSplitPathInto(b.slice(), *raw_b);
    for (seg of raw_a.slice()) { if (seg.len > 0) sa_list.push(seg); }
    for (seg of raw_b.slice()) { if (seg.len > 0) sb_list.push(seg); }
    const sa = sa_list.slice(); const sb = sb_list.slice();
    let common: usize = 0;
    while (common < sa.len && common < sb.len && std.mem.eql(u8, sa[common], sb[common])) : (common += 1) {}
    let out = OwnedPathBuf.empty();
    let up = common; while (up < sa.len) : (up += 1) { if (out.len_val > 0) out.appendByte('/'); out.appendSlice(".."); }
    let down = common; while (down < sb.len) : (down += 1) { if (out.len_val > 0) out.appendByte('/'); out.appendSlice(sb[down]); }
    return move out;
}

// ============================================================================
// Core Standalone Functions
// ============================================================================

pub fn isRelativeSpecifier(specifier: []const u8): bool {
    let rest_opt: ([]const u8)? = null;
    if (specifier.len >= 2 && std.mem.eql(u8, specifier[0..2], "..")) {
        rest_opt = specifier[2..specifier.len];
    } else if (specifier.len >= 1 && specifier[0] == '.') {
        rest_opt = specifier[1..specifier.len];
    }
    if (rest := rest_opt) {
        return rest.len == 0 || cpIsSep(rest[0]);
    }
    return false;
}

/// The name of the package whose `exports` `bun run` reads for the specifier.
fn findNameOfPackageWithExports(specifier: []const u8): ([]const u8)? {
    const name_opt = cpParsePackageName(specifier);
    if (name_opt == null) return null;
    const name = name_opt.?;
    const is_name = !(name.len > 0 && name[0] == '.') && cpIndexOfAny(name, "\\%") == null;
    return if (is_name) name else null;
}

/// `..` removes the segment before it. Where there is none it stays.
fn pushSegments(kept: *SliceViewList, segments: []const []const u8) {
    for (segment of segments) {
        if (segment.len == 0 || std.mem.eql(u8, segment, ".")) {
            continue;
        } else if (std.mem.eql(u8, segment, "..")) {
            if (last_seg := kept.last()) {
                if (!std.mem.eql(u8, last_seg, "..")) {
                    * = kept.pop();
                    continue;
                }
            }
            kept.push("..");
        } else {
            kept.push(segment);
        }
    }
}

fn countLevelsAboveRoot(segments: []const []const u8): usize {
    let count: usize = 0;
    for (seg of segments) {
        if (std.mem.eql(u8, seg, "..")) {
            count += 1;
        } else {
            break;
        }
    }
    return count;
}

/// The way from the root directory of the build to what a public path names:
/// a `..` for each folder that it lies above the root directory, then names.
fn segmentsBelowPublicRoot(
    root: []const u8,
    levels_above_root: usize,
    base: []const u8,
    written: []const u8,
): SliceViewList? {
    let base_segs = SliceViewList.empty();
    cpSplitPathInto(base, *base_segs);
    const base_sl = base_segs.slice();
    const clean_root = cpStripTrailingSlash(root);
    const last_slash_opt = cpLastIndexOfChar(clean_root, '/');
    if (last_slash_opt == null) return null;
    const split_at = last_slash_opt.? + 1;
    const above_root = clean_root[0..split_at];
    const name_of_root = clean_root[split_at..clean_root.len];
    if (above_root.len == 0 || above_root[above_root.len - 1] != '/') return null;
    const above_trimmed = above_root[0..above_root.len - 1];

    let prefix_segs = SliceViewList.empty();
    let ps: usize = 0;
    let pi: usize = 0;
    while (pi <= above_trimmed.len) : (pi += 1) {
        if (pi == above_trimmed.len || above_trimmed[pi] == '/') {
            prefix_segs.push(above_trimmed[ps..pi]);
            ps = pi + 1;
        }
    }
    const prefix_sl = prefix_segs.slice();
    if (base_sl.len < prefix_sl.len) return null;
    let idx: usize = 0;
    while (idx < prefix_sl.len) : (idx += 1) {
        if (!std.mem.eql(u8, base_sl[idx], prefix_sl[idx])) return null;
    }

    // A slash too many and a `.` name nothing: a mount is known by the first name behind them.
    let names = SliceViewList.empty();
    while (idx < base_sl.len) : (idx += 1) {
        const seg = base_sl[idx];
        if (seg.len > 0 && !std.mem.eql(u8, seg, ".")) {
            names.push(seg);
        }
    }
    const names_sl = names.slice();
    let pos: usize = 0;
    let kept = SliceViewList.empty();

    if (pos < names_sl.len && std.mem.eql(u8, names_sl[pos], name_of_root)) {
        pos += 1;
    } else {
        const most: usize = if (levels_above_root == 0) 0 else levels_above_root + 1;
        let spelled: usize = 0;
        while (spelled < most && pos < names_sl.len && std.mem.eql(u8, names_sl[pos], PARENT_OF_ROOT)) {
            spelled += 1;
            pos += 1;
        }
        const level: usize = if (spelled == 0) 1 else most - spelled;
        let rep: usize = 0;
        while (rep < level) : (rep += 1) {
            kept.push("..");
        }
    }

    pushSegments(*kept, names_sl[pos..names_sl.len]);
    let written_segs = SliceViewList.empty();
    cpSplitPathInto(written, *written_segs);
    pushSegments(*kept, written_segs.slice());
    return move kept;
}

/// The public path of what `segments` lead to from the root directory of the build, without a trailing `/`.
fn spellPublicPath(public_root: []const u8, levels_above_root: usize, segments: []const []const u8): OwnedPathBuf {
    const level = countLevelsAboveRoot(segments);
    const root = cpStripTrailingSlash(public_root);
    let name_of_root: usize = 0;
    if (at := cpLastIndexOfChar(root, '/')) {
        name_of_root = at + 1;
    }
    const in_mount = level >= 1 && level <= levels_above_root;
    const start: []const u8 = if (in_mount) root[0..name_of_root] else public_root;
    const folders: usize = if (in_mount) levels_above_root + 1 - level else level;

    let path = OwnedPathBuf.empty();
    path.appendSlice(start);
    let f: usize = 0;
    while (f < folders) : (f += 1) {
        path.appendSlice("_.._/");
    }
    let i = level;
    while (i < segments.len) : (i += 1) {
        if (i > level) path.appendByte('/');
        path.appendSlice(segments[i]);
    }
    path.popIfSlash();
    return move path;
}

/// The public path of the folder that `relative` leads to from the root directory of the build, without a trailing `/`.
pub fn publicPathFromRoot(public_root: []const u8, levels_above_root: usize, relative: []const u8): OwnedPathBuf {
    let kept = SliceViewList.empty();
    let rel_segs = SliceViewList.empty();
    cpSplitPathInto(relative, *rel_segs);
    pushSegments(*kept, rel_segs.slice());
    return spellPublicPath(public_root, levels_above_root, kept.slice());
}

pub fn isSharedLibraryName(name: []const u8): bool {
    for (ext of SHARED_LIBRARY_EXTENSIONS) {
        if (std.mem.endsWith(u8, name, ext)) return true;
    }
    const at_opt = cpLastIndexOfSlice(name, VERSIONED_SHARED_LIBRARY_EXTENSION);
    if (at_opt == null) return false;
    const version = name[at_opt.? + VERSIONED_SHARED_LIBRARY_EXTENSION.len..name.len];
    if (version.len == 0) return false;
    for (b of version) {
        if (!(std.ascii.isDigit(b) || b == '.')) return false;
    }
    return true;
}

/// The name that `bun build --compile` gives the file of a public path, behind its root.
pub fn nameInPlainExecutable(public_root: []const u8, levels_above_root: usize, path: []const u8): OwnedPathBuf? {
    const kept_opt = segmentsBelowPublicRoot(public_root, levels_above_root, path, "");
    if (kept_opt == null) return null;
    const kept = kept_opt.?;
    const spelled = spellPublicPath(public_root, 0, kept.slice());
    const sp = spelled.slice();
    const skip = if (sp.len < public_root.len) sp.len else public_root.len;
    return OwnedPathBuf.fromSlice(sp[skip..sp.len]);
}

/// The public path a file would have, without a trailing `/`.
pub fn joinPublicPath(
    public_root: []const u8,
    levels_above_root: usize,
    source_dir: []const u8,
    specifier: []const u8,
): OwnedPathBuf? {
    const kept_opt = joinBelowPublicRoot(public_root, levels_above_root, source_dir, specifier);
    if (kept_opt == null) return null;
    const kept = kept_opt.?;
    return spellPublicPath(public_root, levels_above_root, kept.slice());
}

fn isNameOfRoot(public_root: []const u8, name: []const u8): bool {
    const root = cpStripTrailingSlash(public_root);
    let segs = SliceViewList.empty();
    cpSplitPathInto(root, *segs);
    if (last_seg := segs.last()) {
        return std.mem.eql(u8, last_seg, name);
    }
    return false;
}

/// The first name of a public path behind what the mounts share: that of the root, `_.._`,
/// or the name of what lies beside the root.
fn findMountOfPublicPath(public_root: []const u8, path: []const u8): ([]const u8)? {
    const root = cpStripTrailingSlash(public_root);
    let root_segs = SliceViewList.empty();
    cpSplitPathInto(root, *root_segs);
    if (root_segs.len() == 0) return null;
    const shared = root_segs.len() - 1;
    let path_segs = SliceViewList.empty();
    cpSplitPathInto(path, *path_segs);
    const root_sl = root_segs.slice();
    const path_sl = path_segs.slice();
    if (path_sl.len < shared) return null;
    let i: usize = 0;
    while (i < shared) : (i += 1) {
        if (!std.mem.eql(u8, path_sl[i], root_sl[i])) return null;
    }
    while (i < path_sl.len) : (i += 1) {
        const seg = path_sl[i];
        if (seg.len > 0 && !std.mem.eql(u8, seg, ".")) return seg;
    }
    return null;
}

fn joinBelowPublicRoot(
    public_root: []const u8,
    levels_above_root: usize,
    source_dir: []const u8,
    specifier: []const u8,
): SliceViewList? {
    const rel = isRelativeSpecifier(specifier);
    const base: []const u8 = if (rel) source_dir else specifier;
    const written: []const u8 = if (rel) specifier else "";
    if (!cpIsBunStandaloneFilePath(base)) return null;
    if (written.len == 0) {
        if (src_mount := findMountOfPublicPath(public_root, source_dir)) {
            if (std.mem.eql(u8, src_mount, PARENT_OF_ROOT)) {
                if (base_mount := findMountOfPublicPath(public_root, base)) {
                    if (!std.mem.eql(u8, base_mount, PARENT_OF_ROOT) && !isNameOfRoot(public_root, base_mount)) {
                        return null;
                    }
                }
            }
        }
    }
    return segmentsBelowPublicRoot(public_root, levels_above_root, base, written);
}

/// Where to search from for what a module in `source_dir`, a directory of public paths,
/// names outside the executable, when `base` stands for the root directory of the build:
/// the directory itself, then each of its parents below the root.
pub fn directoriesOfImporter(
    public_root: []const u8,
    levels_above_root: usize,
    source_dir: []const u8,
    base: []const u8,
): OwnedPathBufList {
    let out = OwnedPathBufList.empty();
    if (segs := segmentsBelowPublicRoot(public_root, levels_above_root, source_dir, "")) {
        const sl = segs.slice();
        let total_len: usize = 0;
        let count: usize = 0;
        for (seg of sl) {
            total_len += seg.len + 1;
            if (total_len >= MAX_PATH_BYTES) break;
            count += 1;
        }
        let cur = count;
        while (cur >= 1) : (cur -= 1) {
            let rel = OwnedPathBuf.empty();
            let i: usize = 0;
            while (i < cur) : (i += 1) {
                if (i > 0) rel.appendByte('/');
                rel.appendSlice(sl[i]);
            }
            const pair: [2][]const u8 = [base, rel.slice()];
            out.push(cpPathResolve(pair[0..2]));
        }
    }
    return move out;
}

/// The path without the extension of its last name: `findFile()` puts others in its place.
fn startOfEverySpelling(path: []const u8): []const u8 {
    let i = path.len;
    while (i > 0) {
        i -= 1;
        if (path[i] == '.') return path[0..i];
        if (cpIsSep(path[i])) return path;
    }
    return path;
}

fn normalizeSeparator(byte: u8): u8 {
    if (builtin.os.tag == .windows && byte == '\\') return '/';
    return byte;
}

pub fn compareSourcePaths(a: []const u8, b: []const u8): std.math.Order {
    if (builtin.os.tag == .windows) {
        const min_len = if (a.len < b.len) a.len else b.len;
        let i: usize = 0;
        while (i < min_len) : (i += 1) {
            const ca = normalizeSeparator(a[i]);
            const cb = normalizeSeparator(b[i]);
            if (ca < cb) return .lt;
            if (ca > cb) return .gt;
        }
        if (a.len < b.len) return .lt;
        if (a.len > b.len) return .gt;
        return .eq;
    }
    return std.mem.order(u8, a, b);
}

fn isInDirectory(path: []const u8, directory: []const u8): bool {
    return path.len > directory.len
        && cpIsSep(path[directory.len])
        && compareSourcePaths(path[0..directory.len], directory) == .eq;
}

/// Whether `path` sorts before every path in `directory`.
fn sortsBeforeDirectoryContents(path: []const u8, directory: []const u8): bool {
    const prefix_len = if (path.len < directory.len) path.len else directory.len;
    const ord = compareSourcePaths(path[0..prefix_len], directory);
    if (ord == .lt) return true;
    if (ord == .gt) return false;
    if (directory.len >= path.len) return true;
    return normalizeSeparator(path[directory.len]) < '/';
}

pub fn encodeRefusedData(path: []const u8, refused: RefusedData): OwnedPathBuf {
    let record = OwnedPathBuf.empty();
    const texts: [2][]const u8 = [path, refused.message];
    for (text of texts) {
        cpAppendU32Le(*record, @intCast(text.len));
        record.appendSlice(text);
    }
    cpAppendU32Le(*record, if (refused.is_syntax_error) 1 else 0);
    cpAppendI32Le(*record, refused.line);
    cpAppendI32Le(*record, refused.column);
    cpAppendU32Le(*record, refused.offset);
    cpAppendU32Le(*record, refused.length);
    return move record;
}

fn readRefusedData(input: []const u8): ReadRefusedResult? {
    let pos: usize = 0;
    const path_len_opt = cpReadU32Le(input[pos..input.len]);
    if (path_len_opt == null) return null;
    pos += 4;
    const path_len: usize = @intCast(path_len_opt.?);
    if (pos + path_len > input.len) return null;
    const path = input[pos..pos + path_len];
    pos += path_len;

    const msg_len_opt = cpReadU32Le(input[pos..input.len]);
    if (msg_len_opt == null) return null;
    pos += 4;
    const msg_len: usize = @intCast(msg_len_opt.?);
    if (pos + msg_len > input.len) return null;
    const message = input[pos..pos + msg_len];
    pos += msg_len;

    if (pos + 20 > input.len) return null;
    const is_syn = cpReadU32Le(input[pos..pos + 4]).?;
    const line_u = cpReadU32Le(input[pos + 4..pos + 8]).?;
    const col_u = cpReadU32Le(input[pos + 8..pos + 12]).?;
    const offset = cpReadU32Le(input[pos + 12..pos + 16]).?;
    const length = cpReadU32Le(input[pos + 16..pos + 20]).?;
    pos += 20;

    return ReadRefusedResult{
        path: path,
        refused: RefusedData{
            is_syntax_error: is_syn != 0,
            message: message,
            line: @bitCast(line_u),
            column: @bitCast(col_u),
            offset: offset,
            length: length,
        },
        rest: input[pos..input.len],
    };
}

/// The folders that hold `path`, from its own upward, as long as their paths have `least_length` bytes.
pub fn foldersUpTo(path: []const u8, least_length: usize): SliceViewList {
    let out = SliceViewList.empty();
    let cur = path;
    while (end := cpLastIndexOfChar(cur, '/')) {
        const folder = cur[0..end];
        if (folder.len < least_length) break;
        out.push(folder);
        cur = folder;
    }
    return move out;
}

/// The number of paths, one record for each path (offset, length, is a folder, is an asset, modification time),
/// then the paths.
pub fn encodeFilesForFileSystemAlone(move paths: OwnedPathForFsList): OwnedPathBuf {
    let mutable_paths = move paths;
    if (mutable_paths.isEmpty()) return OwnedPathBuf.empty();
    mutable_paths.sortAndDedupByPath();
    let records = OwnedPathBuf.empty();
    cpAppendU32Le(*records, @intCast(mutable_paths.len()));
    let start: u32 = 0;
    for (item of mutable_paths.slice()) {
        const item_len: u32 = @intCast(item.path_below_root.slice().len);
        cpAppendU32Le(*records, start);
        cpAppendU32Le(*records, item_len);
        cpAppendU32Le(*records, if (item.kind == .Folder) 1 else 0);
        cpAppendU32Le(*records, if (item.is_asset) 1 else 0);
        cpAppendI64Le(*records, item.modified_at);
        start += item_len;
    }
    for (item of mutable_paths.slice()) {
        records.appendSlice(item.path_below_root.slice());
    }
    return move records;
}

fn readFsRecordAt(records: []const u8, paths: []const u8, index: usize): FsRecordEntry? {
    const base = index * FILE_FOR_FILE_SYSTEM_RECORD;
    if (base + FILE_FOR_FILE_SYSTEM_RECORD > records.len) return null;
    const rec = records[base..base + FILE_FOR_FILE_SYSTEM_RECORD];
    const start: usize = @intCast(cpReadU32Le(rec[0..4]).?);
    const length: usize = @intCast(cpReadU32Le(rec[4..8]).?);
    const is_folder = cpReadU32Le(rec[8..12]).?;
    const is_asset = cpReadU32Le(rec[12..16]).?;
    const modified_at = cpReadI64Le(rec[16..24]).?;
    if (start > paths.len || length > paths.len - start) return null;
    return FsRecordEntry{
        listed: paths[start..start + length],
        found: FoundForFileSystemAlone{
            number: @intCast(index + 1),
            modified_at: modified_at,
            kind: if (is_folder != 0) .Folder else .File,
            is_asset: is_asset != 0,
        },
    };
}

fn findForFileSystemAloneRecords(records_raw: []const u8, path: []const u8): FoundForFileSystemAlone? {
    const count_opt = cpReadU32Le(records_raw);
    if (count_opt == null) return null;
    const count: usize = @intCast(count_opt.?);
    const body = records_raw[4..records_raw.len];
    const table_bytes = count * FILE_FOR_FILE_SYSTEM_RECORD;
    if (table_bytes > body.len) return null;
    const records = body[0..table_bytes];
    const paths = body[table_bytes..body.len];

    let low: usize = 0;
    let high: usize = count;
    while (low < high) {
        const middle = low + (high - low) / 2;
        const entry_opt = readFsRecordAt(records, paths, middle);
        if (entry_opt == null) return null;
        const entry = entry_opt.?;
        const ord = std.mem.order(u8, entry.listed, path);
        if (ord == .lt) {
            low = middle + 1;
        } else if (ord == .gt) {
            high = middle;
        } else {
            return entry.found;
        }
    }
    return null;
}

// ============================================================================
// Lookup State Machine & File Resolution Helpers
// ============================================================================

pub enum LookupMode: u8 {
    ImageLookup,
    EntryPoints,
}

pub struct ImageLookupState {
    mode: LookupMode,
    lookup_fn: ModuleLookupFn?,
    may_hold_fn: TestOfPathStartFn?,
    entry_points: []const CompiledEntryPoint,
    tested_start: OwnedPathBuf,
    tested_may_hold: bool,

    static fn forImage(lookup_fn: ModuleLookupFn, may_hold_fn: TestOfPathStartFn?): ImageLookupState {
        return ImageLookupState{
            mode: .ImageLookup,
            lookup_fn: lookup_fn,
            may_hold_fn: may_hold_fn,
            entry_points: [],
            tested_start: OwnedPathBuf.empty(),
            tested_may_hold: true,
        };
    }

    static fn forEntryPoints(entry_points: []const CompiledEntryPoint): ImageLookupState {
        return ImageLookupState{
            mode: .EntryPoints,
            lookup_fn: null,
            may_hold_fn: null,
            entry_points: entry_points,
            tested_start: OwnedPathBuf.empty(),
            tested_may_hold: true,
        };
    }

    fn call(*_, path: []const u8): ([]const u8)? {
        if (_.mode == .EntryPoints) {
            for (ep of _.entry_points) {
                if (compareSourcePaths(ep.module_path, path) == .eq) {
                    return ep.module_path;
                }
            }
            return null;
        }
        const lookup_opt = _.lookup_fn;
        if (lookup_opt == null) return null;
        const lookup = lookup_opt.?;
        if (may_hold := _.may_hold_fn) {
            const start = startOfEverySpelling(path);
            if (!_.tested_may_hold && std.mem.startsWith(u8, path, _.tested_start.slice())) {
                return null;
            }
            const found = lookup(path);
            if (found == null && !std.mem.eql(u8, _.tested_start.slice(), start)) {
                _.tested_start.truncate(0);
                _.tested_start.appendSlice(start);
                _.tested_may_hold = may_hold(start);
            }
            return found;
        }
        return lookup(path);
    }

    ~init() {
        _.tested_start.~init();
    }
}

fn findWithExtensions(stem: []const u8, search: ExtensionSearch, lookup: *ImageLookupState): ([]const u8)? {
    let candidate = OwnedPathBuf.empty();
    for (ext of search.extensions) {
        candidate.truncate(0);
        candidate.appendSlice(stem);
        candidate.appendSlice(ext);
        if (found := lookup.call(candidate.slice())) return found;
    }
    for (ext of search.extra_extensions) {
        candidate.truncate(0);
        candidate.appendSlice(stem);
        candidate.appendSlice(ext);
        if (found := lookup.call(candidate.slice())) return found;
    }
    return null;
}

fn findFile(path: []const u8, names_directory: bool, search: ExtensionSearch, lookup: *ImageLookupState): ([]const u8)? {
    if (found := lookup.call(path)) return found;
    if (!names_directory) {
        if (found := findWithExtensions(path, search, lookup)) return found;
    }
    let name_start: usize = 0;
    let i = path.len;
    while (i > 0) {
        i -= 1;
        if (cpIsSep(path[i])) {
            name_start = i + 1;
            break;
        }
    }
    const dot_rel_opt = cpLastIndexOfChar(path[name_start..path.len], '.');
    if (dot_rel_opt == null) return null;
    const dot = name_start + dot_rel_opt.?;
    const stem = path[0..dot];
    const extension = path[dot..path.len];
    const rewritten = search.rewritten_extensions(extension, path);
    let candidate = OwnedPathBuf.empty();
    for (rw_ext of rewritten) {
        candidate.truncate(0);
        candidate.appendSlice(stem);
        candidate.appendSlice(rw_ext);
        if (found := lookup.call(candidate.slice())) return found;
    }
    return null;
}

struct ListingAdapterCtx {
    user_cb: ModuleListingCallbackFn,
    user_ctx: *!?,
}

fn listingPortableAdapter(path: []const u8, raw_ctx: *!?): bool {
    if (raw_ctx == null) return false;
    const ctx_ptr: *const ListingAdapterCtx! = unsafe { @ptrCast(@alignCast(raw_ctx.?)) };
    const ctx = unsafe { ctx_ptr.* };
    let clean = path;
    let q: usize = 0;
    while (q < path.len) : (q += 1) {
        if (path[q] == '?') {
            clean = path[0..q];
            break;
        }
    }
    const portable = cpToPortable(clean);
    return ctx.user_cb(portable.slice(), ctx.user_ctx);
}

fn holdsOneCallback(path: []const u8, raw_ctx: *!?): bool {
    * = path;
    if (raw_ctx == null) return false;
    const flag_ptr: *bool! = unsafe { @ptrCast(@alignCast(raw_ctx.?)) };
    unsafe { flag_ptr.* = true; }
    return false;
}

struct HoldsExactCtx {
    target: []const u8,
    is_first: bool,
}

fn holdsExactCallback(first: []const u8, raw_ctx: *!?): bool {
    if (raw_ctx == null) return false;
    const ctx_ptr: *HoldsExactCtx! = unsafe { @ptrCast(@alignCast(raw_ctx.?)) };
    unsafe {
        ctx_ptr.is_first = std.mem.eql(u8, first, ctx_ptr.target);
    }
    return false;
}

// ============================================================================
// CompiledProgram Core Implementation
// ============================================================================

pub struct CompiledProgram {
    /// Every image of the executable, one behind the other.
    image: []const u8,
    /// Where `image` begins.
    backing_file: ImageFile?,
    /// Ascending by `file_index`.
    entry_points: OwnedEntryPointList,
    preserves_source_paths: bool,
    /// Indices into `entry_points`, ascending by `compareSourcePaths`.
    source_path_order: OwnedU32List,
    /// Ascending by `path`.
    package_names: PackageNamesReadLater,
    /// Those of one folder are in the order of its tsconfig.json.
    path_aliases: OwnedPathAliasList,
    /// Of an executable that loads code from disk: the root directory of the build,
    /// relative to the working directory of the build.
    root_below_working_directory: ([]const u8)?,
    /// Where the root directory of the build lies, seen from the folder of the executable.
    root_from_executable: ([]const u8)?,
    /// Of a program that holds `__dirname`, `__filename` or an answer of `require.resolve`.
    root_on_build_machine: ([]const u8)?,
    /// The paths below the root of the files given to `--asset` that their base names find too,
    /// each followed by a zero byte.
    assets_named_at_root: []const u8,
    /// `encodeRefusedData`, one record after the other.
    refused_data: []const u8,
    /// `encodeFilesForFileSystemAlone`
    files_for_file_system_alone: []const u8,
    /// `--loader` and `[loader]` of bunfig.toml.
    loaders_given_to_build: []const u8,
    /// Ascending by path.
    further_package_names: FurtherPackageNamesReadLater,
    /// Built with `--aot-allow-code-from-disk`.
    allows_code_from_disk: bool,
    names_plugin: bool,
    /// The last folders of the root directory where the program writes a path that goes up out of them.
    root_folders_spelled: []const u8,
    /// How many folders above the root directory of the build `/$bunfs/_.._` stands for.
    levels_above_root: usize,
    module_lookup: ModuleLookupFn?,
    test_of_path_starts: TestOfPathStartFn?,
    test_of_names_left_outside: TestOfNamesLeftOutsideFn?,
    module_listing: ModuleListingFn?,
    /// What every path that the executable answers for outside of its own root begins with.
    common_start_of_source_paths_set: bool,
    common_start_of_source_paths: OwnedPathBuf?,
    /// `StandaloneModuleGraph::find_folders_above_root_with_code`
    folders_above_root_with_code_set: bool,
    folders_above_root_with_code: OwnedUsizeList,

    static fn init(
        image: []const u8,
        backing_file: ImageFile?,
        move entry_points: OwnedEntryPointList,
        move source_path_order: OwnedU32List,
        preserves_source_paths: bool,
    ): CompiledProgram {
        return CompiledProgram{
            image: image,
            backing_file: backing_file,
            entry_points: move entry_points,
            preserves_source_paths: preserves_source_paths,
            source_path_order: move source_path_order,
            package_names: PackageNamesReadLater.empty(),
            path_aliases: OwnedPathAliasList.empty(),
            root_below_working_directory: null,
            root_from_executable: null,
            root_on_build_machine: null,
            assets_named_at_root: "",
            refused_data: "",
            files_for_file_system_alone: "",
            loaders_given_to_build: "",
            further_package_names: FurtherPackageNamesReadLater.empty(),
            allows_code_from_disk: false,
            names_plugin: false,
            root_folders_spelled: "",
            levels_above_root: 0,
            module_lookup: null,
            test_of_path_starts: null,
            test_of_names_left_outside: null,
            module_listing: null,
            common_start_of_source_paths_set: false,
            common_start_of_source_paths: null,
            folders_above_root_with_code_set: false,
            folders_above_root_with_code: OwnedUsizeList.empty(),
        };
    }

    fn withPackageNames(*_, move package_names: OwnedPackageNameList) { _.package_names.~init(); _.package_names = PackageNamesReadLater.fromOwned(move package_names); }
    fn withPackageNamesReadLater(*_, move names: PackageNamesReadLater) { _.package_names.~init(); _.package_names = move names; }
    fn withPathAliases(*_, move aliases: OwnedPathAliasList) { _.path_aliases.~init(); _.path_aliases = move aliases; }
    fn withRootBelowWorkingDirectory(*_, root: ([]const u8)?) { _.root_below_working_directory = root; }
    fn withCodeFromDisk(*_, allows_code_from_disk: bool) { _.allows_code_from_disk = allows_code_from_disk; }
    fn withPluginNamed(*_, names_plugin: bool) { _.names_plugin = names_plugin; }
    fn withRootFoldersSpelled(*_, folders: []const u8) { _.root_folders_spelled = folders; }
    fn withLevelsAboveRoot(*_, levels: usize) { _.levels_above_root = levels; }
    fn withFurtherPackageNames(*_, move names: FurtherPackageNamesReadLater) { _.further_package_names.~init(); _.further_package_names = move names; }
    fn withRootFromExecutable(*_, root: ([]const u8)?) { _.root_from_executable = root; }
    fn withRootOnBuildMachine(*_, root: ([]const u8)?) { _.root_on_build_machine = root; }
    fn withAssetsNamedAtRoot(*_, paths: []const u8) { _.assets_named_at_root = paths; }
    fn withRefusedData(*_, records: []const u8) { _.refused_data = records; }
    fn withFilesForFileSystemAlone(*_, records: []const u8) { _.files_for_file_system_alone = records; }
    fn withLoadersGivenToBuild(*_, loaders: []const u8) { _.loaders_given_to_build = loaders; }

    fn ensureNamesLoaded(*_) {
        _.package_names.ensureLoaded();
        _.further_package_names.ensureLoaded();
    }

    fn levelsAboveRoot(): usize {
        return _.levels_above_root;
    }

    fn rootOnBuildMachine(): ([]const u8)? {
        return _.root_on_build_machine;
    }

    fn loadersGivenToBuild(): []const u8 {
        return _.loaders_given_to_build;
    }

    /// `joinPublicPath` in this executable.
    fn joinPublicPathForProgram(public_root: []const u8, source_dir: []const u8, specifier: []const u8): OwnedPathBuf? {
        return joinPublicPath(public_root, _.levels_above_root, source_dir, specifier);
    }

    /// The key under which an asset is mounted. `path` leads to it from the root directory.
    fn joinPublicAssetPath(public_root: []const u8, path: []const u8): OwnedPathBuf? {
        return _.joinPublicPathForProgram(public_root, public_root, path);
    }

    /// What the build laid at `path_below_root` for `node:fs` to find, where nobody embedded it.
    fn findForFileSystemAlone(path_below_root: []const u8): FoundForFileSystemAlone? {
        return findForFileSystemAloneRecords(_.files_for_file_system_alone, path_below_root);
    }

    /// `path`: that of the module that stands for the file.
    fn findRefusedData(path: []const u8): RefusedData? {
        let rest = _.refused_data;
        while (rest.len > 0) {
            const parsed_opt = readRefusedData(rest);
            if (parsed_opt == null) return null;
            const parsed = parsed_opt.?;
            rest = parsed.rest;
            if (std.mem.eql(u8, parsed.path, path)) return parsed.refused;
        }
        return null;
    }

    fn holdsRefusedDataStartingWith(start: []const u8): bool {
        let rest = _.refused_data;
        while (rest.len > 0) {
            const parsed_opt = readRefusedData(rest);
            if (parsed_opt == null) return false;
            const parsed = parsed_opt.?;
            rest = parsed.rest;
            if (std.mem.startsWith(u8, parsed.path, start)) return true;
        }
        return false;
    }

    fn pathsNamedAtRoot(): SliceViewList {
        let out = SliceViewList.empty();
        const data = _.assets_named_at_root;
        let start: usize = 0;
        let i: usize = 0;
        while (i <= data.len) : (i += 1) {
            if (i == data.len || data[i] == 0) {
                if (i > start) {
                    out.push(data[start..i]);
                }
                start = i + 1;
            }
        }
        return move out;
    }

    fn assetsNamedAtRoot(base_name: []const u8): SliceViewList {
        let out = SliceViewList.empty();
        const all = _.pathsNamedAtRoot();
        for (p of all.slice()) {
            if (std.mem.eql(u8, cpBasename(p), base_name)) {
                out.push(p);
            }
        }
        return move out;
    }

    /// Where the file that the executable knows as `path` lay on the machine that built it.
    fn sourcePathOfPublic(public_root: []const u8, path: []const u8): OwnedPathBuf? {
        const root_opt = _.root_on_build_machine;
        if (root_opt == null) return null;
        const root = root_opt.?;
        if (!cpIsBunStandaloneFilePath(path)) return null;
        const dirs = directoriesOfImporter(public_root, _.levels_above_root, path, root);
        const sl = dirs.slice();
        if (sl.len > 0) {
            return OwnedPathBuf.fromSlice(sl[0].slice());
        }
        return OwnedPathBuf.fromSlice(root);
    }

    /// The path under which the executable knows `path`, a file or a folder of the machine that built it.
    fn publicPathOfSource(public_root: []const u8, path: []const u8): OwnedPathBuf? {
        const root_opt = _.root_on_build_machine;
        if (root_opt == null) return null;
        const root = root_opt.?;
        if (!cpIsAbsolute(path) || cpIsBunStandaloneFilePath(path)) return null;
        const rel = cpPathRelative(root, path);
        let below_root = OwnedPathBuf.fromSlice("./");
        below_root.appendSlice(rel.slice());
        return _.joinPublicPathForProgram(public_root, public_root, below_root.slice());
    }

    /// Where the root directory lies below the folder of this executable, wherever it is installed.
    fn rootBesideExecutable(executable: []const u8): OwnedPathBuf? {
        const root_opt = _.root_from_executable;
        if (root_opt == null) return null;
        const parts: [3][]const u8 = [executable, "..", root_opt.?];
        return cpPathResolve(parts[0..3]);
    }

    fn knowsRootOnDisk(): bool {
        return _.root_below_working_directory != null;
    }

    /// The folder on disk that stands for the root directory of the build.
    fn rootOnDisk(working_directory: []const u8): OwnedPathBuf? {
        const root_opt = _.root_below_working_directory;
        if (root_opt == null) return null;
        const parts: [2][]const u8 = [working_directory, root_opt.?];
        return cpPathResolve(parts[0..2]);
    }

    fn setModuleLookup(*_, lookup: ModuleLookupFn) {
        std.debug.assert(_.module_lookup == null);
        _.module_lookup = lookup;
    }

    fn setTestOfPathStarts(*_, test_fn: TestOfPathStartFn) {
        std.debug.assert(_.test_of_path_starts == null);
        _.test_of_path_starts = test_fn;
    }

    fn setTestOfNamesLeftOutside(*_, test_fn: TestOfNamesLeftOutsideFn) {
        std.debug.assert(_.test_of_names_left_outside == null);
        _.test_of_names_left_outside = test_fn;
    }

    fn setModuleListing(*_, listing: ModuleListingFn) {
        std.debug.assert(_.module_listing == null);
        _.module_listing = listing;
    }

    fn setCommonStartOfSourcePaths(*_, move start: OwnedPathBuf?) {
        if (_.common_start_of_source_paths != null) {
            _.common_start_of_source_paths.?.~init();
            _.common_start_of_source_paths = null;
        }
        _.common_start_of_source_paths = move start;
        _.common_start_of_source_paths_set = true;
    }

    fn setFoldersAboveRootWithCode(*_, move folders: OwnedUsizeList) {
        _.folders_above_root_with_code.~init();
        _.folders_above_root_with_code = move folders;
        _.folders_above_root_with_code_set = true;
    }

    /// Code that the executable loads from disk finds a package where `bun run` finds it, on disk.
    fn leavesPackageToDisk(public_root: []const u8, source_dir: []const u8, specifier: []const u8): bool {
        return _.allows_code_from_disk && _.looksForPackageFromDisk(public_root, source_dir, specifier);
    }

    /// No compiled file lies in `source_dir` or below it: the build never asked what is found from there.
    fn looksForPackageFromDisk(public_root: []const u8, source_dir: []const u8, specifier: []const u8): bool {
        if (_.preserves_source_paths) return false;
        if (!cpIsPackagePath(specifier)) return false;
        if (!cpIsAbsolute(source_dir) || cpIsBunStandaloneFilePath(source_dir)) return false;
        const pub_opt = _.publicPathOfSource(public_root, source_dir);
        if (pub_opt == null) return true;
        const pub_path = pub_opt.?;
        return !_.holdsModuleBelow(pub_path.slice());
    }

    fn leavesOutside(source_dir: []const u8, specifier: []const u8): bool {
        if (test_fn := _.test_of_names_left_outside) {
            return test_fn(specifier, source_dir);
        }
        return false;
    }

    /// Calls `each` with the path of every compiled file below `directory`, with forward slashes.
    fn forEachModuleBelow(directory: []const u8, each: ModuleListingCallbackFn, user_ctx: *!?) {
        let start = OwnedPathBuf.fromSlice(directory);
        start.appendByte('/');
        _.forEachModuleStartingWith(move start, each, user_ctx);
    }

    fn forEachModuleStartingWith(move start_in: OwnedPathBuf, each: ModuleListingCallbackFn, user_ctx: *!?) {
        let start = move start_in;
        if (may_hold := _.test_of_path_starts) {
            if (!may_hold(start.slice())) return;
        }
        const listing_opt = _.module_listing;
        if (listing_opt == null) return;
        const listing = listing_opt.?;
        cpToNativeInPlace(*start);
        const adapter_ctx = ListingAdapterCtx{ user_cb: each, user_ctx: user_ctx };
        const raw_ctx: *!? = unsafe { @ptrCast(@constCast(&adapter_ctx)) };
        * = listing(start.slice(), &listingPortableAdapter, raw_ctx);
    }

    /// Whether the image may hold a module at `path` or below it.
    fn mayHoldModuleAtOrBelow(path_and_slash: []const u8): bool? {
        const lookup_opt = _.module_lookup;
        const may_hold_opt = _.test_of_path_starts;
        if (lookup_opt == null || may_hold_opt == null) return null;
        if (path_and_slash.len == 0 || path_and_slash[path_and_slash.len - 1] != '/') return null;
        const path = path_and_slash[0..path_and_slash.len - 1];
        const may_hold = may_hold_opt.?;
        const lookup = lookup_opt.?;
        return may_hold(path) && (may_hold(path_and_slash) || lookup(path) != null);
    }

    fn holdsModuleBelow(directory: []const u8): bool {
        let holds_one = false;
        const raw_ctx: *!? = unsafe { @ptrCast(&holds_one) };
        _.forEachModuleBelow(directory, &holdsOneCallback, raw_ctx);
        return holds_one;
    }

    /// `path` has forward slashes.
    fn holdsModuleAt(path: []const u8): bool {
        let ctx = HoldsExactCtx{ target: path, is_first: false };
        const raw_ctx: *!? = unsafe { @ptrCast(&ctx) };
        _.forEachModuleStartingWith(OwnedPathBuf.fromSlice(path), &holdsExactCallback, raw_ctx);
        return ctx.is_first;
    }

    fn entryPointByModulePath(path: []const u8): CompiledEntryPoint? {
        for (ep of _.entry_points.slice()) {
            if (compareSourcePaths(ep.module_path, path) == .eq) return ep;
        }
        return null;
    }

    /// The public path of the compiled module that `specifier` names when imported from `source_dir`.
    fn resolveModule(
        public_root: []const u8,
        source_dir: []const u8,
        specifier: []const u8,
        load_kind: LoadKind,
        search: ExtensionSearch,
    ): ([]const u8)? {
        const lookup_opt = _.module_lookup;
        if (lookup_opt == null) return null;
        let state = ImageLookupState.forImage(lookup_opt.?, _.test_of_path_starts);
        return _.resolveModuleAmong(*state, public_root, source_dir, specifier, load_kind, search);
    }

    fn resolveModuleAmong(
        lookup: *ImageLookupState,
        public_root: []const u8,
        source_dir: []const u8,
        specifier: []const u8,
        load_kind: LoadKind,
        search: ExtensionSearch,
    ): ([]const u8)? {
        if (_.preserves_source_paths) return null;
        const path_opt = _.joinPublicPathForProgram(public_root, source_dir, specifier);
        if (path_opt == null) return null;
        const path = path_opt.?;
        const how = HowNamed{
            names_directory: cpImportPathNamesDirectory(specifier),
            load_kind: load_kind,
        };
        return _.findFileOrDirectory(path.slice(), how, search, lookup);
    }

    /// Whether `bun run` finds under `specifier` a file that the executable does not hold.
    fn leadsOutside(
        public_root: []const u8,
        source_dir: []const u8,
        specifier: []const u8,
        load_kind: LoadKind,
    ): bool {
        if (_.preserves_source_paths) return false;
        const how = HowNamed{
            names_directory: cpImportPathNamesDirectory(specifier),
            load_kind: load_kind,
        };
        const path_opt = _.joinPublicPathForProgram(public_root, source_dir, specifier);
        if (path_opt == null) return false;
        const path = path_opt.?;
        return _.isMarkedAsLeadingOutside(path.slice(), how);
    }

    fn isMarkedAsLeadingOutside(path: []const u8, how: HowNamed): bool {
        if (_.package_names.isEmpty()) return false;
        const mark = if (how.names_directory) LEADS_OUTSIDE_AS_FOLDER else LEADS_OUTSIDE;
        let full = OwnedPathBuf.fromSlice(path);
        full.appendSlice(mark);
        return _.isHiddenName(full.slice(), how.load_kind);
    }

    /// Removes `..` steps that the next name undoes: `../app/note.txt` is `note.txt` in root `app`.
    fn cancelRootFolders(parts: []const []const u8): SliceViewList {
        let folders = SliceViewList.empty();
        cpSplitPathInto(_.root_folders_spelled, *folders);
        const folders_sl = folders.slice();
        let above = countLevelsAboveRoot(parts);
        let rest_start = above;
        while (above > 0 && folders_sl.len >= above && rest_start < parts.len) {
            const at = folders_sl.len - above;
            if (!std.mem.eql(u8, parts[rest_start], folders_sl[at])) break;
            above -= 1;
            rest_start += 1;
        }
        let out = SliceViewList.empty();
        out.reserve(above + (parts.len - rest_start));
        let i: usize = 0;
        while (i < above) : (i += 1) {
            out.push(parts[i]);
        }
        let j = rest_start;
        while (j < parts.len) : (j += 1) {
            out.push(parts[j]);
        }
        return move out;
    }

    /// `joinPublicPath` of a path that `node:fs` is given.
    fn joinPublicFilePath(public_root: []const u8, path: []const u8): OwnedPathBuf? {
        const levels = _.levels_above_root;
        const parts_opt = joinBelowPublicRoot(public_root, levels, public_root, path);
        if (parts_opt == null) return null;
        const parts = parts_opt.?;
        const canceled = _.cancelRootFolders(parts.slice());
        return spellPublicPath(public_root, levels, canceled.slice());
    }

    /// The compiled module that `specifier` names by going up out of the root directory and coming back.
    fn resolveModuleThroughRootFolders(
        public_root: []const u8,
        source_dir: []const u8,
        specifier: []const u8,
        load_kind: LoadKind,
        search: ExtensionSearch,
    ): ([]const u8)? {
        if (_.root_folders_spelled.len == 0) return null;
        const levels = _.levels_above_root;
        const parts_opt = joinBelowPublicRoot(public_root, levels, source_dir, specifier);
        if (parts_opt == null) return null;
        const parts = parts_opt.?;
        const parts_sl = parts.slice();
        const above = countLevelsAboveRoot(parts_sl);
        if (above == 0 || above * 2 > parts_sl.len) return null;
        let folders = SliceViewList.empty();
        cpSplitPathInto(_.root_folders_spelled, *folders);
        const folders_sl = folders.slice();
        if (folders_sl.len < above) return null;
        const spelled = folders_sl[folders_sl.len - above..folders_sl.len];
        let k: usize = 0;
        while (k < above) : (k += 1) {
            if (!std.mem.eql(u8, parts_sl[above + k], spelled[k])) return null;
        }
        let path = OwnedPathBuf.fromSlice(public_root);
        let idx = above * 2;
        while (idx < parts_sl.len) : (idx += 1) {
            if (idx > above * 2) path.appendByte('/');
            path.appendSlice(parts_sl[idx]);
        }
        const how = HowNamed{
            names_directory: cpImportPathNamesDirectory(specifier),
            load_kind: load_kind,
        };
        const lookup_opt = _.module_lookup;
        if (lookup_opt == null) return null;
        let state = ImageLookupState.forImage(lookup_opt.?, _.test_of_path_starts);
        return _.findFileOrDirectory(path.slice(), how, search, *state);
    }

    /// The public path of the compiled module whose source is the file on disk that `specifier` names.
    fn resolveModuleOnDisk(
        public_root: []const u8,
        source_dir: []const u8,
        specifier: []const u8,
        load_kind: LoadKind,
        search: ExtensionSearch,
    ): ([]const u8)? {
        const base: []const u8 = if (isRelativeSpecifier(specifier)) source_dir else specifier;
        if (!cpIsAbsolute(base) || cpIsBunStandaloneFilePath(base)) return null;
        const pair: [2][]const u8 = [source_dir, specifier];
        const file = cpPathResolve(pair[0..2]);
        const path_opt = _.publicPathOfSource(public_root, file.slice());
        if (path_opt == null) return null;
        const path = path_opt.?;
        const how = HowNamed{
            names_directory: cpImportPathNamesDirectory(specifier),
            load_kind: load_kind,
        };
        const lookup_opt = _.module_lookup;
        if (lookup_opt == null) return null;
        let state = ImageLookupState.forImage(lookup_opt.?, _.test_of_path_starts);
        return _.findFileOrDirectory(path.slice(), how, search, *state);
    }

    fn binarySearchPackageName(path: []const u8): usize? {
        const names = _.package_names.slice();
        let low: usize = 0;
        let high: usize = names.len;
        while (low < high) {
            const mid = low + (high - low) / 2;
            const ord = std.mem.order(u8, names[mid].path, path);
            if (ord == .lt) {
                low = mid + 1;
            } else if (ord == .gt) {
                high = mid;
            } else {
                return mid;
            }
        }
        return null;
    }

    fn binarySearchFurtherPackageName(path: []const u8): usize? {
        const further = _.further_package_names.slice();
        let low: usize = 0;
        let high: usize = further.len;
        while (low < high) {
            const mid = low + (high - low) / 2;
            const ord = std.mem.order(u8, further[mid].path, path);
            if (ord == .lt) {
                low = mid + 1;
            } else if (ord == .gt) {
                high = mid;
            } else {
                return mid;
            }
        }
        return null;
    }

    /// Result of `findPackageName`: `listed == false` means not present;
    /// `listed == true && target == null` means `Some(None)` (explicitly leads to no entry point).
    fn findPackageNameState(path: []const u8, load_kind: LoadKind): PackageNameLookup {
        const ep_sl = _.entry_points.slice();
        const pos_opt = _.binarySearchPackageName(path);
        let found_in_primary = false;
        if (pos := pos_opt) {
            found_in_primary = true;
            const item = _.package_names.slice()[pos];
            const idx_opt = if (load_kind == .Require) item.required else item.imported;
            if (idx := idx_opt) {
                return PackageNameLookup{ listed: true, target: ep_sl[usize(idx)].module_path };
            }
        }
        if (fpos := _.binarySearchFurtherPackageName(path)) {
            const fitem = _.further_package_names.slice()[fpos];
            const target = if (load_kind == .Require) fitem.required else fitem.imported;
            return PackageNameLookup{ listed: true, target: target };
        }
        if (found_in_primary) {
            return PackageNameLookup{ listed: true, target: null };
        }
        return PackageNameLookup{ listed: false, target: null };
    }

    fn findNameThatBuildFollowed(
        public_root: []const u8,
        source_dir: []const u8,
        specifier: []const u8,
        load_kind: LoadKind,
    ): ([]const u8)? {
        const folder_opt = _.joinPublicPathForProgram(public_root, source_dir, ".");
        if (folder_opt == null) return null;
        const folder = folder_opt.?;
        let key = OwnedPathBuf.fromSlice(folder.slice());
        key.appendSlice("//");
        key.appendSlice(specifier);
        const res = _.findPackageNameState(key.slice(), load_kind);
        return if (res.listed) res.target else null;
    }

    /// The order of `bun run`: file as spelled, with each extension, rewritten TS extension,
    /// then directory main file from `package.json`, then index file.
    fn findFileOrDirectory(
        path: []const u8,
        how: HowNamed,
        search: ExtensionSearch,
        lookup: *ImageLookupState,
    ): ([]const u8)? {
        if (_.isMarkedAsLeadingOutside(path, how)) return null;
        if (file := findFile(path, how.names_directory, search, lookup)) return file;
        let dir_key = OwnedPathBuf.fromSlice(path);
        dir_key.appendByte('/');
        const listed = _.findPackageNameState(dir_key.slice(), how.load_kind);
        if (listed.listed) return listed.target;
        const index_suffix: []const u8 = if (builtin.os.tag == .windows && cpContainsChar(path, '\\')) "\\index" else "/index";
        let index_stem = OwnedPathBuf.fromSlice(path);
        index_stem.appendSlice(index_suffix);
        return findWithExtensions(index_stem.slice(), search, lookup);
    }

    fn hidesOtherPaths(package: []const u8): bool {
        if (pos := _.binarySearchPackageName(package)) {
            if (_.package_names.slice()[pos].hides_other_paths) return true;
        }
        if (fpos := _.binarySearchFurtherPackageName(package)) {
            if (_.further_package_names.slice()[fpos].hides_other_paths) return true;
        }
        return false;
    }

    fn isHiddenName(path: []const u8, load_kind: LoadKind): bool {
        if (pos := _.binarySearchPackageName(path)) {
            const item = _.package_names.slice()[pos];
            return if (load_kind == .Require) item.is_hidden_from_require else item.is_hidden_from_import;
        }
        return false;
    }

    fn matchAndFindPathAlias(
        alias: CompiledPathAlias,
        folder: []const u8,
        matched: []const u8,
        public_root: []const u8,
        load_kind: LoadKind,
        search: ExtensionSearch,
        lookup: *ImageLookupState,
    ): ([]const u8)? {
        const matched_port = cpReplaceChar(matched, '\\', '/');
        let target = OwnedPathBuf.empty();
        if (pair := cpSplitAtStar(alias.target)) {
            target.appendSlice(pair.before);
            target.appendSlice(matched_port.slice());
            target.appendSlice(pair.after);
        } else {
            target.appendSlice(alias.target);
        }
        const how = HowNamed{
            names_directory: cpImportPathNamesDirectory(target.slice()),
            load_kind: load_kind,
        };
        const path_opt = _.joinPublicPathForProgram(public_root, folder, target.slice());
        if (path_opt == null) return null;
        const path = path_opt.?;
        return _.findFileOrDirectory(path.slice(), how, search, lookup);
    }

    /// What "paths" and "baseUrl" of the tsconfig.json that applies in `source_dir` map a bare `specifier` to.
    fn resolvePathAlias(
        lookup: *ImageLookupState,
        public_root: []const u8,
        source_dir_raw: []const u8,
        specifier: []const u8,
        load_kind: LoadKind,
        search: ExtensionSearch,
    ): ([]const u8)? {
        const source_dir = cpWithoutTrailingSep(source_dir_raw);
        const aliases_sl = _.path_aliases.slice();
        let best_folder: ([]const u8)? = null;
        for (alias of aliases_sl) {
            const applies = compareSourcePaths(source_dir, alias.folder) == .eq || isInDirectory(source_dir, alias.folder);
            if (!applies) continue;
            if (best_folder == null || alias.folder.len > best_folder.?.len) {
                best_folder = alias.folder;
            }
        }
        if (best_folder == null) return null;
        const folder = best_folder.?;
        // The build writes down no tsconfig.json of a package.
        let tail_segs = SliceViewList.empty();
        cpSplitPathInto(source_dir[folder.len..source_dir.len], *tail_segs);
        for (seg of tail_segs.slice()) {
            if (std.mem.eql(u8, seg, "node_modules")) return null;
        }
        // Exact match in "paths"
        for (alias of aliases_sl) {
            if (!std.mem.eql(u8, alias.folder, folder) || alias.kind != .Paths) continue;
            if (std.mem.eql(u8, alias.key, specifier)) {
                if (found := _.matchAndFindPathAlias(alias, folder, "", public_root, load_kind, search, lookup)) {
                    return found;
                }
            }
        }
        // Longest prefix before `*`, then longest suffix after `*`.
        let longest: SplitPair? = null;
        for (alias of aliases_sl) {
            if (!std.mem.eql(u8, alias.folder, folder) || alias.kind != .Paths) continue;
            if (pair := cpSplitAtStar(alias.key)) {
                const matches = specifier.len >= pair.before.len + pair.after.len
                    && std.mem.startsWith(u8, specifier, pair.before)
                    && std.mem.endsWith(u8, specifier, pair.after);
                if (!matches) continue;
                let is_better = false;
                if (prev := longest) {
                    if (pair.before.len > prev.before.len) {
                        is_better = true;
                    } else if (pair.before.len == prev.before.len && pair.after.len > prev.after.len) {
                        is_better = true;
                    }
                } else {
                    is_better = true;
                }
                if (is_better) {
                    longest = pair;
                }
            }
        }
        if (best_pair := longest) {
            const matched = specifier[best_pair.before.len..specifier.len - best_pair.after.len];
            for (alias of aliases_sl) {
                if (!std.mem.eql(u8, alias.folder, folder) || alias.kind != .Paths) continue;
                if (pair := cpSplitAtStar(alias.key)) {
                    if (std.mem.eql(u8, pair.before, best_pair.before) && std.mem.eql(u8, pair.after, best_pair.after)) {
                        if (found := _.matchAndFindPathAlias(alias, folder, matched, public_root, load_kind, search, lookup)) {
                            return found;
                        }
                    }
                }
            }
        }
        // BaseUrl aliases
        for (alias of aliases_sl) {
            if (!std.mem.eql(u8, alias.folder, folder) || alias.kind != .BaseUrl) continue;
            if (found := _.matchAndFindPathAlias(alias, folder, specifier, public_root, load_kind, search, lookup)) {
                return found;
            }
        }
        return null;
    }

    /// The public path of the compiled module that a bare `specifier` names when loaded from `source_dir`.
    fn resolvePackage(
        public_root: []const u8,
        source_dir: []const u8,
        specifier: []const u8,
        load_kind: LoadKind,
        search: ExtensionSearch,
    ): PackageLookup {
        const lookup_opt = _.module_lookup;
        if (lookup_opt == null) return .Unknown;
        let state = ImageLookupState.forImage(lookup_opt.?, _.test_of_path_starts);
        return _.resolvePackageAmong(*state, public_root, source_dir, specifier, load_kind, search);
    }

    fn countParentLevelsInPublicPath(public_root: []const u8, path: []const u8): usize {
        if (!std.mem.startsWith(u8, path, public_root)) return 0;
        let segs = SliceViewList.empty();
        cpSplitPathInto(path[public_root.len..path.len], *segs);
        let count: usize = 0;
        for (seg of segs.slice()) {
            if (std.mem.eql(u8, seg, PARENT_OF_ROOT)) {
                count += 1;
            } else {
                break;
            }
        }
        return count;
    }

    fn resolvePackageAmong(
        lookup: *ImageLookupState,
        public_root: []const u8,
        source_dir: []const u8,
        specifier: []const u8,
        load_kind: LoadKind,
        search: ExtensionSearch,
    ): PackageLookup {
        if (_.preserves_source_paths || specifier.len == 0 || !cpIsPackagePath(specifier) || !cpIsBunStandaloneFilePath(source_dir)) {
            return .Unknown;
        }
        if (alias_found := _.resolvePathAlias(lookup, public_root, source_dir, specifier, load_kind, search)) {
            return PackageLookup{ Found: alias_found };
        }
        const kind: CpImportKind = if (load_kind == .Require) .Require else .Stmt;
        const as_path_buf = cpPathInNodeModules(specifier, kind, .Code);
        const as_path = as_path_buf.slice();
        const how = HowNamed{
            names_directory: as_path.len > 0 && as_path[as_path.len - 1] == PATH_SEP,
            load_kind: load_kind,
        };
        const package_opt = findNameOfPackageWithExports(specifier);
        const levels = _.levels_above_root;
        const folders_opt = segmentsBelowPublicRoot(public_root, levels, source_dir, "");
        if (folders_opt == null) return .Unknown;
        let folders = folders_opt.?;

        let highest: usize = levels;
        for (name of _.package_names.slice()) {
            const c = _.countParentLevelsInPublicPath(public_root, name.path);
            if (c > highest) highest = c;
        }
        for (fname of _.further_package_names.slice()) {
            const c = _.countParentLevelsInPublicPath(public_root, fname.path);
            if (c > highest) highest = c;
        }

        while (true) {
            const last_is_nm = if (l := folders.last()) std.mem.eql(u8, l, "node_modules") else false;
            if (!last_is_nm) {
                let segments = folders.cloneList();
                segments.push("node_modules");
                let node_modules = spellPublicPath(public_root, levels, segments.slice());
                node_modules.appendByte('/');

                let spec_under_nm = OwnedPathBuf.fromSlice(node_modules.slice());
                spec_under_nm.appendSlice(specifier);
                if (_.isHiddenName(spec_under_nm.slice(), load_kind)) {
                    return .Hidden;
                }

                if (pkg := package_opt) {
                    let pkg_under_nm = OwnedPathBuf.fromSlice(node_modules.slice());
                    pkg_under_nm.appendSlice(pkg);
                    if (_.hidesOtherPaths(pkg_under_nm.slice())) {
                        const ends_with_slash = specifier.len > 0 && specifier[specifier.len - 1] == '/';
                        if (!ends_with_slash) {
                            const listed = _.findPackageNameState(spec_under_nm.slice(), load_kind);
                            if (listed.listed) {
                                if (target := listed.target) {
                                    return PackageLookup{ Found: target };
                                }
                                return .Unknown;
                            }
                        }
                        if (std.mem.eql(u8, specifier[pkg.len..specifier.len], "/package.json")) {
                            return .Unknown;
                        }
                        return .Hidden;
                    }
                }

                let as_path_segs = SliceViewList.empty();
                cpSplitPathInto(as_path, *as_path_segs);
                pushSegments(*segments, as_path_segs.slice());
                const path = spellPublicPath(public_root, levels, segments.slice());

                if (how.names_directory) {
                    let folder_key = OwnedPathBuf.fromSlice(path.slice());
                    folder_key.appendByte('/');
                    const folder_res = _.findPackageNameState(folder_key.slice(), load_kind);
                    if (folder_res.listed) {
                        if (target := folder_res.target) return PackageLookup{ Found: target };
                        return .Unknown;
                    }
                }
                const direct_res = _.findPackageNameState(path.slice(), load_kind);
                if (direct_res.listed) {
                    if (target := direct_res.target) return PackageLookup{ Found: target };
                    return .Unknown;
                }
                if (found := _.findFileOrDirectory(path.slice(), how, search, lookup)) {
                    return PackageLookup{ Found: found };
                }

                if (pkg := package_opt) {
                    let mark = OwnedPathBuf.fromSlice(node_modules.slice());
                    mark.appendSlice(pkg);
                    mark.appendSlice(ENDS_SEARCH);
                    const tail = specifier[pkg.len..specifier.len];
                    const is_name_of_pkg = tail.len == 0 || std.mem.eql(u8, tail, "/");
                    const ends_search = if (is_name_of_pkg && !_.allows_code_from_disk)
                        _.isHiddenName(mark.slice(), load_kind)
                    else
                        _.findPackageNameState(mark.slice(), load_kind).listed;
                    if (ends_search) return .Unknown;
                }
            }

            const up: [1][]const u8 = [".."];
            pushSegments(*folders, up[0..1]);
            if (countLevelsAboveRoot(folders.slice()) > highest) {
                return .Unknown;
            }
        }
    }

    /// In a program that runs in place: the compiled module at `path`, an absolute path.
    fn resolveModuleAtSourcePath(path: []const u8, how: HowNamed, search: ExtensionSearch): ([]const u8)? {
        if (!_.preserves_source_paths) return null;
        const lookup_opt = _.module_lookup;
        if (lookup_opt == null) return null;
        let state = ImageLookupState.forImage(lookup_opt.?, _.test_of_path_starts);
        return _.findFileOrDirectory(path, how, search, *state);
    }

    fn findEntryPointFile(
        lookup: *ImageLookupState,
        public_root: []const u8,
        specifier: []const u8,
        search: ExtensionSearch,
    ): ([]const u8)? {
        const names_directory = cpImportPathNamesDirectory(specifier);
        const path_opt = _.joinPublicPathForProgram(public_root, public_root, specifier);
        if (path_opt == null) {
            const written = cpToPortable(specifier);
            const res = _.findPackageNameState(written.slice(), .Import);
            return if (res.listed) res.target else null;
        }
        const path = path_opt.?;
        if (found := _.entryPointFromWorkingDirectory(public_root, specifier)) {
            return found.module_path;
        }
        const listed = _.findPackageNameState(path.slice(), .Import);
        if (listed.listed && !names_directory) {
            return listed.target;
        }
        return _.resolveModuleAmong(lookup, public_root, public_root, specifier, .Import, search);
    }

    /// The entry point that a Worker starts from when it is given `specifier`.
    fn resolveEntryPoint(public_root: []const u8, raw_specifier: []const u8, search: ExtensionSearch): CompiledEntryPoint? {
        const known_opt = _.publicPathOfSource(public_root, raw_specifier);
        const specifier: []const u8 = if (known_opt != null) known_opt.?.slice() else raw_specifier;
        let lookup = ImageLookupState.forEntryPoints(_.entry_points.slice());

        if (cpIsPackagePath(specifier)) {
            let below_nm = OwnedPathBuf.fromSlice("./node_modules/");
            below_nm.appendSlice(specifier);
            if (found := _.entryPointFromWorkingDirectory(public_root, below_nm.slice())) {
                return found;
            }
        }

        const pkg_res = _.resolvePackageAmong(*lookup, public_root, public_root, specifier, .Import, search);
        let module_opt: ([]const u8)? = null;
        switch (pkg_res) {
            .Found m => {
                module_opt = m;
            },
            .Hidden => {
                module_opt = null;
            },
            .Unknown => {
                if (cpIsPackagePath(specifier)) {
                    let dot_spec = OwnedPathBuf.fromSlice("./");
                    dot_spec.appendSlice(specifier);
                    module_opt = _.findEntryPointFile(*lookup, public_root, dot_spec.slice(), search);
                } else {
                    module_opt = _.findEntryPointFile(*lookup, public_root, specifier, search);
                }
            },
        }
        if (mod := module_opt) {
            return _.entryPointByModulePath(mod);
        }
        return null;
    }

    /// The entry point that the build found under `specifier`, a relative path, from the folder where it ran.
    fn entryPointFromWorkingDirectory(public_root: []const u8, specifier: []const u8): CompiledEntryPoint? {
        if (!isRelativeSpecifier(specifier) || cpImportPathNamesDirectory(specifier)) return null;
        const levels = _.levels_above_root;
        const segs_opt = joinBelowPublicRoot(public_root, levels, public_root, specifier);
        if (segs_opt == null) return null;
        const segs = segs_opt.?;
        let name = OwnedPathBuf.fromSlice("./");
        const sl = segs.slice();
        let i: usize = 0;
        while (i < sl.len) : (i += 1) {
            if (i > 0) name.appendByte('/');
            name.appendSlice(sl[i]);
        }
        const res = _.findPackageNameState(name.slice(), .Import);
        if (!res.listed || res.target == null) return null;
        return _.entryPointByModulePath(res.target.?);
    }

    fn entryPointBySourcePath(path: []const u8): CompiledEntryPoint? {
        const order = _.source_path_order.slice();
        const eps = _.entry_points.slice();
        let low: usize = 0;
        let high: usize = order.len;
        while (low < high) {
            const mid = low + (high - low) / 2;
            const ep = eps[usize(order[mid])];
            const ord = compareSourcePaths(ep.source_path, path);
            if (ord == .lt) {
                low = mid + 1;
            } else if (ord == .gt) {
                high = mid;
            } else {
                return ep;
            }
        }
        return null;
    }

    fn entryPointByFileIndex(file_index: u32): CompiledEntryPoint? {
        const eps = _.entry_points.slice();
        let low: usize = 0;
        let high: usize = eps.len;
        while (low < high) {
            const mid = low + (high - low) / 2;
            if (eps[mid].file_index < file_index) {
                low = mid + 1;
            } else if (eps[mid].file_index > file_index) {
                high = mid;
            } else {
                return eps[mid];
            }
        }
        return null;
    }

    /// The entry points at any depth under `directory` (no trailing separator), ascending by source path.
    fn entryPointsInDirectory(directory: []const u8): OwnedEntryPointList {
        const order = _.source_path_order.slice();
        const eps = _.entry_points.slice();
        let low: usize = 0;
        let high: usize = order.len;
        while (low < high) {
            const mid = low + (high - low) / 2;
            const ep = eps[usize(order[mid])];
            if (sortsBeforeDirectoryContents(ep.source_path, directory)) {
                low = mid + 1;
            } else {
                high = mid;
            }
        }
        let out = OwnedEntryPointList.empty();
        let i = low;
        while (i < order.len) : (i += 1) {
            const ep = eps[usize(order[i])];
            if (!isInDirectory(ep.source_path, directory)) break;
            out.push(ep);
        }
        return move out;
    }

    ~init() {
        _.entry_points.~init();
        _.source_path_order.~init();
        _.package_names.~init();
        _.path_aliases.~init();
        _.further_package_names.~init();
        if (_.common_start_of_source_paths != null) {
            _.common_start_of_source_paths.?.~init();
            _.common_start_of_source_paths = null;
        }
        _.folders_above_root_with_code.~init();
    }
}

struct PackageNameLookup {
    listed: bool,
    target: ([]const u8)?,
}

// ============================================================================
// Unit Tests (migrated from Rust `mod tests`)
// ============================================================================

const TEST_ROOT: []const u8 = "/$bunfs/root/";

const TEST_MODULES: [10][]const u8 = [
    "/$bunfs/root/lib.cjs",
    "/$bunfs/root/both.ts",
    "/$bunfs/root/both.js",
    "/$bunfs/root/typed.ts",
    "/$bunfs/root/module.mts",
    "/$bunfs/root/index.js",
    "/$bunfs/root/plugins/index.ts",
    "/$bunfs/root/plugins/first.js",
    "/$bunfs/_.._/_.._/shared/util.js",
    "/$bunfs/root/plugins.js",
];

const TEST_REWRITE_JS: [3][]const u8 = [".ts", ".tsx", ".mts"];
const TEST_REWRITE_MJS: [1][]const u8 = [".mts"];
const TEST_EXT_TS_JS_CJS: [3][]const u8 = [".ts", ".js", ".cjs"];
const TEST_EXT_JS: [1][]const u8 = [".js"];
const TEST_EXT_JS_CJS: [2][]const u8 = [".js", ".cjs"];

fn testFindModule(path: []const u8): ([]const u8)? { for (m of TEST_MODULES) { if (std.mem.eql(u8, m, path)) return m; } return null; }
fn testMayHoldModule(start: []const u8): bool { for (m of TEST_MODULES) { if (std.mem.startsWith(u8, m, start)) return true; } return false; }
fn testRewriteExt(extension: []const u8, path: []const u8): []const []const u8 {
    * = path;
    if (std.mem.eql(u8, extension, ".js")) return TEST_REWRITE_JS[0..3];
    if (std.mem.eql(u8, extension, ".mjs")) return TEST_REWRITE_MJS[0..1];
    return [];
}
let test_lookup_counter: usize = 0;
fn testCountAndFindModule(path: []const u8): ([]const u8)? { test_lookup_counter += 1; return testFindModule(path); }
fn testResolveIn(program: CompiledProgram, source_dir: []const u8, specifier: []const u8): ([]const u8)? {
    const search = ExtensionSearch{ extensions: TEST_EXT_TS_JS_CJS[0..3], extra_extensions: [], rewritten_extensions: &testRewriteExt };
    return program.resolveModule(TEST_ROOT, source_dir, specifier, .Require, search);
}
fn testProgramWithLookup(preserves_source_paths: bool): CompiledProgram {
    let prog = CompiledProgram.init("image", null, OwnedEntryPointList.empty(), OwnedU32List.empty(), preserves_source_paths);
    prog.setModuleLookup(&testFindModule);
    prog.setTestOfPathStarts(&testMayHoldModule);
    prog.levels_above_root = 2;
    return move prog;
}
fn testResolve(source_dir: []const u8, specifier: []const u8): ([]const u8)? { const prog = testProgramWithLookup(false); return testResolveIn(prog, source_dir, specifier); }
fn testExpectOptStr(actual: ([]const u8)?, expected: ([]const u8)?) { if (expected == null) { std.debug.assert(actual == null); } else { std.debug.assert(actual != null && std.mem.eql(u8, actual.?, expected.?)); } }
fn testExpectOptOwnedStr(actual: OwnedPathBuf?, expected: ([]const u8)?) { if (expected == null) { std.debug.assert(actual == null); } else { std.debug.assert(actual != null && std.mem.eql(u8, actual.?.slice(), expected.?)); } }
fn testExpectOptU32(actual: u32?, expected: u32?) { if (expected == null) { std.debug.assert(actual == null); } else { std.debug.assert(actual != null && actual.? == expected.?); } }
fn testMakeOrderProgram(order: [3]u32): CompiledProgram {
    const eps: [3]CompiledEntryPoint = [
        CompiledEntryPoint{ file_index: 0, module_id: 12, source_path: "/a/c/d.ts", module_path: "/a/c/d.ts" },
        CompiledEntryPoint{ file_index: 1, module_id: 11, source_path: "/ab/e.ts", module_path: "/ab/e.ts" },
        CompiledEntryPoint{ file_index: 2, module_id: 10, source_path: "/a/b.ts", module_path: "/a/b.ts" },
    ];
    return CompiledProgram.init("image", null, OwnedEntryPointList.fromSlice(eps[0..3]), OwnedU32List.fromSlice(order[0..3]), false);
}

pub fn testFoldersAboveAPathUpToAFolder() {
    const r1 = foldersUpTo("data/a.json", "data".len);
    std.debug.assert(r1.len() == 1 && std.mem.eql(u8, r1.slice()[0], "data"));

    const r2 = foldersUpTo("data/x/y/a.json", "data".len);
    std.debug.assert(r2.len() == 3);
    std.debug.assert(std.mem.eql(u8, r2.slice()[0], "data/x/y"));
    std.debug.assert(std.mem.eql(u8, r2.slice()[1], "data/x"));
    std.debug.assert(std.mem.eql(u8, r2.slice()[2], "data"));

    const r3 = foldersUpTo("a/b/c.json", "a/b".len);
    std.debug.assert(r3.len() == 1 && std.mem.eql(u8, r3.slice()[0], "a/b"));

    const r4 = foldersUpTo("a.json", 0);
    std.debug.assert(r4.isEmpty());
}

pub fn testEntryPointLookup() {
    const order: [3]u32 = [2, 0, 1];
    const prog = testMakeOrderProgram(order);

    const f1 = prog.entryPointBySourcePath("/a/b.ts");
    testExpectOptU32(if (v := f1) v.module_id else null, 10);
    const f2 = prog.entryPointBySourcePath("/ab/e.ts");
    testExpectOptU32(if (v := f2) v.module_id else null, 11);
    const f3 = prog.entryPointBySourcePath("/a/c/d.ts");
    testExpectOptU32(if (v := f3) v.module_id else null, 12);
    std.debug.assert(prog.entryPointBySourcePath("/a/c") == null);
    std.debug.assert(prog.entryPointBySourcePath("/a/b.tsx") == null);
    std.debug.assert(prog.entryPointBySourcePath("") == null);

    const i0 = prog.entryPointByFileIndex(0);
    testExpectOptU32(if (v := i0) v.module_id else null, 12);
    const i2 = prog.entryPointByFileIndex(2);
    testExpectOptU32(if (v := i2) v.module_id else null, 10);
    std.debug.assert(prog.entryPointByFileIndex(3) == null);
}

pub fn testDirectoryLookup() {
    const order: [3]u32 = [2, 0, 1];
    const prog = testMakeOrderProgram(order);

    const d_a = prog.entryPointsInDirectory("/a");
    std.debug.assert(d_a.len() == 2);
    std.debug.assert(std.mem.eql(u8, d_a.slice()[0].source_path, "/a/b.ts"));
    std.debug.assert(std.mem.eql(u8, d_a.slice()[1].source_path, "/a/c/d.ts"));

    const d_ac = prog.entryPointsInDirectory("/a/c");
    std.debug.assert(d_ac.len() == 1 && std.mem.eql(u8, d_ac.slice()[0].source_path, "/a/c/d.ts"));

    const d_ab = prog.entryPointsInDirectory("/ab");
    std.debug.assert(d_ab.len() == 1 && std.mem.eql(u8, d_ab.slice()[0].source_path, "/ab/e.ts"));

    const d_empty = prog.entryPointsInDirectory("");
    std.debug.assert(d_empty.len() == 3);

    const empty_dirs: [5][]const u8 = ["/a/b.ts", "/a/", "/aa", "/b", "/"];
    for (dir of empty_dirs) {
        const res = prog.entryPointsInDirectory(dir);
        std.debug.assert(res.isEmpty());
    }
}

pub fn testNonPermutationOrder() {
    const order: [3]u32 = [1, 1, 1];
    const prog = testMakeOrderProgram(order);
    std.debug.assert(prog.entryPointBySourcePath("/ab/e.ts") != null);
    std.debug.assert(prog.entryPointBySourcePath("/a/b.ts") == null);
    const in_a = prog.entryPointsInDirectory("/a");
    std.debug.assert(in_a.isEmpty());
}

pub fn testSeparatorComparison() {
    const eq_sep = compareSourcePaths("a\\b", "a/b") == .eq;
    std.debug.assert(eq_sep == (builtin.os.tag == .windows));
    std.debug.assert(compareSourcePaths("/a", "/a/b") == .lt);
    std.debug.assert(compareSourcePaths("/a/b", "/a.b") == .gt);
}

pub fn testFileThatImageLacksLookedForOnce() {
    test_lookup_counter = 0;
    let prog = CompiledProgram.init("image", null, OwnedEntryPointList.empty(), OwnedU32List.empty(), false);
    prog.setModuleLookup(&testCountAndFindModule);
    prog.setTestOfPathStarts(&testMayHoldModule);
    testExpectOptStr(testResolveIn(prog, TEST_ROOT, "./absent"), null);
    testExpectOptStr(testResolveIn(prog, TEST_ROOT, "./absent.js"), null);
    std.debug.assert(test_lookup_counter == 2);
    testExpectOptStr(testResolveIn(prog, TEST_ROOT, "./plugins"), TEST_MODULES[9]);
    testExpectOptStr(testResolveIn(prog, TEST_ROOT, "./typed.js"), TEST_MODULES[3]);
}

pub fn testFileOnDiskNamesCompiledFileByPath() {
    let prog = testProgramWithLookup(false);
    prog.withRootOnBuildMachine("/work/app/src");
    const search = ExtensionSearch{
        extensions: TEST_EXT_TS_JS_CJS[0..3],
        extra_extensions: [],
        rewritten_extensions: &testRewriteExt,
    };
    testExpectOptStr(prog.resolveModuleOnDisk(TEST_ROOT, "/work/app/test/", "../src/plugins.js", .Import, search), TEST_MODULES[9]);
    testExpectOptStr(prog.resolveModuleOnDisk(TEST_ROOT, "/work/app/test/", "../src/plugins", .Import, search), TEST_MODULES[9]);
    testExpectOptStr(prog.resolveModuleOnDisk(TEST_ROOT, "/elsewhere/", "/work/app/src/plugins.js", .Import, search), TEST_MODULES[9]);
    testExpectOptStr(prog.resolveModuleOnDisk(TEST_ROOT, TEST_ROOT, "/work/app/src/plugins.js", .Import, search), TEST_MODULES[9]);
    testExpectOptStr(prog.resolveModuleOnDisk(TEST_ROOT, "/work/app/test/", "../shared/util.js", .Import, search), TEST_MODULES[8]);
    testExpectOptStr(prog.resolveModuleOnDisk(TEST_ROOT, "/work/app/test/", "./plugins.js", .Import, search), null);
    testExpectOptStr(prog.resolveModuleOnDisk(TEST_ROOT, "/work/other/src/", "./plugins.js", .Import, search), null);
    testExpectOptStr(prog.resolveModuleOnDisk(TEST_ROOT, "/work/app/test/", "plugins.js", .Import, search), null);
    testExpectOptStr(prog.resolveModuleOnDisk(TEST_ROOT, TEST_ROOT, "./absent.js", .Import, search), null);
    const plain = testProgramWithLookup(false);
    std.debug.assert(!plain.knowsRootOnDisk());
}

pub fn testBuildMachineAndExecutablePaths() {
    let prog = testProgramWithLookup(false);
    prog.withRootOnBuildMachine("/work/app");
    const src_paths: [4][]const u8 = [
        "/work/app",
        "/work/app/main.js",
        "/work/app/lib/a.cjs",
        "/work/shared/util.js",
    ];
    const pub_paths: [4][]const u8 = [
        "/$bunfs/root",
        "/$bunfs/root/main.js",
        "/$bunfs/root/lib/a.cjs",
        "/$bunfs/_.._/_.._/shared/util.js",
    ];
    let i: usize = 0;
    while (i < 4) : (i += 1) {
        testExpectOptOwnedStr(prog.publicPathOfSource(TEST_ROOT, src_paths[i]), pub_paths[i]);
        testExpectOptOwnedStr(prog.sourcePathOfPublic(TEST_ROOT, pub_paths[i]), src_paths[i]);
    }
    std.debug.assert(prog.publicPathOfSource(TEST_ROOT, "./main.js") == null);
    std.debug.assert(prog.publicPathOfSource(TEST_ROOT, "/$bunfs/root/main.js") == null);
    std.debug.assert(prog.sourcePathOfPublic(TEST_ROOT, "/work/app/main.js") == null);

    const without_root = testProgramWithLookup(false);
    std.debug.assert(without_root.publicPathOfSource(TEST_ROOT, "/work/app/main.js") == null);
    std.debug.assert(without_root.sourcePathOfPublic(TEST_ROOT, "/$bunfs/root/main.js") == null);
}

pub fn testPathAsSpelled() {
    testExpectOptStr(testResolve(TEST_ROOT, "./lib.cjs"), TEST_MODULES[0]);
    testExpectOptStr(testResolve("/$bunfs/root", "./lib.cjs"), TEST_MODULES[0]);
    testExpectOptStr(testResolve("/$bunfs/root/plugins/", "../lib.cjs"), TEST_MODULES[0]);
    testExpectOptStr(testResolve(TEST_ROOT, "./plugins/../lib.cjs"), TEST_MODULES[0]);
    testExpectOptStr(testResolve(TEST_ROOT, "./plugins//./first.js"), TEST_MODULES[7]);
    testExpectOptStr(testResolve("/elsewhere/", "/$bunfs/root/lib.cjs"), TEST_MODULES[0]);
    testExpectOptStr(testResolve(TEST_ROOT, "/$bunfs/root/plugins/../lib.cjs"), TEST_MODULES[0]);
    testExpectOptStr(testResolve(TEST_ROOT, "./lib.cjs/"), TEST_MODULES[0]);
}

pub fn testPathOnDiskNamesNoModule() {
    testExpectOptStr(testResolve("/project/app/", "./lib.cjs"), null);
    testExpectOptStr(testResolve(TEST_ROOT, "/project/app/lib.cjs"), null);
    testExpectOptStr(testResolve("/elsewhere/", "/project/app/../app/plugins"), null);
    testExpectOptStr(testResolve("/", "./lib.cjs"), null);
}

pub fn testEntryPointFoundByModulePath() {
    const eps: [2]CompiledEntryPoint = [
        CompiledEntryPoint{ file_index: 0, module_id: 0, source_path: "/project/lib/a.ts", module_path: "/$bunfs/_.._/_.._/lib/a.ts" },
        CompiledEntryPoint{ file_index: 1, module_id: 1, source_path: "/project/app/x/b.ts", module_path: "/$bunfs/root/x/b.ts" },
    ];
    const order: [2]u32 = [1, 0];
    const prog = CompiledProgram.init(
        "image",
        null,
        OwnedEntryPointList.fromSlice(eps[0..2]),
        OwnedU32List.fromSlice(order[0..2]),
        false,
    );
    const found = prog.entryPointByModulePath("/$bunfs/root/x/b.ts");
    testExpectOptU32(if (v := found) v.file_index else null, 1);
    std.debug.assert(prog.entryPointByModulePath("/$bunfs/root/x/b.js") == null);
}

pub fn testExtensionsInOrder() {
    testExpectOptStr(testResolve(TEST_ROOT, "./lib"), TEST_MODULES[0]);
    testExpectOptStr(testResolve(TEST_ROOT, "./both"), TEST_MODULES[1]);
    testExpectOptStr(testResolve(TEST_ROOT, "./both.js"), TEST_MODULES[2]);
}

pub fn testWrittenJsExtensionNamesTsFile() {
    testExpectOptStr(testResolve(TEST_ROOT, "./typed.js"), TEST_MODULES[3]);
    testExpectOptStr(testResolve(TEST_ROOT, "./module.js"), TEST_MODULES[4]);
    testExpectOptStr(testResolve(TEST_ROOT, "./module.mjs"), TEST_MODULES[4]);
    testExpectOptStr(testResolve(TEST_ROOT, "./typed.mjs"), null);
    testExpectOptStr(testResolve(TEST_ROOT, "./lib.js"), null);
}

pub fn testIndexFileOfDirectory() {
    testExpectOptStr(testResolve(TEST_ROOT, "./plugins"), TEST_MODULES[9]);
    const dirs: [6][]const u8 = [
        "./plugins/",
        "./plugins//",
        "./plugins/.",
        "./plugins/./",
        "./plugins/first/..",
        "/$bunfs/root/plugins/",
    ];
    for (d of dirs) {
        testExpectOptStr(testResolve(TEST_ROOT, d), TEST_MODULES[6]);
    }
    const win_plug: ([]const u8)? = if (builtin.os.tag == .windows) TEST_MODULES[6] else null;
    const win_first: ([]const u8)? = if (builtin.os.tag == .windows) TEST_MODULES[7] else null;
    testExpectOptStr(testResolve(TEST_ROOT, "./plugins\\"), win_plug);
    testExpectOptStr(testResolve(TEST_ROOT, "./plugins\\first.js"), win_first);
    testExpectOptStr(testResolve(TEST_ROOT, "./typed/"), null);
    testExpectOptStr(testResolve(TEST_ROOT, "./typed.js/"), TEST_MODULES[3]);
    testExpectOptStr(testResolve("/$bunfs/root/plugins/", "."), TEST_MODULES[6]);
    testExpectOptStr(testResolve("/$bunfs/root/plugins/", ".."), TEST_MODULES[5]);
    testExpectOptStr(testResolve(TEST_ROOT, "./"), TEST_MODULES[5]);
}

pub fn testPathAboveRootDirectory() {
    testExpectOptStr(testResolve(TEST_ROOT, "../shared/util.js"), TEST_MODULES[8]);
    testExpectOptStr(testResolve("/$bunfs/root/plugins/", "../../shared/util"), TEST_MODULES[8]);
    testExpectOptStr(testResolve("/$bunfs/_.._/_.._/shared/", "./util.js"), TEST_MODULES[8]);
    testExpectOptStr(testResolve("/$bunfs/_.._/_.._/other/", "../shared/util.js"), TEST_MODULES[8]);
    testExpectOptStr(testResolve("/$bunfs/_.._/_.._/shared/", "../../shared/util.js"), null);
}

pub fn testPathJoinedAboveRootDirectory() {
    testExpectOptStr(testResolve(TEST_ROOT, "/$bunfs/shared/util.js"), TEST_MODULES[8]);
    testExpectOptStr(testResolve("/$bunfs/_.._/_.._/other/", "/$bunfs/_.._/_.._/shared/util.js"), TEST_MODULES[8]);
    testExpectOptStr(testResolve("/$bunfs/_.._/_.._/other/", "/$bunfs/shared/util.js"), null);

    const spelled_list: [3][]const u8 = [
        "/$bunfs//shared/util.js",
        "/$bunfs/./shared/util.js",
        "/$bunfs/.//shared/util.js",
    ];
    for (sp of spelled_list) {
        testExpectOptStr(testResolve("/$bunfs/_.._/_.._/other/", sp), null);
        testExpectOptStr(testResolve(TEST_ROOT, sp), TEST_MODULES[8]);
    }
    testExpectOptStr(testResolve("/$bunfs/_.._/_.._/other/", "/$bunfs/root/lib.cjs"), TEST_MODULES[0]);
    testExpectOptStr(testResolve(TEST_ROOT, "/$bunfs/_.._/lib.cjs"), null);
    testExpectOptStr(testResolve(TEST_ROOT, "/$bunfs/_.._/shared/util.js"), null);
    testExpectOptStr(testResolve(TEST_ROOT, "/$bunfs/_.._/_.._/_.._/lib.cjs"), TEST_MODULES[0]);

    const own_list: [3][]const u8 = [
        "/$bunfs//root/lib.cjs",
        "/$bunfs/./root/lib.cjs",
        "/$bunfs/.//root//lib.cjs",
    ];
    for (o of own_list) {
        testExpectOptStr(testResolve(TEST_ROOT, o), TEST_MODULES[0]);
        testExpectOptStr(testResolve("/$bunfs/_.._/_.._/other/", o), TEST_MODULES[0]);
    }

    const above_list: [3][]const u8 = [
        "/$bunfs//_.._/_.._/shared/util.js",
        "/$bunfs/_.._//_.._/shared/util.js",
        "/$bunfs/./_.._/./_.._/shared/util.js",
    ];
    for (a of above_list) {
        testExpectOptStr(testResolve(TEST_ROOT, a), TEST_MODULES[8]);
    }

    testExpectOptStr(testResolve(TEST_ROOT, "/$bunfs/root/_.._/shared/util.js"), null);
    let nothing_above = testProgramWithLookup(false);
    nothing_above.withLevelsAboveRoot(0);
    testExpectOptStr(testResolveIn(nothing_above, TEST_ROOT, "/$bunfs/_.._/lib.cjs"), null);
}

pub fn testImporterDirectoriesDeepestFirst() {
    const d0 = directoriesOfImporter(TEST_ROOT, 2, TEST_ROOT, "/work/");
    std.debug.assert(d0.isEmpty());
    const d1 = directoriesOfImporter(TEST_ROOT, 2, "/elsewhere/lib/", "/work/");
    std.debug.assert(d1.isEmpty());

    const d2 = directoriesOfImporter(TEST_ROOT, 2, "/$bunfs/root/lib/", "/work/");
    std.debug.assert(d2.len() == 1 && std.mem.eql(u8, d2.slice()[0].slice(), "/work/lib"));

    const d3 = directoriesOfImporter(TEST_ROOT, 2, "/$bunfs/root/lib/deep/", "/work/");
    std.debug.assert(d3.len() == 2);
    std.debug.assert(std.mem.eql(u8, d3.slice()[0].slice(), "/work/lib/deep"));
    std.debug.assert(std.mem.eql(u8, d3.slice()[1].slice(), "/work/lib"));

    const d4 = directoriesOfImporter(TEST_ROOT, 2, "/$bunfs/_.._/_.._/shared/", "/work/");
    std.debug.assert(d4.len() == 2);
    std.debug.assert(std.mem.eql(u8, d4.slice()[0].slice(), "/shared"));
    std.debug.assert(std.mem.eql(u8, d4.slice()[1].slice(), "/"));

    let too_long = OwnedPathBuf.fromSlice(TEST_ROOT);
    let rep: usize = 0;
    while (rep < MAX_PATH_BYTES) : (rep += 1) {
        too_long.appendSlice("a/");
    }
    const d5 = directoriesOfImporter(TEST_ROOT, 2, too_long.slice(), "/work/");
    std.debug.assert(d5.len() < MAX_PATH_BYTES / 2);
}

pub fn testModuleMisses() {
    testExpectOptStr(testResolve(TEST_ROOT, "./absent.js"), null);
    testExpectOptStr(testResolve(TEST_ROOT, "lib.cjs"), null);
    testExpectOptStr(testResolve(TEST_ROOT, ".lib.cjs"), null);
    testExpectOptStr(testResolve(TEST_ROOT, "/project/lib.cjs"), null);
    testExpectOptStr(testResolve("project/app/", "./lib.cjs"), null);
    testExpectOptStr(testResolve("/$bunfs/other/", "./lib.cjs"), null);
}

// --- Path Aliases Tests ---

const TEST_ALIAS_FILES: [7][]const u8 = [
    "/$bunfs/root/aliased/job.js",
    "/$bunfs/root/aliased/folder/index.js",
    "/$bunfs/root/aliased/special/job.js",
    "/$bunfs/root/second/only-here.js",
    "/$bunfs/root/src/task.js",
    "/$bunfs/root/inner/own/job.js",
    "/$bunfs/root/node_modules/@lib/installed.js",
];

fn testFindAliasFile(path: []const u8): ([]const u8)? {
    for (f of TEST_ALIAS_FILES) {
        if (std.mem.eql(u8, f, path)) return f;
    }
    return null;
}

fn testAliasResolveWith(program: CompiledProgram, source_dir: []const u8, specifier: []const u8): PackageLookup {
    const search = ExtensionSearch{
        extensions: TEST_EXT_JS[0..1],
        extra_extensions: [],
        rewritten_extensions: &testRewriteExt,
    };
    return program.resolvePackage(TEST_ROOT, source_dir, specifier, .Require, search);
}

fn testMakeAliasProgram(): CompiledProgram {
    const aliases: [8]CompiledPathAlias = [
        CompiledPathAlias{ folder: "/$bunfs/root", key: "@lib/*", target: "./aliased/*", kind: .Paths },
        CompiledPathAlias{ folder: "/$bunfs/root", key: "@lib/*", target: "./second/*", kind: .Paths },
        CompiledPathAlias{ folder: "/$bunfs/root", key: "@lib/s*", target: "./aliased/special/*", kind: .Paths },
        CompiledPathAlias{ folder: "/$bunfs/root", key: "exact", target: "./aliased/job.js", kind: .Paths },
        CompiledPathAlias{ folder: "/$bunfs/root", key: "*", target: "./src/*", kind: .BaseUrl },
        CompiledPathAlias{ folder: "/$bunfs/root/inner", key: "@lib/*", target: "./own/*", kind: .Paths },
        CompiledPathAlias{ folder: "/$bunfs/root/inner", key: "up/*", target: "../aliased/*", kind: .Paths },
        CompiledPathAlias{ folder: "/$bunfs/root/plain", key: "", target: "", kind: .Paths },
    ];
    let prog = CompiledProgram.init("image", null, OwnedEntryPointList.empty(), OwnedU32List.empty(), false);
    prog.withPathAliases(OwnedPathAliasList.fromSlice(aliases[0..8]));
    prog.setModuleLookup(&testFindAliasFile);
    return move prog;
}

pub fn testPathAliasesSuite() {
    const prog = testMakeAliasProgram();
    const specs1: [3][]const u8 = ["@lib/job", "@lib/job.js", "exact"];
    for (s of specs1) {
        std.debug.assert(testAliasResolveWith(prog, TEST_ROOT, s).eql(PackageLookup{ Found: TEST_ALIAS_FILES[0] }));
    }
    const specs2: [3][]const u8 = ["@lib/folder", "@lib/folder/", "@lib/folder/index"];
    for (s of specs2) {
        std.debug.assert(testAliasResolveWith(prog, "/$bunfs/root/lib/deep/", s).eql(PackageLookup{ Found: TEST_ALIAS_FILES[1] }));
    }
    std.debug.assert(testAliasResolveWith(prog, TEST_ROOT, "@lib/only-here").eql(PackageLookup{ Found: TEST_ALIAS_FILES[3] }));
    std.debug.assert(testAliasResolveWith(prog, TEST_ROOT, "@lib/sjob").eql(PackageLookup{ Found: TEST_ALIAS_FILES[2] }));
    std.debug.assert(testAliasResolveWith(prog, TEST_ROOT, "@lib/second").eql(.Unknown));
    std.debug.assert(testAliasResolveWith(prog, TEST_ROOT, "task").eql(PackageLookup{ Found: TEST_ALIAS_FILES[4] }));
    std.debug.assert(testAliasResolveWith(prog, TEST_ROOT, "@lib/installed").eql(PackageLookup{ Found: TEST_ALIAS_FILES[6] }));
    std.debug.assert(testAliasResolveWith(prog, TEST_ROOT, "@lib/missing").eql(.Unknown));
    std.debug.assert(testAliasResolveWith(prog, "/$bunfs/root/inner/", "@lib/job").eql(PackageLookup{ Found: TEST_ALIAS_FILES[5] }));
    std.debug.assert(testAliasResolveWith(prog, "/$bunfs/root/inner/deep/", "up/job").eql(PackageLookup{ Found: TEST_ALIAS_FILES[0] }));
    std.debug.assert(testAliasResolveWith(prog, "/$bunfs/root/inner/", "exact").eql(.Unknown));
    std.debug.assert(testAliasResolveWith(prog, "/$bunfs/root/plain/", "@lib/job").eql(.Unknown));
    std.debug.assert(testAliasResolveWith(prog, "/$bunfs/root/innermost/", "@lib/job").eql(PackageLookup{ Found: TEST_ALIAS_FILES[0] }));
    std.debug.assert(testAliasResolveWith(prog, "/$bunfs/root/node_modules/package/", "@lib/job").eql(.Unknown));
}

// --- Package Names Tests ---

const TEST_PKG_FILES: [9][]const u8 = [
    "/$bunfs/root/main.js",
    "/$bunfs/root/node_modules/driver/lib/entry.js",
    "/$bunfs/root/node_modules/driver/lib/extra.js",
    "/$bunfs/root/node_modules/both/es.mjs",
    "/$bunfs/root/node_modules/both/common.cjs",
    "/$bunfs/root/node_modules/orm/node_modules/driver/own.js",
    "/$bunfs/root/node_modules/@scope/closed/lib/feature.js",
    "/$bunfs/root/node_modules/@scope/closed/lib/inner.js",
    "/$bunfs/root/node_modules/orm/index.js",
];

const TEST_HIDDEN_FROM_REQ: [3][]const u8 = [
    "/$bunfs/root/node_modules/driver/lib/absent.js",
    "/$bunfs/root/node_modules/orm/index.js",
    "/$bunfs/root/held/node_modules/driver//",
];

fn testFindPkgFile(path: []const u8): ([]const u8)? {
    for (f of TEST_PKG_FILES) {
        if (std.mem.eql(u8, f, path)) return f;
    }
    return null;
}

fn testMayHoldPkgFile(start: []const u8): bool {
    for (f of TEST_PKG_FILES) {
        if (std.mem.startsWith(u8, f, start)) return true;
    }
    return false;
}

fn testMayHoldMainOnly(start: []const u8): bool {
    return std.mem.startsWith(u8, TEST_PKG_FILES[0], start);
}

fn testMakePkgProgram(preserves_source_paths: bool): CompiledProgram {
    let eps = OwnedEntryPointList.empty();
    let order = OwnedU32List.empty();
    let idx: u32 = 0;
    for (p of TEST_PKG_FILES) {
        eps.push(CompiledEntryPoint{ file_index: idx, module_id: idx, source_path: p, module_path: p });
        order.push(idx);
        idx += 1;
    }
    const names: [10]CompiledPackageName = [
        CompiledPackageName{ path: TEST_HIDDEN_FROM_REQ[2], required: null, imported: null, hides_other_paths: false, is_hidden_from_require: true, is_hidden_from_import: false },
        CompiledPackageName{ path: "/$bunfs/root/node_modules/@scope/closed", required: null, imported: null, hides_other_paths: true, is_hidden_from_require: false, is_hidden_from_import: false },
        CompiledPackageName{ path: "/$bunfs/root/node_modules/@scope/closed/feature", required: 6, imported: 6, hides_other_paths: false, is_hidden_from_require: false, is_hidden_from_import: false },
        CompiledPackageName{ path: "/$bunfs/root/node_modules/both", required: 4, imported: 3, hides_other_paths: true, is_hidden_from_require: false, is_hidden_from_import: false },
        CompiledPackageName{ path: "/$bunfs/root/node_modules/driver", required: 1, imported: 1, hides_other_paths: false, is_hidden_from_require: false, is_hidden_from_import: false },
        CompiledPackageName{ path: "/$bunfs/root/node_modules/driver/", required: 2, imported: null, hides_other_paths: false, is_hidden_from_require: false, is_hidden_from_import: false },
        CompiledPackageName{ path: TEST_HIDDEN_FROM_REQ[0], required: null, imported: null, hides_other_paths: false, is_hidden_from_require: true, is_hidden_from_import: false },
        CompiledPackageName{ path: "/$bunfs/root/node_modules/orm/", required: null, imported: null, hides_other_paths: false, is_hidden_from_require: false, is_hidden_from_import: false },
        CompiledPackageName{ path: TEST_HIDDEN_FROM_REQ[1], required: null, imported: 8, hides_other_paths: false, is_hidden_from_require: true, is_hidden_from_import: false },
        CompiledPackageName{ path: "/$bunfs/root/node_modules/orm/node_modules/driver", required: 5, imported: null, hides_other_paths: false, is_hidden_from_require: false, is_hidden_from_import: false },
    ];
    let prog = CompiledProgram.init(
        "image",
        null,
        move eps,
        move order,
        preserves_source_paths,
    );
    prog.withPackageNames(OwnedPackageNameList.fromSlice(names[0..10]));
    prog.setModuleLookup(&testFindPkgFile);
    prog.setTestOfPathStarts(&testMayHoldPkgFile);
    return move prog;
}

fn testPkgFindIn(program: CompiledProgram, source_dir: []const u8, specifier: []const u8, load_kind: LoadKind): PackageLookup {
    const search = ExtensionSearch{
        extensions: TEST_EXT_JS_CJS[0..2],
        extra_extensions: [],
        rewritten_extensions: &testRewriteExt,
    };
    return program.resolvePackage(TEST_ROOT, source_dir, specifier, load_kind, search);
}

fn testPkgRequireWith(program: CompiledProgram, source_dir: []const u8, specifier: []const u8): PackageLookup {
    return testPkgFindIn(program, source_dir, specifier, .Require);
}

pub fn testPackageNamesSuite() {
    const prog = testMakePkgProgram(false);
    // Main file
    std.debug.assert(testPkgRequireWith(prog, TEST_ROOT, "driver").eql(PackageLookup{ Found: TEST_PKG_FILES[1] }));
    std.debug.assert(testPkgRequireWith(prog, "/$bunfs/root/lib/deep/", "driver").eql(PackageLookup{ Found: TEST_PKG_FILES[1] }));
    std.debug.assert(testPkgRequireWith(prog, "/$bunfs/root/node_modules/both/", "driver").eql(PackageLookup{ Found: TEST_PKG_FILES[1] }));

    // Nearest folder wins
    std.debug.assert(testPkgRequireWith(prog, "/$bunfs/root/node_modules/orm/lib/", "driver").eql(PackageLookup{ Found: TEST_PKG_FILES[5] }));
    std.debug.assert(testPkgFindIn(prog, "/$bunfs/root/node_modules/orm/lib/", "driver", .Import).eql(.Unknown));

    // Folder that only disk held ends search
    const held: []const u8 = "/$bunfs/root/held/deep/";
    std.debug.assert(testPkgRequireWith(prog, held, "driver").eql(.Unknown));
    std.debug.assert(testPkgRequireWith(prog, held, "driver/").eql(.Unknown));
    std.debug.assert(testPkgFindIn(prog, held, "driver", .Import).eql(PackageLookup{ Found: TEST_PKG_FILES[1] }));
    std.debug.assert(testPkgRequireWith(prog, held, "driver/lib/extra.js").eql(.Unknown));
    std.debug.assert(testPkgRequireWith(prog, held, "both").eql(PackageLookup{ Found: TEST_PKG_FILES[4] }));
    std.debug.assert(testPkgRequireWith(prog, TEST_ROOT, "driver").eql(PackageLookup{ Found: TEST_PKG_FILES[1] }));
    let open = testMakePkgProgram(false);
    open.withCodeFromDisk(true);
    std.debug.assert(testPkgFindIn(open, held, "driver", .Require).eql(.Unknown));
    std.debug.assert(testPkgFindIn(open, held, "driver/lib/extra.js", .Require).eql(.Unknown));

    // Kind of load chooses
    std.debug.assert(testPkgFindIn(prog, TEST_ROOT, "both", .Require).eql(PackageLookup{ Found: TEST_PKG_FILES[4] }));
    std.debug.assert(testPkgFindIn(prog, TEST_ROOT, "both", .Import).eql(PackageLookup{ Found: TEST_PKG_FILES[3] }));

    // Path below package
    std.debug.assert(testPkgRequireWith(prog, TEST_ROOT, "driver/lib/extra").eql(PackageLookup{ Found: TEST_PKG_FILES[2] }));
    std.debug.assert(testPkgRequireWith(prog, TEST_ROOT, "driver/lib/extra.js").eql(PackageLookup{ Found: TEST_PKG_FILES[2] }));
    std.debug.assert(testPkgRequireWith(prog, TEST_ROOT, "driver/lib/../lib/extra").eql(PackageLookup{ Found: TEST_PKG_FILES[2] }));
    std.debug.assert(testPkgRequireWith(prog, TEST_ROOT, "driver/lib/extra/.").eql(PackageLookup{ Found: TEST_PKG_FILES[2] }));
    std.debug.assert(testPkgRequireWith(prog, TEST_ROOT, "driver/lib/extra.js/").eql(PackageLookup{ Found: TEST_PKG_FILES[2] }));
    let dir_extra = OwnedPathBuf.fromSlice("driver/lib/extra");
    dir_extra.appendByte(PATH_SEP);
    std.debug.assert(testPkgRequireWith(prog, TEST_ROOT, dir_extra.slice()).eql(.Unknown));
    std.debug.assert(testPkgRequireWith(prog, TEST_ROOT, "driver/../@scope/closed/lib/inner").eql(PackageLookup{ Found: TEST_PKG_FILES[7] }));

    // Folder leads to written main file
    const js_search = ExtensionSearch{
        extensions: TEST_EXT_JS[0..1],
        extra_extensions: [],
        rewritten_extensions: &testRewriteExt,
    };
    testExpectOptStr(prog.resolveModule(TEST_ROOT, TEST_ROOT, "./node_modules/driver", .Require, js_search), TEST_PKG_FILES[2]);
    testExpectOptStr(prog.resolveModule(TEST_ROOT, TEST_ROOT, "./node_modules/driver/", .Require, js_search), TEST_PKG_FILES[2]);
    testExpectOptStr(prog.resolveModule(TEST_ROOT, TEST_ROOT, "./node_modules/driver", .Import, js_search), null);
    testExpectOptStr(prog.resolveModule(TEST_ROOT, TEST_ROOT, "./node_modules/orm", .Require, js_search), null);
    testExpectOptStr(prog.resolveModule(TEST_ROOT, TEST_ROOT, "./node_modules/orm/index", .Require, js_search), TEST_PKG_FILES[8]);
    let dir_driver = OwnedPathBuf.fromSlice("driver");
    dir_driver.appendByte(PATH_SEP);
    std.debug.assert(testPkgRequireWith(prog, TEST_ROOT, dir_driver.slice()).eql(PackageLookup{ Found: TEST_PKG_FILES[2] }));
    std.debug.assert(testPkgRequireWith(prog, TEST_ROOT, "driver").eql(PackageLookup{ Found: TEST_PKG_FILES[1] }));

    // Hidden names
    std.debug.assert(testPkgRequireWith(prog, TEST_ROOT, "orm/index.js").eql(.Hidden));
    std.debug.assert(testPkgRequireWith(prog, "/$bunfs/root/lib/deep/", "orm/index.js").eql(.Hidden));
    std.debug.assert(testPkgRequireWith(prog, TEST_ROOT, "driver/lib/absent.js").eql(.Hidden));
    std.debug.assert(testPkgRequireWith(prog, TEST_ROOT, "orm/index").eql(PackageLookup{ Found: TEST_PKG_FILES[8] }));
    std.debug.assert(testPkgFindIn(prog, TEST_ROOT, "orm/index.js", .Import).eql(PackageLookup{ Found: TEST_PKG_FILES[8] }));

    // Package with exports
    std.debug.assert(testPkgRequireWith(prog, TEST_ROOT, "@scope/closed/feature").eql(PackageLookup{ Found: TEST_PKG_FILES[6] }));
    std.debug.assert(testPkgRequireWith(prog, TEST_ROOT, "@scope/closed").eql(.Unknown));
    std.debug.assert(testPkgRequireWith(prog, TEST_ROOT, "@scope/closed/package.json").eql(.Unknown));
    std.debug.assert(testPkgRequireWith(prog, TEST_ROOT, "@scope").eql(.Unknown));
    const hidden_specs: [11][]const u8 = [
        "@scope/closed/feature/",
        "@scope/closed/feature\\",
        "@scope/closed/feature/.",
        "@scope/closed//feature",
        "@scope/closed/./feature",
        "@scope/closed/lib/../feature",
        "@scope/closed/lib/inner.js",
        "@scope/closed/lib/feature",
        "@scope/closed/",
        "both/",
        "both/common.cjs",
    ];
    for (h of hidden_specs) {
        std.debug.assert(testPkgRequireWith(prog, TEST_ROOT, h).eql(.Hidden));
    }

    // Backslash on windows
    const win_both: PackageLookup = if (builtin.os.tag == .windows) PackageLookup{ Found: TEST_PKG_FILES[4] } else .Unknown;
    const win_inner: PackageLookup = if (builtin.os.tag == .windows) PackageLookup{ Found: TEST_PKG_FILES[7] } else .Unknown;
    std.debug.assert(testPkgRequireWith(prog, TEST_ROOT, "both\\common.cjs").eql(win_both));
    std.debug.assert(testPkgRequireWith(prog, TEST_ROOT, "@scope\\closed/lib/inner").eql(win_inner));

    // Package above root hides paths without entry points
    const main_ep: [1]CompiledEntryPoint = [
        CompiledEntryPoint{ file_index: 0, module_id: 0, source_path: TEST_PKG_FILES[0], module_path: TEST_PKG_FILES[0] },
    ];
    const ord0: [1]u32 = [0];
    const above_names: [2]CompiledPackageName = [
        CompiledPackageName{ path: "/$bunfs/root/_.._/node_modules/closed", required: null, imported: null, hides_other_paths: true, is_hidden_from_require: false, is_hidden_from_import: false },
        CompiledPackageName{ path: "/$bunfs/root/_.._/node_modules/open/absent.js", required: null, imported: null, hides_other_paths: false, is_hidden_from_require: true, is_hidden_from_import: false },
    ];
    let above_prog = CompiledProgram.init("image", null, OwnedEntryPointList.fromSlice(main_ep[0..1]), OwnedU32List.fromSlice(ord0[0..1]), false);
    above_prog.withPackageNames(OwnedPackageNameList.fromSlice(above_names[0..2]));
    above_prog.setModuleLookup(&testFindPkgFile);
    above_prog.setTestOfPathStarts(&testMayHoldMainOnly);
    std.debug.assert(testPkgFindIn(above_prog, TEST_ROOT, "closed/lib/inner.js", .Require).eql(.Hidden));
    std.debug.assert(testPkgFindIn(above_prog, TEST_ROOT, "closed/lib/inner.js", .Import).eql(.Hidden));
    std.debug.assert(testPkgFindIn(above_prog, TEST_ROOT, "open/absent.js", .Require).eql(.Hidden));
    std.debug.assert(testPkgFindIn(above_prog, TEST_ROOT, "open/absent.js", .Import).eql(.Unknown));
    std.debug.assert(testPkgFindIn(above_prog, TEST_ROOT, "other", .Require).eql(.Unknown));

    // Misses
    std.debug.assert(testPkgRequireWith(prog, TEST_ROOT, "absent").eql(.Unknown));
    std.debug.assert(testPkgRequireWith(prog, TEST_ROOT, "driver/absent").eql(.Unknown));
    std.debug.assert(testPkgRequireWith(prog, TEST_ROOT, "./driver").eql(.Unknown));
    std.debug.assert(testPkgRequireWith(prog, TEST_ROOT, "/$bunfs/root/node_modules/driver").eql(.Unknown));
    std.debug.assert(testPkgRequireWith(prog, TEST_ROOT, "").eql(.Unknown));
    std.debug.assert(testPkgRequireWith(prog, "/project/app/", "driver").eql(.Unknown));
    std.debug.assert(testPkgRequireWith(prog, "/$bunfs/shared/", "driver").eql(.Unknown));
    const in_place_pkg = testMakePkgProgram(true);
    std.debug.assert(testPkgFindIn(in_place_pkg, TEST_ROOT, "driver", .Require).eql(.Unknown));
}

pub fn testProgramInPlaceAndWithoutLookup() {
    const in_place = testProgramWithLookup(true);
    testExpectOptStr(testResolveIn(in_place, TEST_ROOT, "./lib.cjs"), null);
    const no_lookup = CompiledProgram.init("image", null, OwnedEntryPointList.empty(), OwnedU32List.empty(), false);
    testExpectOptStr(testResolveIn(no_lookup, TEST_ROOT, "./lib.cjs"), null);
}

pub fn testRefusedDataAndFsRecordsRoundTrip() {
    const refused = RefusedData{ is_syntax_error: true, message: "unexpected token", line: 3, column: 7, offset: 42, length: 5 };
    const encoded_ref = encodeRefusedData("/$bunfs/root/bad.json", refused);
    let prog_ref = CompiledProgram.init("image", null, OwnedEntryPointList.empty(), OwnedU32List.empty(), false);
    prog_ref.withRefusedData(encoded_ref.slice());
    std.debug.assert(prog_ref.holdsRefusedDataStartingWith("/$bunfs/root/bad"));
    std.debug.assert(!prog_ref.holdsRefusedDataStartingWith("/$bunfs/root/good"));
    const found_ref = prog_ref.findRefusedData("/$bunfs/root/bad.json");
    std.debug.assert(found_ref != null && found_ref.?.is_syntax_error && found_ref.?.line == 3 && found_ref.?.column == 7);
    std.debug.assert(std.mem.eql(u8, found_ref.?.message, "unexpected token"));

    let fs_list = OwnedPathForFsList.empty();
    fs_list.push(PathForFileSystemAlone{ path_below_root: OwnedPathBuf.fromSlice("assets/logo.png"), modified_at: 1700000000, kind: .File, is_asset: true });
    fs_list.push(PathForFileSystemAlone{ path_below_root: OwnedPathBuf.fromSlice("assets"), modified_at: 1700000000, kind: .Folder, is_asset: false });
    const encoded_fs = encodeFilesForFileSystemAlone(move fs_list);
    let prog_fs = CompiledProgram.init("image", null, OwnedEntryPointList.empty(), OwnedU32List.empty(), false);
    prog_fs.withFilesForFileSystemAlone(encoded_fs.slice());
    const f_folder = prog_fs.findForFileSystemAlone("assets");
    std.debug.assert(f_folder != null && f_folder.?.kind == .Folder && !f_folder.?.is_asset && f_folder.?.number == 1);
    const f_file = prog_fs.findForFileSystemAlone("assets/logo.png");
    std.debug.assert(f_file != null && f_file.?.kind == .File && f_file.?.is_asset && f_file.?.number == 2);
    std.debug.assert(prog_fs.findForFileSystemAlone("missing") == null);
}

pub fn runAllCompiledProgramTests() {
    testFoldersAboveAPathUpToAFolder();
    testEntryPointLookup();
    testDirectoryLookup();
    testNonPermutationOrder();
    testSeparatorComparison();
    if (builtin.os.tag != .windows) {
        testFileThatImageLacksLookedForOnce();
        testFileOnDiskNamesCompiledFileByPath();
        testBuildMachineAndExecutablePaths();
        testPathAsSpelled();
        testPathOnDiskNamesNoModule();
        testEntryPointFoundByModulePath();
        testExtensionsInOrder();
        testWrittenJsExtensionNamesTsFile();
        testIndexFileOfDirectory();
        testPathAboveRootDirectory();
        testPathJoinedAboveRootDirectory();
        testImporterDirectoriesDeepestFirst();
        testModuleMisses();
        testPathAliasesSuite();
        testPackageNamesSuite();
        testProgramInPlaceAndWithoutLookup();
    }
    testRefusedDataAndFsRecordsRoundTrip();
}
