// Source: bun-v1.5.0 src/runtime/api/cron_os.rs | Eco: bun-only

//! `Bun.cron(path, schedule, title)` and `Bun.cron.remove(title)`:
//! one or two runs of crontab, launchctl or schtasks.

pub type JsScopePtr = *!?;
pub type JsGlobalPtr = *!?;
pub type JsValue = u64;
pub type JsPromiseStrong = *!?;
pub type GlobalRef = *!?;
pub type JsKeepAlive = *!?;
pub type ProcessHandle = *!?;
pub type BufferedReaderHandle = *!?;
pub type CStringListHandle = *!?;
pub type TitleHandle = *!?;
pub type ScheduleHandle = *!?;
pub type RegistrationPtr = *!?;
pub type IoEvent = u32;
pub type PipeHandle = *!?;
pub type SpawnedProcessHandle = *!?;
pub type EventLoopHandle = *!?;

pub const JS_VALUE_UNDEFINED: JsValue = 0x0a;
pub const MAX_STACK_MSG: usize = 512;

pub err CronOsError {
    JsException,
    InvalidArguments,
    Failed,
}

pub enum BackendKind: u8 {
    Crontab = 0,
    Launchd = 1,
    Schtasks = 2,
}

pub enum CronPathKind: u8 {
    Text = 0,
    Url = 1,
}

pub struct CronPath {
    kind: CronPathKind = CronPathKind.Text,
    text_ptr: ([*]const u8!)? = null,
    text_len: usize = 0,
    url_value: JsValue = JS_VALUE_UNDEFINED,
}

pub enum StdioKind: u8 {
    Ignore = 0,
    Buffer = 1,
}

pub enum ReadResultTag: u8 {
    Pending = 0,
    Done = 1,
    Err = 2,
}

@c pub struct ReadResultRaw {
    tag: u8 = 0,
    err_code: i32 = 0,
}

pub enum ProcessStatusTag: u8 {
    Running = 0,
    Exited = 1,
    Signaled = 2,
    Err = 3,
}

@c pub struct ProcessStatusRaw {
    tag: u8 = 0,
    code: u8 = 0,
    signal: u8 = 0,
    err_code: i32 = 0,
}

@c pub struct OwnedBufRaw {
    ptr: ([*]u8!)? = null,
    len: usize = 0,
    cap: usize = 0,
}

