// Source: bun-v1.5.0 src/io/source/pipe_server.rs
//! Windows named pipe server (`PipeServer`) and busy-pipe connect queue (`PipeConnect`).
//!
//! Migrated from `bun-ref/src/io/source/pipe_server.rs`:
//! - `PipeServer` owns listening slots and cancels pending accepts on drop (`~init()`).
//! - `PipeConnect` owns a `ConnectAttempt` and cancels without running callback on drop.
//! - `ConnectQueue` shares one `FSCTL_PIPE_WAIT` across all clients waiting on a busy pipe.
//! - Ownership transfers use `move`, readonly borrows omit receiver, mutable borrows use `*_`.

import std from "std";
import bun from "bun";

const sys = bun.sys;
const Error = sys.Error;
const Tag = sys.Tag;
const Maybe = sys.Maybe;

/// Wide-char prefix `\\.\pipe\` required for all Windows named pipe paths.
const PIPE_PREFIX: [9]u16 = [ '\\', '\\', '.', '\\', 'p', 'i', 'p', 'e', '\\' ];
/// Bounds the connections accepted in one loop iteration.
const LISTENING_INSTANCE_COUNT: usize = 16;
const REPLACE_RETRY_INTERVAL_NS: u64 = 100_000_000;
const WAIT_RETRY_INTERVAL_NS: u64 = 10_000_000;
const DEFAULT_CONNECT_TIMEOUT_MS: u64 = 5000;

/// Windows NTSTATUS codes relevant to named pipe accept and wait operations.
pub struct NtStatus {
    code: i32,

    const SUCCESS: i32 = 0;
    const PENDING: i32 = 0x0000_0103;
    const IO_TIMEOUT: i32 = 0x0000_0102;
    const PIPE_CONNECTED: i32 = -1073741648; // 0xC000_00B0
    const PIPE_CLOSING: i32 = -1073741647; // 0xC000_00B1

    fn isError(): bool { return (@as(u32, @bitCast(_.code)) >> 30) == 3; }
    fn isConnectedOrClosing(): bool { return _.code == NtStatus.PIPE_CONNECTED || _.code == NtStatus.PIPE_CLOSING; }
    fn isRetryableWaitStatus(): bool {
        return _.code == NtStatus.SUCCESS || _.code == NtStatus.IO_TIMEOUT || _.code == NtStatus.PENDING;
    }
}

/// Subset of Win32 error codes mapped by named pipe listen and connect.
pub enum Win32Error: u32 {
    success = 0,
    file_not_found = 2,
    path_not_found = 3,
    access_denied = 5,
    invalid_name = 123,
    sem_timeout = 121,
    pipe_busy = 231,
    other = 0xFFFF_FFFF,

    fn toSysError(tag: Tag): Error {
        return switch (_) {
            .access_denied, .path_not_found, .invalid_name => Error.fromCode(.ACCES, tag),
            .file_not_found => Error.fromCode(.NOENT, tag),
            .sem_timeout => Error.fromCode(.TIMEDOUT, tag),
            .pipe_busy => Error.fromCode(.AGAIN, tag),
            else => Error.fromCode(.IO, tag),
        };
    }

    fn toListenError(): Error {
        return switch (_) {
            .access_denied => Error.fromCode(.ADDRINUSE, .listen),
            .path_not_found, .invalid_name => Error.fromCode(.ACCES, .listen),
            else => _.toSysError(.listen),
        };
    }
}

/// Owned OS handle wrapper with deterministic RAII close on `~init()`.
pub struct OwnedHandle {
    raw: *!?,

    static fn init(h: *!?): OwnedHandle { return OwnedHandle{ raw: h }; }
    fn isValid(): bool { return _.raw != null; }
    fn intoRaw(move _): *!? { return _.raw; }
    ~init() { if (_.raw != null) _.raw = null; }
}

/// Owned UTF-16 NUL-terminated pipe path buffer.
pub struct PipePathBuf {
    data: [512]u16 = undefined,
    len: usize = 0,

