// Source: bun-v1.5.0 src/standalone_graph/compiled_program.rs | Eco: decouple
//! What a compiled program adds to the standalone module graph: its record,
//! the graph handed over by descriptor, and the paths outside the virtual root
//! that the graph answers for.

import builtin from "builtin";
import resolver_cp from "../resolver/compiled_program.cp";
import pkg_names from "../resolver/package_names.cp";
import executable_file from "./executable_file.cp";
import executable_request from "./executable_request.cp";

// ============================================================================
// Re-exports & Shared Types
// ============================================================================

pub const isSharedLibraryName = resolver_cp.isSharedLibraryName;
pub const compareSourcePaths = resolver_cp.compareSourcePaths;
pub const nameInPlainExecutable = resolver_cp.nameInPlainExecutable;
pub const encodeRefusedData = resolver_cp.encodeRefusedData;
pub const encodeFilesForFileSystemAlone = resolver_cp.encodeFilesForFileSystemAlone;

pub const AliasKind = resolver_cp.AliasKind;
pub const CompiledEntryPoint = resolver_cp.CompiledEntryPoint;
pub const CompiledFurtherPackageName = resolver_cp.CompiledFurtherPackageName;
pub const CompiledPackageName = resolver_cp.CompiledPackageName;
pub const CompiledPathAlias = resolver_cp.CompiledPathAlias;
pub const CompiledProgram = resolver_cp.CompiledProgram;
pub const FoundForFileSystemAlone = resolver_cp.FoundForFileSystemAlone;
pub const ImageFile = resolver_cp.ImageFile;
pub const LoadKind = resolver_cp.LoadKind;
pub const PathForFileSystemAlone = resolver_cp.PathForFileSystemAlone;
pub const PathKind = resolver_cp.PathKind;
pub const RefusedData = resolver_cp.RefusedData;
pub const ExtensionSearch = resolver_cp.ExtensionSearch;
pub const PackageNamesReadLater = resolver_cp.PackageNamesReadLater;
pub const FurtherPackageNamesReadLater = resolver_cp.FurtherPackageNamesReadLater;
pub const OwnedEntryPointList = resolver_cp.OwnedEntryPointList;
pub const OwnedU32List = resolver_cp.OwnedU32List;
pub const OwnedUsizeList = resolver_cp.OwnedUsizeList;
pub const OwnedPackageNameList = resolver_cp.OwnedPackageNameList;
pub const OwnedFurtherPackageNameList = resolver_cp.OwnedFurtherPackageNameList;
pub const OwnedPathAliasList = resolver_cp.OwnedPathAliasList;
pub const OwnedPathForFsList = resolver_cp.OwnedPathForFsList;
pub const SliceViewList = resolver_cp.SliceViewList;
pub const FurtherPackageName = pkg_names.FurtherPackageName;
pub const OwnedByteBuf = executable_file.OwnedByteBuf;
pub const StringPointer = executable_request.StringPointer;

// ============================================================================
// Wire Format Constants & Flags
// ============================================================================

/// The `u64` length before the payload, in a section of an executable and in `toGraphBytes`.
pub const PAYLOAD_HEADER_SIZE: usize = @sizeOf(u64);
pub const RECORD_SIZE: usize = @as(usize, 4) * @sizeOf(u32);
pub const PRESERVES_SOURCE_PATHS: u32 = 1;
/// Behind the path aliases: the length of `CompiledProgramInput.root_below_working_directory`, then the path.
pub const HAS_ROOT_BELOW_WORKING_DIRECTORY: u32 = 4;
pub const ALLOWS_CODE_FROM_DISK: u32 = 8;
pub const HAS_ROOT_FOLDERS_SPELLED: u32 = 16;
pub const HAS_ROOT_FROM_EXECUTABLE: u32 = 32;
pub const HAS_FURTHER_PACKAGE_NAMES: u32 = 64;
pub const HAS_ROOT_ON_BUILD_MACHINE: u32 = 128;
pub const HAS_ASSETS_NAMED_AT_ROOT: u32 = 256;
pub const NAMES_PLUGIN: u32 = 512;
pub const HAS_LEVELS_ABOVE_ROOT: u32 = 1024;
/// Behind the further names of packages: the length of `CompiledProgramInput.refused_data`, then the records.
pub const HAS_REFUSED_DATA: u32 = 2048;
/// Behind the refused data: the length of `CompiledProgramInput.loaders_given_to_build`, then the bytes.
pub const HAS_LOADERS_GIVEN_TO_BUILD: u32 = 4096;
/// `st_dev` of embedded files and folders. No real device has this number.
pub const EMBEDDED_FILES_DEVICE: u32 = 0x6275_6e66;
/// Behind the loaders: the length of `CompiledProgramInput.files_for_file_system_alone`, then the bytes.
pub const HAS_FILES_FOR_FILE_SYSTEM_ALONE: u32 = 8192;
/// The length of the path, what `require` and what `import` find, and what the name hides.
pub const PACKAGE_NAME_SIZE: usize = @as(usize, 4) * @sizeOf(u32);
/// The number of names and the size of their records and strings.
pub const NAMES_HEADER_SIZE: usize = @as(usize, 2) * @sizeOf(u32);
pub const HIDES_OTHER_PATHS: u32 = 1;
pub const IS_HIDDEN_FROM_REQUIRE: u32 = 2;
pub const IS_HIDDEN_FROM_IMPORT: u32 = 4;
pub const PATH_ALIAS_SIZE: usize = @as(usize, 4) * @sizeOf(u32);
pub const NO_ENTRY_POINT: u32 = std.math.maxInt(u32);
pub const ALIGNMENT_OF_PROGRAMS: usize = 64 * 1024;

pub const BASE_PUBLIC_PATH: []const u8 = if (builtin.os.tag == .windows) "B:/~BUN/" else "/$bunfs/";
pub const BASE_PUBLIC_PATH_WITH_DEFAULT_SUFFIX: []const u8 = if (builtin.os.tag == .windows) "B:/~BUN/root/" else "/$bunfs/root/";
pub const GRAPH_TRAILER_MAGIC: []const u8 = "\n---- Bun! ----\n";

pub err CompiledProgramErr {
    CorruptedCompiledProgram,
    ImageMisaligned,
    OutOfMemory,
    IoError,
    MmapFailed,
    SyscallFailed,
}

// ============================================================================
// Wire Records & Public Input Structs
// ============================================================================

@c pub struct CompiledProgramRecord {
    image_offset: u32,
    image_length: u32,
    entry_point_count: u32,
    flags: u32,
}

@c pub struct CompiledEntryPointRecord {
    file_index: u32,
    module_id: u32,
    source_path_offset: u32,
    source_path_length: u32,
}

@assertLayout(CompiledProgramRecord, 16);
@assertLayout(CompiledEntryPointRecord, 16);

pub struct CompiledEntryPointInput {
    module_id: u32,
    source_path: []const u8,
    module_path: []const u8,
}

/// `CompiledPackageName`. The indices are positions in `CompiledProgramInput.entry_points`.
pub struct CompiledPackageNameInput {
    path: []const u8,
    required: u32? = null,
    imported: u32? = null,
    hides_other_paths: bool = false,
    is_hidden_from_require: bool = false,
    is_hidden_from_import: bool = false,
}

/// `CompiledPathAlias`
pub struct CompiledPathAliasInput {
    folder: []const u8,
    key: []const u8,
    target: []const u8,
    kind: AliasKind = .Paths,
}

pub struct EntryPointPathPointers {
    source_path: StringPointer,
    module_path: StringPointer,
}

/// Where the bytes of the image are when the graph is written.
pub enum ProgramImagePlace: u8 {
    InGraph = 0,
    /// They stay where they lie. Their room in the graph holds nothing.
    OutsideGraph = 1,
}

pub struct CompiledProgramInput {
    /// Where the engine left it. While an executable is written the addresses in it are those of the executable.
    image: []const u8,
    image_alignment: usize,
    /// Entry point `i` belongs to the output file whose `entry_point_index` is `i`.
    entry_points: []const CompiledEntryPointInput,
    package_names: []const CompiledPackageNameInput,
    path_aliases: []const CompiledPathAliasInput,
    /// `CompiledProgram.root_below_working_directory`
    root_below_working_directory: ([]const u8)? = null,
    /// `--aot-allow-code-from-disk`
    allows_code_from_disk: bool = false,
    names_plugin: bool = false,
    /// `CompiledProgram.root_folders_spelled`. Empty where the program spells none.
    root_folders_spelled: []const u8 = "",
    /// `CompiledProgram.root_from_executable`
    root_from_executable: ([]const u8)? = null,
    /// `CompiledProgram.root_on_build_machine`
    root_on_build_machine: ([]const u8)? = null,
    /// `CompiledProgram.assets_named_at_root`. Empty where there are none.
    assets_named_at_root: []const u8 = "",
    /// `CompiledProgram.refused_data`. Empty where no parser refused a file.
    refused_data: []const u8 = "",
    /// `CompiledProgram.loaders_given_to_build`. Empty where the build was given none.
    loaders_given_to_build: []const u8 = "",
    /// `CompiledProgram.files_for_file_system_alone`. Empty where the build laid none.
    files_for_file_system_alone: []const u8 = "",
    /// `CompiledProgram.levels_above_root`
    levels_above_root: u32 = 0,
    /// Ascending by path.
    further_package_names: []const FurtherPackageName,
    preserves_source_paths: bool = false,
    symbols: []const u8 = "",
}

/// `base[0..length]` stays readable as long as the graph read from it is in use.
pub struct ProgramPayload {
    base: ([*]const u8!)?,
    length: usize,
    /// The descriptor `base` was mapped from, and the offset of `base` in that file.
    file: ImageFile? = null,
    static fn fromSlice(data: []const u8, file: ImageFile?): ProgramPayload {
        return ProgramPayload{
            base: if (data.len > 0) data.ptr else null,
            length: data.len,
            file: file,
        };
    }
    fn bytes(offset: usize, len: usize): ([]const u8)? {
        if (offset > _.length) return null;
        if (len > _.length - offset) return null;
        if (len == 0) return "";
        if (base_ptr := _.base) {
            return unsafe { base_ptr[offset .. offset + len] };
        }
        return null;
    }
    fn pointedBytes(pointer: StringPointer): ([]const u8)? {
        return _.bytes(@as(usize, pointer.offset), @as(usize, pointer.length));
    }
}

pub enum SourcePathKind: u8 {
    File = 0,
    Directory = 1,
}

/// Whether a folder on the disk holds a source of the program.
pub enum ListedSourceTag: u8 {
    Found = 0,
    Absent = 1,
    /// A part of the folder could not be read, or was passed over.
    Unknown = 2,
}

pub struct ListedSource {
    tag: ListedSourceTag,
    path: OwnedByteBuf,
    static fn absent(): ListedSource {
        return ListedSource{ tag: .Absent, path: OwnedByteBuf.init() };
    }
    static fn unknown(): ListedSource {
        return ListedSource{ tag: .Unknown, path: OwnedByteBuf.init() };
    }
    static fn found(move path: OwnedByteBuf): ListedSource {
        return ListedSource{ tag: .Found, path: move path };
    }
    ~init() { _.path.~init(); }
}

// ============================================================================
// Self-Contained Safe RAII Containers (Eco: decouple)
// ============================================================================

pub enum GraphFileLoader: u8 {
    Js = 0,
    Jsx = 1,
    Ts = 2,
    Tsx = 3,
    File = 4,
    Copy = 5,
    Json = 6,
    Text = 7,
    Other = 8,
    fn isJavascriptLike(): bool { return _ == .Js || _ == .Jsx || _ == .Ts || _ == .Tsx; }
}

pub struct GraphFile {
    name: []const u8,
    data: []const u8,
    loader: GraphFileLoader = .File,
    fn contents(): []const u8 { return _.data; }
    fn displayName(): []const u8 {
        const root = BASE_PUBLIC_PATH_WITH_DEFAULT_SUFFIX;
        if (_.name.len >= root.len && std.mem.eql(u8, _.name[0..root.len], root)) {
            return _.name[root.len.._.name.len];
        }
        return _.name;
    }
}

pub struct PosixTimespec {
    sec: i64 = 0,
    nsec: i64 = 0,
    fn eql(other: PosixTimespec): bool { return _.sec == other.sec && _.nsec == other.nsec; }
    fn lessThan(other: PosixTimespec): bool {
        if (_.sec != other.sec) return _.sec < other.sec;
        return _.nsec < other.nsec;
    }
}

pub struct GraphStat {
    dev: u64 = 0,
    ino: u64 = 0,
    mode: u32 = 0,
    nlink: u64 = 0,
    uid: u32 = 0,
    gid: u32 = 0,
    size: i64 = 0,
    blksize: i64 = 4096,
    blocks: i64 = 0,
    atim: PosixTimespec = PosixTimespec{},
    mtim: PosixTimespec = PosixTimespec{},
    ctim: PosixTimespec = PosixTimespec{},
    birthtim: PosixTimespec = PosixTimespec{},
    static fn zeroed(): GraphStat {
        return GraphStat{};
    }
    static fn dirStat(): GraphStat {
        let s = GraphStat{};
        s.mode = 0o040755;
        s.nlink = 2;
        s.size = 4096;
        return s;
    }
    static fn regularFileStat(size: i64): GraphStat {
        let s = GraphStat{};
        s.mode = 0o100644;
        s.nlink = 1;
        s.size = size;
        return s;
    }
    fn isReg(): bool { return (_.mode & 0o170000) == 0o100000; }
    fn isDir(): bool { return (_.mode & 0o170000) == 0o040000; }
}

/// Owned list of heap-allocated byte buffers (each owning its own slice).
pub struct OwnedBufList {
    ptr: ([*]OwnedByteBuf!)? = null,
    len_val: usize = 0,
    cap: usize = 0,
    static fn empty(): OwnedBufList {
        return OwnedBufList{ ptr: null, len_val: 0, cap: 0 };
    }
    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }
    fn reserve(*_, extra: usize) {
        const needed = _.len_val + extra;
        if (needed <= _.cap) return;
        let new_cap: usize = if (_.cap == 0) 8 else _.cap * 2;
        while (new_cap < needed) { new_cap *= 2; }
        unsafe {
            let mem = std.heap.c_allocator.alloc(OwnedByteBuf, new_cap) catch @panic("OOM");
            if (old := _.ptr) {
                let i: usize = 0;
                while (i < _.len_val) : (i += 1) { mem[i] = old[i]; }
                std.heap.c_allocator.free(old[0.._.cap]);
            }
            _.ptr = mem.ptr;
            _.cap = new_cap;
        }
    }
    fn push(*_, move item: OwnedByteBuf) {
        _.reserve(1);
        if (*p := _.ptr) {
            unsafe { p[_.len_val] = move item; }
            _.len_val += 1;
        }
    }
    fn pushCopy(*_, data: []const u8) {
        let b = OwnedByteBuf.init();
        b.appendSlice(data);
        _.push(move b);
    }
    fn get(idx: usize): ([]const u8)? {
        if (idx >= _.len_val) return null;
        if (p := _.ptr) return unsafe { p[idx].slice() };
        return null;
    }
    fn swapRemove(*_, idx: usize) {
        if (idx >= _.len_val) return;
        if (*p := _.ptr) {
            unsafe {
                p[idx].~init();
                const last = _.len_val - 1;
                if (idx != last) { p[idx] = p[last]; }
            }
            _.len_val -= 1;
        }
    }
    fn clear(*_) {
        if (*p := _.ptr) {
            let i: usize = 0;
            while (i < _.len_val) : (i += 1) {
                unsafe { p[i].~init(); }
            }
        }
        _.len_val = 0;
    }
    ~init() {
        _.clear();
        if (_.cap > 0) {
            if (p := _.ptr) {
                unsafe { std.heap.c_allocator.free(p[0.._.cap]); }
            }
            _.ptr = null;
            _.cap = 0;
        }
    }
}

/// Owned entry for directory listing results: `(name, kind)`.
pub struct ListedEntry {
    name: OwnedByteBuf,
    kind: SourcePathKind,
    static fn initFrom(name: []const u8, kind: SourcePathKind): ListedEntry {
        let buf = OwnedByteBuf.init();
        buf.appendSlice(name);
        return ListedEntry{ name: move buf, kind: kind };
    }
    ~init() { _.name.~init(); }
}

pub struct OwnedListedEntryList {
    ptr: ([*]ListedEntry!)? = null,
    len_val: usize = 0,
    cap: usize = 0,
    static fn empty(): OwnedListedEntryList {
        return OwnedListedEntryList{ ptr: null, len_val: 0, cap: 0 };
    }
    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }
    fn reserve(*_, extra: usize) {
        const needed = _.len_val + extra;
        if (needed <= _.cap) return;
        let new_cap: usize = if (_.cap == 0) 8 else _.cap * 2;
        while (new_cap < needed) { new_cap *= 2; }
        unsafe {
            let mem = std.heap.c_allocator.alloc(ListedEntry, new_cap) catch @panic("OOM");
            if (old := _.ptr) {
                let i: usize = 0;
                while (i < _.len_val) : (i += 1) { mem[i] = old[i]; }
                std.heap.c_allocator.free(old[0.._.cap]);
            }
            _.ptr = mem.ptr;
            _.cap = new_cap;
        }
    }
    fn push(*_, move item: ListedEntry) {
        _.reserve(1);
        if (*p := _.ptr) {
            unsafe { p[_.len_val] = move item; }
            _.len_val += 1;
        }
    }
    fn pushCopy(*_, name: []const u8, kind: SourcePathKind) { _.push(ListedEntry.initFrom(name, kind)); }
    fn getName(idx: usize): ([]const u8)? {
        if (idx >= _.len_val) return null;
        if (p := _.ptr) return unsafe { p[idx].name.slice() };
        return null;
    }
    fn getKind(idx: usize): SourcePathKind? {
        if (idx >= _.len_val) return null;
        if (p := _.ptr) return unsafe { p[idx].kind };
        return null;
    }
    fn containsEntry(name: []const u8, kind: SourcePathKind): bool {
        let i: usize = 0;
        while (i < _.len_val) : (i += 1) {
            if (n := _.getName(i)) {
                if (k := _.getKind(i)) { if (k == kind && std.mem.eql(u8, n, name)) return true; }
            }
        }
        return false;
    }
    fn clear(*_) {
        if (*p := _.ptr) {
            let i: usize = 0;
            while (i < _.len_val) : (i += 1) { unsafe { p[i].~init(); } }
        }
        _.len_val = 0;
    }
    ~init() {
        _.clear();
        if (_.cap > 0) {
            if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap]); } }
            _.ptr = null;
            _.cap = 0;
        }
    }
}

/// Owned list of `EntryPointPathPointers`.
pub struct OwnedPathPointerList {
    ptr: ([*]EntryPointPathPointers!)? = null,
    len_val: usize = 0,
    cap: usize = 0,
    static fn empty(): OwnedPathPointerList {
        return OwnedPathPointerList{ ptr: null, len_val: 0, cap: 0 };
    }
    fn len(): usize { return _.len_val; }
    fn reserve(*_, extra: usize) {
        const needed = _.len_val + extra;
        if (needed <= _.cap) return;
        let new_cap: usize = if (_.cap == 0) 8 else _.cap * 2;
        while (new_cap < needed) { new_cap *= 2; }
        unsafe {
            const mem = std.heap.c_allocator.alloc(EntryPointPathPointers, new_cap) catch @panic("OOM");
            if (old := _.ptr) {
                @memcpy(mem[0.._.len_val], old[0.._.len_val]);
                std.heap.c_allocator.free(old[0.._.cap]);
            }
            _.ptr = mem.ptr;
            _.cap = new_cap;
        }
    }
    fn push(*_, item: EntryPointPathPointers) {
        _.reserve(1);
        if (*p := _.ptr) {
            unsafe { p[_.len_val] = item; }
            _.len_val += 1;
        }
    }
    fn slice(): []const EntryPointPathPointers {
        if (_.len_val == 0) return [];
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        return [];
    }
    ~init() {
        if (_.cap > 0) {
            if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap]); } }
            _.ptr = null;
            _.len_val = 0;
            _.cap = 0;
        }
    }
}

/// Simple owned set of strings (analogous to `StringArrayHashMap<()>`).
pub struct GraphStringSet {
    items: OwnedBufList,
    static fn empty(): GraphStringSet {
        return GraphStringSet{ items: OwnedBufList.empty() };
    }
    fn count(): usize { return _.items.len(); }
    fn contains(key: []const u8): bool {
        let i: usize = 0;
        while (i < _.items.len()) : (i += 1) {
            if (k := _.items.get(i)) { if (std.mem.eql(u8, k, key)) return true; }
        }
        return false;
    }
    /// Inserts `key`. Returns `true` if `key` was already present.
    fn insert(*_, key: []const u8): bool {
        if (_.contains(key)) return true;
        _.items.pushCopy(key);
        return false;
    }
    fn put(*_, key: []const u8) { * = _.insert(key); }
    fn clear(*_) { _.items.clear(); }
    ~init() { _.items.~init(); }
}

/// Owned map from path key -> `GraphFile`, preserving insertion order (like `StringArrayHashMap<File>`).
pub struct GraphFileMap {
    keys_buf: OwnedBufList,
    values_ptr: ([*]GraphFile!)? = null,
    len_val: usize = 0,
    cap: usize = 0,
    static fn empty(): GraphFileMap {
        return GraphFileMap{ keys_buf: OwnedBufList.empty(), values_ptr: null, len_val: 0, cap: 0 };
    }
    fn len(): usize { return _.len_val; }
    fn reserve(*_, extra: usize) {
        const needed = _.len_val + extra;
        if (needed <= _.cap) return;
        let new_cap: usize = if (_.cap == 0) 8 else _.cap * 2;
        while (new_cap < needed) { new_cap *= 2; }
        unsafe {
            const mem = std.heap.c_allocator.alloc(GraphFile, new_cap) catch @panic("OOM");
            if (old := _.values_ptr) {
                @memcpy(mem[0.._.len_val], old[0.._.len_val]);
                std.heap.c_allocator.free(old[0.._.cap]);
            }
            _.values_ptr = mem.ptr;
            _.cap = new_cap;
        }
    }
    fn put(*_, key: []const u8, file: GraphFile) {
        if (idx := _.getIndex(key)) {
            if (*p := _.values_ptr) { unsafe { p[idx] = file; } }
            return;
        }
        _.reserve(1);
        _.keys_buf.pushCopy(key);
        if (*p := _.values_ptr) {
            unsafe { p[_.len_val] = file; }
            _.len_val += 1;
        }
    }
    fn getIndex(key: []const u8): usize? {
        let i: usize = 0;
        while (i < _.len_val) : (i += 1) {
            if (k := _.keys_buf.get(i)) { if (std.mem.eql(u8, k, key)) return i; }
        }
        return null;
    }
    fn contains(key: []const u8): bool { return _.getIndex(key) != null; }
    fn keyAt(idx: usize): ([]const u8)? { return _.keys_buf.get(idx); }
    fn valueAt(idx: usize): GraphFile? {
        if (idx >= _.len_val) return null;
        if (p := _.values_ptr) return unsafe { p[idx] };
        return null;
    }
    fn get(key: []const u8): GraphFile? {
        if (idx := _.getIndex(key)) return _.valueAt(idx);
        return null;
    }
    ~init() {
        _.keys_buf.~init();
        if (_.cap > 0) {
            if (p := _.values_ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap]); } }
            _.values_ptr = null;
            _.len_val = 0;
            _.cap = 0;
        }
    }
}

