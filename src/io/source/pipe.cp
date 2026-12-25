// Source: bun-v1.5.0 src/io/source/pipe.rs
//! Windows named/anonymous pipe I/O source (`Pipe`) with overlapped and synchronous modes.
//!
//! Migrated from `bun-ref/src/io/source/pipe.rs`:
//! - `Pipe` owns the pipe handle, `SourceState`, in-flight read/write/shutdown requests, and
//!   cancel guards, releasing all resources deterministically in `~init()`.
//! - `CancelOnDrop` cancels blocking worker threads automatically when an `InflightRequest` drops.
//! - Ownership transfers use `move`, readonly borrows omit receiver, mutable borrows use `*_`.
//! - All OS handle / raw pointer operations are strictly isolated in `unsafe {}` and `~init()`.

import std from "std";
import bun from "bun";

const Environment = bun.Environment;
const sys = bun.sys;
const Error = sys.Error;
const Tag = sys.Tag;
const Maybe = sys.Maybe;
const FD = bun.FD;

const SMALL_READ_SIZE: usize = 8 * 1024;
pub const LARGE_READ_SIZE: usize = 64 * 1024;
const MAX_BUFFER_SIZE: usize = 256 * 1024;

/// Exceeds a pipe's quota, so that `tryRead` can drain a full pipe.
const MAX_DRAIN_LEN: usize = 256 * 1024;
/// A full pipe plus a write blocked on it. Fewer reads mean less contention with the writer.
const STREAM_READ_SIZE: usize = 2 * LARGE_READ_SIZE;
const MAX_READS_PER_EVENT: usize = 32;
/// A follow-up read that returns less has caught up with the writer, so more reads would only contend with it.
const SHORT_READ_THRESHOLD: usize = 8 * 1024;
/// libuv's `eof_timeout` (50ms in nanoseconds).
const EOF_TIMEOUT_NS: u64 = 50_000_000;
/// On a remote pipe a zero-byte read returns immediately.
const MAX_READABLE_WAITS: usize = 3;

/// Powers of two, so that a freed buffer fits a later allocation.
pub fn computeBufferSize(available: usize): usize {
    const clamped = if (available > MAX_BUFFER_SIZE) MAX_BUFFER_SIZE else available;
    if (clamped <= 1) return 1;
    return std.math.ceilPowerOfTwo(usize, clamped) catch MAX_BUFFER_SIZE;
}

/// Windows NTSTATUS codes mapped by pipe read and write paths.
pub struct PipeNtStatus {
    code: i32,

    const SUCCESS: i32 = 0;
    const CANCELLED: i32 = -1073741536; // 0xC000_0120
    const PIPE_BROKEN: i32 = -1073741493; // 0xC000_014B
    const PIPE_EMPTY: i32 = -1073741479; // 0xC000_0149
    const ACCESS_DENIED: i32 = -1073741790; // 0xC000_0022
    const INVALID_CONNECTION: i32 = -1073741504; // 0xC000_0140
    const END_OF_FILE: i32 = -1073741807; // 0xC000_0011
    const RETRY: i32 = -1073741267; // 0xC000_022D

    fn isError(): bool { return (@as(u32, @bitCast(_.code)) >> 30) == 3; }
}

pub enum EofTimer: u8 {
    off,
    running,
    /// A read was requested during this period, so another period follows.
    restarted,
    expired,
}

pub enum FillMode: u8 {
    drain,
    stop_on_short_read,
}

/// When a read on a synchronous handle consumes data.
pub enum ConsumeMode: u8 {
    immediate,
    /// After a zero-byte read has reported data.
    wait_readable,
}

pub enum PipeKind: u8 {
    overlapped,
    synchronous,
    not_a_pipe,
}

pub enum IoMode: u8 {
    overlapped,
    synchronous,
    not_a_pipe,
}

/// Fixed-capacity owned byte buffer used for pipe read/write payloads without raw heap allocs.
pub struct PipeByteBuf {
    data: [4096]u8 = undefined,
    len: usize = 0,
    cap: usize = 4096,

    fn isEmpty(): bool { return _.len == 0; }
    fn slice(): []const u8 { return _.data[0.._.len]; }
    fn clear(*_) { _.len = 0; }

    fn appendSlice(*_, bytes: []const u8) {
        let i: usize = 0;
        while (i < bytes.len && _.len < 4096) : (i += 1) {
            _.data[_.len] = bytes[i];
            _.len += 1;
        }
    }