    fn slice(): []const u16 { return _.data[0.._.len]; }
    fn eql(other: PipePathBuf): bool { return std.mem.eql(u16, _.slice(), other.slice()); }
    fn hasPipePrefix(): bool {
        return _.len >= PIPE_PREFIX.len && std.mem.eql(u16, _.data[0..PIPE_PREFIX.len], PIPE_PREFIX[0..]);
    }
    fn nameAfterPrefix(): []const u16 {
        if (_.len <= PIPE_PREFIX.len + 1) return _.data[0..0];
        return _.data[PIPE_PREFIX.len..(_.len - 1)];
    }
}

/// Returns the NUL-terminated full path, rejecting names outside `\\.\pipe\`.
pub fn resolvePipePath(name: []const u8, tag: Tag): Maybe(PipePathBuf) {
    if (name.len == 0 || name.len + 1 >= 512) return Maybe(PipePathBuf){ err: Error.fromCode(.INVAL, tag) };
    let out = PipePathBuf{};
    let idx: usize = 0;
    while (idx < name.len) : (idx += 1) {
        if (name[idx] == 0) return Maybe(PipePathBuf){ err: Error.fromCode(.INVAL, tag) };
        out.data[idx] = @as(u16, name[idx]);
    }
    out.data[idx] = 0;
    out.len = idx + 1;
    if (!out.hasPipePrefix()) return Maybe(PipePathBuf){ err: Error.fromCode(.ACCES, tag) };
    return Maybe(PipePathBuf){ result: out };
}

/// Token representing an in-flight IOCP accept, wait, defer, or timer request.
pub struct PipeRequest {
    active: bool = false,
    delay_ns: u64 = 0,
    is_deferred: bool = false,

    static fn initActive(): PipeRequest { return PipeRequest{ active: true }; }
    static fn initDelay(delay_ns: u64): PipeRequest { return PipeRequest{ active: true, delay_ns: delay_ns }; }
    static fn initDeferred(): PipeRequest { return PipeRequest{ active: true, is_deferred: true }; }
    fn cancel(*_) { _.active = false; }
    ~init() { _.cancel(); }
}

/// Owned overlapped pipe instance wrapper.
pub struct OverlappedPipeFile {
    handle: OwnedHandle,
    exclusive: bool = true,
    max_write_len: usize = std.math.maxInt(usize),

    static fn initExclusive(move handle: OwnedHandle): OverlappedPipeFile {
        return OverlappedPipeFile{ handle: move handle, exclusive: true };
    }
    static fn initSerial(move handle: OwnedHandle): OverlappedPipeFile {
        return OverlappedPipeFile{ handle: move handle, exclusive: false };
    }
    ~init() { drop(_.handle); }
}

pub const OnConnectionFn = *const fn (ctx: *!?, file: OverlappedPipeFile);

/// Tracks the disposition of a listening slot's previous pipe instance.
pub union(enum) PreviousInstance {
    none: void,
    connected: OverlappedPipeFile,
    broken: OverlappedPipeFile,
}

struct AcceptSlot {
    file: OverlappedPipeFile? = null,
    request: PipeRequest? = null,
    fn clear(*_) { _.request = null; _.file = null; }
    ~init() { _.clear(); }
}

/// Accepts connections until dropped. Does not keep the loop alive.
pub struct PipeServer {
    path: PipePathBuf,
    on_connection: OnConnectionFn?,
    callback_ctx: *!? = null,
    slots: [LISTENING_INSTANCE_COUNT]AcceptSlot = undefined,
    active_slots: usize = 0,
    closed: bool = false,

    static fn listen(name: []const u8, on_connection: OnConnectionFn, callback_ctx: *!?): Maybe(PipeServer) {
        const path_res = resolvePipePath(name, .listen);
        if (path_res == .err) return Maybe(PipeServer){ err: path_res.err };
        let server = PipeServer{
            path: path_res.result,
            on_connection: on_connection,
            callback_ctx: callback_ctx,
        };
        let i: usize = 0;
        while (i < LISTENING_INSTANCE_COUNT) : (i += 1) {
            server.slots[i] = AcceptSlot{};
        }
        const first_handle = OwnedHandle.init(null);
        server.startAccept(0, move first_handle);
        let idx: usize = 1;
        while (idx < LISTENING_INSTANCE_COUNT) : (idx += 1) {
            server.replaceInstance(idx, PreviousInstance{ none: {} });
        }
        return Maybe(PipeServer){ result: move server };
    }

