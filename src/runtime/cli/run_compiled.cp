// Source: bun-v1.5.0 src/runtime/cli/run_compiled.rs | Eco: bun-only

//! AOT compiled-program execution, handover, file-descriptor transport,
//! check-result serialization/deserialization, program-file loading,
//! refused-change tracking, environment handoff, and crash-report decoding.

import builtin from "builtin";
import bun from "bun";

// ── Opaque Handle Types & ABI Structs ──

pub type ContextHandle = *!?;
pub type ContextDataHandle = *!?;
pub type LogHandle = *!?;
pub type CompileFailureHandle = *!?;
pub type CompileOutcomeHandle = *!?;
pub type GraphHandle = *!?;
pub type FileMapHandle = *!?;
pub type DotEnvLoaderHandle = *!?;
pub type DotEnvMapHandle = *!?;
pub type VirtualMachineHandle = *!?;
pub type JSGlobalObjectHandle = *!?;
pub type BunStringHandle = *!?;
pub type SysErrorHandle = *!?;
pub type WatcherHandle = *!?;
pub type WriterHandle = *!?;
pub type TmpfileHandle = *!?;
pub type MmapHandle = *!?;
pub type FdNative = i32;

@c pub struct RawSlice { ptr: ([*]const u8!)?, len: usize, }
@c pub struct RawMutSlice { ptr: ([*]u8!)?, len: usize, }
@c pub struct RawBytesPair { first: RawSlice, second: RawSlice, }
@c pub struct RawBuiltinName { holder: u32, name: RawSlice, }
@c pub struct RawTimeval { tv_sec: i64, tv_usec: i64, }
@c pub struct RawTimespec { tv_sec: i64, tv_nsec: i64, }
@c pub struct RawRusage {
    ru_utime: RawTimeval,
    ru_stime: RawTimeval,
    ru_maxrss: i64,
    ru_minflt: i64,
    ru_majflt: i64,
    ru_nvcsw: i64,
    ru_nivcsw: i64,
}
@c pub struct RawTrailer {
    identity_of_bun: [32]u8,
    build_id: [32]u8,
    name_ptr: ([*]const u8!)?,
    name_len: usize,
    start_kind: u8,
    has_start: bool,
}
@c pub struct RawDecodedReport {
    kind: u8,
    frames_ptr: ([*]u8!)?,
    frames_len: usize,
    of_report: [16]u8,
    of_report_len: usize,
    has_of_report: bool,
    of_executable: [16]u8,
    of_executable_len: usize,
}
@c pub struct RawWriteResult { ok: bool, count: usize, err_handle: SysErrorHandle, }
@c pub struct RawFdResult { ok: bool, fd: FdNative, err_handle: SysErrorHandle, }
@c pub struct RawCompileResult {
    /// 0 = Ok(outcome), 1 = Ok(Err(failure)), 2 = Err(sys/compile error)
    tag: u8,
    outcome: CompileOutcomeHandle,
    failure: CompileFailureHandle,
    err_name_ptr: ([*]const u8!)?,
    err_name_len: usize,
}
@c pub struct RawShareTask { dst_ptr: ([*]u8!)?, src_ptr: ([*]const u8!)?, len: usize, }

// ── Constants ──

pub const MAX_LISTED_REFUSED_CHANGES: usize = 100;
pub const NO_DESCRIPTOR: string = "-";
pub const PROGRAM_FILE_FLAG: string = "--aot-program-file";
pub const AOT_GRAPH_FD_PREFIX: string = "--aot-graph-fd=";
pub const AOT_CHECKED_PREFIX: string = "--aot-checked=";
pub const AOT_PROGRAM_ARGV0_PREFIX: string = "--aot-program-argv0=";
pub const MISSING_EXPORT: string = "Missing ";
pub const REFUSED_LOAD: string = "Cannot load ";
pub const LOADED_ADDON: string = "Loaded ";
pub const UNREACHED_FILE: string = "Cannot reach ";
pub const RAN_FROM_SOURCE: string = "Ran from source ";
pub const KEPT_RUN: string = "Kept the run of ";
pub const RAN_MORE_OFTEN: string = "Ran more often ";
pub const MIN_MMAP_COPY_BYTES: usize = 16 << 20;
pub const MIN_BYTES_OF_THREAD: usize = 4 << 20;
pub const NS_PER_MS: i128 = 1_000_000;
pub const U32_MAX_VAL: u32 = 4294967295;
pub const PROT_READ: i32 = 1;
pub const PROT_WRITE: i32 = 2;
pub const PROT_EXEC: i32 = 4;
pub const MAP_SHARED: i32 = 1;
pub const MAP_PRIVATE: i32 = 2;
pub const O_RDONLY: u32 = 0;
pub const O_RDWR: u32 = 2;
pub const O_CREAT: u32 = 64;
pub const O_EXCL: u32 = 128;
pub const O_NONBLOCK: u32 = 2048;
pub const O_CLOEXEC: u32 = 524288;
pub const RUSAGE_SELF: i32 = 0;
pub const RUSAGE_CHILDREN: i32 = -1;
pub const CLOCK_THREAD_CPUTIME_ID: i32 = 3;
pub const COMPILE_PRODUCT_REPORTS_ONLY: u8 = 0;
pub const COMPILE_PRODUCT_UNNAMED_FILE: u8 = 1;
pub const COMPILE_PRODUCT_GRAPH_BYTES: u8 = 2;
pub const PROGRAM_START_DIRECT: u8 = 0;
pub const PROGRAM_START_BY_LAUNCHER: u8 = 1;
pub const DECODED_REPORT_FRAMES: u8 = 0;
pub const DECODED_REPORT_NO_COMPILED_FRAMES: u8 = 1;
pub const DECODED_REPORT_OTHER_BUILD: u8 = 2;

// ── C-FFI Bindings ──

pub @c {
    fn Bun__AOT__listRefusedChanges();
    fn Bun__AOT__openNameWithoutImage(holder: u32, name: ([*]const u8!)?, length: usize);
    fn Bun__AOT__peakResidentMegabytesOfProcess(): usize;
    fn Bun__RunCompiled__alloc(size: usize): ([*]u8!)?;
    fn Bun__RunCompiled__realloc(ptr: ([*]u8!)?, old_cap: usize, new_cap: usize): ([*]u8!)?;
    fn Bun__RunCompiled__free(ptr: ([*]u8!)?, cap: usize);
    fn Bun__RunCompiled__allocSliceArray(count: usize): ([*]RawSlice!)?;
    fn Bun__RunCompiled__freeSliceArray(ptr: ([*]RawSlice!)?, count: usize);
    fn Bun__RunCompiled__allocShareArray(count: usize): ([*]RawShareTask!)?;
    fn Bun__RunCompiled__freeShareArray(ptr: ([*]RawShareTask!)?, count: usize);
    fn Bun__RunCompiled__exit(code: u32): noreturn;
    fn Bun__RunCompiled__outputFlush();
    fn Bun__RunCompiled__outputEnableAnsiStdout(): bool;
    fn Bun__RunCompiled__outputEnableAnsiStderr(): bool;
    fn Bun__RunCompiled__outputWriteStdout(ptr: ([*]const u8!)?, len: usize);
    fn Bun__RunCompiled__outputErrGeneric(fmt_ptr: ([*]const u8!)?, fmt_len: usize, arg_ptr: ([*]const u8!)?, arg_len: usize);
    fn Bun__RunCompiled__outputErrWithName(err_ptr: ([*]const u8!)?, err_len: usize, msg_ptr: ([*]const u8!)?, msg_len: usize, path_ptr: ([*]const u8!)?, path_len: usize);
    fn Bun__RunCompiled__outputNote(ptr: ([*]const u8!)?, len: usize);
    fn Bun__RunCompiled__printErrorLn(ptr: ([*]const u8!)?, len: usize);
    fn Bun__RunCompiled__writePretty(writer: WriterHandle, enable_ansi: bool, what_ptr: ([*]const u8!)?, what_len: usize, refusal_ptr: ([*]const u8!)?, refusal_len: usize, way_out_ptr: ([*]const u8!)?, way_out_len: usize);
    fn Bun__RunCompiled__envGetDebugAotWords(): RawSlice;
    fn Bun__RunCompiled__envLogAotPhaseTimes(): bool;
    fn Bun__RunCompiled__envNodeChannelFdPresent(): bool;
    fn Bun__RunCompiled__envAotProgramFileMode(): RawSlice;
    fn Bun__RunCompiled__envAotWritesProgramAlone(): bool;
    fn Bun__RunCompiled__envHasInternalTestingFlag(): bool;
    fn Bun__RunCompiled__envBunBeBun(): bool;
    fn Bun__RunCompiled__envGetPath(): RawSlice;
    fn Bun__RunCompiled__nanoTimestamp(): i128;
    fn Bun__RunCompiled__startTime(): i128;
    fn Bun__RunCompiled__getrusage(who: i32, out: *RawRusage!): i32;
    fn Bun__RunCompiled__clockGettime(clk_id: i32, out: *RawTimespec!): i32;
    fn Bun__RunCompiled__getThreadCount(): usize;
    fn Bun__RunCompiled__fastRandom(): u64;
    fn Bun__RunCompiled__isHardenedBuild(): bool;
    fn Bun__RunCompiled__isTrimmedBuild(): bool;
    fn Bun__RunCompiled__isLockedEnvironment(): bool;
    fn Bun__RunCompiled__nameOfThisBun(): RawSlice;
    fn Bun__RunCompiled__ctxIsAotInPlace(ctx: ContextDataHandle): bool;
    fn Bun__RunCompiled__ctxIsCompile(ctx: ContextDataHandle): bool;
    fn Bun__RunCompiled__ctxIsAotChecksOnly(ctx: ContextDataHandle): bool;
    fn Bun__RunCompiled__ctxIsAotRunsTests(ctx: ContextDataHandle): bool;
    fn Bun__RunCompiled__ctxIsHotReloadWatch(ctx: ContextDataHandle): bool;
    fn Bun__RunCompiled__ctxIsVitestGlobals(ctx: ContextDataHandle): bool;
    fn Bun__RunCompiled__ctxIsIsolateModules(ctx: ContextDataHandle): bool;
    fn Bun__RunCompiled__ctxPassthroughLen(ctx: ContextDataHandle): usize;
    fn Bun__RunCompiled__ctxOriginalCwd(ctx: ContextDataHandle): RawSlice;
    fn Bun__RunCompiled__ctxPrepareAotForBuild(ctx: ContextHandle, has_vitest_globals: bool, shares_process: bool, watched_ptr: *!?);
    fn Bun__RunCompiled__ctxSetEntryPoints(ctx: ContextHandle, entries: ([*]const RawSlice!)?, count: usize);
    fn Bun__RunCompiled__ctxSnapshotLog(ctx: ContextHandle): LogHandle;
    fn Bun__RunCompiled__ctxDropLog(log: LogHandle);
    fn Bun__RunCompiled__ctxPrintLog(log: LogHandle);
    fn Bun__RunCompiled__ctxPrintCtxLog(ctx: ContextHandle);
    fn Bun__RunCompiled__ctxFilterNodeChannelLog(ctx: ContextHandle);
    fn Bun__RunCompiled__ctxEnsureBuildFailedError(ctx: ContextHandle);
    fn Bun__RunCompiled__ctxPrintFailure(ctx: ContextDataHandle, failure: CompileFailureHandle, exit_after: bool);
    fn Bun__RunCompiled__ctxCompile(ctx: ContextHandle, product: u8): RawCompileResult;
    fn Bun__RunCompiled__outcomeHasUnnamedFile(outcome: CompileOutcomeHandle): bool;
    fn Bun__RunCompiled__outcomeUnnamedFileFd(outcome: CompileOutcomeHandle): FdNative;
    fn Bun__RunCompiled__outcomeUnnamedFileLen(outcome: CompileOutcomeHandle): usize;
    fn Bun__RunCompiled__outcomeGraphBytes(outcome: CompileOutcomeHandle): RawSlice;
    fn Bun__RunCompiled__outcomeNamesAddedCount(outcome: CompileOutcomeHandle): usize;
    fn Bun__RunCompiled__outcomeNamesAddedAt(outcome: CompileOutcomeHandle, index: usize): RawBuiltinName;
    fn Bun__RunCompiled__outcomeImportersCount(outcome: CompileOutcomeHandle): usize;
    fn Bun__RunCompiled__outcomeImportersAt(outcome: CompileOutcomeHandle, index: usize): RawBytesPair;
    fn Bun__RunCompiled__outcomeDrop(outcome: CompileOutcomeHandle);
    fn Bun__RunCompiled__ctxClearEnvFiles(ctx: ContextDataHandle);
    fn Bun__RunCompiled__argvLen(): usize;
    fn Bun__RunCompiled__argvAt(index: usize): RawSlice;
    fn Bun__RunCompiled__bunOptionsArgc(): usize;
    fn Bun__RunCompiled__selfExePath(): RawSlice;
    fn Bun__RunCompiled__setArgv(args: ([*]const RawSlice!)?, count: usize);
    fn Bun__RunCompiled__replaceRestartArgChecked();
    fn Bun__RunCompiled__reloadProcess(clear_terminal: bool);
    fn Bun__RunCompiled__execSelf(args: ([*]const RawSlice!)?, count: usize, has_fd: bool, fd: FdNative): i32;
    fn Bun__RunCompiled__runSecondProcessWindows(args: ([*]const RawSlice!)?, count: usize, cwd_ptr: ([*]const u8!)?, cwd_len: usize): u32;
    fn Bun__RunCompiled__threadParkLoop(): noreturn;
    fn Bun__RunCompiled__fileMapKey(path_ptr: ([*]const u8!)?, path_len: usize): RawMutSlice;
    fn Bun__RunCompiled__fileMapSetStandIn(prev: FileMapHandle, key_ptr: ([*]const u8!)?, key_len: usize, text_ptr: ([*]const u8!)?, text_len: usize): FileMapHandle;
    fn Bun__RunCompiled__fileMapContains(map: FileMapHandle, path_ptr: ([*]const u8!)?, path_len: usize): bool;
    fn Bun__RunCompiled__vitestGlobalsCount(): usize;
    fn Bun__RunCompiled__vitestGlobalAt(index: usize): RawSlice;
    fn Bun__RunCompiled__vitestGlobalIsBunOnly(index: usize): bool;
    fn Bun__RunCompiled__topLevelDir(): RawSlice;
    fn Bun__RunCompiled__workingDirectory(): RawMutSlice;
    fn Bun__RunCompiled__tmpdirPath(): RawSlice;
    fn Bun__RunCompiled__pathResolve2(base_ptr: ([*]const u8!)?, base_len: usize, rel_ptr: ([*]const u8!)?, rel_len: usize): RawMutSlice;
    fn Bun__RunCompiled__pathRelativePortable(base_ptr: ([*]const u8!)?, base_len: usize, target_ptr: ([*]const u8!)?, target_len: usize): RawMutSlice;
    fn Bun__RunCompiled__pathToNative(path_ptr: ([*]const u8!)?, path_len: usize): RawSlice;
    fn Bun__RunCompiled__pathToPortable(path_ptr: ([*]const u8!)?, path_len: usize): RawMutSlice;
    fn Bun__RunCompiled__tmpname(prefix_ptr: ([*]const u8!)?, prefix_len: usize, seed: u64, out_ptr: ([*]u8!)?, out_cap: usize): usize;
    fn Bun__RunCompiled__whichBun(path_env_ptr: ([*]const u8!)?, path_env_len: usize): RawMutSlice;
    fn Bun__RunCompiled__realpath(path_ptr: ([*]const u8!)?, path_len: usize): RawMutSlice;
    fn Bun__RunCompiled__getFdPath(fd: FdNative): RawMutSlice;
    fn Bun__RunCompiled__getcwd(): RawMutSlice;
    fn Bun__RunCompiled__pageSize(): usize;
    fn Bun__RunCompiled__canUseMemfd(): bool;
    fn Bun__RunCompiled__memfdCreateExecutable(): RawFdResult;
    fn Bun__RunCompiled__freebsdCreateSharedMemory(): RawFdResult;
    fn Bun__RunCompiled__openat(path_ptr: ([*]const u8!)?, path_len: usize, flags: u32, mode: u32): RawFdResult;
    fn Bun__RunCompiled__unlinkat(path_ptr: ([*]const u8!)?, path_len: usize): bool;
    fn Bun__RunCompiled__closeFd(fd: FdNative): bool;
    fn Bun__RunCompiled__pwrite(fd: FdNative, buf_ptr: ([*]const u8!)?, buf_len: usize, offset: i64): RawWriteResult;
    fn Bun__RunCompiled__pread(fd: FdNative, buf_ptr: ([*]u8!)?, buf_len: usize, offset: i64): RawWriteResult;
    fn Bun__RunCompiled__ftruncate(fd: FdNative, len: i64): bool;
    fn Bun__RunCompiled__fallocate(fd: FdNative, offset: i64, len: i64): bool;
    fn Bun__RunCompiled__chdir(path_ptr: ([*]const u8!)?, path_len: usize): SysErrorHandle;
    fn Bun__RunCompiled__isRegularFile(path_ptr: ([*]const u8!)?, path_len: usize): bool;
    fn Bun__RunCompiled__sysErrorName(err: SysErrorHandle): RawSlice;
    fn Bun__RunCompiled__sysErrorDrop(err: SysErrorHandle);
    fn Bun__RunCompiled__readProcOvercommit(): i32;
    fn Bun__RunCompiled__fstatatSize(path_cstr: ([*]const u8!)?): usize;
    fn Bun__RunCompiled__makeInheritableWindows(fd: FdNative): bool;
    fn Bun__RunCompiled__tmpfileCreateWindows(path_ptr: ([*]const u8!)?, path_len: usize, bytes_ptr: ([*]const u8!)?, bytes_len: usize, after_ptr: ([*]const u8!)?, after_len: usize): TmpfileHandle;
    fn Bun__RunCompiled__tmpfileFdWindows(tmp: TmpfileHandle): FdNative;
    fn Bun__RunCompiled__tmpfileDropWindows(tmp: TmpfileHandle);
    fn Bun__RunCompiled__mmapNew(len: usize, prot: i32, flags: i32, fd: FdNative, offset: i64): MmapHandle;
    fn Bun__RunCompiled__mmapPtr(m: MmapHandle): ([*]u8!)?;
    fn Bun__RunCompiled__mmapLen(m: MmapHandle): usize;
    fn Bun__RunCompiled__mmapUnmap(m: MmapHandle);
    fn Bun__RunCompiled__wyhash(ptr: ([*]const u8!)?, len: usize): u64;
    fn Bun__RunCompiled__parallelCopyShares(tasks: ([*]const RawShareTask!)?, count: usize);
    fn Bun__RunCompiled__watcherStart(dir_ptr: ([*]const u8!)?, dir_len: usize): WatcherHandle;
    fn Bun__RunCompiled__watcherAddFile(w: WatcherHandle, path_ptr: ([*]const u8!)?, path_len: usize);
    fn Bun__RunCompiled__watcherDestroy(w: WatcherHandle);
    fn Bun__RunCompiled__graphGetRef(): GraphHandle;
    fn Bun__RunCompiled__graphFromDescriptor(fd: FdNative): RawFdResult;
    fn Bun__RunCompiled__graphFromDescriptorAt(fd: FdNative, offset: u64): GraphHandle;
    fn Bun__RunCompiled__graphReadAfter(fd: FdNative): RawMutSlice;
    fn Bun__RunCompiled__trailerRead(fd: FdNative, out: *RawTrailer!): i32;
    fn Bun__RunCompiled__offsetOfGraph(start_kind: u8): u64;
    fn Bun__RunCompiled__findProcessIdentity(out: ([*]u8!)?): RawSlice;
    fn Bun__RunCompiled__watchProgramFile(fd: FdNative, path_ptr: ([*]const u8!)?, path_len: usize);
    fn Bun__RunCompiled__setNameOfProgramFile(build_id: ([*]const u8!)?);
    fn Bun__RunCompiled__setFileInPlaceOfExecutable(path_ptr: ([*]const u8!)?, path_len: usize, start_kind: u8);
    fn Bun__RunCompiled__stripLauncherEnvVar();
    fn Bun__RunCompiled__getBuildId(out: ([*]u8!)?): bool;
    fn Bun__RunCompiled__reportCompiledFrames(report_ptr: ([*]const u8!)?, report_len: usize, out: *RawDecodedReport!);
    fn Bun__RunCompiled__dotenvInstance(): DotEnvLoaderHandle;
    fn Bun__RunCompiled__dotenvMap(loader: DotEnvLoaderHandle): DotEnvMapHandle;
    fn Bun__RunCompiled__dotenvNoClearTerminal(loader: DotEnvLoaderHandle, default_keeps: bool): bool;
    fn Bun__RunCompiled__dotenvNoClearScreenCliFlag(default_keeps: bool): bool;
    fn Bun__RunCompiled__dotenvHandOnToEnviron(map: DotEnvMapHandle);
    fn Bun__RunCompiled__vmAddToWatcher(vm: VirtualMachineHandle, path_ptr: ([*]const u8!)?, path_len: usize);
    fn Bun__RunCompiled__isBetweenLoadAndCallbacks(global: JSGlobalObjectHandle): bool;
    fn Bun__RunCompiled__hasImmediatesYetToRun(global: JSGlobalObjectHandle): bool;
    fn Bun__RunCompiled__transpilerJobsScheduled(global: JSGlobalObjectHandle): u64;
    fn Bun__RunCompiled__transpilerJobsCompleted(global: JSGlobalObjectHandle): u64;
    fn Bun__RunCompiled__bunStringToUtf8(s: BunStringHandle): RawMutSlice;
    fn Bun__RunCompiled__pathFromFileUrl(s: BunStringHandle): RawMutSlice;
}

