// Source: bun-v1.5.0 src/runtime/read_ahead.rs | Eco: bun-only

//! Module loading for the VMs that run a linter's or a formatter's configuration and plugins.
//! Other threads resolve, read, transpile and compile a module's imports as soon as they are
//! known, and the VMs of a process share the result.

pub type JsGlobalPtr = *!?;
pub type VirtualMachinePtr = *!?;
pub type BunStringHandle = *!?;
pub type TranspilerHandle = *!?;
pub type PrinterHandle = *!?;
pub type ResolvedSourceHandle = *!?;
pub type ModuleHandle = *!?;

/// Of a file up to this size all functions are compiled.
pub const SMALL: usize = 4 << 10;
/// Larger files take more memory than they save time, unless react-compiler.
pub const LARGE: usize = 64 << 10;
/// Per byte of code: parse vs compile cost in nanoseconds.
pub const NANOSECONDS_TO_PARSE: u64 = 20;
pub const NANOSECONDS_FOR_TOP_LEVEL: u64 = 16;
pub const NANOSECONDS_FOR_ALL: u64 = 80;
pub const MISSES_IN_A_ROW: usize = 2;
pub const MAX_FILES_IN_DIRECTORY: usize = 512;
pub const MAX_THREADS: usize = 3;
pub const IDLE_TIMEOUT_NS: u64 = 3_000_000;
pub const LOADS_PREFIX: []const u8 = "//$loads:";

@tls let wants_whole: bool = false;

pub enum By: u8 {
    Vm = 0,
    Foresight = 1,
    Guess = 2,
}

pub enum SlotTag: u8 {
    Missing = 0,
    InTheMaking = 1,
    Made = 2,
    Refused = 3,
}

pub enum JobKind: u8 {
    None = 0,
    Load = 1,
    LoadAllIn = 2,
}

pub enum ModuleSystem: u8 {
    Esm = 0,
    CommonJs = 1,
}

@c pub struct Version {
    inode: u64 = 0,
    size: u64 = 0,
    modified_sec: i64 = 0,
    modified_nsec: i64 = 0,

    fn eql(other: Version): bool {
        return _.inode == other.inode &&
            _.size == other.size &&
            _.modified_sec == other.modified_sec &&
            _.modified_nsec == other.modified_nsec;
    }
}

@c pub struct OwnedBufRaw {
    ptr: ([*]u8!)? = null,
    len: usize = 0,
    cap: usize = 0,
}

@c pub struct ModuleInfoRaw {
    loader: u8 = 0,
    module_type: u8 = 0,
    version: Version = Version{},
    code_ptr: ([*]const u8!)? = null,
    code_len: usize = 0,
    system: u8 = 0,
}

@c pub struct JobRaw {
    kind: u8 = 0,
    dir: OwnedBufRaw = OwnedBufRaw{},
    specifier: OwnedBufRaw = OwnedBufRaw{},
    load_kind: u8 = 0,
    by: u8 = 0,
}

