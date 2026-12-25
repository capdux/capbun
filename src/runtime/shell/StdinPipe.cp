// Source: bun-v1.5.0 src/runtime/shell/StdinPipe.rs | Eco: bun-only

//! `< ${response}` when the body is a stream: it is piped into the command's stdin as it arrives.

import builtin from "builtin";

pub type ShellInterpreterPtr = *!?;
pub type JSGlobalObjectPtr = *!?;
pub type JSValue = i64;
pub type BodyValuePtr = *!?;
pub type ReadableStreamPtr = *!?;
pub type FileSinkPtr = *!?;
pub type StrongPtr = *!?;
pub type EventLoopPtr = *!?;
pub type EventLoopEnteredPtr = *!?;
pub type GraphContextPtr = *!?;
pub type JsThreadPtr = *!?;
pub type SysErrorPtr = *!?;
pub type FileHandle = i64;

pub const INVALID_FILE: FileHandle = -1;
pub const PIPE_BUF_SIZE_MACOS: i32 = 1024 * 512;

pub err StdinPipeError {
    JsException,
    SysFailure,
}

pub enum PromiseStatus: u8 {
    Pending = 0,
    Fulfilled = 1,
    Rejected = 2,
    NotAPromise = 3,
}

pub @c {
    fn Bun__ShellInterpreter__resolveThread(
        interp: ShellInterpreterPtr,
        global: JSGlobalObjectPtr,
    ): JsThreadPtr;
    fn Bun__ShellInterpreter__eventLoop(interp: ShellInterpreterPtr): EventLoopPtr;
    fn Bun__JsThread__context(cx: JsThreadPtr): GraphContextPtr;

    fn Bun__BodyValue__streamUnlessAtHand(
        body: BodyValuePtr,
        cx: JsThreadPtr,
        out_stream: *ReadableStreamPtr!,
    ): bool;
    fn Bun__BodyValue__shouldStreamFile(body: BodyValuePtr): bool;
    fn Bun__BodyValue__toReadableStream(
        body: BodyValuePtr,
        cx: JsThreadPtr,
        global: JSGlobalObjectPtr,
        out_stream: *ReadableStreamPtr!,
    ): bool;
    fn Bun__ReadableStream__drop(stream: ReadableStreamPtr);

    fn Bun__StdinPipe__createUnixPair(
        out_ours: *FileHandle!,
        out_theirs: *FileHandle!,
        buf_size_macos: i32,
        out_err: *SysErrorPtr!,
    ): bool;
    fn Bun__StdinPipe__createWindowsPair(
        out_ours: *FileHandle!,
        out_theirs: *FileHandle!,
        out_err: *SysErrorPtr!,
    ): bool;
    fn Bun__File__close(fd: FileHandle);
    fn Bun__SysError__throwToJs(e: SysErrorPtr, global: JSGlobalObjectPtr);

    fn Bun__FileSink__createWithPipe(
        event_loop: EventLoopPtr,
        fd: FileHandle,
        out_err: *SysErrorPtr!,
    ): FileSinkPtr;
    fn Bun__FileSink__closeWithGraph(sink: FileSinkPtr, ctx: GraphContextPtr);
    fn Bun__FileSink__pipeStream(
        sink: FileSinkPtr,
        stream: ReadableStreamPtr,
        global: JSGlobalObjectPtr,
        out_done: *JSValue!,
    ): bool;
    fn Bun__FileSink__cancelPipe(sink: FileSinkPtr);
    fn Bun__FileSink__readerClosed(sink: FileSinkPtr): bool;
    fn Bun__FileSink__release(sink: FileSinkPtr);

    fn Bun__EventLoop__enter(event_loop: EventLoopPtr): EventLoopEnteredPtr;
    fn Bun__EventLoop__leave(guard: EventLoopEnteredPtr);

    fn Bun__JSValue__markPromiseHandled(val: JSValue, global: JSGlobalObjectPtr);
    fn Bun__Strong__create(val: JSValue, global: JSGlobalObjectPtr): StrongPtr;
    fn Bun__Strong__promiseStatus(strong: StrongPtr): u8;
    fn Bun__Strong__rejectedResult(
        strong: StrongPtr,
        global: JSGlobalObjectPtr,
        out_val: *JSValue!,
    ): bool;
    fn Bun__Strong__drop(strong: StrongPtr);

    fn Bun__JSGlobalObject__throwValue(global: JSGlobalObjectPtr, val: JSValue);
}