// ── Deterministic RAII Resource Wrappers ──

/// Owned growable byte buffer with deterministic `~init()` deallocation.
pub struct OwnedByteBuffer {
    ptr: ([*]u8!)? = null,
    len: usize = 0,
    cap: usize = 0,
    static fn init(): OwnedByteBuffer {
        return OwnedByteBuffer{ ptr: null, len: 0, cap: 0 };
    }
    static fn fromRaw(raw: RawMutSlice): OwnedByteBuffer {
        return OwnedByteBuffer{ ptr: raw.ptr, len: raw.len, cap: raw.len }
    }
    static fn fromSlice(data: []const u8): OwnedByteBuffer {
        let buf = OwnedByteBuffer.init();
        buf.append(data);
        return buf;
    }
    fn isEmpty(): bool { return _.len == 0; }
    fn byteLen(): usize { return _.len; }
    fn slice(): []const u8 {
        if (_.len == 0) return "";
        if (p := _.ptr) {
            return unsafe { p[0.._.len] };
        }
        return "";
    }
    fn rawSlice(): RawSlice {
        return RawSlice{ ptr: _.ptr, len: _.len };
    }
    fn ensureCapacity(*_, additional: usize) {
        const needed = _.len + additional;
        if (needed <= _.cap) return;
        let new_cap: usize = if (_.cap == 0) 64 else _.cap * 2;
        while (new_cap < needed) { new_cap = new_cap * 2; }
        unsafe {
            let mem = std.heap.c_allocator.alloc(u8, new_cap) catch @panic("OOM");
            if (old := _.ptr) {
                if (_.len > 0) { @memcpy(mem[0.._.len], old[0.._.len]); }
                if (_.cap > 0) { std.heap.c_allocator.free(old[0.._.cap]); }
            }
            _.ptr = mem.ptr;
            _.cap = new_cap;
        }
    }
    fn push(*_, byte: u8) {
        _.ensureCapacity(1);
        if (_.ptr != null) {
            let p = _.ptr.?;
            unsafe { p[_.len] = byte; }
            _.len += 1;
        }
    }
    fn append(*_, data: []const u8) {
        if (data.len == 0) return;
        _.ensureCapacity(data.len);
        if (_.ptr != null) {
            let p = _.ptr.?; let i: usize = 0;
            while (i < data.len) : (i += 1) {
                unsafe { p[_.len + i] = data[i]; }
            }
            _.len += data.len;
        }
    }
    fn appendU32NE(*_, val: u32) { const bytes: [4]u8 = @bitCast(val); _.append(bytes[0..4]); }
    fn appendUsizeDecimal(*_, val: usize) {
        let tmp: [32]u8 = undefined;
        const written = formatUsizeDecimal(val, tmp[0..32]);
        _.append(tmp[0..written]);
    }
    fn appendI64Decimal(*_, val: i64) {
        let tmp: [32]u8 = undefined;
        const written = formatI64Decimal(val, tmp[0..32]);
        _.append(tmp[0..written]);
    }
    fn appendU64Hex16(*_, val: u64) { let tmp: [16]u8 = undefined; formatU64Hex16(val, tmp[0..16]); _.append(tmp[0..16]); }
    fn clear(*_) { _.len = 0; }
    ~init() {
        if (p := _.ptr) {
            if (_.cap > 0) {
                unsafe { std.heap.c_allocator.free(p[0.._.cap]); }
            }
        }
        _.ptr = null; _.len = 0;
        _.cap = 0;
    }
}

/// Owned list of byte buffers (e.g. paths, arguments, refused change lines).
pub struct OwnedBytesList {
    items: ([*]RawMutSlice!)? = null,
    len: usize = 0,
    cap: usize = 0,
    static fn init(): OwnedBytesList {
        return OwnedBytesList{ items: null, len: 0, cap: 0 };
    }
    fn isEmpty(): bool { return _.len == 0; }
    fn count(): usize { return _.len; }
    fn ensureCapacity(*_, additional: usize) {
        const needed = _.len + additional;
        if (needed <= _.cap) return;
        let new_cap: usize = if (_.cap == 0) 8 else _.cap * 2;
        while (new_cap < needed) { new_cap = new_cap * 2; }
        unsafe {
            let mem = std.heap.c_allocator.alloc(RawMutSlice, new_cap) catch @panic("OOM");
            if (old := _.items) {
                if (_.len > 0) { @memcpy(mem[0.._.len], old[0.._.len]); }
                if (_.cap > 0) { std.heap.c_allocator.free(old[0.._.cap]); }
            }
            _.items = mem.ptr;
            _.cap = new_cap;
        }
    }
    fn pushCopy(*_, data: []const u8) {
        _.ensureCapacity(1);
        let copy_ptr: ([*]u8!)? = null;
        if (data.len > 0) {
            unsafe {
                let mem = std.heap.c_allocator.alloc(u8, data.len) catch @panic("OOM");
                @memcpy(mem, data);
                copy_ptr = mem.ptr;
            }
        }
        if (_.items != null) {
            let arr = _.items.?;
            unsafe { arr[_.len] = RawMutSlice{ ptr: copy_ptr, len: data.len }; }
            _.len += 1;
        }
    }
    fn at(index: usize): []const u8 {
        if (index >= _.len) return "";
        if (arr := _.items) {
            const entry = unsafe { arr[index] };
            if (entry.len == 0) return "";
            if (p := entry.ptr) {
                return unsafe { p[0..entry.len] };
            }
        }
        return "";
    }
    fn contains(needle: []const u8): bool {
        let i: usize = 0; while (i < _.len) : (i += 1) { if (bytesEqual(_.at(i), needle)) return true; }
        return false;
    }
    fn sortAndDedup(*_) {
        if (_.len <= 1) return;
        // Insertion/shell sort in-place on small-to-medium path lists
        let gap: usize = _.len / 2;
        while (gap > 0) : (gap = gap / 2) {
            let i: usize = gap;
            while (i < _.len) : (i += 1) {
                if (_.items != null) {
                    let arr = _.items.?;
                    const temp = unsafe { arr[i] };
                    const temp_slice = rawMutToSlice(temp); let j: usize = i;
                    while (j >= gap) {
                        const prev = unsafe { arr[j - gap] };
                        if (bytesCompare(rawMutToSlice(prev), temp_slice) > 0) {
                            unsafe { arr[j] = prev; }
                            j -= gap;
                        } else { break; }
                    }
                    unsafe { arr[j] = temp; }
                }
            }
        }
        // Dedup adjacent equal entries
        let write_idx: usize = 1; let read_idx: usize = 1;
        while (read_idx < _.len) : (read_idx += 1) {
            if (_.items != null) {
                let arr = _.items.?;
                const cur = unsafe { arr[read_idx] };
                const prev = unsafe { arr[write_idx - 1] };
                if (bytesEqual(rawMutToSlice(cur), rawMutToSlice(prev))) {
                    if (p := cur.ptr) {
                        if (cur.len > 0) { unsafe { std.heap.c_allocator.free(p[0..cur.len]); } }
                    }
                } else {
                    unsafe { arr[write_idx] = cur; }
                    write_idx += 1;
                }
            }
        }
        _.len = write_idx;
    }
    fn clear(*_) {
        if (arr := _.items) {
            let i: usize = 0;
            while (i < _.len) : (i += 1) {
                const entry = unsafe { arr[i] };
                if (p := entry.ptr) {
                    if (entry.len > 0) {
                        unsafe { std.heap.c_allocator.free(p[0..entry.len]); }
                    }
                }
            }
        }
        _.len = 0;
    }
    fn takeAll(*_): OwnedBytesList {
        const out = OwnedBytesList{ items: _.items, len: _.len, cap: _.cap }
        _.items = null; _.len = 0;
        _.cap = 0;
        return out;
    }
    ~init() {
        _.clear();
        if (arr := _.items) {
            if (_.cap > 0) {
                unsafe { std.heap.c_allocator.free(arr[0.._.cap]); }
            }
        }
        _.items = null; _.cap = 0;
    }
}