pub @c {
    fn Bun__Lint__deferRequires(global: JsGlobalPtr, source: ([*]const u8!)?, len: usize): bool;
    fn Bun__Lint__isInKnownPackage(path: ([*]const u8!)?, len: usize): bool;
    fn Bun__Lint__hasReactCompiler(path: ([*]const u8!)?, len: usize): bool;
    fn Bun__Lint__isTypeScript(path: ([*]const u8!)?, len: usize): bool;
    fn Bun__Lint__isFeatureRemoved(): bool;
    fn Bun__Lint__isDeferRequireDisabled(): bool;
    fn Bun__Lint__deferRequireJsSource(out_len: *usize!): ([*]const u8!)?;

    fn Bun__ReadAhead__bufAlloc(len: usize): ([*]u8!)?;
    fn Bun__ReadAhead__bufFree(ptr: ([*]u8!)?, len: usize);

    fn Bun__ReadAhead__vmGlobal(vm: VirtualMachinePtr): JsGlobalPtr;
    fn Bun__ReadAhead__vmFromGlobal(global: JsGlobalPtr): VirtualMachinePtr;
    fn Bun__ReadAhead__vmHasChangedExtensions(vm: VirtualMachinePtr): bool;
    fn Bun__ReadAhead__vmDefersRequires(vm: VirtualMachinePtr): bool;
    fn Bun__ReadAhead__vmSetDefersRequires(vm: VirtualMachinePtr, value: bool);
    fn Bun__ReadAhead__vmHasDebugger(vm: VirtualMachinePtr): bool;
    fn Bun__ReadAhead__vmDisableTranspilerStore(vm: VirtualMachinePtr);

    fn Bun__ReadAhead__nowNs(): u64;
    fn Bun__ReadAhead__getThreadCount(): usize;
    fn Bun__ReadAhead__workerStackSize(): usize;
    fn Bun__ReadAhead__configureNamedThread(name: [*:0]const u8!);
    fn Bun__ReadAhead__astInitStore();
    fn Bun__ReadAhead__astInitStoreOrReset();
    fn Bun__ReadAhead__destroyBytecodeCacheVm();
    fn Bun__ReadAhead__mimallocCleanup(force: bool);

    fn Bun__ReadAhead__makesBytecodeLoad(): bool;
    fn Bun__ReadAhead__makesBytecodeStore(val: bool);

    fn Bun__ReadAhead__isInitialized(): bool;
    fn Bun__ReadAhead__initGlobal(vm: VirtualMachinePtr, max_threads: usize, reads_configuration: bool): bool;
    fn Bun__ReadAhead__maxThreads(): usize;
    fn Bun__ReadAhead__readsConfiguration(): bool;

    fn Bun__ReadAhead__expectedPush(path_ptr: ([*]const u8!)?, path_len: usize);
    fn Bun__ReadAhead__expectedDrainToJobs();

    fn Bun__ReadAhead__stateLock();
    fn Bun__ReadAhead__stateUnlock();
    fn Bun__ReadAhead__isMadeWait();
    fn Bun__ReadAhead__isMadeBroadcast();
    fn Bun__ReadAhead__hasJobsNotifyMany(count: usize);
    fn Bun__ReadAhead__hasJobsTimedWait(timeout_ns: u64): bool;
    fn Bun__ReadAhead__hasJobsWait();

    fn Bun__ReadAhead__slotGet(key_ptr: ([*]const u8!)?, key_len: usize, out_mod: *ModuleHandle!): u8;
    fn Bun__ReadAhead__slotInsertInTheMaking(key_ptr: ([*]const u8!)?, key_len: usize);
    fn Bun__ReadAhead__slotInsertMade(key_ptr: ([*]const u8!)?, key_len: usize, mod_h: ModuleHandle);
    fn Bun__ReadAhead__slotInsertRefused(key_ptr: ([*]const u8!)?, key_len: usize);
    fn Bun__ReadAhead__slotContains(key_ptr: ([*]const u8!)?, key_len: usize): bool;

    fn Bun__ReadAhead__stateJobsLen(): usize;
    fn Bun__ReadAhead__stateGuessesLen(): usize;
    fn Bun__ReadAhead__stateIdleGet(): usize;
    fn Bun__ReadAhead__stateIdleSet(v: usize);
    fn Bun__ReadAhead__stateThreadsGet(): usize;
    fn Bun__ReadAhead__stateThreadsInc();
    fn Bun__ReadAhead__stateClearAllJobs();
    fn Bun__ReadAhead__stateHasLoadedLargeGet(): bool;
    fn Bun__ReadAhead__stateHasLoadedLargeSet(v: bool);
    fn Bun__ReadAhead__stateRecordMiss(dir_ptr: ([*]const u8!)?, dir_len: usize): usize;
    fn Bun__ReadAhead__statePushLoadJob(
        dir_ptr: ([*]const u8!)?,
        dir_len: usize,
        spec_ptr: ([*]const u8!)?,
        spec_len: usize,
        kind: u8,
        is_guess: bool,
    );
    fn Bun__ReadAhead__statePushLoadAllIn(dir_ptr: ([*]const u8!)?, dir_len: usize);
    fn Bun__ReadAhead__stateReverseJobsFrom(start_index: usize);
    fn Bun__ReadAhead__statePopNextJob(out_job: *JobRaw!): bool;
    fn Bun__ReadAhead__spawnWorker(stack_size: usize): bool;

    fn Bun__ReadAhead__statVersion(path_ptr: ([*]const u8!)?, path_len: usize, out_ver: *Version!): bool;
    fn Bun__ReadAhead__pathDirWithSlash(path_ptr: ([*]const u8!)?, path_len: usize, out_buf: *OwnedBufRaw!);
    fn Bun__ReadAhead__pathIsNodeModuleOrRules(path_ptr: ([*]const u8!)?, path_len: usize): bool;
    fn Bun__ReadAhead__pathIsAbsolute(spec_ptr: ([*]const u8!)?, spec_len: usize): bool;
    fn Bun__ReadAhead__isBuiltinAlias(spec_ptr: ([*]const u8!)?, spec_len: usize): bool;
    fn Bun__ReadAhead__pathSep(): u8;

    fn Bun__ReadAhead__toolsEnsure(): bool;
    fn Bun__ReadAhead__toolsResetPrinter();
    fn Bun__ReadAhead__toolsTranspile(
        key_ptr: ([*]const u8!)?,
        key_len: usize,
        path_ptr: ([*]const u8!)?,
        path_len: usize,
        version: Version,
        loader: u8,
        module_type: u8,
    ): ModuleHandle;
    fn Bun__ReadAhead__toolsResolveAndMeta(
        dir_ptr: ([*]const u8!)?,
        dir_len: usize,
        spec_ptr: ([*]const u8!)?,
        spec_len: usize,
        kind: u8,
        out_path: *OwnedBufRaw!,
        out_loader: *u8!,
        out_mod_type: *u8!,
    ): bool;

    fn Bun__ReadAhead__moduleRetain(mod_h: ModuleHandle);
    fn Bun__ReadAhead__moduleRelease(mod_h: ModuleHandle);
    fn Bun__ReadAhead__moduleInfo(mod_h: ModuleHandle): ModuleInfoRaw;
    fn Bun__ReadAhead__moduleGetBytecode(mod_h: ModuleHandle, out_len: *usize!): ([*]const u8!)?;
    fn Bun__ReadAhead__moduleWaitBytecode(mod_h: ModuleHandle, out_len: *usize!): ([*]const u8!)?;
    fn Bun__ReadAhead__moduleIsCompiledAtGet(mod_h: ModuleHandle, out_ns: *u64!): bool;
    fn Bun__ReadAhead__moduleIsCompiledAtSet(mod_h: ModuleHandle, deadline_ns: u64);
    fn Bun__ReadAhead__moduleCompileBytecode(
        mod_h: ModuleHandle,
        path_ptr: ([*]const u8!)?,
        path_len: usize,
        depth: u32,
    );
    fn Bun__ReadAhead__moduleIntoResolvedSource(
        vm: VirtualMachinePtr,
        specifier: BunStringHandle,
        path_ptr: ([*]const u8!)?,
        path_len: usize,
        tag: u32,
        mod_h: ModuleHandle,
        bc_ptr: ([*]const u8!)?,
        bc_len: usize,
    ): ResolvedSourceHandle;

    fn Bun__ReadAhead__dirScriptsEnqueue(dir_ptr: ([*]const u8!)?, dir_len: usize, max_files: usize);
}

