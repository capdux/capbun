// Source: bun-v1.5.0 src/runtime/cli/content_mapper_process.rs | Eco: decouple

import builtin from "builtin";

//! The programs that a type check runs with `--runExternalCode`: TypeScript's content mappers,
//! which a project's `tsconfig.json` lists and which turn files such as `.vue` files into TypeScript.
//!
//! One thread owns an event loop, and everything that touches a program or its pipes happens on
//! that thread, without blocking. The threads that load the project's files only queue a command
//! for it and then wait in `Connection::wait`.

pub type LoopHandle = *!?;
pub type MiniEventLoopHandle = *!?;
pub type EventLoopHandle = *!?;
pub type EventLoopCtxHandle = *!?;
pub type ProcessHandle = *!?;
pub type SpawnResultHandle = *!?;
pub type FileHandle = *!?;
pub type ConnectionHandle = *!?;
pub type CallHandle = *!?;
pub type MapperHandle = *!?;
pub type JsonHandle = *!?;
pub type ThreadHandle = *!?;
pub type InboxArcHandle = *!?;
pub type ProgramArcHandle = *!?;
pub type StreamingWriterHandle = *!?;
pub type BufferedReaderHandle = *!?;
pub type MutexHandle = *!?;
pub type ChildRawHandle = *!?;
pub type IoEventHandle = u64;
pub type RusageHandle = *!?;

pub const INVALID_FD: i32 = -1;
pub const SIGKILL_CODE: i32 = 9;
pub const READER_FLAG_NONBLOCKING: u32 = 1 << 0;
pub const READER_FLAG_SOCKET: u32 = 1 << 1;

pub enum PollTag: u8 {
    ContentMapperWriter = 0,
    ContentMapperReader = 1,
}

pub enum ProcessExitKind: u8 {
    ContentMapper = 0,
}

pub enum FilePollFlag: u8 {
    Socket = 0,
}

pub enum ReadResultKind: u8 {
    Pending = 0,
    Done = 1,
    Err = 2,
}

pub enum WriteResultKind: u8 {
    Pending = 0,
    Done = 1,
    Err = 2,
}

pub enum WriteStatus: u8 {
    Pending = 0,
    Full = 1,
}

pub enum CallErrorKind: u8 {
    None = 0,
    NotStarted = 1,
    Failed = 2,
    Exited = 3,
}

pub enum CommandKind: u8 {
    Start = 0,
    Write = 1,
    Kill = 2,
    Stop = 3,
}

pub enum StatusKind: u8 {
    Exited = 0,
    Signaled = 1,
    Other = 2,
}

pub err MapperError {
    NotStarted,
    Failed,
    Exited,
    PipeError,
    InvalidArgument,
    SpawnThreadFailed,
}

@c pub struct RawBytes {
    ptr: ([*]u8!)? = null,
    len: usize = 0,
}

@c pub struct RawSlice {
    ptr: ([*]const u8!)? = null,
    len: usize = 0,
}

@c pub struct BegunCall {
    ok: bool = false,
    id: u64 = 0,
    request: RawBytes = RawBytes{},
    err_kind: u8 = 0,
    err_code: i32 = 0,
    err_detail: RawBytes = RawBytes{},
}

@c pub struct WaitResult {
    ok: bool = false,
    has_json: bool = false,
    json: JsonHandle = null,
    err_kind: u8 = 0,
    err_code: i32 = 0,
    err_detail: RawBytes = RawBytes{},
}

@c pub struct ProcessStatus {
    kind: u8 = 0,
    exit_code: u8 = 0,
}

@c pub struct SpawnOutcome {
    ok: bool = false,
    spawned: SpawnResultHandle = null,
    err_detail: RawBytes = RawBytes{},
}

@c pub struct PipeResult {
    ok: bool = false,
    read_kind: u8 = 0,
    err_name: RawSlice = RawSlice{},
}

@c pub struct ReceiveResult {
    ok: bool = false,
    replies: RawBytes = RawBytes{},
}

