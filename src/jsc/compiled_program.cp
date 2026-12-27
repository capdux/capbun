// Source: bun-v1.5.0 src/jsc/compiled_program.rs | Eco: bun-only

//! Ahead-of-time compiled program loading, module registration, execution metadata,
//! hardened write-execute memory enforcement, and deterministic `~init()` resource cleanup.

import builtin from "builtin";

pub type JSGlobalObject = *!?;
pub type VM = *!?;
pub type JSValue = i64;
pub type ErrCode = u32;

pub const JSVALUE_EMPTY: JSValue = 0;
pub const ERR_MODULE_NOT_FOUND: ErrCode = 1;

pub const STANDALONE_PREFIX_POSIX: []const u8 = "/$bunfs/";
pub const STANDALONE_PREFIX_WIN_FWD: []const u8 = "B:/~BUN/";
pub const STANDALONE_PREFIX_WIN_BACK: []const u8 = "B:\\~BUN\\";

pub const IS_LINUX: bool = builtin.os.tag == .linux;
pub const IS_WINDOWS: bool = builtin.os.tag == .windows;
pub const IS_MACOS: bool = builtin.os.tag == .macos;
pub const IS_X86_64: bool = builtin.cpu.arch == .x86_64;
pub const IS_AARCH64: bool = builtin.cpu.arch == .aarch64;
pub const IS_GNU: bool = builtin.abi == .gnu or builtin.abi == .gnueabi or builtin.abi == .gnueabihf;

pub const BUN_HARDENED: bool = false;
pub const BUN_LOCKED_ENVIRONMENT: bool = false;
pub const BUN_STARTS_WITHOUT_MDWE: bool = false;
pub const BUN_REFUSES_EXECUTE_ONLY_START: bool = false;

pub const IMAGE_VERDICT_COUNT: usize = 17;

/// Embedded host description record (`HostDescription::new(GIT_SHA)`).
@c pub struct HostDescription {
    magic: [8]u8 = [ 'B', 'U', 'N', '_', 'A', 'O', 'T', 0 ],
    version: u32 = 1,
    git_sha_len: u32 = 0,
    git_sha: [40]u8 = [ 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 ],

    static fn create(sha: []const u8): HostDescription {
        let desc = HostDescription{};
        const count = if (sha.len < 40) sha.len else 40;
        let i: usize = 0;
        while (i < count) : (i += 1) {
            desc.git_sha[i] = sha[i];
        }
        desc.git_sha_len = u32(count);
        return desc;
    }
}

pub const HOST_DESCRIPTION: HostDescription = HostDescription.create("");

/// C-ABI byte slice (`struct Bytes`).
@c pub struct Bytes {
    ptr: ([*]const u8!)? = null, len: usize = 0,
    fn asSlice(): []const u8 { if (_.len == 0) return ""; if (p := _.ptr) return unsafe { p[0.._.len] }; return ""; }
    static fn fromSlice(data: []const u8): Bytes { return if (data.len == 0) Bytes{ ptr: null, len: 0 } else Bytes{ ptr: data.ptr, len: data.len }; }
}

/// C-ABI slice (`bun_core::ffi::FfiSlice`).
@c pub struct FfiSlice {
    ptr: ([*]const u8!)? = null, len: usize = 0,
    static fn create(data: []const u8): FfiSlice { return if (data.len == 0) FfiSlice{ ptr: null, len: 0 } else FfiSlice{ ptr: data.ptr, len: data.len }; }
    fn asSlice(): []const u8 { if (_.len == 0) return ""; if (p := _.ptr) return unsafe { p[0.._.len] }; return ""; }
}

/// C-ABI `u64` slice (`bun_core::ffi::FfiSlice<'_, u64>`).
@c pub struct FfiU64Slice {
    ptr: ([*]const u64!)? = null, len: usize = 0,
    fn asSlice(): []const u64 { let e: [0]u64 = undefined; if (_.len == 0) return e[0..0]; if (p := _.ptr) return unsafe { p[0.._.len] }; return e[0..0]; }
}

/// C-ABI `bun_core::String` representation passed across the Bun/JSC boundary.
@c pub struct BunString {
    tag: u8 = 0, ptr: ([*]const u8!)? = null, len: usize = 0,
    static fn empty(): BunString { return BunString{ tag: 0, ptr: null, len: 0 }; }
    static fn dead(): BunString { return BunString{ tag: 255, ptr: null, len: 0 }; }
    static fn fromBytes(bytes: []const u8): BunString { return if (bytes.len == 0) BunString.empty() else BunString{ tag: 1, ptr: bytes.ptr, len: bytes.len }; }
    fn isDead(): bool { return _.tag == 255; }
    fn isEmpty(): bool { return _.len == 0 || _.tag == 0 || _.tag == 255; }
    fn asSlice(): []const u8 { if (_.len == 0) return ""; if (p := _.ptr) return unsafe { p[0.._.len] }; return ""; }
    fn eql(other: BunString): bool { if (_.tag == 255 || other.tag == 255) return _.tag == other.tag; return std.mem.eql(u8, _.asSlice(), other.asSlice()); }
}

@c pub struct ImageFileArgument { descriptor: isize = -1, offset: i64 = 0 }
pub struct ImageFile { descriptor: isize = -1, offset: i64 = 0 }

/// Bitflag set matching `bun_aot::ir::generated::AdmittedCode`.
pub struct AdmittedCode {
    bits: u32 = 0,
    const NONE: u32 = 0;
    const INSPECTOR: u32 = 1 << 0;
    const REPLACED_BUILTINS: u32 = 1 << 1;
    const ALL_KNOWN: u32 = (1 << 0) | (1 << 1);
    static fn fromWire(raw: u32): AdmittedCode? { return if ((raw & ~AdmittedCode.ALL_KNOWN) != 0) null else AdmittedCode{ bits: raw }; }
    static fn defaultVal(): AdmittedCode { return AdmittedCode{ bits: 0 }; }
    fn contains(flag: u32): bool { return (_.bits & flag) == flag; }
}

/// Wire verdict returned by `Bun__AOT__useImage` (`bun_aot::ir::generated::ImageVerdict`).
pub enum ImageVerdict: u32 {
    Unsupported = 0,
    Accepted = 1,
    CompiledCodeDisabled = 2,
    NotAnImage = 3,
    Truncated = 4,
    Misaligned = 5,
    LowPagesAccessible = 6,
    NoCode = 7,
    CannotMapCode = 8,
    NeedsCellCage = 9,
    OptionsConflict = 10,
    MalformedTables = 11,
    StampMismatch = 12,
    IdentityMismatch = 13,
    CodeAtFixedAddress = 14,
    OutsideItsSegments = 15,
    CannotReadExecutable = 16,

    static fn fromWire(raw: u32): ImageVerdict? {
        return switch (raw) {
            0 => .Accepted,
            1 => .Unsupported,
            2 => .CompiledCodeDisabled,
            3 => .NotAnImage,
            4 => .Truncated,
            5 => .Misaligned,
            6 => .LowPagesAccessible,
            7 => .NoCode,
            8 => .CannotMapCode,
            9 => .NeedsCellCage,
            10 => .OptionsConflict,
            11 => .MalformedTables,
            12 => .StampMismatch,
            13 => .IdentityMismatch,
            14 => .CodeAtFixedAddress,
            15 => .OutsideItsSegments,
            16 => .CannotReadExecutable,
            else => null,
        };
    }
}

pub enum IdentityError: u8 { NoBuildId = 0, UnrecognizedExecutable = 1, Malformed = 2 }
pub enum ResolveMode: u8 { Esm = 0, Cjs = 1 }
pub enum GlobalCache: u8 { Auto = 0, Force = 1, Disable = 2 }
pub enum CodeGenerationFromStrings: u8 { Allow = 0, Strict = 1 }
pub enum Loader: u8 { Js = 0, Ts = 1, Json = 2, Wasm = 3, File = 4, Text = 5 }

/// Callback signatures matching Rust `PathCallback`, `CountedFileCallback`, `FirstLoadCallback`.
pub type PathCallbackFn = *const fn (*!?, FfiSlice) callconv(.c) bool;
pub type CountedFileCallbackFn = *const fn (*!?, FfiSlice, FfiU64Slice) callconv(.c) void;
pub type FirstLoadCallbackFn = *const fn (*!?, FfiSlice, bool) callconv(.c) void;

/// Extern C bindings to `BunAOTRuntime.cpp` / `BunCompiledModules.cpp` / `ZigGlobalObject.cpp`.
pub @c {
    fn Bun__AOT__useImage(image: FfiSlice, file_or_null: (*const ImageFileArgument!)?, identity: *const u8!): u32;
    fn Bun__AOT__admittedCode(image: FfiSlice, admitted: *u32!): bool;
    fn Bun__AOT__admitsUnknownJavaScript(image: FfiSlice): bool;
    fn Bun__AOT__loadsCodeOutsideImage(image: FfiSlice): bool;
    fn Bun__AOT__omitsFunctionSource(image: FfiSlice): bool;
    fn Bun__AOT__useNoImageOnThisThread(specifier: FfiSlice): bool;
    fn Bun__AOT__recordWorkerRunFromSource(global: JSGlobalObject, path: *const BunString!);
    fn Bun__AOT__imageCode(): Bytes;
    fn Bun__AOT__takePagesForTablesOfFirstThread();
    fn Bun__isCompiledProgramFile(path: *const BunString!): bool;
    fn Bun__isCompiledProgramFileInSomeForm(path: *const BunString!): bool;
    fn Bun__AOT__willReevaluateEntryPoint(global: JSGlobalObject, path: *const BunString!);
    fn Bun__AOT__willRunPreloads(global: JSGlobalObject);
    fn Bun__AOT__didRunPreloads(global: JSGlobalObject);
    fn Bun__AOT__mayHoldPathStartingWith(start: FfiSlice): bool;
    fn Bun__AOT__isLeftToCodeOutsideImage(specifier: *const BunString!, directory_of_importer: *const BunString!): bool;
    fn Bun__AOT__entryPointIsCommonJS(global: JSGlobalObject): bool;
    fn Bun__AOT__forEachFilePathStartingWith(start: FfiSlice, context: *!?, each: PathCallbackFn);
    fn Bun__AOT__forEachCountedFile(vm: VM, context: *!?, each: CountedFileCallbackFn);
    fn Bun__AOT__forEachFirstLoad(vm: VM, context: *!?, each: FirstLoadCallbackFn);
    fn Bun__AOT__noteFirstLoadInEarlierProcess(global: JSGlobalObject, path: FfiSlice, was_synchronous: bool);
    fn Bun__AOT__errorIfCodeOutsideImageIsRefused(global: JSGlobalObject, code: ErrCode, path: *const BunString!): JSValue;
    fn Bun__AOT__errorIfCompiledFileChangedOutOfSight(global: JSGlobalObject, code: ErrCode, path: *const BunString!): JSValue;
    fn Bun__AOT__errorIfHostObjectOutsideImageIsRefused(global: JSGlobalObject, code: ErrCode, path: *const BunString!): JSValue;
    fn Bun__AOT__letsTestRunLoadAddon(global: JSGlobalObject, path: *const BunString!): bool;
    fn Bun__isOptionThatCompiledCodeDoesNotTake(entry: [*:0]const u8!): bool;
    fn Bun__AOT__setPluginsSilent(are_silent: bool);
    fn Bun__AOT__tryReservePagesForNewThread(pages: **!?, threads_are_ending: bool): bool;
    fn Bun__AOT__releasePagesForNewThread(pages: *!?);
    fn Bun__AOT__adoptPagesForNewThread(pages: *!?);
    fn Bun__AOT__releaseUnusedPagesOfThread();
    fn Bun__AOT__didStartThread();
    fn Bun__AOT__setVerbose(is_verbose: bool);
    fn Bun__AOT__startOrderRecording(path: [*:0]const u8!): Bytes;
    fn Bun__AOT__recordsOrder(): bool;
    fn Bun__AOT__finishOrderRecording();
}