/// Owned byte buffer with deterministic RAII deallocation.
pub struct OwnedBytes {
    ptr: ([*]u8!)? = null,
    len: usize = 0,
    cap: usize = 0,

    static fn fromRaw(raw: OwnedBufRaw): OwnedBytes {
        return OwnedBytes{ ptr: raw.ptr, len: raw.len, cap: raw.cap };
    }

    static fn makeWholeKey(path: []const u8): OwnedBytes {
        const total = path.len + 1;
        const p = unsafe { Bun__ReadAhead__bufAlloc(total) };
        if (p == null) return OwnedBytes{};
        unsafe {
            let i: usize = 0;
            while (i < path.len) : (i += 1) {
                p.?[i] = path[i];
            }
            p.?[path.len] = 0;
        }
        return OwnedBytes{ ptr: p, len: total, cap: total };
    }

    fn asSlice(): []const u8 {
        if (_.ptr == null || _.len == 0) return "";
        return unsafe { _.ptr.?[0.._.len] };
    }

    ~init() {
        if (_.ptr != null) {
            unsafe { Bun__ReadAhead__bufFree(_.ptr, _.cap); }
            _.ptr = null;
            _.len = 0;
            _.cap = 0;
        }
    }
}

/// Reference-counted `Module` handle with RAII release.
pub struct OwnedModule {
    handle: ModuleHandle = null,