pub @c {
    fn Bun__CronOs__backendKind(): u8;
    fn Bun__CronOs__isWindows(): bool;
    fn Bun__CronOs__isMacos(): bool;

    fn Bun__CronOs__bufAlloc(len: usize): ([*]u8!)?;
    fn Bun__CronOs__bufFree(ptr: ([*]u8!)?, len: usize);

    fn Bun__CronOs__scopeGlobal(cx: JsScopePtr): JsGlobalPtr;
    fn Bun__CronOs__throwInvalidArgs(global: JsGlobalPtr, ptr: ([*]const u8!)?, len: usize);
    fn Bun__CronOs__throwError(global: JsGlobalPtr, ptr: ([*]const u8!)?, len: usize);
    fn Bun__CronOs__isStandaloneExecutable(global: JsGlobalPtr): bool;
    fn Bun__CronOs__parseTitle(global: JsGlobalPtr, ptr: ([*]const u8!)?, len: usize): TitleHandle;
    fn Bun__CronOs__titleClone(t: TitleHandle): TitleHandle;
    fn Bun__CronOs__titleDrop(t: TitleHandle);
    fn Bun__CronOs__parseSchedule(global: JsGlobalPtr, ptr: ([*]const u8!)?, len: usize): ScheduleHandle;
    fn Bun__CronOs__scheduleDrop(s: ScheduleHandle);

    fn Bun__CronOs__urlFromText(global: JsGlobalPtr, ptr: ([*]const u8!)?, len: usize, out_val: *JsValue!): bool;
    fn Bun__CronOs__pathOfUrl(global: JsGlobalPtr, url: JsValue, out_buf: *OwnedBufRaw!): bool;
    fn Bun__CronOs__resolveScript(global: JsGlobalPtr, ptr: ([*]const u8!)?, len: usize, out_buf: *OwnedBufRaw!): bool;
    fn Bun__CronOs__selfExePath(out_buf: *OwnedBufRaw!): bool;

    fn Bun__CronOs__cstrListNew(ptrs: ([*]const ([*]const u8!)!)?, lens: ([*]const usize!)?, count: usize): CStringListHandle;
    fn Bun__CronOs__cstrListDrop(list: CStringListHandle);

    fn Bun__CronOs__promiseInit(global: JsGlobalPtr, out_value: *JsValue!): JsPromiseStrong;
    fn Bun__CronOs__promiseResolve(promise: JsPromiseStrong, global: GlobalRef, value: JsValue);
    fn Bun__CronOs__promiseRejectText(promise: JsPromiseStrong, global: GlobalRef, ptr: ([*]const u8!)?, len: usize);
    fn Bun__CronOs__promiseDrop(promise: JsPromiseStrong);

    fn Bun__CronOs__globalRefFrom(global: JsGlobalPtr): GlobalRef;
    fn Bun__CronOs__globalRefDrop(g: GlobalRef);
    fn Bun__CronOs__keepAliveActive(): JsKeepAlive;
    fn Bun__CronOs__keepAliveDrop(ka: JsKeepAlive);

    fn Bun__CronOs__readerInit(): BufferedReaderHandle;
    fn Bun__CronOs__readerSetOwner(reader: BufferedReaderHandle, job: *OsJob!);
    fn Bun__CronOs__readerStartPipe(reader: BufferedReaderHandle, pipe: PipeHandle, out_res: *ReadResultRaw!): bool;
    fn Bun__CronOs__readerRead(reader: BufferedReaderHandle, event: IoEvent): ReadResultRaw;
    fn Bun__CronOs__readerTakeBuffer(reader: BufferedReaderHandle, out_buf: *OwnedBufRaw!);
    fn Bun__CronOs__readerDeinit(reader: BufferedReaderHandle);
    fn Bun__CronOs__readerDrop(reader: BufferedReaderHandle);

    fn Bun__CronOs__spawnProcess(
        argv: CStringListHandle,
        stdout_mode: u8,
        out_spawned: *SpawnedProcessHandle!,
        out_err_ptr: *([*]const u8!)?!,
        out_err_len: *usize!,
    ): bool;
    fn Bun__CronOs__spawnedTakePipe(spawned: SpawnedProcessHandle): PipeHandle;
    fn Bun__CronOs__spawnedIntoHandle(spawned: SpawnedProcessHandle): ProcessHandle;
    fn Bun__CronOs__processSetExitOwner(proc: ProcessHandle, job: *OsJob!);
    fn Bun__CronOs__processWatchOrExit(proc: ProcessHandle, out_status: *ProcessStatusRaw!): bool;
    fn Bun__CronOs__processDrop(proc: ProcessHandle);

    fn Bun__CronOs__jobAlloc(): (*OsJob!)?;
    fn Bun__CronOs__jobFree(job: *OsJob!);
    fn Bun__CronOs__jobsPushAndCheckTurn(job: *OsJob!, edits_one_table: bool): bool;
    fn Bun__CronOs__jobsRemove(job: *OsJob!): bool;
    fn Bun__CronOs__jobsFirst(): (*OsJob!)?;
    fn Bun__CronOs__jobsPopForTeardown(): (*OsJob!)?;
    fn Bun__CronOs__enterEventLoopScope(): *!?;
    fn Bun__CronOs__leaveEventLoopScope(scope: *!?);

    fn Bun__CronOs__writeFile(
        path_ptr: ([*]const u8!)?,
        path_len: usize,
        exclusive: bool,
        trunc: bool,
        mode: u32,
        contents_ptr: ([*]const u8!)?,
        contents_len: usize,
        out_path: *OwnedBufRaw!,
    ): i32;
    fn Bun__CronOs__writeTempFile(
        suffix_ptr: ([*]const u8!)?,
        suffix_len: usize,
        contents_ptr: ([*]const u8!)?,
        contents_len: usize,
        out_path: *OwnedBufRaw!,
    ): i32;
    fn Bun__CronOs__unlinkPath(path_ptr: ([*]const u8!)?, path_len: usize);
    fn Bun__CronOs__sysErrName(err_code: i32, out_len: *usize!): ([*]const u8!)?;

    fn Bun__CronOs__crontabFind(out_buf: *OwnedBufRaw!): bool;
    fn Bun__CronOs__crontabEntry(
        title: TitleHandle,
        schedule: ScheduleHandle,
        exe_ptr: ([*]const u8!)?,
        exe_len: usize,
        script_ptr: ([*]const u8!)?,
        script_len: usize,
        out_buf: *OwnedBufRaw!,
    ): bool;
    fn Bun__CronOs__crontabWithoutEntry(
        output_ptr: ([*]const u8!)?,
        output_len: usize,
        title: TitleHandle,
        out_buf: *OwnedBufRaw!,
    );

    fn Bun__CronOs__launchdMakeAgentsDir(): i32;
    fn Bun__CronOs__launchdPlistPath(title: TitleHandle, out_buf: *OwnedBufRaw!): bool;
    fn Bun__CronOs__launchdPlistContent(
        title: TitleHandle,
        schedule: ScheduleHandle,
        exe_ptr: ([*]const u8!)?,
        exe_len: usize,
        script_ptr: ([*]const u8!)?,
        script_len: usize,
        out_buf: *OwnedBufRaw!,
    ): bool;
    fn Bun__CronOs__launchdBootoutService(title: TitleHandle, out_buf: *OwnedBufRaw!);
    fn Bun__CronOs__launchdDomain(out_buf: *OwnedBufRaw!);

    fn Bun__CronOs__schtasksTaskXml(
        title: TitleHandle,
        schedule: ScheduleHandle,
        exe_ptr: ([*]const u8!)?,
        exe_len: usize,
        script_ptr: ([*]const u8!)?,
        script_len: usize,
        out_buf: *OwnedBufRaw!,
    ): i32;
    fn Bun__CronOs__schtasksTaskName(title: TitleHandle, out_buf: *OwnedBufRaw!);
    fn Bun__CronOs__schtasksExplainFailure(
        output_ptr: ([*]const u8!)?,
        output_len: usize,
        out_buf: *OwnedBufRaw!,
    ): bool;
}

/// Owned byte buffer with deterministic RAII deallocation.
pub struct OwnedBytes {
    ptr: ([*]u8!)? = null,
    len: usize = 0,
    cap: usize = 0,

    static fn empty(): OwnedBytes {
        return OwnedBytes{};
    }

    static fn fromRaw(raw: OwnedBufRaw): OwnedBytes {
        return OwnedBytes{ ptr: raw.ptr, len: raw.len, cap: raw.cap };
    }

    static fn cloneSlice(data: []const u8): OwnedBytes {
        if (data.len == 0) return OwnedBytes{};
        const p = unsafe { Bun__CronOs__bufAlloc(data.len) };
        if (p == null) return OwnedBytes{};
        unsafe {
            let i: usize = 0;
            while (i < data.len) : (i += 1) {
                p.?[i] = data[i];
            }
        }
        return OwnedBytes{ ptr: p, len: data.len, cap: data.len };
    }

    fn asSlice(): []const u8 {
        if (_.ptr == null || _.len == 0) return "";
        return unsafe { _.ptr.?[0.._.len] };
    }

    fn isEmpty(): bool {
        return _.len == 0;
    }

    fn appendSlice(*_, extra: []const u8): bool {
        if (extra.len == 0) return true;
        const new_len = _.len + extra.len;
        const p = unsafe { Bun__CronOs__bufAlloc(new_len) };
        if (p == null) return false;
        unsafe {
            let i: usize = 0;
            while (i < _.len) : (i += 1) {
                p.?[i] = _.ptr.?[i];
            }
            let j: usize = 0;
            while (j < extra.len) : (j += 1) {
                p.?[_.len + j] = extra[j];
            }
            if (_.ptr != null) {
                Bun__CronOs__bufFree(_.ptr, _.cap);
            }
        }
        _.ptr = p;
        _.len = new_len;
        _.cap = new_len;
        return true;
    }

    ~init() {
        if (_.ptr != null) {
            unsafe { Bun__CronOs__bufFree(_.ptr, _.cap); }
            _.ptr = null;
            _.len = 0;
            _.cap = 0;
        }
    }
}

/// Owned cron title with RAII drop.
pub struct OwnedTitle {
    handle: TitleHandle = null,