/// Owned list of (first, second) byte pairs (e.g. importers, asker->importer pairs).
pub struct OwnedBytesPairList {
    firsts: OwnedBytesList,
    seconds: OwnedBytesList,
    static fn init(): OwnedBytesPairList {
        return OwnedBytesPairList{ firsts: OwnedBytesList.init(), seconds: OwnedBytesList.init() }
    }
    fn count(): usize { return _.firsts.count(); }
    fn isEmpty(): bool { return _.firsts.isEmpty(); }
    fn pushPair(*_, first: []const u8, second: []const u8) {
        _.firsts.pushCopy(first);
        _.seconds.pushCopy(second);
    }
    fn firstAt(index: usize): []const u8 { return _.firsts.at(index); }
    fn secondAt(index: usize): []const u8 { return _.seconds.at(index); }
    fn findImporter(file_path: []const u8): ([]const u8)? {
        let i: usize = 0; const n = _.count();
        while (i < n) : (i += 1) {
            if (bytesEqual(_.firsts.at(i), file_path)) { return _.seconds.at(i); }
        }
        return null;
    }
    ~init() { _.firsts.~init(); _.seconds.~init(); }
}

/// Owned OS file descriptor closed deterministically on scope exit unless moved out via `intoRaw`.
pub struct OwnedFile {
    fd: FdNative = -1,
    active: bool = false,
    static fn fromFd(fd: FdNative): OwnedFile {
        return OwnedFile{ fd: fd, active: fd >= 0 };
    }
    fn handle(): FdNative { return _.fd; }
    fn intoRaw(*_): FdNative {
        const raw = _.fd;
        _.fd = -1; _.active = false;
        return raw;
    }
    ~init() {
        if (_.active && _.fd >= 0) {
            * = unsafe { Bun__RunCompiled__closeFd(_.fd) };
        }
        _.fd = -1; _.active = false;
    }
}

/// Owned memory mapping unmapped deterministically on scope exit.
pub struct OwnedMmap {
    handle: MmapHandle = null,
    static fn newMapping(len: usize, prot: i32, flags: i32, fd: FdNative, offset: i64): OwnedMmap? {
        const h = unsafe { Bun__RunCompiled__mmapNew(len, prot, flags, fd, offset) };
        if (h == null) return null;
        return OwnedMmap{ handle: h };
    }
    fn asSlice(): []const u8 {
        if (_.handle == null) return "";
        const ptr = unsafe { Bun__RunCompiled__mmapPtr(_.handle) };
        const len = unsafe { Bun__RunCompiled__mmapLen(_.handle) };
        if (len == 0) return "";
        if (p := ptr) {
            return unsafe { p[0..len] };
        }
        return "";
    }
    fn mutPtr(): ([*]u8!)? {
        if (_.handle == null) return null;
        return unsafe { Bun__RunCompiled__mmapPtr(_.handle) };
    }
    fn byteLen(): usize {
        if (_.handle == null) return 0;
        return unsafe { Bun__RunCompiled__mmapLen(_.handle) };
    }
    ~init() {
        if (_.handle != null) {
            unsafe { Bun__RunCompiled__mmapUnmap(_.handle); }
            _.handle = null;
        }
    }
}

/// Owned temporary slice array for passing `[]RawSlice` across C-FFI.
pub struct OwnedRawSliceArray {
    ptr: ([*]RawSlice!)? = null,
    len: usize = 0,
    static fn init(count: usize): OwnedRawSliceArray {
        if (count == 0) {
            return OwnedRawSliceArray{ ptr: null, len: 0 };
        }
        const p = unsafe { Bun__RunCompiled__allocSliceArray(count) };
        return OwnedRawSliceArray{ ptr: p, len: count };
    }
    fn set(*_, index: usize, data: []const u8) {
        if (index >= _.len) return;
        if (_.ptr != null) {
            let p = _.ptr.?;
            unsafe { p[index] = RawSlice{ ptr: data.ptr, len: data.len }; }
        }
    }
    ~init() {
        if (p := _.ptr) {
            if (_.len > 0) {
                unsafe { Bun__RunCompiled__freeSliceArray(p, _.len); }
            }
        }
        _.ptr = null; _.len = 0;
    }
}

/// Owned Windows temporary file wrapper with deterministic drop.
pub struct OwnedTmpfile {
    handle: TmpfileHandle = null,
    static fn init(handle: TmpfileHandle): OwnedTmpfile {
        return OwnedTmpfile{ handle: handle };
    }
    fn fd(): FdNative {
        if (_.handle == null) return -1;
        return unsafe { Bun__RunCompiled__tmpfileFdWindows(_.handle) };
    }
    ~init() {
        if (_.handle != null) {
            unsafe { Bun__RunCompiled__tmpfileDropWindows(_.handle); }
            _.handle = null;
        }
    }
}

/// Owned SysErrorHandle wrapper with deterministic drop.
pub struct OwnedSysError {
    handle: SysErrorHandle = null,
    static fn init(h: SysErrorHandle): OwnedSysError {
        return OwnedSysError{ handle: h };
    }
    fn name(): []const u8 {
        if (_.handle == null) return "UnknownError";
        return rawToSlice(unsafe { Bun__RunCompiled__sysErrorName(_.handle) });
    }
    ~init() {
        if (_.handle != null) {
            unsafe { Bun__RunCompiled__sysErrorDrop(_.handle); }
            _.handle = null;
        }
    }
}

// ── Pure Helper Utilities (Byte / Integer / Hex / Slice) ──