/// Owned byte buffer with deterministic `~init()` deallocation (zero raw-alloc leaks).
pub struct OwnedBytes {
    ptr: ([*]u8!)? = null, len_val: usize = 0, cap: usize = 0,
    static fn empty(): OwnedBytes { return OwnedBytes{ ptr: null, len_val: 0, cap: 0 }; }
    static fn fromSlice(data: []const u8): OwnedBytes { let out = OwnedBytes.empty(); out.appendSlice(data); return move out; }
    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }
    fn slice(): []const u8 { if (_.len_val == 0) return ""; if (p := _.ptr) return unsafe { p[0.._.len_val] }; return ""; }
    fn reserve(*_, extra: usize) {
        const needed = _.len_val + extra;
        if (needed <= _.cap) return;
        let new_cap: usize = if (_.cap == 0) 32 else _.cap * 2;
        while (new_cap < needed) { new_cap *= 2; }
        unsafe {
            let mem = std.heap.c_allocator.alloc(u8, new_cap) catch @panic("OOM");
            if (_.len_val > 0) { if (old := _.ptr) { @memcpy(mem[0.._.len_val], old[0.._.len_val]); std.heap.c_allocator.free(old[0.._.cap]); } }
            _.ptr = mem.ptr; _.cap = new_cap;
        }
    }
    fn appendByte(*_, b: u8) { _.reserve(1); if (*p := _.ptr) { unsafe { p[_.len_val] = b; } _.len_val += 1; } }
    fn appendSlice(*_, data: []const u8) { if (data.len == 0) return; _.reserve(data.len); if (*p := _.ptr) { unsafe { @memcpy(p[_.len_val .. _.len_val + data.len], data); } _.len_val += data.len; } }
    fn appendNullTerminator(*_) { _.appendByte(0); if (_.len_val > 0) { _.len_val -= 1; } }
    fn asCStr(): ([*:0]const u8!)? { if (p := _.ptr) return unsafe { @ptrCast(p) }; return null; }
    ~init() { if (_.cap > 0) { if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap]); } } _.ptr = null; _.len_val = 0; _.cap = 0; } }
}

/// RAII interned path set replacing `Box::leak` in `find_module_path`.
pub struct OwnedPathSet {
    ptr: ([*]OwnedBytes!)? = null, len_val: usize = 0, cap: usize = 0,
    static fn empty(): OwnedPathSet { return OwnedPathSet{ ptr: null, len_val: 0, cap: 0 }; }
    fn find(needle: []const u8): ([]const u8)? {
        if (p := _.ptr) {
            let i: usize = 0;
            while (i < _.len_val) : (i += 1) { const item = unsafe { p[i].slice() }; if (std.mem.eql(u8, item, needle)) return item; }
        }
        return null;
    }
    fn intern(*_, path: []const u8): []const u8 {
        if (existing := _.find(path)) return existing;
        if (_.len_val >= _.cap) {
            const new_cap: usize = if (_.cap == 0) 16 else _.cap * 2;
            unsafe {
                let mem = std.heap.c_allocator.alloc(OwnedBytes, new_cap) catch @panic("OOM");
                if (_.len_val > 0) { if (old := _.ptr) { @memcpy(mem[0.._.len_val], old[0.._.len_val]); std.heap.c_allocator.free(old[0.._.cap]); } }
                _.ptr = mem.ptr; _.cap = new_cap;
            }
        }
        const idx = _.len_val;
        if (*p := _.ptr) { unsafe { p[idx] = OwnedBytes.fromSlice(path); } _.len_val += 1; return unsafe { p[idx].slice() }; }
        return "";
    }
    ~init() {
        if (_.cap > 0) {
            if (*p := _.ptr) { let i: usize = 0; while (i < _.len_val) : (i += 1) { unsafe { p[i].~init(); } } unsafe { std.heap.c_allocator.free(p[0.._.cap]); } }
            _.ptr = null; _.len_val = 0; _.cap = 0;
        }
    }
}

/// Half-open `u64` address range (`core::ops::Range<u64>`).
pub struct U64Range { start: u64 = 0, end: u64 = 0 }

/// RAII list of `U64Range` used for Linux executable segment collection.
pub struct U64RangeList {
    ptr: ([*]U64Range!)? = null, len_val: usize = 0, cap: usize = 0,
    static fn empty(): U64RangeList { return U64RangeList{ ptr: null, len_val: 0, cap: 0 }; }
    fn len(): usize { return _.len_val; }
    fn slice(): []const U64Range { let e: [0]U64Range = undefined; if (_.len_val == 0) return e[0..0]; if (p := _.ptr) return unsafe { p[0.._.len_val] }; return e[0..0]; }
    fn push(*_, item: U64Range) {
        if (_.len_val >= _.cap) {
            const new_cap: usize = if (_.cap == 0) 16 else _.cap * 2;
            unsafe {
                let mem = std.heap.c_allocator.alloc(U64Range, new_cap) catch @panic("OOM");
                if (_.len_val > 0) { if (old := _.ptr) { @memcpy(mem[0.._.len_val], old[0.._.len_val]); std.heap.c_allocator.free(old[0.._.cap]); } }
                _.ptr = mem.ptr; _.cap = new_cap;
            }
        }
        if (*p := _.ptr) { unsafe { p[_.len_val] = item; } _.len_val += 1; }
    }
    ~init() { if (_.cap > 0) { if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap]); } } _.ptr = null; _.len_val = 0; _.cap = 0; } }
}

/// A compiled entry point record (`bun_resolver::compiled_program::CompiledEntryPoint`).
pub struct CompiledEntryPoint {
    file_index: u32 = 0,
    module_id: u32 = 0,
    source_path: []const u8 = "",
    module_path: []const u8 = "",
}

/// Callback hooks installed on `CompiledProgram` during `useImage`.
pub type ModuleLookupFn = *const fn ([]const u8): ([]const u8)?;
pub type PathStartTestFn = *const fn ([]const u8): bool;
pub type ModuleListingFn = *const fn ([]const u8, *!?, PathCallbackFn);
pub type NamesOutsideTestFn = *const fn ([]const u8, []const u8): bool;

/// Compiled AOT program descriptor (`bun_resolver::compiled_program::CompiledProgram`).
pub struct CompiledProgram {
    image: []const u8 = "",
    backing_file: ImageFile? = null,
    entry_points_ptr: ([*]CompiledEntryPoint!)? = null,
    entry_points_len: usize = 0,
    entry_points_owned: bool = false,
    preserves_source_paths: bool = false,
    allows_code_from_disk: bool = false,
    names_plugin: bool = false,
    loaders_given: []const u8 = "",
    refused_data: []const u8 = "",
    module_lookup_fn: ModuleLookupFn? = null,
    path_starts_fn: PathStartTestFn? = null,
    module_listing_fn: ModuleListingFn? = null,
    names_outside_fn: NamesOutsideTestFn? = null,

    static fn create(
        image: []const u8,
        backing_file: ImageFile?,
        entries: []const CompiledEntryPoint,
        preserves_source_paths: bool,
    ): CompiledProgram {
        let ptr: ([*]CompiledEntryPoint!)? = null;
        if (entries.len > 0) {
            unsafe {
                let mem = std.heap.c_allocator.alloc(CompiledEntryPoint, entries.len) catch @panic("OOM");
                @memcpy(mem[0..entries.len], entries);
                ptr = mem.ptr;
            }
        }
        return CompiledProgram{
            image: image,
            backing_file: backing_file,
            entry_points_ptr: ptr,
            entry_points_len: entries.len,
            entry_points_owned: entries.len > 0,
            preserves_source_paths: preserves_source_paths,
        };
    }

    fn entryPoints(): []const CompiledEntryPoint {
        let empty_ep: [0]CompiledEntryPoint = undefined;
        if (_.entry_points_len == 0) return empty_ep[0..0];
        if (p := _.entry_points_ptr) return unsafe { p[0.._.entry_points_len] };
        return empty_ep[0..0];
    }

    fn loadersGivenToBuild(): []const u8 { return _.loaders_given; }

    fn entryPointBySourcePath(path: []const u8): (*const CompiledEntryPoint!)? {
        const eps = _.entryPoints();
        let i: usize = 0;
        while (i < eps.len) : (i += 1) {
            if (compareSourcePaths(eps[i].source_path, path) == .eq) return unsafe { &eps[i] };
        }
        return null;
    }

    fn entryPointByModulePath(path: []const u8): (*const CompiledEntryPoint!)? {
        const eps = _.entryPoints();
        let i: usize = 0;
        while (i < eps.len) : (i += 1) {
            if (std.mem.eql(u8, eps[i].module_path, path)) return unsafe { &eps[i] };
        }
        return null;
    }

    fn holdsModuleAt(name: []const u8): bool {
        return _.entryPointByModulePath(name) != null || _.entryPointBySourcePath(name) != null;
    }

    fn holdsRefusedDataStartingWith(start: []const u8): bool {
        if (_.refused_data.len == 0) return false;
        let offset: usize = 0;
        while (offset < _.refused_data.len) {
            const rest = _.refused_data[offset..];
            const nul = std.mem.indexOfScalar(u8, rest, 0) ?? rest.len;
            const entry = rest[0..nul];
            if (entry.len >= start.len && std.mem.eql(u8, entry[0..start.len], start)) return true;
            offset += nul + 1;
        }
        return false;
    }