/// Owned string builder analogous to `bun_core::StringBuilder`.
pub struct GraphStringBuilder {
    buf: OwnedByteBuf,
    static fn initWithCapacity(cap: usize): GraphStringBuilder {
        let b = OwnedByteBuf.init();
        b.reserve(cap);
        return GraphStringBuilder{ buf: move b };
    }
    fn len(): usize { return _.buf.len_val; }
    fn slice(): []const u8 { return _.buf.slice(); }
    fn appendCount(*_, data: []const u8): StringPointer {
        const offset = _.buf.len_val;
        _.buf.appendSlice(data);
        return StringPointer{ offset: @as(u32, @intCast(offset)), length: @as(u32, @intCast(data.len)) };
    }
    fn appendCountZ(*_, data: []const u8): StringPointer {
        const offset = _.buf.len_val;
        _.buf.appendSlice(data);
        _.buf.appendByte(0);
        return StringPointer{ offset: @as(u32, @intCast(offset)), length: @as(u32, @intCast(data.len)) };
    }
    fn appendZeros(*_, count: usize) {
        if (count == 0) return;
        _.buf.reserve(count);
        let i: usize = 0;
        while (i < count) : (i += 1) { _.buf.appendByte(0); }
    }
    fn appendSlice(*_, data: []const u8) { _.buf.appendSlice(data); }
    fn appendU32Le(*_, val: u32) {
        let bytes: [4]u8 = [ 0, 0, 0, 0 ];
        std.mem.writeInt(u32, bytes[0..4], val, .little);
        _.buf.appendSlice(bytes[0..4]);
    }
    fn takeBuf(*_): OwnedByteBuf {
        let out = OwnedByteBuf.init();
        out.appendSlice(_.buf.slice());
        _.buf.clear();
        return move out;
    }
    ~init() { _.buf.~init(); }
}

// ============================================================================
// Self-Contained Path, Byte & System Helpers
// ============================================================================

fn sgcpAppendU32Le(out: *OwnedByteBuf, val: u32) {
    let bytes: [4]u8 = [ 0, 0, 0, 0 ];
    std.mem.writeInt(u32, bytes[0..4], val, .little);
    out.appendSlice(bytes[0..4]);
}

fn sgcpAppendU64Le(out: *OwnedByteBuf, val: u64) {
    let bytes: [8]u8 = [ 0, 0, 0, 0, 0, 0, 0, 0 ];
    std.mem.writeInt(u64, bytes[0..8], val, .little);
    out.appendSlice(bytes[0..8]);
}

fn sgcpReadU32Le(bytes: []const u8): u32? {
    if (bytes.len < 4) return null;
    const arr: [4]u8 = [ bytes[0], bytes[1], bytes[2], bytes[3] ];
    return std.mem.readInt(u32, &arr, .little);
}

fn sgcpReadU64Le(bytes: []const u8): u64? {
    if (bytes.len < 8) return null;
    const arr: [8]u8 = [ bytes[0], bytes[1], bytes[2], bytes[3], bytes[4], bytes[5], bytes[6], bytes[7] ];
    return std.mem.readInt(u64, &arr, .little);
}

fn sgcpIndexOfByte(haystack: []const u8, needle: u8): usize? {
    let i: usize = 0;
    while (i < haystack.len) : (i += 1) { if (haystack[i] == needle) return i; }
    return null;
}

fn sgcpLastIndexOfByte(haystack: []const u8, needle: u8): usize? {
    let i = haystack.len;
    while (i > 0) {
        i -= 1;
        if (haystack[i] == needle) return i;
    }
    return null;
}

fn sgcpContainsByte(haystack: []const u8, needle: u8): bool { return sgcpIndexOfByte(haystack, needle) != null; }

fn sgcpHasPrefix(haystack: []const u8, prefix: []const u8): bool {
    return haystack.len >= prefix.len && std.mem.eql(u8, haystack[0..prefix.len], prefix);
}

fn sgcpHasSuffix(haystack: []const u8, suffix: []const u8): bool {
    return haystack.len >= suffix.len && std.mem.eql(u8, haystack[haystack.len - suffix.len..haystack.len], suffix);
}

fn sgcpStripPrefix(haystack: []const u8, prefix: []const u8): ([]const u8)? {
    if (!sgcpHasPrefix(haystack, prefix)) return null;
    return haystack[prefix.len..haystack.len];
}

fn sgcpStripSuffix(haystack: []const u8, suffix: []const u8): ([]const u8)? {
    if (!sgcpHasSuffix(haystack, suffix)) return null;
    return haystack[0..haystack.len - suffix.len];
}

fn sgcpTrimRightSlash(path: []const u8): []const u8 {
    let end = path.len;
    while (end > 0 && path[end - 1] == '/') { end -= 1; }
    return path[0..end];
}

fn sgcpWithoutTrailingSep(path: []const u8): []const u8 {
    let end = path.len;
    while (end > 1 && (path[end - 1] == '/' || (builtin.os.tag == .windows && path[end - 1] == '\\'))) {
        end -= 1;
    }
    return path[0..end];
}

fn sgcpWithoutNtPrefix(path: []const u8): []const u8 {
    if (builtin.os.tag == .windows && path.len >= 4 && std.mem.eql(u8, path[0..4], "\\\\?\\")) {
        return path[4..path.len];
    }
    return path;
}

fn sgcpIsAbsolute(path: []const u8): bool {
    if (path.len == 0) return false;
    if (path[0] == '/') return true;
    if (builtin.os.tag == .windows) {
        if (path[0] == '\\') return true;
        if (path.len >= 3 && path[1] == ':' && (path[2] == '/' || path[2] == '\\')) return true;
    }
    return false;
}

pub fn isBunStandaloneFilePath(path: []const u8): bool {
    if (sgcpHasPrefix(path, "/$bunfs/")) return true;
    if (std.mem.eql(u8, path, "/$bunfs")) return true;
    if (path.len >= 7 && (path[0] == 'B' || path[0] == 'b') && path[1] == ':' && (path[2] == '/' || path[2] == '\\')) {
        const rest = path[3..path.len];
        if (sgcpHasPrefix(rest, "~BUN/") || sgcpHasPrefix(rest, "~BUN\\") || std.mem.eql(u8, rest, "~BUN")) return true;
    }
    return false;
}

fn sgcpToPortable(path: []const u8): OwnedByteBuf {
    let out = OwnedByteBuf.init();
    out.reserve(path.len);
    for (b of path) { out.appendByte(if (b == '\\') '/' else b); }
    return move out;
}

fn sgcpBasename(path: []const u8): []const u8 {
    const trimmed = sgcpTrimRightSlash(path);
    if (idx := sgcpLastIndexOfByte(trimmed, '/')) { return trimmed[idx + 1..trimmed.len]; }
    return trimmed;
}

fn sgcpDirname(path: []const u8): ([]const u8)? {
    const trimmed = sgcpTrimRightSlash(path);
    if (trimmed.len == 0) return null;
    if (idx := sgcpLastIndexOfByte(trimmed, '/')) {
        if (idx == 0) return "/";
        return trimmed[0..idx];
    }
    return null;
}

fn sgcpConcat2(a: []const u8, b: []const u8): OwnedByteBuf {
    let out = OwnedByteBuf.init();
    out.reserve(a.len + b.len);
    out.appendSlice(a);
    out.appendSlice(b);
    return move out;
}

fn sgcpConcat3(a: []const u8, b: []const u8, c: []const u8): OwnedByteBuf {
    let out = OwnedByteBuf.init();
    out.reserve(a.len + b.len + c.len);
    out.appendSlice(a);
    out.appendSlice(b);
    out.appendSlice(c);
    return move out;
}

/// Checks if `name` contains `//`, `/.`, or `/..` as whole path components.
fn sgcpIndexOfUntidySlash(name: []const u8): usize? {
    let i: usize = 0;
    while (i < name.len) : (i += 1) {
        if (name[i] != '/') continue;
        const next_idx = i + 1;
        if (next_idx >= name.len) return i;
        if (name[next_idx] == '/') return i;
        if (name[next_idx] == '.') {
            if (next_idx + 1 == name.len) return i;
            if (name[next_idx + 1] == '/') return i;
            if (name[next_idx + 1] == '.') {
                if (next_idx + 2 == name.len) return i;
                if (name[next_idx + 2] == '/') return i;
            }
        }
    }
    return null;
}

/// Whether normalizing `name` changes nothing but a separator at its end:
/// it starts at the root and none of its components is empty, `.` or `..`.
pub fn isNormalizedPosixPath(name: []const u8): bool {
    if (!sgcpHasPrefix(name, "/")) return false;
    const stripped = sgcpStripSuffix(name, "/") ?? name;
    if (stripped.len == 0) return true;
    if (sgcpHasSuffix(stripped, "/")) return false;
    return sgcpIndexOfUntidySlash(stripped) == null;
}

/// Normalizes a Windows virtual root key in place: uppercases drive letter and strips trailing slashes.
pub fn normalizeWindowsKey(buf: []u8): usize {
    if (buf.len == 0) return 0;
    if (buf.len >= 2 && buf[1] == ':' && buf[0] >= 'a' && buf[0] <= 'z') { buf[0] = buf[0] - 'a' + 'A'; }
    let end = buf.len;
    while (end > 3 && (buf[end - 1] == '/' || buf[end - 1] == '\\')) { end -= 1; }
    return end;
}

/// Normalizes a directory path under the virtual root (removes trailing slashes and collapses `.` / `..`).
fn sgcpNormalizeDirPath(name: []const u8): OwnedByteBuf {
    let portable = sgcpToPortable(name);
    let parts = SliceViewList.empty();
    let i: usize = 0;
    const src = portable.slice();
    const is_abs = src.len > 0 && src[0] == '/';
    while (i < src.len) {
        while (i < src.len && src[i] == '/') { i += 1; }
        const start = i;
        while (i < src.len && src[i] != '/') { i += 1; }
        if (i > start) {
            const seg = src[start..i];
            if (std.mem.eql(u8, seg, ".")) {
                // skip
            } else if (std.mem.eql(u8, seg, "..")) {
                * = parts.pop();
            } else { parts.push(seg); }
        }
    }
    let out = OwnedByteBuf.init();
    if (is_abs) out.appendByte('/');
    const kept = parts.slice();
    let k: usize = 0;
    while (k < kept.len) : (k += 1) {
        if (k > 0) out.appendByte('/');
        out.appendSlice(kept[k]);
    }
    if (out.len_val > 1 && out.slice()[out.len_val - 1] == '/') { out.len_val -= 1; }
    return move out;
}

/// Collects the prefix in front of each `..` path component in `name`.
fn sgcpSplitAtParentSteps(name: []const u8): SliceViewList {
    let out = SliceViewList.empty();
    let searched: usize = 0;
    while (searched + 2 <= name.len) {
        const found_rel = std.mem.indexOf(u8, name[searched..name.len], "..");
        if (rel := found_rel) {
            const start = searched + rel;
            searched = start + 2;
            const is_whole = start > 0 && name[start - 1] == '/' && (searched == name.len || name[searched] == '/');
            if (is_whole) { out.push(name[0..start]); }
        } else { break; }
    }
    return move out;
}

/// Whether `name` ends like `a.json/`, `a.json/.` or `a.json/..`, which only a folder can match.
pub fn requestsDirectory(name: []const u8): bool {
    if (builtin.os.tag == .windows) return false;
    let without_dots = name;
    if (s := sgcpStripSuffix(name, "..")) {
        without_dots = s;
    } else if (s2 := sgcpStripSuffix(name, ".")) { without_dots = s2; }
    return without_dots.len > 0 && without_dots[without_dots.len - 1] == '/';
}

/// `name` as a key of `files` and `dirs`: absolute, normalized, posix-separated, without trailing separators.
pub fn absoluteKey(name_raw: []const u8): OwnedByteBuf? {
    const name = sgcpWithoutNtPrefix(name_raw);
    if (name.len == 0 || sgcpContainsByte(name, 0)) return null;
    if (builtin.os.tag != .windows && isNormalizedPosixPath(name)) {
        const trimmed = sgcpStripSuffix(name, "/") ?? name;
        let out = OwnedByteBuf.init();
        out.appendSlice(trimmed);
        return move out;
    }
    let combined = OwnedByteBuf.init();
    if (builtin.os.tag == .windows || !sgcpIsAbsolute(name)) {
        let cwd_buf: [std.fs.max_path_bytes]u8 = undefined;
        const cwd = std.posix.getcwd(cwd_buf[0..cwd_buf.len]) catch return null;
        combined.appendSlice(cwd);
        combined.appendByte('/');
        combined.appendSlice(name);
    } else { combined.appendSlice(name); }
    let normalized = sgcpNormalizeDirPath(combined.slice());
    if (std.mem.eql(u8, normalized.slice(), "/")) { normalized.len_val = 0; }
    return move normalized;
}

fn sgcpPosixStatFromStd(st: std.posix.Stat): GraphStat {
    let out = GraphStat.zeroed();
    out.dev = @as(u64, @intCast(st.dev));
    out.ino = @as(u64, @intCast(st.ino));
    out.mode = @as(u32, @intCast(st.mode));
    out.nlink = @as(u64, @intCast(st.nlink));
    out.uid = @as(u32, @intCast(st.uid));
    out.gid = @as(u32, @intCast(st.gid));
    out.size = @as(i64, @intCast(st.size));
    out.blksize = @as(i64, @intCast(st.blksize));
    out.blocks = @as(i64, @intCast(st.blocks));
    const at = st.atime();
    const mt = st.mtime();
    const ct = st.ctime();
    out.atim = PosixTimespec{ sec: @as(i64, @intCast(at.sec)), nsec: @as(i64, @intCast(at.nsec)) };
    out.mtim = PosixTimespec{ sec: @as(i64, @intCast(mt.sec)), nsec: @as(i64, @intCast(mt.nsec)) };
    out.ctim = PosixTimespec{ sec: @as(i64, @intCast(ct.sec)), nsec: @as(i64, @intCast(ct.nsec)) };
    out.birthtim = out.ctim;
    return out;
}

fn sgcpStatPath(path: []const u8): GraphStat? {
    if (builtin.os.tag == .windows) return null;
    if (path.len == 0 || path.len >= std.fs.max_path_bytes) return null;
    let zbuf: [std.fs.max_path_bytes]u8 = undefined;
    @memcpy(zbuf[0..path.len], path);
    zbuf[path.len] = 0;
    const zslice: [:0]const u8 = zbuf[0..path.len :0];
    const st = std.posix.fstatatZ(std.posix.AT.FDCWD, zslice, 0) catch return null;
    return sgcpPosixStatFromStd(st);
}

fn sgcpLstatPath(path: []const u8): GraphStat? {
    if (builtin.os.tag == .windows) return null;
    if (path.len == 0 || path.len >= std.fs.max_path_bytes) return null;
    let zbuf: [std.fs.max_path_bytes]u8 = undefined;
    @memcpy(zbuf[0..path.len], path);
    zbuf[path.len] = 0;
    const zslice: [:0]const u8 = zbuf[0..path.len :0];
    const st = std.posix.fstatatZ(std.posix.AT.FDCWD, zslice, std.posix.AT.SYMLINK_NOFOLLOW) catch return null;
    return sgcpPosixStatFromStd(st);
}

fn sgcpPathExists(path: []const u8): bool { return sgcpStatPath(path) != null; }

fn sgcpDirectoryExists(path: []const u8): bool {
    if (st := sgcpStatPath(path)) return st.isDir();
    return false;
}

pub fn isAtOrBelow(path: []const u8, ancestor: []const u8): bool {
    if (below := sgcpStripPrefix(path, ancestor)) { return below.len == 0 || below[0] == '/'; }
    return false;
}

pub fn isFileOnDisk(path: []const u8): bool {
    const key_opt = absoluteKey(path);
    if (key := key_opt) { if (st := sgcpStatPath(key.slice())) return st.isReg(); }
    return false;
}

/// Whether the disk has a folder where `path` leads once it is normalized.
fn sgcpIsFolderOnceNormalized(path: []const u8): bool {
    const steps = sgcpSplitAtParentSteps(path);
    for (folder of steps.slice()) {
        const key_opt = absoluteKey(folder);
        if (key := key_opt) {
            if (st := sgcpLstatPath(key.slice())) { if (!st.isDir()) return false; }
        }
    }
    const key_opt = absoluteKey(path);
    if (key := key_opt) { if (st := sgcpLstatPath(key.slice())) return st.isDir(); }
    return false;
}

// ============================================================================
// Serialization & Wire Format Encoding / Decoding
// ============================================================================

struct PendingEntryPoint {
    record: CompiledEntryPointRecord,
    source_path: []const u8,
    module_path: StringPointer,
    original_index: usize,
}

struct OwnedPendingEntryList {
    ptr: ([*]PendingEntryPoint!)? = null,
    len_val: usize = 0,
    cap: usize = 0,
    static fn empty(): OwnedPendingEntryList {
        return OwnedPendingEntryList{ ptr: null, len_val: 0, cap: 0 };
    }
    fn reserve(*_, extra: usize) {
        const needed = _.len_val + extra;
        if (needed <= _.cap) return;
        let new_cap: usize = if (_.cap == 0) 8 else _.cap * 2;
        while (new_cap < needed) { new_cap *= 2; }
        unsafe {
            const mem = std.heap.c_allocator.alloc(PendingEntryPoint, new_cap) catch @panic("OOM");
            if (old := _.ptr) {
                @memcpy(mem[0.._.len_val], old[0.._.len_val]);
                std.heap.c_allocator.free(old[0.._.cap]);
            }
            _.ptr = mem.ptr;
            _.cap = new_cap;
        }
    }
    fn push(*_, item: PendingEntryPoint) {
        _.reserve(1);
        if (*p := _.ptr) {
            unsafe { p[_.len_val] = item; }
            _.len_val += 1;
        }
    }
    fn sliceMut(*_): []PendingEntryPoint {
        if (_.len_val == 0) return [];
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        return [];
    }
    fn slice(): []const PendingEntryPoint {
        if (_.len_val == 0) return [];
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        return [];
    }
    ~init() {
        if (_.cap > 0) {
            if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap]); } }
            _.ptr = null;
            _.len_val = 0;
            _.cap = 0;
        }
    }
}

fn sgcpSortPendingByFileIndex(entries: []PendingEntryPoint) {
    let i: usize = 1;
    while (i < entries.len) : (i += 1) {
        const key_item = entries[i];
        let j: usize = i;
        while (j > 0 && entries[j - 1].record.file_index > key_item.record.file_index) {
            entries[j] = entries[j - 1];
            j -= 1;
        }
        entries[j] = key_item;
    }
}

fn sgcpSortSourcePathOrder(order: []u32, entries: []const PendingEntryPoint) {
    let i: usize = 1;
    while (i < order.len) : (i += 1) {
        const key_idx = order[i];
        let j: usize = i;
        while (j > 0) {
            const prev_idx = order[j - 1];
            const cmp = compareSourcePaths(
                entries[@as(usize, prev_idx)].source_path,
                entries[@as(usize, key_idx)].source_path,
            );
            const greater = (cmp == .gt) || (cmp == .eq && prev_idx > key_idx);
            if (!greater) break;
            order[j] = prev_idx;
            j -= 1;
        }
        order[j] = key_idx;
    }
}

fn sgcpSortPackageNameIndices(indices: []usize, names: []const CompiledPackageNameInput) {
    let i: usize = 1;
    while (i < indices.len) : (i += 1) {
        const key_idx = indices[i];
        let j: usize = i;
        while (j > 0) {
            const prev_idx = indices[j - 1];
            const cmp = std.mem.order(u8, names[prev_idx].path, names[key_idx].path);
            if (cmp != .gt) break;
            indices[j] = prev_idx;
            j -= 1;
        }
        indices[j] = key_idx;
    }
}

fn sgcpBoolFlag(cond: bool, bit: u32): u32 { return if (cond) bit else 0; }

fn sgcpAppendLengthPrefixed(out: *OwnedByteBuf, data: []const u8): bool {
    if (data.len > std.math.maxInt(u32)) return false;
    sgcpAppendU32Le(out, @as(u32, @intCast(data.len)));
    out.appendSlice(data);
    return true;
}

/// Computes the serialized byte capacity required for `input`.
pub fn capacity(input: CompiledProgramInput): usize {
    const entry_point_overhead: usize = RECORD_SIZE + @sizeOf(u32) + @sizeOf(StringPointer) + 2;
    let entry_points_total: usize = 0;
    for (ep of input.entry_points) {
        entry_points_total += entry_point_overhead + ep.source_path.len + ep.module_path.len;
    }
    let package_names_total: usize = 0;
    for (name of input.package_names) { package_names_total += PACKAGE_NAME_SIZE + name.path.len; }
    let path_aliases_total: usize = 0;
    for (it of input.path_aliases) {
        path_aliases_total += PATH_ALIAS_SIZE + it.folder.len + it.key.len + it.target.len;
    }
    const root_below_len: usize = if (r := input.root_below_working_directory) r.len else 0;
    const root_from_exe_len: usize = if (r := input.root_from_executable) r.len else 0;
    const root_on_build_len: usize = if (r := input.root_on_build_machine) r.len else 0;
    const further_encoded = encodeFurtherPackageNames(input.further_package_names);
    return input.image.len
        + input.image_alignment
        + RECORD_SIZE
        + entry_points_total
        + NAMES_HEADER_SIZE
        + package_names_total
        + @sizeOf(u32)
        + path_aliases_total
        + @sizeOf(u32)
        + root_below_len
        + @sizeOf(u32)
        + input.root_folders_spelled.len
        + @sizeOf(u32)
        + root_from_exe_len
        + @sizeOf(u32)
        + root_on_build_len
        + @sizeOf(u32)
        + input.assets_named_at_root.len
        + @sizeOf(u32)
        + input.refused_data.len
        + @sizeOf(u32)
        + input.loaders_given_to_build.len
        + @sizeOf(u32)
        + input.files_for_file_system_alone.len
        + @sizeOf(u32)
        + further_encoded.len_val;
}

/// Appends the aligned AOT image (or reserves its zeroed room when `place == .OutsideGraph`).
pub fn appendImage(
    builder: *GraphStringBuilder,
    input: CompiledProgramInput,
    place: ProgramImagePlace,
): StringPointer!CompiledProgramErr {
    const alignment = input.image_alignment;
    const image = input.image;
    if (alignment == 0
        || (alignment & (alignment - 1)) != 0
        || alignment < PAYLOAD_HEADER_SIZE
        || image.len == 0
        || (image.len % alignment) != 0)
    { return error.ImageMisaligned; }
    const unaligned_start = PAYLOAD_HEADER_SIZE + builder.len();
    const rem = unaligned_start % alignment;
    const padding: usize = if (rem == 0) 0 else alignment - rem;
    builder.appendZeros(padding);
    const offset = builder.len();
    if (place == .InGraph) {
        builder.appendSlice(image);
    } else { builder.appendZeros(image.len); }
    return StringPointer{
        offset: @as(u32, @intCast(offset)),
        length: @as(u32, @intCast(image.len)),
    };
}

/// Appends null-terminated `source_path` and `module_path` strings for every entry point.
pub fn appendEntryPointPaths(
    builder: *GraphStringBuilder,
    input: CompiledProgramInput,
): OwnedPathPointerList {
    let out = OwnedPathPointerList.empty();
    out.reserve(input.entry_points.len);
    for (ep of input.entry_points) {
        const sp = builder.appendCountZ(ep.source_path);
        const mp = builder.appendCountZ(ep.module_path);
        out.push(EntryPointPathPointers{ source_path: sp, module_path: mp });
    }
    return move out;
}