/// RAII handle for an OS pipe endpoint (`bun_sys::File`).
pub struct OwnedFile {
    fd: FileHandle = INVALID_FILE,

    fn isValid(): bool {
        return _.fd != INVALID_FILE;
    }

    fn takeRaw(*_): FileHandle {
        const raw = _.fd;
        _.fd = INVALID_FILE;
        return raw;
    }

    ~init() {
        if (_.fd != INVALID_FILE) {
            const raw = _.fd;
            _.fd = INVALID_FILE;
            unsafe { Bun__File__close(raw); }
        }
    }
}

/// RAII handle for `RefPtr<FileSink>`.
pub struct FileSinkRef {
    ptr: FileSinkPtr = null,

    fn closeWithGraph(ctx: GraphContextPtr) {
        if (_.ptr != null) {
            unsafe { Bun__FileSink__closeWithGraph(_.ptr, ctx); }
        }
    }

    fn cancelPipe() {
        if (_.ptr != null) {
            unsafe { Bun__FileSink__cancelPipe(_.ptr); }
        }
    }

    fn readerClosed(): bool {
        if (_.ptr == null) return false;
        return unsafe { Bun__FileSink__readerClosed(_.ptr) };
    }

    ~init() {
        if (_.ptr != null) {
            const p = _.ptr;
            _.ptr = null;
            unsafe { Bun__FileSink__release(p); }
        }
    }
}

/// RAII handle for a GC-rooted `Strong` reference.
pub struct StrongRef {
    ptr: StrongPtr = null,

    fn status(): PromiseStatus? {
        if (_.ptr == null) return null;
        const raw = unsafe { Bun__Strong__promiseStatus(_.ptr) };
        if (raw == 0) return .Pending;
        if (raw == 1) return .Fulfilled;
        if (raw == 2) return .Rejected;
        return null;
    }

    fn rejectedResult(global: JSGlobalObjectPtr): JSValue? {
        if (_.ptr == null) return null;
        let out: JSValue = 0;
        if (unsafe { Bun__Strong__rejectedResult(_.ptr, global, &out) }) {
            return out;
        }
        return null;
    }

    ~init() {
        if (_.ptr != null) {
            const p = _.ptr;
            _.ptr = null;
            unsafe { Bun__Strong__drop(p); }
        }
    }
}

/// RAII guard for a temporary `ReadableStream` handle.
pub struct ReadableStreamGuard {
    ptr: ReadableStreamPtr = null,

    fn reset(*_, next: ReadableStreamPtr) {
        if (_.ptr != null) {
            const prev = _.ptr;
            _.ptr = null;
            unsafe { Bun__ReadableStream__drop(prev); }
        }
        _.ptr = next;
    }

    ~init() {
        if (_.ptr != null) {
            const p = _.ptr;
            _.ptr = null;
            unsafe { Bun__ReadableStream__drop(p); }
        }
    }
}

/// RAII guard for `event_loop.entered()`.
pub struct EventLoopEnteredGuard {
    ptr: EventLoopEnteredPtr = null,

    ~init() {
        if (_.ptr != null) {
            const p = _.ptr;
            _.ptr = null;
            unsafe { Bun__EventLoop__leave(p); }
        }
    }
}

/// Result of `StdinPipe.open`: our pipe controller and the command's stdin file end.
pub struct OpenedStdinPipe {
    pipe: StdinPipe = StdinPipe{},
    theirs: OwnedFile = OwnedFile{},

    ~init() {
        _.pipe.~init();
        _.theirs.~init();
    }
}

/// Pipes a streaming request/response body into a shell command's stdin.
pub struct StdinPipe {
    sink: FileSinkRef = FileSinkRef{},
    /// Settled once the body has ended or failed, or the command's end is closed.
    done: StrongRef = StrongRef{},