fn rawToSlice(raw: RawSlice): []const u8 {
    if (raw.len == 0) return "";
    if (p := raw.ptr) {
        return unsafe { p[0..raw.len] };
    }
    return "";
}
fn rawMutToSlice(raw: RawMutSlice): []const u8 {
    if (raw.len == 0) return "";
    if (p := raw.ptr) {
        return unsafe { p[0..raw.len] };
    }
    return "";
}
fn bytesEqual(a: []const u8, b: []const u8): bool { return std.mem.eql(u8, a, b); }
fn bytesCompare(a: []const u8, b: []const u8): i32 {
    const ord = std.mem.order(u8, a, b);
    if (ord == .lt) return -1;
    if (ord == .gt) return 1;
    return 0;
}
fn bytesHasPrefix(h: []const u8, p: []const u8): bool { return std.mem.startsWith(u8, h, p); }
fn bytesStripPrefix(h: []const u8, p: []const u8): ([]const u8)? { if (!std.mem.startsWith(u8, h, p)) return null; return h[p.len..h.len]; }
fn bytesIndexOfByte(h: []const u8, c: u8): usize? { return std.mem.indexOfScalar(u8, h, c); }
fn bytesIndexOf(h: []const u8, n: []const u8): usize? { return std.mem.indexOf(u8, h, n); }
fn bytesContains(h: []const u8, n: []const u8): bool { return std.mem.indexOf(u8, h, n) != null; }
fn isAsciiDigit(b: u8): bool { return b >= '0' && b <= '9'; }
fn isAsciiAlnum(b: u8): bool { return (b >= '0' && b <= '9') || (b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z'); }
fn errGeneric(fmt: []const u8, arg: []const u8) { unsafe { Bun__RunCompiled__outputErrGeneric(fmt.ptr, fmt.len, arg.ptr, arg.len); } }
fn errGeneric0(msg: []const u8) { unsafe { Bun__RunCompiled__outputErrGeneric(msg.ptr, msg.len, null, 0); } }
fn printErrLn(s: []const u8) { unsafe { Bun__RunCompiled__printErrorLn(s.ptr, s.len); } }
fn exitWith(code: u32): noreturn { exitWith(code); }
fn buildArgSlices(list: *OwnedBytesList): OwnedRawSliceArray {
    let arr = OwnedRawSliceArray.init(list.count());
    let i: usize = 0; while (i < list.count()) : (i += 1) { arr.set(i, list.at(i)); }
    return arr;
}
fn parseU32Decimal(digits: []const u8): u32? { if (digits.len == 0) return null; return std.fmt.parseInt(u32, digits, 10) catch null; }
fn parseI32Decimal(digits: []const u8): i32? { if (digits.len == 0) return null; return std.fmt.parseInt(i32, digits, 10) catch null; }
fn formatUsizeDecimal(val: usize, out: []u8): usize { const s = std.fmt.bufPrint(out, "{d}", .{val}) catch return 0; return s.len; }
fn formatI64Decimal(val: i64, out: []u8): usize { const s = std.fmt.bufPrint(out, "{d}", .{val}) catch return 0; return s.len; }
fn formatU64Hex16(val: u64, out: []u8) { * = std.fmt.bufPrint(out, "{x:0>16}", .{val}) catch ""; }
fn writeHex32(bytes: [32]u8, out: []u8): usize {
    const hex_chars: string = "0123456789abcdef"; let written: usize = 0;
    let i: usize = 0;
    while (i < 32 && written + 1 < out.len) : (i += 1) {
        const b = bytes[i];
        out[written] = hex_chars[usize(b >> 4)];
        out[written + 1] = hex_chars[usize(b & 0xF)];
        written += 2;
    }
    return written;
}
fn withoutTrailingSep(path: []const u8): []const u8 {
    let end = path.len;
    while (end > 1 && (path[end - 1] == '/' || path[end - 1] == '\\')) { end -= 1; }
    return path[0..end];
}
fn stripPathPrefix(path: []const u8, prefix: []const u8): ([]const u8)? {
    if (rest := bytesStripPrefix(path, prefix)) {
        if (rest.len == 0) return "";
        if (rest[0] == '/' || rest[0] == '\\') { return rest[1..rest.len]; }
        return rest;
    }
    return null;
}

// ── Global Process State ──

let g_is_from_descriptor: bool = false;
let g_has_graph_descriptor: bool = false;
let g_graph_descriptor: FdNative = -1;
let g_is_checked: bool = false;
let g_clears_terminal: bool = false;
let g_test_files_run_again: bool = false;
let g_names_env_file_that_is_no_file: bool = false;
let g_has_handed_on_environment: bool = false;
let g_peak_before_resets_kb: u64 = 0;
let g_stand_in_map: FileMapHandle = null;
let g_crash_report_ptr: ([*]const u8!)? = null;
let g_crash_report_len: usize = 0;
let g_has_crash_report: bool = false;
let g_files_of_check_set: bool = false;
let g_files_of_check: OwnedBytesList = OwnedBytesList.init();
let g_importers_set: bool = false;
let g_importers: OwnedBytesPairList = OwnedBytesPairList.init();
let g_found_test_files_set: bool = false;
let g_found_test_files: FoundTestFiles = FoundTestFiles.init();
let g_running_test_file: OwnedByteBuffer = OwnedByteBuffer.init();
let g_refused_changes: OwnedBytesList = OwnedBytesList.init();
let g_files_run_from_source: OwnedBytesList = OwnedBytesList.init();
let g_files_that_kept_run: OwnedBytesList = OwnedBytesList.init();
let g_newest_refusal_of_running_test: OwnedByteBuffer = OwnedByteBuffer.init();
let g_reached_steps: OwnedBytesList = OwnedBytesList.init();

// ── Core Domain Types ──

/// What `bun test` found, before `--changed` and `--shard` choose from it.
pub struct FoundTestFiles {
    paths: OwnedBytesList,
    search_count: usize = 0,
    static fn init(): FoundTestFiles {
        return FoundTestFiles{ paths: OwnedBytesList.init(), search_count: 0 }
    }
    fn isEmpty(): bool { return _.paths.isEmpty(); }
    ~init() {
        _.paths.~init();
    }
}

pub enum NonFileTargetKind: u8 { PackageScript = 0, SeveralProcesses = 1, Executable = 2, ShellScript = 3, }

pub struct NonFileTarget {
    kind: NonFileTargetKind,
    name: []const u8 = "",
    static fn packageScript(name: []const u8): NonFileTarget {
        return NonFileTarget{ kind: .PackageScript, name: name };
    }
    static fn severalProcesses(): NonFileTarget {
        return NonFileTarget{ kind: .SeveralProcesses, name: "" };
    }
    static fn executable(path: []const u8): NonFileTarget {
        return NonFileTarget{ kind: .Executable, name: path };
    }
    static fn shellScript(path: []const u8): NonFileTarget {
        return NonFileTarget{ kind: .ShellScript, name: path };
    }
}

/// `CompileProduct::UnnamedFile`
pub struct WrittenProgram { descriptor: FdNative, length: usize }

pub enum ProgramKind: u8 { None = 0, Bytes = 1, Written = 2, }

pub struct Program {
    kind: ProgramKind = .None,
    bytes: []const u8 = "",
    written: WrittenProgram = WrittenProgram{ descriptor: -1, length: 0 },
    static fn none(): Program {
        return Program{
            kind: .None,
            bytes: "",
            written: WrittenProgram{ descriptor: -1, length: 0 },
        }
    }
    static fn fromBytes(bytes: []const u8): Program {
        return Program{
            kind: .Bytes,
            bytes: bytes,
            written: WrittenProgram{ descriptor: -1, length: 0 },
        }
    }
    static fn fromWritten(written: WrittenProgram): Program {
        return Program{ kind: .Written, bytes: "", written: written }
    }
    fn isPresent(): bool { return _.kind != .None; }
    fn lengthAndHash(): LengthAndHash {
        if (_.kind == .Bytes) {
            const h = unsafe { Bun__RunCompiled__wyhash(_.bytes.ptr, _.bytes.len) };
            return LengthAndHash{ length: _.bytes.len, hash: h };
        }
        if (_.kind == .Written) {
            let hash: u64 = 0;
            if (mapped := OwnedMmap.newMapping(_.written.length, PROT_READ, MAP_SHARED, _.written.descriptor, 0)) {
                const s = mapped.asSlice();
                hash = unsafe { Bun__RunCompiled__wyhash(s.ptr, s.len) };
            }
            return LengthAndHash{ length: _.written.length, hash: hash };
        }
        return LengthAndHash{ length: 0, hash: 0 };
    }
}

pub struct LengthAndHash { length: usize = 0, hash: u64 = 0 }

/// The flag that tells the second process what its descriptor holds.
pub enum HandoverFlag: u8 {
    Graph = 0,
    Checked = 1,
    fn prefix(): string { if (_ == .Graph) return AOT_GRAPH_FD_PREFIX; return AOT_CHECKED_PREFIX; }
}

pub struct Handover {
    flag: HandoverFlag,
    program: Program,
    /// The check result after a graph.
    bytes_after: []const u8,
}

/// Where the compiled program waits for the process that runs it, best first.
pub enum ProgramFile: u8 {
    Memfd = 0,
    /// Not on macOS, which maps shared memory neither executable nor private.
    SharedMemory = 1,
    Deleted = 2,
}

pub struct UnnamedFileCreated {
    file: OwnedFile,
    kind: ProgramFile,
    ~init() {
        _.file.~init();
    }
}

pub struct WatchedFiles {
    watcher: WatcherHandle = null,
    working_directory: OwnedByteBuffer,
    paths: OwnedBytesList,
    static fn start(entry_points: *OwnedBytesList): WatchedFiles {
        decideWhetherToClearTerminal();
        const wd_raw = unsafe { Bun__RunCompiled__workingDirectory() };
        let wd = OwnedByteBuffer.fromRaw(wd_raw);
        const w = unsafe { Bun__RunCompiled__watcherStart(wd.slice().ptr, wd.byteLen()) };
        if (w == null) { errGeneric0("--watch could not start"); exitWith(1); }
        let watched = WatchedFiles{ watcher: w, working_directory: move wd, paths: OwnedBytesList.init() }
        const in_mem = filesInMemory(); let i: usize = 0;
        const n = entry_points.count();
        while (i < n) : (i += 1) {
            const ep = entry_points.at(i); let is_in_mem = false;
            if (in_mem != null) {
                is_in_mem = unsafe { Bun__RunCompiled__fileMapContains(in_mem, ep.ptr, ep.len) };
            }
            if (!is_in_mem) { watched.add(ep); }
        }
        return watched;
    }
    fn addReadFile(*_, path: []const u8) {
        if (!bytesContains(path, "/node_modules/")) {
            const native_raw = unsafe { Bun__RunCompiled__pathToNative(path.ptr, path.len) };
            _.add(rawToSlice(native_raw));
        }
    }
    fn add(*_, path: []const u8) {
        const resolved_raw = unsafe {
            Bun__RunCompiled__pathResolve2(
                _.working_directory.slice().ptr,
                _.working_directory.byteLen(),
                path.ptr,
                path.len,
            )
        }
        const resolved = OwnedByteBuffer.fromRaw(resolved_raw);
        if (_.watcher != null) {
            unsafe { Bun__RunCompiled__watcherAddFile(_.watcher, resolved.slice().ptr, resolved.byteLen()); }
        }
        _.paths.pushCopy(resolved.slice());
    }
    fn takePaths(*_): OwnedBytesList { return _.paths.takeAll(); }
    ~init() {
        if (_.watcher != null) {
            unsafe { Bun__RunCompiled__watcherDestroy(_.watcher); }
            _.watcher = null;
        }
        _.working_directory.~init();
        _.paths.~init();
    }
}

pub struct RestartOnChange {
    static fn onFileUpdate(event_count: usize) {
        if (event_count == 0) return;
        unsafe { Bun__RunCompiled__outputFlush(); }
        unsafe { Bun__RunCompiled__reloadProcess(g_clears_terminal); }
    }
    static fn onError(err_name: []const u8): noreturn {
        errGeneric("--watch could not watch the program's files: {}", err_name); exitWith(1);
    }
}

// ── Entry-Point Guards & Stand-In Files ──

pub fn isRequested(ctx: ContextDataHandle): bool {
    if (runsCompiledCode()) return false;
    if (unsafe { Bun__RunCompiled__ctxIsCompile(ctx) }) return false;
    return unsafe { Bun__RunCompiled__ctxIsAotInPlace(ctx) };
}
pub fn reject(ctx: ContextDataHandle, target: NonFileTarget) {
    if (isRequested(ctx)) { exitNonFileTarget(target); }
}
fn exitNonFileTarget(target: NonFileTarget): noreturn {
    switch (target.kind) {
        .PackageScript => {
            errGeneric("--aot does not apply to a package.json script ({}). It compiles a file: put --aot on the bun command inside the script", target.name);
        },
        .SeveralProcesses => {
            errGeneric0("--aot does not apply to the processes that --filter, --workspaces, --parallel and --sequential start. Put --aot on the bun command inside the scripts");
        },
        .Executable => {
            errGeneric("--aot does not apply to an executable ({}). It compiles a JavaScript or TypeScript file", target.name);
        },
        .ShellScript => {
            errGeneric("--aot does not apply to a shell script ({}). It compiles a JavaScript or TypeScript file", target.name);
        },
    }
    exitWith(1);
}

/// The build reads the entry point at `path` from memory.
pub fn setStandIn(path: []const u8, text: []const u8) {
    if (val := numberBehindWord("TestRunShowsStandIn:")) {
        if (val == 1) {
            let line = OwnedByteBuffer.init();
            line.append("AOT stand-in | "); line.append(path); line.push('\n'); line.append(text);
            line.append("AOT stand-in ends");
            printErrLn(line.slice());
        }
    }
    const key = keyOfStandIn(path);
    g_stand_in_map = unsafe {
        Bun__RunCompiled__fileMapSetStandIn(
            g_stand_in_map,
            key.slice().ptr,
            key.byteLen(),
            text.ptr,
            text.len,
        )
    }
}
fn keyOfStandIn(path: []const u8): OwnedByteBuffer {
    const raw = unsafe { Bun__RunCompiled__fileMapKey(path.ptr, path.len) };
    return OwnedByteBuffer.fromRaw(raw);
}

/// Stand-in module declaring `--globals=vitest` bindings on `globalThis`.
fn makeStandInForGlobalsOfVitest(): OwnedByteBuffer {
    let text = OwnedByteBuffer.init();
    text.append("const value = process.argv.at(-1)!;\nif (value === \"\\0never\") {\n");
    const count = unsafe { Bun__RunCompiled__vitestGlobalsCount() };
    let i: usize = 0;
    while (i < count) : (i += 1) {
        if (!unsafe { Bun__RunCompiled__vitestGlobalIsBunOnly(i) }) {
            const name_raw = unsafe { Bun__RunCompiled__vitestGlobalAt(i) };
            text.append("  (globalThis as any)."); text.append(rawToSlice(name_raw));
            text.append(" = JSON.parse(value);\n");
        }
    }
    text.append("}\n");
    const top_raw = unsafe { Bun__RunCompiled__topLevelDir() };
    const top = rawToSlice(top_raw); const rel: string = "node_modules/.cache/bun-test-globals-of-vitest.ts";
    const path_raw = unsafe { Bun__RunCompiled__pathResolve2(top.ptr, top.len, rel.ptr, rel.len) };
    const path = OwnedByteBuffer.fromRaw(path_raw);
    setStandIn(path.slice(), text.slice());
    return path;
}
pub fn filesInMemory(): *!? { return g_stand_in_map; }
pub fn testFilesFoundBeforeBuild(): bool { return g_found_test_files_set; }
pub fn testFilesFoundCount(): usize {
    if (!g_found_test_files_set) return 0;
    return g_found_test_files.search_count;
}

// ── Compilation Start, Handover Logging & Process Accounting ──

pub fn start(
    ctx: ContextHandle,
    ctx_data: ContextDataHandle,
    entry_points: *OwnedBytesList,
    test_file_count: usize,
    found_test_files: *FoundTestFiles,
): noreturn {
    const total_argv = unsafe { Bun__RunCompiled__argvLen() };
    const skip_count = 1 + unsafe { Bun__RunCompiled__bunOptionsArgc() };
    let typed = OwnedBytesList.init(); let ai: usize = skip_count;
    while (ai < total_argv) : (ai += 1) {
        const arg_raw = unsafe { Bun__RunCompiled__argvAt(ai) };
        typed.pushCopy(rawToSlice(arg_raw));
    }
    const passthrough_len = unsafe { Bun__RunCompiled__ctxPassthroughLen(ctx_data) };
    const own_count: usize = if (typed.count() > passthrough_len) typed.count() - passthrough_len else 0;
    const has_globals_of_vitest = unsafe { Bun__RunCompiled__ctxIsVitestGlobals(ctx_data) };
    const shares_process = unsafe { Bun__RunCompiled__ctxIsIsolateModules(ctx_data) };
    const checks_only = unsafe { Bun__RunCompiled__ctxIsAotChecksOnly(ctx_data) };
    const is_watch = unsafe { Bun__RunCompiled__ctxIsHotReloadWatch(ctx_data) };
    let watched_opt: WatchedFiles? = null;
    if (is_watch) { watched_opt = WatchedFiles.start(entry_points); }
    let watched_ptr: *!? = null;
    if (watched_opt != null) {
        watched_ptr = unsafe { @ptrCast(&watched_opt) };
    }
    unsafe { Bun__RunCompiled__ctxPrepareAotForBuild(ctx, has_globals_of_vitest, shares_process, watched_ptr); }
    const said_before_build = unsafe { Bun__RunCompiled__ctxSnapshotLog(ctx) };
    defer {
        if (said_before_build != null) {
            unsafe { Bun__RunCompiled__ctxDropLog(said_before_build); }
        }
    }
    if (has_globals_of_vitest) {
        const stand_in_path = makeStandInForGlobalsOfVitest();
        entry_points.pushCopy(stand_in_path.slice());
    }
    let ep_arr = buildArgSlices(entry_points);
    unsafe { Bun__RunCompiled__ctxSetEntryPoints(ctx, ep_arr.ptr, ep_arr.len); }
    let product: u8 = COMPILE_PRODUCT_REPORTS_ONLY;
    if (!checks_only) {
        if (builtin.os.tag == .windows) {
            product = COMPILE_PRODUCT_GRAPH_BYTES;
        } else { product = COMPILE_PRODUCT_UNNAMED_FILE; }
    }
    const compile_res = unsafe { Bun__RunCompiled__ctxCompile(ctx, product) };
    if (compile_res.tag == 2) {
        unsafe { Bun__RunCompiled__ctxPrintLog(said_before_build); }
        unsafe { Bun__RunCompiled__ctxPrintCtxLog(ctx); }
        const fmt: string = "{}";
        unsafe { Bun__RunCompiled__outputErrGeneric(fmt.ptr, fmt.len, compile_res.err_name_ptr, compile_res.err_name_len); }
        exitOrWaitForChange(watched_opt != null);
    }
    if (compile_res.tag == 1) {
        unsafe { Bun__RunCompiled__ctxEnsureBuildFailedError(ctx); }
        unsafe { Bun__RunCompiled__ctxPrintLog(said_before_build); }
        unsafe { Bun__RunCompiled__ctxPrintFailure(ctx_data, compile_res.failure, false); }
        exitOrWaitForChange(watched_opt != null);
    }
    const outcome = compile_res.outcome;
    defer {
        if (outcome != null) {
            unsafe { Bun__RunCompiled__outcomeDrop(outcome); }
        }
    }
    if (unsafe { Bun__RunCompiled__envNodeChannelFdPresent() }) {
        unsafe { Bun__RunCompiled__ctxFilterNodeChannelLog(ctx); }
    }
    unsafe { Bun__RunCompiled__ctxPrintCtxLog(ctx); }
    let program = Program.none();
    if (builtin.os.tag == .windows) {
        const gb = rawToSlice(unsafe { Bun__RunCompiled__outcomeGraphBytes(outcome) });
        if (gb.len > 0) { program = Program.fromBytes(gb); }
    } else {
        if (unsafe { Bun__RunCompiled__outcomeHasUnnamedFile(outcome) }) {
            const fd = unsafe { Bun__RunCompiled__outcomeUnnamedFileFd(outcome) };
            const length = unsafe { Bun__RunCompiled__outcomeUnnamedFileLen(outcome) };
            program = Program.fromWritten(WrittenProgram{ descriptor: fd, length: length });
        }
    }
    const names_count: usize = if (program.isPresent()) 0 else unsafe { Bun__RunCompiled__outcomeNamesAddedCount(outcome) };
    const importers_count: usize = unsafe { Bun__RunCompiled__outcomeImportersCount(outcome) };
    const has_result = (watched_opt != null)
        || (names_count > 0)
        || (importers_count > 0)
        || (!found_test_files.isEmpty());
    let check_result = OwnedByteBuffer.init();
    if (has_result) {
        let watched_paths = OwnedBytesList.init();
        if (watched_opt != null) { watched_paths = watched_opt.?.takePaths(); }
        check_result = writeCheckResult(*watched_paths, outcome, importers_count, found_test_files, names_count);
    }
    let handover = Handover{ flag: .Checked, program: Program.none(), bytes_after: "" }
    if (program.isPresent()) {
        handover = Handover{ flag: .Graph, program: program, bytes_after: check_result.slice() }
    } else if (has_result) {
        handover = Handover{ flag: .Checked, program: Program.fromBytes(check_result.slice()), bytes_after: "" }
    }
    logWhatIsHandedOver(ctx_data, test_file_count, handover);
    const orig_cwd_raw = unsafe { Bun__RunCompiled__ctxOriginalCwd(ctx_data) };
    const orig_cwd = rawToSlice(orig_cwd_raw);
    handOver(*typed, own_count, handover, orig_cwd);
}
fn logWhatIsHandedOver(ctx: ContextDataHandle, test_file_count: usize, handover: Handover) {
    const words = rawToSlice(unsafe { Bun__RunCompiled__envGetDebugAotWords() });
    let is_asked = false;
    if (words.len > 0) {
        let start_idx: usize = 0;
        while (start_idx <= words.len) {
            let end_idx = words.len;
            if (rel := bytesIndexOfByte(words[start_idx..words.len], ',')) { end_idx = start_idx + rel; }
            const word = words[start_idx..end_idx];
            if (bytesHasPrefix(word, "TestRun")) { is_asked = true; break; }
            if (end_idx == words.len) break;
            start_idx = end_idx + 1;
        }
    }
    const log_times = unsafe { Bun__RunCompiled__envLogAotPhaseTimes() };
    const runs_tests = unsafe { Bun__RunCompiled__ctxIsAotRunsTests(ctx) };
    if (!(is_asked || log_times) || !runs_tests) { return; }
    if (handover.flag == .Graph) {
        let line1 = OwnedByteBuffer.init();
        line1.append("AOT test run | one program | test files ");
        line1.appendUsizeDecimal(test_file_count);
        printErrLn(line1.slice());
        const lh = handover.program.lengthAndHash(); let line2 = OwnedByteBuffer.init();
        line2.append("AOT test run | the program | test files compiled ");
        line2.appendUsizeDecimal(test_file_count);
        line2.append(" | ");
        line2.appendUsizeDecimal(lh.length);
        line2.append(" bytes | hash ");
        line2.appendU64Hex16(lh.hash);
        printErrLn(line2.slice());
    } else {
        const line: string = "AOT test run | no program";
        unsafe { Bun__RunCompiled__printErrorLn(line.ptr, line.len); }
    }
}
pub fn logStepOfTestRun(step: []const u8) {
    if (!unsafe { Bun__RunCompiled__envLogAotPhaseTimes() }) return;
    const now_ns = unsafe { Bun__RunCompiled__nanoTimestamp() };
    const start_ns = unsafe { Bun__RunCompiled__startTime() };
    const elapsed_ms: i64 = i64((now_ns - start_ns) / NS_PER_MS); let line = OwnedByteBuffer.init();
    line.append("AOT test run step | "); line.append(step); line.append(" | at "); line.appendI64Decimal(elapsed_ms);
    line.append(" ms");
    printErrLn(line.slice());
}
pub fn logFirstTimeInTestRun(step: []const u8) {
    if (!unsafe { Bun__RunCompiled__envLogAotPhaseTimes() }) return;
    if (g_reached_steps.contains(step)) return;
    g_reached_steps.pushCopy(step);
    logStepOfTestRun(step);
}
pub fn recordPeakRssKb(kilobytes: u64): u64 {
    if (kilobytes > g_peak_before_resets_kb) { g_peak_before_resets_kb = kilobytes; }
    return g_peak_before_resets_kb;
}
pub fn peakOfThisProcessMb(): u32 {
    const before_resets: u64 = if (builtin.os.tag == .windows) 0 else recordPeakRssKb(0) / 1024;
    const proc_mb: u64 = u64(unsafe { Bun__AOT__peakResidentMegabytesOfProcess() });
    const peak: u64 = if (proc_mb > before_resets) proc_mb else before_resets;
    if (peak > u64(U32_MAX_VAL)) return U32_MAX_VAL;
    return u32(peak);
}
pub fn logsAccounts(): bool {
    return unsafe { Bun__RunCompiled__envLogAotPhaseTimes() };
}
pub fn logLargestWorker(reported_mb: u32, exited_mb: u32) {
    if (!unsafe { Bun__RunCompiled__envLogAotPhaseTimes() }) return;
    const proc_mb = unsafe { Bun__AOT__peakResidentMegabytesOfProcess() };
    const is_inherited = usize(exited_mb) <= proc_mb;
    const effective_exited: u32 = if (is_inherited) 0 else exited_mb;
    const peak_mb: u32 = if (reported_mb > effective_exited) reported_mb else effective_exited;
    if (peak_mb > 0) {
        let line = OwnedByteBuffer.init();
        line.append("AOT test run | largest worker or child of a worker | peak ");
        line.appendUsizeDecimal(usize(peak_mb)); line.append(" MB");
        printErrLn(line.slice());
    }
}
pub fn logAccountOfProcess(who: []const u8) {
    if (builtin.os.tag == .windows) return;
    if (!unsafe { Bun__RunCompiled__envLogAotPhaseTimes() }) return;
    let own = RawRusage{ ru_utime: RawTimeval{ tv_sec: 0, tv_usec: 0 }, ru_stime: RawTimeval{ tv_sec: 0, tv_usec: 0 }, ru_maxrss: 0, ru_minflt: 0, ru_majflt: 0, ru_nvcsw: 0, ru_nivcsw: 0 }
    let children = RawRusage{ ru_utime: RawTimeval{ tv_sec: 0, tv_usec: 0 }, ru_stime: RawTimeval{ tv_sec: 0, tv_usec: 0 }, ru_maxrss: 0, ru_minflt: 0, ru_majflt: 0, ru_nvcsw: 0, ru_nivcsw: 0 }
    * = unsafe { Bun__RunCompiled__getrusage(RUSAGE_SELF, &own) };
    * = unsafe { Bun__RunCompiled__getrusage(RUSAGE_CHILDREN, &children) };
    let main_thread = RawTimespec{ tv_sec: 0, tv_nsec: 0 };
    * = unsafe { Bun__RunCompiled__clockGettime(CLOCK_THREAD_CPUTIME_ID, &main_thread) };
    const wall_ms: i64 = i64((unsafe { Bun__RunCompiled__nanoTimestamp() } - unsafe { Bun__RunCompiled__startTime() }) / NS_PER_MS);
    const own_user_ms: i64 = own.ru_utime.tv_sec * 1000 + @divTrunc(own.ru_utime.tv_usec, 1000);
    const own_sys_ms: i64 = own.ru_stime.tv_sec * 1000 + @divTrunc(own.ru_stime.tv_usec, 1000);
    const main_ms: i64 = main_thread.tv_sec * 1000 + @divTrunc(main_thread.tv_nsec, 1_000_000);
    const child_user_ms: i64 = children.ru_utime.tv_sec * 1000 + @divTrunc(children.ru_utime.tv_usec, 1000);
    const child_sys_ms: i64 = children.ru_stime.tv_sec * 1000 + @divTrunc(children.ru_stime.tv_usec, 1000);
    let line = OwnedByteBuffer.init();
    line.append("AOT account | "); line.append(who); line.append(" | wall "); line.appendI64Decimal(wall_ms);
    line.append(" ms | user "); line.appendI64Decimal(own_user_ms);
    line.append(" ms | system "); line.appendI64Decimal(own_sys_ms);
    line.append(" ms | main thread "); line.appendI64Decimal(main_ms);
    line.append(" ms | waited for: user "); line.appendI64Decimal(child_user_ms);
    line.append(" ms | system "); line.appendI64Decimal(child_sys_ms);
    line.append(" ms | minor faults "); line.appendI64Decimal(own.ru_minflt);
    line.append(" | major faults "); line.appendI64Decimal(own.ru_majflt);
    line.append(" | switches of its own will "); line.appendI64Decimal(own.ru_nvcsw);
    line.append(" | against it "); line.appendI64Decimal(own.ru_nivcsw);
    line.append(" | peak "); line.appendUsizeDecimal(usize(peakOfThisProcessMb())); line.append(" MB");
    printErrLn(line.slice());
    unsafe { Bun__RunCompiled__outputFlush(); }
}
fn numberBehindWord(prefix: []const u8): u32? {
    const words = rawToSlice(unsafe { Bun__RunCompiled__envGetDebugAotWords() });
    if (words.len == 0) return null;
    let start_idx: usize = 0;
    while (start_idx <= words.len) {
        let end_idx = words.len;
        if (rel := bytesIndexOfByte(words[start_idx..words.len], ',')) { end_idx = start_idx + rel; }
        const word = words[start_idx..end_idx];
        if (digits := bytesStripPrefix(word, prefix)) { return parseU32Decimal(digits); }
        if (end_idx == words.len) break;
        start_idx = end_idx + 1;
    }
    return null;
}
fn handOver(typed: *OwnedBytesList, own_count: usize, handover: Handover, original_cwd: []const u8): noreturn {
    if (!g_has_handed_on_environment) {
        const loader = unsafe { Bun__RunCompiled__dotenvInstance() };
        if (loader != null) {
            const map = unsafe { Bun__RunCompiled__dotenvMap(loader) };
            handOnEnvironment(map);
        }
    }
    startSecondProcess(typed, own_count, handover, original_cwd);
}
fn decideWhetherToClearTerminal() {
    const keeps_by_default = !unsafe { Bun__RunCompiled__outputEnableAnsiStdout() };
    const loader = unsafe { Bun__RunCompiled__dotenvInstance() };
    let keeps = keeps_by_default;
    if (loader != null) {
        keeps = unsafe { Bun__RunCompiled__dotenvNoClearTerminal(loader, keeps_by_default) };
    } else {
        keeps = unsafe { Bun__RunCompiled__dotenvNoClearScreenCliFlag(keeps_by_default) };
    }
    g_clears_terminal = !keeps;
}
fn exitOrWaitForChange(has_watched: bool): noreturn {
    if (!has_watched) { exitWith(1); }
    decideWhetherToClearTerminal();
    unsafe { Bun__RunCompiled__outputFlush(); }
    unsafe { Bun__RunCompiled__threadParkLoop(); }
}

/// Serializes watched paths, importers, found test files, and builtin names added.
fn writeCheckResult(
    watched_paths: *OwnedBytesList,
    outcome: CompileOutcomeHandle,
    importers_count: usize,
    found_test_files: *FoundTestFiles,
    names_count: usize,
): OwnedByteBuffer {
    watched_paths.sortAndDedup();
    let result = OwnedByteBuffer.init(); let i: usize = 0;
    while (i < watched_paths.count()) : (i += 1) {
        result.append(watched_paths.at(i)); result.push(0);
    }
    result.push(0);
    i = 0;
    while (i < importers_count) : (i += 1) {
        const pair = unsafe { Bun__RunCompiled__outcomeImportersAt(outcome, i) };
        result.append(rawToSlice(pair.first)); result.push(0); result.append(rawToSlice(pair.second)); result.push(0);
    }
    result.push(0); result.appendU32NE(u32(found_test_files.search_count));
    i = 0;
    while (i < found_test_files.paths.count()) : (i += 1) {
        result.append(found_test_files.paths.at(i)); result.push(0);
    }
    result.push(0);
    i = 0;
    while (i < names_count) : (i += 1) {
        const item = unsafe { Bun__RunCompiled__outcomeNamesAddedAt(outcome, i) };
        const name = rawToSlice(item.name);
        result.appendU32NE(item.holder); result.appendU32NE(u32(name.len)); result.append(name);
    }
    return result;
}

// ── Unnamed / Temporary Program File Transport ──

pub fn printFailureAndExit(ctx: ContextDataHandle, failure: CompileFailureHandle): noreturn {
    unsafe { Bun__RunCompiled__ctxPrintFailure(ctx, failure, true); } exitWith(1);
}
pub fn temporaryPath(directory: []const u8): OwnedByteBuffer {
    let name_buf: [64]u8 = undefined;
    const prefix: string = "bun-program";
    const seed = unsafe { Bun__RunCompiled__fastRandom() };
    const name_len = unsafe {
        Bun__RunCompiled__tmpname(prefix.ptr, prefix.len, seed, &name_buf[0], 64)
    }
    let out = OwnedByteBuffer.init();
    out.append(withoutTrailingSep(directory)); out.push('/'); out.append(name_buf[0..name_len]);
    return out;
}
fn createDeletedFile(directory: []const u8): RawFdResult {
    const path = temporaryPath(directory); const flags: u32 = O_RDWR | O_CREAT | O_EXCL | O_CLOEXEC;
    const opened = unsafe { Bun__RunCompiled__openat(path.slice().ptr, path.byteLen(), flags, 0o700) };
    if (!opened.ok) return opened;
    const unlinked = unsafe { Bun__RunCompiled__unlinkat(path.slice().ptr, path.byteLen()) };
    if (!unlinked) {
        * = unsafe { Bun__RunCompiled__closeFd(opened.fd) };
        return RawFdResult{ ok: false, fd: -1, err_handle: null };
    }
    return opened;
}
fn canMapCode(descriptor: FdNative): bool {
    const size = unsafe { Bun__RunCompiled__pageSize() };
    const prot: i32 = PROT_READ | PROT_EXEC;
    if (mapped := OwnedMmap.newMapping(size, prot, MAP_PRIVATE, descriptor, 0)) { * = mapped.byteLen(); return true; }
    return false;
}
fn createSharedMemory(): OwnedFile? {
    if (builtin.os.tag == .freebsd) {
        const res = unsafe { Bun__RunCompiled__freebsdCreateSharedMemory() };
        if (!res.ok) return null;
        return OwnedFile.fromFd(res.fd);
    }
    if (builtin.os.tag == .linux) {
        const shm_dir: string = "/dev/shm"; const res = createDeletedFile(shm_dir);
        if (!res.ok) return null;
        let f = OwnedFile.fromFd(res.fd);
        if (canMapCode(f.handle())) { return move f; }
        return null;
    }
    return null;
}
fn createUnnamedFile(first: ProgramFile, out_err: *SysErrorHandle): UnnamedFileCreated? {
    if (builtin.os.tag == .linux) {
        if (first == .Memfd && unsafe { Bun__RunCompiled__canUseMemfd() }) {
            const res = unsafe { Bun__RunCompiled__memfdCreateExecutable() };
            if (res.ok) {
                return UnnamedFileCreated{ file: OwnedFile.fromFd(res.fd), kind: .Memfd }
            }
            if (res.err_handle != null) {
                unsafe { Bun__RunCompiled__sysErrorDrop(res.err_handle); }
            }
        }
    }
    if (builtin.os.tag == .linux || builtin.os.tag == .freebsd) {
        if (first == .Memfd || first == .SharedMemory) {
            if (shm := createSharedMemory()) {
                return UnnamedFileCreated{ file: move shm, kind: .SharedMemory }
            }
        }
    }
    const tmpdir = rawToSlice(unsafe { Bun__RunCompiled__tmpdirPath() });
    const del = createDeletedFile(tmpdir);
    if (!del.ok) { out_err.* = del.err_handle; return null; }
    return UnnamedFileCreated{ file: OwnedFile.fromFd(del.fd), kind: .Deleted }
}
fn writeToUnnamedFile(parts: []const []const u8, initial_first: ProgramFile): RawFdResult {
    let first = initial_first;
    const override_mode = rawToSlice(unsafe { Bun__RunCompiled__envAotProgramFileMode() });
    if (bytesEqual(override_mode, "shared-memory")) {
        first = .SharedMemory;
    } else if (bytesEqual(override_mode, "deleted")) {
        first = .Deleted;
    }
    let is_last_try = false;
    while (true) {
        let err_h: SysErrorHandle = null; let failed_kind: ProgramFile = .Deleted;
        if (created := createUnnamedFile(first, *err_h)) {
            let created_mut = move created;
            const wr = writeToEmptyFile(created_mut.file.handle(), created_mut.kind, parts);
            if (wr.ok) {
                return RawFdResult{ ok: true, fd: created_mut.file.intoRaw(), err_handle: null };
            }
            err_h = wr.err_handle; failed_kind = created_mut.kind;
        }
        if (is_last_try) {
            return RawFdResult{ ok: false, fd: -1, err_handle: err_h };
        }
        if (err_h != null) {
            unsafe { Bun__RunCompiled__sysErrorDrop(err_h); }
        }
        is_last_try = true;
        if (failed_kind == .Deleted) {
            first = .Memfd;
        } else { first = .Deleted; }
    }
}
fn writeToEmptyFile(descriptor: FdNative, kind: ProgramFile, parts: []const []const u8): RawWriteResult {
    if (builtin.os.tag == .linux) {
        if (copyIntoMappingOfEmptyFile(descriptor, kind, parts)) {
            return RawWriteResult{ ok: true, count: 0, err_handle: null };
        }
    }
    return writeFromPosition(descriptor, 0, parts);
}
fn writeFromPosition(descriptor: FdNative, initial_pos: i64, parts: []const []const u8): RawWriteResult {
    let position = initial_pos; let pi: usize = 0;
    while (pi < parts.len) : (pi += 1) {
        let bytes = parts[pi];
        while (bytes.len > 0) {
            const res = unsafe { Bun__RunCompiled__pwrite(descriptor, bytes.ptr, bytes.len, position) };
            if (!res.ok) return res;
            bytes = bytes[res.count..bytes.len];
            position += i64(res.count);
        }
    }
    return RawWriteResult{ ok: true, count: 0, err_handle: null };
}
pub fn writeProgramOrExit(parts: []const []const u8): WrittenProgram {
    const res = writeToUnnamedFile(parts, .Memfd);
    if (!res.ok) { exitWriteFailed(res.err_handle); }
    let total_len: usize = 0;
    let i: usize = 0; while (i < parts.len) : (i += 1) { total_len += parts[i].len; }
    return WrittenProgram{ descriptor: res.fd, length: total_len }
}
fn copyIntoMappingOfEmptyFile(descriptor: FdNative, kind: ProgramFile, parts: []const []const u8): bool {
    let length: usize = 0;
    let i: usize = 0; while (i < parts.len) : (i += 1) { length += parts[i].len; }
    if (length < MIN_MMAP_COPY_BYTES) return false;
    const use_ftruncate = (kind == .Memfd) && !mayRefuseMemory();
    const has_room = if (use_ftruncate)
        unsafe { Bun__RunCompiled__ftruncate(descriptor, i64(length)) }
    else
        unsafe { Bun__RunCompiled__fallocate(descriptor, 0, i64(length)); }
    if (!has_room) return false;
    const prot: i32 = PROT_READ | PROT_WRITE;
    if (mapped := OwnedMmap.newMapping(length, prot, MAP_SHARED, descriptor, 0)) {
        const base_ptr = mapped.mutPtr();
        if (base_ptr == null) return false;
        let threads = unsafe { Bun__RunCompiled__getThreadCount() };
        if (threads == 0) threads = 1;
        let share = (length + threads - 1) / threads;
        if (share < MIN_BYTES_OF_THREAD) share = MIN_BYTES_OF_THREAD;

        // Count total chunks across all parts
        let total_tasks: usize = 0;
        i = 0;
        while (i < parts.len) : (i += 1) {
            if (parts[i].len > 0) { total_tasks += (parts[i].len + share - 1) / share; }
        }
        if (total_tasks == 0) return true;
        const tasks_ptr = unsafe { Bun__RunCompiled__allocShareArray(total_tasks) };
        if (tasks_ptr == null) return false;
        defer {
            unsafe { Bun__RunCompiled__freeShareArray(tasks_ptr, total_tasks); }
        }
        let task_idx: usize = 0; let dst_off: usize = 0;
        i = 0;
        while (i < parts.len) : (i += 1) {
            const part = parts[i]; let part_off: usize = 0;
            while (part_off < part.len) {
                let chunk_len = part.len - part_off;
                if (chunk_len > share) chunk_len = share;
                if (base_ptr != null && tasks_ptr != null) {
                    const dst_base = base_ptr.?; let arr = tasks_ptr.?;
                    unsafe { arr[task_idx] = RawShareTask{ dst_ptr: dst_base + dst_off, src_ptr: part.ptr + part_off, len: chunk_len }; }
                }
                task_idx += 1;
                dst_off += chunk_len;
                part_off += chunk_len;
            }
        }
        unsafe { Bun__RunCompiled__parallelCopyShares(tasks_ptr, task_idx); }
        return true;
    }
    return false;
}
fn mayRefuseMemory(): bool {
    const mode = unsafe { Bun__RunCompiled__readProcOvercommit() };
    return mode != 0 && mode != 1;
}
fn exitWriteFailed(err_handle: SysErrorHandle): noreturn {
    const err_obj = OwnedSysError.init(err_handle); const name = err_obj.name();
    errGeneric("--aot could not write the compiled program to a temporary file: {}", name); exitWith(1);
}

// ── Second-Process Argument Assembly & Exec/Spawn Handover ──

fn secondProcessArguments(typed: *OwnedBytesList, own_count: usize, handover_flag: []const u8): OwnedBytesList {
    let mode_flag_idx: usize? = null;
    let i: usize = 0; const limit = if (own_count < typed.count()) own_count else typed.count();
    while (i < limit) : (i += 1) {
        const tok = typed.at(i);
        if (bytesEqual(tok, "--aot") || bytesEqual(tok, "--debug-aot")) { mode_flag_idx = i; break; }
    }
    let args = OwnedBytesList.init();
    if (mode_flag_idx == null) { args.pushCopy(handover_flag); }
    i = 0;
    while (i < typed.count()) : (i += 1) {
        let is_mode = false;
        if (idx := mode_flag_idx) { if (idx == i) is_mode = true; }
        if (is_mode) {
            args.pushCopy(handover_flag);
        } else { args.pushCopy(typed.at(i)); }
    }
    return args;
}
fn startSecondProcess(
    typed: *OwnedBytesList,
    own_count: usize,
    handover: Handover,
    original_cwd: []const u8,
): noreturn {
    if (builtin.os.tag == .windows) {
        startSecondProcessWindows(typed, own_count, handover, original_cwd);
    } else { startSecondProcessUnix(typed, own_count, handover, original_cwd); }
}
fn startSecondProcessUnix(
    typed: *OwnedBytesList,
    own_count: usize,
    handover: Handover,
    original_cwd: []const u8,
): noreturn {
    let has_descriptor = false; let descriptor: FdNative = -1;
    if (handover.program.kind == .Bytes) {
        const parts: [2][]const u8 = [ handover.program.bytes, handover.bytes_after ];
        const res = writeToUnnamedFile(parts[0..2], .Memfd);
        if (!res.ok) exitWriteFailed(res.err_handle);
        has_descriptor = true; descriptor = res.fd;
    } else if (handover.program.kind == .Written) {
        const parts: [1][]const u8 = [ handover.bytes_after ];
        const wr = writeFromPosition(
            handover.program.written.descriptor,
            i64(handover.program.written.length),
            parts[0..1],
        );
        if (!wr.ok) exitWriteFailed(wr.err_handle);
        has_descriptor = true; descriptor = handover.program.written.descriptor;
    }
    let flag_buf = OwnedByteBuffer.init();
    flag_buf.append(handover.flag.prefix());
    if (has_descriptor) {
        flag_buf.appendI64Decimal(i64(descriptor));
    } else { flag_buf.append(NO_DESCRIPTOR); }
    let args = secondProcessArguments(typed, own_count, flag_buf.slice()); let arg_slices = buildArgSlices(*args);
    if (original_cwd.len > 0) {
        const chdir_err = unsafe { Bun__RunCompiled__chdir(original_cwd.ptr, original_cwd.len) };
        if (chdir_err != null) {
            const err_obj = OwnedSysError.init(chdir_err); const err_name = err_obj.name();
            errGeneric("--aot could not start bun again: {}", err_name); exitWith(1);
        }
    }
    unsafe { Bun__RunCompiled__outputFlush(); }
    const errno_val = unsafe {
        Bun__RunCompiled__execSelf(arg_slices.ptr, arg_slices.len, has_descriptor, descriptor)
    }
    let err_num = OwnedByteBuffer.init();
    err_num.appendI64Decimal(i64(errno_val));
    const fmt: string = "--aot could not start bun again: errno {}";
    unsafe { Bun__RunCompiled__outputErrGeneric(fmt.ptr, fmt.len, err_num.slice().ptr, err_num.byteLen()); }
    exitWith(1);
}
fn startSecondProcessWindows(
    typed: *OwnedBytesList,
    own_count: usize,
    handover: Handover,
    original_cwd: []const u8,
): noreturn {
    if (handover.program.kind != .Bytes) {
        let flag_buf = OwnedByteBuffer.init();
        flag_buf.append(handover.flag.prefix()); flag_buf.append(NO_DESCRIPTOR);
        let args = secondProcessArguments(typed, own_count, flag_buf.slice());
        let arg_slices = buildArgSlices(*args);
        unsafe { Bun__RunCompiled__outputFlush(); }
        const code = unsafe {
            Bun__RunCompiled__runSecondProcessWindows(
                arg_slices.ptr,
                arg_slices.len,
                original_cwd.ptr,
                original_cwd.len,
            )
        }
        exitWith(code);
    }
    const tmpdir = rawToSlice(unsafe { Bun__RunCompiled__tmpdirPath() });
    const path = temporaryPath(tmpdir);
    const tmp_handle = unsafe {
        Bun__RunCompiled__tmpfileCreateWindows(
            path.slice().ptr,
            path.byteLen(),
            handover.program.bytes.ptr,
            handover.program.bytes.len,
            handover.bytes_after.ptr,
            handover.bytes_after.len,
        )
    }
    if (tmp_handle == null) { exitWriteFailed(null); }
    let tmp = OwnedTmpfile.init(tmp_handle); const fd = tmp.fd();
    * = unsafe { Bun__RunCompiled__makeInheritableWindows(fd) };
    let flag_buf = OwnedByteBuffer.init();
    flag_buf.append(handover.flag.prefix()); flag_buf.appendI64Decimal(i64(fd));
    let args = secondProcessArguments(typed, own_count, flag_buf.slice()); let arg_slices = buildArgSlices(*args);
    unsafe { Bun__RunCompiled__outputFlush(); }
    const exit_code = unsafe {
        Bun__RunCompiled__runSecondProcessWindows(arg_slices.ptr, arg_slices.len, original_cwd.ptr, original_cwd.len)
    }
    drop(tmp);
    exitWith(exit_code);
}

// ── Descriptor Parsing, Program File Loading & Launcher Generation ──

fn parseDescriptor(text: []const u8): FdNative? {
    if (text.len == 0) return null;
    let i: usize = 0; while (i < text.len) : (i += 1) { if (!isAsciiDigit(text[i])) return null; }
    return parseI32Decimal(text);
}
pub fn useGraphDescriptor(text: []const u8) {
    if (unsafe { Bun__RunCompiled__graphGetRef() } != null) return;
    if (descriptor := parseDescriptor(text)) {
        const res = unsafe { Bun__RunCompiled__graphFromDescriptor(descriptor) };
        if (res.ok) {
            g_is_from_descriptor = true;
            if (!g_has_graph_descriptor) { g_has_graph_descriptor = true; g_graph_descriptor = descriptor; }
            const after_raw = unsafe { Bun__RunCompiled__graphReadAfter(descriptor) };
            const after = OwnedByteBuffer.fromRaw(after_raw);
            rememberCheckResult(after.slice());
            return;
        }
        let failure_name: []const u8 = "empty";
        let err_obj = OwnedSysError.init(res.err_handle);
        if (res.err_handle != null) { failure_name = err_obj.name(); }
        errGeneric("--aot-graph-fd: the compiled program could not be read ({})", failure_name); exitWith(1);
    }
    const fmt: string = "--aot-graph-fd: \"{}\" is not a file descriptor";
    unsafe { Bun__RunCompiled__outputErrGeneric(fmt.ptr, fmt.len, text.ptr, text.len); } exitWith(1);
}
pub fn writesProgramAlone(): bool {
    if (builtin.os.tag == .windows) return false;
    if (unsafe { Bun__RunCompiled__isLockedEnvironment() }) return false;
    return unsafe { Bun__RunCompiled__envHasInternalTestingFlag() }
        && unsafe { Bun__RunCompiled__envAotWritesProgramAlone() };
}
pub fn launcherOfProgramFile(): OwnedByteBuffer {
    const exe_raw = unsafe { Bun__RunCompiled__selfExePath() };
    let bun_path = rawToSlice(exe_raw);
    if (bun_path.len == 0) bun_path = "bun";
    const word = toShellWord(bun_path); let out = OwnedByteBuffer.init();
    out.append("#!/bin/sh\ncase \"$0\" in /*) file=\"$0\";; *) file=\"$PWD/$0\";; esac\n");
    out.append("export BUN_FEATURE_FLAG_INTERNAL_FOR_TESTING=\"${BUN_FEATURE_FLAG_INTERNAL_FOR_TESTING-launcher}\"\n");
    out.append("exec "); out.append(word.slice());
    out.append(" --aot-program-file=\"$file\" --aot-program-argv0=\"$0\" \"$@\"\n");
    return out;
}
fn toShellWord(text: []const u8): OwnedByteBuffer {
    let all_plain = true; let i: usize = 0;
    while (i < text.len) : (i += 1) {
        const b = text[i];
        const plain = isAsciiAlnum(b)
            || b == '-'
            || b == '.'
            || b == '/'
            || b == ':'
            || b == '_'
            || (b == '\\' && builtin.os.tag == .windows);
        if (!plain) { all_plain = false; break; }
    }
    if (all_plain) { return OwnedByteBuffer.fromSlice(text); }
    let out = OwnedByteBuffer.init();
    if (builtin.os.tag == .windows) { out.push('"'); out.append(text); out.push('"'); return out; }
    out.push('\'');
    i = 0;
    while (i < text.len) : (i += 1) {
        if (text[i] == '\'') {
            out.append("'\\''");
        } else { out.push(text[i]); }
    }
    out.push('\'');
    return out;
}
pub fn commandThatRunsProgramFile(outfile: []const u8): OwnedByteBuffer {
    const exe_raw = unsafe { Bun__RunCompiled__selfExePath() };
    let this_bun = rawToSlice(exe_raw);
    if (this_bun.len == 0) this_bun = "bun";
    const path_env = rawToSlice(unsafe { Bun__RunCompiled__envGetPath() });
    const found_raw = unsafe { Bun__RunCompiled__whichBun(path_env.ptr, path_env.len) };
    const found = OwnedByteBuffer.fromRaw(found_raw); let on_path_real = OwnedByteBuffer.init();
    if (!found.isEmpty()) {
        const rp = unsafe { Bun__RunCompiled__realpath(found.slice().ptr, found.byteLen()) };
        on_path_real = OwnedByteBuffer.fromRaw(rp);
    }
    const bun_cmd: []const u8 = if (bytesEqual(on_path_real.slice(), this_bun)) "bun" else this_bun;
    const trimmed_out = withoutTrailingSep(outfile);
    const out_real_raw = unsafe { Bun__RunCompiled__realpath(trimmed_out.ptr, trimmed_out.len) };
    const out_real = OwnedByteBuffer.fromRaw(out_real_raw);
    const effective_out: []const u8 = if (!out_real.isEmpty()) out_real.slice() else trimmed_out;
    const w_bun = toShellWord(bun_cmd); const w_flag = toShellWord(PROGRAM_FILE_FLAG);
    const w_path = toShellWord(effective_out); let cmd = OwnedByteBuffer.init();
    if (builtin.os.tag != .windows && unsafe { Bun__RunCompiled__envBunBeBun() }) {
        cmd.append("BUN_BE_BUN=1 ");
    }
    cmd.append(w_bun.slice()); cmd.push(' '); cmd.append(w_flag.slice()); cmd.push(' ');
    cmd.append(w_path.slice());
    return cmd;
}
pub fn hasProgramFileFlag(): bool {
    const idx = 1 + unsafe { Bun__RunCompiled__bunOptionsArgc() };
    const total = unsafe { Bun__RunCompiled__argvLen() };
    if (idx >= total) return false;
    const first = rawToSlice(unsafe { Bun__RunCompiled__argvAt(idx) });
    if (rest := bytesStripPrefix(first, PROGRAM_FILE_FLAG)) { return rest.len == 0 || rest[0] == '='; }
    return false;
}

/// Allocates nothing: queried before allocator startup.
pub export fn Bun__sizeOfProgramFile(argc: i32, argv: ([*](([*:0]const u8!)?)!)?): usize {
    if (argc < 2) return 0;
    const list = argv ?? return 0;
    const first_ptr = unsafe { list[1] } ?? return 0;
    const first_slice = unsafe { std.mem.span(first_ptr) };
    if (rest := bytesStripPrefix(first_slice, PROGRAM_FILE_FLAG)) {
        if (rest.len > 0 && rest[0] == '=') {
            const path_slice = rest[1..rest.len];
            const st = std.fs.cwd().statFile(path_slice) catch return 0;
            return usize(st.size);
        }
        if (rest.len == 0 && argc >= 3) {
            if (second_ptr := unsafe { list[2] }) {
                const path_slice = unsafe { std.mem.span(second_ptr) };
                const st = std.fs.cwd().statFile(path_slice) catch return 0;
                return usize(st.size);
            }
        }
    }
    return 0;
}
fn exitForUnreadableProgramFile(path: []const u8, err_name: []const u8): noreturn {
    const msg: string = "could not read the program file {}";
    unsafe { Bun__RunCompiled__outputErrWithName(err_name.ptr, err_name.len, msg.ptr, msg.len, path.ptr, path.len); }
    exitWith(1);
}
fn exitForDamagedProgramFile(path: []const u8): noreturn {
    errGeneric("{} is not a program file, or a part of it is missing", path);
    const note: string = "bun compile --no-compile-runtime writes program files";
    unsafe { Bun__RunCompiled__outputNote(note.ptr, note.len); } exitWith(1);
}

pub struct OpenedProgramFile {
    file: OwnedFile,
    trailer: RawTrailer,
    ~init() {
        _.file.~init();
    }
}
fn openProgramFile(path: []const u8): OpenedProgramFile {
    const flags: u32 = O_RDONLY | O_CLOEXEC | O_NONBLOCK;
    const opened = unsafe { Bun__RunCompiled__openat(path.ptr, path.len, flags, 0) };
    if (!opened.ok) {
        const err_obj = OwnedSysError.init(opened.err_handle);
        exitForUnreadableProgramFile(path, err_obj.name());
    }
    let file = OwnedFile.fromFd(opened.fd);
    let trailer = RawTrailer{
        identity_of_bun: [0; 32],
        build_id: [0; 32],
        name_ptr: null,
        name_len: 0,
        start_kind: 0,
        has_start: false,
    }
    const tr_status = unsafe { Bun__RunCompiled__trailerRead(file.handle(), &trailer) };
    if (tr_status == 0) { exitForDamagedProgramFile(path); }
    if (tr_status < 0) { exitForUnreadableProgramFile(path, "IOError"); }
    let identity: [32]u8 = [0; 32];
    const id_err = rawToSlice(unsafe { Bun__RunCompiled__findProcessIdentity(&identity[0]) });
    if (id_err.len > 0) {
        errGeneric("--aot-program-file: {}", id_err); exitWith(1);
    }
    if (!bytesEqual(identity[0..32], trailer.identity_of_bun[0..32])) {
        let of_file: [64]u8 = undefined;
        let of_this: [64]u8 = undefined;
        * = writeHex32(trailer.identity_of_bun, of_file[0..64]);
        * = writeHex32(identity, of_this[0..64]);
        let msg = OwnedByteBuffer.init();
        msg.append("\""); msg.append(path); msg.append("\" was compiled by another build of Bun\n  compiled by  ");
        msg.append(rawToSlice(RawSlice{ ptr: trailer.name_ptr, len: trailer.name_len })); msg.append(" [");
        msg.append(of_file[0..8]); msg.append("]\n  started by   ");
        msg.append(rawToSlice(unsafe { Bun__RunCompiled__nameOfThisBun() })); msg.append(" [");
        msg.append(of_this[0..8]); msg.append("]");
        unsafe { Bun__RunCompiled__outputErrGeneric(msg.slice().ptr, msg.byteLen(), null, 0); }
        const note: string = "run it with the bun that compiled it, or compile it again";
        unsafe { Bun__RunCompiled__outputNote(note.ptr, note.len); } exitWith(1);
    }
    return OpenedProgramFile{ file: move file, trailer: trailer }
}
pub fn loadProgramFile(): *!? {
    if (unsafe { Bun__RunCompiled__isHardenedBuild() }) {
        errGeneric0("--aot-program-file is not available in this build of Bun. It only runs compiled code that is part of an executable"); exitWith(1);
    }
    if (unsafe { Bun__RunCompiled__isTrimmedBuild() }) {
        errGeneric0("--aot-program-file needs the whole runtime, and --trim removed parts of this executable. Run bun instead"); exitWith(1);
    }
    const total = unsafe { Bun__RunCompiled__argvLen() };
    const place = 1 + unsafe { Bun__RunCompiled__bunOptionsArgc() };
    let argv = OwnedBytesList.init(); let i: usize = 0;
    while (i < total) : (i += 1) {
        argv.pushCopy(rawToSlice(unsafe { Bun__RunCompiled__argvAt(i) }));
    }
    let path_buf = OwnedByteBuffer.init(); let next_idx = place + 1;
    if (place < argv.count()) {
        const flag_arg = argv.at(place);
        if (rest := bytesStripPrefix(flag_arg, PROGRAM_FILE_FLAG)) {
            if (rest.len > 0 && rest[0] == '=') {
                path_buf.append(rest[1..rest.len]);
            } else if (place + 1 < argv.count()) { path_buf.append(argv.at(place + 1)); next_idx = place + 2; }
        }
    }
    if (path_buf.isEmpty()) { errGeneric0("--aot-program-file requires a path"); exitWith(1); }
    let opened = openProgramFile(path_buf.slice());
    if (!opened.trailer.has_start) { exitForDamagedProgramFile(path_buf.slice()); }
    const start_kind = opened.trailer.start_kind;
    let real_path = OwnedByteBuffer.fromRaw(unsafe { Bun__RunCompiled__getFdPath(opened.file.handle()) });
    if (real_path.isEmpty()) {
        const cwd = OwnedByteBuffer.fromRaw(unsafe { Bun__RunCompiled__getcwd() });
        const resolved = unsafe {
            Bun__RunCompiled__pathResolve2(
                cwd.slice().ptr,
                cwd.byteLen(),
                path_buf.slice().ptr,
                path_buf.byteLen(),
            )
        }
        real_path = OwnedByteBuffer.fromRaw(resolved);
    }
    const is_bun = unsafe { Bun__RunCompiled__envBunBeBun() };
    if (builtin.os.tag != .windows) {
        unsafe { Bun__RunCompiled__watchProgramFile(opened.file.handle(), path_buf.slice().ptr, path_buf.byteLen()); }
    }
    let graph_handle: GraphHandle = null;
    if (!(start_kind == PROGRAM_START_BY_LAUNCHER && is_bun)) {
        const offset = unsafe { Bun__RunCompiled__offsetOfGraph(start_kind) };
        const raw_fd = opened.file.intoRaw();
        graph_handle = unsafe { Bun__RunCompiled__graphFromDescriptorAt(raw_fd, offset) };
        if (graph_handle == null) { exitForDamagedProgramFile(path_buf.slice()); }
        unsafe { Bun__RunCompiled__setNameOfProgramFile(&opened.trailer.build_id[0]); }
    }
    const has_launcher = start_kind == PROGRAM_START_BY_LAUNCHER; let new_argv = OwnedBytesList.init();
    let argv0_override = OwnedByteBuffer.init();
    if (has_launcher) {
        if (next_idx < argv.count()) {
            if (typed_argv0 := bytesStripPrefix(argv.at(next_idx), AOT_PROGRAM_ARGV0_PREFIX)) {
                argv0_override.append(typed_argv0);
                next_idx += 1;
            }
        }
        if (argv0_override.isEmpty()) { argv0_override.append(real_path.slice()); }
        new_argv.pushCopy(argv0_override.slice());
    } else if (argv.count() > 0) {
        new_argv.pushCopy(argv.at(0));
    }
    i = 1;
    while (i < place && i < argv.count()) : (i += 1) { new_argv.pushCopy(argv.at(i)); }
    i = next_idx;
    while (i < argv.count()) : (i += 1) { new_argv.pushCopy(argv.at(i)); }
    let slices = buildArgSlices(*new_argv);
    unsafe { Bun__RunCompiled__setArgv(slices.ptr, slices.len); }
    if (builtin.os.tag != .windows && !unsafe { Bun__RunCompiled__isLockedEnvironment() } && has_launcher) {
        unsafe { Bun__RunCompiled__stripLauncherEnvVar(); }
    }
    unsafe { Bun__RunCompiled__setFileInPlaceOfExecutable(real_path.slice().ptr, real_path.byteLen(), start_kind); }
    return graph_handle;
}

// ── Graph Queries & Check Result Deserialization ──

pub fn graph(): *!? {
    if (!runsCompiledCode()) return null;
    return unsafe { Bun__RunCompiled__graphGetRef() };
}
pub fn graphDescriptor(): FdNative? { if (!g_has_graph_descriptor) return null; return g_graph_descriptor; }
pub fn graphFlagOfTestWorker(): OwnedByteBuffer? {
    if (descriptor := graphDescriptor()) {
        let out = OwnedByteBuffer.init();
        out.append(HandoverFlag.Graph.prefix());
        if (builtin.os.tag == .windows) {
            out.appendUsizeDecimal(usize(descriptor));
        } else { out.append("4"); }
        return out;
    }
    return null;
}
pub fn markActivatedFromDescriptor(fd: FdNative) {
    g_is_from_descriptor = true;
    g_has_graph_descriptor = true;
    g_graph_descriptor = fd;
}
pub fn runsCompiledCode(): bool { return g_is_from_descriptor; }
pub fn testFilesShareGlobal(ctx: ContextDataHandle): bool {
    return unsafe { Bun__RunCompiled__ctxIsIsolateModules(ctx) } && !runsCompiledCode();
}
pub fn useCheckResult(text: []const u8) {
    g_is_checked = true;
    unsafe { Bun__RunCompiled__replaceRestartArgChecked(); }
    if (bytesEqual(text, NO_DESCRIPTOR)) return;
    if (descriptor := parseDescriptor(text)) {
        if (list := readWholeFile(descriptor)) { rememberCheckResult(list.slice()); return; }
    }
    const fmt: string = "--aot-checked: \"{}\" is not a file descriptor";
    unsafe { Bun__RunCompiled__outputErrGeneric(fmt.ptr, fmt.len, text.ptr, text.len); } exitWith(1);
}

pub struct CheckResultReader {
    rest: []const u8,
    static fn init(bytes: []const u8): CheckResultReader {
        return CheckResultReader{ rest: bytes };
    }
    fn takeNumber(*_): u32? {
        if (_.rest.len < 4) return null;
        let raw: [4]u8 = [ _.rest[0], _.rest[1], _.rest[2], _.rest[3] ];
        _.rest = _.rest[4.._.rest.len];
        const val = @as(u32, @bitCast(raw)); return val;
    }
    fn takePaths(*_): OwnedBytesList {
        let paths = OwnedBytesList.init();
        while (true) {
            if (end := bytesIndexOfByte(_.rest, 0)) {
                const path = _.rest[0..end];
                _.rest = _.rest[end + 1.._.rest.len];
                if (path.len == 0) break;
                paths.pushCopy(path);
            } else { break; }
        }
        return paths;
    }
    fn takeBytes(*_, length: usize): ([]const u8)? {
        if (_.rest.len < length) return null;
        const chunk = _.rest[0..length];
        _.rest = _.rest[length.._.rest.len];
        return chunk;
    }
}
fn rememberCheckResult(result: []const u8) {
    let reader = CheckResultReader.init(result); let files = reader.takePaths();
    if (!g_files_of_check_set) { g_files_of_check = move files; g_files_of_check_set = true; }
    const importers_flat = reader.takePaths();
    if (!g_importers_set) {
        let pairs = OwnedBytesPairList.init(); let i: usize = 0;
        while (i + 1 < importers_flat.count()) : (i += 2) { pairs.pushPair(importers_flat.at(i), importers_flat.at(i + 1)); }
        g_importers = move pairs; g_importers_set = true;
    }
    if (search_count := reader.takeNumber()) {
        let test_paths = reader.takePaths();
        if (!test_paths.isEmpty() && !g_found_test_files_set) {
            g_found_test_files = FoundTestFiles{ paths: move test_paths, search_count: usize(search_count) }
            g_found_test_files_set = true;
        }
    }
    while (true) {
        const holder = reader.takeNumber() ?? break; const length = reader.takeNumber() ?? break;
        if (name := reader.takeBytes(usize(length))) {
            unsafe { Bun__AOT__openNameWithoutImage(holder, name.ptr, name.len); }
        } else { break; }
    }
}
pub fn watchFilesOfCheck(vm: VirtualMachineHandle) {
    if (!g_files_of_check_set) return;
    let i: usize = 0;
    while (i < g_files_of_check.count()) : (i += 1) {
        const p = g_files_of_check.at(i);
        unsafe { Bun__RunCompiled__vmAddToWatcher(vm, p.ptr, p.len); }
    }
}
fn readWholeFile(descriptor: FdNative): OwnedByteBuffer? {
    let bytes = OwnedByteBuffer.init();
    let chunk: [4096]u8 = undefined;
    while (true) {
        const res = unsafe {
            Bun__RunCompiled__pread(descriptor, &chunk[0], 4096, i64(bytes.byteLen()))
        }
        if (!res.ok) {
            if (res.err_handle != null) {
                unsafe { Bun__RunCompiled__sysErrorDrop(res.err_handle); }
            }
            return null;
        }
        if (res.count == 0) break;
        bytes.append(chunk[0..res.count]);
    }
    if (!unsafe { Bun__RunCompiled__closeFd(descriptor) }) {
        return null;
    }
    return bytes;
}
pub fn isChecked(): bool { return g_is_checked; }

// ── Refused Changes & C-ABI Hooks for BunCompiledModules.cpp ──

pub fn listRefusedChanges() {
    if (runsCompiledCode()) {
        unsafe { Bun__AOT__listRefusedChanges(); }
    }
}
pub fn willRunTestFile(title: []const u8) {
    if (runsCompiledCode()) {
        g_running_test_file.clear();
        g_running_test_file.append(title);
        g_newest_refusal_of_running_test.clear();
    }
}
pub fn refusedChanges(): OwnedBytesList {
    g_files_run_from_source.clear();
    g_files_that_kept_run.clear();
    return g_refused_changes.takeAll();
}
fn bunStringToOwnedUtf8(handle: BunStringHandle): OwnedByteBuffer {
    const raw_ptr = handle ?? return OwnedByteBuffer.init();
    const s_ptr: *const bun.String! = unsafe { @ptrCast(@alignCast(raw_ptr)) };
    const utf8 = unsafe { s_ptr.toUTF8(std.heap.c_allocator) };
    defer utf8.deinit();
    return OwnedByteBuffer.fromSlice(utf8.slice());
}
fn pathFromFileUrlHandle(handle: BunStringHandle): OwnedByteBuffer {
    const raw_ptr = handle ?? return OwnedByteBuffer.init();
    const s_ptr: *const bun.String! = unsafe { @ptrCast(@alignCast(raw_ptr)) };
    let path_str = unsafe { bun.jsc.URL.pathFromFileURL(s_ptr.*) };
    defer path_str.deref();
    const utf8 = path_str.toUTF8(std.heap.c_allocator);
    defer utf8.deinit();
    return OwnedByteBuffer.fromSlice(utf8.slice());
}
pub fn setTestFilesRunAgain(val: bool) { g_test_files_run_again = val; }
pub export fn Bun__AOT__runsTestFilesAgain(): bool { return g_test_files_run_again; }
pub export fn Bun__AOT__isBetweenLoadOfTestFileAndItsCallbacks(global: JSGlobalObjectHandle): bool {
    * = global;
    return false;
}
pub export fn Bun__AOT__hasImmediatesYetToRun(global: JSGlobalObjectHandle): bool {
    const g_ptr = global ?? return false;
    const g: *bun.jsc.JSGlobalObject! = unsafe { @ptrCast(@alignCast(g_ptr)) };
    const vm = unsafe { g.bunVM() };
    return vm.event_loop.immediate_tasks.items.len > 0 || vm.event_loop.next_immediate_tasks.items.len > 0;
}
pub export fn Bun__AOT__transpilerJobsScheduled(global: JSGlobalObjectHandle): u64 {
    * = global;
    return 0;
}
pub export fn Bun__AOT__transpilerJobsCompleted(global: JSGlobalObjectHandle): u64 {
    * = global;
    return 0;
}
pub export fn Bun__AOT__recordRefusedChange(
    refusal: BunStringHandle,
    source_url: BunStringHandle,
    line: u32,
    column: u32,
) {
    const said = bunStringToOwnedUtf8(refusal);
    const said_s = said.slice();
    if (file_and_why := bytesStripPrefix(said_s, RAN_FROM_SOURCE)) {
        addNoteOnFile(RAN_FROM_SOURCE, file_and_why);
        return;
    }
    if (file_and_why := bytesStripPrefix(said_s, RAN_MORE_OFTEN)) {
        addNoteOnFile(RAN_MORE_OFTEN, file_and_why);
        return;
    }
    if (quoted := bytesStripPrefix(said_s, KEPT_RUN)) {
        if (quoted.len >= 2) { addFileThatKeptItsRun(quoted[1..quoted.len - 1]); }
        return;
    }
    const src = bunStringToOwnedUtf8(source_url);
    let out = OwnedByteBuffer.init();
    out.append(said_s);
    if (bytesHasPrefix(src.slice(), "file://")) {
        const url_path = pathFromFileUrlHandle(source_url);
        const rel = pathBelowProjectBytes(url_path.slice());
        out.append(", in code from a string, in "); out.append(rel.slice());
    } else {
        const rel = pathBelowProjectBytes(src.slice());
        out.append(", at "); out.append(rel.slice()); out.push(':'); out.appendUsizeDecimal(usize(line));
        out.push(':'); out.appendUsizeDecimal(usize(column));
    }
    addRefusalOfRunningTestFile(out.slice());
}
fn addNoteOnFile(kind: []const u8, file_and_why: []const u8) {
    const end = bytesIndexOf(file_and_why, "': ") ?? return;
    if (end < 1) return;
    const rel = pathBelowProjectBytes(file_and_why[1..end]); let line = OwnedByteBuffer.init();
    line.append(kind); line.append(rel.slice());
    line.append(file_and_why[end + 1..file_and_why.len]); line.append(", while ");
    line.append(g_running_test_file.slice()); line.append(" ran");
    addRefusedChange(line.slice());
}
fn addFileThatKeptItsRun(path: []const u8) {
    const rel = pathBelowProjectBytes(path); let line = OwnedByteBuffer.init();
    line.append(KEPT_RUN); line.append(rel.slice()); line.append(", while "); line.append(g_running_test_file.slice());
    line.append(" ran");
    addRefusedChange(line.slice());
}
fn fileThatKeptItsRun(line: []const u8): ([]const u8)? {
    const rest = bytesStripPrefix(line, KEPT_RUN) ?? return null;
    const idx = bytesIndexOf(rest, ", while ") ?? return null; return rest[0..idx];
}
fn fileRunFromSource(line: []const u8): ([]const u8)? {
    const rest = bytesStripPrefix(line, RAN_FROM_SOURCE) ?? return null;
    const idx = bytesIndexOf(rest, ": ") ?? return null; const path = rest[0..idx];
    if (q := bytesIndexOfByte(path, '?')) { return path[0..q]; }
    return path;
}
fn addRefusalOfRunningTestFile(refusal: []const u8) {
    let line = OwnedByteBuffer.init();
    line.append(refusal); line.append(", while "); line.append(g_running_test_file.slice()); line.append(" ran");
    addRefusedChange(line.slice());
    if (!bytesHasPrefix(refusal, LOADED_ADDON)) {
        g_newest_refusal_of_running_test.clear();
        g_newest_refusal_of_running_test.append(refusal);
    }
}
pub fn writeNoteOnRefusal(writer: WriterHandle) {
    if (!runsCompiledCode()) return;
    const refusal = g_newest_refusal_of_running_test.slice();
    if (refusal.len == 0) return;
    let what: []const u8 = "--aot refused a write to a read-only built-in";
    let body: []const u8 = refusal;
    let way_out: []const u8 = "";
    if (bytesHasPrefix(refusal, REFUSED_LOAD)) {
        what = "--aot refused to load code that wasn't compiled"; way_out = ", or add --aot-allow-code-from-disk";
    } else if (bytesHasPrefix(refusal, UNREACHED_FILE)) {
        what = "--aot refused a computed path that the build didn't see";
    } else if (name := bytesStripPrefix(refusal, MISSING_EXPORT)) {
        what = "code from disk imported a name that the build left out"; body = name;
    }
    const ansi = unsafe { Bun__RunCompiled__outputEnableAnsiStderr() };
    unsafe { Bun__RunCompiled__writePretty(writer, ansi, what.ptr, what.len, body.ptr, body.len, way_out.ptr, way_out.len); }
}
pub fn findWhyAskersAreOfProduct(refusals: *OwnedBytesList): OwnedBytesPairList {
    const top_raw_str: []const u8 = if (bun.fs.FileSystem.instance_loaded) bun.fs.FileSystem.instance.top_level_dir else "";
    const top = withoutTrailingSep(top_raw_str); let askers = OwnedBytesList.init();
    let i: usize = 0;
    while (i < refusals.count()) : (i += 1) {
        const refusal = refusals.at(i);
        if (at_idx := bytesIndexOf(refusal, "', at ")) {
            const after_at = refusal[at_idx + 6..refusal.len];
            if (while_idx := bytesIndexOf(after_at, ", while ")) {
                const place = after_at[0..while_idx];
                // Strip last two ":<line>:<col>" segments
                let colons: usize = 0; let cut_pos: usize = place.len;
                let pos: usize = place.len;
                while (pos > 0) {
                    pos -= 1;
                    if (place[pos] == ':') {
                        colons += 1;
                        if (colons == 2) { cut_pos = pos; break; }
                    }
                }
                if (colons == 2) { askers.pushCopy(place[0..cut_pos]); }
            }
        }
    }
    askers.sortAndDedup();
    let result = OwnedBytesPairList.init();
    if (!g_importers_set) return result;
    i = 0;
    while (i < askers.count()) : (i += 1) {
        const asker = askers.at(i); let full_path = OwnedByteBuffer.init();
        full_path.append(top);
        full_path.push('/');
        full_path.append(asker);
        if (importer := g_importers.findImporter(full_path.slice())) {
            if (stripped := stripPathPrefix(importer, top)) {
                const portable = OwnedByteBuffer.fromSlice(stripped);
                result.pushPair(asker, portable.slice());
            }
        }
    }
    return result;
}
fn pathBelowProjectBytes(path: []const u8): OwnedByteBuffer {
    if (!bun.fs.FileSystem.instance_loaded) return OwnedByteBuffer.fromSlice(path);
    const project = bun.fs.FileSystem.instance.top_level_dir;
    const rel = bun.path.relativePlatform(project, path, .posix, false);
    return OwnedByteBuffer.fromSlice(rel);
}
pub export fn Bun__AOT__recordMissingExport(name: BunStringHandle, exporter: BunStringHandle, importer: BunStringHandle) {
    const name_buf = bunStringToOwnedUtf8(name);
    const exp_buf = bunStringToOwnedUtf8(exporter);
    const imp_buf = bunStringToOwnedUtf8(importer);
    const exp_rel = pathBelowProjectBytes(exp_buf.slice()); const imp_rel = pathBelowProjectBytes(imp_buf.slice());
    let out = OwnedByteBuffer.init();
    out.append(MISSING_EXPORT); out.push('\''); out.append(name_buf.slice()); out.append("' in ");
    out.append(exp_rel.slice()); out.append(", asked for by "); out.append(imp_rel.slice());
    addRefusalOfRunningTestFile(out.slice());
}
pub fn addRefusedChange(line: []const u8) {
    if (file := fileRunFromSource(line)) {
        if (!g_files_run_from_source.contains(file)) {
            g_files_run_from_source.pushCopy(file);
            g_refused_changes.pushCopy(line);
        }
        return;
    }
    if (file := fileThatKeptItsRun(line)) {
        if (!g_files_that_kept_run.contains(file)) {
            g_files_that_kept_run.pushCopy(file);
            g_refused_changes.pushCopy(line);
        }
        return;
    }
    const special_count = g_files_run_from_source.count() + g_files_that_kept_run.count();
    const listed: usize = if (g_refused_changes.count() > special_count)
        g_refused_changes.count() - special_count
    else
        0;
    if (listed < MAX_LISTED_REFUSED_CHANGES && !g_refused_changes.contains(line)) { g_refused_changes.pushCopy(line); }
}

// ── Environment Handoff & Crash Report Decoding ──

pub fn isSecondProcess(): bool { return runsCompiledCode() || isChecked(); }
pub fn noteEnvironmentFiles(paths: []const []const u8) {
    if (builtin.os.tag == .windows) return;
    let all_regular = true; let i: usize = 0;
    while (i < paths.len) : (i += 1) {
        if (!unsafe { Bun__RunCompiled__isRegularFile(paths[i].ptr, paths[i].len) }) {
            all_regular = false;
            break;
        }
    }
    g_names_env_file_that_is_no_file = !all_regular;
}
pub fn hasEnvironmentOfFirstProcess(): bool { return isSecondProcess() && g_names_env_file_that_is_no_file; }
pub fn readNoEnvironmentFileAgain(ctx: ContextDataHandle) {
    if (hasEnvironmentOfFirstProcess()) {
        unsafe { Bun__RunCompiled__ctxClearEnvFiles(ctx); }
    }
}
pub fn handOnEnvironment(map: DotEnvMapHandle) {
    g_has_handed_on_environment = true;
    if (builtin.os.tag == .windows) return;
    if (g_names_env_file_that_is_no_file && map != null) {
        unsafe { Bun__RunCompiled__dotenvHandOnToEnviron(map); }
    }
}
pub fn printBuildIdAndExit(): noreturn {
    let id: [32]u8 = [0; 32];
    if (!unsafe { Bun__RunCompiled__getBuildId(&id[0]) }) {
        errGeneric0("--aot-build-id: this executable contains no compiled program"); exitWith(1);
    }
    let hex: [64]u8 = undefined;
    const n = writeHex32(id, hex[0..64]);
    unsafe { Bun__RunCompiled__outputWriteStdout(&hex[0], n); }
    const nl: string = "\n";
    unsafe { Bun__RunCompiled__outputWriteStdout(nl.ptr, nl.len); }
    unsafe { Bun__RunCompiled__outputFlush(); } exitWith(0);
}
pub fn setCrashReport(report: []const u8) {
    if (!g_has_crash_report) { g_crash_report_ptr = report.ptr; g_crash_report_len = report.len; g_has_crash_report = true; }
}
pub fn decodeRequestedCrashReport() {
    if (!g_has_crash_report) return;
    if (p := g_crash_report_ptr) {
        const slice = unsafe { p[0..g_crash_report_len] };
        exitWithDecodedReport(slice);
    }
}
fn exitWithDecodedReport(report: []const u8): noreturn {
    let decoded = RawDecodedReport{
        kind: DECODED_REPORT_NO_COMPILED_FRAMES,
        frames_ptr: null,
        frames_len: 0,
        of_report: [0; 16],
        of_report_len: 0,
        has_of_report: false,
        of_executable: [0; 16],
        of_executable_len: 0,
    }
    unsafe { Bun__RunCompiled__reportCompiledFrames(report.ptr, report.len, &decoded); }
    if (decoded.kind == DECODED_REPORT_FRAMES) {
        const frames = OwnedByteBuffer.fromRaw(RawMutSlice{ ptr: decoded.frames_ptr, len: decoded.frames_len });
        unsafe { Bun__RunCompiled__outputWriteStdout(frames.slice().ptr, frames.byteLen()); }
        unsafe { Bun__RunCompiled__outputFlush(); } exitWith(0);
    }
    if (decoded.kind == DECODED_REPORT_NO_COMPILED_FRAMES) {
        errGeneric0("--aot-decode-crash-report: the report has no stack frames from this executable's compiled code"); exitWith(1);
    }
    let msg = OwnedByteBuffer.init();
    if (decoded.has_of_report) {
        msg.append("--aot-decode-crash-report: the report is from the build whose ID starts with ");
        msg.append(decoded.of_report[0..decoded.of_report_len]); msg.append(", but this executable's build ID starts with ");
        msg.append(decoded.of_executable[0..decoded.of_executable_len]);
        msg.append(". Only the build that crashed can decode its report");
    } else {
        msg.append("--aot-decode-crash-report: the report has no build ID, so it isn't from this executable, whose build ID starts with ");
        msg.append(decoded.of_executable[0..decoded.of_executable_len]);
    }
    unsafe { Bun__RunCompiled__outputErrGeneric(msg.slice().ptr, msg.byteLen(), null, 0); } exitWith(1);
}