    fn cloneHandle(): OwnedTitle {
        if (_.handle == null) return OwnedTitle{};
        return OwnedTitle{ handle: unsafe { Bun__CronOs__titleClone(_.handle) } };
    }

    ~init() {
        if (_.handle != null) {
            unsafe { Bun__CronOs__titleDrop(_.handle); }
            _.handle = null;
        }
    }
}

/// Owned cron schedule with RAII drop.
pub struct OwnedSchedule {
    handle: ScheduleHandle = null,

    ~init() {
        if (_.handle != null) {
            unsafe { Bun__CronOs__scheduleDrop(_.handle); }
            _.handle = null;
        }
    }
}

/// Owned C-string argv list with RAII drop.
pub struct OwnedCStringList {
    handle: CStringListHandle = null,

    static fn fromParts(parts: []const []const u8): OwnedCStringList {
        let ptrs: [16]([*]const u8!)? = undefined;
        let lens: [16]usize = undefined;
        const count = if (parts.len > 16) @as(usize, 16) else parts.len;
        let i: usize = 0;
        while (i < count) : (i += 1) {
            ptrs[i] = parts[i].ptr;
            lens[i] = parts[i].len;
        }
        const h = unsafe { Bun__CronOs__cstrListNew(&ptrs[0], &lens[0], count) };
        return OwnedCStringList{ handle: h };
    }

    ~init() {
        if (_.handle != null) {
            unsafe { Bun__CronOs__cstrListDrop(_.handle); }
            _.handle = null;
        }
    }
}

/// Temporary or installed file that unlinks on drop unless `keep()` is called.
pub struct OwnedFile {
    path: OwnedBytes = OwnedBytes{},
    unlinks: bool = false,

    static fn new(move path: OwnedBytes): OwnedFile {
        return OwnedFile{ path: move path, unlinks: true };
    }

    fn pathSlice(): []const u8 {
        return _.path.asSlice();
    }

    fn keep(*_): OwnedBytes {
        _.unlinks = false;
        let out = OwnedBytes{ ptr: _.path.ptr, len: _.path.len, cap: _.path.cap };
        _.path.ptr = null;
        _.path.len = 0;
        _.path.cap = 0;
        return out;
    }

    fn disarm(*_) {
        _.unlinks = false;
    }

    ~init() {
        if (_.unlinks && _.path.ptr != null && _.path.len > 0) {
            unsafe { Bun__CronOs__unlinkPath(_.path.ptr, _.path.len); }
            _.unlinks = false;
        }
    }
}

pub enum FailureTag: u8 {
    None = 0,
    Text = 1,
    Spawn = 2,
    Read = 3,
    Exited = 4,
    Signaled = 5,
    Wait = 6,
    Stderr = 7,
    TooManyTriggers = 8,
}

/// What the promise rejects with.
pub struct Failure {
    tag: FailureTag = FailureTag.None,
    text: []const u8 = "",
    code: u8 = 0,
    sys_err: i32 = 0,
    stderr_buf: OwnedBytes = OwnedBytes{},

    static fn fromText(msg: []const u8): Failure {
        return Failure{ tag: FailureTag.Text, text: msg };
    }

    static fn fromSpawn(name: []const u8): Failure {
        return Failure{ tag: FailureTag.Spawn, text: name };
    }

    static fn fromRead(err_code: i32): Failure {
        return Failure{ tag: FailureTag.Read, sys_err: err_code };
    }

    static fn fromExited(code: u8): Failure {
        return Failure{ tag: FailureTag.Exited, code: code };
    }

    static fn fromSignaled(sig: u8): Failure {
        return Failure{ tag: FailureTag.Signaled, code: sig };
    }

    static fn fromWait(err_code: i32): Failure {
        return Failure{ tag: FailureTag.Wait, sys_err: err_code };
    }

    static fn fromStderr(move buf: OwnedBytes): Failure {
        return Failure{ tag: FailureTag.Stderr, stderr_buf: move buf };
    }

    static fn tooManyTriggers(): Failure {
        return Failure{ tag: FailureTag.TooManyTriggers };
    }

    fn isNone(): bool {
        return _.tag == FailureTag.None;
    }

    fn writeMessage(out: []u8): usize {
        if (_.tag == FailureTag.Text) {
            return copyTrunc(out, _.text);
        }
        if (_.tag == FailureTag.Spawn) {
            const p = copyTrunc(out, "Failed to spawn process: ");
            return p + copyTrunc(out[p..], _.text);
        }
        if (_.tag == FailureTag.Read) {
            const p = copyTrunc(out, "Failed to read process output: ");
            return p + copyTrunc(out[p..], sysErrNameSlice(_.sys_err));
        }
        if (_.tag == FailureTag.Exited) {
            const p = copyTrunc(out, "Process exited with code ");
            return p + writeU8Decimal(out[p..], _.code);
        }
        if (_.tag == FailureTag.Signaled) {
            const p = copyTrunc(out, "Process killed by signal ");
            return p + writeU8Decimal(out[p..], _.code);
        }
        if (_.tag == FailureTag.Wait) {
            const p = copyTrunc(out, "Failed to wait for the process: ");
            return p + copyTrunc(out[p..], sysErrNameSlice(_.sys_err));
        }
        if (_.tag == FailureTag.Stderr) {
            return copyTrunc(out, _.stderr_buf.asSlice());
        }
        if (_.tag == FailureTag.TooManyTriggers) {
            return copyTrunc(out, "Cron schedule produces too many Windows Task Scheduler triggers");
        }
        return 0;
    }

    ~init() {
        // stderr_buf is automatically released by OwnedBytes.~init().
    }
}

pub enum StepTag: u8 {
    None = 0,
    // Unix crontab
    CrontabList = 1,
    CrontabInstall = 2,
    // macOS launchd
    LaunchdBootoutOld = 3,
    LaunchdBootstrap = 4,
    LaunchdBootout = 5,
    // Windows schtasks
    SchtasksCreate = 6,
    SchtasksDelete = 7,
}

/// Multi-platform step state machine.
pub struct Step {
    tag: StepTag = StepTag.None,
    title: OwnedTitle = OwnedTitle{},
    entry: OwnedBytes = OwnedBytes{},
    has_entry: bool = false,
    file: OwnedFile = OwnedFile{},

    fn stdoutMode(): StdioKind {
        if (_.tag == StepTag.CrontabList) {
            return StdioKind.Buffer;
        }
        return StdioKind.Ignore;
    }

