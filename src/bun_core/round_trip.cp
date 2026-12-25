// Source: bun-v1.5.0 src/bun_core/round_trip.rs
//! With `BUN_INTERNAL_CHECK_COMPRESSION=1`, debug and ASAN builds decompress all that they compress.

import std from "std";
import bun from "bun";

const IS_BUILT: bool = bun.Environment.isDebug || bun.Environment.enable_asan;
/// The rest of a stream goes unchecked.
const MAX_LEN: usize = 64 << 20;
const ROOM: usize = 16 * 1024;

pub err Failure { OutOfMemory, Damaged }

/// What the output so far is.
pub enum Written {
    /// Memory was refused.
    Nothing, Part,
    /// Enough for all of the input so far.
    Flushed, Whole,
}

/// Owned scratch output buffer with deterministic RAII cleanup.
pub struct DecodeOutBuf {
    ptr: [*]u8! = undefined,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): DecodeOutBuf { return DecodeOutBuf{ ptr: undefined, len_val: 0, cap_val: 0 }; }
    fn clear(*_) { _.len_val = 0; }
    fn isEmpty(): bool { return _.len_val == 0; }
    fn slice(): []const u8 {
        if (_.len_val == 0) { let empty: [0]u8 = undefined; return empty[0..0]; }
        return unsafe { _.ptr[0.._.len_val] };
    }

    fn tryReserveExact(*_, needed: usize)! {
        if (needed <= _.cap_val) return;
        unsafe {
            const buf = if (_.cap_val == 0) bun.default_allocator.alloc(u8, needed) catch return error.OutOfMemory
                else bun.default_allocator.realloc(_.ptr[0.._.cap_val], needed) catch return error.OutOfMemory;
            _.ptr = buf.ptr; _.cap_val = buf.len;
        }
    }
    fn appendSlice(*_, data: []const u8)! {
        if (data.len == 0) return;
        _.tryReserveExact(_.len_val + data.len)?;
        unsafe { @memcpy(_.ptr[_.len_val.._.len_val + data.len], data); }
        _.len_val += data.len;
    }
    ~init() {
        if (_.cap_val > 0) { unsafe { bun.default_allocator.free(_.ptr[0.._.cap_val]); } _.cap_val = 0; _.len_val = 0; }
    }
}

/// Type-erased decoder callback: advances `input`, appends up to `max` bytes into `out`,
/// and returns whether the stream has ended.
pub const DecodeFn = *const fn (ctx: *!, input: *([]const u8)!, out: *DecodeOutBuf, max: usize) Failure!bool;
pub const DropCtxFn = *const fn (ctx: *!) void;

struct Sum {
    len: usize = 0,
    crc: std.hash.Crc32 = std.hash.Crc32.init(),
    fn add(*_, bytes: []const u8) { _.len += bytes.len; _.crc.update(bytes); }
    fn eql(other: Sum): bool { return _.len == other.len && _.crc.final() == other.crc.final(); }
}

struct Stream {
    ctx: *!,
    decode_fn: DecodeFn,
    drop_ctx: DropCtxFn?,
    out: DecodeOutBuf,
    read: Sum,
    decoded: Sum,
    has_ended: bool,

    /// Whether to go on.
    fn check(*_, read_bytes: []const u8, written_bytes: []const u8, so_far: Written): bool {
        _.out.clear();
        if (so_far == .Nothing || _.read.len + read_bytes.len > MAX_LEN) return false;
        _.out.tryReserveExact(ROOM) catch return false;
        _.read.add(read_bytes);
        let written = written_bytes;
        while (!_.has_ended && !(written.len == 0 && _.out.isEmpty())) {
            const left = written.len;
            _.out.clear();
            _.has_ended = unsafe { _.decode_fn(_.ctx, &written, *_.out, ROOM) } catch |e| {
                if (e == error.OutOfMemory) return false;
                @panic("compressed to a damaged stream");
            };
            _.decoded.add(_.out.slice());
            if (left == written.len && _.out.isEmpty()) break;
        }
        std.debug.assert(written.len == 0);
        if (so_far != .Part) std.debug.assert(_.decoded.eql(_.read));
        std.debug.assert(_.has_ended || so_far != .Whole);
        return true;
    }

    ~init() { _.out.~init(); if (drop_fn := _.drop_ctx) { drop_fn(_.ctx); _.drop_ctx = null; } }
}

fn isCompressionCheckEnabled(): bool {
    if (!IS_BUILT) return false;
    if (val := bun.getenvZ("BUN_INTERNAL_CHECK_COMPRESSION")) return std.mem.eql(u8, val, "1");
    return false;
}

/// Input that changes while it is compressed fails the check.
pub struct RoundTrip {
    stream: (*Stream!)? = null,
    static fn disabled(): RoundTrip { return RoundTrip{ stream: null }; }

    /// `decode_fn` advances the input, appends no more than `max` bytes, and tells whether the stream has ended.
    static fn init(ctx: *!?, decode_fn: DecodeFn, drop_ctx: DropCtxFn?): RoundTrip {
        if (!isCompressionCheckEnabled()) {
            if (raw := ctx) { if (drop_fn := drop_ctx) drop_fn(raw); }
            return RoundTrip{ stream: null };
        }
        if (raw := ctx) {
            const allocated: (*Stream!)? = unsafe {
                const s = bun.default_allocator.create(Stream) catch null;
                if (s_ptr := s) s_ptr.* = Stream{ ctx: raw, decode_fn: decode_fn, drop_ctx: drop_ctx, out: DecodeOutBuf.init(), read: Sum{}, decoded: Sum{}, has_ended: false };
                s
            };
            if (allocated == null) { if (drop_fn := drop_ctx) drop_fn(raw); }
            return RoundTrip{ stream: allocated };
        }
        return RoundTrip{ stream: null };
    }

    /// After a call of the encoder.
    fn check(*_, read_bytes: []const u8, written_bytes: []const u8, so_far: Written) {
        if (!IS_BUILT) return;
        if (s := _.stream) { if (!unsafe { s.check(read_bytes, written_bytes, so_far) }) _.~init(); }
    }

    ~init() {
        if (s := _.stream) { unsafe { s.~init(); bun.default_allocator.destroy(s); } _.stream = null; }
    }
}