    static fn fromRetained(h: ModuleHandle): OwnedModule {
        return OwnedModule{ handle: h };
    }

    fn isNull(): bool {
        return _.handle == null;
    }

    fn cloneHandle(): OwnedModule {
        if (_.handle != null) {
            unsafe { Bun__ReadAhead__moduleRetain(_.handle); }
        }
        return OwnedModule{ handle: _.handle };
    }

    fn info(): ModuleInfoRaw {
        return unsafe { Bun__ReadAhead__moduleInfo(_.handle) };
    }

    fn loadsLine(): []const u8 {
        const inf = _.info();
        if (inf.code_ptr == null || inf.code_len == 0) return "";
        const code = unsafe { inf.code_ptr.?[0..inf.code_len] };
        const at = lastIndexOf(code, LOADS_PREFIX);
        if (at >= code.len) return "";
        const line = code[at + LOADS_PREFIX.len ..];
        const nl = indexOfByte(line, '\n');
        return line[0..nl];
    }

    fn announceBytecode(): u32 {
        const inf = _.info();
        const line = _.loadsLine();
        let depth: u32 = 0xffff_ffff;
        let ns_per_byte: u64 = NANOSECONDS_FOR_ALL;
        if (line.len > 0 && inf.code_len > SMALL) {
            const d = line[0];
            depth = if (d >= '0') @as(u32, d - '0') else 0;
            ns_per_byte = NANOSECONDS_FOR_TOP_LEVEL;
        }
        const duration = @as(u64, inf.code_len) * ns_per_byte;
        const deadline = unsafe { Bun__ReadAhead__nowNs() } + duration;
        unsafe { Bun__ReadAhead__moduleIsCompiledAtSet(_.handle, deadline); }
        return depth;
    }

    fn takeBytecode(out_len: *usize): ([*]const u8!)? {
        let len: usize = 0;
        const ready = unsafe { Bun__ReadAhead__moduleGetBytecode(_.handle, &len) };
        if (ready != null) {
            out_len.* = len;
            return ready;
        }
        const inf = _.info();
        const itself = @as(u64, inf.code_len) * NANOSECONDS_TO_PARSE;
        let compiled_at: u64 = 0;
        if (unsafe { Bun__ReadAhead__moduleIsCompiledAtGet(_.handle, &compiled_at) }) {
            const now = unsafe { Bun__ReadAhead__nowNs() };
            if (compiled_at < now + itself) {
                const waited = unsafe { Bun__ReadAhead__moduleWaitBytecode(_.handle, &len) };
                out_len.* = len;
                return waited;
            }
        }
        out_len.* = 0;
        return null;
    }

    fn compile(path: []const u8) {
        const depth = _.announceBytecode();
        unsafe { Bun__ReadAhead__moduleCompileBytecode(_.handle, path.ptr, path.len, depth); }
    }

    ~init() {
        if (_.handle != null) {
            unsafe { Bun__ReadAhead__moduleRelease(_.handle); }
            _.handle = null;
        }
    }
}

/// Owned worker job with RAII cleanup of its path/specifier buffers.
pub struct OwnedJob {
    kind: JobKind = JobKind.None,
    dir: OwnedBytes = OwnedBytes{},
    specifier: OwnedBytes = OwnedBytes{},
    load_kind: u8 = 0,
    by: By = By.Foresight,

    static fn fromRaw(raw: JobRaw): OwnedJob {
        let jk = JobKind.None;
        if (raw.kind == @intFromEnum(JobKind.Load)) {
            jk = JobKind.Load;
        } else if (raw.kind == @intFromEnum(JobKind.LoadAllIn)) {
            jk = JobKind.LoadAllIn;
        }
        let b = By.Foresight;
        if (raw.by == @intFromEnum(By.Guess)) {
            b = By.Guess;
        } else if (raw.by == @intFromEnum(By.Vm)) {
            b = By.Vm;
        }
        return OwnedJob{
            kind: jk,
            dir: OwnedBytes.fromRaw(raw.dir),
            specifier: OwnedBytes.fromRaw(raw.specifier),
            load_kind: raw.load_kind,
            by: b,
        };
    }