    fn tolerates(failure: Failure): bool {
        if (_.tag == StepTag.CrontabList) {
            return failure.tag == FailureTag.Exited && failure.code == 1;
        }
        if (_.tag == StepTag.LaunchdBootoutOld || _.tag == StepTag.LaunchdBootout) {
            return failure.tag == FailureTag.Exited || failure.tag == FailureTag.Signaled;
        }
        if (_.tag == StepTag.SchtasksDelete) {
            return failure.tag == FailureTag.Exited;
        }
        return false;
    }

    fn keepFileIfAny(*_) {
        if (_.tag == StepTag.CrontabInstall || _.tag == StepTag.LaunchdBootoutOld || _.tag == StepTag.SchtasksCreate) {
            _.file.disarm();
        }
    }

    ~init() {
        // title, entry, file are released automatically by their own ~init().
    }
}

pub struct Command {
    argv: OwnedCStringList = OwnedCStringList{},
    step: Step = Step{},

    static fn new(parts: []const []const u8, move step: Step): Command {
        return Command{
            argv: OwnedCStringList.fromParts(parts),
            step: move step,
        };
    }

    ~init() {}
}

pub enum NextTag: u8 {
    Done = 0,
    RunCommand = 1,
    Failed = 2,
}

pub struct Next {
    tag: NextTag = NextTag.Done,
    cmd: Command = Command{},
    failure: Failure = Failure{},

    static fn done(): Next {
        return Next{ tag: NextTag.Done };
    }

    static fn run(move cmd: Command): Next {
        return Next{ tag: NextTag.RunCommand, cmd: move cmd };
    }

    static fn failed(move failure: Failure): Next {
        return Next{ tag: NextTag.Failed, failure: move failure };
    }

    ~init() {}
}

pub enum ChildTag: u8 {
    None = 0,
    Running = 1,
    ExitedOk = 2,
    ExitedErr = 3,
    OutputOk = 4,
    OutputErr = 5,
}

pub struct ChildState {
    tag: ChildTag = ChildTag.None,
    exit_failure: Failure = Failure{},
    output_bytes: OwnedBytes = OwnedBytes{},
    output_err: i32 = 0,

    ~init() {}
}

/// Active OS cron job held by `OsJobs` until `finish()`.
pub struct OsJob {
    ref_count: u32 = 1,
    promise: JsPromiseStrong = null,
    global: GlobalRef = null,
    keep_alive: JsKeepAlive = null,
    has_first: bool = false,
    first: Next = Next{},
    has_step: bool = false,
    step: Step = Step{},
    child: ChildState = ChildState{},
    process: ProcessHandle = null,
    output: BufferedReaderHandle = null,

    static fn start(global: JsGlobalPtr, move first: Next): JsValue {
        let promise_val: JsValue = JS_VALUE_UNDEFINED;
        const promise = unsafe { Bun__CronOs__promiseInit(global, &promise_val) };
        const job_opt = unsafe { Bun__CronOs__jobAlloc() };
        if (job_opt == null) {
            unsafe {
                const msg = "Out of memory";
                const gref = Bun__CronOs__globalRefFrom(global);
                Bun__CronOs__promiseRejectText(promise, gref, msg.ptr, msg.len);
                Bun__CronOs__globalRefDrop(gref);
            }
            return promise_val;
        }
        const job = job_opt.?;
        unsafe {
            job.ref_count = 1;
            job.promise = promise;
            job.global = Bun__CronOs__globalRefFrom(global);
            job.keep_alive = Bun__CronOs__keepAliveActive();
            job.has_first = true;
            job.first = move first;
            job.has_step = false;
            job.step = Step{};
            job.child = ChildState{};
            job.process = null;
            job.output = Bun__CronOs__readerInit();
            Bun__CronOs__readerSetOwner(job.output, job);
        }
        const edits_one = editsOneTable();
        const has_turn = unsafe { Bun__CronOs__jobsPushAndCheckTurn(job, edits_one) };
        if (has_turn) {
            unsafe { job.runFirst(); }
        }
        return promise_val;
    }

    fn retain(*_) {
        _.ref_count += 1;
    }

    fn releaseRef(*_) {
        if (_.ref_count <= 1) {
            _.ref_count = 0;
            _.~init();
            unsafe { Bun__CronOs__jobFree(_); }
            return;
        }
        _.ref_count -= 1;
    }

    fn runFirst(*_) {
        if (!_.has_first) return;
        _.has_first = false;
        let first = move _.first;
        _.first = Next{};
        _.run(move first);
    }

    fn run(*_, move next: Next) {
        if (next.tag == NextTag.Done) {
            _.finish(Failure{});
            return;
        }
        if (next.tag == NextTag.Failed) {
            let f = move next.failure;
            next.failure = Failure{};
            _.finish(move f);
            return;
        }
        let spawn_err = Failure{};
        const proc = _.spawn(move next.cmd, *spawn_err);
        if (proc == null) {
            _.finish(move spawn_err);
            return;
        }
        unsafe { Bun__CronOs__processSetExitOwner(proc, _); }
        let status = ProcessStatusRaw{};
        const exited_now = unsafe { Bun__CronOs__processWatchOrExit(proc, &status) };
        if (exited_now) {
            _.onProcessExit(status);
        } else {
            _.process = proc;
        }
    }

    fn spawn(*_, move cmd: Command, out_err: *Failure): *!? {
        let spawned: SpawnedProcessHandle = null;
        let err_ptr: ([*]const u8!)? = null;
        let err_len: usize = 0;
        const stdout_mode = @intFromEnum(cmd.step.stdoutMode());
        const ok = unsafe {
            Bun__CronOs__spawnProcess(cmd.argv.handle, stdout_mode, &spawned, &err_ptr, &err_len)
        };
        if (!ok) {
            const name = if (err_ptr != null && err_len > 0) unsafe { err_ptr.?[0..err_len] } else "SpawnFailed";
            out_err.* = Failure.fromSpawn(name);
            return null;
        }

        let child = ChildState{ tag: ChildTag.OutputOk, output_bytes: OwnedBytes.empty() };
        const pipe = unsafe { Bun__CronOs__spawnedTakePipe(spawned) };
        if (pipe != null) {
            let read_res = ReadResultRaw{};
            const started = unsafe { Bun__CronOs__readerStartPipe(_.output, pipe, &read_res) };
            if (!started) {
                const tmp_proc = unsafe { Bun__CronOs__spawnedIntoHandle(spawned) };
                if (tmp_proc != null) unsafe { Bun__CronOs__processDrop(tmp_proc); }
                out_err.* = Failure.fromText("Failed to start reading the output");
                return null;
            }
            child = _.takeOutput(read_res);
        }
        _.step = move cmd.step;
        _.child = move child;
        _.has_step = true;
        return unsafe { Bun__CronOs__spawnedIntoHandle(spawned) };
    }

