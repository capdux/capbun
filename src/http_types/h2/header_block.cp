// Source: bun-v1.5.0 src/http_types/h2/header_block.rs
//! Header blocks (RFC 9113 §4.3): reassembly from HEADERS or PUSH_PROMISE and CONTINUATION frames, and outbound staging.

import std from "std";
import bun from "bun";
import frame from "./frame.cp";
import settings from "./settings.cp";

const FrameHeader = frame.FrameHeader;
const FrameType = frame.FrameType;
const FrameBuffer = frame.FrameBuffer;
const DEFAULT_MAX_FRAME_SIZE = settings.DEFAULT_MAX_FRAME_SIZE;

pub err HeaderBlockError {
    TooManyContinuations,
    TooLarge,
}

pub err AllocError {
    OutOfMemory,
}

/// At most one block is open per connection. A small buffer keeps its capacity between blocks.
pub struct HeaderBlockAssembler {
    block: FrameBuffer,
    /// The stream whose CONTINUATION has to come next, or 0.
    open_on: u32 = 0,
    continuations: u32 = 0,

    static fn init(): HeaderBlockAssembler {
        return HeaderBlockAssembler{
            block: FrameBuffer.init(),
            open_on: 0,
            continuations: 0,
        };
    }

    /// Returns false for a frame that can't come next. Call it for every frame, before any other check of it.
    fn admits(header: FrameHeader): bool {
        const is_continuation = header.frame_type == FrameType.Continuation.toU8();
        if (_.open_on == 0) {
            return !is_continuation;
        }
        return is_continuation && header.stream_id == _.open_on;
    }

    /// Returns true between a frame without END_HEADERS and the CONTINUATION that has it.
    fn isOpen(): bool { return _.open_on != 0; }

    /// Starts a block with the fragment of a HEADERS or PUSH_PROMISE on `stream_id`. Returns true if it's complete.
    fn begin(*_, stream_id: u32, fragment: []const u8, end_headers: bool): bool {
        std.debug.assert(_.open_on == 0);
        _.block.clear();
        _.block.extendFromSlice(fragment);
        _.continuations = 0;
        _.open_on = if (end_headers) 0 else stream_id;
        return end_headers;
    }

    /// Appends the fragment of a CONTINUATION that `admits` let through. Returns true if the block is complete.
    fn push(
        *_,
        fragment: []const u8,
        end_headers: bool,
        max_continuations: u32,
        max_len: usize,
    ): bool!HeaderBlockError {
        _.continuations += 1;
        if (_.continuations > max_continuations) {
            return error.TooManyContinuations;
        }
        const total = std.math.add(usize, _.block.len(), fragment.len) catch std.math.maxInt(usize);
        if (total > max_len) {
            return error.TooLarge;
        }
        _.block.extendFromSlice(fragment);
        if (end_headers) {
            _.open_on = 0;
        }
        return end_headers;
    }

    fn capacity(): usize { return _.block.capacity(); }

    /// Takes ownership of the complete block (`core::mem::take` semantics). Hand the buffer back with `recycle`.
    fn take(*_): FrameBuffer {
        std.debug.assert(_.open_on == 0);
        let out = move _.block;
        _.block = FrameBuffer.init();
        return move out;
    }

    /// Drops a buffer that outgrew one frame of the default size, so a large block doesn't keep its size for the life of the connection.
    fn recycle(*_, move block: FrameBuffer) {
        if (block.capacity() <= usize(DEFAULT_MAX_FRAME_SIZE)) {
            let kept = move block;
            kept.clear();
            _.block.~init();
            _.block = move kept;
        } else {
            drop(block);
        }
    }

    ~init() { _.block.~init(); }
}

/// Owned dynamic `u32` buffer with deterministic RAII cleanup (`~init()`),
/// isolating raw allocator calls inside `unsafe {}` for `HeaderFields`.
pub struct U32Buf {
    ptr: [*]u32! = undefined,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): U32Buf { return U32Buf{ ptr: undefined, len_val: 0, cap_val: 0 }; }
    fn len(): usize { return _.len_val; }
    fn capacity(): usize { return _.cap_val; }
    fn isEmpty(): bool { return _.len_val == 0; }
    fn clear(*_) { _.len_val = 0; }

    fn slice(): []const u32 {
        if (_.len_val == 0) {
            let empty: [0]u32 = undefined;
            return empty[0..0];
        }
        return unsafe { _.ptr[0.._.len_val] };
    }

    /// Fallible capacity reservation; returns `false` on overflow or allocation failure.
    fn tryReserve(*_, additional: usize): bool {
        const needed = std.math.add(usize, _.len_val, additional) catch return false;
        if (needed <= _.cap_val) return true;
        let new_cap: usize = if (_.cap_val == 0) 8 else _.cap_val;
        while (new_cap < needed) {
            const doubled = std.math.mul(usize, new_cap, 2) catch needed;
            new_cap = if (doubled < needed) needed else doubled;
            if (new_cap == needed) break;
        }
        unsafe {
            if (_.cap_val == 0) {
                const mem = bun.default_allocator.alloc(u32, new_cap) catch return false;
                _.ptr = mem.ptr;
                _.cap_val = mem.len;
            } else {
                const mem = bun.default_allocator.realloc(_.ptr[0.._.cap_val], new_cap) catch return false;
                _.ptr = mem.ptr;
                _.cap_val = mem.len;
            }
        }
        return true;
    }

    fn pushAssumeCapacity(*_, value: u32) {
        std.debug.assert(_.len_val < _.cap_val);
        unsafe { _.ptr[_.len_val] = value; }
        _.len_val += 1;
    }

    ~init() {
        if (_.cap_val > 0) {
            unsafe { bun.default_allocator.free(_.ptr[0.._.cap_val]); }
            _.cap_val = 0;
            _.len_val = 0;
        }
    }
}

