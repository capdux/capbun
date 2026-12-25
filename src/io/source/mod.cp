// Source: bun-v1.5.0 src/io/source/mod.rs
//! I/O sources of the Windows readers and writers. Events come from the event loop only: never inside a call, never after drop.
import bun from "bun";
import owner_mod from "../owner.zig";
import owners_mod from "./owners.cp";
import state_mod from "./state.cp";
import file_mod from "./file.cp";
pub const owners = owners_mod;
pub const state = state_mod;
pub const file = file_mod;
pub const ByteBuffer = state_mod.ByteBuffer;
pub const ReadEvent = state_mod.ReadEvent;
pub const WriteEvent = state_mod.WriteEvent;
pub const SourceState = state_mod.SourceState;
pub const File = file_mod.File;

const sys = bun.sys;
const FD = bun.FD;
const Owner = owner_mod.Owner;

/// Handle classification used when opening a `Source`.
pub enum HandleKind: u8 { pipe, tty, file, unknown }

/// File descriptor that may or may not be owned by the caller.
pub union(enum) MaybeOwnedFile {
    owned: bun.FileDescriptor,
    borrowed: bun.FileDescriptor,

    fn fd(): bun.FileDescriptor {
        return switch (_) { .owned f => f, .borrowed f => f };
    }
    fn isOwned(): bool {
        return switch (_) { .owned => true, .borrowed => false };
    }
}

/// Shared read-only byte slice view (equivalent to `Rc<dyn AsRef<[u8]>>`).
pub struct SharedBytes {
    bytes: []const u8,
    fn asBytes(): []const u8 { return _.bytes; }
    fn toByteBuffer(): ByteBuffer {
        let out = ByteBuffer.withCapacity(_.bytes.len);
        const spare = out.spareSlice();
        if (spare.len >= _.bytes.len && _.bytes.len > 0) {
            @memcpy(spare[0.._.bytes.len], _.bytes);
            out.advance(_.bytes.len);
        }
        return move out;
    }
}

/// Write payload: either an owned reusable buffer or a shared read-only slice.
pub union(enum) WritePayload {
    owned: ByteBuffer,
    shared: SharedBytes,

    fn asBytes(): []const u8 {
        return switch (_) {
            .owned owned_bytes => owned_bytes.asSlice(),
            .shared shared_bytes => shared_bytes.asBytes(),
        };
    }

    fn intoBuffer(move _): ByteBuffer {
        return switch (_) {
            .owned owned_buf => move owned_buf,
            .shared shared_view => shared_view.toByteBuffer(),
        };
    }

    fn intoSpareBuffer(move _): ByteBuffer {
        return switch (_) {
            .owned owned_buf => move owned_buf,
            .shared => ByteBuffer.empty(),
        };
    }
}

/// Overlapped pipe source handle.
pub struct Pipe {
    state_val: SourceState,
    fd: bun.FileDescriptor,
    reading: bool,
    writing: bool,

    static fn open(port: *!?, fd: bun.FileDescriptor): Pipe {
        return Pipe{ state_val: SourceState.init(port), fd: fd, reading: false, writing: false };
    }
    static fn openForReading(port: *!?, fd: bun.FileDescriptor): Pipe {
        let p = Pipe.open(port, fd);
        p.reading = true;
        return move p;
    }
    fn state(*_): *SourceState { return &_.state_val; }
    fn read(*_, max_len: usize) { _.state_val.setReadLimit(max_len); }
    fn continueRead(*_, max_len: usize) { _.read(max_len); }
    fn pause(*_) { _.state_val.setReadLimit(null); }
    fn tryRead(*_): ReadEvent? { return _.state_val.takeBufferedEvent(); }
    fn write(*_, move payload: WritePayload): sys.Maybe(void) {
        * = payload;
        _.writing = true;
        _.state_val.setWriting(true);
        return sys.Maybe(void){ result: {} };
    }
    fn tryWrite(*_, move buffer: ByteBuffer): sys.Maybe(ByteBuffer?) {
        const res = _.write(WritePayload{ owned: move buffer });
        return switch (res) {
            .result => sys.Maybe(ByteBuffer?){ result: null },
            .err e => sys.Maybe(ByteBuffer?){ err: e },
        };
    }
    fn shutdown(*_) { _.writing = false; _.state_val.setWriting(false); }
    fn stopReading(*_) { _.reading = false; _.pause(); }
    fn stopWriting(*_) { _.writing = false; _.state_val.setWriting(false); }
}

/// Console source handle.
pub struct Console {
    state_val: SourceState,
    fd: bun.FileDescriptor,
    escape_sequences_enabled: bool,