    fn takeOutput(*_, read: ReadResultRaw): ChildState {
        if (read.tag == @intFromEnum(ReadResultTag.Pending)) {
            return ChildState{ tag: ChildTag.Running };
        }
        if (read.tag == @intFromEnum(ReadResultTag.Done)) {
            let raw = OwnedBufRaw{};
            unsafe { Bun__CronOs__readerTakeBuffer(_.output, &raw); }
            return ChildState{ tag: ChildTag.OutputOk, output_bytes: OwnedBytes.fromRaw(raw) };
        }
        // As EOF does, so that a child that is still writing gets EPIPE and exits.
        unsafe { Bun__CronOs__readerDeinit(_.output); }
        return ChildState{ tag: ChildTag.OutputErr, output_err: read.err_code };
    }

    fn onIo(*_, event: IoEvent) {
        const read = unsafe { Bun__CronOs__readerRead(_.output, event) };
        let output_state = _.takeOutput(read);
        if (output_state.tag == ChildTag.Running) {
            return;
        }
        if (!_.has_step) return;
        if (_.child.tag == ChildTag.Running) {
            _.child = move output_state;
        } else if (_.child.tag == ChildTag.ExitedOk || _.child.tag == ChildTag.ExitedErr) {
            _.has_step = false;
            let step = move _.step;
            let prev_child = move _.child;
            _.step = Step{};
            _.child = ChildState{};
            const exit_ok = prev_child.tag == ChildTag.ExitedOk;
            let exit_err = move prev_child.exit_failure;
            prev_child.exit_failure = Failure{};
            _.endStep(move step, exit_ok, move exit_err, move output_state);
        }
    }

    fn onProcessExit(*_, status: ProcessStatusRaw) {
        if (status.tag == @intFromEnum(ProcessStatusTag.Running)) {
            return;
        }
        let exit_ok = false;
        let exit_err = Failure{};
        if (status.tag == @intFromEnum(ProcessStatusTag.Exited)) {
            if (status.code == 0) {
                exit_ok = true;
            } else {
                exit_err = Failure.fromExited(status.code);
            }
        } else if (status.tag == @intFromEnum(ProcessStatusTag.Signaled)) {
            exit_err = Failure.fromSignaled(status.signal);
        } else {
            exit_err = Failure.fromWait(status.err_code);
        }

        if (!_.has_step) return;
        if (_.child.tag == ChildTag.Running) {
            if (exit_ok) {
                _.child = ChildState{ tag: ChildTag.ExitedOk };
            } else {
                _.child = ChildState{ tag: ChildTag.ExitedErr, exit_failure: move exit_err };
            }
        } else if (_.child.tag == ChildTag.OutputOk || _.child.tag == ChildTag.OutputErr) {
            _.has_step = false;
            let step = move _.step;
            let out_state = move _.child;
            _.step = Step{};
            _.child = ChildState{};
            _.endStep(move step, exit_ok, move exit_err, move out_state);
        }
    }

    fn endStep(*_, move step: Step, exit_ok: bool, move exit_err: Failure, move output_state: ChildState) {
        if (_.process != null) {
            unsafe { Bun__CronOs__processDrop(_.process); }
            _.process = null;
        }
        let next = afterStep(move step, exit_ok, move exit_err, move output_state);
        _.run(move next);
    }

    fn finish(*_, move failure: Failure) {
        const scope = unsafe { Bun__CronOs__enterEventLoopScope() };
        defer unsafe { Bun__CronOs__leaveEventLoopScope(scope); }

        const removed = unsafe { Bun__CronOs__jobsRemove(_) };
        if (!removed) return;

        const promise = _.promise;
        _.promise = null;
        if (promise != null) {
            if (failure.isNone()) {
                unsafe { Bun__CronOs__promiseResolve(promise, _.global, JS_VALUE_UNDEFINED); }
            } else {
                let msg_buf: [MAX_STACK_MSG]u8 = undefined;
                const msg_len = failure.writeMessage(msg_buf[0..MAX_STACK_MSG]);
                unsafe { Bun__CronOs__promiseRejectText(promise, _.global, &msg_buf[0], msg_len); }
            }
        }

        if (editsOneTable()) {
            const next_job = unsafe { Bun__CronOs__jobsFirst() };
            if (next_job != null) {
                unsafe { next_job.?.runFirst(); }
            }
        }
        _.releaseRef();
    }

    ~init() {
        if (_.process != null) {
            unsafe { Bun__CronOs__processDrop(_.process); }
            _.process = null;
        }
        if (_.output != null) {
            unsafe { Bun__CronOs__readerDrop(_.output); }
            _.output = null;
        }
        if (_.promise != null) {
            unsafe { Bun__CronOs__promiseDrop(_.promise); }
            _.promise = null;
        }
        if (_.global != null) {
            unsafe { Bun__CronOs__globalRefDrop(_.global); }
            _.global = null;
        }
        if (_.keep_alive != null) {
            unsafe { Bun__CronOs__keepAliveDrop(_.keep_alive); }
            _.keep_alive = null;
        }
    }
}

/// Release in-flight OS cron jobs during VM teardown while keeping child input/plist files intact.
pub fn releaseJobsForVmTeardown() {
    while (true) {
        const job = unsafe { Bun__CronOs__jobsPopForTeardown() };
        if (job == null) break;
        unsafe {
            if (job.?.has_step) {
                job.?.step.keepFileIfAny();
                job.?.has_step = false;
                job.?.step = Step{};
                job.?.child = ChildState{};
            }
            job.?.releaseRef();
        }
    }
}