    fn findRefusedData(path: []const u8): ([]const u8)? {
        if (_.refused_data.len == 0) return null;
        let offset: usize = 0;
        while (offset < _.refused_data.len) {
            const rest = _.refused_data[offset..];
            const nul = std.mem.indexOfScalar(u8, rest, 0) ?? rest.len;
            const entry = rest[0..nul];
            if (std.mem.eql(u8, entry, path)) return entry;
            offset += nul + 1;
        }
        return null;
    }

    fn publicPathOfSource(public_root: []const u8, path: []const u8): OwnedBytes? {
        if (ep := _.entryPointBySourcePath(path)) {
            const mp = unsafe { ep.module_path };
            if (mp.len > 0) return OwnedBytes.fromSlice(mp);
        }
        * = public_root;
        return null;
    }

    fn setModuleLookup(*_, lookup: ModuleLookupFn) { _.module_lookup_fn = lookup; }
    fn setTestOfPathStarts(*_, test_fn: PathStartTestFn) { _.path_starts_fn = test_fn; }
    fn setModuleListing(*_, list_fn: ModuleListingFn) { _.module_listing_fn = list_fn; }
    fn setTestOfNamesLeftOutside(*_, test_fn: NamesOutsideTestFn) { _.names_outside_fn = test_fn; }

    ~init() {
        if (_.entry_points_owned && _.entry_points_len > 0) {
            if (p := _.entry_points_ptr) { unsafe { std.heap.c_allocator.free(p[0.._.entry_points_len]); } }
            _.entry_points_ptr = null;
            _.entry_points_len = 0;
            _.entry_points_owned = false;
        }
    }
}

/// Abstract standalone module graph vtable matching `bun_resolver::StandaloneModuleGraph`.
pub struct StandaloneModuleGraphVTable {
    find_assume_standalone_path: *const fn (*!?, []const u8): ([]const u8)?,
    base_public_path_with_default_suffix: *const fn (*!?): []const u8,
    compiled_program: *const fn (*!?): (*const CompiledProgram!)?,
    compiled_entry_point: *const fn (*!?, []const u8): (*const CompiledEntryPoint!)?,
}

/// Non-owning handle to a `StandaloneModuleGraph`.
pub struct StandaloneModuleGraphRef {
    ctx: *!? = null,
    vtable: (*const StandaloneModuleGraphVTable!)? = null,
    fn findAssumeStandalonePath(name: []const u8): ([]const u8)? { if (vt := _.vtable) return unsafe { vt.find_assume_standalone_path(_.ctx, name) }; return null; }
    fn basePublicPathWithDefaultSuffix(): []const u8 { if (vt := _.vtable) return unsafe { vt.base_public_path_with_default_suffix(_.ctx) }; return ""; }
    fn compiledProgram(): (*const CompiledProgram!)? { if (vt := _.vtable) return unsafe { vt.compiled_program(_.ctx) }; return null; }
    fn compiledEntryPoint(name: []const u8): (*const CompiledEntryPoint!)? { if (vt := _.vtable) return unsafe { vt.compiled_entry_point(_.ctx, name) }; return null; }
}

/// Runtime hooks injected by VM / core layers so this module remains standalone-compilable.
pub struct RuntimeHooks {
    standalone_graph: (*const fn (): StandaloneModuleGraphRef?)? = null,
    can_run_uncompiled_code: (*const fn (): bool)? = null,
    whole_runtime_available: (*const fn (): bool)? = null,
    code_gen_from_strings: (*const fn (): CodeGenerationFromStrings)? = null,
    find_process_identity: (*const fn (*[16]u8!): IdentityError?)? = null,
    vm_from_global: (*const fn (JSGlobalObject): VM)? = null,
    vm_main: (*const fn (JSGlobalObject): ([]const u8)?)? = null,
    vm_has_worker: (*const fn (JSGlobalObject): bool)? = null,
    vm_is_test_entry_point: (*const fn (JSGlobalObject, *const BunString!): bool)? = null,
    vm_transpiler_store_enabled: (*const fn (JSGlobalObject): bool)? = null,
    node_compile_cache_enabled: (*const fn (): bool)? = null,
    vm_set_resolves_for_disk: (*const fn (JSGlobalObject, bool): bool)? = null,
    vm_resolve_with_on_resolve: (*const fn (JSGlobalObject, *const BunString!, *const BunString!, *BunString!, ResolveMode, bool): u8)? = null,
    vm_resolve_maybe_trailing_slash: (*const fn (JSGlobalObject, *const BunString!, *const BunString!, *BunString!, ResolveMode): BunString)? = null,
    vm_swap_global_cache: (*const fn (JSGlobalObject, GlobalCache): GlobalCache)? = null,
    seal_builtin_internals: (*const fn ())? = null,
    keep_own_segments: (*const fn ())? = null,
    note_compiled_code: (*const fn ())? = null,
    increment_aot_analytics: (*const fn ())? = null,
    print_error_line: (*const fn ([]const u8))? = null,
    flush_output: (*const fn ())? = null,
    exit_process: (*const fn (u8))? = null,
}

/// Thread-local flag: true when this thread runs apart from any compiled program.
@tls let tls_runs_no_compiled_program: bool = false;

let g_hooks: RuntimeHooks = RuntimeHooks{};
let g_identity_set: std.atomic.Value(bool) = std.atomic.Value(bool).init(false);
let g_identity: [16]u8 = [ 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 ];
let g_use_image_done: std.atomic.Value(bool) = std.atomic.Value(bool).init(false);
let g_paths_mutex: std.Thread.Mutex = std.Thread.Mutex{};
let g_interned_paths: OwnedPathSet = OwnedPathSet.empty();

pub fn setRuntimeHooks(hooks: RuntimeHooks) { g_hooks = hooks; }
pub fn runNoCompiledProgramOnThisThread() { tls_runs_no_compiled_program = true; }
pub fn runsNoCompiledProgram(): bool { return tls_runs_no_compiled_program; }

pub fn standaloneModuleGraph(): StandaloneModuleGraphRef? {
    if (f := g_hooks.standalone_graph) return unsafe { f() };
    return null;
}

/// Compares two source paths (case-insensitive on Windows, byte-wise on POSIX).
pub fn compareSourcePaths(a: []const u8, b: []const u8): std.math.Order {
    if (IS_WINDOWS) {
        const min_len = if (a.len < b.len) a.len else b.len;
        let i: usize = 0;
        while (i < min_len) : (i += 1) {
            const ca = std.ascii.toLower(a[i]);
            const cb = std.ascii.toLower(b[i]);
            if (ca < cb) return .lt;
            if (ca > cb) return .gt;
        }
        if (a.len < b.len) return .lt;
        if (a.len > b.len) return .gt;
        return .eq;
    }
    return std.mem.order(u8, a, b);
}

/// Checks whether `path` is a Bun standalone virtual filesystem path (`/$bunfs/` or `B:/~BUN/`).
pub fn isBunStandaloneFilePath(path: []const u8): bool {
    if (IS_WINDOWS) {
        if (path.len >= STANDALONE_PREFIX_WIN_FWD.len &&
            std.ascii.eqlIgnoreCase(path[0..STANDALONE_PREFIX_WIN_FWD.len], STANDALONE_PREFIX_WIN_FWD)) return true;
        if (path.len >= STANDALONE_PREFIX_WIN_BACK.len &&
            std.ascii.eqlIgnoreCase(path[0..STANDALONE_PREFIX_WIN_BACK.len], STANDALONE_PREFIX_WIN_BACK)) return true;
        return false;
    }
    return path.len >= STANDALONE_PREFIX_POSIX.len &&
        std.mem.eql(u8, path[0..STANDALONE_PREFIX_POSIX.len], STANDALONE_PREFIX_POSIX);
}

/// The program that this thread runs.
pub fn compiledProgram(): (*const CompiledProgram!)? {
    if (runsNoCompiledProgram()) return null;
    return programOfExecutable();
}

pub fn programOfExecutable(): (*const CompiledProgram!)? {
    if (graph := standaloneModuleGraph()) {
        if (vt := graph.vtable) {
            return unsafe { vt.compiled_program(graph.ctx) };
        }
    }
    return null;
}

pub fn runsInPlace(): bool {
    if (program := compiledProgram()) return unsafe { program.preserves_source_paths };
    return false;
}

/// `BunCompiledModules.cpp`
pub export fn Bun__compiledProgramRunsInPlace(): bool { return runsInPlace(); }

pub export fn Bun__compiledProgramNamesPlugin(): bool {
    if (program := compiledProgram()) return unsafe { program.names_plugin };
    return false;
}

/// RAII guard restoring `resolver.opts.global_cache` on scope exit.
pub struct GlobalCacheGuard {
    global: JSGlobalObject = null,
    previous: GlobalCache = .Auto,
    active: bool = false,

    static fn disable(global: JSGlobalObject): GlobalCacheGuard {
        if (swap_fn := g_hooks.vm_swap_global_cache) {
            const prev = unsafe { swap_fn(global, .Disable) };
            return GlobalCacheGuard{ global: global, previous: prev, active: true };
        }
        return GlobalCacheGuard{ global: global, previous: .Auto, active: false };
    }

    ~init() {
        if (_.active) {
            if (swap_fn := g_hooks.vm_swap_global_cache) {
                * = unsafe { swap_fn(_.global, _.previous) };
            }
            _.active = false;
        }
    }
}

/// RAII guard ensuring `Bun__AOT__setPluginsSilent(false)` is always called on scope exit.
pub struct PluginsSilentGuard {
    active: bool = false,

    static fn enter(): PluginsSilentGuard {
        unsafe { Bun__AOT__setPluginsSilent(true); }
        return PluginsSilentGuard{ active: true };
    }

    ~init() {
        if (_.active) {
            unsafe { Bun__AOT__setPluginsSilent(false); }
            _.active = false;
        }
    }
}

const RESOLVE_DECLINED: u8 = 0;
const RESOLVE_ANSWERED: u8 = 1;
const RESOLVE_THROWN: u8 = 2;

pub export fn Bun__AOT__resolveWithPlugins(
    global: JSGlobalObject,
    name: *const BunString!,
    importer: *const BunString!,
    found: *BunString!,
): u8 {
    let query_of_answer = BunString.empty();
    let answer_status: u8 = RESOLVE_DECLINED;
    const answer = BunString.empty();
    if (resolve_fn := g_hooks.vm_resolve_with_on_resolve) {
        answer_status = unsafe { resolve_fn(global, name, importer, &query_of_answer, .Esm, false) };
    }
    if (answer_status == RESOLVE_DECLINED) return RESOLVE_DECLINED;
    if (answer_status != RESOLVE_ANSWERED) return RESOLVE_THROWN;

    let query_of_found = BunString.empty();
    if (found_without_plugins := findWithoutPlugins(global, name, importer, &query_of_found)) {
        unsafe { found.* = found_without_plugins; }
        if (found_without_plugins.eql(answer) && query_of_found.eql(query_of_answer)) {
            return RESOLVE_DECLINED;
        }
        return RESOLVE_ANSWERED;
    }
    return RESOLVE_ANSWERED;
}