pub @c {
    fn Bun__ContentMapper__allocBytes(len: usize): ([*]u8!)?;
    fn Bun__ContentMapper__freeBytes(ptr: ([*]u8!)?, len: usize);
    fn Bun__ContentMapper__allocChildren(cap: usize): ([*]ChildRawHandle!)?;
    fn Bun__ContentMapper__reallocChildren(ptr: ([*]ChildRawHandle!)?, old_cap: usize, new_cap: usize): ([*]ChildRawHandle!)?;
    fn Bun__ContentMapper__freeChildren(ptr: ([*]ChildRawHandle!)?, cap: usize);
    fn Bun__ContentMapper__allocChild(): ChildRawHandle;
    fn Bun__ContentMapper__freeChild(child: ChildRawHandle);

    fn Bun__ContentMapper__usWakeupLoop(loop_ptr: LoopHandle);
    fn Bun__ContentMapper__configureThread();
    fn Bun__ContentMapper__miniLoopInitGlobal(): MiniEventLoopHandle;
    fn Bun__ContentMapper__miniLoopTickOnce(mini: MiniEventLoopHandle, ctx: *!?);
    fn Bun__ContentMapper__miniLoopFreeGlobal();
    fn Bun__ContentMapper__eventLoopInitMini(mini: MiniEventLoopHandle): EventLoopHandle;
    fn Bun__ContentMapper__eventLoopGetLoop(el: EventLoopHandle): LoopHandle;
    fn Bun__ContentMapper__eventLoopAsCtx(el: EventLoopHandle): EventLoopCtxHandle;

    fn Bun__ContentMapper__inboxNew(): InboxArcHandle;
    fn Bun__ContentMapper__inboxClone(inbox: InboxArcHandle): InboxArcHandle;
    fn Bun__ContentMapper__inboxDrop(inbox: InboxArcHandle);
    fn Bun__ContentMapper__inboxLock(inbox: InboxArcHandle);
    fn Bun__ContentMapper__inboxUnlock(inbox: InboxArcHandle);
    fn Bun__ContentMapper__inboxClearCommands(inbox: InboxArcHandle);
    fn Bun__ContentMapper__inboxSetStopped(inbox: InboxArcHandle, stopped: bool);
    fn Bun__ContentMapper__inboxIsStopped(inbox: InboxArcHandle): bool;
    fn Bun__ContentMapper__inboxSetClosed(inbox: InboxArcHandle, closed: bool);
    fn Bun__ContentMapper__inboxIsClosed(inbox: InboxArcHandle): bool;
    fn Bun__ContentMapper__inboxSetEventLoop(inbox: InboxArcHandle, loop_ptr: LoopHandle);
    fn Bun__ContentMapper__inboxGetEventLoop(inbox: InboxArcHandle): LoopHandle;
    fn Bun__ContentMapper__inboxPushCommand(inbox: InboxArcHandle, kind: u8, program: ProgramArcHandle, bytes_ptr: ([*]u8!)?, bytes_len: usize);
    fn Bun__ContentMapper__inboxTakeCommandsLen(inbox: InboxArcHandle): usize;
    fn Bun__ContentMapper__inboxPopCommand(inbox: InboxArcHandle, out_kind: *u8!, out_program: *ProgramArcHandle!, out_bytes: *RawBytes!): bool;

    fn Bun__ContentMapper__programsListNew(): MutexHandle;
    fn Bun__ContentMapper__programsListDrop(list: MutexHandle);
    fn Bun__ContentMapper__programsListFindOrInsert(list: MutexHandle, call: CallHandle, out_inserted: *bool!): ProgramArcHandle;
    fn Bun__ContentMapper__programsListFindByMapper(list: MutexHandle, mapper: MapperHandle): ProgramArcHandle;
    fn Bun__ContentMapper__programsListEndAllClosed(list: MutexHandle, detail_ptr: ([*]const u8!)?, detail_len: usize);
    fn Bun__ContentMapper__programClone(program: ProgramArcHandle): ProgramArcHandle;
    fn Bun__ContentMapper__programDrop(program: ProgramArcHandle);
    fn Bun__ContentMapper__programPtrEq(a: ProgramArcHandle, b: ProgramArcHandle): bool;
    fn Bun__ContentMapper__programConnection(program: ProgramArcHandle): ConnectionHandle;

    fn Bun__ContentMapper__connectionBegin(conn: ConnectionHandle, call: CallHandle): BegunCall;
    fn Bun__ContentMapper__connectionWait(conn: ConnectionHandle, id: u64, has_timeout: bool, timeout_ms: u64): WaitResult;
    fn Bun__ContentMapper__connectionEnd(conn: ConnectionHandle, err_kind: u8, exit_code: i32, detail_ptr: ([*]const u8!)?, detail_len: usize);
    fn Bun__ContentMapper__callTimeoutSeconds(call: CallHandle, out_has: *bool!): u32;
    fn Bun__ContentMapper__envTestTimeoutMs(out_has: *bool!): u64;

    fn Bun__ContentMapper__spawnIoThread(inbox: InboxArcHandle, out_err: *RawBytes!): ThreadHandle;
    fn Bun__ContentMapper__joinIoThread(handle: ThreadHandle);

    fn Bun__ContentMapper__spawnProgram(program: ProgramArcHandle): SpawnOutcome;
    fn Bun__ContentMapper__spawnTakeStdin(spawned: SpawnResultHandle): FileHandle;
    fn Bun__ContentMapper__spawnTakeStdout(spawned: SpawnResultHandle): FileHandle;
    fn Bun__ContentMapper__spawnToProcessHandle(spawned: SpawnResultHandle, el: EventLoopHandle): ProcessHandle;
    fn Bun__ContentMapper__processDrop(proc: ProcessHandle);
    fn Bun__ContentMapper__processSetExitHandler(proc: ProcessHandle, kind: u8, child: ChildRawHandle);
    fn Bun__ContentMapper__processWatchOrExit(proc: ProcessHandle, rusage: RusageHandle): bool;
    fn Bun__ContentMapper__processHasExited(proc: ProcessHandle): bool;
    fn Bun__ContentMapper__processKill(proc: ProcessHandle, sig: i32);
    fn Bun__ContentMapper__rusageAllocZeroed(): RusageHandle;
    fn Bun__ContentMapper__rusageFree(rusage: RusageHandle);

    fn Bun__ContentMapper__fileSetNonblocking(file: FileHandle);
    fn Bun__ContentMapper__streamingWriterNew(): StreamingWriterHandle;
    fn Bun__ContentMapper__streamingWriterDrop(w: StreamingWriterHandle);
    fn Bun__ContentMapper__streamingWriterSetOwner(w: StreamingWriterHandle, tag: u8, child: ChildRawHandle);
    fn Bun__ContentMapper__streamingWriterStartExclusivePipe(w: StreamingWriterHandle, child: ChildRawHandle, ctx: EventLoopCtxHandle, file: FileHandle): PipeResult;
    fn Bun__ContentMapper__streamingWriterSetPollFlag(w: StreamingWriterHandle, flag: u8);
    fn Bun__ContentMapper__streamingWriterWrite(w: StreamingWriterHandle, child: ChildRawHandle, ptr: ([*]const u8!)?, len: usize): u8;
    fn Bun__ContentMapper__streamingWriterOnIo(w: StreamingWriterHandle, child: ChildRawHandle, event: IoEventHandle);
    fn Bun__ContentMapper__streamingWriterEnd(w: StreamingWriterHandle, child: ChildRawHandle);

    fn Bun__ContentMapper__bufferedReaderNew(): BufferedReaderHandle;
    fn Bun__ContentMapper__bufferedReaderDrop(r: BufferedReaderHandle);
    fn Bun__ContentMapper__bufferedReaderSetOwner(r: BufferedReaderHandle, tag: u8, child: ChildRawHandle);
    fn Bun__ContentMapper__bufferedReaderUpdateFlags(r: BufferedReaderHandle, flags: u32);
    fn Bun__ContentMapper__bufferedReaderStartExclusivePipe(r: BufferedReaderHandle, ctx: EventLoopCtxHandle, file: FileHandle): PipeResult;
    fn Bun__ContentMapper__bufferedReaderReadChunks(r: BufferedReaderHandle, ctx: EventLoopCtxHandle, has_event: bool, event: IoEventHandle, child: ChildRawHandle): u8;
    fn Bun__ContentMapper__bufferedReaderTryRead(r: BufferedReaderHandle, out_has: *bool!): IoEventHandle;
    fn Bun__ContentMapper__bufferedReaderIsDone(r: BufferedReaderHandle): bool;
    fn Bun__ContentMapper__bufferedReaderGetFd(r: BufferedReaderHandle): i32;
    fn Bun__ContentMapper__bufferedReaderDeinit(r: BufferedReaderHandle);

    fn Bun__ContentMapper__receiveChunk(conn: ConnectionHandle, ptr: ([*]const u8!)?, len: usize): ReceiveResult;
}