/// Public entry point: `Bun.cron(path, schedule, title)`
pub fn register(
    cx: JsScopePtr,
    path: CronPath,
    schedule_slice: []const u8,
    title_slice: []const u8,
): JsValue!CronOsError {
    const global = unsafe { Bun__CronOs__scopeGlobal(cx) };
    const title_handle = unsafe { Bun__CronOs__parseTitle(global, title_slice.ptr, title_slice.len) };
    if (title_handle == null) return error.InvalidArguments;
    let title = OwnedTitle{ handle: title_handle };

    const sched_handle = unsafe { Bun__CronOs__parseSchedule(global, schedule_slice.ptr, schedule_slice.len) };
    if (sched_handle == null) return error.InvalidArguments;
    let schedule = OwnedSchedule{ handle: sched_handle };

    if (unsafe { Bun__CronOs__isStandaloneExecutable(global) }) {
        throwErr(global, "Bun.cron(path, schedule, title) can't run a script from a standalone executable: use Bun.cron(schedule, handler) in this process, or register the script with `bun`");
        return error.JsException;
    }

    let script = resolveCronPath(global, path)?;
    const script_bytes = script.asSlice();

    // The path goes into a crontab line, in single quotes.
    const bad_idx = findAnyForbiddenByte(script_bytes);
    if (bad_idx < script_bytes.len) {
        const byte = script_bytes[bad_idx];
        if (byte == '\'') {
            throwInvalid(global, "Path must not contain single quotes");
        } else if (byte == '%') {
            throwInvalid(global, "Path must not contain percent signs (cron interprets % as newline)");
        } else {
            throwInvalid(global, "Path must not contain line breaks");
        }
        return error.InvalidArguments;
    }

    // Debian's cron reads `\\` as `\`, and fish reads `\'` as `'`.
    if (!unsafe { Bun__CronOs__isWindows() }) {
        if (containsDoubleBackslash(script_bytes) || hasTrailingBackslash(script_bytes)) {
            throwInvalid(global, "Path must not end with a backslash or contain two in a row");
            return error.InvalidArguments;
        }
    }

    let exe_raw = OwnedBufRaw{};
    if (!unsafe { Bun__CronOs__selfExePath(&exe_raw) }) {
        throwErr(global, "Failed to get bun executable path");
        return error.JsException;
    }
    let exe = OwnedBytes.fromRaw(exe_raw);
    const exe_bytes = exe.asSlice();
    if (findAnyForbiddenByte(exe_bytes) < exe_bytes.len) {
        throwInvalid(global, "Bun executable path contains characters (', % or a line break) that cannot be safely embedded in a crontab entry");
        return error.InvalidArguments;
    }

    let first = backendRegister(title.handle, schedule.handle, exe_bytes, script_bytes);
    return OsJob.start(global, move first);
}

/// Public entry point: `Bun.cron.remove(title)`
pub fn remove(cx: JsScopePtr, title_slice: []const u8): JsValue!CronOsError {
    const global = unsafe { Bun__CronOs__scopeGlobal(cx) };
    const title_handle = unsafe { Bun__CronOs__parseTitle(global, title_slice.ptr, title_slice.len) };
    if (title_handle == null) return error.InvalidArguments;
    let title = OwnedTitle{ handle: title_handle };

    let first = backendRemove(title.handle);
    return OsJob.start(global, move first);
}

fn resolveCronPath(global: JsGlobalPtr, path: CronPath): OwnedBytes!CronOsError {
    if (path.kind == CronPathKind.Text) {
        const text = if (path.text_ptr != null && path.text_len > 0) unsafe { path.text_ptr.?[0..path.text_len] } else "";
        if (hasFileUrlPrefix(text)) {
            let url_val: JsValue = JS_VALUE_UNDEFINED;
            if (!unsafe { Bun__CronOs__urlFromText(global, text.ptr, text.len, &url_val) }) {
                return error.JsException;
            }
            return resolveFromUrl(global, url_val);
        }
        return resolveScriptBytes(global, text);
    }
    return resolveFromUrl(global, path.url_value);
}

fn resolveFromUrl(global: JsGlobalPtr, url_val: JsValue): OwnedBytes!CronOsError {
    let url_path_raw = OwnedBufRaw{};
    if (!unsafe { Bun__CronOs__pathOfUrl(global, url_val, &url_path_raw) }) {
        return error.JsException;
    }
    let url_path = OwnedBytes.fromRaw(url_path_raw);
    return resolveScriptBytes(global, url_path.asSlice());
}

fn resolveScriptBytes(global: JsGlobalPtr, path_bytes: []const u8): OwnedBytes!CronOsError {
    let resolved_raw = OwnedBufRaw{};
    if (!unsafe { Bun__CronOs__resolveScript(global, path_bytes.ptr, path_bytes.len, &resolved_raw) }) {
        throwInvalid(global, "Failed to resolve path");
        return error.InvalidArguments;
    }
    return OwnedBytes.fromRaw(resolved_raw);
}

/// Takes `step`, so that its file is gone before the promise settles.
fn afterStep(move step: Step, exit_ok: bool, move exit_err: Failure, move output_state: ChildState): Next {
    if (output_state.tag == ChildTag.OutputErr) {
        return Next.failed(Failure.fromRead(output_state.output_err));
    }
    const output = output_state.output_bytes.asSlice();
    if (!exit_ok && !step.tolerates(exit_err)) {
        if (unsafe { Bun__CronOs__isWindows() } && exit_err.tag == FailureTag.Exited) {
            let explained_raw = OwnedBufRaw{};
            if (unsafe { Bun__CronOs__schtasksExplainFailure(output.ptr, output.len, &explained_raw) }) {
                let explained = OwnedBytes.fromRaw(explained_raw);
                if (!explained.isEmpty()) {
                    return Next.failed(Failure.fromStderr(move explained));
                }
            }
        }
        return Next.failed(move exit_err);
    }
    return advanceStep(move step, output);
}