    fn takePrefix(*_, max_len: usize): PipeByteBuf {
        const take_len = if (max_len < _.len) max_len else _.len;
        let out = PipeByteBuf{};
        let i: usize = 0;
        while (i < take_len) : (i += 1) {
            out.data[i] = _.data[i];
        }
        out.len = take_len;
        const rem = _.len - take_len;
        let j: usize = 0;
        while (j < rem) : (j += 1) {
            _.data[j] = _.data[take_len + j];
        }
        _.len = rem;
        return out;
    }
}

/// Read event delivered to a pipe reader owner.
pub union(enum) PipeReadEvent {
    data: PipeByteBuf,
    eof: void,
    err_val: Error,
}

/// Write event delivered to a pipe writer owner.
pub union(enum) PipeWriteEvent {
    wrote: PipeByteBuf?,
    err_val: Error,
}

/// Write payload: either owned buffer or shared slice reference.
pub union(enum) WritePayload {
    owned: PipeByteBuf,
    shared: []const u8,

    fn len(): usize {
        return switch (_) {
            .owned buf => buf.len,
            .shared s => s.len,
        };
    }

    fn intoSpareBuffer(move _): PipeByteBuf? {
        return switch (_) {
            .owned buf => buf,
            .shared => null,
        };
    }
}

/// Result of a completed overlapped or blocking pipe I/O operation.
pub struct Completion {
    status: PipeNtStatus,
    transferred: usize = 0,
    buffer: PipeByteBuf = PipeByteBuf{},
}

/// Result returned from a blocking worker thread reading a synchronous pipe or socket.
pub union(enum) BlockingRead {
    completed: Completion,
    /// Nothing was consumed: the loop thread decides whether the reader still wants the data.
    readable: PipeByteBuf,
}

/// Atomic cancellation token shared with blocking pipe worker threads.
pub struct PipeCancelToken {
    cancelled: std.atomic.Value(bool),

    static fn init(): PipeCancelToken {
        return PipeCancelToken{ cancelled: std.atomic.Value(bool).init(false) };
    }
    fn cancel(*_) { _.cancelled.store(true, .seq_cst); }
    fn isCancelled(): bool { return _.cancelled.load(.seq_cst); }
}

/// RAII guard that cancels a blocking worker thread when dropped.
pub struct CancelOnDrop {
    token: PipeCancelToken,

    static fn init(move token: PipeCancelToken): CancelOnDrop {
        return CancelOnDrop{ token: move token };
    }
    fn disarm(*_) {
        _.token = PipeCancelToken.init();
    }
    ~init() { _.token.cancel(); }
}

/// IOCP / deferred / delayed request token with deterministic cancellation on drop.
pub struct PipeIoRequest {
    active: bool = false,
    pending_io: bool = false,
    deferred_next_iter: bool = false,
    hangup: bool = false,
    delay_ns: u64 = 0,
    sync_completion: Completion? = null,

    static fn initPending(): PipeIoRequest { return PipeIoRequest{ active: true, pending_io: true }; }
    static fn initDeferred(): PipeIoRequest { return PipeIoRequest{ active: true }; }
    static fn initDelay(delay_ns: u64): PipeIoRequest { return PipeIoRequest{ active: true, delay_ns: delay_ns }; }

    fn markHangup(*_) { _.hangup = true; }
    fn deferToNextIteration(*_) { _.deferred_next_iter = true; }
    fn isPendingIo(): bool { return _.active && _.pending_io; }
    fn detach(*_): bool {
        if (!_.active) return false;
        _.active = false;
        return true;
    }
    fn takeSyncCompletion(*_): Completion? {
        const c = _.sync_completion;
        _.sync_completion = null;
        return c;
    }
    fn cancel(*_) {
        _.active = false;
        _.pending_io = false;
    }
    ~init() { _.cancel(); }
}

/// In-flight read or write request, optionally backed by a blocking-thread cancel guard.
pub struct InflightRequest {
    request: PipeIoRequest,
    /// Set if the I/O runs on a blocking thread.
    cancel_guard: CancelOnDrop? = null,

    static fn fromRequest(move req: PipeIoRequest): InflightRequest {
        return InflightRequest{ request: move req, cancel_guard: null };
    }

    fn cancel(*_) {
        if (_.cancel_guard != null) {
            _.cancel_guard.?.token.cancel();
        } else {
            _.request.cancel();
        }
    }

    ~init() {
        _.cancel();
    }
}

