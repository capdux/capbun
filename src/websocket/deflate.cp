// Source: bun-v1.5.0 src/websocket/deflate.rs | Eco: standalone
//! The payloads of compressed WebSocket messages (RFC 7692 §7.2).
import std from "std";
import bun from "bun";

/// What was negotiated (RFC 7692 §7.1).
pub struct Params {
    server_max_window_bits: u8 = 15,
    client_max_window_bits: u8 = 15,
    server_no_context_takeover: u8 = 0,
    client_no_context_takeover: u8 = 0,

    const MAX_WINDOW_BITS: u8 = 15;
    const MIN_WINDOW_BITS: u8 = 8;

    static fn init(): Params {
        return Params{};
    }
}

/// Also for a peer that negotiated 8 bits: match distances stay <= 512 - MIN_LOOKAHEAD = 250.
pub const MIN_RAW_DEFLATE_WINDOW_BITS: u8 = 9;

/// The end of an empty stored block, which every message ends with and which is not sent.
const TAIL: [4]u8 = [ 0x00, 0x00, 0xff, 0xff ];

pub err InflateError {
    Corrupt,
    TooLarge,
    OutOfMemory,
}

pub err DeflateError {
    InvalidState,
    OutOfMemory,
    ZlibFailed,
}

/// Owned byte buffer with RAII destructor isolating allocator calls inside `unsafe {}`.
pub struct ByteBuf {
    ptr: [*]u8! = undefined,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): ByteBuf { return ByteBuf{ ptr: undefined, len_val: 0, cap_val: 0 }; }
    fn len(): usize { return _.len_val; }
    fn clear(*_) { _.len_val = 0; }
    fn truncate(*_, new_len: usize) { if (new_len < _.len_val) _.len_val = new_len; }
    fn slice(): []const u8 {
        if (_.len_val == 0) { let empty: [0]u8 = undefined; return empty[0..0]; }
        return unsafe { _.ptr[0.._.len_val] };
    }
    fn tryReserve(*_, additional: usize): bool {
        const needed = _.len_val +| additional;
        if (needed <= _.cap_val) return true;
        let new_cap: usize = if (_.cap_val == 0) 64 else _.cap_val;
        while (new_cap < needed) { new_cap = @max(new_cap *| 2, needed); }
        unsafe {
            const buf = if (_.cap_val == 0)
                bun.default_allocator.alloc(u8, new_cap) catch return false
            else
                bun.default_allocator.realloc(_.ptr[0.._.cap_val], new_cap) catch return false;
            _.ptr = buf.ptr;
            _.cap_val = buf.len;
        }
        return true;
    }
    ~init() {
        if (_.cap_val > 0) {
            unsafe { bun.default_allocator.free(_.ptr[0.._.cap_val]); }
            _.len_val = 0;
            _.cap_val = 0;
        }
    }
}

/// Raw deflate stream backed by vendored C zlib (`deflateInit2` / `deflate` / `deflateEnd`).
pub struct RawDeflater {
    stream: bun.zlib.z_stream,
    initialized: bool,

    static fn init(window_bits: u8, memory_level: u8): RawDeflater? {
        let s = std.mem.zeroes(bun.zlib.z_stream);
        const rc = unsafe {
            bun.zlib.deflateInit2_(&s, bun.zlib.Z_DEFAULT_COMPRESSION, bun.zlib.Z_DEFLATED, -@as(c_int, window_bits), @as(c_int, memory_level), bun.zlib.Z_DEFAULT_STRATEGY, bun.zlib.ZLIB_VERSION, @sizeOf(bun.zlib.z_stream))
        };
        if (rc != bun.zlib.Z_OK) return null;
        return RawDeflater{ stream: s, initialized: true };
    }

    fn reset(*_) {
        if (_.initialized) {
            unsafe { * = bun.zlib.deflateReset(&_.stream); }
        }
    }

    ~init() {
        if (_.initialized) {
            unsafe { * = bun.zlib.deflateEnd(&_.stream); }
            _.initialized = false;
        }
    }
}

/// Raw inflate stream backed by vendored C zlib (`inflateInit2` / `inflate` / `inflateEnd`).
pub struct RawInflater {
    stream: bun.zlib.z_stream,
    initialized: bool,

    static fn init(window_bits: u8): RawInflater? {
        let s = std.mem.zeroes(bun.zlib.z_stream);
        const rc = unsafe {
            bun.zlib.inflateInit2_(&s, -@as(c_int, window_bits), bun.zlib.ZLIB_VERSION, @sizeOf(bun.zlib.z_stream))
        };
        if (rc != bun.zlib.Z_OK) return null;
        return RawInflater{ stream: s, initialized: true };
    }

    fn reset(*_) {
        if (_.initialized) {
            unsafe { * = bun.zlib.inflateReset(&_.stream); }
        }
    }

    ~init() {
        if (_.initialized) {
            unsafe { * = bun.zlib.inflateEnd(&_.stream); }
            _.initialized = false;
        }
    }
}