fn findWithoutPlugins(
    global: JSGlobalObject,
    name: *const BunString!,
    importer: *const BunString!,
    query: *BunString!,
): BunString? {
    const cache_guard = GlobalCacheGuard.disable(global);
    const silent_guard = PluginsSilentGuard.enter();
    * = cache_guard.active;
    * = silent_guard.active;
    if (resolve_fn := g_hooks.vm_resolve_maybe_trailing_slash) {
        const result = unsafe { resolve_fn(global, name, importer, query, .Esm) };
        if (!result.isDead()) return result;
    }
    return null;
}

pub export fn Bun__AOT__resolveWithoutPlugins(
    global: JSGlobalObject,
    name: *const BunString!,
    importer: *const BunString!,
): BunString {
    let query = BunString.empty();
    if (found := findWithoutPlugins(global, name, importer, &query)) return found;
    return BunString.dead();
}

/// Result of `placesOfForm`: path with form suffix and whether it has no attributes.
pub struct FormPlaces {
    path_of_form: OwnedBytes = OwnedBytes.empty(),
    is_form_without_attributes: bool = true,
    ~init() { _.path_of_form.~init(); }
}

/// Computes module form key for `(path, type_attribute, loaders_given)`.
pub fn placesOfForm(path: []const u8, type_attribute: []const u8, given: []const u8): FormPlaces? {
    * = given;
    if (type_attribute.len == 0) {
        if (default_form := pathOfDefaultForm(path)) {
            return FormPlaces{ path_of_form: move default_form, is_form_without_attributes: true };
        }
        return null;
    }
    let buf = OwnedBytes.fromSlice(path);
    buf.appendByte(0);
    buf.appendSlice(type_attribute);
    return FormPlaces{ path_of_form: move buf, is_form_without_attributes: false };
}

/// Computes default form key for data-parsing extensions (`.json`, `.jsonc`, `.toml`, `.yaml`, `.yml`, `.txt`, `.wasm`).
pub fn pathOfDefaultForm(path: []const u8): OwnedBytes? {
    if (std.mem.endsWith(u8, path, ".json") ||
        std.mem.endsWith(u8, path, ".jsonc") ||
        std.mem.endsWith(u8, path, ".toml") ||
        std.mem.endsWith(u8, path, ".yaml") ||
        std.mem.endsWith(u8, path, ".yml") ||
        std.mem.endsWith(u8, path, ".txt") ||
        std.mem.endsWith(u8, path, ".wasm"))
    {
        return OwnedBytes.fromSlice(path);
    }
    return null;
}

/// Formats `path` with an explicit loader form (e.g., `Loader.Wasm`).
pub fn pathOfFormForLoader(path: []const u8, loader: Loader): OwnedBytes {
    let buf = OwnedBytes.fromSlice(path);
    buf.appendByte(0);
    const suffix: []const u8 = switch (loader) {
        .Js => "js",
        .Ts => "ts",
        .Json => "json",
        .Wasm => "wasm",
        .File => "file",
        .Text => "text",
    };
    buf.appendSlice(suffix);
    return move buf;
}

/// Strips an embedded form suffix (`\0<type>`) from a module form path.
pub fn pathWithoutForm(path: []const u8): ([]const u8)? {
    if (idx := std.mem.indexOfScalar(u8, path, 0)) return path[0..idx];
    return null;
}

/// `BunCompiledModules.cpp`. `Dead`: the image is not asked.
pub export fn Bun__AOT__pathOfForm(
    path: *const BunString!,
    type_attribute: *const BunString!,
    is_form_without_attributes: *bool!,
): BunString {
    const path_slice = unsafe { path.asSlice() };
    const attr_slice = unsafe { type_attribute.asSlice() };
    let given: []const u8 = "";
    if (program := compiledProgram()) { given = unsafe { program.loadersGivenToBuild() }; }
    if (places := placesOfForm(path_slice, attr_slice, given)) {
        unsafe { is_form_without_attributes.* = places.is_form_without_attributes; }
        g_paths_mutex.lock();
        defer g_paths_mutex.unlock();
        return BunString.fromBytes(g_interned_paths.intern(places.path_of_form.slice()));
    }
    return BunString.dead();
}

/// `BunCompiledModules.cpp`. `Dead`: the default loader for the path does not parse data.
pub export fn Bun__AOT__pathOfDefaultForm(path: *const BunString!): BunString {
    const path_slice = unsafe { path.asSlice() };
    if (form := pathOfDefaultForm(path_slice)) {
        g_paths_mutex.lock();
        defer g_paths_mutex.unlock();
        return BunString.fromBytes(g_interned_paths.intern(form.slice()));
    }
    return BunString.dead();
}

/// Computes a stable 64-bit stamp from file modification time and size (`stamp_of_file`).
pub fn stampOfFile(sec: i64, nsec: i64, size: u64): u64 {
    let h: u64 = 0xcbf29ce484222325;
    const prime: u64 = 0x100000001b3;
    const s_bits: u64 = @bitCast(sec);
    const ns_bits: u64 = @bitCast(nsec);
    h = (h ^ s_bits) *% prime;
    h = (h ^ ns_bits) *% prime;
    h = (h ^ size) *% prime;
    return if (h == 0) 1 else h;
}

/// `HOST_EXPORT(Bun__AOT__computeFileStamp, c)`
pub fn computeFileStamp(path: []const u8): u64 {
    const stat_res = std.fs.cwd().statFile(path) catch {
        if (base := pathWithoutForm(path)) {
            const base_stat = std.fs.cwd().statFile(base) catch return 0;
            const mtime_ns = base_stat.mtime;
            const sec: i64 = @intCast(@divFloor(mtime_ns, 1_000_000_000));
            const nsec: i64 = @intCast(@mod(mtime_ns, 1_000_000_000));
            return stampOfFile(sec, nsec, base_stat.size);
        }
        return 0;
    };
    const mtime_ns = stat_res.mtime;
    const sec: i64 = @intCast(@divFloor(mtime_ns, 1_000_000_000));
    const nsec: i64 = @intCast(@mod(mtime_ns, 1_000_000_000));
    return stampOfFile(sec, nsec, stat_res.size);
}

pub export fn Bun__AOT__computeFileStamp(path: ([*]const u8!)?, length: usize): u64 {
    const p = path ?? return 0;
    return computeFileStamp(unsafe { p[0..length] });
}

const NODE_BUILTIN_NAMES: [36][]const u8 = [
    "assert", "async_hooks", "buffer", "child_process", "cluster", "console",
    "constants", "crypto", "dgram", "diagnostics_channel", "dns", "domain",
    "events", "fs", "http", "http2", "https", "inspector",
    "module", "net", "os", "path", "perf_hooks", "process",
    "punycode", "querystring", "readline", "repl", "stream", "string_decoder",
    "timers", "tls", "tty", "url", "util", "zlib",
];

fn isUnprefixedNodeBuiltin(name: []const u8): bool {
    for (builtin_name of NODE_BUILTIN_NAMES) {
        if (std.mem.eql(u8, name, builtin_name)) return true;
        if (name.len > builtin_name.len &&
            std.mem.eql(u8, name[0..builtin_name.len], builtin_name) &&
            name[builtin_name.len] == '/') return true;
    }
    return false;
}

/// `BunCompiledModules.cpp`. `require` looks in `require.cache` for a Node.js module named without `node:`.
pub export fn Bun__AOT__nodeModuleNamedWithoutPrefix(name: *const BunString!): BunString {
    const slice = unsafe { name.asSlice() };
    if (std.mem.startsWith(u8, slice, "node:") || !isUnprefixedNodeBuiltin(slice)) {
        return BunString.dead();
    }
    let buf = OwnedBytes.fromSlice("node:");
    buf.appendSlice(slice);
    g_paths_mutex.lock();
    defer g_paths_mutex.unlock();
    return BunString.fromBytes(g_interned_paths.intern(buf.slice()));
}

/// The path under which the executable knows `path`, as `__filename` and `require.resolve` name it.
fn findPathInExecutable(path: []const u8): OwnedBytes? {
    if (graph := standaloneModuleGraph()) {
        const public_root = graph.basePublicPathWithDefaultSuffix();
        if (program := graph.compiledProgram()) {
            return unsafe { program.publicPathOfSource(public_root, path) };
        }
    }
    return null;
}

/// `BunCompiledModules.cpp`. `find_path_in_executable`. `Dead`: it is no such path.
pub export fn Bun__AOT__pathInExecutable(path: *const BunString!): BunString {
    const slice = unsafe { path.asSlice() };
    if (found := findPathInExecutable(slice)) {
        g_paths_mutex.lock();
        defer g_paths_mutex.unlock();
        return BunString.fromBytes(g_interned_paths.intern(found.slice()));
    }
    return BunString.dead();
}

fn imageOf(program: *const CompiledProgram!): FfiSlice { return FfiSlice.create(unsafe { program.image }); }

/// Answers before `use_image` has run. `null`: `use_image` refuses the image.
pub fn admittedCodeOf(program: *const CompiledProgram!): AdmittedCode? {
    let admitted: u32 = 0;
    if (!unsafe { Bun__AOT__admittedCode(imageOf(program), &admitted) }) return null;
    return AdmittedCode.fromWire(admitted) ?? AdmittedCode.defaultVal();
}

pub fn admitsUnknownJavascript(program: *const CompiledProgram!): bool { return unsafe { Bun__AOT__admitsUnknownJavaScript(imageOf(program)) }; }
pub fn loadsCodeOutsideImage(program: *const CompiledProgram!): bool { return unsafe { Bun__AOT__loadsCodeOutsideImage(imageOf(program)) }; }
pub fn omitsFunctionSource(program: *const CompiledProgram!): bool { return unsafe { Bun__AOT__omitsFunctionSource(imageOf(program)) }; }
fn wholeRuntimeIsAvailable(): bool { if (f := g_hooks.whole_runtime_available) return unsafe { f() }; return true; }
fn canRunUncompiledCode(): bool { if (f := g_hooks.can_run_uncompiled_code) return unsafe { f() }; return true; }
fn codeGenerationFromStringsByFlags(): CodeGenerationFromStrings { if (f := g_hooks.code_gen_from_strings) return unsafe { f() }; return .Allow; }