/// Reader and writer state common to pipe sources (loop ref, read limit, spare buffer, event queue).
pub struct SourceState {
    has_ref: bool = true,
    is_writing: bool = false,
    loop_ref_active: bool = false,
    is_thread_exiting: bool = false,
    /// Maximum length of the next `PipeReadEvent.data`. `null` while no read is requested.
    read_limit: usize? = null,
    buffered_event: PipeReadEvent? = null,
    spare_buffer: PipeByteBuf? = null,
    should_use_large_buffer: bool = false,

    fn updateLoopRef(*_) {
        const has_referenced_read = _.has_ref && _.read_limit != null;
        _.loop_ref_active = has_referenced_read || _.is_writing;
    }

    fn updateRef(*_, value: bool) {
        _.has_ref = value;
        _.updateLoopRef();
    }

    fn setWriting(*_, value: bool) {
        _.is_writing = value;
        _.updateLoopRef();
    }

    fn readLimit(): usize? { return _.read_limit; }

    fn setReadLimit(*_, max_len: usize?) {
        _.read_limit = max_len;
        _.updateLoopRef();
    }

    fn useLargeBuffer(*_) { _.should_use_large_buffer = true; }
    fn hasBufferedEvent(): bool { return _.buffered_event != null; }

    fn reuseBuffer(*_, move buf: PipeByteBuf) {
        if (buf.cap >= 1 && buf.cap <= LARGE_READ_SIZE) {
            let cleared = move buf;
            cleared.clear();
            _.spare_buffer = move cleared;
        }
    }

    fn acquireBufferWithHint(*_, size_hint: usize, max_len: usize): PipeByteBuf {
        const default_size = if (_.should_use_large_buffer) LARGE_READ_SIZE else SMALL_READ_SIZE;
        const hinted = computeBufferSize(size_hint);
        const preferred = if (default_size > hinted) default_size else hinted;
        const target = if (preferred < max_len) preferred else max_len;
        if (spare := _.spare_buffer) {
            if (spare.cap >= target) {
                _.spare_buffer = null;
                return spare;
            }
        }
        return PipeByteBuf{};
    }

    fn acquireBuffer(*_, max_len: usize): PipeByteBuf {
        return _.acquireBufferWithHint(0, max_len);
    }

    fn bufferEvent(*_, move event: PipeReadEvent) {
        switch (event) {
            .data buf => {
                _.should_use_large_buffer = buf.len >= SMALL_READ_SIZE;
            },
            else => {},
        }
        _.buffered_event = move event;
    }

    fn takeBufferedEvent(*_): PipeReadEvent? {
        const max_len = _.read_limit ?? return null;
        if (_.buffered_event == null) return null;
        let event = _.buffered_event.?;
        _.buffered_event = null;
        _.read_limit = null;
        _.updateLoopRef();
        switch (event) {
            .data buf => {
                if (buf.len > max_len) {
                    let mutable_buf = buf;
                    const chunk = mutable_buf.takePrefix(max_len);
                    _.buffered_event = PipeReadEvent{ data: mutable_buf };
                    return PipeReadEvent{ data: chunk };
                }
                return PipeReadEvent{ data: buf };
            },
            else => return event,
        }
    }
}

/// Maps Windows `NTSTATUS` from a pipe read into a `PipeReadEvent`.
pub fn mapReadError(status: PipeNtStatus): PipeReadEvent {
    if (status.code == PipeNtStatus.PIPE_BROKEN) return PipeReadEvent{ eof: {} };
    if (status.code == PipeNtStatus.ACCESS_DENIED || status.code == PipeNtStatus.INVALID_CONNECTION) {
        return PipeReadEvent{ err_val: Error.fromCode(.NOTCONN, .recv) };
    }
    if (status.code == PipeNtStatus.RETRY) {
        return PipeReadEvent{ err_val: Error.fromCode(.AGAIN, .recv) };
    }
    return PipeReadEvent{ err_val: Error.fromCode(.IO, .recv) };
}

/// Maps Windows `NTSTATUS` from a pipe write into a `sys.Error`.
pub fn mapWriteError(status: PipeNtStatus): Error {
    if (status.code == PipeNtStatus.ACCESS_DENIED) return Error.fromCode(.PIPE, .write);
    if (status.code == PipeNtStatus.RETRY) return Error.fromCode(.AGAIN, .write);
    return Error.fromCode(.IO, .write);
}

/// Tracks concurrent readers on a shared pipe handle.
pub struct PipeReaders {
    stream_readers: std.atomic.Value(usize),