/// Appends compressed payload to `out` with RFC 7692 trailing 00 00 ff ff stripped.
pub fn deflateMessage(deflater: *RawDeflater, message: []const u8, out: *ByteBuf): DeflateError!void {
    const start = out.len();
    const bound: usize = if (message.len < 64) 128 else message.len + (message.len / 4) + 64;
    if (!out.tryReserve(bound)) {
        deflater.reset();
        return error.OutOfMemory;
    }
    unsafe {
        deflater.stream.next_in = @constCast(message.ptr);
        deflater.stream.avail_in = @intCast(message.len);
        deflater.stream.next_out = out.ptr[out.len_val..out.cap_val].ptr;
        deflater.stream.avail_out = @intCast(out.cap_val - out.len_val);
        const rc = bun.zlib.deflate(&deflater.stream, bun.zlib.Z_SYNC_FLUSH);
        if (rc != bun.zlib.Z_OK && rc != bun.zlib.Z_BUF_ERROR) {
            deflater.reset();
            return error.ZlibFailed;
        }
        out.len_val = out.cap_val - @as(usize, deflater.stream.avail_out);
    }
    const produced = out.slice()[start..];
    if (produced.len < TAIL.len || !std.mem.eql(u8, produced[produced.len - TAIL.len..], &TAIL)) {
        return error.InvalidState;
    }
    out.truncate(out.len() - TAIL.len);
}

/// Appends decompressed bytes to `out`, returning whether the stream reached `Z_STREAM_END`.
pub fn inflateMessage(inflater: *RawInflater, payload: []const u8, out: *ByteBuf, max_len: usize): InflateError!bool {
    const too_long = out.len() +| max_len +| 1;
    let inputs: [2][]const u8 = [ payload, TAIL[0..4] ];
    let idx: usize = 0;
    let stream_end = false;
    while (idx < 2) : (idx += 1) {
        const chunk = inputs[idx];
        unsafe {
            inflater.stream.next_in = @constCast(chunk.ptr);
            inflater.stream.avail_in = @intCast(chunk.len);
        }
        while (true) {
            if (out.len() >= too_long) return error.TooLarge;
            const room = @min(too_long - out.len(), @as(usize, 16 * 1024));
            if (!out.tryReserve(room)) return error.OutOfMemory;
            const rc = unsafe {
                inflater.stream.next_out = out.ptr[out.len_val..out.cap_val].ptr;
                inflater.stream.avail_out = @intCast(@min(out.cap_val - out.len_val, too_long - out.len_val));
                bun.zlib.inflate(&inflater.stream, bun.zlib.Z_SYNC_FLUSH)
            };
            out.len_val = out.len_val + (@min(out.cap_val - out.len_val, too_long - out.len_val) - @as(usize, inflater.stream.avail_out));
            if (out.len() >= too_long) return error.TooLarge;
            if (rc == bun.zlib.Z_STREAM_END) { stream_end = true; break; }
            if (rc == bun.zlib.Z_BUF_ERROR || (rc == bun.zlib.Z_OK && inflater.stream.avail_in == 0)) break;
            if (rc == bun.zlib.Z_MEM_ERROR) return error.OutOfMemory;
            if (rc != bun.zlib.Z_OK) return error.Corrupt;
        }
        if (stream_end) break;
    }
    return stream_end;
}

/// The compressor of a server.
pub struct Compressor {
    deflater: RawDeflater?,
    no_context_takeover: bool,

    static fn init(window_bits: u8, memory_level: u8, no_context_takeover: bool): Compressor {
        return Compressor{
            deflater: RawDeflater.init(window_bits, memory_level),
            no_context_takeover: no_context_takeover,
        };
    }

    static fn shared(): Compressor {
        return Compressor.init(Params.MAX_WINDOW_BITS, 8, true);
    }

    static fn dedicated(params: Params, is_smallest: bool): Compressor? {
        const wb = std.math.clamp(params.server_max_window_bits, MIN_RAW_DEFLATE_WINDOW_BITS, Params.MAX_WINDOW_BITS);
        const nct = params.server_no_context_takeover != 0;
        const mem_level: u8 = if (is_smallest) 1 else wb - 7;
        if (!nct || wb < Params.MAX_WINDOW_BITS) {
            return Compressor.init(wb, mem_level, nct);
        }
        return null;
    }

    /// Replaces `out`. Returns false if the message has to be sent uncompressed.
    fn compress(*_, message: []const u8, out: *ByteBuf): bool {
        if (*d := _.deflater) {
            out.clear();
            deflateMessage(d, message, out) catch {
                out.~init();
                return false;
            };
            if (_.no_context_takeover) d.reset();
            return true;
        }
        return false;
    }

    ~init() {
        if (*d := _.deflater) d.~init();
    }
}

/// The decompressor of a server.
pub struct Decompressor {
    inflater: RawInflater,
    no_context_takeover: bool,

    static fn shared(): Decompressor? {
        const inf = RawInflater.init(Params.MAX_WINDOW_BITS) ?? return null;
        return Decompressor{ inflater: move inf, no_context_takeover: true };
    }

    static fn dedicated(params: Params): Decompressor? {
        const wb = std.math.clamp(params.client_max_window_bits, Params.MIN_WINDOW_BITS, Params.MAX_WINDOW_BITS);
        if (params.client_no_context_takeover == 0) {
            const inf = RawInflater.init(wb) ?? return null;
            return Decompressor{ inflater: move inf, no_context_takeover: false };
        }
        return null;
    }

    /// Replaces `out`.
    fn decompress(*_, payload: []const u8, out: *ByteBuf, max_len: usize): InflateError!void {
        const USUAL_LEN: usize = 16 * 1024;
        out.clear();
        if (_.no_context_takeover) {
            if (!out.tryReserve(USUAL_LEN)) return error.OutOfMemory;
        }
        const ended = inflateMessage(&_.inflater, payload, out, max_len) catch e => {
            _.inflater.reset();
            return e;
        };
        if (_.no_context_takeover || ended) {
            _.inflater.reset();
        }
    }

    ~init() {
        _.inflater.~init();
    }
}