/// One staged outbound header field: borrowed name, borrowed value, and `never_index` flag.
pub struct HeaderField {
    name: []const u8,
    value: []const u8,
    never_index: bool,
}

/// Zero-copy borrowed iterator over `HeaderFields`.
pub struct HeaderFieldsIter {
    bytes: []const u8,
    fields: []const u32,
    byte_pos: usize = 0,
    field_idx: usize = 0,

    fn next(*_): HeaderField? {
        if (_.field_idx + 2 > _.fields.len) return null;
        const raw_name_len = _.fields[_.field_idx];
        const value_len: usize = usize(_.fields[_.field_idx + 1]);
        _.field_idx += 2;
        const never_index = (raw_name_len & HeaderFields.NEVER_INDEX) != 0;
        const name_len: usize = usize(raw_name_len & ~HeaderFields.NEVER_INDEX);
        const name_end = _.byte_pos + name_len;
        const value_end = name_end + value_len;
        const name = _.bytes[_.byte_pos..name_end];
        const value = _.bytes[name_end..value_end];
        _.byte_pos = value_end;
        return HeaderField{ name: name, value: value, never_index: never_index };
    }
}

/// The fields of an outbound header block, staged until all of them are known.
pub struct HeaderFields {
    static const NEVER_INDEX: u32 = 1 << 31;

    /// Each name followed by its value, in field order.
    bytes: FrameBuffer,
    /// Two entries per field: the name length with `never_index` in bit 31, then the value length.
    fields: U32Buf,

    static fn init(): HeaderFields {
        return HeaderFields{
            bytes: FrameBuffer.init(),
            fields: U32Buf.init(),
        };
    }

    fn push(*_, name: []const u8, value: []const u8, never_index: bool)!AllocError {
        // Treat a length that overflows its entry like a failed allocation.
        if (name.len >= usize(HeaderFields.NEVER_INDEX) || value.len > usize(std.math.maxInt(u32))) {
            return error.OutOfMemory;
        }
        const name_len: u32 = u32(name.len);
        const value_len: u32 = u32(value.len);
        const total_bytes = std.math.add(usize, name.len, value.len) catch return error.OutOfMemory;
        if (!_.bytes.tryReserve(total_bytes)) {
            return error.OutOfMemory;
        }
        if (!_.fields.tryReserve(2)) {
            return error.OutOfMemory;
        }
        _.bytes.extendFromSlice(name);
        _.bytes.extendFromSlice(value);
        const encoded_name_len: u32 = if (never_index) (name_len | HeaderFields.NEVER_INDEX) else name_len;
        _.fields.pushAssumeCapacity(encoded_name_len);
        _.fields.pushAssumeCapacity(value_len);
    }

    fn clear(*_) {
        _.bytes.clear();
        _.fields.clear();
    }

    /// Name, value and `never_index`.
    fn iter(): HeaderFieldsIter {
        return HeaderFieldsIter{
            bytes: _.bytes.slice(),
            fields: _.fields.slice(),
            byte_pos: 0,
            field_idx: 0,
        };
    }

    /// Value of the first field named `name`.
    fn get(name: []const u8): ([]const u8)? {
        let it = _.iter();
        while (field := it.next()) {
            if (std.mem.eql(u8, field.name, name)) {
                return field.value;
            }
        }
        return null;
    }

    /// Number of fields.
    fn len(): usize { return _.fields.len() / 2; }
    fn isEmpty(): bool { return _.fields.isEmpty(); }
    /// Heap bytes retained after `clear()`.
    fn capacity(): usize { return _.bytes.capacity() + _.fields.capacity() * @sizeOf(u32); }
    /// https://github.com/nodejs/node/blob/v26.3.0/deps/nghttp2/lib/nghttp2_hd.c#L1578-L1603
    fn deflateBound(): usize { return 12 + 12 * _.len() + _.bytes.len(); }

    ~init() {
        _.bytes.~init();
        _.fields.~init();
    }
}