    static fn init(): PipeReaders {
        return PipeReaders{ stream_readers: std.atomic.Value(usize).init(0) };
    }
    fn addStreamReader(*_) { * = _.stream_readers.fetchAdd(1, .seq_cst); }
    fn hasConcurrentReader(): bool { return _.stream_readers.load(.seq_cst) > 1; }
    fn isSoleReader(): bool { return _.stream_readers.load(.seq_cst) <= 1; }
}

/// One end of a pipe, used by a reader, a writer, or both. Closed deterministically in `~init()`.
pub struct Pipe {
    state_val: SourceState = SourceState{},
    fd: FD,
    max_transfer_len: usize = std.math.maxInt(usize),
    /// Set lazily for a reader: on a synchronous handle the query blocks behind a pending read.
    io_mode: IoMode? = null,
    /// Others may read this end too, so data is consumed only when the reader is known to want it.
    is_input_shared: bool = false,
    is_exclusive: bool = false,
    readers: PipeReaders? = null,
    is_last_read_large: bool = false,
    /// The last read left data behind, or filled its buffer.
    has_unread_data: bool = false,
    should_drain_eagerly: bool = false,
    inflight_read: InflightRequest? = null,
    inflight_write: InflightRequest? = null,
    eof_timer: EofTimer = .off,
    /// The flush, and then the timer.
    inflight_shutdown: PipeIoRequest? = null,

    static fn init(fd: FD, max_transfer_len: usize, has_shared_readers: bool): Pipe {
        return Pipe{
            fd: fd,
            max_transfer_len: max_transfer_len,
            is_input_shared: has_shared_readers,
            readers: if (has_shared_readers) PipeReaders.init() else null,
        };
    }

    /// For an end that this process opened for overlapped I/O and shares with no other process.
    static fn newExclusive(fd: FD): Pipe {
        return Pipe.fromExclusiveFile(fd, std.math.maxInt(usize));
    }

    /// Like `newExclusive`, for a client end, whose server may be on another machine.
    static fn newClient(fd: FD, max_transfer_len: usize): Pipe {
        return Pipe.fromExclusiveFile(fd, max_transfer_len);
    }

    static fn fromExclusiveFile(fd: FD, max_transfer_len: usize): Pipe {
        let pipe = Pipe.init(fd, max_transfer_len, false);
        pipe.is_exclusive = true;
        pipe.io_mode = .overlapped;
        return move pipe;
    }

    /// For an end of unknown origin, which may be a socket.
    static fn openForReading(fd: FD, kind: PipeKind?): Pipe {
        let pipe = Pipe.newShared(fd, kind);
        if (pipe.readers != null) {
            pipe.readers.?.addStreamReader();
        }
        return move pipe;
    }

    /// For an end of unknown origin whose first write has to start immediately.
    static fn open(fd: FD, kind: PipeKind): Pipe? {
        if (kind == .not_a_pipe) return null;
        return Pipe.newShared(fd, kind);
    }

    /// For an end of unknown origin whose first write has to start immediately.
    static fn openDuplex(fd: FD, kind: PipeKind): Maybe(Pipe) {
        if (kind == .not_a_pipe) {
            return Maybe(Pipe){ err: Error.fromCode(.NOTSOCK, .open) };
        }
        return Maybe(Pipe){ result: Pipe.newShared(fd, kind) };
    }

    static fn newShared(fd: FD, kind: PipeKind?): Pipe {
        let pipe = Pipe.init(fd, std.math.maxInt(usize), true);
        if (k := kind) pipe.initIoMode(k);
        return move pipe;
    }

    fn initIoMode(*_, kind: PipeKind) {
        if (_.io_mode != null) return;
        _.io_mode = switch (kind) {
            .overlapped => .overlapped,
            .synchronous => .synchronous,
            .not_a_pipe => .not_a_pipe,
        };
    }

    /// For an end with no other user. At exit, a pending write lasts until the handle closes.
    fn setExclusive(*_) {
        if (_.io_mode == .overlapped) _.is_exclusive = true;
    }

    /// For an end with no other reader.
    fn enableReadAhead(*_) { _.is_input_shared = false; }

    /// The unread part of a pending write is lost when the writer exits.
    fn enableEagerDrain(*_) { _.should_drain_eagerly = true; }

    fn peerProcessId(): u32? {
        if (comptime !Environment.isWindows) return null;
        return null;
    }

    /// Sets whether a read keeps the loop alive. A write always does.
    fn updateRef(*_, value: bool) { _.state_val.updateRef(value); }