const CLOSED_MSG: string = "ipc: connection closed";

/// Owned byte buffer with deterministic RAII release.
pub struct OwnedBytes {
    ptr: ([*]u8!)? = null,
    len: usize = 0,

    static fn fromRaw(raw: RawBytes): OwnedBytes {
        return OwnedBytes{ ptr: raw.ptr, len: raw.len };
    }

    fn slice(): []const u8 {
        if (_.len == 0) return "";
        if (p := _.ptr) {
            return unsafe { p[0.._.len] };
        }
        return "";
    }

    fn isEmpty(): bool {
        return _.len == 0;
    }

    ~init() {
        if (p := _.ptr) {
            const n = _.len;
            _.ptr = null;
            _.len = 0;
            unsafe { Bun__ContentMapper__freeBytes(p, n); }
        }
    }
}

/// Owned error detail from a content mapper call.
pub struct CallError {
    kind: CallErrorKind = CallErrorKind.None,
    exit_code: i32 = 0,
    detail: OwnedBytes = OwnedBytes{},

    static fn closed(): CallError {
        return CallError{
            kind: CallErrorKind.Failed,
            exit_code: 0,
            detail: OwnedBytes{},
        };
    }

    ~init() {
        // `detail` is deterministically cleaned up by its own `~init()`.
    }
}

/// Stops the programs of one `Programs` after another, from any thread and at any time.
pub struct KillSwitch {
    inbox: InboxArcHandle = null,

    static fn create(): KillSwitch {
        return KillSwitch{
            inbox: unsafe { Bun__ContentMapper__inboxNew() },
        };
    }

    fn cloneHandle(): KillSwitch {
        if (_.inbox == null) return KillSwitch{};
        return KillSwitch{
            inbox: unsafe { Bun__ContentMapper__inboxClone(_.inbox) },
        };
    }