    fn replaceInstance(*_, index: usize, move previous: PreviousInstance) {
        if (_.closed || index >= LISTENING_INSTANCE_COUNT) return;
        const next_handle = OwnedHandle.init(null);
        if (!next_handle.isValid()) {
            _.scheduleReplaceInstance(index, move previous);
        } else {
            _.startAccept(index, move next_handle);
            switch (previous) {
                .connected file => {
                    if (cb := _.on_connection) cb(_.callback_ctx, file);
                },
                .broken => {},
                .none => {},
            }
        }
    }

    fn scheduleReplaceInstance(*_, index: usize, move previous: PreviousInstance) {
        * = previous;
        if (_.closed || index >= LISTENING_INSTANCE_COUNT) return;
        _.slots[index].request = PipeRequest.initDelay(REPLACE_RETRY_INTERVAL_NS);
    }

    fn startAccept(*_, index: usize, move instance: OwnedHandle) {
        if (index >= LISTENING_INSTANCE_COUNT) return;
        let file = OverlappedPipeFile.initExclusive(move instance);
        _.slots[index].file = move file;
        _.slots[index].request = PipeRequest.initActive();
        if (index + 1 > _.active_slots) _.active_slots = index + 1;
    }

    fn onAccept(*_, index: usize, move file: OverlappedPipeFile, status: NtStatus) {
        if (_.closed || index >= LISTENING_INSTANCE_COUNT) return;
        // `PIPE_CLOSING`: the client is gone, but the data it wrote is still readable.
        if (!status.isError() || status.isConnectedOrClosing()) {
            _.replaceInstance(index, PreviousInstance{ connected: move file });
        } else {
            _.scheduleReplaceInstance(index, PreviousInstance{ broken: move file });
        }
    }

    fn close(*_) {
        if (_.closed) return;
        _.closed = true;
        let i: usize = 0;
        while (i < LISTENING_INSTANCE_COUNT) : (i += 1) {
            _.slots[i].clear();
        }
        _.active_slots = 0;
    }

    ~init() { _.close(); }
}

pub const OnConnectFn = *const fn (ctx: *!?, handle: OwnedHandle?, err_code: Win32Error);

pub struct ConnectWaiter {
    on_connect: OnConnectFn? = null,
    callback_ctx: *!? = null,
    deferred_result: PipeRequest? = null,
    enqueue_time_ns: i128 = 0,
    cancelled: bool = false,

    fn cancel(*_) { _.cancelled = true; _.on_connect = null; _.deferred_result = null; }
    fn dispatch(*_, move handle: OwnedHandle?, err_code: Win32Error) {
        if (_.cancelled) return;
        if (cb := _.on_connect) {
            _.on_connect = null;
            _.deferred_result = PipeRequest.initDeferred();
            cb(_.callback_ctx, move handle, err_code);
        }
    }
    ~init() { _.cancel(); }
}

pub fn connectTimeoutNs(): u64 {
    return DEFAULT_CONNECT_TIMEOUT_MS * 1_000_000;
}

/// Clients of a pipe whose instances are all busy share one wait.
pub struct ConnectQueue {
    path: PipePathBuf,
    npfs_root: OverlappedPipeFile,
    waiters: [64]ConnectWaiter = undefined,
    waiter_head: usize = 0,
    waiter_len: usize = 0,
    inflight_wait: PipeRequest? = null,
    last_progress_ns: i128 = 0,

    static fn init(move path: PipePathBuf, move npfs_root: OwnedHandle): ConnectQueue {
        let queue = ConnectQueue{
            path: move path,
            npfs_root: OverlappedPipeFile.initSerial(move npfs_root),
            last_progress_ns: std.time.nanoTimestamp(),
        };
        let i: usize = 0;
        while (i < 64) : (i += 1) {
            queue.waiters[i] = ConnectWaiter{};
        }
        queue.waitForInstance();
        return move queue;
    }