/// Appends the full compiled-program record block to `builder`.
pub fn appendRecord(
    builder: *GraphStringBuilder,
    input: CompiledProgramInput,
    image: StringPointer,
    paths: []const EntryPointPathPointers,
    file_indices: []const (u32?),
): void!CompiledProgramErr {
    const entry_points = input.entry_points;
    if (entry_points.len > std.math.maxInt(u32)) return error.CorruptedCompiledProgram;
    const entry_point_count: u32 = @as(u32, @intCast(entry_points.len));
    if (paths.len != entry_points.len || file_indices.len != entry_points.len) {
        return error.CorruptedCompiledProgram;
    }
    let entries = OwnedPendingEntryList.empty();
    entries.reserve(entry_points.len);
    let idx: usize = 0;
    while (idx < entry_points.len) : (idx += 1) {
        const file_idx_opt = file_indices[idx];
        const file_idx = file_idx_opt ?? return error.CorruptedCompiledProgram;
        const ep = entry_points[idx];
        const rec = CompiledEntryPointRecord{
            file_index: file_idx,
            module_id: ep.module_id,
            source_path_offset: paths[idx].source_path.offset,
            source_path_length: paths[idx].source_path.length,
        };
        entries.push(PendingEntryPoint{
            record: rec,
            source_path: ep.source_path,
            module_path: paths[idx].module_path,
            original_index: idx,
        });
    }
    sgcpSortPendingByFileIndex(entries.sliceMut());
    const sorted = entries.slice();
    let check_i: usize = 1;
    while (check_i < sorted.len) : (check_i += 1) {
        if (sorted[check_i - 1].record.file_index >= sorted[check_i].record.file_index) {
            return error.CorruptedCompiledProgram;
        }
    }
    let source_path_order = OwnedU32List.empty();
    source_path_order.reserve(entry_points.len);
    let ord_i: u32 = 0;
    while (ord_i < entry_point_count) : (ord_i += 1) { source_path_order.push(ord_i); }
    if (source_path_order.len_val > 1) {
        if (p := source_path_order.ptr) {
            const ord_mut = unsafe { p[0..source_path_order.len_val] };
            sgcpSortSourcePathOrder(ord_mut, sorted);
        }
    }
    let places = OwnedU32List.empty();
    places.reserve(sorted.len);
    let p_init: usize = 0;
    while (p_init < sorted.len) : (p_init += 1) { places.push(NO_ENTRY_POINT); }
    let place_i: usize = 0;
    while (place_i < sorted.len) : (place_i += 1) {
        const orig = sorted[place_i].original_index;
        if (*p := places.ptr) {
            unsafe { p[orig] = @as(u32, @intCast(place_i)); }
        }
    }
    const package_names_opt = encodePackageNames(input.package_names, places.slice());
    if (package_names_opt == null) return error.CorruptedCompiledProgram;
    const package_names = package_names_opt.?;
    const path_aliases_opt = encodePathAliases(input.path_aliases);
    if (path_aliases_opt == null) return error.CorruptedCompiledProgram;
    const path_aliases = path_aliases_opt.?;
    const flags: u32 = sgcpBoolFlag(input.preserves_source_paths, PRESERVES_SOURCE_PATHS)
        | sgcpBoolFlag(input.root_below_working_directory != null, HAS_ROOT_BELOW_WORKING_DIRECTORY)
        | sgcpBoolFlag(input.allows_code_from_disk, ALLOWS_CODE_FROM_DISK)
        | sgcpBoolFlag(input.names_plugin, NAMES_PLUGIN)
        | sgcpBoolFlag(input.root_folders_spelled.len > 0, HAS_ROOT_FOLDERS_SPELLED)
        | sgcpBoolFlag(input.root_from_executable != null, HAS_ROOT_FROM_EXECUTABLE)
        | sgcpBoolFlag(input.root_on_build_machine != null, HAS_ROOT_ON_BUILD_MACHINE)
        | sgcpBoolFlag(input.assets_named_at_root.len > 0, HAS_ASSETS_NAMED_AT_ROOT)
        | sgcpBoolFlag(input.levels_above_root != 0, HAS_LEVELS_ABOVE_ROOT)
        | sgcpBoolFlag(input.further_package_names.len > 0, HAS_FURTHER_PACKAGE_NAMES)
        | sgcpBoolFlag(input.refused_data.len > 0, HAS_REFUSED_DATA)
        | sgcpBoolFlag(input.loaders_given_to_build.len > 0, HAS_LOADERS_GIVEN_TO_BUILD)
        | sgcpBoolFlag(input.files_for_file_system_alone.len > 0, HAS_FILES_FOR_FILE_SYSTEM_ALONE);
    const header = CompiledProgramRecord{
        image_offset: image.offset,
        image_length: image.length,
        entry_point_count: entry_point_count,
        flags: flags,
    };
    let tail = OwnedByteBuf.init();
    const header_bytes = @as([RECORD_SIZE]u8, @bitCast(header));
    tail.appendSlice(header_bytes[0..RECORD_SIZE]);
    for (entry of sorted) {
        const rec_bytes = @as([RECORD_SIZE]u8, @bitCast(entry.record));
        tail.appendSlice(rec_bytes[0..RECORD_SIZE]);
    }
    for (ord of source_path_order.slice()) { sgcpAppendU32Le(*tail, ord); }
    for (entry of sorted) {
        sgcpAppendU32Le(*tail, entry.module_path.offset);
        sgcpAppendU32Le(*tail, entry.module_path.length);
    }
    tail.appendSlice(package_names.slice());
    tail.appendSlice(path_aliases.slice());
    if (root := input.root_below_working_directory) {
        if (!sgcpAppendLengthPrefixed(*tail, root)) return error.CorruptedCompiledProgram;
    }
    if (input.root_folders_spelled.len > 0) {
        if (!sgcpAppendLengthPrefixed(*tail, input.root_folders_spelled)) return error.CorruptedCompiledProgram;
    }
    if (root := input.root_from_executable) {
        if (!sgcpAppendLengthPrefixed(*tail, root)) return error.CorruptedCompiledProgram;
    }
    if (root := input.root_on_build_machine) {
        if (!sgcpAppendLengthPrefixed(*tail, root)) return error.CorruptedCompiledProgram;
    }
    if (input.assets_named_at_root.len > 0) {
        if (!sgcpAppendLengthPrefixed(*tail, input.assets_named_at_root)) return error.CorruptedCompiledProgram;
    }
    if (input.levels_above_root != 0) { sgcpAppendU32Le(*tail, input.levels_above_root); }
    const further_bytes = encodeFurtherPackageNames(input.further_package_names);
    tail.appendSlice(further_bytes.slice());
    if (input.refused_data.len > 0) {
        if (!sgcpAppendLengthPrefixed(*tail, input.refused_data)) return error.CorruptedCompiledProgram;
    }
    if (input.loaders_given_to_build.len > 0) {
        if (!sgcpAppendLengthPrefixed(*tail, input.loaders_given_to_build)) return error.CorruptedCompiledProgram;
    }
    if (input.files_for_file_system_alone.len > 0) {
        if (!sgcpAppendLengthPrefixed(*tail, input.files_for_file_system_alone)) return error.CorruptedCompiledProgram;
    }
    builder.appendSlice(tail.slice());
}

fn sgcpPlaceOfEntryPoint(entry_point: u32?, places: []const u32): u32? {
    if (index := entry_point) {
        const idx = @as(usize, index);
        if (idx >= places.len) return null;
        return places[idx];
    }
    return NO_ENTRY_POINT;
}

/// A header of `NAMES_HEADER_SIZE` bytes, one record per name, then the paths.
pub fn encodePackageNames(names: []const CompiledPackageNameInput, places: []const u32): OwnedByteBuf? {
    let order = OwnedUsizeList.empty();
    order.reserve(names.len);
    let i: usize = 0;
    while (i < names.len) : (i += 1) { order.push(i); }
    if (order.len_val > 1) {
        if (p := order.ptr) {
            const ord_mut = unsafe { p[0..order.len_val] };
            sgcpSortPackageNameIndices(ord_mut, names);
        }
    }
    const sorted = order.slice();
    let ci: usize = 1;
    while (ci < sorted.len) : (ci += 1) {
        const prev = names[sorted[ci - 1]].path;
        const curr = names[sorted[ci]].path;
        if (std.mem.order(u8, prev, curr) != .lt) return null;
    }
    let body = OwnedByteBuf.init();
    for (idx of sorted) {
        const name = names[idx];
        if (name.path.len > std.math.maxInt(u32)) return null;
        const req_opt = sgcpPlaceOfEntryPoint(name.required, places);
        if (req_opt == null) return null;
        const imp_opt = sgcpPlaceOfEntryPoint(name.imported, places);
        if (imp_opt == null) return null;
        const hidden_bits: u32 = sgcpBoolFlag(name.hides_other_paths, HIDES_OTHER_PATHS)
            | sgcpBoolFlag(name.is_hidden_from_require, IS_HIDDEN_FROM_REQUIRE)
            | sgcpBoolFlag(name.is_hidden_from_import, IS_HIDDEN_FROM_IMPORT);
        sgcpAppendU32Le(*body, @as(u32, @intCast(name.path.len)));
        sgcpAppendU32Le(*body, req_opt.?);
        sgcpAppendU32Le(*body, imp_opt.?);
        sgcpAppendU32Le(*body, hidden_bits);
    }
    for (idx of sorted) { body.appendSlice(names[idx].path); }
    return addNamesHeader(sorted.len, body.slice());
}

fn addNamesHeader(count: usize, body: []const u8): OwnedByteBuf? {
    if (count > std.math.maxInt(u32) || body.len > std.math.maxInt(u32)) return null;
    let out = OwnedByteBuf.init();
    out.reserve(NAMES_HEADER_SIZE + body.len);
    sgcpAppendU32Le(*out, @as(u32, @intCast(count)));
    sgcpAppendU32Le(*out, @as(u32, @intCast(body.len)));
    out.appendSlice(body);
    return move out;
}

/// The bytes with their header. Empty if there are no names.
fn skipNames(payload: ProgramPayload, at: *usize): ([]const u8)? {
    const head_opt = payload.bytes(at.*, NAMES_HEADER_SIZE);
    const head = head_opt ?? return null;
    const count_opt = sgcpReadU32Le(head[0..4]);
    const size_opt = sgcpReadU32Le(head[4..8]);
    if (count_opt == null || size_opt == null) return null;
    const size_usize = @as(usize, size_opt.?);
    if (size_usize > std.math.maxInt(usize) - NAMES_HEADER_SIZE) return null;
    const total = NAMES_HEADER_SIZE + size_usize;
    const encoded_opt = payload.bytes(at.*, total);
    const encoded = encoded_opt ?? return null;
    at.* += encoded.len;
    if (count_opt.? == 0) return "";
    return encoded;
}

fn sgcpAppendOptText(out: *OwnedByteBuf, text: ([]const u8)?) {
    if (t := text) {
        sgcpAppendU32Le(out, @as(u32, @intCast(t.len)));
        out.appendSlice(t);
    } else { sgcpAppendU32Le(out, std.math.maxInt(u32)); }
}

/// A header of `NAMES_HEADER_SIZE` bytes, then for each name its three strings,
/// each preceded by its length (`u32::MAX` if absent), and a word for `hides_other_paths`.
pub fn encodeFurtherPackageNames(names: []const FurtherPackageName): OwnedByteBuf {
    if (names.len == 0) return OwnedByteBuf.init();
    let body = OwnedByteBuf.init();
    for (name of names) {
        sgcpAppendOptText(*body, name.path.slice());
        const req_slice: ([]const u8)? = if (r := name.required) r.slice() else null;
        const imp_slice: ([]const u8)? = if (im := name.imported) im.slice() else null;
        sgcpAppendOptText(*body, req_slice);
        sgcpAppendOptText(*body, imp_slice);
        sgcpAppendU32Le(*body, if (name.hides_other_paths) 1 else 0);
    }
    const framed = addNamesHeader(names.len, body.slice());
    if (res := framed) return move res;
    return OwnedByteBuf.init();
}

struct Cursor {
    data: []const u8,
    pos: usize = 0,
    fn readU32(*_): u32? {
        if (_.pos + 4 > _.data.len) return null;
        const v = sgcpReadU32Le(_.data[_.pos .. _.pos + 4]);
        _.pos += 4;
        return v;
    }
    fn readOptText(*_): (([]const u8)?)? {
        const len_opt = _.readU32();
        if (len_opt == null) return null;
        const len_u32 = len_opt.?;
        if (len_u32 == std.math.maxInt(u32)) {
            const absent: ([]const u8)? = null;
            return absent;
        }
        const n = @as(usize, len_u32);
        if (_.pos + n > _.data.len) return null;
        const text = _.data[_.pos .. _.pos + n];
        _.pos += n;
        const present: ([]const u8)? = text;
        return present;
    }
    fn isEmpty(): bool { return _.pos == _.data.len; }
}

pub fn readFurtherPackageNames(
    encoded: []const u8,
    entry_point_count: usize,
): OwnedFurtherPackageNameList? {
    * = entry_point_count;
    let cur = Cursor{ data: encoded, pos: 0 };
    const count_opt = cur.readU32();
    if (count_opt == null) return null;
    if (cur.readU32() == null) return null;
    const count = @as(usize, count_opt.?);
    let names = OwnedFurtherPackageNameList.empty();
    names.reserve(count);
    let i: usize = 0;
    while (i < count) : (i += 1) {
        const path_outer = cur.readOptText();
        if (path_outer == null) return null;
        const path_inner = path_outer.?;
        if (path_inner == null) return null;
        const req_outer = cur.readOptText();
        if (req_outer == null) return null;
        const imp_outer = cur.readOptText();
        if (imp_outer == null) return null;
        const hides_opt = cur.readU32();
        if (hides_opt == null) return null;
        names.push(CompiledFurtherPackageName{
            path: path_inner.?,
            required: req_outer.?,
            imported: imp_outer.?,
            hides_other_paths: hides_opt.? != 0,
        });
    }
    if (!cur.isEmpty()) return null;
    const slice = names.slice();
    let ci: usize = 1;
    while (ci < slice.len) : (ci += 1) {
        if (std.mem.order(u8, slice[ci - 1].path, slice[ci].path) != .lt) return null;
    }
    return move names;
}

fn sgcpDecodeEntryPointIndex(index: u32, entry_point_count: usize): (u32?)? {
    if (index == NO_ENTRY_POINT) {
        const none_val: u32? = null;
        return none_val;
    }
    if (@as(usize, index) < entry_point_count) {
        const some_val: u32? = index;
        return some_val;
    }
    return null;
}

pub fn readPackageNames(
    encoded: []const u8,
    entry_point_count: usize,
): OwnedPackageNameList? {
    if (encoded.len < NAMES_HEADER_SIZE) return null;
    const count_opt = sgcpReadU32Le(encoded[0..4]);
    if (count_opt == null) return null;
    const count = @as(usize, count_opt.?);
    const rest = encoded[NAMES_HEADER_SIZE..encoded.len];
    if (count > std.math.maxInt(usize) / PACKAGE_NAME_SIZE) return null;
    const records_len = count * PACKAGE_NAME_SIZE;
    if (records_len > rest.len) return null;
    const records = rest[0..records_len];
    let paths_rest = rest[records_len..rest.len];
    let names = OwnedPackageNameList.empty();
    names.reserve(count);
    let i: usize = 0;
    while (i < count) : (i += 1) {
        const base = i * PACKAGE_NAME_SIZE;
        const path_len = sgcpReadU32Le(records[base .. base + 4]) ?? return null;
        const required_raw = sgcpReadU32Le(records[base + 4 .. base + 8]) ?? return null;
        const imported_raw = sgcpReadU32Le(records[base + 8 .. base + 12]) ?? return null;
        const hidden_raw = sgcpReadU32Le(records[base + 12 .. base + 16]) ?? return null;
        const n = @as(usize, path_len);
        if (n > paths_rest.len) return null;
        const path = paths_rest[0..n];
        paths_rest = paths_rest[n..paths_rest.len];
        const req_dec = sgcpDecodeEntryPointIndex(required_raw, entry_point_count);
        if (req_dec == null) return null;
        const imp_dec = sgcpDecodeEntryPointIndex(imported_raw, entry_point_count);
        if (imp_dec == null) return null;
        names.push(CompiledPackageName{
            path: path,
            required: req_dec.?,
            imported: imp_dec.?,
            hides_other_paths: (hidden_raw & HIDES_OTHER_PATHS) != 0,
            is_hidden_from_require: (hidden_raw & IS_HIDDEN_FROM_REQUIRE) != 0,
            is_hidden_from_import: (hidden_raw & IS_HIDDEN_FROM_IMPORT) != 0,
        });
    }
    if (paths_rest.len != 0) return null;
    const slice = names.slice();
    let ci: usize = 1;
    while (ci < slice.len) : (ci += 1) {
        if (std.mem.order(u8, slice[ci - 1].path, slice[ci].path) != .lt) return null;
    }
    return move names;
}

fn sgcpDecodePackageNamesLazy(encoded: []const u8, entry_point_count: usize): OwnedPackageNameList {
    const decoded = readPackageNames(encoded, entry_point_count);
    if (list := decoded) return move list;
    return OwnedPackageNameList.empty();
}

fn sgcpDecodeFurtherPackageNamesLazy(encoded: []const u8, entry_point_count: usize): OwnedFurtherPackageNameList {
    const decoded = readFurtherPackageNames(encoded, entry_point_count);
    if (list := decoded) return move list;
    return OwnedFurtherPackageNameList.empty();
}

/// The number of aliases, a record per alias, then the three strings of each one after the other.
pub fn encodePathAliases(aliases: []const CompiledPathAliasInput): OwnedByteBuf? {
    if (aliases.len > std.math.maxInt(u32)) return null;
    let bytes = OwnedByteBuf.init();
    sgcpAppendU32Le(*bytes, @as(u32, @intCast(aliases.len)));
    for (alias of aliases) {
        if (alias.folder.len > std.math.maxInt(u32)
            || alias.key.len > std.math.maxInt(u32)
            || alias.target.len > std.math.maxInt(u32))
        { return null; }
        sgcpAppendU32Le(*bytes, @as(u32, @intCast(alias.folder.len)));
        sgcpAppendU32Le(*bytes, @as(u32, @intCast(alias.key.len)));
        sgcpAppendU32Le(*bytes, @as(u32, @intCast(alias.target.len)));
        sgcpAppendU32Le(*bytes, if (alias.kind == .BaseUrl) 1 else 0);
    }
    for (alias of aliases) {
        bytes.appendSlice(alias.folder);
        bytes.appendSlice(alias.key);
        bytes.appendSlice(alias.target);
    }
    return move bytes;
}

pub fn readPathAliases(payload: ProgramPayload, at: *usize): OwnedPathAliasList? {
    const count_bytes = payload.bytes(at.*, @sizeOf(u32)) ?? return null;
    const count_u32 = sgcpReadU32Le(count_bytes) ?? return null;
    const count = @as(usize, count_u32);
    if (at.* > std.math.maxInt(usize) - @sizeOf(u32)) return null;
    const records_at = at.* + @sizeOf(u32);
    if (count > std.math.maxInt(usize) / PATH_ALIAS_SIZE) return null;
    const records_size = count * PATH_ALIAS_SIZE;
    const records = payload.bytes(records_at, records_size) ?? return null;
    if (records_at > std.math.maxInt(usize) - records.len) return null;
    let string_at = records_at + records.len;
    let aliases = OwnedPathAliasList.empty();
    aliases.reserve(count);
    let i: usize = 0;
    while (i < count) : (i += 1) {
        const base = i * PATH_ALIAS_SIZE;
        const folder_len = @as(usize, sgcpReadU32Le(records[base .. base + 4]) ?? return null);
        const key_len = @as(usize, sgcpReadU32Le(records[base + 4 .. base + 8]) ?? return null);
        const target_len = @as(usize, sgcpReadU32Le(records[base + 8 .. base + 12]) ?? return null);
        const is_base_url = sgcpReadU32Le(records[base + 12 .. base + 16]) ?? return null;
        const folder = payload.bytes(string_at, folder_len) ?? return null;
        string_at += folder.len;
        const key = payload.bytes(string_at, key_len) ?? return null;
        string_at += key.len;
        const target = payload.bytes(string_at, target_len) ?? return null;
        string_at += target.len;
        aliases.push(CompiledPathAlias{
            folder: folder,
            key: key,
            target: target,
            kind: if (is_base_url != 0) .BaseUrl else .Paths,
        });
    }
    at.* = string_at;
    return move aliases;
}

fn sgcpReadLengthPrefixed(payload: ProgramPayload, at: *usize): ([]const u8)? {
    const len_bytes = payload.bytes(at.*, @sizeOf(u32)) ?? return null;
    const len_u32 = sgcpReadU32Le(len_bytes) ?? return null;
    const len_usize = @as(usize, len_u32);
    at.* += @sizeOf(u32);
    const data = payload.bytes(at.*, len_usize) ?? return null;
    at.* += len_usize;
    return data;
}

/// Reads a `CompiledProgram` from `payload` starting at `record_at.*`.
pub fn read(
    payload: ProgramPayload,
    record_at: *usize,
    file_count: usize,
): CompiledProgram!CompiledProgramErr {
    const maybe_program = tryRead(payload, record_at, file_count);
    if (prog := maybe_program) return move prog;
    return error.CorruptedCompiledProgram;
}