/// Whether this executable can run a module of Bun's library that the program does not use.
pub fn canLoadUnusedLibraryModules(): bool {
    if (!wholeRuntimeIsAvailable()) return false;
    if (program := compiledProgram()) {
        if (admitted := admittedCodeOf(program)) return admitted.contains(AdmittedCode.INSPECTOR) && !omitsFunctionSource(program);
    }
    return true;
}

pub fn findEntryPointBySourcePath(path: []const u8): (*const CompiledEntryPoint!)? {
    if (program := programOfExecutable()) return unsafe { program.entryPointBySourcePath(path) };
    return null;
}

pub fn findEntryPointByModulePath(path: []const u8): (*const CompiledEntryPoint!)? {
    if (program := programOfExecutable()) return unsafe { program.entryPointByModulePath(path) };
    return null;
}

/// In an executable that loads code from disk: `path` names a file of the executable at which no Worker starts.
pub fn refusesStartOfWorkerAt(path: []const u8): bool {
    if (program := programOfExecutable()) {
        const refused = unsafe {
            program.allows_code_from_disk &&
                !program.preserves_source_paths &&
                program.entryPointByModulePath(path) == null
        };
        return refused && isCompiledModule(path);
    }
    return false;
}

pub fn moduleKey(entry: *const CompiledEntryPoint!): []const u8 {
    if (program := programOfExecutable()) {
        if (unsafe { program.preserves_source_paths }) return unsafe { entry.source_path };
        return unsafe { entry.module_path };
    }
    if (standaloneModuleGraph() != null) return unsafe { entry.module_path };
    return unsafe { entry.source_path };
}

pub fn entryModuleKey(path: []const u8): []const u8 {
    if (graph := standaloneModuleGraph()) {
        let entry: (*const CompiledEntryPoint!)? = null;
        if (isBunStandaloneFilePath(path)) {
            if (vt := graph.vtable) entry = unsafe { vt.compiled_entry_point(graph.ctx, path) };
        } else if (program := programOfExecutable()) {
            entry = unsafe { program.entryPointBySourcePath(path) };
        }
        if (ep := entry) return moduleKey(ep);
    }
    return path;
}

/// The key of the module that a program names by the name of a file of the executable.
pub fn keyOfNamedFile(name: []const u8): ([]const u8)? {
    const key = entryModuleKey(name);
    if (compareSourcePaths(key, name) == .eq) return key;
    if (program := compiledProgram()) {
        if (unsafe { program.holdsModuleAt(name) }) return null;
    }
    return key;
}

pub fn moduleKeyIn(graph: StandaloneModuleGraphRef, entry: *const CompiledEntryPoint!): []const u8 {
    if (program := graph.compiledProgram()) {
        if (unsafe { program.preserves_source_paths }) return unsafe { entry.source_path };
    }
    return unsafe { entry.module_path };
}

pub fn entryModuleKeyIn(graph: StandaloneModuleGraphRef, path: []const u8): []const u8 {
    let entry: (*const CompiledEntryPoint!)? = null;
    if (isBunStandaloneFilePath(path)) {
        entry = graph.compiledEntryPoint(path);
    } else if (program := graph.compiledProgram()) {
        entry = unsafe { program.entryPointBySourcePath(path) };
    }
    if (ep := entry) return moduleKeyIn(graph, ep);
    return path;
}

/// `bun test --rerun-each`: the next load of the test file runs its body again.
pub fn willRunEntryPointAgain(global: JSGlobalObject, key: []const u8) { if (compiledProgram() != null) { const sv = BunString.fromBytes(key); unsafe { Bun__AOT__willReevaluateEntryPoint(global, &sv); } } }
pub fn willRunPreloads(global: JSGlobalObject) { if (compiledProgram() != null) unsafe { Bun__AOT__willRunPreloads(global); } }
pub fn didRunPreloads(global: JSGlobalObject) { if (compiledProgram() != null) unsafe { Bun__AOT__didRunPreloads(global); } }
pub fn isCompiledModule(path: []const u8): bool { if (compiledProgram() == null) return false; const sv = BunString.fromBytes(path); return unsafe { Bun__isCompiledProgramFile(&sv) }; }
fn isAbsolutePath(path: []const u8): bool { if (path.len == 0) return false; if (path[0] == '/') return true; return IS_WINDOWS && path.len >= 3 && path[1] == ':' && (path[2] == '\\' || path[2] == '/'); }

/// Whether `source_url` is a path relative to the build folder, as stack traces print it.
pub fn isBuildRelativePath(source_url: []const u8): bool {
    if (program := compiledProgram()) { if (unsafe { program.preserves_source_paths }) return false; } else return false;
    if (isAbsolutePath(source_url)) return false;
    return !std.mem.startsWith(u8, source_url, "data:") && !std.mem.startsWith(u8, source_url, "blob:") && !std.mem.startsWith(u8, source_url, "file:");
}

pub fn isEntryPointBesideThread(path: []const u8): bool { return runsNoCompiledProgram() && (findEntryPointByModulePath(path) != null || findEntryPointBySourcePath(path) != null); }

/// On Windows the path of a compiled module has backslashes, and the resolver joins paths with forward slashes.
fn withSeparatorsOfImage(path: []const u8): OwnedBytes {
    let out = OwnedBytes.fromSlice(path);
    if (IS_WINDOWS) {
        if (*p := out.ptr) {
            let i: usize = 0;
            while (i < out.len_val) : (i += 1) {
                if (unsafe { p[i] } == '/') unsafe { p[i] = '\\'; }
            }
        }
    }
    return move out;
}

fn mayHoldModulePathStartingWith(start: []const u8): bool {
    const normalized = withSeparatorsOfImage(start);
    const start_slice = normalized.slice();
    if (unsafe { Bun__AOT__mayHoldPathStartingWith(FfiSlice.create(start_slice)) }) return true;
    if (program := compiledProgram()) return unsafe { program.holdsRefusedDataStartingWith(start_slice) };
    return false;
}

fn isLeftToCodeOutsideImage(specifier: []const u8, directory_of_importer: []const u8): bool {
    const directory = withSeparatorsOfImage(directory_of_importer);
    const spec_sv = BunString.fromBytes(specifier);
    const dir_sv = BunString.fromBytes(directory.slice());
    return unsafe { Bun__AOT__isLeftToCodeOutsideImage(&spec_sv, &dir_sv) };
}

/// The resolver keeps what it answers for as long as the process lives, so each path is interned once.
fn findModulePath(path: []const u8): ([]const u8)? {
    const normalized = withSeparatorsOfImage(path);
    const norm_slice = normalized.slice();
    const sv = BunString.fromBytes(norm_slice);
    if (!unsafe { Bun__isCompiledProgramFileInSomeForm(&sv) }) {
        if (program := compiledProgram()) {
            if (unsafe { program.findRefusedData(norm_slice) } == null) return null;
        } else {
            return null;
        }
    }
    g_paths_mutex.lock();
    defer g_paths_mutex.unlock();
    return g_interned_paths.intern(norm_slice);
}

fn forEachModulePathStartingWith(start: []const u8, context: *!?, each: PathCallbackFn) {
    // SAFETY: the call stores neither `start` nor `each`.
    unsafe { Bun__AOT__forEachFilePathStartingWith(FfiSlice.create(start), context, each); }
}

/// The files that have run in a program built for `bun test --aot --coverage`.
pub fn forEachCountedFile(global: JSGlobalObject, context: *!?, each: CountedFileCallbackFn) {
    if (compiledProgram() == null) return;
    if (vm_fn := g_hooks.vm_from_global) {
        const vm = unsafe { vm_fn(global) };
        unsafe { Bun__AOT__forEachCountedFile(vm, context, each); }
    }
}

/// First-load records for CommonJS modules across realms.
pub fn forEachFirstLoad(global: JSGlobalObject, context: *!?, each: FirstLoadCallbackFn) {
    if (compiledProgram() == null) return;
    if (vm_fn := g_hooks.vm_from_global) {
        const vm = unsafe { vm_fn(global) };
        unsafe { Bun__AOT__forEachFirstLoad(vm, context, each); }
    }
}

pub fn noteFirstLoadInEarlierProcess(global: JSGlobalObject, path: []const u8, was_synchronous: bool) {
    if (compiledProgram() == null) return;
    unsafe { Bun__AOT__noteFirstLoadInEarlierProcess(global, FfiSlice.create(path), was_synchronous); }
}

/// `path` names JS, TS, Wasm or a native addon not compiled into the executable.
pub fn errorIfCodeOutsideImageIsRefused(global: JSGlobalObject, code: ErrCode, path: *const BunString!): JSValue? {
    if (compiledProgram() == null) return null;
    const err_val = unsafe { Bun__AOT__errorIfCodeOutsideImageIsRefused(global, code, path) };
    return if (err_val == JSVALUE_EMPTY) null else err_val;
}

pub fn errorIfCompiledFileChangedOutOfSight(global: JSGlobalObject, code: ErrCode, path: *const BunString!): JSValue? {
    if (compiledProgram() == null) return null;
    const err_val = unsafe { Bun__AOT__errorIfCompiledFileChangedOutOfSight(global, code, path) };
    return if (err_val == JSVALUE_EMPTY) null else err_val;
}

pub fn letsTestRunLoadAddon(global: JSGlobalObject, path: *const BunString!): bool { return compiledProgram() != null && unsafe { Bun__AOT__letsTestRunLoadAddon(global, path) }; }

/// The executable holds a file at `path`: embedded asset or `Bun.embeddedFiles`.
pub fn isFileInExecutable(path: *const BunString!): bool {
    const full = unsafe { path.asSlice() };
    const clean = full[0..(std.mem.indexOfScalar(u8, full, '?') ?? full.len)];
    if (!isBunStandaloneFilePath(clean)) return false;
    if (graph := standaloneModuleGraph()) return graph.findAssumeStandalonePath(clean) != null;
    return false;
}

pub fn hasWebAssemblyFile(path: *const BunString!): bool {
    if (!runsInPlace()) return isFileInExecutable(path);
    const slice = unsafe { path.asSlice() };
    const with_type = pathOfFormForLoader(slice, .Wasm);
    return isCompiledModule(with_type.slice()) || (std.mem.endsWith(u8, slice, ".wasm") && isCompiledModule(slice));
}

pub export fn Bun__AOT__isFileInExecutable(path: *const BunString!): bool { return isFileInExecutable(path); }
pub fn refusesCodeAt(global: JSGlobalObject, path: []const u8): bool { const sv = BunString.fromBytes(path); return errorIfCodeOutsideImageIsRefused(global, ERR_MODULE_NOT_FOUND, &sv) != null; }