    /// Doesn't wait for the programs to exit. `Programs.close` does.
    fn stop() {
        if (_.inbox == null) return;
        unsafe {
            Bun__ContentMapper__inboxLock(_.inbox);
            Bun__ContentMapper__inboxSetStopped(_.inbox, true);
            Bun__ContentMapper__inboxUnlock(_.inbox);
        }
        * = _.sendStop();
    }

    fn sendCommand(kind: CommandKind, program: ProgramArcHandle, bytes_ptr: ([*]u8!)?, bytes_len: usize): bool {
        if (_.inbox == null) return false;
        unsafe { Bun__ContentMapper__inboxLock(_.inbox); }
        if (unsafe { Bun__ContentMapper__inboxIsClosed(_.inbox) }) {
            unsafe { Bun__ContentMapper__inboxUnlock(_.inbox); }
            return false;
        }
        if (kind == CommandKind.Stop) {
            unsafe { Bun__ContentMapper__inboxSetClosed(_.inbox, true); }
        }
        unsafe {
            Bun__ContentMapper__inboxPushCommand(_.inbox, u8(kind), program, bytes_ptr, bytes_len);
            const loop_ptr = Bun__ContentMapper__inboxGetEventLoop(_.inbox);
            if (loop_ptr != null) {
                Bun__ContentMapper__usWakeupLoop(loop_ptr);
            }
            Bun__ContentMapper__inboxUnlock(_.inbox);
        }
        return true;
    }

    fn sendStart(program: ProgramArcHandle): bool {
        const cloned = unsafe { Bun__ContentMapper__programClone(program) };
        if (!_.sendCommand(CommandKind.Start, cloned, null, 0)) {
            unsafe { Bun__ContentMapper__programDrop(cloned); }
            return false;
        }
        return true;
    }

    fn sendWrite(program: ProgramArcHandle, bytes: RawBytes): bool {
        const cloned = unsafe { Bun__ContentMapper__programClone(program) };
        if (!_.sendCommand(CommandKind.Write, cloned, bytes.ptr, bytes.len)) {
            unsafe {
                Bun__ContentMapper__programDrop(cloned);
                if (bytes.ptr != null) {
                    Bun__ContentMapper__freeBytes(bytes.ptr, bytes.len);
                }
            }
            return false;
        }
        return true;
    }

    fn sendKill(program: ProgramArcHandle): bool {
        const cloned = unsafe { Bun__ContentMapper__programClone(program) };
        if (!_.sendCommand(CommandKind.Kill, cloned, null, 0)) {
            unsafe { Bun__ContentMapper__programDrop(cloned); }
            return false;
        }
        return true;
    }

    fn sendStop(): bool {
        return _.sendCommand(CommandKind.Stop, null, null, 0);
    }

    ~init() {
        if (_.inbox != null) {
            const h = _.inbox;
            _.inbox = null;
            unsafe { Bun__ContentMapper__inboxDrop(h); }
        }
    }
}

/// Starts the programs and passes messages between them and the checker.
pub struct Programs {
    inbox: KillSwitch = KillSwitch{},
    programs: MutexHandle = null,
    io_thread: ThreadHandle = null,

    /// The last `Programs` of `switch` has to be dropped by now.
    static fn stoppedBy(move ks: KillSwitch): Programs {
        if (ks.inbox != null) {
            unsafe {
                Bun__ContentMapper__inboxLock(ks.inbox);
                Bun__ContentMapper__inboxClearCommands(ks.inbox);
                const stopped = Bun__ContentMapper__inboxIsStopped(ks.inbox);
                Bun__ContentMapper__inboxSetClosed(ks.inbox, stopped);
                Bun__ContentMapper__inboxUnlock(ks.inbox);
            }
        }
        return Programs{
            inbox: move ks,
            programs: unsafe { Bun__ContentMapper__programsListNew() },
            io_thread: null,
        };
    }

    fn startIoThread(*_): OwnedBytes? {
        if (_.io_thread != null) return null;
        if (_.inbox.inbox != null) {
            unsafe { Bun__ContentMapper__inboxLock(_.inbox.inbox); }
            const closed = unsafe { Bun__ContentMapper__inboxIsClosed(_.inbox.inbox) };
            unsafe { Bun__ContentMapper__inboxUnlock(_.inbox.inbox); }
            if (closed) return null;
        }
        const inbox_clone = unsafe { Bun__ContentMapper__inboxClone(_.inbox.inbox) };
        let err_raw = RawBytes{};
        const handle = unsafe { Bun__ContentMapper__spawnIoThread(inbox_clone, &err_raw) };
        if (handle == null) {
            unsafe { Bun__ContentMapper__inboxDrop(inbox_clone); }
            return OwnedBytes.fromRaw(err_raw);
        }
        _.io_thread = handle;
        return null;
    }