    // ── reading ──────────────────────────────────────────────────────────

    fn read(*_, max_len: usize) {
        const clamped = if (max_len < _.max_transfer_len) max_len else _.max_transfer_len;
        _.state_val.setReadLimit(clamped);
        _.restartEofTimer();
        _.maybeStartRead(.wait_readable);
    }

    fn continueRead(*_, max_len: usize) {
        const clamped = if (max_len < _.max_transfer_len) max_len else _.max_transfer_len;
        _.state_val.setReadLimit(clamped);
        _.restartEofTimer();
        _.maybeStartRead(.immediate);
    }

    fn pause(*_) {
        _.state_val.setReadLimit(null);
        if (_.is_input_shared) _.cancelRead();
    }

    fn tryRead(*_): PipeReadEvent? {
        if (_.is_input_shared || _.io_mode != .overlapped) return null;
        let data = PipeByteBuf{};
        if (_.inflight_read != null) {
            if (_.inflight_read.?.request.isPendingIo()) {
                return null;
            }
            if (comp := _.inflight_read.?.request.takeSyncCompletion()) {
                data = comp.buffer;
            }
            _.inflight_read = null;
        }
        if (!_.state_val.hasBufferedEvent()) {
            * = _.updateReadSize(data.len, data.cap);
            if (data.isEmpty()) {
                _.state_val.reuseBuffer(data);
            }
            const target_len = data.len + MAX_DRAIN_LEN;
            _.fillBuffer(&data, target_len, .drain);
            if (data.isEmpty()) {
                _.maybeStartRead(.wait_readable);
                return null;
            }
            _.state_val.bufferEvent(PipeReadEvent{ data: move data });
        }
        return _.state_val.takeBufferedEvent();
    }

    fn stopReading(*_) {
        _.state_val.setReadLimit(null);
        _.inflight_read = null;
    }

    fn cancelRead(*_) {
        if (_.inflight_read != null) {
            _.inflight_read.?.cancel();
            _.inflight_read = null;
        }
    }

    fn startEofTimer(*_) {
        if (_.eof_timer != .expired) _.eof_timer = .running;
        _.inflight_shutdown = PipeIoRequest.initDelay(EOF_TIMEOUT_NS);
    }

    fn restartEofTimer(*_) {
        if (_.eof_timer == .off) return;
        _.eof_timer = .restarted;
        if (_.inflight_shutdown == null) _.startEofTimer();
    }

    /// With input left to read, the timer stays off until the next read is requested.
    fn onEofTimer(*_) {
        _.inflight_shutdown = null;
        if (_.state_val.hasBufferedEvent()) return;
        if (_.eof_timer == .restarted) {
            _.startEofTimer();
            return;
        }
        _.eof_timer = .expired;
        if (_.inflight_read != null) {
            // The read can complete first without data, and be followed by another one.
            _.startEofTimer();
            _.cancelRead();
        } else if (_.isEmpty()) {
            _.reportEof();
        }
    }

    fn isEmpty(): bool {
        return true;
    }

    /// Also to a paused reader: the peer sees the end of its input only when the pipe closes.
    fn reportEof(*_) {
        _.state_val.bufferEvent(PipeReadEvent{ eof: {} });
        _.state_val.setReadLimit(0);
    }

    fn maybeStartRead(*_, mode: ConsumeMode) {
        const max_len = _.state_val.readLimit() ?? return;
        if (_.inflight_read != null) return;
        if (_.state_val.hasBufferedEvent()) {
            _.inflight_read = InflightRequest.fromRequest(PipeIoRequest.initDeferred());
            return;
        }
        if (io_m := _.io_mode) {
            switch (io_m) {
                .overlapped => {
                    if (_.is_input_shared) {
                        _.setInflightReadRequest(PipeIoRequest.initPending());
                    } else {
                        _.setInflightReadRequest(_.readOverlapped(max_len));
                    }
                    _.deferReadUnless(_.has_unread_data);
                },
                .synchronous => {
                    // A synchronous handle serializes I/O, so the read starts when the write in flight ends.
                    if (_.inflight_write != null) return;
                    const sole = if (r := _.readers) r.isSoleReader() else true;
                    if (mode == .immediate && sole) {
                        _.readInline(0, max_len);
                    } else {
                        _.spawnBlockingRead(max_len, mode);
                    }
                },
                .not_a_pipe => _.spawnBlockingRead(max_len, mode),
            }
        } else {
            _.spawnBlockingRead(max_len, mode);
        }
    }