fn tryRead(
    payload: ProgramPayload,
    record_at: *usize,
    file_count: usize,
): CompiledProgram? {
    const header_slice = payload.bytes(record_at.*, RECORD_SIZE) ?? return null;
    let header_raw: [RECORD_SIZE]u8 = undefined;
    @memcpy(header_raw[0..RECORD_SIZE], header_slice[0..RECORD_SIZE]);
    const header = @as(CompiledProgramRecord, @bitCast(header_raw));
    const entry_point_count = @as(usize, header.entry_point_count);
    if (entry_point_count > file_count) return null;
    if (record_at.* > std.math.maxInt(usize) - RECORD_SIZE) return null;
    const entries_at = record_at.* + RECORD_SIZE;
    if (entry_point_count > std.math.maxInt(usize) / RECORD_SIZE) return null;
    const entries_size = entry_point_count * RECORD_SIZE;
    const entries_bytes = payload.bytes(entries_at, entries_size) ?? return null;
    if (entries_at > std.math.maxInt(usize) - entries_bytes.len) return null;
    const order_at = entries_at + entries_bytes.len;
    if (entry_point_count > std.math.maxInt(usize) / @sizeOf(u32)) return null;
    const order_size = entry_point_count * @sizeOf(u32);
    const order_bytes = payload.bytes(order_at, order_size) ?? return null;
    if (order_at > std.math.maxInt(usize) - order_bytes.len) return null;
    const module_paths_at = order_at + order_bytes.len;
    if (entry_point_count > std.math.maxInt(usize) / @sizeOf(StringPointer)) return null;
    const module_paths_size = entry_point_count * @sizeOf(StringPointer);
    const module_paths_bytes = payload.bytes(module_paths_at, module_paths_size) ?? return null;
    const image_ptr = StringPointer{ offset: header.image_offset, length: header.image_length };
    const image = payload.pointedBytes(image_ptr) ?? return null;
    if (image.len == 0) return null;
    if ((8 + @as(usize, header.image_offset)) % 4096 != 0) return null;
    let entry_points = OwnedEntryPointList.empty();
    entry_points.reserve(entry_point_count);
    let lowest_file_index: usize = 0;
    let i: usize = 0;
    while (i < entry_point_count) : (i += 1) {
        const rec_base = i * RECORD_SIZE;
        let rec_raw: [RECORD_SIZE]u8 = undefined;
        @memcpy(rec_raw[0..RECORD_SIZE], entries_bytes[rec_base .. rec_base + RECORD_SIZE]);
        const rec = @as(CompiledEntryPointRecord, @bitCast(rec_raw));
        const mp_base = i * @sizeOf(StringPointer);
        const mp_off = sgcpReadU32Le(module_paths_bytes[mp_base .. mp_base + 4]) ?? return null;
        const mp_len = sgcpReadU32Le(module_paths_bytes[mp_base + 4 .. mp_base + 8]) ?? return null;
        const mp_ptr = StringPointer{ offset: mp_off, length: mp_len };
        const file_index = @as(usize, rec.file_index);
        if (file_index < lowest_file_index || file_index >= file_count) return null;
        lowest_file_index = file_index + 1;
        const sp_ptr = StringPointer{ offset: rec.source_path_offset, length: rec.source_path_length };
        const source_path = payload.pointedBytes(sp_ptr) ?? return null;
        const module_path = payload.pointedBytes(mp_ptr) ?? return null;
        entry_points.push(CompiledEntryPoint{
            file_index: rec.file_index,
            module_id: rec.module_id,
            source_path: source_path,
            module_path: module_path,
        });
    }
    let source_path_order = OwnedU32List.empty();
    source_path_order.reserve(entry_point_count);
    let oi: usize = 0;
    while (oi < entry_point_count) : (oi += 1) {
        const obase = oi * 4;
        const idx_val = sgcpReadU32Le(order_bytes[obase .. obase + 4]) ?? return null;
        if (@as(usize, idx_val) >= entry_point_count) return null;
        source_path_order.push(idx_val);
    }
    let end = module_paths_at + module_paths_size;
    const package_names_raw = skipNames(payload, *end) ?? return null;
    const path_aliases_opt = readPathAliases(payload, *end);
    if (path_aliases_opt == null) return null;
    let path_aliases = path_aliases_opt.?;
    let root_below_working_directory: ([]const u8)? = null;
    if ((header.flags & HAS_ROOT_BELOW_WORKING_DIRECTORY) != 0) {
        root_below_working_directory = sgcpReadLengthPrefixed(payload, *end) ?? return null;
    }
    let root_folders_spelled: []const u8 = "";
    if ((header.flags & HAS_ROOT_FOLDERS_SPELLED) != 0) {
        root_folders_spelled = sgcpReadLengthPrefixed(payload, *end) ?? return null;
    }
    let root_from_executable: ([]const u8)? = null;
    if ((header.flags & HAS_ROOT_FROM_EXECUTABLE) != 0) {
        root_from_executable = sgcpReadLengthPrefixed(payload, *end) ?? return null;
    }
    let root_on_build_machine: ([]const u8)? = null;
    if ((header.flags & HAS_ROOT_ON_BUILD_MACHINE) != 0) {
        root_on_build_machine = sgcpReadLengthPrefixed(payload, *end) ?? return null;
    }
    let assets_named_at_root: []const u8 = "";
    if ((header.flags & HAS_ASSETS_NAMED_AT_ROOT) != 0) {
        assets_named_at_root = sgcpReadLengthPrefixed(payload, *end) ?? return null;
    }
    let levels_above_root: usize = 0;
    if ((header.flags & HAS_LEVELS_ABOVE_ROOT) != 0) {
        const lvl_bytes = payload.bytes(end, @sizeOf(u32)) ?? return null;
        levels_above_root = @as(usize, sgcpReadU32Le(lvl_bytes) ?? return null);
        end += @sizeOf(u32);
    }
    let further_package_names_raw: []const u8 = "";
    if ((header.flags & HAS_FURTHER_PACKAGE_NAMES) != 0) {
        further_package_names_raw = skipNames(payload, *end) ?? return null;
    }
    let refused_data: []const u8 = "";
    if ((header.flags & HAS_REFUSED_DATA) != 0) {
        refused_data = sgcpReadLengthPrefixed(payload, *end) ?? return null;
    }
    let loaders_given_to_build: []const u8 = "";
    if ((header.flags & HAS_LOADERS_GIVEN_TO_BUILD) != 0) {
        loaders_given_to_build = sgcpReadLengthPrefixed(payload, *end) ?? return null;
    }
    let files_for_file_system_alone: []const u8 = "";
    if ((header.flags & HAS_FILES_FOR_FILE_SYSTEM_ALONE) != 0) {
        files_for_file_system_alone = sgcpReadLengthPrefixed(payload, *end) ?? return null;
    }
    record_at.* = end;
    let backing_file: ImageFile? = null;
    if (f := payload.file) {
        backing_file = ImageFile{
            descriptor: f.descriptor,
            offset: f.offset + @as(i64, header.image_offset),
        };
    }
    let program = CompiledProgram.init(
        image,
        backing_file,
        move entry_points,
        move source_path_order,
        (header.flags & PRESERVES_SOURCE_PATHS) != 0,
    );
    program.withPackageNamesReadLater(
        PackageNamesReadLater.initLazy(package_names_raw, entry_point_count, sgcpDecodePackageNamesLazy),
    );
    program.withRootBelowWorkingDirectory(root_below_working_directory);
    program.withCodeFromDisk((header.flags & ALLOWS_CODE_FROM_DISK) != 0);
    program.withPluginNamed((header.flags & NAMES_PLUGIN) != 0);
    program.withRootFoldersSpelled(root_folders_spelled);
    program.withRootFromExecutable(root_from_executable);
    program.withRootOnBuildMachine(root_on_build_machine);
    program.withAssetsNamedAtRoot(assets_named_at_root);
    program.withRefusedData(refused_data);
    program.withLoadersGivenToBuild(loaders_given_to_build);
    program.withFilesForFileSystemAlone(files_for_file_system_alone);
    program.withLevelsAboveRoot(levels_above_root);
    program.withFurtherPackageNames(
        FurtherPackageNamesReadLater.initLazy(further_package_names_raw, entry_point_count, sgcpDecodeFurtherPackageNamesLazy),
    );
    program.withPathAliases(move path_aliases);
    return move program;
}

fn addAncestorDirectories(dirs: *GraphStringSet, path: []const u8) {
    const root_length = sgcpIndexOfByte(path, '/') ?? path.len;
    let rest = path;
    while (sep := sgcpLastIndexOfByte(rest, '/')) {
        rest = rest[0..sep];
        if (rest.len <= root_length || dirs.insert(rest)) return;
    }
}

pub fn addSourceDirectories(
    dirs: *GraphStringSet,
    files: GraphFileMap,
    program: CompiledProgram,
) {
    if (program.preserves_source_paths) {
        let i: usize = 0;
        while (i < files.len()) : (i += 1) {
            if (key := files.keyAt(i)) {
                if (!isBunStandaloneFilePath(key)) { addAncestorDirectories(dirs, key); }
            }
        }
    }
    for (ep of program.entry_points.slice()) {
        const portable = sgcpToPortable(ep.source_path);
        addAncestorDirectories(dirs, portable.slice());
    }
}

// ============================================================================
// Process-Wide Tracking: Removed Paths, Written Files, FoundOnDisk, Descriptors
// ============================================================================

let REMOVED_PATHS_MUTEX: std.Thread.Mutex = std.Thread.Mutex{};
let REMOVED_PATHS: OwnedBufList = OwnedBufList.empty();
let HAS_REMOVED_PATHS: std.atomic.Value(bool) = std.atomic.Value(bool).init(false);

/// Whether the program has removed `key`, or a folder around it.
pub fn isRemovedByProgram(key: []const u8): bool {
    if (!HAS_REMOVED_PATHS.load(.acquire)) return false;
    REMOVED_PATHS_MUTEX.lock();
    defer REMOVED_PATHS_MUTEX.unlock();
    let i: usize = 0;
    while (i < REMOVED_PATHS.len()) : (i += 1) {
        if (it := REMOVED_PATHS.get(i)) { if (isAtOrBelow(key, it)) return true; }
    }
    return false;
}

pub fn recordRemovedPath(key: []const u8) {
    REMOVED_PATHS_MUTEX.lock();
    defer REMOVED_PATHS_MUTEX.unlock();
    let i: usize = 0;
    while (i < REMOVED_PATHS.len()) : (i += 1) {
        if (it := REMOVED_PATHS.get(i)) { if (isAtOrBelow(key, it)) return; }
    }
    let j: usize = 0;
    while (j < REMOVED_PATHS.len()) {
        if (it := REMOVED_PATHS.get(j)) {
            if (isAtOrBelow(it, key)) {
                REMOVED_PATHS.swapRemove(j);
                continue;
            }
        }
        j += 1;
    }
    REMOVED_PATHS.pushCopy(key);
    HAS_REMOVED_PATHS.store(true, .release);
}

/// A file that nobody asked the build to embed, which the program has written on the disk.
pub struct WrittenFile {
    /// Its path under the root of the executable.
    path: OwnedByteBuf,
    /// Its key in the graph.
    key: OwnedByteBuf,
    path_on_disk: OwnedByteBuf,
    static fn initCopy(path: []const u8, key: []const u8, path_on_disk: []const u8): WrittenFile {
        let p = OwnedByteBuf.init();
        p.appendSlice(path);
        let k = OwnedByteBuf.init();
        k.appendSlice(key);
        let d = OwnedByteBuf.init();
        d.appendSlice(path_on_disk);
        return WrittenFile{ path: move p, key: move k, path_on_disk: move d };
    }
    ~init() {
        _.path.~init();
        _.key.~init();
        _.path_on_disk.~init();
    }
}

struct OwnedWrittenFileList {
    ptr: ([*]WrittenFile!)? = null,
    len_val: usize = 0,
    cap: usize = 0,
    static fn empty(): OwnedWrittenFileList {
        return OwnedWrittenFileList{ ptr: null, len_val: 0, cap: 0 };
    }
    fn len(): usize { return _.len_val; }
    fn reserve(*_, extra: usize) {
        const needed = _.len_val + extra;
        if (needed <= _.cap) return;
        let new_cap: usize = if (_.cap == 0) 8 else _.cap * 2;
        while (new_cap < needed) { new_cap *= 2; }
        unsafe {
            let mem = std.heap.c_allocator.alloc(WrittenFile, new_cap) catch @panic("OOM");
            if (old := _.ptr) {
                let i: usize = 0;
                while (i < _.len_val) : (i += 1) { mem[i] = old[i]; }
                std.heap.c_allocator.free(old[0.._.cap]);
            }
            _.ptr = mem.ptr;
            _.cap = new_cap;
        }
    }
    fn push(*_, move item: WrittenFile) {
        _.reserve(1);
        if (*p := _.ptr) {
            unsafe { p[_.len_val] = move item; }
            _.len_val += 1;
        }
    }
    fn pathAt(idx: usize): ([]const u8)? {
        if (idx >= _.len_val) return null;
        if (p := _.ptr) return unsafe { p[idx].path.slice() };
        return null;
    }
    fn keyAt(idx: usize): ([]const u8)? {
        if (idx >= _.len_val) return null;
        if (p := _.ptr) return unsafe { p[idx].key.slice() };
        return null;
    }
    fn diskPathAt(idx: usize): ([]const u8)? {
        if (idx >= _.len_val) return null;
        if (p := _.ptr) return unsafe { p[idx].path_on_disk.slice() };
        return null;
    }
    ~init() {
        if (*p := _.ptr) {
            let i: usize = 0;
            while (i < _.len_val) : (i += 1) { unsafe { p[i].~init(); } }
            if (_.cap > 0) { unsafe { std.heap.c_allocator.free(p[0.._.cap]); } }
        }
        _.ptr = null;
        _.len_val = 0;
        _.cap = 0;
    }
}

let WRITTEN_FILES_MUTEX: std.Thread.Mutex = std.Thread.Mutex{};
let WRITTEN_FILES: OwnedWrittenFileList = OwnedWrittenFileList.empty();
let HAS_WRITTEN_FILES: std.atomic.Value(bool) = std.atomic.Value(bool).init(false);

pub type VisitPathFn = *const fn (*!?, []const u8) void;

/// `name` as an absolute path without `.` and `..`.
pub fn normalizeSourcePath(name: []const u8): OwnedByteBuf? { return absoluteKey(name); }

pub fn hasWrittenFiles(): bool { return HAS_WRITTEN_FILES.load(.acquire); }

/// Visits the paths under the root of the executable of what the program has written in `folder`.
pub fn forEachWrittenFile(folder: []const u8, visit: VisitPathFn, user_ctx: *!?) {
    if (!hasWrittenFiles()) return;
    WRITTEN_FILES_MUTEX.lock();
    defer WRITTEN_FILES_MUTEX.unlock();
    let i: usize = 0;
    while (i < WRITTEN_FILES.len()) : (i += 1) {
        if (p := WRITTEN_FILES.pathAt(i)) {
            if (isAtOrBelow(p, folder)) {
                if (disk := WRITTEN_FILES.diskPathAt(i)) {
                    if (sgcpPathExists(disk)) { visit(user_ctx, p); }
                }
            }
        }
    }
}

pub fn recordWrittenFile(path: []const u8, key: []const u8, path_on_disk: []const u8) {
    WRITTEN_FILES_MUTEX.lock();
    defer WRITTEN_FILES_MUTEX.unlock();
    let i: usize = 0;
    while (i < WRITTEN_FILES.len()) : (i += 1) {
        if (p := WRITTEN_FILES.pathAt(i)) { if (std.mem.eql(u8, p, path)) return; }
    }
    WRITTEN_FILES.push(WrittenFile.initCopy(path, key, path_on_disk));
    HAS_WRITTEN_FILES.store(true, .release);
}

/// Differs once a file was written.
pub struct FileVersion {
    inode: u64,
    size: u64,
    modified_sec: i64,
    modified_nsec: i64,
    changed_sec: i64,
    changed_nsec: i64,
    static fn read(path: []const u8): FileVersion? {
        if (st := sgcpStatPath(path)) {
            return FileVersion{
                inode: st.ino,
                size: if (st.size > 0) @as(u64, @intCast(st.size)) else 0,
                modified_sec: st.mtim.sec,
                modified_nsec: st.mtim.nsec,
                changed_sec: st.ctim.sec,
                changed_nsec: st.ctim.nsec,
            };
        }
        return null;
    }
    fn eql(other: FileVersion): bool {
        return _.inode == other.inode
            && _.size == other.size
            && _.modified_sec == other.modified_sec
            && _.modified_nsec == other.modified_nsec
            && _.changed_sec == other.changed_sec
            && _.changed_nsec == other.changed_nsec;
    }
}

struct FileFoundOnDisk {
    key: OwnedByteBuf,
    path: OwnedByteBuf,
    version: FileVersion,
    static fn initCopy(key: []const u8, path: []const u8, version: FileVersion): FileFoundOnDisk {
        let k = OwnedByteBuf.init();
        k.appendSlice(key);
        let p = OwnedByteBuf.init();
        p.appendSlice(path);
        return FileFoundOnDisk{ key: move k, path: move p, version: version };
    }
    ~init() {
        _.key.~init();
        _.path.~init();
    }
}

struct OwnedFoundFileList {
    ptr: ([*]FileFoundOnDisk!)? = null,
    len_val: usize = 0,
    cap: usize = 0,
    static fn empty(): OwnedFoundFileList {
        return OwnedFoundFileList{ ptr: null, len_val: 0, cap: 0 };
    }
    fn reserve(*_, extra: usize) {
        const needed = _.len_val + extra;
        if (needed <= _.cap) return;
        let new_cap: usize = if (_.cap == 0) 8 else _.cap * 2;
        while (new_cap < needed) { new_cap *= 2; }
        unsafe {
            let mem = std.heap.c_allocator.alloc(FileFoundOnDisk, new_cap) catch @panic("OOM");
            if (old := _.ptr) {
                let i: usize = 0;
                while (i < _.len_val) : (i += 1) { mem[i] = old[i]; }
                std.heap.c_allocator.free(old[0.._.cap]);
            }
            _.ptr = mem.ptr;
            _.cap = new_cap;
        }
    }
    fn put(*_, key: []const u8, path: []const u8, version: FileVersion) {
        if (idx := _.findIndex(key)) {
            if (*p := _.ptr) {
                unsafe {
                    p[idx].~init();
                    p[idx] = FileFoundOnDisk.initCopy(key, path, version);
                }
            }
            return;
        }
        _.reserve(1);
        if (*p := _.ptr) {
            unsafe { p[_.len_val] = FileFoundOnDisk.initCopy(key, path, version); }
            _.len_val += 1;
        }
    }
    fn findIndex(key: []const u8): usize? {
        let i: usize = 0;
        while (i < _.len_val) : (i += 1) {
            if (p := _.ptr) {
                const k = unsafe { p[i].key.slice() };
                if (std.mem.eql(u8, k, key)) return i;
            }
        }
        return null;
    }
    fn pathAt(idx: usize): ([]const u8)? {
        if (idx >= _.len_val) return null;
        if (p := _.ptr) return unsafe { p[idx].path.slice() };
        return null;
    }
    fn versionAt(idx: usize): FileVersion? {
        if (idx >= _.len_val) return null;
        if (p := _.ptr) return unsafe { p[idx].version };
        return null;
    }
    ~init() {
        if (*p := _.ptr) {
            let i: usize = 0;
            while (i < _.len_val) : (i += 1) { unsafe { p[i].~init(); } }
            if (_.cap > 0) { unsafe { std.heap.c_allocator.free(p[0.._.cap]); } }
        }
        _.ptr = null;
        _.len_val = 0;
        _.cap = 0;
    }
}

/// What the disk had of the program when the program was about to start its first process or remove a folder.
pub struct FoundOnDisk {
    files: OwnedFoundFileList,
    paths: GraphStringSet,
    static fn empty(): FoundOnDisk {
        return FoundOnDisk{
            files: OwnedFoundFileList.empty(),
            paths: GraphStringSet.empty(),
        };
    }
    /// Returns true if the disk has `folder`, a folder of the program. Then it has the folders around it too.
    fn findFolder(*_, folder: []const u8, missing: *GraphStringSet): bool {
        if (_.paths.contains(folder) || missing.contains(folder)) { return _.paths.contains(folder); }
        if (!sgcpPathExists(folder)) {
            missing.put(folder);
            return false;
        }
        let around: ([]const u8)? = folder;
        while (cur := around) {
            if (_.paths.contains(cur)) break;
            _.paths.put(cur);
            around = sgcpDirname(cur);
        }
        return true;
    }
    ~init() {
        _.files.~init();
        _.paths.~init();
    }
}

let FOUND_ON_DISK_MUTEX: std.Thread.Mutex = std.Thread.Mutex{};
let FOUND_ON_DISK_INIT: bool = false;
let FOUND_ON_DISK_STATE: FoundOnDisk = FoundOnDisk.empty();
let FOUND_BEFORE_PROC_INIT: bool = false;
let FOUND_BEFORE_PROC_HAS_OWN: bool = false;
let FOUND_BEFORE_PROC_STATE: FoundOnDisk = FoundOnDisk.empty();

/// Whether the disk had `path`, or the nearest folder around it that is known, and has it no longer.
pub fn hasVanished(path: []const u8): bool {
    FOUND_ON_DISK_MUTEX.lock();
    defer FOUND_ON_DISK_MUTEX.unlock();
    if (!FOUND_ON_DISK_INIT || FOUND_ON_DISK_STATE.paths.count() == 0) return false;
    let nearest: ([]const u8)? = path;
    while (cur := nearest) {
        if (FOUND_ON_DISK_STATE.paths.contains(cur)) { return !sgcpPathExists(cur); }
        nearest = sgcpDirname(cur);
    }
    return false;
}

/// Loads the graph file at a 64 KiB aligned address via mmap (Unix) or aligned pread (Windows).
pub fn loadGraphFileAtItsAddress(
    descriptor: std.posix.fd_t,
    offset: usize,
    size: usize,
): ([*]u8!)!CompiledProgramErr {
    if (size == 0) return error.CorruptedCompiledProgram;
    if (builtin.os.tag != .windows) {
        const reserve_len = size + ALIGNMENT_OF_PROGRAMS;
        const anon_flags = std.posix.MAP{ .TYPE = .PRIVATE, .ANONYMOUS = true };
        const reserved = std.posix.mmap(
            null,
            reserve_len,
            std.posix.PROT.NONE,
            anon_flags,
            -1,
            0,
        ) catch return error.MmapFailed;
        const base_addr = unsafe { @intFromPtr(reserved.ptr) };
        const rem = base_addr % ALIGNMENT_OF_PROGRAMS;
        const aligned_addr = if (rem == 0) base_addr else base_addr + (ALIGNMENT_OF_PROGRAMS - rem);
        const target_ptr: [*]align(std.heap.page_size_min) u8 = unsafe { @ptrFromInt(aligned_addr) };
        const fixed_flags = std.posix.MAP{ .TYPE = .PRIVATE, .FIXED = true };
        const mapped = std.posix.mmap(
            target_ptr,
            size,
            std.posix.PROT.READ | std.posix.PROT.WRITE,
            fixed_flags,
            descriptor,
            @as(u64, offset),
        ) catch return error.MmapFailed;
        return mapped.ptr;
    } else {
        const mem = unsafe { std.heap.c_allocator.alloc(u8, size) } catch return error.OutOfMemory;
        @memset(mem, 0);
        let total: usize = 0;
        while (total < size) {
            const n = std.posix.pread(descriptor, mem[total..size], @as(u64, offset + total)) catch return error.IoError;
            if (n == 0) break;
            total += n;
        }
        if (total != size) return error.CorruptedCompiledProgram;
        return mem.ptr;
    }
}

// ============================================================================
// Descriptor Tracking (Unix)
// ============================================================================

pub struct Descriptor {
    opened: GraphStat,
    path: []const u8,
}

struct DescriptorSlot {
    active: bool = false,
    desc: Descriptor = Descriptor{ opened: GraphStat{}, path: "" },
}

struct OwnedDescriptorTable {
    ptr: ([*]DescriptorSlot!)? = null,
    len_val: usize = 0,
    cap: usize = 0,
    static fn empty(): OwnedDescriptorTable {
        return OwnedDescriptorTable{ ptr: null, len_val: 0, cap: 0 };
    }
    fn ensureIndex(*_, index: usize) {
        if (index < _.len_val) return;
        const needed = index + 1;
        if (needed > _.cap) {
            let new_cap: usize = if (_.cap == 0) 16 else _.cap * 2;
            while (new_cap < needed) { new_cap *= 2; }
            unsafe {
                const mem = std.heap.c_allocator.alloc(DescriptorSlot, new_cap) catch @panic("OOM");
                if (old := _.ptr) {
                    @memcpy(mem[0.._.len_val], old[0.._.len_val]);
                    std.heap.c_allocator.free(old[0.._.cap]);
                }
                _.ptr = mem.ptr;
                _.cap = new_cap;
            }
        }
        if (*p := _.ptr) {
            let i = _.len_val;
            while (i < needed) : (i += 1) {
                unsafe { p[i] = DescriptorSlot{}; }
            }
        }
        _.len_val = needed;
    }
    fn getSlot(index: usize): DescriptorSlot? {
        if (index >= _.len_val) return null;
        if (p := _.ptr) return unsafe { p[index] };
        return null;
    }
    fn setSlot(*_, index: usize, slot: DescriptorSlot) {
        _.ensureIndex(index);
        if (*p := _.ptr) {
            unsafe { p[index] = slot; }
        }
    }
    fn clearSlot(*_, index: usize) {
        if (index >= _.len_val) return;
        if (*p := _.ptr) {
            unsafe { p[index].active = false; }
        }
    }
    ~init() {
        if (_.cap > 0) {
            if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap]); } }
            _.ptr = null;
            _.len_val = 0;
            _.cap = 0;
        }
    }
}

let DESCRIPTORS_MUTEX: std.Thread.Mutex = std.Thread.Mutex{};
let DESCRIPTORS: OwnedDescriptorTable = OwnedDescriptorTable.empty();
let DESCRIPTOR_FILTER: std.atomic.Value(u64) = std.atomic.Value(u64).init(0);

let WRITTEN_BY_POOL_MUTEX: std.Thread.Mutex = std.Thread.Mutex{};
let WRITTEN_BY_POOL: OwnedBufList = OwnedBufList.empty();
let HAS_WRITTEN_BY_POOL: std.atomic.Value(bool) = std.atomic.Value(bool).init(false);

pub fn hasWaitingDescriptors(): bool {
    if (builtin.os.tag == .windows) return false;
    return HAS_WRITTEN_BY_POOL.load(.acquire);
}

pub fn hasDescriptors(): bool {
    if (builtin.os.tag == .windows) return false;
    return DESCRIPTOR_FILTER.load(.monotonic) != 0;
}

pub fn filterBit(fd: std.posix.fd_t): u64 {
    if (fd < 0) return 0;
    const shift: u6 = @as(u6, @intCast(@as(u64, @intCast(fd)) % 64));
    return @as(u64, 1) << shift;
}

/// Whether `statDescriptor` gives the time at which a file was made.
pub fn hasBirthTime(): bool {
    if (builtin.os.tag == .linux) return false;
    return true;
}

/// Whether a descriptor still names the file that it named when `opened` was taken.
pub fn isSameFile(now: GraphStat, opened: GraphStat, check_birth_time: bool): bool {
    if (now.dev != opened.dev || now.ino != opened.ino || now.nlink != opened.nlink) { return false; }
    if (check_birth_time && !now.birthtim.eql(opened.birthtim)) { return false; }
    return true;
}

pub fn statDescriptor(fd: std.posix.fd_t): GraphStat!CompiledProgramErr {
    if (builtin.os.tag == .windows) return error.SyscallFailed;
    const st = std.posix.fstat(fd) catch return error.SyscallFailed;
    return sgcpPosixStatFromStd(st);
}