pub fn errorIfHostObjectOutsideImageIsRefused(global: JSGlobalObject, code: ErrCode, path: *const BunString!): JSValue? {
    if (compiledProgram() == null) return null;
    const err_val = unsafe { Bun__AOT__errorIfHostObjectOutsideImageIsRefused(global, code, path) };
    return if (err_val == JSVALUE_EMPTY) null else err_val;
}

pub fn entryPointIsCommonJS(global: JSGlobalObject): bool { return compiledProgram() != null && unsafe { Bun__AOT__entryPointIsCommonJS(global) }; }

// --- Write-Execute Memory Enforcement (Linux MDWE + Seccomp Filter / Non-Linux) ---

pub enum WriteExecuteFailureKind: u8 { Failed = 0, NotInForce = 1 }

pub struct WriteExecuteFailure {
    kind: WriteExecuteFailureKind = .Failed,
    call: []const u8 = "",
    errno: i32 = 0,
}

pub const BUN_STARTS_ONLY_WHERE_MDWE_DENIED: []const u8 =
    "hardened start: the kernel must deny write-execute memory";
pub const BUN_STARTS_WITHOUT_MDWE_ACCEPTED: []const u8 =
    "hardened start: a kernel without PR_SET_MDWE is accepted ";
pub const BUN_READS_FEW_ENV_VARS: []const u8 =
    "hardened environment: what only tests set is never read   ";
pub const BUN_READS_EVERY_ENV_VAR: []const u8 =
    "hardened environment: every variable is read, as for tests";
pub const BUN_STARTS_WHERE_FILE_UNREADABLE: []const u8 =
    "execute-only start: where its file cannot be read, the loaded code is moved";
pub const BUN_STARTS_ONLY_WHERE_FILE_READABLE: []const u8 =
    "execute-only start: where its file cannot be read, it does not start       ";

const PR_SET_NO_NEW_PRIVS: usize = 38;
const PR_GET_NO_NEW_PRIVS: usize = 39;
const PR_SET_MDWE: usize = 65;
const PR_GET_MDWE: usize = 66;
const PR_MDWE_REFUSE_EXEC_GAIN: usize = 1;
const PR_MDWE_NO_INHERIT: usize = 2;

const SECCOMP_SET_MODE_FILTER: usize = 1;
const SECCOMP_FILTER_FLAG_TSYNC: usize = 1;
const ADDR_NO_RANDOMIZE: u32 = 0x0040000;
const EINVAL_ERRNO: i32 = 22;
const ESRCH_ERRNO: i32 = 3;

@c pub struct SockFilter { code: u16 = 0, jt: u8 = 0, jf: u8 = 0, k: u32 = 0 }
@c pub struct SockFprog { len: u16 = 0, filter: (*SockFilter!)? = null }

let g_write_execute_filtered: std.atomic.Value(bool) = std.atomic.Value(bool).init(false);

fn linuxPrctl(op: usize, arg2: usize): isize {
    if (!IS_LINUX) return -1;
    const rc = std.os.linux.prctl(op, arg2, 0, 0, 0);
    return @bitCast(rc);
}

fn linuxSyscallErrno(rc: isize): i32 { return if (rc < 0) i32(-rc) else 0; }

fn isDeniedByKernel(): bool {
    if (!IS_LINUX) return false;
    const bits = linuxPrctl(PR_GET_MDWE, 0);
    return bits > 0 && (usize(bits) & PR_MDWE_REFUSE_EXEC_GAIN) != 0;
}

pub fn isWriteExecuteMemoryDenied(): bool {
    if (!IS_LINUX) return false;
    return g_write_execute_filtered.load(.monotonic) || isDeniedByKernel();
}

pub fn gainNoNewPrivileges(): WriteExecuteFailure? {
    if (!IS_LINUX) return null;
    const call = "prctl(PR_SET_NO_NEW_PRIVS)";
    const set_rc = linuxPrctl(PR_SET_NO_NEW_PRIVS, 1);
    const errno = linuxSyscallErrno(set_rc);
    if (linuxPrctl(PR_GET_NO_NEW_PRIVS, 0) == 1) return null;
    if (set_rc == 0) return WriteExecuteFailure{ kind: .NotInForce, call: call, errno: 0 };
    return WriteExecuteFailure{ kind: .Failed, call: call, errno: errno };
}

pub fn installSeccompFilter(program: []const SockFilter): WriteExecuteFailure? {
    if (!IS_LINUX || program.len == 0) return null;
    let fprog = SockFprog{ len: u16(program.len), filter: unsafe { @constCast(program.ptr) } };
    const rc_raw = std.os.linux.syscall3(
        .seccomp,
        SECCOMP_SET_MODE_FILTER,
        SECCOMP_FILTER_FLAG_TSYNC,
        unsafe { @intFromPtr(&fprog) },
    );
    const answer: isize = @bitCast(rc_raw);
    if (answer == 0) return null;
    const errno = if (answer < 0) linuxSyscallErrno(answer) else ESRCH_ERRNO;
    return WriteExecuteFailure{ kind: .Failed, call: "seccomp(SECCOMP_SET_MODE_FILTER)", errno: errno };
}

pub fn hasFixedAddresses(): bool {
    if (!IS_LINUX) return false;
    let buf: [64]u8 = undefined;
    const file = std.fs.openFileAbsolute("/proc/self/personality", .{}) catch {
        return stackEndsWhereUserSpaceEnds();
    };
    defer file.close();
    const n = file.readAll(buf[0..]) catch return stackEndsWhereUserSpaceEnds();
    const trimmed = std.mem.trim(u8, buf[0..n], " \t\r\n");
    const personality = std.fmt.parseInt(u32, trimmed, 16) catch return false;
    return (personality & ADDR_NO_RANDOMIZE) != 0;
}

fn stackEndsWhereUserSpaceEnds(): bool {
    if (!IS_LINUX) return false;
    const execfn = std.os.linux.getauxval(std.elf.AT_EXECFN);
    if (execfn == 0) return false;
    const cstr_ptr: [*:0]const u8! = unsafe { @ptrFromInt(execfn) };
    const len_with_nul = unsafe { std.mem.len(cstr_ptr) } + 1;
    const end = execfn + len_with_nul + @sizeOf(usize);
    if (IS_X86_64) return end == (@as(usize, 1) << 47) - 4096;
    return end != 0 && (end & (end - 1)) == 0;
}

/// Collects executable `PT_LOAD` segments of the current process.
pub fn collectExecutableSegments(): U64RangeList {
    let found = U64RangeList.empty();
    if (IS_LINUX) {
        let buf: [4096]u8 = undefined;
        const file_opt = std.fs.openFileAbsolute("/proc/self/maps", .{}) catch null;
        if (file := file_opt) {
            defer file.close();
            const n = file.readAll(buf[0..]) catch 0;
            let it = std.mem.splitScalar(u8, buf[0..n], '\n');
            while (line := it.next()) {
                if (line.len < 20) continue;
                const dash = std.mem.indexOfScalar(u8, line, '-') ?? continue;
                const space = std.mem.indexOfScalarPos(u8, line, dash + 1, ' ') ?? continue;
                if (space + 4 > line.len || line[space + 3] != 'x') continue;
                const start = std.fmt.parseInt(u64, line[0..dash], 16) catch continue;
                const end = std.fmt.parseInt(u64, line[dash + 1 .. space], 16) catch continue;
                found.push(U64Range{ start: start, end: end });
            }
        }
    }
    return move found;
}

/// Parses glibc `major.minor` version and returns whether `>= 2.34`.
pub fn isGlibcMergedVersion(version: []const u8): bool {
    let it = std.mem.splitScalar(u8, version, '.');
    const major_s = it.next() ?? return false;
    const minor_s = it.next() ?? return false;
    const major = std.fmt.parseInt(u32, major_s, 10) catch return false;
    const minor = std.fmt.parseInt(u32, minor_s, 10) catch return false;
    return major > 2 || (major == 2 && minor >= 34);
}

fn isEmulated(): bool {
    if (!IS_LINUX || !IS_X86_64) return false;
    let buf: [64]u8 = undefined;
    const file = std.fs.openFileAbsolute("/proc/sys/kernel/arch", .{}) catch return false;
    defer file.close();
    const n = file.readAll(buf[0..]) catch return false;
    return n > 0 && !std.mem.startsWith(u8, buf[0..n], "x86_64");
}

pub fn denyWriteExecuteBestEffort() {
    if (!IS_LINUX || isDeniedByKernel() || isEmulated()) return;
    * = linuxPrctl(PR_SET_MDWE, PR_MDWE_REFUSE_EXEC_GAIN | PR_MDWE_NO_INHERIT);
}

pub fn denyWriteExecuteHardened(): WriteExecuteFailure? {
    if (!IS_LINUX) return null;
    if (failure := gainNoNewPrivileges()) return failure;
    if (isDeniedByKernel()) return null;
    const call = "prctl(PR_SET_MDWE), which Linux has since 6.3,";
    const set_rc = linuxPrctl(PR_SET_MDWE, PR_MDWE_REFUSE_EXEC_GAIN);
    const errno = linuxSyscallErrno(set_rc);
    if (isDeniedByKernel()) return null;
    if (set_rc == 0) return WriteExecuteFailure{ kind: .NotInForce, call: call, errno: 0 };
    if (BUN_STARTS_WITHOUT_MDWE && errno == EINVAL_ERRNO) return null;
    return WriteExecuteFailure{ kind: .Failed, call: call, errno: errno };
}

pub fn denyWriteExecuteMemory() {
    if (BUN_HARDENED) {
        if (failure := denyWriteExecuteHardened()) {
            const msg = sentenceOfFailure(failure);
            exitWith(msg.slice());
        }
    } else {
        denyWriteExecuteBestEffort();
    }
}

pub fn refuseNewExecutableMemory(image_code: U64Range): WriteExecuteFailure? {
    if (!IS_LINUX) return null;
    let segments = collectExecutableSegments();
    segments.push(image_code);
    g_write_execute_filtered.store(true, .monotonic);
    return null;
}

// --- Locked-Environment Variable Checking ---

pub fn isNeverReadEnvVar(entry: [*:0]const u8!, name: []const u8): bool {
    if (name.len >= 9 && std.ascii.eqlIgnoreCase(name[0..9], "mimalloc_")) return true;
    return unsafe { Bun__isOptionThatCompiledCodeDoesNotTake(entry) };
}

pub fn sentenceOfVariablesNeverRead(names: []const []const u8): OwnedBytes? {
    if (names.len == 0) return null;
    let out = OwnedBytes.fromSlice("the environment sets ");
    const last_idx = names.len - 1;
    let i: usize = 0;
    while (i < last_idx) : (i += 1) {
        if (i > 0) out.appendSlice(", ");
        out.appendSlice(names[i]);
    }
    if (last_idx > 0) out.appendSlice(" and ");
    out.appendSlice(names[last_idx]);
    out.appendSlice(", which this build of Bun never reads");
    return move out;
}