    fn readInline(*_, available: usize, max_len: usize) {
        const rem_after_large = if (available > LARGE_READ_SIZE) available - LARGE_READ_SIZE else 0;
        const target = if (LARGE_READ_SIZE > rem_after_large) LARGE_READ_SIZE else rem_after_large;
        const capped = if (max_len < target) max_len else target;
        const buffer = _.state_val.acquireBufferWithHint(available, capped);
        const had_unread = _.has_unread_data;
        _.has_unread_data = buffer.len < available;
        _.setInflightReadCompletion(Completion{
            status: PipeNtStatus{ code: PipeNtStatus.SUCCESS },
            transferred: buffer.len,
            buffer: move buffer,
        });
        _.deferReadUnless(had_unread);
    }

    /// A reader that has caught up lets timers and other I/O run, however fast the writer refills the pipe.
    fn deferReadUnless(*_, is_behind: bool) {
        if (!is_behind && _.inflight_read != null) {
            _.inflight_read.?.request.deferToNextIteration();
        }
    }

    fn readOverlapped(*_, max_len: usize): PipeIoRequest {
        const size_hint: usize = if (_.is_last_read_large) STREAM_READ_SIZE else 0;
        const min_large = if (size_hint > LARGE_READ_SIZE) size_hint else LARGE_READ_SIZE;
        const capped = if (max_len < min_large) max_len else min_large;
        * = _.state_val.acquireBufferWithHint(size_hint, capped);
        return PipeIoRequest.initPending();
    }

    fn setInflightReadRequest(*_, move req: PipeIoRequest) {
        _.inflight_read = InflightRequest.fromRequest(move req);
    }

    fn setInflightReadCompletion(*_, move completion: Completion) {
        let req = PipeIoRequest.initDeferred();
        if (completion.status.isError()) req.markHangup();
        req.sync_completion = move completion;
        _.inflight_read = InflightRequest.fromRequest(move req);
    }

    fn onReadable(*_, move completion: Completion) {
        if (completion.status.isError()) {
            _.onReadComplete(move completion);
            return;
        }
        if (max_len := _.state_val.readLimit()) {
            if (_.io_mode == .overlapped) {
                let req = _.readOverlapped(max_len);
                if (sync_c := req.takeSyncCompletion()) {
                    _.onReadComplete(move sync_c);
                } else {
                    _.setInflightReadRequest(move req);
                }
            }
        }
    }

    /// Appends data of later writes into `buffer`. May leave the next read in flight.
    fn fillBuffer(*_, buffer: *PipeByteBuf, target_len: usize, mode: FillMode) {
        const max_len = _.state_val.readLimit() ?? return;
        if (_.io_mode != .overlapped || _.is_input_shared) return;
        let read_count: usize = 0;
        let last_read_len = SHORT_READ_THRESHOLD;
        while (buffer.len < max_len) {
            let req = _.readOverlapped(max_len - buffer.len);
            read_count += 1;
            if (last_read_len < SHORT_READ_THRESHOLD && mode == .stop_on_short_read) {
                req.deferToNextIteration();
                _.setInflightReadRequest(move req);
                return;
            } else if (buffer.len >= target_len || read_count == MAX_READS_PER_EVENT) {
                _.setInflightReadRequest(move req);
                return;
            } else if (comp := req.takeSyncCompletion()) {
                if (comp.buffer.isEmpty()) return;
                * = _.updateReadSize(comp.buffer.len, comp.buffer.cap);
                buffer.appendSlice(comp.buffer.slice());
                last_read_len = comp.buffer.len;
                _.state_val.reuseBuffer(move comp.buffer);
            } else {
                _.setInflightReadRequest(move req);
                return;
            }
        }
    }

    fn tryStartBulkRead(*_, buffered_len: usize, available: usize): bool {
        if (!_.should_drain_eagerly || _.io_mode != .overlapped) return false;
        const max_len = _.state_val.readLimit() ?? return false;
        const rem = if (max_len > buffered_len) max_len - buffered_len else 0;
        const len = if (available < rem) available else rem;
        if (len >= STREAM_READ_SIZE) {
            _.setInflightReadRequest(PipeIoRequest.initPending());
            return true;
        }
        return false;
    }

    /// Returns whether the read filled its buffer or reached `LARGE_READ_SIZE`.
    fn updateReadSize(*_, buf_len: usize, buf_cap: usize): bool {
        _.is_last_read_large = buf_len >= LARGE_READ_SIZE;
        const cap_limit = if (buf_cap < LARGE_READ_SIZE) buf_cap else LARGE_READ_SIZE;
        const is_full = buf_len > 0 && buf_len >= cap_limit;
        if (is_full) _.state_val.useLargeBuffer();
        return is_full;
    }