/// `fd` is about to be closed. From then on, any file may have its number.
pub fn forgetDescriptor(fd: std.posix.fd_t) {
    if (builtin.os.tag == .windows || fd < 0) return;
    if ((DESCRIPTOR_FILTER.load(.monotonic) & filterBit(fd)) == 0) return;
    DESCRIPTORS_MUTEX.lock();
    defer DESCRIPTORS_MUTEX.unlock();
    DESCRIPTORS.clearSlot(@as(usize, @intCast(fd)));
}

pub type ReadFdCallbackFn = *const fn (*!?) isize;

/// Calls `read_fn`, holding `DESCRIPTORS_MUTEX` if `fd` is currently tracked as an embedded file.
pub fn readDescriptor(fd: std.posix.fd_t, read_fn: ReadFdCallbackFn, user_ctx: *!?): isize {
    if (builtin.os.tag == .windows || fd < 0) return read_fn(user_ctx);
    if ((DESCRIPTOR_FILTER.load(.monotonic) & filterBit(fd)) == 0) { return read_fn(user_ctx); }
    DESCRIPTORS_MUTEX.lock();
    const slot_opt = DESCRIPTORS.getSlot(@as(usize, @intCast(fd)));
    let is_embedded = false;
    if (slot := slot_opt) {
        if (slot.active) {
            const now_res = statDescriptor(fd) catch null;
            if (now := now_res) { is_embedded = isSameFile(now, slot.desc.opened, hasBirthTime()); }
        }
    }
    if (!is_embedded) {
        DESCRIPTORS_MUTEX.unlock();
        return read_fn(user_ctx);
    }
    defer DESCRIPTORS_MUTEX.unlock();
    return read_fn(user_ctx);
}

/// `fd` reads the file at `path` from here on, from the same offset, if `opened` still matches.
fn sgcpReopenAt(fd: std.posix.fd_t, path: []const u8, opened: GraphStat): bool!CompiledProgramErr {
    if (builtin.os.tag == .windows) return false;
    if (path.len == 0 || path.len >= std.fs.max_path_bytes) return error.IoError;
    let zbuf: [std.fs.max_path_bytes]u8 = undefined;
    @memcpy(zbuf[0..path.len], path);
    zbuf[path.len] = 0;
    const zslice: [:0]const u8 = zbuf[0..path.len :0];
    const open_flags = std.posix.O{ .ACCMODE = .RDONLY, .CLOEXEC = true };
    const opened_fd = std.posix.openZ(zslice, open_flags, 0) catch return error.IoError;
    defer std.posix.close(opened_fd);
    const offset = std.posix.lseek_CUR_get(fd) catch return error.IoError;
    std.posix.lseek_SET(opened_fd, offset) catch return error.IoError;
    const now_res = statDescriptor(fd) catch return false;
    if (!isSameFile(now_res, opened, hasBirthTime())) return false;
    std.posix.dup2(opened_fd, fd) catch return error.SyscallFailed;
    return true;
}

/// Cache of discovered disk sources per folder (`StringArrayHashMap<Option<Box<[u8]>>>`).
struct SourceOnDiskCacheEntry {
    folder: OwnedByteBuf,
    has_path: bool,
    below_path: OwnedByteBuf,
    static fn initCopy(folder: []const u8, below: ([]const u8)?): SourceOnDiskCacheEntry {
        let f = OwnedByteBuf.init();
        f.appendSlice(folder);
        let b = OwnedByteBuf.init();
        let has_p = false;
        if (bp := below) {
            b.appendSlice(bp);
            has_p = true;
        }
        return SourceOnDiskCacheEntry{ folder: move f, has_path: has_p, below_path: move b };
    }
    ~init() {
        _.folder.~init();
        _.below_path.~init();
    }
}

pub struct SourcesOnDiskCache {
    mutex: std.Thread.Mutex = std.Thread.Mutex{},
    ptr: ([*]SourceOnDiskCacheEntry!)? = null,
    len_val: usize = 0,
    cap: usize = 0,
    static fn empty(): SourcesOnDiskCache {
        return SourcesOnDiskCache{ mutex: std.Thread.Mutex{}, ptr: null, len_val: 0, cap: 0 };
    }
    fn reserveUnlocked(*_, extra: usize) {
        const needed = _.len_val + extra;
        if (needed <= _.cap) return;
        let new_cap: usize = if (_.cap == 0) 8 else _.cap * 2;
        while (new_cap < needed) { new_cap *= 2; }
        unsafe {
            let mem = std.heap.c_allocator.alloc(SourceOnDiskCacheEntry, new_cap) catch @panic("OOM");
            if (old := _.ptr) {
                let i: usize = 0;
                while (i < _.len_val) : (i += 1) { mem[i] = old[i]; }
                std.heap.c_allocator.free(old[0.._.cap]);
            }
            _.ptr = mem.ptr;
            _.cap = new_cap;
        }
    }
    /// Returns 0 = not cached, 1 = cached as absent (None), 2 = cached as present (written to `out`).
    fn lookup(*_, folder: []const u8, out: *OwnedByteBuf): u8 {
        _.mutex.lock();
        defer _.mutex.unlock();
        let i: usize = 0;
        while (i < _.len_val) : (i += 1) {
            if (p := _.ptr) {
                const k = unsafe { p[i].folder.slice() };
                if (std.mem.eql(u8, k, folder)) {
                    const has_p = unsafe { p[i].has_path };
                    if (!has_p) return 1;
                    const bp = unsafe { p[i].below_path.slice() };
                    out.clear();
                    out.appendSlice(bp);
                    return 2;
                }
            }
        }
        return 0;
    }
    fn put(*_, folder: []const u8, below: ([]const u8)?) {
        _.mutex.lock();
        defer _.mutex.unlock();
        let i: usize = 0;
        while (i < _.len_val) : (i += 1) {
            if (*p := _.ptr) {
                const k = unsafe { p[i].folder.slice() };
                if (std.mem.eql(u8, k, folder)) {
                    unsafe {
                        p[i].~init();
                        p[i] = SourceOnDiskCacheEntry.initCopy(folder, below);
                    }
                    return;
                }
            }
        }
        _.reserveUnlocked(1);
        if (*p := _.ptr) {
            unsafe { p[_.len_val] = SourceOnDiskCacheEntry.initCopy(folder, below); }
            _.len_val += 1;
        }
    }
    fn insertAbsentIfMissing(*_, folder: []const u8) {
        _.mutex.lock();
        defer _.mutex.unlock();
        let i: usize = 0;
        while (i < _.len_val) : (i += 1) {
            if (p := _.ptr) {
                const k = unsafe { p[i].folder.slice() };
                if (std.mem.eql(u8, k, folder)) return;
            }
        }
        _.reserveUnlocked(1);
        if (*p := _.ptr) {
            unsafe { p[_.len_val] = SourceOnDiskCacheEntry.initCopy(folder, null); }
            _.len_val += 1;
        }
    }
    ~init() {
        if (*p := _.ptr) {
            let i: usize = 0;
            while (i < _.len_val) : (i += 1) { unsafe { p[i].~init(); } }
            if (_.cap > 0) { unsafe { std.heap.c_allocator.free(p[0.._.cap]); } }
        }
        _.ptr = null;
        _.len_val = 0;
        _.cap = 0;
    }
}

// ============================================================================
// StandaloneGraphView: All CompiledProgram Methods on StandaloneModuleGraph
// ============================================================================

pub struct KnownFolderSplit {
    level: usize,
    below: []const u8,
}

pub struct NamedAlikeFolders {
    as_read: OwnedByteBuf,
    others: OwnedBufList,
    ~init() {
        _.as_read.~init();
        _.others.~init();
    }
}

pub struct SharedLibraryEntry {
    path: []const u8,
    contents: []const u8,
}

pub struct OwnedSharedLibraryList {
    ptr: ([*]SharedLibraryEntry!)? = null,
    len_val: usize = 0,
    cap: usize = 0,
    static fn empty(): OwnedSharedLibraryList {
        return OwnedSharedLibraryList{ ptr: null, len_val: 0, cap: 0 };
    }
    fn len(): usize { return _.len_val; }
    fn reserve(*_, extra: usize) {
        const needed = _.len_val + extra;
        if (needed <= _.cap) return;
        let new_cap: usize = if (_.cap == 0) 8 else _.cap * 2;
        while (new_cap < needed) { new_cap *= 2; }
        unsafe {
            const mem = std.heap.c_allocator.alloc(SharedLibraryEntry, new_cap) catch @panic("OOM");
            if (old := _.ptr) {
                @memcpy(mem[0.._.len_val], old[0.._.len_val]);
                std.heap.c_allocator.free(old[0.._.cap]);
            }
            _.ptr = mem.ptr;
            _.cap = new_cap;
        }
    }
    fn push(*_, entry: SharedLibraryEntry) {
        _.reserve(1);
        if (*p := _.ptr) {
            unsafe { p[_.len_val] = entry; }
            _.len_val += 1;
        }
    }
    fn slice(): []const SharedLibraryEntry {
        if (_.len_val == 0) return [];
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        return [];
    }
    ~init() {
        if (_.cap > 0) {
            if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap]); } }
            _.ptr = null;
            _.len_val = 0;
            _.cap = 0;
        }
    }
}

pub struct DescriptorPayloadResult {
    payload: ProgramPayload,
    length: usize,
}

struct FirstOtherModuleCtx {
    exclude: []const u8,
    found: OwnedByteBuf,
    has_found: bool,
}

fn sgcpFirstOtherModuleCb(path: []const u8, raw_ctx: *!?): bool {
    if (ctx_ptr := raw_ctx) {
        const ctx: *FirstOtherModuleCtx! = unsafe { @ptrCast(@alignCast(ctx_ptr)) };
        const excl = unsafe { ctx.exclude };
        if (!std.mem.eql(u8, path, excl)) {
            unsafe {
                ctx.found.clear();
                ctx.found.appendSlice(path);
                ctx.has_found = true;
            }
            return false;
        }
    }
    return true;
}

struct FolderPair {
    folder_in_graph: []const u8,
    folder: []const u8,
}

struct OwnedFolderPairList {
    ptr: ([*]FolderPair!)? = null,
    len_val: usize = 0,
    cap: usize = 0,
    static fn empty(): OwnedFolderPairList {
        return OwnedFolderPairList{ ptr: null, len_val: 0, cap: 0 };
    }
    fn reserve(*_, extra: usize) {
        const needed = _.len_val + extra;
        if (needed <= _.cap) return;
        let new_cap: usize = if (_.cap == 0) 8 else _.cap * 2;
        while (new_cap < needed) { new_cap *= 2; }
        unsafe {
            const mem = std.heap.c_allocator.alloc(FolderPair, new_cap) catch @panic("OOM");
            if (old := _.ptr) {
                @memcpy(mem[0.._.len_val], old[0.._.len_val]);
                std.heap.c_allocator.free(old[0.._.cap]);
            }
            _.ptr = mem.ptr;
            _.cap = new_cap;
        }
    }
    fn push(*_, pair: FolderPair) {
        _.reserve(1);
        if (*p := _.ptr) {
            unsafe { p[_.len_val] = pair; }
            _.len_val += 1;
        }
    }
    fn slice(): []const FolderPair {
        if (_.len_val == 0) return [];
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        return [];
    }
    ~init() {
        if (_.cap > 0) {
            if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap]); } }
            _.ptr = null;
            _.len_val = 0;
            _.cap = 0;
        }
    }
}

/// Optional test counter for `findListedSource` directory opens.
let SGCP_FOLDERS_READ_COUNT: std.atomic.Value(usize) = std.atomic.Value(usize).init(0);

pub fn resetFoldersReadCount() { SGCP_FOLDERS_READ_COUNT.store(0, .monotonic); }

pub fn getFoldersReadCount(): usize { return SGCP_FOLDERS_READ_COUNT.load(.monotonic); }