    static fn init(port: *!?, fd: bun.FileDescriptor): Console {
        return Console{ state_val: SourceState.init(port), fd: fd, escape_sequences_enabled: false };
    }
    fn state(*_): *SourceState { return &_.state_val; }
    fn enableEscapeSequences(*_) { _.escape_sequences_enabled = true; }
    fn read(*_, max_len: usize) { _.state_val.setReadLimit(max_len); }
    fn pause(*_) { _.state_val.setReadLimit(null); }
    fn write(*_, move payload: WritePayload): sys.Maybe(void) { return _.writeSync(payload.asBytes()); }
    fn writeSync(*_, bytes: []const u8): sys.Maybe(void) {
        let remaining = bytes;
        while (remaining.len > 0) {
            const res = sys.write(FD.cast(_.fd), remaining);
            switch (res) {
                .result n => {
                    if (n == 0) return sys.Maybe(void){ err: sys.Error.fromCode(.IO, .write) };
                    remaining = remaining[n..];
                },
                .err e => return sys.Maybe(void){ err: e },
            }
        }
        return sys.Maybe(void){ result: {} };
    }
}

union(enum) Source {
    pipe: Pipe,
    console: Console,
    file: File,

    static fn open(port: *!?, maybe_file: MaybeOwnedFile, kind: HandleKind, for_reading: bool): sys.Maybe(Source) {
        const raw_fd = maybe_file.fd();
        if (!FD.cast(raw_fd).isValid()) return sys.Maybe(Source){ err: sys.Error.fromCode(.BADF, .open) };
        let target_fd = raw_fd;
        let is_only_handle = false;
        if (maybe_file.isOwned()) {
            is_only_handle = true;
        } else {
            // The handle is used after the caller may have closed its fd.
            const dup_res = sys.dup(FD.cast(raw_fd));
            switch (dup_res) {
                .result duplicated => { target_fd = duplicated.cast(); },
                .err e => return sys.Maybe(Source){ err: e },
            }
        }
        return switch (kind) {
            .pipe => sys.Maybe(Source){
                result: Source{ pipe: if (for_reading) Pipe.openForReading(port, target_fd) else Pipe.open(port, target_fd) },
            },
            .tty => sys.Maybe(Source){ result: Source{ console: Console.init(port, target_fd) } },
            else => sys.Maybe(Source){ result: Source{ file: File.init(port, target_fd, is_only_handle) } },
        };
    }

    fn state(*_): *SourceState {
        return switch (_) {
            .pipe *p => p.state(),
            .console *c => c.state(),
            .file *f => f.state(),
        };
    }

    fn diskFile(*_): (*File)? {
        return switch (_) {
            .file *f => if (f.isOnDisk()) f else null,
            else => null,
        };
    }

    fn isDiskFile(): bool {
        return switch (_) {
            .file f => f.isOnDisk(),
            else => false,
        };
    }

    fn updateRef(*_, value: bool) {
        switch (_) {
            .file => {},
            else => _.state().updateRef(value),
        }
    }
}

/// Readable Windows I/O source with deterministic owner cleanup on drop.
pub struct ReadSource {
    inner: Source,

    static fn fromPipe(move pipe: Pipe): ReadSource { return ReadSource{ inner: Source{ pipe: move pipe } }; }

    /// `offset` applies to files and devices only. `null` reads from the current file position.
    static fn open(port: *!?, maybe_file: MaybeOwnedFile, kind: HandleKind, offset: u64?): sys.Maybe(ReadSource) {
        const res = Source.open(port, maybe_file, kind, true);
        switch (res) {
            .err e => return sys.Maybe(ReadSource){ err: e },
            .result src => {
                let s = move src;
                if (off := offset) {
                    switch (s) { .file *f => f.setOffset(off), else => {} }
                }
                return sys.Maybe(ReadSource){ result: ReadSource{ inner: move s } };
            },
        }
    }

    /// Reads with plain blocking calls, like a child process would.
    static fn openAsFile(port: *!?, maybe_file: MaybeOwnedFile): sys.Maybe(ReadSource) {
        const res = Source.open(port, maybe_file, .file, false);
        return switch (res) {
            .err e => sys.Maybe(ReadSource){ err: e },
            .result src => sys.Maybe(ReadSource){ result: ReadSource{ inner: move src } },
        };
    }

    /// SAFETY: `owner` stays valid for `__bun_run_io` until it is replaced or `_` is dropped.
    fn setOwner(*_, owner: Owner) { _.inner.state().owners.setReader(owner); }
    fn updateRef(*_, value: bool) { _.inner.updateRef(value); }