    /// Returns the program that `call` is for. The first call starts it.
    fn programFor(*_, call_handle: CallHandle): ProgramArcHandle {
        let inserted: bool = false;
        const program = unsafe { Bun__ContentMapper__programsListFindOrInsert(_.programs, call_handle, &inserted) };
        if (!inserted) {
            return program;
        }
        const conn = unsafe { Bun__ContentMapper__programConnection(program) };
        const start_err = _.startIoThread();
        if (detail := start_err) {
            const s = detail.slice();
            unsafe { Bun__ContentMapper__connectionEnd(conn, u8(CallErrorKind.NotStarted), 0, s.ptr, s.len); }
        } else if (!_.inbox.sendStart(program)) {
            unsafe { Bun__ContentMapper__connectionEnd(conn, u8(CallErrorKind.Failed), 0, CLOSED_MSG.ptr, CLOSED_MSG.len); }
        }
        return program;
    }

    fn call(*_, call_handle: CallHandle): WaitResult {
        const program = _.programFor(call_handle);
        const conn = unsafe { Bun__ContentMapper__programConnection(program) };
        const begun = unsafe { Bun__ContentMapper__connectionBegin(conn, call_handle) };
        if (!begun.ok) {
            unsafe { Bun__ContentMapper__programDrop(program); }
            return WaitResult{
                ok: false,
                has_json: false,
                json: null,
                err_kind: begun.err_kind,
                err_code: begun.err_code,
                err_detail: begun.err_detail,
            };
        }
        if (!_.inbox.sendWrite(program, begun.request)) {
            unsafe { Bun__ContentMapper__connectionEnd(conn, u8(CallErrorKind.Failed), 0, CLOSED_MSG.ptr, CLOSED_MSG.len); }
        }
        let has_secs: bool = false;
        const secs = unsafe { Bun__ContentMapper__callTimeoutSeconds(call_handle, &has_secs) };
        let has_timeout: bool = false;
        let timeout_ms: u64 = 0;
        if (has_secs) {
            has_timeout = true;
            let has_override: bool = false;
            const override_ms = unsafe { Bun__ContentMapper__envTestTimeoutMs(&has_override) };
            if (has_override && secs > 0) {
                timeout_ms = override_ms;
            } else {
                timeout_ms = u64(secs) * 1000;
            }
        }
        const waited = unsafe { Bun__ContentMapper__connectionWait(conn, begun.id, has_timeout, timeout_ms) };
        unsafe { Bun__ContentMapper__programDrop(program); }
        return waited;
    }

    fn stop(*_, mapper: MapperHandle) {
        const program = unsafe { Bun__ContentMapper__programsListFindByMapper(_.programs, mapper) };
        if (program == null) return;
        const conn = unsafe { Bun__ContentMapper__programConnection(program) };
        unsafe { Bun__ContentMapper__connectionEnd(conn, u8(CallErrorKind.Failed), 0, CLOSED_MSG.ptr, CLOSED_MSG.len); }
        * = _.inbox.sendKill(program);
        unsafe { Bun__ContentMapper__programDrop(program); }
    }

    fn close(*_) {
        * = _.inbox.sendStop();
        if (_.io_thread != null) {
            const h = _.io_thread;
            _.io_thread = null;
            unsafe { Bun__ContentMapper__joinIoThread(h); }
        }
        if (_.programs != null) {
            unsafe { Bun__ContentMapper__programsListEndAllClosed(_.programs, CLOSED_MSG.ptr, CLOSED_MSG.len); }
        }
    }

    ~init() {
        _.close();
        if (_.programs != null) {
            const p = _.programs;
            _.programs = null;
            unsafe { Bun__ContentMapper__programsListDrop(p); }
        }
    }
}

/// Owned list of heap-allocated `MapperChild` pointers with deterministic RAII cleanup.
struct ChildList {
    ptr: ([*]ChildRawHandle!)? = null,
    len: usize = 0,
    cap: usize = 0,

    fn push(*_, child: *MapperChild!) {
        if (_.len >= _.cap) {
            const new_cap: usize = if (_.cap == 0) 4 else _.cap * 2;
            const next = if (p := _.ptr)
                unsafe { Bun__ContentMapper__reallocChildren(p, _.cap, new_cap) }
            else
                unsafe { Bun__ContentMapper__allocChildren(new_cap) };
            if (next == null) {
                let c_mut = child;
                unsafe {
                    c_mut.deinitFields();
                    Bun__ContentMapper__freeChild(@ptrCast(c_mut));
                }
                return;
            }
            _.ptr = next;
            _.cap = new_cap;
        }
        if (_.ptr != null) {
            let p = _.ptr.?;
            unsafe { p[_.len] = @ptrCast(child); }
            _.len += 1;
        }
    }

    fn findOfProgram(program: ProgramArcHandle): (*MapperChild!)? {
        if (p := _.ptr) {
            let i: usize = 0;
            while (i < _.len) : (i += 1) {
                const raw = unsafe { p[i] };
                if (raw != null) {
                    const c: *MapperChild! = unsafe { @ptrCast(@alignCast(raw.?)) };
                    if (unsafe { Bun__ContentMapper__programPtrEq(c.program, program) }) {
                        return c;
                    }
                }
            }
        }
        return null;
    }