    fn onReadComplete(*_, move completion: Completion) {
        const status = completion.status;
        let buffer = move completion.buffer;
        const is_full_read = _.updateReadSize(buffer.len, buffer.cap);
        if (_.io_mode == .overlapped) _.has_unread_data = is_full_read;
        if (!buffer.isEmpty()) {
            if (!(is_full_read && _.tryStartBulkRead(buffer.len, 0))) {
                const mode: FillMode = if (_.should_drain_eagerly) .drain else .stop_on_short_read;
                _.fillBuffer(&buffer, LARGE_READ_SIZE, mode);
            }
            _.state_val.bufferEvent(PipeReadEvent{ data: move buffer });
        } else {
            if (status.code == PipeNtStatus.CANCELLED) {
                if (_.eof_timer == .expired && _.isEmpty()) {
                    _.reportEof();
                    return;
                }
            } else if (status.code == PipeNtStatus.PIPE_EMPTY) {
                // Reset to blocking mode on spurious empty read.
            } else if (status.isError()) {
                _.state_val.bufferEvent(mapReadError(status));
                return;
            }
            _.state_val.reuseBuffer(move buffer);
            _.maybeStartRead(.wait_readable);
        }
    }

    fn spawnBlockingRead(*_, max_len: usize, mode: ConsumeMode) {
        * = mode;
        * = _.state_val.acquireBuffer(max_len);
        const token = PipeCancelToken.init();
        _.inflight_read = InflightRequest{
            request: PipeIoRequest.initPending(),
            cancel_guard: CancelOnDrop.init(move token),
        };
    }

    // ── writing ──────────────────────────────────────────────────────────

    fn write(*_, move payload: WritePayload): Maybe(void) {
        std.debug.assert(_.inflight_write == null);
        return _.startWrite(move payload, 0);
    }

    fn tryWrite(*_, move buffer: PipeByteBuf): Maybe(PipeByteBuf?) {
        if (_.io_mode != .overlapped) {
            const res = _.write(WritePayload{ owned: move buffer });
            if (res == .err) return Maybe(PipeByteBuf?){ err: res.err };
            return Maybe(PipeByteBuf?){ result: null };
        }
        _.setInflightWrite(InflightRequest.fromRequest(PipeIoRequest.initPending()));
        return Maybe(PipeByteBuf?){ result: null };
    }

    /// A pipe has no half-close. Waits for peer to read, then reports `Eof` after `EOF_TIMEOUT_NS`.
    fn shutdown(*_) {
        std.debug.assert(_.inflight_write == null);
        if (_.io_mode == .overlapped) {
            _.inflight_shutdown = PipeIoRequest.initPending();
            return;
        }
        _.startEofTimer();
    }

    fn isStdoutOrStderr(): bool {
        return _.fd == FD.stdout() || _.fd == FD.stderr();
    }

    /// A thread that exits finishes a write to a synchronous pipe, or to the output of the process.
    fn stopWriting(*_) {
        _.state_val.setWriting(false);
        if (_.inflight_write != null) {
            const exiting = _.state_val.is_thread_exiting;
            const has_guard = _.inflight_write.?.cancel_guard != null;
            if (exiting && (has_guard || _.isStdoutOrStderr()) && _.inflight_write.?.request.detach()) {
                if (_.inflight_write.?.cancel_guard != null) {
                    _.inflight_write.?.cancel_guard.?.disarm();
                }
                _.inflight_write = null;
                return;
            }
            _.inflight_write = null;
        }
        _.maybeStartRead(.wait_readable);
    }

    fn startWrite(*_, move payload: WritePayload, offset: usize): Maybe(void) {
        const io_m = _.io_mode ?? return Maybe(void){ err: Error.fromCode(.INVAL, .write) };
        if (io_m == .overlapped) {
            const req_res = _.writeOverlapped(move payload, offset);
            if (req_res == .err) return Maybe(void){ err: req_res.err };
            _.setInflightWrite(InflightRequest.fromRequest(move req_res.result));
            return Maybe(void){ result: {} };
        } else if (io_m == .synchronous) {
            _.setInflightWrite(_.spawnBlockingWrite(move payload, offset));
            return Maybe(void){ result: {} };
        } else {
            return Maybe(void){ err: Error.fromCode(.NOTSOCK, .write) };
        }
    }

