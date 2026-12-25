// Source: bun-v1.5.0 src/io/source/file.rs
//! Disk file and device I/O source with RAII handle closing and cancellation.
import std from "std";
import bun from "bun";
import state_mod from "./state.cp";

const sys = bun.sys;
const FD = bun.FD;
const ByteBuffer = state_mod.ByteBuffer;
const ReadEvent = state_mod.ReadEvent;
const SourceState = state_mod.SourceState;

/// Owned OS file descriptor. Closing the last handle to a device can block.
pub struct OwnedFd {
    fd: bun.FileDescriptor,
    /// Closing the last handle to a device can block.
    is_only_handle: bool,
    closed: bool,

    static fn init(fd: bun.FileDescriptor, is_only_handle: bool): OwnedFd {
        return OwnedFd{ fd: fd, is_only_handle: is_only_handle, closed: false };
    }

    fn raw(): bun.FileDescriptor { return _.fd; }

    ~init() {
        if (!_.closed) {
            _.closed = true;
            // Closing the last handle to a device may block; route through bun.FD close.
            FD.cast(_.fd).close();
        }
    }
}

/// Cooperative cancellation token for blocking device reads.
pub struct CancelToken {
    cancelled: std.atomic.Value(bool),

    static fn init(): CancelToken {
        return CancelToken{ cancelled: std.atomic.Value(bool).init(false) };
    }

    fn cancel(*_) { _.cancelled.store(true, .seq_cst); }
    fn isCancelled(): bool { return _.cancelled.load(.seq_cst); }
    ~init() { _.cancelled.store(true, .seq_cst); }
}

/// Tracks an in-flight asynchronous read request and its optional cancellation token.
pub struct InflightRead {
    active: bool,
    cancel_token: CancelToken?,

    static fn initDeferred(): InflightRead { return InflightRead{ active: true, cancel_token: null }; }
    static fn initBlocking(move token: CancelToken): InflightRead {
        return InflightRead{ active: true, cancel_token: move token };
    }

    fn cancel(*_) {
        if (*tok := _.cancel_token) tok.cancel();
        _.active = false;
    }

    ~init() { _.cancel(); }
}

/// Tracks an in-flight asynchronous write request with an atomic cancellation flag.
pub struct InflightWrite {
    active: bool,
    is_cancelled: std.atomic.Value(bool),

    static fn init(): InflightWrite {
        return InflightWrite{ active: true, is_cancelled: std.atomic.Value(bool).init(false) };
    }

    fn cancelUnstarted(*_) {
        _.is_cancelled.store(true, .seq_cst);
        _.active = false;
    }

    fn isCancelled(): bool { return _.is_cancelled.load(.seq_cst); }
    ~init() { _.active = false; }
}

/// A disk file, which is read and written on the thread of the loop, or a device, whose I/O can block indefinitely.
pub struct File {
    state_val: SourceState,
    fd: OwnedFd,
    is_on_disk: bool,
    /// `null` uses the current file position.
    offset: u64?,
    inflight_read: InflightRead?,
    /// The flag cancels the write if it has not started.
    inflight_write: InflightWrite?,

    static fn init(port: *!?, fd: bun.FileDescriptor, is_only_handle: bool): File {
        let st = SourceState.init(port);
        st.useLargeBuffer();
        return File{
            state_val: move st,
            fd: OwnedFd.init(fd, is_only_handle),
            is_on_disk: detectDiskFile(fd),
            offset: null,
            inflight_read: null,
            inflight_write: null,
        };
    }

    fn state(*_): *SourceState { return &_.state_val; }
    fn isOnDisk(): bool { return _.is_on_disk; }
    fn setOffset(*_, offset: u64) { _.offset = offset; }

    fn advanceOffset(*_, len: usize) {
        if (cur := _.offset) _.offset = cur + @as(u64, @intCast(len));
    }

    fn read(*_, max_len: usize) {
        _.state_val.setReadLimit(max_len);
        _.maybeStartRead();
    }

    fn readSync(*_, buf: []u8): sys.Maybe(usize) {
        const res = if (off := _.offset)
            sys.pread(FD.cast(_.fd.raw()), buf, @as(i64, @intCast(off)))
        else
            sys.read(FD.cast(_.fd.raw()), buf);
        switch (res) {
            .result n => {
                _.advanceOffset(n);
                return sys.Maybe(usize){ result: n };
            },
            .err e => return sys.Maybe(usize){ err: sys.Error.fromCode(e.getErrno(), .read) },
        }
    }