    fn allExited(): bool {
        if (p := _.ptr) {
            let i: usize = 0;
            while (i < _.len) : (i += 1) {
                const raw = unsafe { p[i] };
                if (raw != null) {
                    const c: *MapperChild! = unsafe { @ptrCast(@alignCast(raw.?)) };
                    if (!unsafe { c.has_exited }) return false;
                }
            }
        }
        return true;
    }

    ~init() {
        if (p := _.ptr) {
            let i: usize = 0;
            while (i < _.len) : (i += 1) {
                const raw = unsafe { p[i] };
                if (raw != null) {
                    let c: *MapperChild! = unsafe { @ptrCast(@alignCast(raw.?)) };
                    unsafe {
                        c.deinitFields();
                        Bun__ContentMapper__freeChild(raw);
                    }
                }
            }
            unsafe { Bun__ContentMapper__freeChildren(p, _.cap); }
        }
        _.ptr = null;
        _.len = 0;
        _.cap = 0;
    }
}

/// A running program (`Child` in Rust). Only the I/O thread uses it.
pub struct MapperChild {
    program: ProgramArcHandle = null,
    event_loop: EventLoopHandle = null,
    process: ProcessHandle = null,
    stdin: StreamingWriterHandle = null,
    stdout: BufferedReaderHandle = null,
    has_exited: bool = false,

    /// Starts `program`. If that fails, its connection ends with the reason, and there's no child.
    static fn start(program: ProgramArcHandle, event_loop: EventLoopHandle): (*MapperChild!)? {
        const outcome = unsafe { Bun__ContentMapper__spawnProgram(program) };
        if (!outcome.ok) {
            const conn = unsafe { Bun__ContentMapper__programConnection(program) };
            const detail = OwnedBytes.fromRaw(outcome.err_detail);
            const s = detail.slice();
            unsafe {
                Bun__ContentMapper__connectionEnd(conn, u8(CallErrorKind.NotStarted), 0, s.ptr, s.len);
                Bun__ContentMapper__programDrop(program);
            }
            return null;
        }
        return MapperChild.adopt(program, event_loop, outcome.spawned);
    }

    /// Watches the new process and its pipes.
    static fn adopt(program: ProgramArcHandle, event_loop: EventLoopHandle, spawned: SpawnResultHandle): (*MapperChild!)? {
        const stdin_file = unsafe { Bun__ContentMapper__spawnTakeStdin(spawned) };
        const stdout_file = unsafe { Bun__ContentMapper__spawnTakeStdout(spawned) };
        const proc = unsafe { Bun__ContentMapper__spawnToProcessHandle(spawned, event_loop) };
        const child_raw = unsafe { Bun__ContentMapper__allocChild() };
        if (child_raw == null) {
            unsafe {
                Bun__ContentMapper__processDrop(proc);
                Bun__ContentMapper__programDrop(program);
            }
            return null;
        }
        let child: *MapperChild! = unsafe { @ptrCast(@alignCast(child_raw.?)) };
        unsafe {
            child.program = program;
            child.event_loop = event_loop;
            child.process = proc;
            child.stdin = Bun__ContentMapper__streamingWriterNew();
            child.stdout = Bun__ContentMapper__bufferedReaderNew();
            child.has_exited = false;
            Bun__ContentMapper__streamingWriterSetOwner(child.stdin, u8(PollTag.ContentMapperWriter), child_raw);
            Bun__ContentMapper__bufferedReaderSetOwner(child.stdout, u8(PollTag.ContentMapperReader), child_raw);
        }
        const pipe_res = unsafe { child.startPipes(stdin_file, stdout_file) };
        unsafe {
            Bun__ContentMapper__processSetExitHandler(child.process, u8(ProcessExitKind.ContentMapper), child_raw);
            const rusage = Bun__ContentMapper__rusageAllocZeroed();
            * = Bun__ContentMapper__processWatchOrExit(child.process, rusage);
            Bun__ContentMapper__rusageFree(rusage);
        }
        if (!pipe_res.ok) {
            let msg_buf: [128]u8 = undefined;
            const prefix = "pipe: ";
            let pos: usize = 0;
            while (pos < prefix.len) : (pos += 1) {
                msg_buf[pos] = prefix[pos];
            }
            if (p := pipe_res.err_name.ptr) {
                let i: usize = 0;
                while (i < pipe_res.err_name.len && pos < 128) : (i += 1) {
                    msg_buf[pos] = unsafe { p[i] };
                    pos += 1;
                }
            }
            const conn = unsafe { child.connection() };
            unsafe { Bun__ContentMapper__connectionEnd(conn, u8(CallErrorKind.NotStarted), 0, msg_buf[0..pos].ptr, pos); }
            unsafe { child.kill(); }
        }
        return child;
    }

