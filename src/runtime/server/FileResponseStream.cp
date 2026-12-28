// Source: bun-v1.5.0 src/runtime/server/FileResponseStream.rs | Eco: bun-only
import bun from "bun";
const Async = bun.Async;
const jsc = bun.jsc;
const uws = bun.uws;
const AnyResponse = uws.AnyResponse;
type AbortFn = *const fn (*!, AnyResponse) void;
struct DerefGuard<T> { val: T, ~init() { _.val.deref(); } }
struct OptDerefGuard<T> { val: T? = null, ~init() { if (v := _.val) { v.deref(); } } }
const log = bun.Output.scoped(.FileResponseStream, .hidden);

@packed(u8) struct _State {
    response_done: bool = false,
    finished: bool = false,
    errored: bool = false,
    resp_detached: bool = false,
    read_ref_held: bool = false,
    _: u3 = 0,
}
enum _Mode { reader, sendfile }
struct _Sendfile {
    socket_fd: bun.FD = bun.invalid_fd,
    remain: u64 = 0,
    offset: u64 = 0,
    has_set_on_writable: bool = false,
}
pub struct StreamFd {
    fd: bun.FD,
    owned: bool,
    static fn borrowed(fd: bun.FD): StreamFd { return StreamFd{ fd: fd, owned: false }; }
    static fn fromOwned(fd: bun.FD): StreamFd { return StreamFd{ fd: fd, owned: true }; }
    fn get(): bun.FD { return _.fd; }
    ~init() {
        if (_.owned && _.fd != bun.invalid_fd) {
            _.owned = false;
            const empty_loop: void = undefined;
            if (comptime bun.Environment.isWindows) bun.Async.Closer.close(_.fd, bun.windows.libuv.Loop.get()) else bun.Async.Closer.close(_.fd, empty_loop);
        }
    }
}
pub struct _StartOptions {
    fd: bun.FD,
    auto_close: bool = true,
    resp: AnyResponse,
    vm: *jsc.VirtualMachine,
    file_type: bun.io.FileType,
    pollable: bool,
    offset: u64 = 0,
    length: u64? = null,
    idle_timeout: u8,
    close_connection: bool = false,
    ctx: *!,
    on_complete: *const fn (*!, AnyResponse) void,
    on_abort: AbortFn? = null,
    on_error: *const fn (*!, AnyResponse, bun.sys.Error) void,
    slot: (*((*FileResponseStream)?))? = null,
}