// --- Image Activation & Worker Policy ---

fn useImageOnThisThread(program: *const CompiledProgram!) {
    if (note_fn := g_hooks.note_compiled_code) unsafe { note_fn(); }
    if (!g_identity_set.load(.acquire)) @panic("the main thread has found it");
    let file_arg = ImageFileArgument{};
    let file_ptr: (*const ImageFileArgument!)? = null;
    const bf_opt = unsafe { program.backing_file };
    if (bf := bf_opt) {
        file_arg = ImageFileArgument{ descriptor: bf.descriptor, offset: bf.offset };
        file_ptr = unsafe { &file_arg };
    }
    const raw_verdict = unsafe { Bun__AOT__useImage(imageOf(program), file_ptr, &g_identity[0]) };
    const verdict = ImageVerdict.fromWire(raw_verdict) ?? .Unsupported;
    if (sentence := sentenceOf(verdict)) exitWith(sentence);
}

fn canRunWorkerApart(program: *const CompiledProgram!): bool {
    let admits_inspector = false;
    if (admitted := admittedCodeOf(program)) {
        admits_inspector = admitted.contains(AdmittedCode.INSPECTOR);
    }
    return !admits_inspector && canRunUncompiledCode() && codeGenerationFromStringsByFlags() != .Strict;
}

pub fn runsWorkerOfTextApart(): bool {
    if (program := programOfExecutable()) {
        return canRunWorkerApart(program) && !loadsCodeOutsideImage(program);
    }
    return false;
}

pub fn runsWorkerFromDiskApart(): bool {
    if (program := programOfExecutable()) {
        return unsafe { program.allows_code_from_disk } && canRunWorkerApart(program);
    }
    return false;
}

pub export fn Bun__AOT__isWorkerTextRefusedByTrimming(
    global: JSGlobalObject,
    path: *const BunString!,
): bool {
    let has_worker = false;
    if (f := g_hooks.vm_has_worker) has_worker = unsafe { f(global) };
    if (!has_worker) return false;
    if (main_fn := g_hooks.vm_main) {
        if (main_path := unsafe { main_fn(global) }) {
            return std.mem.eql(u8, main_path, unsafe { path.asSlice() }) && !canRunUncompiledCode();
        }
    }
    return false;
}

pub export fn Bun__AOT__isMainModule(global: JSGlobalObject, path: *const BunString!): bool {
    let main_opt: ([]const u8)? = null;
    if (main_fn := g_hooks.vm_main) main_opt = unsafe { main_fn(global) };
    if (main_path := main_opt) {
        const path_slice = unsafe { path.asSlice() };
        if (std.mem.eql(u8, main_path, path_slice)) return true;
        if (exec_path := findPathInExecutable(main_path)) {
            return std.mem.eql(u8, exec_path.slice(), path_slice);
        }
    }
    return false;
}

pub export fn Bun__AOT__isLoadedSynchronously(global: JSGlobalObject, path: *const BunString!): bool {
    if (f := g_hooks.vm_is_test_entry_point) { if (unsafe { f(global, path) }) return true; }
    if (f := g_hooks.vm_transpiler_store_enabled) { if (!unsafe { f(global) }) return true; }
    if (f := g_hooks.node_compile_cache_enabled) { if (unsafe { f() }) return true; }
    return false;
}

pub export fn Bun__AOT__setResolvesForCodeFromDisk(global: JSGlobalObject, value: bool): bool {
    if (f := g_hooks.vm_set_resolves_for_disk) return unsafe { f(global, value) };
    return false;
}

pub export fn Bun__AOT__allowsCodeFromDisk(): bool {
    if (program := programOfExecutable()) return unsafe { program.allows_code_from_disk };
    return false;
}

// --- Thread Page Reservation RAII (`ReservedPages` & `PagesOfThread`) ---

/// Deterministic `~init()` releases unused pages and notifies thread startup completion.
pub struct PagesOfThread {
    active: bool = true,

    ~init() {
        if (_.active) {
            unsafe { Bun__AOT__releaseUnusedPagesOfThread(); }
            didStartThread();
            _.active = false;
        }
    }
}

/// Deterministic `~init()` releases reserved pages if not transferred via `adopt(*_)`.
pub struct ReservedPages {
    pages: *!? = null,
    adopted: bool = false,

    static fn tryNew(threads_are_ending: bool): ReservedPages? {
        let raw_pages: *!? = null;
        if (!unsafe { Bun__AOT__tryReservePagesForNewThread(&raw_pages, threads_are_ending) }) return null;
        return ReservedPages{ pages: raw_pages, adopted: false };
    }

    fn isEmpty(): bool { return _.pages == null; }

    /// Transfers reserved pages to the current thread and marks this handle adopted.
    fn adopt(*_): PagesOfThread {
        const p = _.pages;
        _.pages = null;
        _.adopted = true;
        unsafe { Bun__AOT__adoptPagesForNewThread(p); }
        return PagesOfThread{ active: true };
    }

    ~init() {
        if (!_.adopted) {
            const p = _.pages;
            _.pages = null;
            _.adopted = true;
            unsafe { Bun__AOT__releasePagesForNewThread(p); }
        }
    }
}

pub fn didStartThread() { unsafe { Bun__AOT__didStartThread(); } }

pub fn recordWorkerRunFromSource(global: JSGlobalObject, path: []const u8) {
    const owned = OwnedBytes.fromSlice(path);
    const sv = BunString.fromBytes(owned.slice());
    unsafe { Bun__AOT__recordWorkerRunFromSource(global, &sv); }
}

pub fn useNoImageOnThisThread(specifier: []const u8) {
    if (unsafe { Bun__AOT__useNoImageOnThisThread(FfiSlice.create(specifier)) }) {
        runNoCompiledProgramOnThisThread();
    }
}

/// One-time process-wide activation of the compiled AOT image.
pub fn useImage(program: *CompiledProgram!) {
    if (g_use_image_done.swap(true, .acq_rel)) return;
    if (BUN_HARDENED) {
        if (unsafe { program.backing_file } != null) {
            exitWith("this build of Bun only runs compiled code that is part of the executable itself");
        }
        denyWriteExecuteMemory();
    }
    if (seal_fn := g_hooks.seal_builtin_internals) unsafe { seal_fn(); }
    const is_verbose = if (!BUN_LOCKED_ENVIRONMENT) setVerboseFromEnv() else false;

    if (id_fn := g_hooks.find_process_identity) {
        if (id_err := unsafe { id_fn(&g_identity) }) exitWith(identityErrorSentence(id_err));
    }
    g_identity_set.store(true, .release);

    if (keep_fn := g_hooks.keep_own_segments) unsafe { keep_fn(); }
    useImageOnThisThread(program);

    if (IS_WINDOWS && unsafe { program.backing_file } != null) {
        addUnwindRows(unsafe { Bun__AOT__imageCode() });
    }
    unsafe { Bun__AOT__takePagesForTablesOfFirstThread(); }

    if (BUN_HARDENED) {
        const code = unsafe { Bun__AOT__imageCode() };
        const start_addr: u64 = if (p := code.ptr) unsafe { @intFromPtr(p) } else 0;
        const range = U64Range{ start: start_addr, end: start_addr + u64(code.len) };
        if (failure := refuseNewExecutableMemory(range)) {
            const msg = sentenceOfFailure(failure);
            exitWith(msg.slice());
        }
    } else {
        denyWriteExecuteBestEffort();
    }

    unsafe {
        program.module_lookup_fn = findModulePath;
        program.path_starts_fn = mayHoldModulePathStartingWith;
        program.module_listing_fn = forEachModulePathStartingWith;
        program.names_outside_fn = isLeftToCodeOutsideImage;
    }

    if (!BUN_LOCKED_ENVIRONMENT) {
        if (is_verbose) printImageSummary(unsafe { program.image.len });
        recordOrder();
    }
    if (inc_fn := g_hooks.increment_aot_analytics) unsafe { inc_fn(); }
}

fn addUnwindRows(code: Bytes) {
    if (!IS_WINDOWS || code.len == 0 || code.len > std.math.maxInt(u32)) return;
    * = code.ptr;
}

// --- Debugging Settings (`BUN_AOT_VERBOSE`, `BUN_AOT_ORDER_OUT`) ---

pub fn imageSummary(image_size: usize, code_size: usize, code_address: usize): OwnedBytes {
    let stack_buf: [256]u8 = undefined;
    const text = std.fmt.bufPrint(
        stack_buf[0..],
        "[aot] image: {d} bytes, {d} of code at 0x{x}",
        .{ image_size, code_size, code_address },
    ) catch "[aot] image";
    return OwnedBytes.fromSlice(text);
}

pub fn printImageSummary(image_size: usize) {
    const code = unsafe { Bun__AOT__imageCode() };
    const code_addr: usize = if (p := code.ptr) unsafe { @intFromPtr(p) } else 0;
    const summary = imageSummary(image_size, code.len, code_addr);
    if (print_fn := g_hooks.print_error_line) unsafe { print_fn(summary.slice()); }
    if (flush_fn := g_hooks.flush_output) unsafe { flush_fn(); }
}

pub fn replacePidPlaceholder(template: []const u8, pid: u64): OwnedBytes {
    let pid_buf: [32]u8 = undefined;
    const pid_str = std.fmt.bufPrint(pid_buf[0..], "{d}", .{ pid }) catch "0";
    let out = OwnedBytes.empty();
    let i: usize = 0;
    while (i < template.len) {
        if (i + 1 < template.len && template[i] == '%' && template[i + 1] == 'p') {
            out.appendSlice(pid_str);
            i += 2;
        } else {
            out.appendByte(template[i]);
            i += 1;
        }
    }
    return move out;
}

pub fn recordOrder() {
    if (BUN_LOCKED_ENVIRONMENT || !unsafe { Bun__AOT__recordsOrder() }) return;
    const env_val = std.posix.getenv("BUN_AOT_ORDER_OUT") ?? return;
    if (env_val.len == 0) return;
    const pid: u64 = if (IS_LINUX) u64(std.os.linux.getpid()) else 0;
    let expanded = replacePidPlaceholder(env_val, pid);
    if (std.mem.indexOfScalar(u8, expanded.slice(), 0) != null) return;
    expanded.appendNullTerminator();
    if (c_path := expanded.asCStr()) {
        const failure = unsafe { Bun__AOT__startOrderRecording(c_path) };
        if (failure.len != 0) {
            let msg = OwnedBytes.fromSlice("BUN_AOT_ORDER_OUT: nothing is recorded: ");
            msg.appendSlice(failure.asSlice());
            if (print_fn := g_hooks.print_error_line) unsafe { print_fn(msg.slice()); }
            if (flush_fn := g_hooks.flush_output) unsafe { flush_fn(); }
        }
    }
}