    /// Requests one event of at most `max_len` bytes.
    fn read(*_, max_len: usize) {
        switch (_.inner) {
            .pipe *p => p.read(max_len),
            .console *c => c.read(max_len),
            .file *f => f.read(max_len),
        }
    }

    /// `read`, called right after handling the previous read's event.
    fn continueRead(*_, max_len: usize) {
        switch (_.inner) { .pipe *p => p.continueRead(max_len), else => _.read(max_len) }
    }

    /// The result of a read that completes while paused is buffered for the next `read`.
    fn pause(*_) {
        switch (_.inner) { .pipe *p => p.pause(), .console *c => c.pause(), .file *f => f.pause() }
    }

    /// Completes the requested `read` if an overlapped pipe with unshared input already has data.
    fn tryRead(*_): ReadEvent? {
        return switch (_.inner) { .pipe *p => p.tryRead(), else => null };
    }

    fn isDiskFile(): bool { return _.inner.isDiskFile(); }

    /// `null` unless it is a disk file.
    fn readDiskInto(*_, buf: []u8): sys.Maybe(usize)? {
        if (f := _.inner.diskFile()) return f.readSync(buf);
        return null;
    }

    /// `null` unless it is a disk file.
    fn readDisk(*_, max_len: usize): ReadEvent? {
        if (f := _.inner.diskFile()) return f.readIntoEvent(max_len);
        return null;
    }

    fn reuseBuffer(*_, move buffer: ByteBuffer) { _.inner.state().reuseBuffer(move buffer); }

    ~init() {
        _.inner.state().owners.clearReader();
        switch (_.inner) { .pipe *p => p.stopReading(), else => {} }
    }
}

/// Writable Windows I/O source with deterministic owner cleanup on drop.
pub struct WriteSource {
    inner: Source,

    static fn fromPipe(move pipe: Pipe): WriteSource { return WriteSource{ inner: Source{ pipe: move pipe } }; }

    static fn open(port: *!?, maybe_file: MaybeOwnedFile, kind: HandleKind): sys.Maybe(WriteSource) {
        const res = Source.open(port, maybe_file, kind, false);
        switch (res) {
            .err e => return sys.Maybe(WriteSource){ err: e },
            .result src => {
                let s = move src;
                switch (s) { .console *c => c.enableEscapeSequences(), else => {} }
                return sys.Maybe(WriteSource){ result: WriteSource{ inner: move s } };
            },
        }
    }

    fn isFile(): bool { return _.inner == .file; }
    /// SAFETY: see `ReadSource.setOwner`.
    fn setOwner(*_, owner: Owner) { _.inner.state().owners.setWriter(owner); }
    fn updateRef(*_, value: bool) { _.inner.updateRef(value); }

    /// On success, reports one event once all of `payload` is written or the write fails.
    fn write(*_, move payload: WritePayload): sys.Maybe(void) {
        if (_.inner == .pipe) {
            return _.inner.pipe.write(move payload);
        } else if (_.inner == .console) {
            return _.inner.console.write(move payload);
        } else {
            _.inner.file.write(payload.intoBuffer());
            return sys.Maybe(void){ result: {} };
        }
    }

    fn shutdownPipe(*_) {
        switch (_.inner) { .pipe *p => p.shutdown(), else => {} }
    }

    /// Like `write`, but returns `buffer` and reports no event if the write completed synchronously.
    fn tryWrite(*_, move buffer: ByteBuffer): sys.Maybe(ByteBuffer?) {
        if (_.inner == .pipe) {
            return _.inner.pipe.tryWrite(move buffer);
        } else {
            const res = _.write(WritePayload{ owned: move buffer });
            return switch (res) {
                .result => sys.Maybe(ByteBuffer?){ result: null },
                .err e => sys.Maybe(ByteBuffer?){ err: e },
            };
        }
    }

    fn isDiskFile(): bool { return _.inner.isDiskFile(); }

    /// `null` unless it is a disk file. `bytes` is left with what did not reach it.
    fn writeDisk(*_, bytes: *[]const u8): sys.Maybe(void)? {
        if (f := _.inner.diskFile()) return f.writeSync(bytes);
        return null;
    }

    fn isConsole(): bool { return _.inner == .console; }

    fn writeConsoleSync(*_, bytes: []const u8): sys.Maybe(void)? {
        return switch (_.inner) { .console *c => c.writeSync(bytes), else => null };
    }

    /// Without this, a file write still runs after the source is dropped.
    fn cancelUnstartedWrite(*_) {
        switch (_.inner) { .file *f => f.cancelUnstartedWrite(), else => {} }
    }

    ~init() {
        _.inner.state().owners.clearWriter();
        switch (_.inner) { .pipe *p => p.stopWriting(), else => {} }
    }
}