    /// Also returns the command's end. `null` if `body` has its bytes at hand.
    /// A file counts unless `streams_files`.
    static fn open(
        interp: ShellInterpreterPtr,
        global: JSGlobalObjectPtr,
        body: BodyValuePtr,
        streams_files: bool,
    ): (OpenedStdinPipe?)!StdinPipeError {
        const cx = unsafe { Bun__ShellInterpreter__resolveThread(interp, global) };
        let stream_ptr: ReadableStreamPtr = null;
        if (unsafe { !Bun__BodyValue__streamUnlessAtHand(body, cx, &stream_ptr) }) {
            return error.JsException;
        }
        let stream = ReadableStreamGuard{ ptr: stream_ptr };
        if (streams_files && unsafe { Bun__BodyValue__shouldStreamFile(body) }) {
            let file_stream: ReadableStreamPtr = null;
            if (unsafe { !Bun__BodyValue__toReadableStream(body, cx, global, &file_stream) }) {
                return error.JsException;
            }
            stream.reset(file_stream);
        }
        if (stream.ptr == null) {
            return null;
        }

        let ours_fd: FileHandle = INVALID_FILE;
        let theirs_fd: FileHandle = INVALID_FILE;
        let sys_err: SysErrorPtr = null;
        const pair_ok = if (builtin.os.tag == .windows)
            unsafe { Bun__StdinPipe__createWindowsPair(&ours_fd, &theirs_fd, &sys_err) }
        else
            unsafe {
                const buf_sz: i32 = if (builtin.os.tag == .macos) PIPE_BUF_SIZE_MACOS else 0;
                Bun__StdinPipe__createUnixPair(&ours_fd, &theirs_fd, buf_sz, &sys_err)
            };
        if (!pair_ok) {
            unsafe { Bun__SysError__throwToJs(sys_err, global); }
            return error.JsException;
        }
        let ours = OwnedFile{ fd: ours_fd };
        let theirs = OwnedFile{ fd: theirs_fd };

        const event_loop = unsafe { Bun__ShellInterpreter__eventLoop(interp) };
        const sink_raw = unsafe {
            Bun__FileSink__createWithPipe(event_loop, ours.takeRaw(), &sys_err)
        };
        if (sink_raw == null) {
            unsafe { Bun__SysError__throwToJs(sys_err, global); }
            return error.JsException;
        }
        const sink = FileSinkRef{ ptr: sink_raw };
        sink.closeWithGraph(unsafe { Bun__JsThread__context(cx) });

        let done_val: JSValue = 0;
        let pipe_ok = false;
        {
            const entered = EventLoopEnteredGuard{
                ptr: unsafe { Bun__EventLoop__enter(event_loop) },
            };
            pipe_ok = unsafe {
                Bun__FileSink__pipeStream(sink.ptr, stream.ptr, global, &done_val)
            };
            if (pipe_ok) {
                unsafe { Bun__JSValue__markPromiseHandled(done_val, global); }
            }
            * = entered.ptr;
        }
        if (!pipe_ok) {
            return error.JsException;
        }
        const done = StrongRef{ ptr: unsafe { Bun__Strong__create(done_val, global) } };
        let pipe = StdinPipe{ sink: move sink, done: move done };
        if (rejected := pipe.getError(global)) {
            unsafe { Bun__JSGlobalObject__throwValue(global, rejected); }
            return error.JsException;
        }
        return OpenedStdinPipe{ pipe: move pipe, theirs: move theirs };
    }

    /// The command is over. Cancels a body that it did not read to the end, and throws if the body failed.
    fn finish(move _, global: JSGlobalObjectPtr): void!StdinPipeError {
        if (rejected := _.getError(global)) {
            unsafe { Bun__JSGlobalObject__throwValue(global, rejected); }
            return error.JsException;
        }
        _.cancel();
    }

    /// Runs script. The command sees the end of its input.
    fn cancel() {
        if (st := _.status()) {
            if (st == .Pending) {
                _.sink.cancelPipe();
            }
        }
    }

    fn status(): PromiseStatus? {
        return _.done.status();
    }

    /// The command may stop reading early, so a write that finds its end closed is not one.
    fn getError(global: JSGlobalObjectPtr): JSValue? {
        if (st := _.done.status()) {
            if (st == .Rejected && !_.sink.readerClosed()) {
                return _.done.rejectedResult(global);
            }
        }
        return null;
    }

    ~init() {
        _.done.~init();
        _.sink.~init();
    }
}