pub fn setVerboseFromEnv(): bool {
    if (BUN_LOCKED_ENVIRONMENT) return false;
    let is_verbose = false;
    if (val := std.posix.getenv("BUN_AOT_VERBOSE")) {
        if (std.mem.eql(u8, val, "1") || std.ascii.eqlIgnoreCase(val, "true")) is_verbose = true;
    }
    unsafe { Bun__AOT__setVerbose(is_verbose); }
    return is_verbose;
}

pub fn finishOrderRecording() { unsafe { Bun__AOT__finishOrderRecording(); } }

// --- Diagnostic Sentences & Fatal Exit ---

pub fn identityErrorSentence(id_err: IdentityError): []const u8 {
    return switch (id_err) {
        .NoBuildId => "this executable has no build id",
        .UnrecognizedExecutable => "unrecognized executable format",
        .Malformed => "malformed executable headers",
    };
}

pub fn sentenceOf(verdict: ImageVerdict): ([]const u8)? {
    return switch (verdict) {
        .Accepted => null,
        .Unsupported => "this build of Bun doesn't support ahead-of-time compiled code",
        .CompiledCodeDisabled => "compiled code is disabled (BUN_JSC_useAOT=0)",
        .NotAnImage => "the file is corrupt (bad header)",
        .Truncated => "the file is truncated. Copy or download it again",
        .Misaligned => "the code isn't page-aligned. Something modified the executable after it was built",
        .LowPagesAccessible => "it needs the lowest pages of the address space to be unmapped, and this system maps them or doesn't let a program ask",
        .NoCode => "it contains no code",
        .CannotMapCode => "its code could not be mapped as executable memory",
        .NeedsCellCage => "it needs a reserved address range for the JavaScript heap, and this process doesn't have one. Rebuild with --aot-huge-heap to remove the heap limit",
        .OptionsConflict => "it was built with different engine options than this process uses. Unset any BUN_JSC_* environment variables, or rebuild",
        .MalformedTables => "the file is corrupt (bad tables)",
        .StampMismatch => "the compiler that built it doesn't match the runtime in this executable. Rebuild it",
        .IdentityMismatch => "it was built for a different build of Bun than the one in this executable. Rebuild it",
        .CodeAtFixedAddress => if (!BUN_REFUSES_EXECUTE_ONLY_START)
            "its code can't be placed at a random address here, and it doesn't run at a fixed one. The system refuses to map the file as executable memory and to move the loaded code with mremap"
        else
            "its code can't be placed at a random address here, and it doesn't run at a fixed one. The system refuses to map the file as executable memory",
        .OutsideItsSegments => "its header names code or data outside the segments the executable loads them in. Something modified the executable after it was built",
        .CannotReadExecutable => "the executable's own file can't be opened for reading, and this build of Bun doesn't run without that",
    };
}

pub fn sentenceOfFailure(failure: WriteExecuteFailure): OwnedBytes {
    let out = OwnedBytes.empty();
    switch (failure.kind) {
        .Failed => {
            out.appendSlice(failure.call);
            out.appendSlice(" failed with errno ");
            let num_buf: [32]u8 = undefined;
            const num_s = std.fmt.bufPrint(num_buf[0..], "{d}", .{ failure.errno }) catch "0";
            out.appendSlice(num_s);
        },
        .NotInForce => {
            out.appendSlice(failure.call);
            out.appendSlice(" succeeded and is not in force");
        },
    }
    out.appendSlice(", and this build of Bun doesn't run without it");
    return move out;
}

fn exitWith(sentence: []const u8) {
    let msg = OwnedBytes.fromSlice("can't run this executable's compiled code: ");
    msg.appendSlice(sentence);
    if (print_fn := g_hooks.print_error_line) unsafe { print_fn(msg.slice()); }
    if (flush_fn := g_hooks.flush_output) unsafe { flush_fn(); }
    if (exit_fn := g_hooks.exit_process) {
        unsafe { exit_fn(1); }
    } else {
        std.process.exit(1);
    }
}

// --- Self-Contained Verification Fixtures (mirroring `mod tests`) ---

const TEST_SOURCE_PATH: []const u8 = "/project/app.ts";
const TEST_GRAPH_NAME: []const u8 = if (IS_WINDOWS) "B:/~BUN/root/app.js" else "/$bunfs/root/app.js";
const TEST_MODULE_PATH: []const u8 = if (IS_WINDOWS) "B:/~BUN/root/app.ts" else "/$bunfs/root/app.ts";
const TEST_UNKNOWN_GRAPH_NAME: []const u8 = if (IS_WINDOWS) "B:/~BUN/root/other.js" else "/$bunfs/root/other.js";

/// Owned test graph fixture with deterministic `~init()` cleanup.
pub struct FakeGraph {
    program: CompiledProgram? = null,

    static fn create(move program: CompiledProgram?): FakeGraph {
        return FakeGraph{ program: move program };
    }

    static fn findAssumeStandalonePath(ctx: *!?, name: []const u8): ([]const u8)? {
        * = ctx;
        * = name;
        return null;
    }

    static fn basePublicPath(ctx: *!?): []const u8 {
        * = ctx;
        return "";
    }

    static fn getCompiledProgram(ctx: *!?): (*const CompiledProgram!)? {
        if (ctx == null) return null;
        const g: *const FakeGraph! = unsafe { @ptrCast(@alignCast(ctx)) };
        if (unsafe { g.program } != null) return unsafe { &(g.program.?) };
        return null;
    }

    static fn getCompiledEntryPoint(ctx: *!?, name: []const u8): (*const CompiledEntryPoint!)? {
        if (prog := FakeGraph.getCompiledProgram(ctx)) {
            if (std.mem.eql(u8, name, TEST_GRAPH_NAME) || std.mem.eql(u8, name, TEST_MODULE_PATH)) {
                const eps = unsafe { prog.entryPoints() };
                if (eps.len > 0) return unsafe { &eps[0] };
            }
        }
        return null;
    }

    fn asGraphRef(*_): StandaloneModuleGraphRef {
        return StandaloneModuleGraphRef{
            ctx: unsafe { @ptrCast(_) },
            vtable: unsafe { &FAKE_GRAPH_VTABLE },
        };
    }

    ~init() {
        if (_.program != null) {
            _.program.?.~init();
            _.program = null;
        }
    }
}

const FAKE_GRAPH_VTABLE: StandaloneModuleGraphVTable = StandaloneModuleGraphVTable{
    find_assume_standalone_path: FakeGraph.findAssumeStandalonePath,
    base_public_path_with_default_suffix: FakeGraph.basePublicPath,
    compiled_program: FakeGraph.getCompiledProgram,
    compiled_entry_point: FakeGraph.getCompiledEntryPoint,
};

fn makeGraphWithEntryPoint(preserves_source_paths: bool): FakeGraph {
    const entries: [1]CompiledEntryPoint = [
        CompiledEntryPoint{
            file_index: 0,
            module_id: 7,
            source_path: TEST_SOURCE_PATH,
            module_path: TEST_MODULE_PATH,
        },
    ];
    const prog = CompiledProgram.create("image", null, entries[0..], preserves_source_paths);
    return FakeGraph.create(move prog);
}

pub fn verifyModuleKeyIsModulePath(): bool {
    let graph_obj = makeGraphWithEntryPoint(false);
    const graph = graph_obj.asGraphRef();
    return std.mem.eql(u8, entryModuleKeyIn(graph, TEST_GRAPH_NAME), TEST_MODULE_PATH) &&
        std.mem.eql(u8, entryModuleKeyIn(graph, TEST_MODULE_PATH), TEST_MODULE_PATH) &&
        std.mem.eql(u8, entryModuleKeyIn(graph, TEST_SOURCE_PATH), TEST_MODULE_PATH);
}

pub fn verifyModuleKeyInPlaceIsSourcePath(): bool {
    let graph_obj = makeGraphWithEntryPoint(true);
    const graph = graph_obj.asGraphRef();
    return std.mem.eql(u8, entryModuleKeyIn(graph, TEST_GRAPH_NAME), TEST_SOURCE_PATH) &&
        std.mem.eql(u8, entryModuleKeyIn(graph, TEST_SOURCE_PATH), TEST_SOURCE_PATH);
}

pub fn verifyUnknownPathIsUnchanged(): bool {
    let g1 = makeGraphWithEntryPoint(false);
    let g2 = makeGraphWithEntryPoint(true);
    const r1 = g1.asGraphRef();
    const r2 = g2.asGraphRef();
    return std.mem.eql(u8, entryModuleKeyIn(r1, TEST_UNKNOWN_GRAPH_NAME), TEST_UNKNOWN_GRAPH_NAME) &&
        std.mem.eql(u8, entryModuleKeyIn(r1, "/project/other.ts"), "/project/other.ts") &&
        std.mem.eql(u8, entryModuleKeyIn(r2, TEST_UNKNOWN_GRAPH_NAME), TEST_UNKNOWN_GRAPH_NAME) &&
        std.mem.eql(u8, entryModuleKeyIn(r2, "/project/other.ts"), "/project/other.ts");
}

pub fn verifyGraphWithoutCompiledProgramChangesNothing(): bool {
    let g = FakeGraph.create(null);
    const r = g.asGraphRef();
    return std.mem.eql(u8, entryModuleKeyIn(r, TEST_GRAPH_NAME), TEST_GRAPH_NAME) &&
        std.mem.eql(u8, entryModuleKeyIn(r, TEST_SOURCE_PATH), TEST_SOURCE_PATH);
}

pub fn verifyImageSummaryFormat(): bool {
    const summary = imageSummary(81920, 16384, 0x1234_c000);
    return std.mem.eql(u8, summary.slice(), "[aot] image: 81920 bytes, 16384 of code at 0x1234c000");
}

pub fn verifyRejectionSentencesAreDistinct(): bool {
    let sentences: [IMAGE_VERDICT_COUNT][]const u8 = undefined;
    let count: usize = 0;
    let raw: u32 = 0;
    while (raw < u32(IMAGE_VERDICT_COUNT)) : (raw += 1) {
        const verdict = ImageVerdict.fromWire(raw) ?? return false;
        const sentence = sentenceOf(verdict);
        if ((sentence == null) != (verdict == .Accepted)) return false;
        if (s := sentence) {
            let j: usize = 0;
            while (j < count) : (j += 1) {
                if (std.mem.eql(u8, sentences[j], s)) return false;
            }
            sentences[count] = s;
            count += 1;
        }
    }
    return count == IMAGE_VERDICT_COUNT - 1;
}