fn advanceStep(move step: Step, output: []const u8): Next {
    if (step.tag == StepTag.CrontabList) {
        let table_raw = OwnedBufRaw{};
        unsafe { Bun__CronOs__crontabWithoutEntry(output.ptr, output.len, step.title.handle, &table_raw); }
        let table = OwnedBytes.fromRaw(table_raw);
        let suffix: []const u8 = "bun-cron-rm-tmp";
        if (step.has_entry) {
            if (!table.appendSlice(step.entry.asSlice())) {
                return Next.failed(Failure.fromText("Out of memory"));
            }
            suffix = "bun-cron-tmp";
        }
        let tmp_raw = OwnedBufRaw{};
        const rc = unsafe {
            Bun__CronOs__writeTempFile(suffix.ptr, suffix.len, table.asSlice().ptr, table.asSlice().len, &tmp_raw)
        };
        if (rc == 1) return Next.failed(Failure.fromText("Failed to create temp file"));
        if (rc == 2) return Next.failed(Failure.fromText("Failed to write temp file"));
        if (rc != 0) return Next.failed(Failure.fromText("Out of memory"));

        let file = OwnedFile.new(OwnedBytes.fromRaw(tmp_raw));
        let path_copy = OwnedBytes.cloneSlice(file.pathSlice());
        let crontab_bin = findCrontabBin();
        if (crontab_bin.isEmpty()) {
            return Next.failed(Failure.fromText("crontab not found in PATH"));
        }
        const argv_parts: [2][]const u8 = [crontab_bin.asSlice(), path_copy.asSlice()];
        let next_step = Step{ tag: StepTag.CrontabInstall, file: move file };
        return Next.run(Command.new(argv_parts[0..2], move next_step));
    }

    if (step.tag == StepTag.LaunchdBootoutOld) {
        let plist_path = step.file.keep();
        let domain_raw = OwnedBufRaw{};
        unsafe { Bun__CronOs__launchdDomain(&domain_raw); }
        let domain = OwnedBytes.fromRaw(domain_raw);
        const argv_parts: [4][]const u8 = ["/bin/launchctl", "bootout_placeholder", domain.asSlice(), plist_path.asSlice()];
        let bootstrap_parts: [4][]const u8 = ["/bin/launchctl", "bootstrap", argv_parts[2], argv_parts[3]];
        return Next.run(Command.new(bootstrap_parts[0..4], Step{ tag: StepTag.LaunchdBootstrap }));
    }

    if (step.tag == StepTag.LaunchdBootout) {
        let plist_raw = OwnedBufRaw{};
        if (!unsafe { Bun__CronOs__launchdPlistPath(step.title.handle, &plist_raw) }) {
            return Next.failed(Failure.fromText("HOME not set"));
        }
        let plist = OwnedBytes.fromRaw(plist_raw);
        unsafe { Bun__CronOs__unlinkPath(plist.ptr, plist.len); }
        return Next.done();
    }

    return Next.done();
}

fn editsOneTable(): bool {
    return unsafe { Bun__CronOs__backendKind() } == @intFromEnum(BackendKind.Crontab);
}

fn findCrontabBin(): OwnedBytes {
    let bin_raw = OwnedBufRaw{};
    if (!unsafe { Bun__CronOs__crontabFind(&bin_raw) }) {
        return OwnedBytes.empty();
    }
    return OwnedBytes.fromRaw(bin_raw);
}

fn backendRegister(
    title: TitleHandle,
    schedule: ScheduleHandle,
    exe: []const u8,
    script: []const u8,
): Next {
    const kind = unsafe { Bun__CronOs__backendKind() };
    if (kind == @intFromEnum(BackendKind.Launchd)) {
        return launchdRegister(title, schedule, exe, script);
    }
    if (kind == @intFromEnum(BackendKind.Schtasks)) {
        return schtasksRegister(title, schedule, exe, script);
    }
    return crontabRegister(title, schedule, exe, script);
}

fn backendRemove(title: TitleHandle): Next {
    const kind = unsafe { Bun__CronOs__backendKind() };
    if (kind == @intFromEnum(BackendKind.Launchd)) {
        return launchdRemove(title);
    }
    if (kind == @intFromEnum(BackendKind.Schtasks)) {
        return schtasksRemove(title);
    }
    return crontabRemove(title);
}

fn crontabRegister(
    title: TitleHandle,
    schedule: ScheduleHandle,
    exe: []const u8,
    script: []const u8,
): Next {
    let entry_raw = OwnedBufRaw{};
    if (!unsafe { Bun__CronOs__crontabEntry(title, schedule, exe.ptr, exe.len, script.ptr, script.len, &entry_raw) }) {
        return Next.failed(Failure.fromText("Failed to build crontab entry"));
    }
    let crontab_bin = findCrontabBin();
    if (crontab_bin.isEmpty()) {
        return Next.failed(Failure.fromText("crontab not found in PATH"));
    }
    const parts: [2][]const u8 = [crontab_bin.asSlice(), "-l"];
    let step = Step{
        tag: StepTag.CrontabList,
        title: OwnedTitle{ handle: unsafe { Bun__CronOs__titleClone(title) } },
        entry: OwnedBytes.fromRaw(entry_raw),
        has_entry: true,
    };
    return Next.run(Command.new(parts[0..2], move step));
}

fn crontabRemove(title: TitleHandle): Next {
    let crontab_bin = findCrontabBin();
    if (crontab_bin.isEmpty()) {
        return Next.failed(Failure.fromText("crontab not found in PATH"));
    }
    const parts: [2][]const u8 = [crontab_bin.asSlice(), "-l"];
    let step = Step{
        tag: StepTag.CrontabList,
        title: OwnedTitle{ handle: unsafe { Bun__CronOs__titleClone(title) } },
        has_entry: false,
    };
    return Next.run(Command.new(parts[0..2], move step));
}

fn launchdRegister(
    title: TitleHandle,
    schedule: ScheduleHandle,
    exe: []const u8,
    script: []const u8,
): Next {
    const dir_rc = unsafe { Bun__CronOs__launchdMakeAgentsDir() };
    if (dir_rc == 1) return Next.failed(Failure.fromText("HOME environment variable not set"));
    if (dir_rc != 0) return Next.failed(Failure.fromText("Failed to create ~/Library/LaunchAgents directory"));

    let plist_path_raw = OwnedBufRaw{};
    if (!unsafe { Bun__CronOs__launchdPlistPath(title, &plist_path_raw) }) {
        return Next.failed(Failure.fromText("HOME environment variable not set"));
    }
    let plist_path = OwnedBytes.fromRaw(plist_path_raw);

    let plist_body_raw = OwnedBufRaw{};
    if (!unsafe { Bun__CronOs__launchdPlistContent(title, schedule, exe.ptr, exe.len, script.ptr, script.len, &plist_body_raw) }) {
        return Next.failed(Failure.fromText("Failed to find a private temporary directory for the logs"));
    }
    let plist_body = OwnedBytes.fromRaw(plist_body_raw);

    let written_raw = OwnedBufRaw{};
    const wrc = unsafe {
        Bun__CronOs__writeFile(
            plist_path.asSlice().ptr,
            plist_path.asSlice().len,
            false,
            true,
            0o644,
            plist_body.asSlice().ptr,
            plist_body.asSlice().len,
            &written_raw,
        )
    };
    if (wrc == 1) return Next.failed(Failure.fromText("Failed to create plist file"));
    if (wrc != 0) return Next.failed(Failure.fromText("Failed to write plist"));

    let file = OwnedFile.new(OwnedBytes.fromRaw(written_raw));
    let svc_raw = OwnedBufRaw{};
    unsafe { Bun__CronOs__launchdBootoutService(title, &svc_raw); }
    let svc = OwnedBytes.fromRaw(svc_raw);
    const parts: [3][]const u8 = ["/bin/launchctl", "bootout", svc.asSlice()];
    let step = Step{ tag: StepTag.LaunchdBootoutOld, file: move file };
    return Next.run(Command.new(parts[0..3], move step));
}

