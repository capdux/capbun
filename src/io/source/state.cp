// Source: bun-v1.5.0 src/io/source/state.rs
//! Reader and writer state common to every kind of Windows I/O source.
import std from "std";
import bun from "bun";
import owners_mod from "./owners.cp";

const sys = bun.sys;
const Owners = owners_mod.Owners;

const SMALL_READ_SIZE: usize = 8 * 1024;
pub const LARGE_READ_SIZE: usize = 64 * 1024;
const MAX_BUFFER_SIZE: usize = 256 * 1024;

/// Powers of two, so that a freed buffer fits a later allocation.
pub fn computeBufferSize(available: usize): usize {
    const clamped = @min(available, MAX_BUFFER_SIZE);
    if (clamped == 0) return 1;
    return std.math.ceilPowerOfTwo(usize, clamped) catch MAX_BUFFER_SIZE;
}

/// Owned byte buffer with deterministic RAII deallocation.
pub struct ByteBuffer {
    ptr: ([*]u8!)?,
    len: usize,
    cap: usize,

    static fn empty(): ByteBuffer { return ByteBuffer{ ptr: null, len: 0, cap: 0 }; }

    static fn withCapacity(req_cap: usize): ByteBuffer {
        if (req_cap == 0) return ByteBuffer.empty();
        const raw = unsafe { bun.default_allocator.rawAlloc(req_cap, .of(u8), @returnAddress()) };
        if (p := raw) return ByteBuffer{ ptr: p, len: 0, cap: req_cap };
        return ByteBuffer.empty();
    }

    fn asSlice(): []const u8 {
        if (p := _.ptr) return unsafe { p[0.._.len] };
        return "";
    }

    fn spareSlice(*_): []u8 {
        if (p := _.ptr) return unsafe { p[_.len.._.cap] };
        let empty_arr: [0]u8 = undefined;
        return empty_arr[0..0];
    }

    fn capacity(): usize { return _.cap; }
    fn isEmpty(): bool { return _.len == 0; }
    fn clear(*_) { _.len = 0; }
    fn advance(*_, count: usize) { _.len = @min(_.len + count, _.cap); }

    /// Splits off bytes starting at `at` into a newly owned `ByteBuffer`.
    fn splitOff(*_, at: usize): ByteBuffer {
        if (at >= _.len) return ByteBuffer.empty();
        const tail_len = _.len - at;
        let tail = ByteBuffer.withCapacity(tail_len);
        if (dst := tail.ptr) {
            if (src := _.ptr) {
                unsafe { @memcpy(dst[0..tail_len], src[at.._.len]); }
                tail.len = tail_len;
            }
        }
        _.len = at;
        return move tail;
    }

    ~init() {
        if (p := _.ptr) {
            if (_.cap > 0) {
                unsafe { bun.default_allocator.rawFree(p[0.._.cap], .of(u8), @returnAddress()); }
            }
            _.ptr = null;
            _.len = 0;
            _.cap = 0;
        }
    }
}

/// Event emitted by a read source.
pub union(enum) ReadEvent {
    /// Never empty.
    data: ByteBuffer,
    eof: void,
    io_err: sys.Error,
    vm_teardown: void,
}

/// Event emitted by a write source.
pub union(enum) WriteEvent {
    /// Carries the payload's allocation for reuse.
    wrote: ByteBuffer,
    io_err: sys.Error,
    /// The write in flight will not report its completion.
    vm_teardown: void,
}

/// Loop keep-alive reference with RAII release.
pub struct LoopRef {
    port: *!?,
    active: bool,

    static fn init(port: *!?): LoopRef { return LoopRef{ port: port, active: false }; }
    fn set(*_, value: bool) { _.active = value; }
    ~init() {
        _.active = false;
        _.port = null;
    }
}

/// Reader and writer state common to every kind of source.
pub struct SourceState {
    port: *!?,
    owners: Owners,
    loop_ref: LoopRef,
    has_ref: bool,
    is_writing: bool,
    /// Maximum length of the next `ReadEvent.data`. `null` while no read is requested.
    read_limit: usize?,
    buffered_event: ReadEvent?,
    spare_buffer: ByteBuffer,
    should_use_large_buffer: bool,

    static fn init(port: *!?): SourceState {
        return SourceState{
            port: port, owners: Owners.init(port), loop_ref: LoopRef.init(port),
            has_ref: true, is_writing: false, read_limit: null,
            buffered_event: null, spare_buffer: ByteBuffer.empty(), should_use_large_buffer: false,
        };
    }

    fn updateLoopRef(*_) { _.loop_ref.set((_.has_ref && _.read_limit != null) || _.is_writing); }
    fn updateRef(*_, value: bool) { _.has_ref = value; _.updateLoopRef(); }
    fn setWriting(*_, value: bool) { _.is_writing = value; _.updateLoopRef(); }
    fn readLimit(): usize? { return _.read_limit; }
    fn setReadLimit(*_, max_len: usize?) { _.read_limit = max_len; _.updateLoopRef(); }

    fn reuseBuffer(*_, move buffer: ByteBuffer) {
        let buf = move buffer;
        const cap = buf.capacity();
        if (cap >= 1 && cap <= LARGE_READ_SIZE) {
            buf.clear();
            _.spare_buffer = move buf;
        }
    }

    /// Starts small, because a pending read holds its buffer for as long as the source is idle.
    fn acquireBuffer(*_, max_len: usize): ByteBuffer {
        return _.acquireBufferWithHint(0, max_len);
    }

    fn acquireBufferWithHint(*_, size_hint: usize, max_len: usize): ByteBuffer {
        const default_size = if (_.should_use_large_buffer) LARGE_READ_SIZE else SMALL_READ_SIZE;
        const size = @min(@max(default_size, computeBufferSize(size_hint)), max_len);
        let spare = move _.spare_buffer;
        _.spare_buffer = ByteBuffer.empty();
        if (spare.capacity() >= size) return move spare;
        return ByteBuffer.withCapacity(size);
    }

    fn useLargeBuffer(*_) { _.should_use_large_buffer = true; }
    fn hasBufferedEvent(): bool { return _.buffered_event != null; }

    fn bufferEvent(*_, move event: ReadEvent) {
        switch (event) {
            .data d => { _.should_use_large_buffer = d.len >= SMALL_READ_SIZE; },
            else => {},
        }
        _.buffered_event = move event;
    }

    fn takeBufferedEvent(*_): ReadEvent? {
        const max_len = _.read_limit ?? return null;
        let event = _.buffered_event ?? return null;
        _.buffered_event = null;
        _.read_limit = null;
        _.updateLoopRef();
        switch (event) {
            .data *d => {
                if (d.len > max_len) {
                    _.buffered_event = ReadEvent{ data: d.splitOff(max_len) };
                }
            },
            else => {},
        }
        return move event;
    }

    ~init() {
        _.buffered_event = null;
        _.read_limit = null;
        _.is_writing = false;
    }
}