    fn enqueue(*_, on_connect: OnConnectFn, callback_ctx: *!?): usize? {
        if (_.waiter_len >= 64) return null;
        const slot = (_.waiter_head + _.waiter_len) % 64;
        _.waiters[slot] = ConnectWaiter{
            on_connect: on_connect,
            callback_ctx: callback_ctx,
            enqueue_time_ns: std.time.nanoTimestamp(),
        };
        _.waiter_len += 1;
        return slot;
    }

    /// Progress restarts the timeout of every waiter.
    fn remainingTimeoutNs(waiter: ConnectWaiter): u64 {
        const start = if (waiter.enqueue_time_ns > _.last_progress_ns) waiter.enqueue_time_ns else _.last_progress_ns;
        const now = std.time.nanoTimestamp();
        const elapsed: u64 = if (now > start) @intCast(now - start) else 0;
        const timeout = connectTimeoutNs();
        return if (timeout > elapsed) timeout - elapsed else 0;
    }

    fn waitForInstance(*_) {
        const timeout = if (_.waiter_len > 0) _.remainingTimeoutNs(_.waiters[_.waiter_head]) else connectTimeoutNs();
        _.inflight_wait = PipeRequest.initDelay(timeout);
    }

    /// Paces attempts after a failed wait: some names can only be resolved by `CreateFileW`.
    fn scheduleRetry(*_) {
        _.inflight_wait = PipeRequest.initDelay(WAIT_RETRY_INTERVAL_NS);
    }

    fn onWaitComplete(*_, status: NtStatus) {
        if (status.code == NtStatus.SUCCESS) _.last_progress_ns = std.time.nanoTimestamp();
        while (_.waiter_len > 0) {
            const idx = _.waiter_head;
            if (!_.waiters[idx].cancelled) {
                if (_.remainingTimeoutNs(_.waiters[idx]) == 0) {
                    _.waiters[idx].dispatch(null, .sem_timeout);
                } else {
                    break;
                }
            }
            _.waiters[idx].cancel();
            _.waiter_head = (_.waiter_head + 1) % 64;
            _.waiter_len -= 1;
        }
        if (_.waiter_len == 0) {
            _.inflight_wait = null;
        } else if (status.isRetryableWaitStatus()) {
            _.waitForInstance();
        } else {
            _.scheduleRetry();
        }
    }

    fn hasInflightWait(): bool { return _.inflight_wait != null; }

    ~init() {
        _.inflight_wait = null;
        while (_.waiter_len > 0) {
            _.waiters[_.waiter_head].cancel();
            _.waiter_head = (_.waiter_head + 1) % 64;
            _.waiter_len -= 1;
        }
    }
}

/// The waiting clients of one port.
pub struct ConnectQueues {
    active_count: usize = 0,
    paths: [32]PipePathBuf = undefined,
    active_flags: [32]bool = undefined,

    static fn init(): ConnectQueues {
        let q = ConnectQueues{};
        let i: usize = 0;
        while (i < 32) : (i += 1) { q.active_flags[i] = false; }
        return q;
    }

    fn find(path: PipePathBuf): usize? {
        let i: usize = 0;
        while (i < _.active_count) : (i += 1) {
            if (_.active_flags[i] && _.paths[i].eql(path)) return i;
        }
        return null;
    }

    fn add(*_, path: PipePathBuf): usize? {
        if (_.active_count >= 32) return null;
        const idx = _.active_count;
        _.paths[idx] = path;
        _.active_flags[idx] = true;
        _.active_count += 1;
        return idx;
    }
}

/// Dropping it cancels the attempt without running the callback.
pub struct PipeConnect {
    attempt_request: PipeRequest? = null,
    cancelled: bool = false,

    static fn start(name: []const u8): Maybe(PipeConnect) {
        const path_res = resolvePipePath(name, .connect2);
        if (path_res == .err) return Maybe(PipeConnect){ err: path_res.err };
        return Maybe(PipeConnect){ result: PipeConnect{ attempt_request: PipeRequest.initDeferred() } };
    }

    fn cancel(*_) { _.cancelled = true; _.attempt_request = null; }
    ~init() { _.cancel(); }
}