    ~init() {}
}

/// RAII guard for global read-ahead state mutex.
pub struct StateLockGuard {
    locked: bool = false,

    static fn acquire(): StateLockGuard {
        unsafe { Bun__ReadAhead__stateLock(); }
        return StateLockGuard{ locked: true };
    }

    fn unlockNow(*_) {
        if (_.locked) {
            _.locked = false;
            unsafe { Bun__ReadAhead__stateUnlock(); }
        }
    }

    ~init() {
        if (_.locked) {
            _.locked = false;
            unsafe { Bun__ReadAhead__stateUnlock(); }
        }
    }
}

pub fn hasChangedRequireExtensions(global: JsGlobalPtr): bool {
    const vm = unsafe { Bun__ReadAhead__vmFromGlobal(global) };
    return hasChangedExtensions(vm);
}

pub fn lintIsInKnownPackage(path: []const u8): bool {
    return unsafe { Bun__Lint__isInKnownPackage(path.ptr, path.len) };
}

pub fn hasChangedExtensions(vm: VirtualMachinePtr): bool {
    return unsafe { Bun__ReadAhead__vmHasChangedExtensions(vm) };
}

pub fn isEnabled(vm: VirtualMachinePtr): bool {
    if (!unsafe { Bun__ReadAhead__vmDefersRequires(vm) }) {
        return false;
    }
    if (hasChangedExtensions(vm)) {
        unsafe { Bun__ReadAhead__vmSetDefersRequires(vm, false); }
        return false;
    }
    return true;
}

pub fn setWantsWhole(value: bool) {
    wants_whole = value;
}

pub fn makeBytecode() {
    unsafe { Bun__ReadAhead__makesBytecodeStore(true); }
}

pub fn enable(vm: VirtualMachinePtr, reads_configuration: bool) {
    if (!unsafe { Bun__Lint__isFeatureRemoved() }) {
        start(vm, reads_configuration);
    }
}

fn start(vm: VirtualMachinePtr, reads_configuration: bool) {
    if (unsafe { Bun__ReadAhead__vmHasDebugger(vm) } || unsafe { Bun__Lint__isDeferRequireDisabled() }) {
        return;
    }
    let src_len: usize = 0;
    const src_ptr = unsafe { Bun__Lint__deferRequireJsSource(&src_len) };
    const global = unsafe { Bun__ReadAhead__vmGlobal(vm) };
    if (!unsafe { Bun__Lint__deferRequires(global, src_ptr, src_len) }) {
        return;
    }
    unsafe {
        Bun__ReadAhead__vmSetDefersRequires(vm, true);
        Bun__ReadAhead__vmDisableTranspilerStore(vm);
    }
    if (reads_configuration) {
        makeBytecode();
    }
    if (!unsafe { Bun__ReadAhead__isInitialized() }) {
        const cores = unsafe { Bun__ReadAhead__getThreadCount() };
        const avail = if (cores > 0) cores - 1 else 0;
        const cap_threads = MAX_THREADS + (if (reads_configuration) @as(usize, 1) else @as(usize, 0));
        const max_threads = if (avail < cap_threads) avail else cap_threads;
        * = unsafe { Bun__ReadAhead__initGlobal(vm, max_threads, reads_configuration) };
    }
    let empty_paths: [0][]const u8 = undefined;
    expect(empty_paths[0..0]);
}

/// A VM is going to load the files at `paths`, in this order.
pub fn expect(paths: []const []const u8) {
    let i = paths.len;
    while (i > 0) {
        i -= 1;
        const p = paths[i];
        unsafe { Bun__ReadAhead__expectedPush(p.ptr, p.len); }
    }
    if (unsafe { Bun__ReadAhead__isInitialized() }) {
        let guard = StateLockGuard.acquire();
        unsafe { Bun__ReadAhead__expectedDrainToJobs(); }
        handOutLocked();
        guard.unlockNow();
    }
}