/// Self-contained StandaloneModuleGraph view exposing all compiled-program graph operations.
pub struct StandaloneGraphView {
    files: GraphFileMap,
    dirs: GraphStringSet,
    entry_point_id: u32 = 0,
    compiled_program: CompiledProgram? = null,
    sources_on_disk: SourcesOnDiskCache,
    static fn empty(): StandaloneGraphView {
        return StandaloneGraphView{
            files: GraphFileMap.empty(),
            dirs: GraphStringSet.empty(),
            entry_point_id: 0,
            compiled_program: null,
            sources_on_disk: SourcesOnDiskCache.empty(),
        };
    }
    fn addFile(*_, key: []const u8, file: GraphFile) {
        _.files.put(key, file);
        addAncestorDirectories(*_.dirs, key);
    }
    fn setCompiledProgram(*_, move prog: CompiledProgram?) {
        if (*old := _.compiled_program) { old.~init(); }
        _.compiled_program = move prog;
        if (p := _.compiled_program) { addSourceDirectories(*_.dirs, _.files, p); }
    }
    /// Loads the payload header & maps the graph file from `descriptor` at `offset` (page-aligned).
    static fn loadPayloadFromDescriptorAt(
        descriptor: std.posix.fd_t,
        offset: usize,
    ): DescriptorPayloadResult!CompiledProgramErr {
        const st = std.posix.fstat(descriptor) catch return error.IoError;
        if (st.size < 0) return error.CorruptedCompiledProgram;
        const total_size = @as(usize, @intCast(st.size));
        if (offset > total_size) return error.CorruptedCompiledProgram;
        const size = total_size - offset;
        if (size < PAYLOAD_HEADER_SIZE) return error.CorruptedCompiledProgram;
        const base_ptr = loadGraphFileAtItsAddress(descriptor, offset, size)?;
        const hdr_slice = unsafe { base_ptr[0..PAYLOAD_HEADER_SIZE] };
        const length_opt = sgcpReadU64Le(hdr_slice);
        if (length_opt == null) return error.CorruptedCompiledProgram;
        const length_u64 = length_opt.?;
        if (length_u64 > @as(u64, size - PAYLOAD_HEADER_SIZE)) return error.CorruptedCompiledProgram;
        const img_file = ImageFile{
            descriptor: @as(isize, @intCast(descriptor)),
            offset: @as(i64, @intCast(offset + PAYLOAD_HEADER_SIZE)),
        };
        const payload_ptr: [*]const u8! = unsafe { (base_ptr[PAYLOAD_HEADER_SIZE..size]).ptr };
        const payload_len = @as(usize, @intCast(length_u64));
        return DescriptorPayloadResult{
            payload: ProgramPayload{
                base: payload_ptr,
                length: payload_len,
                file: img_file,
            },
            length: payload_len,
        };
    }
    /// What the file of `fromDescriptor` holds after the graph.
    static fn readAfterGraph(descriptor: std.posix.fd_t): OwnedByteBuf? {
        let header: [8]u8 = [ 0, 0, 0, 0, 0, 0, 0, 0 ];
        const n_hdr = std.posix.pread(descriptor, header[0..8], 0) catch return null;
        if (n_hdr != PAYLOAD_HEADER_SIZE) return null;
        const len_opt = sgcpReadU64Le(header[0..8]);
        if (len_opt == null) return null;
        const len_u64 = len_opt.?;
        if (len_u64 > @as(u64, std.math.maxInt(i64)) - @as(u64, PAYLOAD_HEADER_SIZE)) return null;
        const start = len_u64 + @as(u64, PAYLOAD_HEADER_SIZE);
        let bytes = OwnedByteBuf.init();
        let chunk: [4096]u8 = undefined;
        while (true) {
            const count = std.posix.pread(descriptor, chunk[0..4096], start + @as(u64, bytes.len_val)) catch return null;
            if (count == 0) break;
            bytes.appendSlice(chunk[0..count]);
        }
        return move bytes;
    }
    fn lookupFile(key: []const u8): GraphFile? { return _.files.get(key); }
    fn findRef(*_, name: []const u8): GraphFile? {
        if (f := _.files.get(name)) { if (!isRemovedByProgram(f.name) && !_.hasFileVanished(f.name)) return f; }
        if (isBunStandaloneFilePath(name)) {
            const norm = sgcpNormalizeDirPath(name);
            if (!requestsDirectory(name) && !_.traversesNonDirectory(name)) {
                if (f2 := _.files.get(norm.slice())) {
                    if (!isRemovedByProgram(f2.name) && !_.hasFileVanished(f2.name)) return f2;
                }
            }
            if (mounted := _.keyOfFileAboveRoot(name)) {
                if (f3 := _.files.get(mounted.slice())) {
                    if (!isRemovedByProgram(f3.name) && !_.hasFileVanished(f3.name)) return f3;
                }
            }
            if (!requestsDirectory(name) && !_.traversesNonDirectory(name)) {
                if (root_key := _.rootAssetKey(norm.slice())) {
                    if (f4 := _.files.get(root_key.slice())) {
                        if (!isRemovedByProgram(f4.name) && !_.hasFileVanished(f4.name)) return f4;
                    }
                }
            }
            return null;
        }
        return _.findAtSourcePath(name);
    }
    fn findDir(path: []const u8): bool {
        let buf = OwnedByteBuf.init();
        return _.directoryKey(path, *buf);
    }
    fn stat(*_, path: []const u8): GraphStat? {
        if (f := _.findRef(path)) {
            let s = GraphStat.regularFileStat(@as(i64, @intCast(f.contents().len)));
            _.fillStatForFileSystemAlone(f.name, *s);
            return s;
        }
        if (_.findDir(path)) { return GraphStat.dirStat(); }
        return _.sourcePathStat(path);
    }
    /// Whether a listing of `path` comes from the graph.
    fn ownsDirectory(path: []const u8): bool {
        if (isBunStandaloneFilePath(path)) return true;
        if (_.compiled_program == null) return false;
        let buffer = OwnedByteBuf.init();
        return _.directoryKey(path, *buffer);
    }
    fn findCommonStartOfSourcePaths(program: CompiledProgram): OwnedByteBuf? {
        let has_common = false;
        let common: []const u8 = "";
        for (ep of program.entry_points.slice()) {
            if (!has_common) {
                common = ep.source_path;
                has_common = true;
            } else {
                let n: usize = 0;
                const limit = @min(common.len, ep.source_path.len);
                while (n < limit && common[n] == ep.source_path[n]) : (n += 1) {}
                common = common[0..n];
            }
        }
        let i: usize = 0;
        while (i < _.files.len()) : (i += 1) {
            if (key := _.files.keyAt(i)) {
                if (isBunStandaloneFilePath(key)) continue;
                if (!has_common) {
                    common = key;
                    has_common = true;
                } else {
                    let n: usize = 0;
                    const limit = @min(common.len, key.len);
                    while (n < limit && common[n] == key[n]) : (n += 1) {}
                    common = common[0..n];
                }
            }
        }
        if (!has_common) return null;
        let out = OwnedByteBuf.init();
        out.appendSlice(common);
        return move out;
    }
    /// How long the folders above the folder in which the program was built are,
    /// the nearest first, as far up as code lay.
    static fn findFoldersAboveRootWithCode(program: CompiledProgram): OwnedUsizeList {
        const root_opt = program.rootOnBuildMachine();
        if (root_opt == null) return OwnedUsizeList.empty();
        let lengths = OwnedUsizeList.empty();
        const root = root_opt.?;
        let folder = sgcpStripSuffix(root, "/") ?? root;
        const levels = program.levelsAboveRoot();
        let step: usize = 1;
        while (step < levels) : (step += 1) {
            if (end := sgcpLastIndexOfByte(folder, '/')) {
                folder = folder[0..end];
                lengths.push(end);
            } else { break; }
        }
        return move lengths;
    }
    /// How many folders above the build root the nearest one lies that `key` is or lies below,
    /// and what of `key` stands behind it.
    static fn splitAtKnownFolder(
        root: []const u8,
        lengths: []const usize,
        key: []const u8,
    ): KnownFolderSplit? {
        const root_trimmed = sgcpStripSuffix(root, "/") ?? root;
        if (below := sgcpStripPrefix(key, root_trimmed)) {
            if (below.len == 0) return KnownFolderSplit{ level: 0, below: "" };
            if (below[0] == '/') return KnownFolderSplit{ level: 0, below: below[1..below.len] };
        }
        let idx: usize = 0;
        while (idx < lengths.len) : (idx += 1) {
            const folder = root[0..lengths[idx]];
            if (below := sgcpStripPrefix(key, folder)) {
                if (below.len == 0) return KnownFolderSplit{ level: idx + 1, below: "" };
                if (below[0] == '/') return KnownFolderSplit{ level: idx + 1, below: below[1..below.len] };
            }
        }
        return null;
    }
    /// The path in the executable of what lay at `below`, `level` folders above the build root,
    /// and a `/` behind it. `null` where it does not fit.
    static fn spellUnderOwnRoot(
        program: CompiledProgram,
        level: usize,
        below: []const u8,
        buffer: []u8,
    ): ([]const u8)? {
        let start: []const u8 = BASE_PUBLIC_PATH_WITH_DEFAULT_SUFFIX;
        let folders: usize = 0;
        if (level != 0) {
            start = BASE_PUBLIC_PATH;
            const max_levels = program.levelsAboveRoot() + 1;
            if (level > max_levels) return null;
            folders = max_levels - level;
        }
        const up = start.len + 5 * folders;
        const end = up + below.len;
        if (end + 1 > buffer.len) return null;
        @memcpy(buffer[0..start.len], start);
        let f: usize = 0;
        while (f < folders) : (f += 1) {
            const pos = start.len + f * 5;
            @memcpy(buffer[pos .. pos + 5], "_.._/");
        }
        @memcpy(buffer[up..end], below);
        buffer[end] = '/';
        return buffer[0 .. end + 1];
    }
    /// `key`, as `absoluteKey` makes it, under the root of the executable, as the loader reads it.
    static fn keyUnderOwnRoot(program: CompiledProgram, key: []const u8): OwnedByteBuf? {
        if (program.preserves_source_paths) return null;
        const own_root = BASE_PUBLIC_PATH_WITH_DEFAULT_SUFFIX;
        if (isBunStandaloneFilePath(key)) {
            const joined = program.joinPublicFilePath(own_root, key);
            if (j := joined) {
                let out = OwnedByteBuf.init();
                out.appendSlice(j.slice());
                return move out;
            }
            return null;
        }
        if (builtin.os.tag == .windows) {
            const pub_p = program.publicPathOfSource(own_root, key);
            if (p := pub_p) {
                let out = OwnedByteBuf.init();
                out.appendSlice(p.slice());
                return move out;
            }
            return null;
        }
        const root_opt = program.rootOnBuildMachine();
        if (root_opt == null) return null;
        const root = root_opt.?;
        const lengths = StandaloneGraphView.findFoldersAboveRootWithCode(program);
        const split_opt = StandaloneGraphView.splitAtKnownFolder(root, lengths.slice(), key);
        if (split_opt == null) return null;
        const split = split_opt.?;
        const most = own_root.len + 5 * program.levelsAboveRoot() + split.below.len + 1;
        let out = OwnedByteBuf.allocZeroed(most);
        const spelled_opt = StandaloneGraphView.spellUnderOwnRoot(program, split.level, split.below, out.sliceMut());
        if (spelled_opt == null) return null;
        const spelled_len = spelled_opt.?.len;
        const extra_trim: usize = if (split.below.len == 0) 2 else 1;
        out.len_val = if (spelled_len >= extra_trim) spelled_len - extra_trim else 0;
        return move out;
    }
    /// Whether `key`, as `absoluteKey` makes it, can be a file or directory that the graph
    /// answers for outside of its own root.
    fn isNearSourcePaths(program: CompiledProgram, key: []const u8): bool {
        if (builtin.os.tag == .windows) return true;
        const root_opt = program.rootOnBuildMachine();
        if (root_opt != null && !program.preserves_source_paths) {
            const root = root_opt.?;
            const lengths = StandaloneGraphView.findFoldersAboveRootWithCode(program);
            const len_slice = lengths.slice();
            const nearest = sgcpStripSuffix(root, "/") ?? root;
            const highest = if (len_slice.len > 0) root[0..len_slice[len_slice.len - 1]] else nearest;
            if (!sgcpHasPrefix(key, highest)) {
                if (below := sgcpStripPrefix(highest, key)) { return sgcpHasPrefix(below, "/"); }
                return false;
            }
            const split_opt = StandaloneGraphView.splitAtKnownFolder(root, len_slice, key);
            if (split_opt == null) return false;
            const split = split_opt.?;
            let buffer: [512]u8 = undefined;
            const spelled_opt = StandaloneGraphView.spellUnderOwnRoot(program, split.level, split.below, buffer[0..512]);
            if (spelled_opt == null || split.below.len == 0) return true;
            const spelled = spelled_opt.?;
            const may_hold = program.mayHoldModuleAtOrBelow(spelled);
            if (may_hold == null || may_hold.?) return true;
            const path = spelled[0 .. spelled.len - 1];
            const folder = sgcpLastIndexOfByte(path, '/') ?? 0;
            const is_held = _.dirs.contains(path[0..folder]) && (_.files.contains(path) || _.dirs.contains(path));
            if (is_held) return true;
            if (_.keyOfMountedAsset(path) != null) return true;
            return _.containsWrittenFile(path);
        }
        if (root := root_opt) { if (sgcpHasPrefix(key, root)) return true; }
        const common_opt = _.findCommonStartOfSourcePaths(program);
        if (common := common_opt) {
            const cs = common.slice();
            const length = @min(cs.len, key.len);
            return std.mem.eql(u8, cs[0..length], key[0..length]);
        }
        return false;
    }
    /// For a path the disk does not have: whether any of `stat`, `findRef`, `findDir`,
    /// and `sourcePathKind` can find something there.
    fn mayAnswerFor(path: []const u8): bool {
        if (isBunStandaloneFilePath(path)) return true;
        if (program := _.compiled_program) {
            if (builtin.os.tag != .windows && isNormalizedPosixPath(path)) {
                const trimmed = sgcpStripSuffix(path, "/") ?? path;
                return _.isNearSourcePaths(program, trimmed);
            }
            const key_opt = absoluteKey(path);
            if (key := key_opt) {
                const ks = key.slice();
                return isBunStandaloneFilePath(ks) || _.isNearSourcePaths(program, ks);
            }
        }
        return false;
    }
    /// For a path the disk does not have.
    fn sourcePathKind(*_, path: []const u8): SourcePathKind? {
        if (_.compiled_program == null) return null;
        const program = _.compiled_program.?;
        const key_buf_opt = absoluteKey(path);
        if (key_buf_opt == null) return null;
        const key_buf = key_buf_opt.?;
        const disk_path = key_buf.slice();
        if (isRemovedByProgram(disk_path) || hasVanished(disk_path)) return null;
        const under_own_root = StandaloneGraphView.keyUnderOwnRoot(program, disk_path);
        const key = if (u := under_own_root) u.slice() else disk_path;
        if (program.entryPointBySourcePath(key) != null || program.holdsModuleAt(key)) {
            const is_gone = _.hasOtherSourceOnDisk(program, key, disk_path);
            return if (!is_gone) .File else null;
        }
        const eps = program.entryPointsInDirectory(key);
        const is_directory = eps.len() > 0 || program.holdsModuleBelow(key);
        return if (is_directory) .Directory else null;
    }
    fn isSourceFile(*_, path: []const u8): bool {
        if (k := _.sourcePathKind(path)) return k == .File;
        return false;
    }
    fn sourcePathStat(*_, path: []const u8): GraphStat? {
        const kind_opt = _.sourcePathKind(path);
        if (kind := kind_opt) {
            return switch (kind) {
                .File => GraphStat.regularFileStat(0),
                .Directory => GraphStat.dirStat(),
            };
        }
        return null;
    }
    /// `(path, contents)` of preserved shared libraries.
    fn preservedSharedLibraries(): OwnedSharedLibraryList {
        if (_.compiled_program == null) return OwnedSharedLibraryList.empty();
        let out = OwnedSharedLibraryList.empty();
        const preserves = _.compiled_program.?.preserves_source_paths;
        let i: usize = 0;
        while (i < _.files.len()) : (i += 1) {
            if (key := _.files.keyAt(i)) {
                if (preserves != isBunStandaloneFilePath(key) && isSharedLibraryName(key)) {
                    if (file := _.files.valueAt(i)) {
                        out.push(SharedLibraryEntry{ path: key, contents: file.contents() });
                    }
                }
            }
        }
        return move out;
    }
    /// A file that `--asset` or an import put into the executable of a compiled program as it is,
    /// or the "copy" loader into any executable.
    fn isAssetOfCompiledProgram(name: []const u8, file: GraphFile): bool {
        if (file.loader == .Copy) return true;
        if (program := _.compiled_program) {
            return file.loader == .File && program.preserves_source_paths != isBunStandaloneFilePath(name);
        }
        return false;
    }
    /// The file of an entry point is empty: its text is on the disk or nowhere.
    fn isFileOfCompiledEntryPoint(file: GraphFile): bool {
        if (_.compiled_program == null) return false;
        const program = _.compiled_program.?;
        if (!file.loader.isJavascriptLike() || file.contents().len != 0) return false;
        if (idx := _.files.getIndex(file.name)) {
            if (idx <= std.math.maxInt(u32)) {
                return program.entryPointByFileIndex(@as(u32, @intCast(idx))) != null;
            }
        }
        return false;
    }
    fn findForFileSystemAlone(key: []const u8): FoundForFileSystemAlone? {
        if (_.compiled_program == null) return null;
        const program = _.compiled_program.?;
        const root = BASE_PUBLIC_PATH_WITH_DEFAULT_SUFFIX;
        if (rel := sgcpStripPrefix(key, root)) { return program.findForFileSystemAlone(rel); }
        return null;
    }
    /// `Bun.embeddedFiles` passes over it.
    fn isFileForFileSystemAlone(file: GraphFile): bool {
        if (found := _.findFileRecord(file.name)) { return !found.is_asset; }
        return false;
    }
    fn findFileRecord(key: []const u8): FoundForFileSystemAlone? {
        if (found := _.findForFileSystemAlone(key)) return found;
        return _.findRecordAboveRoot(key);
    }
    /// The records name a file above the root by its path from the root, `../a.json`.
    fn findRecordAboveRoot(key: []const u8): FoundForFileSystemAlone? {
        if (_.compiled_program == null) return null;
        const program = _.compiled_program.?;
        const root = BASE_PUBLIC_PATH_WITH_DEFAULT_SUFFIX;
        const name_opt = nameInPlainExecutable(root, program.levelsAboveRoot(), key);
        if (name_opt == null) return null;
        const name_buf = name_opt.?;
        const name = name_buf.slice();
        let levels: usize = 0;
        while ((levels + 1) * 5 <= name.len && std.mem.eql(u8, name[levels * 5 .. (levels + 1) * 5], "_.._/")) {
            levels += 1;
        }
        let path_buf = OwnedByteBuf.init();
        let i: usize = 0;
        while (i < levels) : (i += 1) { path_buf.appendSlice("../"); }
        path_buf.appendSlice(name[levels * 5 .. name.len]);
        return program.findForFileSystemAlone(path_buf.slice());
    }
    /// Records that `fd` was opened for the embedded `path`.
    fn addDescriptor(fd: std.posix.fd_t, path: []const u8) {
        if (builtin.os.tag == .windows || fd < 0) return;
        const opened = statDescriptor(fd) catch return;
        const index = @as(usize, @intCast(fd));
        DESCRIPTORS_MUTEX.lock();
        defer DESCRIPTORS_MUTEX.unlock();
        DESCRIPTORS.setSlot(index, DescriptorSlot{
            active: true,
            desc: Descriptor{ opened: opened, path: path },
        });
        * = DESCRIPTOR_FILTER.fetchOr(filterBit(fd), .monotonic);
    }
    /// The program has written the file at source path `name` whole.
    fn moveDescriptorsToDisk(name: []const u8, runs_scripts: bool) {
        if (builtin.os.tag == .windows) return;
        const path_opt = absoluteKey(name);
        if (path_opt == null) return;
        const path = path_opt.?;
        if (runs_scripts) {
            _.moveDescriptorsTo(path.slice());
        } else {
            WRITTEN_BY_POOL_MUTEX.lock();
            WRITTEN_BY_POOL.pushCopy(path.slice());
            WRITTEN_BY_POOL_MUTEX.unlock();
            HAS_WRITTEN_BY_POOL.store(true, .release);
        }
    }
    /// For what threads of the pool have written, on a thread that runs scripts.
    fn moveWaitingDescriptors() {
        if (builtin.os.tag == .windows) return;
        HAS_WRITTEN_BY_POOL.store(false, .release);
        let taken = OwnedBufList.empty();
        WRITTEN_BY_POOL_MUTEX.lock();
        let i: usize = 0;
        while (i < WRITTEN_BY_POOL.len()) : (i += 1) {
            if (p := WRITTEN_BY_POOL.get(i)) { taken.pushCopy(p); }
        }
        WRITTEN_BY_POOL.clear();
        WRITTEN_BY_POOL_MUTEX.unlock();
        let j: usize = 0;
        while (j < taken.len()) : (j += 1) {
            if (p := taken.get(j)) { _.moveDescriptorsTo(p); }
        }
    }
    fn moveDescriptorsTo(path: []const u8) {
        if (builtin.os.tag == .windows) return;
        if (_.compiled_program == null) return;
        const program = _.compiled_program.?;
        const key_opt = StandaloneGraphView.keyUnderOwnRoot(program, path);
        if (key_opt == null) return;
        const file_opt = _.lookupFile(key_opt.?.slice());
        if (file_opt == null) return;
        const file = file_opt.?;
        DESCRIPTORS_MUTEX.lock();
        defer DESCRIPTORS_MUTEX.unlock();
        let index: usize = 0;
        while (index < DESCRIPTORS.len_val) : (index += 1) {
            const slot_opt = DESCRIPTORS.getSlot(index);
            if (slot_opt == null) continue;
            const slot = slot_opt.?;
            if (!slot.active || !std.mem.eql(u8, slot.desc.path, file.name)) continue;
            const fd: std.posix.fd_t = @as(std.posix.fd_t, @intCast(index));
            const now_res = statDescriptor(fd) catch null;
            const is_open = if (now := now_res) isSameFile(now, slot.desc.opened, hasBirthTime()) else false;
            if (!is_open) {
                DESCRIPTORS.clearSlot(index);
                continue;
            }
            const reopened = sgcpReopenAt(fd, path, slot.desc.opened) catch false;
            if (reopened) { DESCRIPTORS.clearSlot(index); }
        }
    }
    /// The embedded files below the folder `name` that the disk has there, by their paths on the disk.
    fn findFilesOnDiskBelow(name: []const u8): OwnedBufList {
        if (_.compiled_program == null) return OwnedBufList.empty();
        const program = _.compiled_program.?;
        const path_opt = absoluteKey(name);
        if (path_opt == null) return OwnedBufList.empty();
        const path = path_opt.?.slice();
        const folder_opt = StandaloneGraphView.keyUnderOwnRoot(program, path);
        if (folder_opt == null) return OwnedBufList.empty();
        const folder = folder_opt.?.slice();
        let out = OwnedBufList.empty();
        let i: usize = 0;
        while (i < _.files.len()) : (i += 1) {
            if (key := _.files.keyAt(i)) {
                if (isAtOrBelow(key, folder) && key.len > folder.len) {
                    let disk = sgcpConcat2(path, key[folder.len..key.len]);
                    if (sgcpPathExists(disk.slice())) { out.push(move disk); }
                }
            }
        }
        return move out;
    }
    /// For a descriptor of an embedded path, returns `lstat()` of the path with changes made via `fd`.
    fn fstat(*_, fd: std.posix.fd_t): GraphStat!CompiledProgramErr {
        const now = statDescriptor(fd)?;
        if (builtin.os.tag == .windows || fd < 0) return now;
        if ((DESCRIPTOR_FILTER.load(.monotonic) & filterBit(fd)) == 0) return now;
        DESCRIPTORS_MUTEX.lock();
        defer DESCRIPTORS_MUTEX.unlock();
        const index = @as(usize, @intCast(fd));
        const slot_opt = DESCRIPTORS.getSlot(index);
        if (slot_opt == null) return now;
        let slot = slot_opt.?;
        if (!slot.active) return now;
        if (now.birthtim.eql(now.mtim) && now.birthtim.lessThan(slot.desc.opened.birthtim)) {
            slot.desc.opened.birthtim = now.birthtim;
            DESCRIPTORS.setSlot(index, slot);
        }
        if (!isSameFile(now, slot.desc.opened, hasBirthTime())) {
            DESCRIPTORS.clearSlot(index);
            return now;
        }
        let shown = _.stat(slot.desc.path) ?? now;
        const opened = slot.desc.opened;
        if (now.mode != opened.mode) shown.mode = now.mode;
        if (now.uid != opened.uid || now.gid != opened.gid) {
            shown.uid = now.uid;
            shown.gid = now.gid;
        }
        if (now.size != opened.size || now.blocks != opened.blocks) {
            shown.size = now.size;
            shown.blocks = now.blocks;
        }
        if (!now.atim.eql(opened.atim)) shown.atim = now.atim;
        if (!now.mtim.eql(opened.mtim)) shown.mtim = now.mtim;
        if (!now.ctim.eql(opened.ctim)) shown.ctim = now.ctim;
        return shown;
    }
    /// Fills in what only files on disk have: device, inode, link count, owner, blocks, and build times.
    fn fillStatForFileSystemAlone(key: []const u8, st: *GraphStat) {
        const found_opt = _.findForFileSystemAlone(key);
        if (found_opt == null) return;
        const found = found_opt.?;
        const seconds = @divFloor(found.modified_at, 1000);
        const nanoseconds = @mod(found.modified_at, 1000) * 1_000_000;
        if (found.kind == .Folder) { st.size = 4096; }
        st.dev = @as(u64, EMBEDDED_FILES_DEVICE);
        st.ino = @as(u64, found.number);
        st.nlink = if (found.kind == .Folder) 2 else 1;
        st.blksize = 4096;
        const size_u64: u64 = if (st.size > 0) @as(u64, @intCast(st.size)) else 0;
        st.blocks = @as(i64, @intCast((size_u64 + 511) / 512));
        if (builtin.os.tag != .windows) {
            st.uid = std.os.linux.getuid();
            st.gid = std.os.linux.getgid();
        }
        const ts = PosixTimespec{ sec: seconds, nsec: nanoseconds };
        st.atim = ts;
        st.mtim = ts;
        st.ctim = ts;
        st.birthtim = ts;
    }
    fn findRefusedData(name: []const u8): RefusedData? {
        if (program := _.compiled_program) return program.findRefusedData(name);
        return null;
    }
    fn findAssetUnderRoot(name: []const u8): GraphFile? {
        if (!isBunStandaloneFilePath(name)) return null;
        if (file := _.lookupFile(name)) { if (_.isAssetOfCompiledProgram(name, file)) return file; }
        return null;
    }
    fn rootAssetKey(name: []const u8): OwnedByteBuf? {
        const keys = _.rootAssetKeys(name);
        if (keys.len() == 0) return null;
        if (first := keys.get(0)) {
            let out = OwnedByteBuf.init();
            out.appendSlice(first);
            return move out;
        }
        return null;
    }
    fn rootAssetKeys(name: []const u8): OwnedBufList {
        if (_.compiled_program == null) return OwnedBufList.empty();
        const program = _.compiled_program.?;
        const root = BASE_PUBLIC_PATH_WITH_DEFAULT_SUFFIX;
        const below_root_opt = sgcpStripPrefix(name, root);
        if (below_root_opt == null) return OwnedBufList.empty();
        const below_root = below_root_opt.?;
        const end = sgcpIndexOfByte(below_root, '/') ?? below_root.len;
        const base_name = below_root[0..end];
        const below_asset = below_root[end..below_root.len];
        const paths = program.assetsNamedAtRoot(base_name);
        if (paths.len() == 0) return OwnedBufList.empty();
        if (_.traversesNonDirectory(name)) return OwnedBufList.empty();
        const may_be_file = !requestsDirectory(name);
        let out = OwnedBufList.empty();
        let earlier_folders = OwnedBufList.empty();
        for (path of paths.slice()) {
            let candidate_key = OwnedByteBuf.init();
            let folder_length: usize = 0;
            if (!sgcpHasPrefix(path, "../")) {
                if (below_asset.len != 0) continue;
                candidate_key.appendSlice(root);
                candidate_key.appendSlice(path);
                folder_length = 0;
            } else {
                const asset_opt = program.joinPublicAssetPath(root, path);
                if (asset_opt == null) continue;
                const asset_s = asset_opt.?.slice();
                const joined_rel = sgcpConcat2(path, below_asset);
                const key_opt = program.joinPublicAssetPath(root, joined_rel.slice());
                if (key_opt == null) continue;
                const key_s = key_opt.?.slice();
                if (!sgcpHasPrefix(key_s, asset_s)) continue;
                candidate_key.appendSlice(key_s);
                folder_length = asset_s.len;
            }
            const key_s = candidate_key.slice();
            const folder = key_s[0..folder_length];
            const below = key_s[folder_length..key_s.len];
            let kind_opt: SourcePathKind? = null;
            if (may_be_file && _.files.contains(key_s)) {
                kind_opt = .File;
            } else if (_.dirs.contains(key_s)) { kind_opt = .Directory; }
            let is_found = false;
            if (kind := kind_opt) {
                const norm_name = sgcpConcat3(root, base_name, below);
                if (_.isUnshadowedByRoot(program, norm_name.slice(), kind)) {
                    let unshadowed = true;
                    let ei: usize = 0;
                    while (ei < earlier_folders.len()) : (ei += 1) {
                        if (ef := earlier_folders.get(ei)) {
                            if (!_.isUnshadowedByFolder(ef, below, kind)) {
                                unshadowed = false;
                                break;
                            }
                        }
                    }
                    is_found = unshadowed;
                }
            }
            earlier_folders.pushCopy(folder);
            if (is_found) { out.push(move candidate_key); }
        }
        return move out;
    }
    /// Outside folders with the same base name are tried in order.
    fn isUnshadowedByFolder(earlier_folder: []const u8, below: []const u8, kind: SourcePathKind): bool {
        let i: usize = 1;
        while (i < below.len) : (i += 1) {
            if (below[i] == '/') {
                const prefix = sgcpConcat2(earlier_folder, below[0..i]);
                if (_.files.contains(prefix.slice())) return false;
            }
        }
        const full = sgcpConcat2(earlier_folder, below);
        if (_.files.contains(full.slice())) return false;
        if (kind == .File && _.dirs.contains(full.slice())) return false;
        return true;
    }
    /// Entries of the root come first: a file shadows its name and everything below it,
    /// and a folder shadows a file. Folders merge.
    fn isUnshadowedByRoot(program: CompiledProgram, normalized_name: []const u8, kind: SourcePathKind): bool {
        const root = BASE_PUBLIC_PATH_WITH_DEFAULT_SUFFIX;
        let i: usize = root.len;
        while (i < normalized_name.len) : (i += 1) {
            if (normalized_name[i] == '/') {
                const prefix = normalized_name[0..i];
                if (_.files.contains(prefix) || program.holdsModuleAt(prefix)) return false;
            }
        }
        if (_.files.contains(normalized_name) || program.holdsModuleAt(normalized_name)) return false;
        if (kind == .File && (_.dirs.contains(normalized_name) || program.holdsModuleBelow(normalized_name))) {
            return false;
        }
        return true;
    }
    /// Whether `name`, below the root, resolves to the file or folder at `key`.
    fn isNamedAtRoot(name: []const u8, key: []const u8): bool {
        const keys = _.rootAssetKeys(name);
        let i: usize = 0;
        while (i < keys.len()) : (i += 1) {
            if (k := keys.get(i)) { if (std.mem.eql(u8, k, key)) return true; }
        }
        return false;
    }
    /// `pub/a.txt` for the key of `../lib/pub/a.txt`.
    fn findNameAtRoot(program: CompiledProgram, key: []const u8): OwnedByteBuf? {
        const root = BASE_PUBLIC_PATH_WITH_DEFAULT_SUFFIX;
        const paths = program.pathsNamedAtRoot();
        for (path of paths.slice()) {
            if (!sgcpHasPrefix(path, "../")) continue;
            const asset_opt = program.joinPublicAssetPath(root, path);
            if (asset_opt == null) continue;
            const asset = asset_opt.?.slice();
            const below_opt = sgcpStripPrefix(key, asset);
            if (below_opt == null) continue;
            const below = below_opt.?;
            if (below.len != 0 && below[0] != '/') continue;
            let name = sgcpConcat2(sgcpBasename(path), below);
            const full_name = sgcpConcat2(root, name.slice());
            const found_opt = _.rootAssetKey(full_name.slice());
            if (found := found_opt) { if (std.mem.eql(u8, found.slice(), key)) return move name; }
        }
        return null;
    }
    /// Lists direct or recursive entries under `folder` in `_.files` and `_.dirs`.
    fn listFolder(folder: []const u8, recursive: bool): OwnedListedEntryList {
        let out = OwnedListedEntryList.empty();
        let seen = GraphStringSet.empty();
        const prefix = sgcpConcat2(folder, "/");
        const pfx = prefix.slice();
        let i: usize = 0;
        while (i < _.files.len()) : (i += 1) {
            if (key := _.files.keyAt(i)) {
                if (rel := sgcpStripPrefix(key, pfx)) {
                    if (rel.len == 0) continue;
                    if (recursive) {
                        if (!seen.insert(rel)) out.pushCopy(rel, .File);
                    } else {
                        const slash = sgcpIndexOfByte(rel, '/');
                        if (s := slash) {
                            const sub = rel[0..s];
                            if (!seen.insert(sub)) out.pushCopy(sub, .Directory);
                        } else { if (!seen.insert(rel)) out.pushCopy(rel, .File); }
                    }
                }
            }
        }
        let d: usize = 0;
        while (d < _.dirs.items.len()) : (d += 1) {
            if (dkey := _.dirs.items.get(d)) {
                if (rel := sgcpStripPrefix(dkey, pfx)) {
                    if (rel.len == 0) continue;
                    if (recursive) {
                        if (!seen.insert(rel)) out.pushCopy(rel, .Directory);
                    } else {
                        const slash = sgcpIndexOfByte(rel, '/');
                        const sub = if (s := slash) rel[0..s] else rel;
                        if (!seen.insert(sub)) out.pushCopy(sub, .Directory);
                    }
                }
            }
        }
        return move out;
    }
    /// What a listing of the root directory holds besides its own files.
    fn listAssetsNamedAtRoot(folder: []const u8, recursive: bool): OwnedListedEntryList {
        const root = BASE_PUBLIC_PATH_WITH_DEFAULT_SUFFIX;
        const root_no_slash = sgcpStripSuffix(root, "/") ?? root;
        if (!std.mem.eql(u8, root_no_slash, folder)) return OwnedListedEntryList.empty();
        if (_.compiled_program == null) return OwnedListedEntryList.empty();
        let listed = OwnedListedEntryList.empty();
        const program = _.compiled_program.?;
        const paths = program.pathsNamedAtRoot();
        for (path of paths.slice()) {
            if (!sgcpHasPrefix(path, "../")) continue;
            const key_opt = program.joinPublicAssetPath(root, path);
            if (key_opt == null) continue;
            const key = key_opt.?.slice();
            const base_name = sgcpBasename(path);
            const kind: SourcePathKind = if (_.dirs.contains(key)) .Directory else .File;
            listed.pushCopy(base_name, kind);
            if (!recursive || kind == .File) continue;
            const sub_entries = _.listFolder(key, true);
            let si: usize = 0;
            while (si < sub_entries.len()) : (si += 1) {
                if (below := sub_entries.getName(si)) {
                    if (skind := sub_entries.getKind(si)) {
                        const name = sgcpConcat3(base_name, "/", below);
                        const place = sgcpConcat3(key, "/", below);
                        const full_root_name = sgcpConcat2(root, name.slice());
                        if (_.isNamedAtRoot(full_root_name.slice(), place.slice())) {
                            listed.pushCopy(name.slice(), skind);
                        }
                    }
                }
            }
        }
        return move listed;
    }
    /// The key that `name` shares with other folders, and those folders.
    fn findFoldersNamedAlike(name: []const u8, found: []const u8): NamedAlikeFolders? {
        if (_.compiled_program == null) return null;
        const program = _.compiled_program.?;
        let as_read_opt: OwnedByteBuf? = null;
        if (isBunStandaloneFilePath(name)) {
            const norm = sgcpNormalizeDirPath(name);
            as_read_opt = StandaloneGraphView.keyUnderOwnRoot(program, norm.slice());
        } else {
            const abs_opt = absoluteKey(name);
            if (abs := abs_opt) { as_read_opt = StandaloneGraphView.keyUnderOwnRoot(program, abs.slice()); }
        }
        if (as_read_opt == null) return null;
        let as_read = as_read_opt.?;
        const keys = _.rootAssetKeys(as_read.slice());
        let others = OwnedBufList.empty();
        let i: usize = 0;
        while (i < keys.len()) : (i += 1) {
            if (k := keys.get(i)) {
                if (!std.mem.eql(u8, k, found) && _.dirs.contains(k)) { others.pushCopy(k); }
            }
        }
        if (others.isEmpty()) return null;
        return NamedAlikeFolders{ as_read: move as_read, others: move others };
    }
    fn keyOfMountedAsset(name: []const u8): OwnedByteBuf? {
        const root = BASE_PUBLIC_PATH_WITH_DEFAULT_SUFFIX;
        const key_opt = _.rootAssetKey(name);
        if (key_opt == null) return null;
        let key = key_opt.?;
        const ks = key.slice();
        const below = sgcpStripPrefix(ks, root);
        const is_mounted = if (b := below) sgcpHasPrefix(b, "_.._/") else true;
        return if (is_mounted) move key else null;
    }
    /// `path.join(import.meta.dir, "../a")` is `/$bunfs/a`; `import.meta.dir + "/../a"` is `/$bunfs/root/../a`.
    /// `/$bunfs/root/_.._/a` is the path that the program gets for an embedded addon above the root.
    fn keyOfFileAboveRoot(name: []const u8): OwnedByteBuf? {
        if (_.compiled_program == null) return null;
        const program = _.compiled_program.?;
        const root = BASE_PUBLIC_PATH_WITH_DEFAULT_SUFFIX;
        const below_root = sgcpStripPrefix(name, root);
        if (path := below_root) {
            if (sgcpHasPrefix(path, "_.._/")) {
                let levels: usize = 0;
                while ((levels + 1) * 5 <= path.len && std.mem.eql(u8, path[levels * 5 .. (levels + 1) * 5], "_.._/")) {
                    levels += 1;
                }
                let written = OwnedByteBuf.init();
                written.appendSlice(root);
                let li: usize = 0;
                while (li < levels) : (li += 1) { written.appendSlice("../"); }
                written.appendSlice(path[levels * 5 .. path.len]);
                let leaves_file = false;
                if (builtin.os.tag != .windows) {
                    const steps = sgcpSplitAtParentSteps(written.slice());
                    const s_slice = steps.slice();
                    let si: usize = levels;
                    while (si < s_slice.len) : (si += 1) {
                        const k_opt = StandaloneGraphView.keyUnderOwnRoot(program, s_slice[si]);
                        if (k := k_opt) {
                            if (!_.findDir(k.slice())) {
                                leaves_file = true;
                                break;
                            }
                        } else {
                            leaves_file = true;
                            break;
                        }
                    }
                }
                if (requestsDirectory(name) || leaves_file) return null;
                return StandaloneGraphView.keyUnderOwnRoot(program, written.slice());
            }
        }
        if (below_root != null && isNormalizedPosixPath(name)) return null;
        if (requestsDirectory(name) || _.traversesNonDirectory(name)) return null;
        const key_opt = StandaloneGraphView.keyUnderOwnRoot(program, name);
        if (key_opt == null) return null;
        let key = key_opt.?;
        if (!_.files.contains(key.slice())) { if (named := _.rootAssetKey(key.slice())) return move named; }
        return move key;
    }
    /// `GraphFile.displayName`, with `_.._` for each folder above the root directory.
    fn displayNameOf(file: GraphFile): OwnedByteBuf {
        const root = BASE_PUBLIC_PATH_WITH_DEFAULT_SUFFIX;
        if (program := _.compiled_program) {
            if (name := _.findNameAtRoot(program, file.name)) return move name;
            const is_mounted = !sgcpHasPrefix(file.name, root) && isBunStandaloneFilePath(file.name);
            if (is_mounted) {
                if (plain := nameInPlainExecutable(root, program.levelsAboveRoot(), file.name)) {
                    let out = OwnedByteBuf.init();
                    out.appendSlice(plain.slice());
                    return move out;
                }
            }
        }
        let fallback = OwnedByteBuf.init();
        fallback.appendSlice(file.displayName());
        return move fallback;
    }
    /// Keys are normalized lexically, but `sub/../a.json` is `a.json` only if `sub` is a folder.
    fn traversesNonDirectory(name: []const u8): bool {
        if (builtin.os.tag == .windows) return false;
        const steps = sgcpSplitAtParentSteps(name);
        for (folder of steps.slice()) {
            const ok = _.findDir(folder) || sgcpDirectoryExists(folder) || sgcpIsFolderOnceNormalized(folder);
            if (!ok) return true;
        }
        return false;
    }
    /// The program has removed the file or folder `name` from the disk, or renamed it.
    fn forgetSourcePath(name: []const u8) {
        const key_opt = absoluteKey(name);
        if (key_opt == null) return;
        const key = key_opt.?.slice();
        if (program := _.compiled_program) {
            if (it := StandaloneGraphView.keyUnderOwnRoot(program, key)) { _.forgetImplicitFiles(it.slice()); }
        }
        if (_.holdsAtOrBelow(key)) { recordRemovedPath(key); }
    }
    fn holdsKeyDirect(program: CompiledProgram, key: []const u8): bool {
        if (_.files.contains(key) || _.dirs.contains(key)) return true;
        if (program.holdsModuleAt(key) || program.holdsModuleBelow(key)) return true;
        if (program.entryPointBySourcePath(key) != null) return true;
        const eps = program.entryPointsInDirectory(key);
        if (eps.len() > 0) return true;
        if (_.keyOfMountedAsset(key) != null) return true;
        return _.containsWrittenFile(key);
    }
    /// Whether the executable holds something for the path `key` of the disk, or below it.
    fn holdsAtOrBelow(key: []const u8): bool {
        if (_.compiled_program == null) return false;
        const program = _.compiled_program.?;
        if (_.holdsKeyDirect(program, key)) return true;
        if (it := StandaloneGraphView.keyUnderOwnRoot(program, key)) {
            return _.holdsKeyDirect(program, it.slice());
        }
        return false;
    }
    /// The program has written the file at source path `name` on the disk, or moved a folder there.
    fn noteWrittenFile(name: []const u8) {
        if (_.compiled_program == null) return;
        const program = _.compiled_program.?;
        const disk_opt = absoluteKey(name);
        if (disk_opt == null) return;
        const path_on_disk = disk_opt.?.slice();
        const folder_opt = StandaloneGraphView.keyUnderOwnRoot(program, path_on_disk);
        if (folder_opt == null) return;
        const folder = folder_opt.?.slice();
        if (std.mem.eql(u8, folder, path_on_disk)) return;
        if (file := _.lookupFile(folder)) {
            if (_.isFileForFileSystemAlone(file)) { recordWrittenFile(folder, file.name, path_on_disk); }
            return;
        }
        if (!_.dirs.contains(folder)) return;
        let i: usize = 0;
        while (i < _.files.len()) : (i += 1) {
            if (key := _.files.keyAt(i)) {
                if (!isAtOrBelow(key, folder)) continue;
                if (file := _.files.valueAt(i)) {
                    if (!_.isFileForFileSystemAlone(file)) continue;
                    const disk_file = sgcpConcat2(path_on_disk, key[folder.len..key.len]);
                    if (sgcpPathExists(disk_file.slice())) { recordWrittenFile(key, key, disk_file.slice()); }
                }
            }
        }
    }
    /// Where the file or folder `key` of the graph was when the program was built.
    static fn pathOnBuildMachine(program: CompiledProgram, key: []const u8): OwnedByteBuf? {
        if (program.preserves_source_paths) {
            if (isBunStandaloneFilePath(key)) return null;
            let out = OwnedByteBuf.init();
            out.appendSlice(key);
            return move out;
        }
        const root_opt = program.rootOnBuildMachine();
        if (root_opt == null) return null;
        let root = sgcpStripSuffix(root_opt.?, "/") ?? root_opt.?;
        const own_root = BASE_PUBLIC_PATH_WITH_DEFAULT_SUFFIX;
        let below: []const u8 = "";
        if (b := sgcpStripPrefix(key, own_root)) {
            below = b;
        } else {
            const steps_opt = sgcpStripPrefix(key, BASE_PUBLIC_PATH);
            if (steps_opt == null) return null;
            const steps = steps_opt.?;
            let folders: usize = 0;
            while ((folders + 1) * 5 <= steps.len && std.mem.eql(u8, steps[folders * 5 .. (folders + 1) * 5], "_.._/")) {
                folders += 1;
            }
            const max_levels = program.levelsAboveRoot() + 1;
            if (folders > max_levels) return null;
            const ups = max_levels - folders;
            let u: usize = 0;
            while (u < ups) : (u += 1) {
                const parent_opt = sgcpDirname(root);
                if (parent_opt == null) return null;
                root = parent_opt.?;
            }
            below = steps[folders * 5 .. steps.len];
        }
        const root_clean = sgcpStripSuffix(root, "/") ?? root;
        let path = sgcpConcat3(root_clean, "/", below);
        const round_trip = StandaloneGraphView.keyUnderOwnRoot(program, path.slice());
        if (rt := round_trip) { if (std.mem.eql(u8, rt.slice(), key)) return move path; }
        return null;
    }
    /// Snapshots what the disk currently holds for this program.
    fn noteFoundOnDisk() {
        FOUND_ON_DISK_MUTEX.lock();
        defer FOUND_ON_DISK_MUTEX.unlock();
        if (!FOUND_ON_DISK_INIT) {
            FOUND_ON_DISK_STATE.~init();
            FOUND_ON_DISK_STATE = _.findOnDisk();
            FOUND_ON_DISK_INIT = true;
        }
    }
    fn noteProcessStart() {
        FOUND_ON_DISK_MUTEX.lock();
        if (!FOUND_BEFORE_PROC_INIT) {
            const was_looked_at = FOUND_ON_DISK_INIT;
            if (!FOUND_ON_DISK_INIT) {
                FOUND_ON_DISK_STATE.~init();
                FOUND_ON_DISK_STATE = _.findOnDisk();
                FOUND_ON_DISK_INIT = true;
            }
            if (was_looked_at) {
                FOUND_BEFORE_PROC_STATE.~init();
                FOUND_BEFORE_PROC_STATE = _.findOnDisk();
                FOUND_BEFORE_PROC_HAS_OWN = true;
            }
            FOUND_BEFORE_PROC_INIT = true;
        }
        const has_any = FOUND_ON_DISK_INIT && FOUND_ON_DISK_STATE.paths.count() > 0;
        FOUND_ON_DISK_MUTEX.unlock();
        if (has_any) { HAS_WRITTEN_FILES.store(true, .release); }
    }
    /// Where the disk has `file`, if that was written since the program started its first process.
    fn findChangedFile(file: GraphFile): OwnedByteBuf? {
        if (_.compiled_program == null) return null;
        const program = _.compiled_program.?;
        if (!_.isFileForFileSystemAlone(file)) return null;
        FOUND_ON_DISK_MUTEX.lock();
        defer FOUND_ON_DISK_MUTEX.unlock();
        if (!FOUND_BEFORE_PROC_INIT) return null;
        const use_own = FOUND_BEFORE_PROC_HAS_OWN;
        if (use_own) {
            if (idx := FOUND_BEFORE_PROC_STATE.files.findIndex(file.name)) {
                if (p := FOUND_BEFORE_PROC_STATE.files.pathAt(idx)) {
                    if (ver := FOUND_BEFORE_PROC_STATE.files.versionAt(idx)) {
                        if (now_ver := FileVersion.read(p)) {
                            if (!now_ver.eql(ver)) {
                                let out = OwnedByteBuf.init();
                                out.appendSlice(p);
                                return move out;
                            }
                        }
                    }
                }
                return null;
            }
            if (path := StandaloneGraphView.pathOnBuildMachine(program, file.name)) {
                if (dir := sgcpDirname(path.slice())) {
                    if (FOUND_BEFORE_PROC_STATE.paths.contains(dir) && sgcpPathExists(path.slice())) {
                        return move path;
                    }
                }
            }
            return null;
        } else {
            if (!FOUND_ON_DISK_INIT || FOUND_ON_DISK_STATE.paths.count() == 0) return null;
            if (idx := FOUND_ON_DISK_STATE.files.findIndex(file.name)) {
                if (p := FOUND_ON_DISK_STATE.files.pathAt(idx)) {
                    if (ver := FOUND_ON_DISK_STATE.files.versionAt(idx)) {
                        if (now_ver := FileVersion.read(p)) {
                            if (!now_ver.eql(ver)) {
                                let out = OwnedByteBuf.init();
                                out.appendSlice(p);
                                return move out;
                            }
                        }
                    }
                }
                return null;
            }
            if (path := StandaloneGraphView.pathOnBuildMachine(program, file.name)) {
                if (dir := sgcpDirname(path.slice())) {
                    if (FOUND_ON_DISK_STATE.paths.contains(dir) && sgcpPathExists(path.slice())) {
                        return move path;
                    }
                }
            }
            return null;
        }
    }
    fn findOnDisk(): FoundOnDisk {
        if (_.compiled_program == null) return FoundOnDisk.empty();
        const program = _.compiled_program.?;
        if (root := program.rootOnBuildMachine()) {
            if (!sgcpPathExists(sgcpWithoutTrailingSep(root))) return FoundOnDisk.empty();
        }
        let found = FoundOnDisk.empty();
        let missing = GraphStringSet.empty();
        let i: usize = 0;
        while (i < _.files.len()) : (i += 1) {
            if (file := _.files.valueAt(i)) {
                if (!_.isFileForFileSystemAlone(file)) continue;
                if (key := _.files.keyAt(i)) {
                    const path_opt = StandaloneGraphView.pathOnBuildMachine(program, key);
                    if (path := path_opt) {
                        const ps = path.slice();
                        if (folder := sgcpDirname(ps)) {
                            if (found.findFolder(folder, *missing)) {
                                if (ver := FileVersion.read(ps)) {
                                    found.paths.put(ps);
                                    found.files.put(key, ps, ver);
                                }
                            }
                        }
                    }
                }
            }
        }
        for (ep of program.entry_points.slice()) {
            if (path := StandaloneGraphView.pathOnBuildMachine(program, ep.source_path)) {
                if (folder := sgcpDirname(path.slice())) { * = found.findFolder(folder, *missing); }
            }
        }
        return move found;
    }
    /// Whether the disk had the file `key`, which nobody asked the build to embed, and has it no longer.
    fn hasFileVanished(key: []const u8): bool {
        FOUND_ON_DISK_MUTEX.lock();
        defer FOUND_ON_DISK_MUTEX.unlock();
        if (!FOUND_ON_DISK_INIT || FOUND_ON_DISK_STATE.paths.count() == 0) return false;
        if (idx := FOUND_ON_DISK_STATE.files.findIndex(key)) {
            if (p := FOUND_ON_DISK_STATE.files.pathAt(idx)) { return !sgcpPathExists(p); }
        }
        return false;
    }
    /// Whether the disk had the folder `key` and has it no longer.
    fn hasFolderVanished(key: []const u8): bool {
        FOUND_ON_DISK_MUTEX.lock();
        const initialized = FOUND_ON_DISK_INIT && FOUND_ON_DISK_STATE.paths.count() > 0;
        FOUND_ON_DISK_MUTEX.unlock();
        if (!initialized) return false;
        if (_.compiled_program == null) return false;
        const program = _.compiled_program.?;
        const path_opt = StandaloneGraphView.pathOnBuildMachine(program, key);
        if (path_opt == null) return false;
        if (!hasVanished(path_opt.?.slice())) return false;
        let i: usize = 0;
        while (i < _.files.len()) : (i += 1) {
            if (k := _.files.keyAt(i)) {
                if (file := _.files.valueAt(i)) {
                    if (isAtOrBelow(k, key)
                        && !_.isFileForFileSystemAlone(file)
                        && !_.isFileOfCompiledEntryPoint(file))
                    { return false; }
                }
            }
        }
        return true;
    }
    fn forgetImplicitFiles(key: []const u8) {
        if (file := _.files.get(key)) {
            if (_.isFileForFileSystemAlone(file)) { recordRemovedPath(file.name); }
        } else if (_.dirs.contains(key) && !_.forgetFolder(key)) {
            let i: usize = 0;
            while (i < _.files.len()) : (i += 1) {
                if (k := _.files.keyAt(i)) {
                    if (isAtOrBelow(k, key) && !isRemovedByProgram(k)) {
                        if (f := _.files.valueAt(i)) {
                            if (_.isFileForFileSystemAlone(f)) { recordRemovedPath(k); }
                        }
                    }
                }
            }
        }
    }
    /// The disk has the source folder `name`. What the executable still answers for in it.
    fn listBesideDisk(*_, name_raw: []const u8, recursive: bool): OwnedListedEntryList {
        const name = sgcpWithoutTrailingSep(name_raw);
        if (_.compiled_program == null) return OwnedListedEntryList.empty();
        const program = _.compiled_program.?;
        const found_opt = absoluteKey(name);
        if (found_opt == null) return OwnedListedEntryList.empty();
        const found = found_opt.?.slice();
        const key_opt = StandaloneGraphView.keyUnderOwnRoot(program, found);
        if (key_opt == null) return OwnedListedEntryList.empty();
        const key = key_opt.?.slice();
        if (!_.dirs.contains(key)) return OwnedListedEntryList.empty();
        const in_graph_probe = sgcpConcat2(key, "/x");
        const on_disk_probe = sgcpConcat2(found, "/x");
        if (_.hasSourceOnDisk(in_graph_probe.slice(), on_disk_probe.slice())) return OwnedListedEntryList.empty();
        let out = OwnedListedEntryList.empty();
        const entries = _.listFolder(key, recursive);
        let i: usize = 0;
        while (i < entries.len()) : (i += 1) {
            if (below := entries.getName(i)) {
                if (kind := entries.getKind(i)) {
                    const full_path = sgcpConcat3(name, "/", below);
                    if (kind == .Directory) {
                        if (_.findDir(full_path.slice())) out.pushCopy(below, kind);
                    } else {
                        if (f := _.findAtSourcePath(full_path.slice())) {
                            if (_.findFileRecord(f.name) != null) out.pushCopy(below, kind);
                        }
                    }
                }
            }
        }
        return move out;
    }
    /// Whether the program finds at `path`, a source path, what the executable holds there.
    fn holdsAtSourcePath(*_, path: []const u8, kind: SourcePathKind): bool {
        return switch (kind) {
            .Directory => _.findDir(path),
            .File => _.findAtSourcePath(path) != null || _.isSourceFile(path),
        };
    }
    /// The program asks that nothing is at source path `name`, and the disk had nothing there.
    fn forgetUnaskedFiles(name: []const u8) {
        if (_.compiled_program == null) return;
        const program = _.compiled_program.?;
        const abs_opt = absoluteKey(name);
        if (abs_opt == null) return;
        const key_opt = StandaloneGraphView.keyUnderOwnRoot(program, abs_opt.?.slice());
        if (key_opt == null) return;
        const key = key_opt.?.slice();
        let holds_asset = false;
        let i: usize = 0;
        while (i < _.files.len()) : (i += 1) {
            if (k := _.files.keyAt(i)) {
                if (f := _.files.valueAt(i)) {
                    if (isAtOrBelow(k, key)
                        && !_.isFileForFileSystemAlone(f)
                        && !_.isFileOfCompiledEntryPoint(f))
                    {
                        holds_asset = true;
                        break;
                    }
                }
            }
        }
        if (holds_asset || _.keyOfMountedAsset(key) != null) {
            _.forgetImplicitFiles(key);
        } else { _.forgetSourcePath(name); }
    }
    fn holdsCodeBelow(folder: []const u8): bool {
        if (program := _.compiled_program) {
            if (program.holdsModuleBelow(folder)) return true;
            const eps = program.entryPointsInDirectory(folder);
            return eps.len() > 0;
        }
        return false;
    }
    /// The folder `key` is gone with what is in it, unless an asset or code is.
    fn forgetFolder(key: []const u8): bool {
        let is_kept = false;
        let i: usize = 0;
        while (i < _.files.len()) : (i += 1) {
            if (k := _.files.keyAt(i)) {
                if (k.len > key.len && isAtOrBelow(k, key) && !isRemovedByProgram(k)) {
                    if (f := _.files.valueAt(i)) {
                        if (!_.isFileForFileSystemAlone(f)) {
                            is_kept = true;
                            break;
                        }
                    }
                }
            }
        }
        if (is_kept || _.holdsCodeBelow(key)) return false;
        recordRemovedPath(key);
        return true;
    }
    /// The program has removed source path `key` or renamed it, and written nothing below it since.
    fn isGone(program: CompiledProgram, key: []const u8): bool {
        if (!isRemovedByProgram(key)) return false;
        if (it := StandaloneGraphView.keyUnderOwnRoot(program, key)) {
            if (_.containsWrittenFile(it.slice())) return false;
        }
        return true;
    }
    /// Whether the program has written a file of `folder`.
    fn containsWrittenFile(folder: []const u8): bool {
        if (!hasWrittenFiles()) return false;
        WRITTEN_FILES_MUTEX.lock();
        defer WRITTEN_FILES_MUTEX.unlock();
        let i: usize = 0;
        while (i < WRITTEN_FILES.len()) : (i += 1) {
            if (p := WRITTEN_FILES.pathAt(i)) {
                if (p.len > folder.len && isAtOrBelow(p, folder)) {
                    if (disk := WRITTEN_FILES.diskPathAt(i)) { if (sgcpPathExists(disk)) return true; }
                }
            }
        }
        return false;
    }
    fn findAtSourcePath(*_, name: []const u8): GraphFile? {
        if (_.compiled_program == null) return null;
        const program = _.compiled_program.?;
        if (!sgcpIsAbsolute(name)) {
            const abs_opt = absoluteKey(name);
            if (abs_opt == null) return null;
            const ks = abs_opt.?.slice();
            if (isBunStandaloneFilePath(ks)) return _.findRef(ks);
        }
        if (!program.preserves_source_paths && program.rootOnBuildMachine() == null) return null;
        if (requestsDirectory(name) || _.traversesNonDirectory(name)) return null;
        const key_opt = absoluteKey(name);
        if (key_opt == null) return null;
        const key_s = key_opt.?.slice();
        if (_.isGone(program, key_s)) return null;
        const under_own_root = StandaloneGraphView.keyUnderOwnRoot(program, key_s);
        if (!program.preserves_source_paths && under_own_root == null) return null;
        const key_in_graph = if (u := under_own_root) u.slice() else key_s;
        let file_index_opt = _.files.getIndex(key_in_graph);
        if (file_index_opt == null) {
            if (mounted := _.keyOfMountedAsset(key_in_graph)) {
                file_index_opt = _.files.getIndex(mounted.slice());
            }
        }
        if (file_index_opt == null) return null;
        const file_index = file_index_opt.?;
        if (file_index > std.math.maxInt(u32)) return null;
        const file_opt = _.files.valueAt(file_index);
        if (file_opt == null) return null;
        const file = file_opt.?;
        const is_ep = program.entryPointByFileIndex(@as(u32, @intCast(file_index))) != null;
        if (is_ep && file.loader.isJavascriptLike()) return null;
        if (sgcpPathExists(key_s)) return null;
        let is_gone = _.hasFileVanished(file.name);
        if (!is_gone && _.isFileForFileSystemAlone(file)) {
            if (u := under_own_root) { is_gone = _.hasSourceOnDisk(u.slice(), key_s); }
        }
        if (is_gone || isRemovedByProgram(file.name)) return null;
        return file;
    }
    /// Whether the program runs beside its sources, as far as `key` tells.
    fn hasSourceOnDisk(*_, key_in_graph: []const u8, key: []const u8): bool {
        if (_.compiled_program == null) return false;
        const program = _.compiled_program.?;
        const pairs = StandaloneGraphView.foldersAround(key_in_graph, key);
        for (pair of pairs.slice()) {
            const known_opt = _.knowsSourceOnDisk(program, pair.folder_in_graph, pair.folder, key_in_graph);
            if (is_known := known_opt) {
                if (is_known) return true;
                return _.listsSource(program, pair.folder_in_graph, pair.folder, key_in_graph);
            }
        }
        return false;
    }
    fn hasOtherSourceOnDisk(*_, program: CompiledProgram, key_in_graph: []const u8, key: []const u8): bool {
        let has_outermost = false;
        let outer_in_graph: []const u8 = "";
        let outer_folder: []const u8 = "";
        const pairs = StandaloneGraphView.foldersAround(key_in_graph, key);
        for (pair of pairs.slice()) {
            const known_opt = _.knowsSourceOnDisk(program, pair.folder_in_graph, pair.folder, key_in_graph);
            if (is_known := known_opt) {
                if (is_known) return true;
                has_outermost = true;
                outer_in_graph = pair.folder_in_graph;
                outer_folder = pair.folder;
            }
        }
        if (!has_outermost) return false;
        return _.listsSource(program, outer_in_graph, outer_folder, key_in_graph);
    }
    static fn foldersAround(key_in_graph: []const u8, key: []const u8): OwnedFolderPairList {
        let cut = sgcpBasename(key).len + 1;
        if (cut >= key.len || !sgcpPathExists(key[0 .. key.len - cut])) return OwnedFolderPairList.empty();
        let out = OwnedFolderPairList.empty();
        while (cut < key.len && cut < key_in_graph.len) {
            const folder_in_graph = key_in_graph[0 .. key_in_graph.len - cut];
            const folder = key[0 .. key.len - cut];
            out.push(FolderPair{ folder_in_graph: folder_in_graph, folder: folder });
            const name = sgcpBasename(folder);
            if (std.mem.eql(u8, name, sgcpBasename(folder_in_graph))) {
                cut += name.len + 1;
            } else { break; }
        }
        return move out;
    }
    fn knowsSourceOnDisk(
        *_,
        program: CompiledProgram,
        folder_in_graph: []const u8,
        folder: []const u8,
        key_in_graph: []const u8,
    ): bool? {
        const eps = program.entryPointsInDirectory(folder_in_graph);
        let ep_source: ([]const u8)? = null;
        for (ep of eps.slice()) {
            if (!std.mem.eql(u8, ep.source_path, key_in_graph)) {
                ep_source = ep.source_path;
                break;
            }
        }
        let mod_ctx = FirstOtherModuleCtx{
            exclude: key_in_graph,
            found: OwnedByteBuf.init(),
            has_found: false,
        };
        defer mod_ctx.found.~init();
        program.forEachModuleBelow(folder_in_graph, sgcpFirstOtherModuleCb, unsafe { &mod_ctx });
        if (ep_source == null && !mod_ctx.has_found) return null;
        if (src := ep_source) {
            const candidate = sgcpConcat2(folder, src[folder_in_graph.len..src.len]);
            if (isFileOnDisk(candidate.slice())) return true;
        }
        if (mod_ctx.has_found) {
            const mod_s = mod_ctx.found.slice();
            if (mod_s.len >= folder_in_graph.len) {
                const candidate = sgcpConcat2(folder, mod_s[folder_in_graph.len..mod_s.len]);
                if (isFileOnDisk(candidate.slice())) return true;
            }
        }
        let cached = OwnedByteBuf.init();
        if (_.sources_on_disk.lookup(folder, *cached) == 2) {
            const full_in_graph = sgcpConcat2(folder_in_graph, cached.slice());
            if (!isAtOrBelow(key_in_graph, full_in_graph.slice())) {
                const candidate = sgcpConcat2(folder, cached.slice());
                if (isFileOnDisk(candidate.slice())) return true;
            }
        }
        return false;
    }
    fn listsSource(
        *_,
        program: CompiledProgram,
        folder_in_graph: []const u8,
        folder: []const u8,
        key_in_graph: []const u8,
    ): bool {
        let dummy = OwnedByteBuf.init();
        if (_.sources_on_disk.lookup(folder, *dummy) == 1) return false;
        const listed = StandaloneGraphView.findListedSource(program, folder_in_graph, folder, key_in_graph);
        return switch (listed.tag) {
            .Found => {
                const p = listed.path.slice();
                if (p.len >= folder.len) { _.sources_on_disk.put(folder, p[folder.len..p.len]); }
                return true;
            },
            .Absent => {
                _.sources_on_disk.insertAbsentIfMissing(folder);
                return false;
            },
            .Unknown => false,
        };
    }
    static fn findListedSource(
        program: CompiledProgram,
        folder_in_graph: []const u8,
        folder: []const u8,
        key_in_graph: []const u8,
    ): ListedSource {
        * = SGCP_FOLDERS_READ_COUNT.fetchAdd(1, .monotonic);
        if (builtin.os.tag == .windows) return ListedSource.unknown();
        let dir = std.fs.openDirAbsolute(folder, .{ .iterate = true }) catch |e| {
            if (e == error.FileNotFound || e == error.NotDir) return ListedSource.absent();
            return ListedSource.unknown();
        };
        defer dir.close();
        let not_found_tag: ListedSourceTag = .Absent;
        let iter = dir.iterate();
        while (true) {
            const next_opt = iter.next() catch {
                not_found_tag = .Unknown;
                break;
            };
            if (next_opt == null) break;
            const entry = next_opt.?;
            const name = entry.name;
            const in_graph = sgcpConcat3(folder_in_graph, "/", name);
            let disk_path = sgcpConcat3(folder, "/", name);
            if (std.mem.eql(u8, in_graph.slice(), key_in_graph)) {
                not_found_tag = .Unknown;
                continue;
            }
            const is_source = program.entryPointBySourcePath(in_graph.slice()) != null
                || program.holdsModuleAt(in_graph.slice());
            if (is_source && !isAtOrBelow(key_in_graph, in_graph.slice()) && isFileOnDisk(disk_path.slice())) {
                let found_copy = OwnedByteBuf.init();
                found_copy.appendSlice(disk_path.slice());
                return ListedSource.found(move found_copy);
            }
            const eps = program.entryPointsInDirectory(in_graph.slice());
            const holds_sources = eps.len() > 0 || program.holdsModuleBelow(in_graph.slice());
            if (holds_sources) {
                const sub = StandaloneGraphView.findListedSource(program, in_graph.slice(), disk_path.slice(), key_in_graph);
                if (sub.tag == .Unknown) {
                    not_found_tag = .Unknown;
                } else if (sub.tag == .Found) { return move sub; }
            }
        }
        return if (not_found_tag == .Absent) ListedSource.absent() else ListedSource.unknown();
    }
    fn isDirectoryInStandalone(program_opt: CompiledProgram?, key: []const u8): bool {
        if (_.dirs.contains(key) && !isRemovedByProgram(key) && !_.hasFolderVanished(key)) return true;
        if (program := program_opt) { if (program.holdsModuleBelow(key)) return true; }
        return _.containsWrittenFile(key);
    }
    /// Resolves `name` to its canonical directory key in the graph, writing it to `out_key`.
    fn directoryKey(name: []const u8, out_key: *OwnedByteBuf): bool {
        if (isBunStandaloneFilePath(name)) {
            const norm = sgcpNormalizeDirPath(name);
            if (_.isDirectoryInStandalone(_.compiled_program, norm.slice())) {
                out_key.clear();
                out_key.appendSlice(norm.slice());
                return true;
            }
            if (_.compiled_program == null) return false;
            const program = _.compiled_program.?;
            const as_read_opt = StandaloneGraphView.keyUnderOwnRoot(program, norm.slice());
            if (as_read_opt == null) return false;
            let as_read = as_read_opt.?;
            if (!_.isDirectoryInStandalone(_.compiled_program, as_read.slice())) {
                const mounted_opt = _.keyOfMountedAsset(as_read.slice());
                if (mounted_opt == null) return false;
                as_read.~init();
                as_read = mounted_opt.?;
            }
            if (!_.isDirectoryInStandalone(_.compiled_program, as_read.slice())) return false;
            out_key.clear();
            out_key.appendSlice(as_read.slice());
            return true;
        }
        if (_.compiled_program == null) return false;
        const program = _.compiled_program.?;
        if (!program.preserves_source_paths) {
            if (program.rootOnBuildMachine() == null) return false;
            const abs_opt = absoluteKey(name);
            if (abs_opt == null) return false;
            const abs = abs_opt.?.slice();
            if (abs.len == 0 || _.isGone(program, abs)) return false;
            const under_opt = StandaloneGraphView.keyUnderOwnRoot(program, abs);
            if (under_opt == null) return false;
            let under = under_opt.?;
            const is_dir_base = _.dirs.contains(under.slice())
                || program.holdsModuleBelow(under.slice())
                || _.containsWrittenFile(under.slice());
            if (!is_dir_base) {
                const mounted_opt = _.keyOfMountedAsset(under.slice());
                if (mounted_opt == null) return false;
                under.~init();
                under = mounted_opt.?;
            }
            const is_dir_final = (_.dirs.contains(under.slice())
                || program.holdsModuleBelow(under.slice())
                || _.containsWrittenFile(under.slice()))
                && !_.hasFolderVanished(under.slice());
            if (!is_dir_final || sgcpPathExists(abs)) return false;
            out_key.clear();
            out_key.appendSlice(under.slice());
            return true;
        }
        const abs_opt = absoluteKey(name);
        if (abs_opt == null) return false;
        const abs = abs_opt.?.slice();
        if (abs.len == 0 || isRemovedByProgram(abs)) return false;
        if (!_.isNearSourcePaths(program, abs)
            || !_.dirs.contains(abs)
            || _.hasFolderVanished(abs)
            || sgcpPathExists(abs))
        { return false; }
        out_key.clear();
        out_key.appendSlice(abs);
        return true;
    }
    fn entryPointByName(name: []const u8): CompiledEntryPoint? {
        if (_.compiled_program == null) return null;
        const program = _.compiled_program.?;
        if (idx := _.files.getIndex(name)) {
            if (idx <= std.math.maxInt(u32)) { return program.entryPointByFileIndex(@as(u32, @intCast(idx))); }
            return null;
        }
        return program.entryPointByModulePath(name);
    }
    /// The key of the module that the executable starts with.
    fn mainModulePath(): []const u8 {
        const file_opt = _.files.valueAt(@as(usize, _.entry_point_id));
        if (file_opt == null) return "";
        const name = file_opt.?.name;
        if (ep := _.entryPointByName(name)) return ep.module_path;
        return name;
    }
    /// Lists entries in `name` (virtual root or mounted assets, merging aliases).
    fn readdir(name: []const u8, recursive: bool): OwnedListedEntryList? {
        let key_buf = OwnedByteBuf.init();
        if (!_.directoryKey(name, *key_buf)) return null;
        let result = _.listFolder(key_buf.slice(), recursive);
        const at_root = _.listAssetsNamedAtRoot(key_buf.slice(), recursive);
        let ri: usize = 0;
        while (ri < at_root.len()) : (ri += 1) {
            if (rn := at_root.getName(ri)) {
                if (rk := at_root.getKind(ri)) { if (!result.containsEntry(rn, rk)) result.pushCopy(rn, rk); }
            }
        }
        if (alike := _.findFoldersNamedAlike(name, key_buf.slice())) {
            let oi: usize = 0;
            while (oi < alike.others.len()) : (oi += 1) {
                if (other := alike.others.get(oi)) {
                    const sub = _.listFolder(other, recursive);
                    let si: usize = 0;
                    while (si < sub.len()) : (si += 1) {
                        if (sn := sub.getName(si)) {
                            if (sk := sub.getKind(si)) {
                                if (!result.containsEntry(sn, sk)) result.pushCopy(sn, sk);
                            }
                        }
                    }
                }
            }
        }
        return move result;
    }
    ~init() {
        _.files.~init();
        _.dirs.~init();
        if (*p := _.compiled_program) { p.~init(); }
        _.sources_on_disk.~init();
    }
}

