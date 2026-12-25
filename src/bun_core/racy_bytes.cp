// Source: bun-v1.5.0 src/bun_core/racy_bytes.rs
import std from "std";
import bun from "bun";

/// Allocation failure error corresponding to Rust `AllocError`.
pub err AllocError { OutOfMemory }

/// Pair returned by `RacyBytes.splitAt`.
pub struct RacyBytesPair { head: RacyBytes, tail: RacyBytes }

/// Owned byte buffer with deterministic RAII cleanup for fallible copy/append operations.
pub struct RacyByteBuf {
    ptr: [*]u8! = undefined,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): RacyByteBuf { return RacyByteBuf{ ptr: undefined, len_val: 0, cap_val: 0 }; }
    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }

    fn slice(): []const u8 {
        if (_.len_val == 0) { let empty: [0]u8 = undefined; return empty[0..0]; }
        return unsafe { _.ptr[0.._.len_val] };
    }

    fn tryReserveExact(*_, additional: usize)! {
        const needed = _.len_val + additional;
        if (needed <= _.cap_val) return;
        unsafe {
            const buf = if (_.cap_val == 0)
                bun.default_allocator.alloc(u8, needed) catch return error.OutOfMemory
            else
                bun.default_allocator.realloc(_.ptr[0.._.cap_val], needed) catch return error.OutOfMemory;
            _.ptr = buf.ptr;
            _.cap_val = buf.len;
        }
    }

    ~init() {
        if (_.cap_val > 0) {
            unsafe { bun.default_allocator.free(_.ptr[0.._.cap_val]); }
            _.cap_val = 0;
            _.len_val = 0;
        }
    }
}

/// Exact-size iterator over fixed-size volatile chunks of `RacyBytes`.
pub struct RacyChunks<T> {
    bytes: RacyBytes,
    index: usize,
    count: usize,

    fn len(): usize { return _.count - _.index; }

    fn next(*_): T? {
        if (_.index >= _.count) return null;
        const offset = _.index * @sizeOf(T);
        _.index += 1;
        if (pair := _.bytes.splitAt(offset)) return pair.tail.first(T);
        return null;
    }
}

/// Bytes that can change at any time: a mapped file, or a buffer that another thread fills.
/// They can only be copied. To C++ it is an `FfiSlice<uint8_t>`, of which no two reads have to agree.
@c pub struct RacyBytes {
    start: [*]const u8!,
    length: usize,

    static fn fromSlice(bytes: []const u8): RacyBytes {
        return RacyBytes{ start: bytes.ptr, length: bytes.len };
    }

    fn len(): usize { return _.length; }
    fn isEmpty(): bool { return _.length == 0; }
    fn asPtr(): [*]const u8! { return _.start; }

    fn splitAt(at: usize): RacyBytesPair? {
        if (at > _.length) return null;
        const tail_len = _.length - at;
        const tail_start: [*]const u8! = unsafe { @ptrFromInt(@intFromPtr(_.start) +% at) };
        return RacyBytesPair{
            head: RacyBytes{ start: _.start, length: at },
            tail: RacyBytes{ start: tail_start, length: tail_len },
        };
    }

    /// Reads a `T` in machine byte order using a volatile unaligned load so each use sees the same bits.
    fn first(comptime T: type): T? {
        if (_.length < @sizeOf(T)) return null;
        return unsafe { const p: *align(1) const volatile T = @ptrCast(_.start); p.* };
    }

    fn last(comptime T: type): T? {
        if (_.length < @sizeOf(T)) return null;
        if (pair := _.splitAt(_.length - @sizeOf(T))) return pair.tail.first(T);
        return null;
    }

    fn chunks(comptime T: type): RacyChunks<T> {
        return RacyChunks<T>{ bytes: _, index: 0, count: _.length / @sizeOf(T) };
    }

    /// Copies as many bytes as fit into `to`.
    fn copyTo(to: []u8) {
        const count = @min(_.length, to.len);
        // SAFETY: both have `count` bytes, and what `to` borrows is not racy.
        if (count != 0) unsafe { @memcpy(to[0..count], _.start[0..count]); }
        // What reads the copy must not become a read of the source.
        std.atomic.fence(.seq_cst);
    }

    fn tryAppendTo(to: *RacyByteBuf)! {
        to.tryReserveExact(_.length)?;
        if (!_.isEmpty()) {
            // SAFETY: both have room for `length` bytes, which this initializes.
            unsafe { @memcpy(to.ptr[to.len_val..to.len_val + _.length], _.start[0.._.length]); }
            to.len_val += _.length;
        }
        std.atomic.fence(.seq_cst);
    }

    fn tryToBuf(): RacyByteBuf! {
        let copy = RacyByteBuf.init();
        _.tryAppendTo(*copy)?;
        return move copy;
    }
}