/// What `vm` would make of the file at `path`. Returns null if the VM must load it itself.
pub fn load(
    vm: VirtualMachinePtr,
    specifier: BunStringHandle,
    path_text: []const u8,
    loader: u8,
    module_type: u8,
    tag: u32,
): *!? {
    if (!unsafe { Bun__ReadAhead__isInitialized() }) {
        return null;
    }
    const whole = wants_whole;
    wants_whole = false;

    let owned_key = if (whole) OwnedBytes.makeWholeKey(path_text) else OwnedBytes{};
    const key = if (whole) owned_key.asSlice() else path_text;

    let module = OwnedModule{};
    while (true) {
        let guard = StateLockGuard.acquire();
        let slot_mod: ModuleHandle = null;
        const slot_tag = unsafe { Bun__ReadAhead__slotGet(key.ptr, key.len, &slot_mod) };

        if (slot_tag == @intFromEnum(SlotTag.InTheMaking)) {
            unsafe { Bun__ReadAhead__isMadeWait(); }
            guard.unlockNow();
            continue;
        }
        if (slot_tag == @intFromEnum(SlotTag.Made)) {
            guard.unlockNow();
            let candidate = OwnedModule.fromRetained(slot_mod);
            const inf = candidate.info();
            let disk_ver = Version{};
            const stat_ok = unsafe { Bun__ReadAhead__statVersion(path_text.ptr, path_text.len, &disk_ver) };
            const is_current = stat_ok &&
                inf.loader == loader &&
                inf.module_type == module_type &&
                disk_ver.eql(inf.version);
            if (!is_current) {
                return null;
            }
            module = move candidate;
            break;
        }
        if (slot_tag == @intFromEnum(SlotTag.Refused)) {
            guard.unlockNow();
            return null;
        }
        // Missing: claim InTheMaking slot and build synchronously on VM thread.
        unsafe { Bun__ReadAhead__slotInsertInTheMaking(key.ptr, key.len); }
        guard.unlockNow();
        let made = makeModule(key, path_text, loader, module_type, By.Vm);
        if (made.isNull()) {
            return null;
        }
        module = move made;
        break;
    }

    let bc_len: usize = 0;
    const bc_ptr = module.takeBytecode(*bc_len);
    return unsafe {
        Bun__ReadAhead__moduleIntoResolvedSource(
            vm,
            specifier,
            path_text.ptr,
            path_text.len,
            tag,
            module.handle,
            bc_ptr,
            bc_len,
        )
    };
}

fn shouldCompile(path: []const u8, code_len: usize): bool {
    if (!unsafe { Bun__ReadAhead__makesBytecodeLoad() }) return false;
    return code_len <= LARGE || unsafe { Bun__Lint__hasReactCompiler(path.ptr, path.len) };
}

fn makeModule(
    key: []const u8,
    path_text: []const u8,
    loader: u8,
    module_type: u8,
    by: By,
): OwnedModule {
    * = unsafe { Bun__ReadAhead__toolsEnsure() };
    let version = Version{};
    let made_handle: ModuleHandle = null;
    if (unsafe { Bun__ReadAhead__statVersion(path_text.ptr, path_text.len, &version) }) {
        made_handle = unsafe {
            Bun__ReadAhead__toolsTranspile(
                key.ptr,
                key.len,
                path_text.ptr,
                path_text.len,
                version,
                loader,
                module_type,
            )
        };
    }
    let module = OwnedModule.fromRetained(made_handle);

    let guard = StateLockGuard.acquire();
    if (!module.isNull()) {
        let dir_raw = OwnedBufRaw{};
        unsafe { Bun__ReadAhead__pathDirWithSlash(path_text.ptr, path_text.len, &dir_raw); }
        let dir = OwnedBytes.fromRaw(dir_raw);
        const dir_slice = dir.asSlice();

        const inf = module.info();
        if (by != By.Vm && shouldCompile(path_text, inf.code_len)) {
            * = module.announceBytecode();
        }
        if (by == By.Vm) {
            if (hasStandIn(path_text)) {
                unsafe { Bun__ReadAhead__stateHasLoadedLargeSet(true); }
            }
            const misses = unsafe { Bun__ReadAhead__stateRecordMiss(dir_slice.ptr, dir_slice.len) };
            const only_mods = unsafe { Bun__ReadAhead__pathIsNodeModuleOrRules(path_text.ptr, path_text.len) };
            if (misses == MISSES_IN_A_ROW && only_mods) {
                unsafe { Bun__ReadAhead__statePushLoadAllIn(dir_slice.ptr, dir_slice.len); }
            }
        }

        const first_job = unsafe { Bun__ReadAhead__stateJobsLen() };
        const loads = module.loadsLine();
        enqueueLoads(loads, dir_slice, by);
        unsafe { Bun__ReadAhead__stateReverseJobsFrom(first_job); }
        handOutLocked();
        unsafe { Bun__ReadAhead__slotInsertMade(key.ptr, key.len, module.handle); }
    } else {
        unsafe { Bun__ReadAhead__slotInsertRefused(key.ptr, key.len); }
    }
    guard.unlockNow();
    unsafe { Bun__ReadAhead__isMadeBroadcast(); }
    return module;
}