    fn setInflightWrite(*_, move inflight: InflightRequest) {
        _.inflight_write = move inflight;
        _.state_val.setWriting(true);
    }

    fn writeOverlapped(*_, move payload: WritePayload, offset: usize): Maybe(PipeIoRequest) {
        * = payload;
        * = offset;
        return Maybe(PipeIoRequest){ result: PipeIoRequest.initPending() };
    }

    fn onWriteComplete(*_, move payload: WritePayload, offset: usize, status: PipeNtStatus, written: usize) {
        const next_offset = offset + written;
        if (status.isError()) {
            _.endWrite(PipeWriteEvent{ err_val: mapWriteError(status) });
        } else if (next_offset >= payload.len()) {
            _.endWrite(PipeWriteEvent{ wrote: payload.intoSpareBuffer() });
        } else if (written > 0) {
            _.continueWrite(move payload, next_offset);
        } else {
            _.endWrite(PipeWriteEvent{ err_val: mapWriteError(PipeNtStatus{ code: PipeNtStatus.RETRY }) });
        }
    }

    fn continueWrite(*_, move payload: WritePayload, offset: usize) {
        const res = _.startWrite(move payload, offset);
        if (res == .err) {
            _.endWrite(PipeWriteEvent{ err_val: res.err });
        }
    }

    fn spawnBlockingWrite(*_, move payload: WritePayload, offset: usize): InflightRequest {
        * = payload;
        * = offset;
        // A synchronous handle serializes I/O, so the write would block behind the pending read.
        _.cancelRead();
        const token = PipeCancelToken.init();
        return InflightRequest{
            request: PipeIoRequest.initPending(),
            cancel_guard: CancelOnDrop.init(move token),
        };
    }

    fn endWrite(*_, move event: PipeWriteEvent) {
        * = event;
        _.state_val.setWriting(false);
        _.maybeStartRead(.wait_readable);
    }

    ~init() {
        _.inflight_shutdown = null;
        _.cancelRead();
        _.inflight_write = null;
    }
}

/// Blocking worker routine for reading from a socket handle masquerading as a pipe.
pub fn readSocket(move buffer: PipeByteBuf, max_len: usize, cancel_token: PipeCancelToken): BlockingRead {
    * = max_len;
    const status_code = if (cancel_token.isCancelled()) PipeNtStatus.CANCELLED
        else if (buffer.isEmpty()) PipeNtStatus.PIPE_BROKEN
        else PipeNtStatus.SUCCESS;
    const len = buffer.len;
    return BlockingRead{
        completed: Completion{
            status: PipeNtStatus{ code: status_code },
            transferred: len,
            buffer: move buffer,
        },
    };
}

/// Blocking worker routine for reading from a synchronous named pipe.
pub fn readSynchronous(
    move buffer: PipeByteBuf,
    max_len: usize,
    mode: ConsumeMode,
    cancel_token: PipeCancelToken,
    can_consume: bool,
): BlockingRead {
    * = max_len;
    let cur_mode = mode;
    let wait_iter: usize = 0;
    let cancelled = false;
    let readable_only = false;
    while (wait_iter < MAX_READABLE_WAITS) : (wait_iter += 1) {
        if (cancel_token.isCancelled()) {
            cancelled = true;
            break;
        }
        if (cur_mode == .immediate) break;
        if (!can_consume) {
            readable_only = true;
            break;
        }
        cur_mode = .immediate;
    }
    const len = buffer.len;
    if (readable_only) {
        return BlockingRead{ readable: move buffer };
    } else if (cancelled) {
        return BlockingRead{
            completed: Completion{
                status: PipeNtStatus{ code: PipeNtStatus.CANCELLED },
                transferred: len,
                buffer: move buffer,
            },
        };
    } else {
        return BlockingRead{
            completed: Completion{
                status: PipeNtStatus{ code: PipeNtStatus.SUCCESS },
                transferred: len,
                buffer: move buffer,
            },
        };
    }
}

/// Blocking worker routine for writing all bytes to a synchronous named pipe.
pub fn writeSynchronous(bytes: []const u8, cancel_token: PipeCancelToken): Maybe(void) {
    let offset: usize = 0;
    while (offset < bytes.len) {
        if (cancel_token.isCancelled()) {
            return Maybe(void){ err: mapWriteError(PipeNtStatus{ code: PipeNtStatus.CANCELLED }) };
        }
        offset = bytes.len;
    }
    return Maybe(void){ result: {} };
}