    fn startPipes(*_, stdin_file: FileHandle, stdout_file: FileHandle): PipeResult {
        if (stdin_file == null || stdout_file == null) {
            const name = "EBADF";
            return PipeResult{ ok: false, read_kind: u8(ReadResultKind.Err), err_name: RawSlice{ ptr: name.ptr, len: name.len } };
        }
        unsafe {
            Bun__ContentMapper__fileSetNonblocking(stdin_file);
            Bun__ContentMapper__fileSetNonblocking(stdout_file);
        }
        const ctx = unsafe { Bun__ContentMapper__eventLoopAsCtx(_.event_loop) };
        const w_res = unsafe { Bun__ContentMapper__streamingWriterStartExclusivePipe(_.stdin, &_, ctx, stdin_file) };
        if (!w_res.ok) return w_res;
        if (builtin.os.tag != .windows) {
            unsafe { Bun__ContentMapper__streamingWriterSetPollFlag(_.stdin, u8(FilePollFlag.Socket)); }
        }
        unsafe { Bun__ContentMapper__bufferedReaderUpdateFlags(_.stdout, READER_FLAG_NONBLOCKING | READER_FLAG_SOCKET); }
        const r_res = unsafe { Bun__ContentMapper__bufferedReaderStartExclusivePipe(_.stdout, ctx, stdout_file) };
        if (!r_res.ok || r_res.read_kind == u8(ReadResultKind.Err)) {
            return PipeResult{ ok: false, read_kind: u8(ReadResultKind.Err), err_name: r_res.err_name };
        }
        return PipeResult{ ok: true, read_kind: r_res.read_kind, err_name: RawSlice{} };
    }

    fn connection(): ConnectionHandle {
        return unsafe { Bun__ContentMapper__programConnection(_.program) };
    }

    fn write(*_, bytes: []const u8) {
        const res = unsafe { Bun__ContentMapper__streamingWriterWrite(_.stdin, &_, bytes.ptr, bytes.len) };
        if (res == u8(WriteResultKind.Err) || res == u8(WriteResultKind.Done)) {
            _.kill();
        }
    }

    /// Every failure ends here: the process is killed, and `onProcessExit` then ends the connection.
    fn kill(*_) {
        if (_.process != null) {
            if (!unsafe { Bun__ContentMapper__processHasExited(_.process) }) {
                unsafe { Bun__ContentMapper__processKill(_.process, SIGKILL_CODE); }
            }
        }
    }

    fn onWriterIo(*_, event: IoEventHandle) {
        unsafe { Bun__ContentMapper__streamingWriterOnIo(_.stdin, &_, event); }
    }

    fn onIo(*_, event: IoEventHandle) {
        _.read(true, event);
    }

    fn read(*_, has_event: bool, event: IoEventHandle) {
        const ctx = unsafe { Bun__ContentMapper__eventLoopAsCtx(_.event_loop) };
        const res = unsafe { Bun__ContentMapper__bufferedReaderReadChunks(_.stdout, ctx, has_event, event, &_) };
        if (res == u8(ReadResultKind.Done) || res == u8(ReadResultKind.Err)) {
            _.kill();
        }
    }

    /// Returns false to stop reading.
    fn onReadChunk(*_, chunk: []const u8): bool {
        const res = unsafe { Bun__ContentMapper__receiveChunk(_.connection(), chunk.ptr, chunk.len) };
        if (!res.ok) {
            _.kill();
            return false;
        }
        const replies = OwnedBytes.fromRaw(res.replies);
        if (!replies.isEmpty()) {
            _.write(replies.slice());
        }
        return true;
    }

    fn onProcessExit(*_, status: ProcessStatus) {
        _.has_exited = true;
        if (builtin.os.tag == .windows) {
            let has_ev: bool = false;
            const ev = unsafe { Bun__ContentMapper__bufferedReaderTryRead(_.stdout, &has_ev) };
            if (has_ev) {
                _.read(true, ev);
            }
        } else {
            const done = unsafe { Bun__ContentMapper__bufferedReaderIsDone(_.stdout) };
            const fd = unsafe { Bun__ContentMapper__bufferedReaderGetFd(_.stdout) };
            if (!done && fd != INVALID_FD) {
                _.read(false, 0);
            }
        }
        if (!unsafe { Bun__ContentMapper__bufferedReaderIsDone(_.stdout) }) {
            unsafe { Bun__ContentMapper__bufferedReaderDeinit(_.stdout); }
        }
        unsafe { Bun__ContentMapper__streamingWriterEnd(_.stdin, &_); }
        const code: i32 = if (status.kind == u8(StatusKind.Exited)) i32(status.exit_code) else -1;
        unsafe { Bun__ContentMapper__connectionEnd(_.connection(), u8(CallErrorKind.Exited), code, null, 0); }
    }

    fn onWrite(written: usize, status: WriteStatus) {
        * = written;
        * = status;
    }

    fn onError(*_) {
        _.kill();
    }

    fn onClose() {}

    fn deinitFields(*_) {
        if (_.process != null) {
            const p = _.process;
            _.process = null;
            unsafe { Bun__ContentMapper__processDrop(p); }
        }
        if (_.stdin != null) {
            const w = _.stdin;
            _.stdin = null;
            unsafe { Bun__ContentMapper__streamingWriterDrop(w); }
        }
        if (_.stdout != null) {
            const r = _.stdout;
            _.stdout = null;
            unsafe { Bun__ContentMapper__bufferedReaderDrop(r); }
        }
        if (_.program != null) {
            const prog = _.program;
            _.program = null;
            unsafe { Bun__ContentMapper__programDrop(prog); }
        }
    }