fn enqueueLoads(loads_line: []const u8, dir_slice: []const u8, by: By) {
    // Format: `<depth>\t<kind><specifier>\t<kind><specifier>...`
    let pos = indexOfByte(loads_line, '\t');
    while (pos < loads_line.len) {
        pos += 1;
        const seg_start = pos;
        const rel_end = indexOfByte(loads_line[seg_start..], '\t');
        const end = seg_start + rel_end;
        if (end > seg_start) {
            const kind = loads_line[seg_start];
            const spec = loads_line[seg_start + 1 .. end];
            const is_guess = by == By.Guess || kind == 'p';
            unsafe {
                Bun__ReadAhead__statePushLoadJob(
                    dir_slice.ptr,
                    dir_slice.len,
                    spec.ptr,
                    spec.len,
                    kind,
                    is_guess,
                );
            }
        }
        pos = end;
    }
}

fn handOutLocked() {
    const max_threads = unsafe { Bun__ReadAhead__maxThreads() };
    if (max_threads == 0) {
        unsafe { Bun__ReadAhead__stateClearAllJobs(); }
        return;
    }
    const jobs = unsafe { Bun__ReadAhead__stateJobsLen() } + unsafe { Bun__ReadAhead__stateGuessesLen() };
    const idle = unsafe { Bun__ReadAhead__stateIdleGet() };
    const wake = if (jobs < idle) jobs else idle;
    if (wake > 0) {
        unsafe { Bun__ReadAhead__hasJobsNotifyMany(wake); }
    }
    const threads = unsafe { Bun__ReadAhead__stateThreadsGet() };
    if (jobs > idle && threads < max_threads) {
        const stack_sz = unsafe { Bun__ReadAhead__workerStackSize() };
        if (unsafe { Bun__ReadAhead__spawnWorker(stack_sz) }) {
            unsafe { Bun__ReadAhead__stateThreadsInc(); }
        }
    }
}

/// Entry point invoked by spawned worker threads.
pub fn workerLoop() {
    unsafe {
        Bun__ReadAhead__configureNamedThread("Bun Read Ahead");
        Bun__ReadAhead__astInitStore();
    }
    let guard = StateLockGuard.acquire();
    while (true) {
        let raw_job = JobRaw{};
        if (!unsafe { Bun__ReadAhead__statePopNextJob(&raw_job) }) {
            const idle_now = unsafe { Bun__ReadAhead__stateIdleGet() };
            unsafe { Bun__ReadAhead__stateIdleSet(idle_now + 1); }
            const timed_out = !unsafe { Bun__ReadAhead__hasJobsTimedWait(IDLE_TIMEOUT_NS) };
            if (timed_out) {
                guard.unlockNow();
                unsafe {
                    Bun__ReadAhead__toolsResetPrinter();
                    Bun__ReadAhead__destroyBytecodeCacheVm();
                    Bun__ReadAhead__mimallocCleanup(true);
                }
                guard = StateLockGuard.acquire();
                if (unsafe { Bun__ReadAhead__stateJobsLen() } == 0 && unsafe { Bun__ReadAhead__stateGuessesLen() } == 0) {
                    unsafe { Bun__ReadAhead__hasJobsWait(); }
                }
            }
            const idle_after = unsafe { Bun__ReadAhead__stateIdleGet() };
            if (idle_after > 0) {
                unsafe { Bun__ReadAhead__stateIdleSet(idle_after - 1); }
            }
            continue;
        }
        handOutLocked();
        guard.unlockNow();

        let job = OwnedJob.fromRaw(raw_job);
        if (job.kind == JobKind.LoadAllIn) {
            const d = job.dir.asSlice();
            unsafe { Bun__ReadAhead__dirScriptsEnqueue(d.ptr, d.len, MAX_FILES_IN_DIRECTORY); }
        } else if (job.kind == JobKind.Load) {
            loadAhead(job.dir.asSlice(), job.specifier.asSlice(), job.load_kind, job.by);
        }

        guard = StateLockGuard.acquire();
    }
}