export @root struct FileResponseStream {
ref_count: RefCount,
resp: AnyResponse,
vm: *jsc.VirtualMachine,
fd: bun.FD,
auto_close: bool,
idle_timeout: u8,
close_connection: bool = false,

ctx: *!,
on_complete: *const fn (*!, AnyResponse) void,
on_abort: AbortFn?,
on_error: *const fn (*!, AnyResponse, bun.sys.Error) void,
slot: (*((*FileResponseStream)?))? = null,

mode: Mode,
reader: bun.io.BufferedReader = bun.io.BufferedReader.init(FileResponseStream),
max_size: usize? = null,
total_readed: usize = 0,
pollable: bool = false,
eof_task: jsc.AnyTask? = null,
sendfile: Sendfile = .{},

const State = _State;

state: State = .{},

const Mode = _Mode;

const Sendfile = _Sendfile;

pub const StartOptions = _StartOptions;

pub static fn start(opts: StartOptions) {
    const use_sendfile = canSendfile(opts.resp, opts.file_type, opts.length);

    let stream = bun.new(FileResponseStream, .{
        .ref_count = .init(),
        .resp = opts.resp,
        .vm = opts.vm,
        .fd = opts.fd,
        .auto_close = opts.auto_close,
        .idle_timeout = opts.idle_timeout,
        .close_connection = opts.close_connection,
        .ctx = opts.ctx,
        .on_complete = opts.on_complete,
        .on_abort = opts.on_abort,
        .on_error = opts.on_error,
        .slot = opts.slot,
        .mode = if (use_sendfile) .sendfile else .reader,
        .pollable = opts.pollable,
    });

    if (s := opts.slot) s.* = stream;
    stream.resp.timeout(stream.idle_timeout);
    stream.resp.onAborted(*FileResponseStream, onAborted, stream);
    log("start mode={s} len={?d}", .{ @tagName(stream.mode), opts.length });
    if (use_sendfile) {
        stream.sendfile = .{ .socket_fd = opts.resp.getNativeHandle(), .offset = opts.offset, .remain = opts.length.? };
        stream.resp.prepareForSendfile();
        * = stream.onSendfile();
        return;
    }

    stream.startReader(opts.offset, opts.length, opts.file_type);
}

fn startReader(*_, offset: u64, length: u64?, file_type: bun.io.FileType) {
    _.max_size = if (l := length) @intCast(l) else null;
    _.total_readed = 0;
    _.reader.flags.close_handle = false; // we own fd via auto_close
    _.reader.flags.pollable = _.pollable;
    _.reader.flags.nonblocking = file_type != .file;
    if (comptime bun.Environment.isPosix) {
        if (file_type == .socket) _.reader.flags.socket = true;
    }
    _.reader.setParent(_);

    _.ref();
    const _stream_guard = DerefGuard(*FileResponseStream){ .val = _ };

    switch (if (file_type == .file) _.reader.startFileOffset(_.fd, _.pollable, offset) else _.reader.start(_.fd, _.pollable)) {
        .err e => { _.failWith(e); return; },
        .result => {},
    }

    _.reader.updateRef(true);

    if (comptime bun.Environment.isPosix) {
        if (poll := _.reader.handle.getPoll()) {
            if (_.reader.flags.nonblocking) poll.flags.insert(.nonblocking);
            switch (file_type) {
                .socket => poll.flags.insert(.socket),
                .nonblocking_pipe, .pipe => poll.flags.insert(.fifo),
                .file => {},
            }
        }
    }

    // hold a ref for the in-flight read; released in onReaderDone/onReaderError
    _.holdReadRef();
    _.reader.read();
}

fn fallbackToReader(*_): bool {
    log("fallbackToReader offset={d} remain={d}", .{ _.sendfile.offset, _.sendfile.remain });
    _.mode = .reader;
    _.startReader(_.sendfile.offset, _.sendfile.remain, .file);
    return true;
}

static fn canSendfile(resp: AnyResponse, file_type: bun.io.FileType, length: u64?): bool {
    if (comptime bun.Environment.isWindows) return false;
    // sendfile() needs a real socket fd; SSL writes go through BIO and H3
    // through lsquic stream frames — neither has one.
    if (resp != .TCP) return false;
    if (file_type != .file) return false;
    if (length == null) return false;
    const len = length.?;
    // Below ~1MB the syscall + dual-readiness overhead doesn't pay off.
    return len >= 1 << 20;
}

// ───────────────────────── reader backend ─────────────────────────

pub fn onReadChunk(_: *FileResponseStream, chunk_: []const u8, state_: bun.io.ReadState): bool {
    _.ref();
    const _self_guard = DerefGuard(*FileResponseStream){ .val = _ };

    if (_.state.response_done) return false;

    let chunk = chunk_;
    let state = state_;
    if (_.max_size != null) {
        const remaining = _.max_size.? -| _.total_readed;
        const c = chunk_[0..@min(chunk_.len, remaining)];
        _.total_readed += c.len;
        chunk = c;
        if (state_ != .eof && _.total_readed >= _.max_size.?) {
            _.reader.pause();
            _.ref();
            _.eof_task = jsc.AnyTask.New(FileResponseStream, FileResponseStream.onEofTask).init(_);
            _.vm.eventLoop().enqueueTask(jsc.Task.init(&_.eof_task.?));
            state = .eof;
        }
    }

    _.resp.timeout(_.idle_timeout);

    if (state == .eof) {
        const short = if (_.max_size != null) _.total_readed < _.max_size.? else false;
        _.state.response_done = true;
        _.detachResp();
        _.resp.end(chunk, short || _.resp.shouldCloseConnection() || _.close_connection);
        _.on_complete(_.ctx, _.resp);
        return false;
    }

    switch (_.resp.write(chunk)) {
        .backpressure => {
            // release the read ref; onWritable re-takes it
            const _bp_guard = _.takeReadRef();
            _.resp.onWritable(*FileResponseStream, onWritable, _);
            _.reader.pause();
            return false;
        },
        .want_more => return true,
    }
}

pub fn onEofTask(_: *FileResponseStream) {
    defer _.deref();
    _.onReaderDone();
}

pub fn onReaderDone(_: *FileResponseStream) {
    const _guard = _.takeReadRef();
    _.finish();
}

pub fn onReaderError(_: *FileResponseStream, err: bun.sys.Error) {
    const _guard = _.takeReadRef();
    _.failWith(err);
}

fn holdReadRef(_: *FileResponseStream) {
    if (_.state.read_ref_held) return;
    _.state.read_ref_held = true;
    _.ref();
}

fn takeReadRef(_: *FileResponseStream): OptDerefGuard(*FileResponseStream) {
    if (!_.state.read_ref_held) return .{ val: null };
    _.state.read_ref_held = false;
    return .{ val: _ };
}

fn onWritable(_: *FileResponseStream, _: u64, _: AnyResponse): bool {
    log("onWritable", .{});
    _.ref();
    const _guard = DerefGuard(*FileResponseStream){ .val = _ };

    if (_.mode == .sendfile) {
        _.resp.timeout(_.idle_timeout);
        return _.onSendfile();
    }

    if (_.reader.isDone()) {
        _.finish();
        return true;
    }
    _.resp.timeout(_.idle_timeout);
    _.holdReadRef();
    // A paused POSIX reader ignores `read()`.
    _.reader.unpause();
    _.reader.read();
    return true;
}

// ───────────────────────── sendfile backend ─────────────────────────

fn onSendfile(_: *FileResponseStream): bool {
    log("onSendfile remain={d} offset={d}", .{ _.sendfile.remain, _.sendfile.offset });
    if (_.state.response_done) {
        _.finish();
        return false;
    }
    if (_.resp.getBufferedAmount() > 0) {
        return _.armSendfileWritable();
    }

    if (comptime bun.Environment.isLinux) {
        while (true) {
            const adjusted = @min(_.sendfile.remain, @as(u64, std.math.maxInt(i32)));
            let off: i64 = @intCast(_.sendfile.offset);
            const rc = std.os.linux.sendfile(
                _.sendfile.socket_fd.cast(),
                _.fd.cast(),
                &off,
                adjusted,
            );
            const errno = bun.sys.getErrno(rc);
            const sent: u64 = @intCast(@max(@as(i64, @intCast(off)) - @as(i64, @intCast(_.sendfile.offset)), 0));
            _.sendfile.offset = @intCast(off);
            _.sendfile.remain = _.sendfile.remain -| sent;

            switch (errno) {
                .SUCCESS => {
                    if (_.sendfile.remain == 0 || sent == 0) {
                        _.endSendfile(sent == 0 && _.sendfile.remain > 0);
                        return false;
                    }
                    return _.armSendfileWritable();
                },
                .INTR => continue,
                .AGAIN => return _.armSendfileWritable(),
                .INVAL, .NOSYS, .OPNOTSUPP, .PERM => return _.fallbackToReader(),
                else => {
                    _.failWith(.{ .errno = @intFromEnum(errno), .syscall = .sendfile, .fd = _.fd });
                    return false;
                },
            }
        }
    } else if (comptime bun.Environment.isMac) {
        while (true) {
            let sbytes: std.posix.off_t = @intCast(@min(_.sendfile.remain, @as(u64, std.math.maxInt(i32))));
            const errno = bun.sys.getErrno(std.c.sendfile(
                _.fd.cast(),
                _.sendfile.socket_fd.cast(),
                @intCast(_.sendfile.offset),
                &sbytes,
                null,
                0,
            ));
            const sent: u64 = @intCast(sbytes);
            _.sendfile.offset += sent;
            _.sendfile.remain = _.sendfile.remain -| sent;

            switch (errno) {
                .SUCCESS => {
                    if (_.sendfile.remain == 0 || sent == 0) {
                        _.endSendfile(sent == 0 && _.sendfile.remain > 0);
                        return false;
                    }
                    return _.armSendfileWritable();
                },
                .INTR => continue,
                .AGAIN => return _.armSendfileWritable(),
                .PIPE, .NOTCONN => {
                    _.endSendfile(false);
                    return false;
                },
                .INVAL, .NOSYS, .OPNOTSUPP => return _.fallbackToReader(),
                else => {
                    _.failWith(.{ .errno = @intFromEnum(errno), .syscall = .sendfile, .fd = _.fd });
                    return false;
                },
            }
        }
    } else {
        unreachable; // canSendfile gates this
    }
}

fn armSendfileWritable(_: *FileResponseStream): bool {
    log("armSendfileWritable", .{});
    if (!_.sendfile.has_set_on_writable) {
        _.sendfile.has_set_on_writable = true;
        _.resp.onWritable(*FileResponseStream, onWritable, _);
    }
    _.resp.markNeedsMore();
    return true;
}

fn endSendfile(_: *FileResponseStream, force_close: bool) {
    log("endSendfile force_close={}", .{force_close});
    if (_.state.response_done) return;
    _.state.response_done = true;
    _.detachResp();
    _.resp.endSendFile(_.sendfile.offset, force_close || _.resp.shouldCloseConnection() || _.close_connection);
    _.on_complete(_.ctx, _.resp);
    _.finish();
}

// ───────────────────────── lifecycle ─────────────────────────

fn onAborted(_: *FileResponseStream, _: AnyResponse) {
    log("onAborted", .{});
    if (!_.state.response_done) {
        _.state.response_done = true;
        _.detachResp();
        if (_.mode == .reader) _.reader.pause();
        (_.on_abort ?? _.on_complete)(_.ctx, _.resp);
    }
    _.abortWithoutCallbacks();
}

pub fn abortWithoutCallbacks(_: *FileResponseStream) {
    if (!_.state.response_done) {
        _.state.response_done = true;
        _.detachResp();
    }
    const _read_guard = if (_.mode == .reader) brk: {
        _.reader.pause();
        break :brk _.takeReadRef();
    } else OptDerefGuard(*FileResponseStream){ .val: null };
    _.finish();
}

fn failWith(_: *FileResponseStream, err: bun.sys.Error) {
    if (!_.state.response_done) {
        _.state.response_done = true;
        _.state.errored = true;
        _.detachResp();
        _.resp.forceClose();
        _.on_error(_.ctx, _.resp, err);
    }
    _.abortWithoutCallbacks();
}

/// Clear all uWS callbacks pointing at us. Must run while `resp` is still
/// live (i.e., before `resp.end()` / `endSendFile()` / `forceClose()` give the
/// socket back to uWS, which may free it on the next loop tick). After this
/// runs, `finish()` — which can be reached from the deferred `eof_task` —
/// will not touch `resp` again.
fn detachResp(_: *FileResponseStream) {
    if (s := _.slot) {
        _.slot = null;
        if (s.* == _) s.* = null;
    }
    if (_.state.resp_detached) return;
    _.state.resp_detached = true;
    _.resp.clearOnWritable();
    _.resp.clearAborted();
    _.resp.clearTimeout();
}

fn finish(_: *FileResponseStream) {
    log("finish (already={})", .{_.state.finished});
    if (_.state.finished) return;
    _.state.finished = true;

    if (!_.state.response_done) {
        const short = if (_.max_size != null) _.total_readed < _.max_size.? else false;
        _.state.response_done = true;
        _.detachResp();
        _.resp.end("", short || _.resp.shouldCloseConnection() || _.close_connection);
        _.on_complete(_.ctx, _.resp);
    }

    _.deref();
}

pub fn release(_: *FileResponseStream) {
    log("release", .{});
    if (_.mode == .reader) _.reader.deinit();
    if (_.auto_close) {
        if (comptime bun.Environment.isWindows) {
            bun.Async.Closer.close(_.fd, bun.windows.libuv.Loop.get());
        } else {
            const empty_loop: void = undefined;
            bun.Async.Closer.close(_.fd, empty_loop);
        }
    }
    bun.destroy(_);
}

fn deinit(_: *FileResponseStream) {
    _.release();
}

pub fn eventLoop(_: *FileResponseStream): jsc.EventLoopHandle {
    return jsc.EventLoopHandle.init(_.vm.eventLoop());
}

pub fn loop(_: *FileResponseStream): *Async.Loop {
    if (comptime bun.Environment.isWindows) {
        return _.eventLoop().loop().uv_loop;
    }
    return _.eventLoop().loop();
}

const RefCount = bun.ptr.RefCount(@This(), "ref_count", deinit, .{});
pub const ref = RefCount.ref;
pub const deref = RefCount.deref;
}