    fn readIntoEvent(*_, max_len: usize): ReadEvent {
        let buffer = _.state_val.acquireBuffer(max_len);
        const spare = buffer.spareSlice();
        const cap_len = @min(spare.len, max_len);
        const res = _.readSync(spare[0..cap_len]);
        switch (res) {
            .result n => {
                if (n == 0) return ReadEvent{ eof: {} };
                buffer.advance(n);
                return ReadEvent{ data: move buffer };
            },
            .err e => return ReadEvent{ io_err: e },
        }
    }

    fn pause(*_) { _.state_val.setReadLimit(null); }

    fn write(*_, move buffer: ByteBuffer) {
        let inflight = InflightWrite.init();
        _.state_val.setWriting(true);
        let remaining = buffer.asSlice();
        const result = if (inflight.isCancelled())
            sys.Maybe(void){ err: sys.Error.fromCode(.CANCELED, .write) }
        else
            _.writeSync(&remaining);
        _.inflight_write = move inflight;
        _.state_val.setWriting(false);
        * = result;
    }

    fn writeSync(*_, bytes: *[]const u8): sys.Maybe(void) {
        while (bytes.*.len > 0) {
            const res = sys.write(FD.cast(_.fd.raw()), bytes.*);
            switch (res) {
                .result n => {
                    if (n == 0) return sys.Maybe(void){ err: sys.Error.fromCode(.IO, .write) };
                    bytes.* = bytes.*[n..];
                },
                .err e => return sys.Maybe(void){ err: e },
            }
        }
        return sys.Maybe(void){ result: {} };
    }

    fn cancelUnstartedWrite(*_) {
        if (*inflight := _.inflight_write) inflight.cancelUnstarted();
        _.inflight_write = null;
    }

    fn maybeStartRead(*_) {
        const max_len = _.state_val.readLimit() ?? return;
        if (_.inflight_read != null) return;
        if (_.is_on_disk || _.state_val.hasBufferedEvent()) {
            _.inflight_read = InflightRead.initDeferred();
            if (_.is_on_disk) {
                const event = _.readIntoEvent(max_len);
                _.state_val.bufferEvent(move event);
            }
            _.inflight_read = null;
            return;
        }
        let token = CancelToken.init();
        const buffer = _.state_val.acquireBuffer(max_len);
        const event = readDevice(_.fd.raw(), move buffer, max_len, _.offset, &token);
        switch (event) {
            .data d => _.advanceOffset(d.len),
            else => {},
        }
        _.state_val.bufferEvent(move event);
        _.inflight_read = InflightRead.initBlocking(move token);
        _.inflight_read = null;
    }

    ~init() {
        _.pause();
        if (*inflight := _.inflight_read) inflight.cancel();
        _.inflight_read = null;
        _.inflight_write = null;
    }
}

fn detectDiskFile(fd: bun.FileDescriptor): bool {
    if (comptime bun.Environment.isWindows) {
        const file_type = unsafe { bun.windows.GetFileType(FD.cast(fd).native()) };
        return file_type == bun.windows.FILE_TYPE_DISK;
    }
    return true;
}

fn readDevice(
    fd: bun.FileDescriptor,
    move buffer: ByteBuffer,
    max_len: usize,
    offset: u64?,
    token: *const CancelToken,
): ReadEvent {
    let buf = move buffer;
    while (!token.isCancelled()) {
        const spare = buf.spareSlice();
        const to_read = @min(spare.len, max_len);
        const res = if (off := offset)
            sys.pread(FD.cast(fd), spare[0..to_read], @as(i64, @intCast(off)))
        else
            sys.read(FD.cast(fd), spare[0..to_read]);
        switch (res) {
            .result n => {
                if (n > 0) {
                    buf.advance(n);
                    return ReadEvent{ data: move buf };
                }
                return ReadEvent{ eof: {} };
            },
            .err e => {
                const code = e.getErrno();
                if (code == .AGAIN) return ReadEvent{ io_err: sys.Error.fromCode(.AGAIN, .read) };
                if (code == .PIPE) return ReadEvent{ eof: {} };
                if (code == .ACCES) return ReadEvent{ io_err: sys.Error.fromCode(.BADF, .read) };
                return ReadEvent{ io_err: sys.Error.fromCode(code, .read) };
            },
        }
    }
    return ReadEvent{ eof: {} };
}