fn loadAhead(directory: []const u8, specifier: []const u8, kind: u8, by: By) {
    const has_scheme = !unsafe { Bun__ReadAhead__pathIsAbsolute(specifier.ptr, specifier.len) } &&
        indexOfByte(specifier, ':') < specifier.len;
    if (has_scheme || indexOfByte(specifier, '?') < specifier.len || unsafe { Bun__ReadAhead__isBuiltinAlias(specifier.ptr, specifier.len) }) {
        return;
    }

    * = unsafe { Bun__ReadAhead__toolsEnsure() };
    unsafe { Bun__ReadAhead__astInitStoreOrReset(); }

    let resolved_raw = OwnedBufRaw{};
    let loader: u8 = 0;
    let mod_type: u8 = 0;
    if (!unsafe {
        Bun__ReadAhead__toolsResolveAndMeta(
            directory.ptr,
            directory.len,
            specifier.ptr,
            specifier.len,
            kind,
            &resolved_raw,
            &loader,
            &mod_type,
        )
    }) {
        return;
    }
    let resolved = OwnedBytes.fromRaw(resolved_raw);
    const path_text = resolved.asSlice();
    if (path_text.len == 0) return;

    let guard = StateLockGuard.acquire();
    const is_unlikely = unsafe { Bun__ReadAhead__readsConfiguration() } && !unsafe { Bun__ReadAhead__stateHasLoadedLargeGet() };
    if (unsafe { Bun__ReadAhead__slotContains(path_text.ptr, path_text.len) } || (is_unlikely && hasStandIn(path_text))) {
        guard.unlockNow();
        return;
    }
    unsafe { Bun__ReadAhead__slotInsertInTheMaking(path_text.ptr, path_text.len); }
    guard.unlockNow();

    let module = makeModule(path_text, path_text, loader, mod_type, by);
    if (!module.isNull()) {
        const inf = module.info();
        if (shouldCompile(path_text, inf.code_len)) {
            module.compile(path_text);
        }
    }
}

/// See `large` in evaluate-stand-ins.js
pub fn hasStandIn(path: []const u8): bool {
    if (unsafe { Bun__Lint__isTypeScript(path.ptr, path.len) }) {
        return true;
    }
    return pathEndsWithCrossSep(path, "/@typescript-eslint/typescript-estree/dist/index.js") ||
        pathEndsWithCrossSep(path, "/@typescript-eslint/scope-manager/dist/index.js") ||
        pathEndsWithCrossSep(path, "/@typescript-eslint/eslint-plugin/dist/rules/index.js");
}

fn pathEndsWithCrossSep(path: []const u8, suffix: []const u8): bool {
    if (path.len < suffix.len) return false;
    const sep = unsafe { Bun__ReadAhead__pathSep() };
    const offset = path.len - suffix.len;
    let i: usize = 0;
    while (i < suffix.len) : (i += 1) {
        const a = path[offset + i];
        const b = suffix[i];
        if (a != b && !(a == sep && b == '/')) {
            return false;
        }
    }
    return true;
}

fn indexOfByte(haystack: []const u8, needle: u8): usize {
    let i: usize = 0;
    while (i < haystack.len) : (i += 1) {
        if (haystack[i] == needle) return i;
    }
    return haystack.len;
}

fn lastIndexOf(haystack: []const u8, needle: []const u8): usize {
    if (needle.len == 0 || needle.len > haystack.len) return haystack.len;
    let i = haystack.len - needle.len;
    while (true) {
        let matched = true;
        let j: usize = 0;
        while (j < needle.len) : (j += 1) {
            if (haystack[i + j] != needle[j]) {
                matched = false;
                break;
            }
        }
        if (matched) return i;
        if (i == 0) break;
        i -= 1;
    }
    return haystack.len;
}