/// Where the disk has the file that the program has written, if `name` is its path under the root.
pub fn findWrittenFileInGraph(graph: (*const StandaloneGraphView!)?, name: []const u8): OwnedByteBuf? {
    return findFileOnDisk(graph, name, true);
}

/// `findWrittenFileInGraph` for a module or library: what another process has written is not trusted.
pub fn findWrittenCodeInGraph(graph: (*const StandaloneGraphView!)?, name: []const u8): OwnedByteBuf? {
    return findFileOnDisk(graph, name, false);
}

fn findFileOnDisk(
    graph_opt: (*const StandaloneGraphView!)?,
    name: []const u8,
    trusts_other_processes: bool,
): OwnedByteBuf? {
    if (!hasWrittenFiles() || !isBunStandaloneFilePath(name)) return null;
    const key_opt = absoluteKey(name);
    if (key_opt == null) return null;
    const norm_name = key_opt.?.slice();
    let file_opt: GraphFile? = null;
    if (g_ptr := graph_opt) {
        file_opt = unsafe { g_ptr.lookupFile(norm_name) };
    }
    let found_path: OwnedByteBuf? = null;
    WRITTEN_FILES_MUTEX.lock();
    let i: usize = 0;
    while (i < WRITTEN_FILES.len()) : (i += 1) {
        let matches = false;
        if (wp := WRITTEN_FILES.pathAt(i)) { if (std.mem.eql(u8, wp, norm_name)) matches = true; }
        if (!matches) {
            if (f := file_opt) {
                if (wk := WRITTEN_FILES.keyAt(i)) { if (std.mem.eql(u8, f.name, wk)) matches = true; }
            }
        }
        if (matches) {
            if (dp := WRITTEN_FILES.diskPathAt(i)) {
                let copy = OwnedByteBuf.init();
                copy.appendSlice(dp);
                found_path = move copy;
            }
            break;
        }
    }
    WRITTEN_FILES_MUTEX.unlock();
    if (path := found_path) {
        if (sgcpPathExists(path.slice())) return move path;
        return null;
    }
    if (!trusts_other_processes) return null;
    if (g_ptr := graph_opt) {
        if (f := file_opt) {
            return unsafe { g_ptr.findChangedFile(f) };
        }
    }
    return null;
}