    ~init() {
        _.deinitFields();
    }
}

/// Runs the dedicated I/O thread event loop for all content mapper child processes.
pub fn runIoThread(inbox: InboxArcHandle) {
    unsafe { Bun__ContentMapper__configureThread(); }
    const mini = unsafe { Bun__ContentMapper__miniLoopInitGlobal() };
    const event_loop = unsafe { Bun__ContentMapper__eventLoopInitMini(mini) };
    const raw_loop = unsafe { Bun__ContentMapper__eventLoopGetLoop(event_loop) };
    unsafe {
        Bun__ContentMapper__inboxLock(inbox);
        Bun__ContentMapper__inboxSetEventLoop(inbox, raw_loop);
        Bun__ContentMapper__inboxUnlock(inbox);
    }

    let children = ChildList{};
    let is_stopping: bool = false;
    while (true) {
        unsafe { Bun__ContentMapper__inboxLock(inbox); }
        const count = unsafe { Bun__ContentMapper__inboxTakeCommandsLen(inbox) };
        let idx: usize = 0;
        while (idx < count) : (idx += 1) {
            let kind_u8: u8 = 0;
            let prog: ProgramArcHandle = null;
            let raw_bytes = RawBytes{};
            const got = unsafe { Bun__ContentMapper__inboxPopCommand(inbox, &kind_u8, &prog, &raw_bytes) };
            if (!got) break;
            unsafe { Bun__ContentMapper__inboxUnlock(inbox); }
            if (kind_u8 == u8(CommandKind.Start)) {
                if (child := MapperChild.start(prog, event_loop)) {
                    children.push(child);
                }
            } else if (kind_u8 == u8(CommandKind.Write)) {
                const payload = OwnedBytes.fromRaw(raw_bytes);
                const child_opt = children.findOfProgram(prog);
                if (child_opt != null) {
                    let c: *MapperChild! = child_opt.?;
                    unsafe { c.write(payload.slice()); }
                }
                unsafe { Bun__ContentMapper__programDrop(prog); }
            } else if (kind_u8 == u8(CommandKind.Kill)) {
                const child_opt = children.findOfProgram(prog);
                if (child_opt != null) {
                    let c: *MapperChild! = child_opt.?;
                    unsafe { c.kill(); }
                }
                unsafe { Bun__ContentMapper__programDrop(prog); }
            } else if (kind_u8 == u8(CommandKind.Stop)) {
                is_stopping = true;
                if (p := children.ptr) {
                    let i: usize = 0;
                    while (i < children.len) : (i += 1) {
                        const raw = unsafe { p[i] };
                        if (raw != null) {
                            let c: *MapperChild! = unsafe { @ptrCast(@alignCast(raw.?)) };
                            unsafe { c.kill(); }
                        }
                    }
                }
            }
            unsafe { Bun__ContentMapper__inboxLock(inbox); }
        }
        unsafe { Bun__ContentMapper__inboxUnlock(inbox); }

        if (is_stopping && children.allExited()) {
            break;
        }
        unsafe { Bun__ContentMapper__miniLoopTickOnce(mini, null); }
    }

    unsafe {
        Bun__ContentMapper__inboxLock(inbox);
        Bun__ContentMapper__inboxSetEventLoop(inbox, null);
        Bun__ContentMapper__inboxUnlock(inbox);
    }
    if (p := children.ptr) {
        let i: usize = 0;
        while (i < children.len) : (i += 1) {
            const raw = unsafe { p[i] };
            if (raw != null) {
                let c: *MapperChild! = unsafe { @ptrCast(@alignCast(raw.?)) };
                unsafe {
                    if (c.process != null) {
                        Bun__ContentMapper__processDrop(c.process);
                        c.process = null;
                    }
                }
            }
        }
    }
    unsafe { Bun__ContentMapper__miniLoopFreeGlobal(); }
    // `children` is deterministically destroyed on scope exit via `~init()`.
}

/// Callback invoked by `ProcessExit` for `ProcessExitKind.ContentMapper`.
pub fn onContentMapperProcessExit(child: (*MapperChild!)?, status: ProcessStatus) {
    if (child != null) {
        const exit_fn = MapperChild.onProcessExit;
        unsafe { exit_fn(child.?, status); }
    }
}

/// Callback invoked by `BufferedReader` for each incoming stdout chunk.
pub fn onContentMapperReadChunk(child: (*MapperChild!)?, ptr: ([*]const u8!)?, len: usize): bool {
    if (child != null) {
        const chunk_fn = MapperChild.onReadChunk;
        if (len == 0 || ptr == null) {
            return unsafe { chunk_fn(child.?, "") };
        }
        const slice = unsafe { ptr.?[0..len] };
        return unsafe { chunk_fn(child.?, slice) };
    }
    return false;
}