fn launchdRemove(title: TitleHandle): Next {
    let svc_raw = OwnedBufRaw{};
    unsafe { Bun__CronOs__launchdBootoutService(title, &svc_raw); }
    let svc = OwnedBytes.fromRaw(svc_raw);
    const parts: [3][]const u8 = ["/bin/launchctl", "bootout", svc.asSlice()];
    let step = Step{
        tag: StepTag.LaunchdBootout,
        title: OwnedTitle{ handle: unsafe { Bun__CronOs__titleClone(title) } },
    };
    return Next.run(Command.new(parts[0..3], move step));
}

fn schtasksRegister(
    title: TitleHandle,
    schedule: ScheduleHandle,
    exe: []const u8,
    script: []const u8,
): Next {
    let xml_raw = OwnedBufRaw{};
    const xrc = unsafe { Bun__CronOs__schtasksTaskXml(title, schedule, exe.ptr, exe.len, script.ptr, script.len, &xml_raw) };
    if (xrc == 2) return Next.failed(Failure.tooManyTriggers());
    if (xrc != 0) return Next.failed(Failure.fromText("Failed to build task XML"));
    let xml = OwnedBytes.fromRaw(xml_raw);

    const suffix = "bun-cron-xml-tmp";
    let tmp_raw = OwnedBufRaw{};
    const wrc = unsafe {
        Bun__CronOs__writeTempFile(suffix.ptr, suffix.len, xml.asSlice().ptr, xml.asSlice().len, &tmp_raw)
    };
    if (wrc == 1) return Next.failed(Failure.fromText("Failed to create temp XML file"));
    if (wrc == 2) return Next.failed(Failure.fromText("Failed to write temp XML file"));
    if (wrc != 0) return Next.failed(Failure.fromText("Out of memory"));

    let file = OwnedFile.new(OwnedBytes.fromRaw(tmp_raw));
    let path_copy = OwnedBytes.cloneSlice(file.pathSlice());
    let name_raw = OwnedBufRaw{};
    unsafe { Bun__CronOs__schtasksTaskName(title, &name_raw); }
    let name = OwnedBytes.fromRaw(name_raw);

    const parts: [8][]const u8 = [
        "schtasks",
        "/create",
        "/xml",
        path_copy.asSlice(),
        "/tn",
        name.asSlice(),
        "/np",
        "/f",
    ];
    let step = Step{ tag: StepTag.SchtasksCreate, file: move file };
    return Next.run(Command.new(parts[0..8], move step));
}

fn schtasksRemove(title: TitleHandle): Next {
    let name_raw = OwnedBufRaw{};
    unsafe { Bun__CronOs__schtasksTaskName(title, &name_raw); }
    let name = OwnedBytes.fromRaw(name_raw);
    const parts: [5][]const u8 = ["schtasks", "/delete", "/tn", name.asSlice(), "/f"];
    return Next.run(Command.new(parts[0..5], Step{ tag: StepTag.SchtasksDelete }));
}

fn throwInvalid(global: JsGlobalPtr, msg: []const u8) {
    unsafe { Bun__CronOs__throwInvalidArgs(global, msg.ptr, msg.len); }
}

fn throwErr(global: JsGlobalPtr, msg: []const u8) {
    unsafe { Bun__CronOs__throwError(global, msg.ptr, msg.len); }
}

fn sysErrNameSlice(err_code: i32): []const u8 {
    let len: usize = 0;
    const p = unsafe { Bun__CronOs__sysErrName(err_code, &len) };
    if (p == null || len == 0) return "UNKNOWN";
    return unsafe { p.?[0..len] };
}

fn hasFileUrlPrefix(s: []const u8): bool {
    const prefix = "file://";
    if (s.len < prefix.len) return false;
    let i: usize = 0;
    while (i < prefix.len) : (i += 1) {
        if (s[i] != prefix[i]) return false;
    }
    return true;
}

fn findAnyForbiddenByte(s: []const u8): usize {
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const b = s[i];
        if (b == '\'' || b == '%' || b == '\n' || b == '\r') {
            return i;
        }
    }
    return s.len;
}

fn containsDoubleBackslash(s: []const u8): bool {
    if (s.len < 2) return false;
    let i: usize = 0;
    while (i + 1 < s.len) : (i += 1) {
        if (s[i] == '\\' && s[i + 1] == '\\') return true;
    }
    return false;
}

fn hasTrailingBackslash(s: []const u8): bool {
    return s.len > 0 && s[s.len - 1] == '\\';
}

fn copyTrunc(dst: []u8, src: []const u8): usize {
    const n = if (src.len < dst.len) src.len else dst.len;
    let i: usize = 0;
    while (i < n) : (i += 1) {
        dst[i] = src[i];
    }
    return n;
}

fn writeU8Decimal(dst: []u8, value: u8): usize {
    let digits: [3]u8 = undefined;
    let count: usize = 0;
    let v = value;
    if (v == 0) {
        digits[0] = '0';
        count = 1;
    } else {
        while (v > 0) {
            digits[count] = @as(u8, '0') + (v % 10);
            count += 1;
            v = v / 10;
        }
    }
    const n = if (count < dst.len) count else dst.len;
    let i: usize = 0;
    while (i < n) : (i += 1) {
        dst[i] = digits[count - 1 - i];
    }
    return n;
}