// ============================================================================
// Self-Verification Suite (mirrors compiled_program.rs unit tests)
// ============================================================================

fn sgcpTestEmptyInput(
    image: []const u8,
    image_alignment: usize,
    entry_points: []const CompiledEntryPointInput,
    preserves_source_paths: bool,
): CompiledProgramInput {
    const empty_pkg: [0]CompiledPackageNameInput = undefined;
    const empty_alias: [0]CompiledPathAliasInput = undefined;
    const empty_further: [0]FurtherPackageName = undefined;
    return CompiledProgramInput{
        image: image,
        image_alignment: image_alignment,
        entry_points: entry_points,
        package_names: empty_pkg[0..0],
        path_aliases: empty_alias[0..0],
        further_package_names: empty_further[0..0],
        preserves_source_paths: preserves_source_paths,
    };
}

struct TestWritten {
    bytes: OwnedByteBuf,
    record_at: usize,
    image: StringPointer,

    ~init() { _.bytes.~init(); }
}

fn sgcpTestWrite(
    input: CompiledProgramInput,
    file_indices: []const (u32?),
    prefix_length: usize,
): TestWritten!CompiledProgramErr {
    let builder = GraphStringBuilder.initWithCapacity(prefix_length + capacity(input));
    let i: usize = 0;
    while (i < prefix_length) : (i += 1) { builder.buf.appendByte(0xAA); }
    const img_ptr = appendImage(*builder, input, .InGraph)?;
    const paths = appendEntryPointPaths(*builder, input);
    const record_at = builder.len();
    appendRecord(*builder, input, img_ptr, paths.slice(), file_indices)?;
    return TestWritten{ bytes: builder.takeBuf(), record_at: record_at, image: img_ptr };
}

pub fn verifyImageAlignment(): bool {
    let image: [4096]u8 = undefined;
    @memset(image[0..4096], 0xC3);
    const empty_ep: [0]CompiledEntryPointInput = undefined;
    const empty_idx: [0](u32?) = undefined;
    const input = sgcpTestEmptyInput(image[0..4096], 4096, empty_ep[0..0], false);
    const prefixes: [5]usize = [ 0, 1, 7, 8, 4089 ];
    for (prefix_len of prefixes) {
        const w = sgcpTestWrite(input, empty_idx[0..0], prefix_len) catch return false;
        const offset = @as(usize, w.image.offset);
        if (((PAYLOAD_HEADER_SIZE + offset) % 4096) != 0) return false;
        if (offset < prefix_len || (offset - prefix_len) >= 4096) return false;
        const slice = w.bytes.slice();
        if (!std.mem.eql(u8, slice[offset .. offset + 4096], image[0..4096])) return false;
    }
    const bad = sgcpTestEmptyInput(image[0..4096], 3, empty_ep[0..0], false);
    const bad_res = sgcpTestWrite(bad, empty_idx[0..0], 0) catch |e| {
        return e == error.ImageMisaligned;
    };
    * = bad_res;
    return false;
}

pub fn verifyRecordRoundTrip(): bool {
    let image: [4096]u8 = undefined;
    @memset(image[0..4096], 0xC3);
    const eps: [3]CompiledEntryPointInput = [
        CompiledEntryPointInput{ module_id: 10, source_path: "/a/b.ts", module_path: "/$bunfs/root/b.ts" },
        CompiledEntryPointInput{ module_id: 11, source_path: "/ab/e.ts", module_path: "/$bunfs/root/e.ts" },
        CompiledEntryPointInput{ module_id: 12, source_path: "/a/c/d.ts", module_path: "/$bunfs/root/d.ts" },
    ];
    const indices: [3](u32?) = [ 2, 1, 0 ];
    const input = sgcpTestEmptyInput(image[0..4096], 4096, eps[0..3], true);
    const w = sgcpTestWrite(input, indices[0..3], 5) catch return false;
    const raw = w.bytes.slice();
    const payload = ProgramPayload.fromSlice(raw, null);
    let rec_at = w.record_at;
    const prog = read(payload, *rec_at, 3) catch return false;
    if (rec_at != raw.len) return false;
    if (!prog.preserves_source_paths) return false;
    if (prog.entry_points.len() != 3) return false;
    const ep_slice = prog.entry_points.slice();
    if (ep_slice[0].file_index != 0 || ep_slice[0].module_id != 12) return false;
    if (ep_slice[1].file_index != 1 || ep_slice[1].module_id != 11) return false;
    if (ep_slice[2].file_index != 2 || ep_slice[2].module_id != 10) return false;
    const truncated_payload = ProgramPayload.fromSlice(raw[0 .. raw.len - 1], null);
    let trunc_at = w.record_at;
    const trunc_res = read(truncated_payload, *trunc_at, 3) catch |e| {
        return e == error.CorruptedCompiledProgram;
    };
    * = trunc_res;
    return false;
}

pub fn verifyPackageNamesAndAliases(): bool {
    let image: [4096]u8 = undefined;
    @memset(image[0..4096], 0xC3);
    const eps: [2]CompiledEntryPointInput = [
        CompiledEntryPointInput{ module_id: 10, source_path: "/$bunfs/root/main.js", module_path: "/$bunfs/root/main.js" },
        CompiledEntryPointInput{ module_id: 11, source_path: "/$bunfs/root/node_modules/both/es.mjs", module_path: "/$bunfs/root/node_modules/both/es.mjs" },
    ];
    const pkgs: [2]CompiledPackageNameInput = [
        CompiledPackageNameInput{ path: "/$bunfs/root/node_modules/both", required: 1, imported: 1, hides_other_paths: true },
        CompiledPackageNameInput{ path: "/$bunfs/root/node_modules/open/inner.js", is_hidden_from_require: true },
    ];
    const aliases: [2]CompiledPathAliasInput = [
        CompiledPathAliasInput{ folder: "/$bunfs/root", key: "@lib/*", target: "./aliased/*", kind: .Paths },
        CompiledPathAliasInput{ folder: "/$bunfs/root", key: "*", target: "./src/*", kind: .BaseUrl },
    ];
    let input = sgcpTestEmptyInput(image[0..4096], 4096, eps[0..2], false);
    input.package_names = pkgs[0..2];
    input.path_aliases = aliases[0..2];
    input.loaders_given_to_build = ".pic\x00text\x00";
    input.assets_named_at_root = "a/config.json\x00";
    const indices: [2](u32?) = [ 1, 0 ];
    const w = sgcpTestWrite(input, indices[0..2], 5) catch return false;
    const raw = w.bytes.slice();
    const payload = ProgramPayload.fromSlice(raw, null);
    let rec_at = w.record_at;
    let prog = read(payload, *rec_at, 2) catch return false;
    if (rec_at != raw.len) return false;
    prog.ensureNamesLoaded();
    if (prog.package_names.slice().len != 2) return false;
    if (prog.path_aliases.len() != 2) return false;
    if (!std.mem.eql(u8, prog.loadersGivenToBuild(), ".pic\x00text\x00")) return false;
    return true;
}

pub fn verifyPathHelpers(): bool {
    if (!isNormalizedPosixPath("/")) return false;
    if (!isNormalizedPosixPath("/a/b.c/.d/..e/...")) return false;
    if (isNormalizedPosixPath("/a//b") || isNormalizedPosixPath("/a/./b") || isNormalizedPosixPath("/a/..")) return false;
    if (!isAtOrBelow("/a/b/c", "/a/b") || isAtOrBelow("/a/bc", "/a/b")) return false;
    if (!isSharedLibraryName("libx.so.1.2") || !isSharedLibraryName("x.dylib") || isSharedLibraryName("x.song")) return false;
    let wkey: [19]u8 = undefined;
    @memcpy(wkey[0..19], "b:/~BUN/root/a.txt/");
    const wlen = normalizeWindowsKey(wkey[0..19]);
    if (!std.mem.eql(u8, wkey[0..wlen], "B:/~BUN/root/a.txt")) return false;
    let opened = GraphStat.zeroed();
    opened.ino = 7;
    opened.nlink = 1;
    opened.ctim = PosixTimespec{ sec: 100, nsec: 0 };
    opened.birthtim = PosixTimespec{ sec: 100, nsec: 0 };
    let changed = opened;
    changed.ctim = PosixTimespec{ sec: 200, nsec: 0 };
    changed.birthtim = PosixTimespec{ sec: 200, nsec: 0 };
    if (!isSameFile(changed, opened, false)) return false;
    if (isSameFile(changed, opened, true)) return false;
    return true;
}

pub fn verifyGraphView(): bool {
    let graph = StandaloneGraphView.empty();
    graph.addFile("/$bunfs/root/main.js", GraphFile{ name: "/$bunfs/root/main.js", data: "", loader: .Js });
    graph.addFile("/$bunfs/root/data/note.txt", GraphFile{ name: "/$bunfs/root/data/note.txt", data: "a note", loader: .File });
    if (!graph.ownsDirectory("/$bunfs/root/data")) return false;
    let key_buf = OwnedByteBuf.init();
    if (!graph.directoryKey("/$bunfs/root/data/", *key_buf)) return false;
    if (!std.mem.eql(u8, key_buf.slice(), "/$bunfs/root/data")) return false;
    const listed_opt = graph.readdir("/$bunfs/root/data", false);
    if (listed := listed_opt) {
        if (!listed.containsEntry("note.txt", .File)) return false;
    } else {
        return false;
    }
    if (!std.mem.eql(u8, graph.mainModulePath(), "/$bunfs/root/main.js")) return false;
    return true;
}

pub fn verifyAll(): bool {
    return verifyImageAlignment()
        && verifyRecordRoundTrip()
        && verifyPackageNamesAndAliases()
        && verifyPathHelpers()
        && verifyGraphView();
}
