// Source: bun-v1.5.0 src/runtime/webcore/websocket/WebSocketDeflate.rs | Eco: bun-only

//! Manages the DEFLATE compression and decompression streams for a WebSocket connection.

pub type DeflaterPtr = *!?;
pub type InflaterPtr = *!?;
pub type ByteVecPtr = *!?;

/// WebSocket endpoint role (client or server).
pub enum Role: u8 {
    Server = 0,
    Client = 1,
}

/// Negotiated permessage-deflate extension parameters (RFC 7692 §7.1).
@c pub struct Params {
    server_max_window_bits: u8 = 15,
    client_max_window_bits: u8 = 15,
    server_no_context_takeover: u8 = 0,
    client_no_context_takeover: u8 = 0,

    static fn defaultParams(): Params {
        return Params{
            server_max_window_bits: 15,
            client_max_window_bits: 15,
            server_no_context_takeover: 0,
            client_no_context_takeover: 0,
        };
    }
}

pub const MAX_WINDOW_BITS: u8 = 15;
pub const MIN_WINDOW_BITS: u8 = 8;

/// Also for a peer that negotiated 8 bits: match distances stay <= 512 - MIN_LOOKAHEAD = 250.
pub const MIN_RAW_DEFLATE_WINDOW_BITS: u8 = 9;

/// Output space reserved up front for one message.
pub const INFLATE_BUFFER_SIZE: usize = 128 * 1024;

/// Decompression errors returned by `PerMessageDeflate.decompress()`.
pub err InflateError {
    Corrupt,
    TooLarge,
    OutOfMemory,
}

/// Compression errors returned by `PerMessageDeflate.compress()`.
pub err DeflateError {
    Alloc,
    InvalidState,
    StreamError,
}

/// Parent module matches `websocket_deflate::Error::*` against `decompress()`'s error type.
pub type Error = InflateError;

/// FFI status codes returned by `Bun__WebSocketDeflate__inflateMessage`.
const INFLATE_OK_CONTINUE: i32 = 0;
const INFLATE_OK_ENDED: i32 = 1;
const INFLATE_ERR_CORRUPT: i32 = -1;
const INFLATE_ERR_TOO_LARGE: i32 = -2;
const INFLATE_ERR_OOM: i32 = -3;

/// FFI status codes returned by `Bun__WebSocketDeflate__deflateMessage`.
const DEFLATE_OK: i32 = 0;
const DEFLATE_ERR_ALLOC: i32 = -1;
const DEFLATE_ERR_INVALID_STATE: i32 = -2;

pub @c {
    fn Bun__handleOom();
    fn Bun__Zlib__Deflater__createRaw(window_bits: u8): DeflaterPtr;
    fn Bun__Zlib__Deflater__reset(deflater: DeflaterPtr);
    fn Bun__Zlib__Deflater__destroy(deflater: DeflaterPtr);
    fn Bun__Zlib__Inflater__createRaw(window_bits: u8): InflaterPtr;
    fn Bun__Zlib__Inflater__endWithFlush(inflater: InflaterPtr);
    fn Bun__Zlib__Inflater__resetAndWait(inflater: InflaterPtr);
    fn Bun__Zlib__Inflater__destroy(inflater: InflaterPtr);
    fn Bun__ByteVec__tryReserveExact(out: ByteVecPtr, additional: usize): bool;
    fn Bun__WebSocketDeflate__inflateMessage(
        inflater: InflaterPtr,
        in_ptr: [*]const u8!,
        in_len: usize,
        out: ByteVecPtr,
        max_len: usize,
    ): i32;
    fn Bun__WebSocketDeflate__deflateMessage(
        deflater: DeflaterPtr,
        in_ptr: [*]const u8!,
        in_len: usize,
        out: ByteVecPtr,
    ): i32;
}

fn clampU8(val: u8, min_val: u8, max_val: u8): u8 {
    if (val < min_val) return min_val;
    if (val > max_val) return max_val;
    return val;
}

/// Owning RAII wrapper for heap-allocated `Deflater`.
pub struct DeflaterHandle {
    ptr: DeflaterPtr = null,

    static fn createRaw(window_bits: u8): DeflaterHandle {
        const p = unsafe { Bun__Zlib__Deflater__createRaw(window_bits) };
        if (p == null) {
            unsafe { Bun__handleOom(); }
        }
        return DeflaterHandle{ ptr: p };
    }

    fn reset(*_) {
        if (_.ptr != null) {
            unsafe { Bun__Zlib__Deflater__reset(_.ptr); }
        }
    }

    ~init() {
        if (_.ptr != null) {
            const p = _.ptr;
            _.ptr = null;
            unsafe { Bun__Zlib__Deflater__destroy(p); }
        }
    }
}

/// Owning RAII wrapper for `Inflater`.
pub struct InflaterHandle {
    ptr: InflaterPtr = null,

    static fn createRaw(window_bits: u8): InflaterHandle {
        const p = unsafe { Bun__Zlib__Inflater__createRaw(window_bits) };
        if (p == null) {
            unsafe { Bun__handleOom(); }
        }
        return InflaterHandle{ ptr: p };
    }

    fn endWithFlush(*_) {
        if (_.ptr != null) {
            unsafe { Bun__Zlib__Inflater__endWithFlush(_.ptr); }
        }
    }

    fn resetAndWait(*_) {
        if (_.ptr != null) {
            unsafe { Bun__Zlib__Inflater__resetAndWait(_.ptr); }
        }
    }

    ~init() {
        if (_.ptr != null) {
            const p = _.ptr;
            _.ptr = null;
            unsafe { Bun__Zlib__Inflater__destroy(p); }
        }
    }
}

/// Per-connection DEFLATE streams. With context takeover (the default),
/// each message's back-references reach into the previous message's window.
pub struct PerMessageDeflate {
    deflater: DeflaterHandle,
    inflater: InflaterHandle,
    compress_no_context_takeover: bool = false,
    decompress_no_context_takeover: bool = false,

    /// RFC 7692 names each parameter after the side whose compressor it limits:
    /// `server_*` configures the server's compressor and the client's decompressor.
    static fn init(params: Params, role: Role): PerMessageDeflate {
        const server_bits = params.server_max_window_bits;
        const server_nct = params.server_no_context_takeover == 1;
        const client_bits = params.client_max_window_bits;
        const client_nct = params.client_no_context_takeover == 1;

        let ours_bits: u8 = server_bits;
        let ours_nct: bool = server_nct;
        let theirs_bits: u8 = client_bits;
        let theirs_nct: bool = client_nct;

        if (role == .Client) {
            ours_bits = client_bits;
            ours_nct = client_nct;
            theirs_bits = server_bits;
            theirs_nct = server_nct;
        }

        const compress_window_bits = clampU8(ours_bits, MIN_RAW_DEFLATE_WINDOW_BITS, MAX_WINDOW_BITS);
        const decompress_window_bits = clampU8(theirs_bits, MIN_WINDOW_BITS, MAX_WINDOW_BITS);

        let inflater = InflaterHandle.createRaw(decompress_window_bits);
        if (theirs_nct) {
            inflater.endWithFlush();
        }
        const deflater = DeflaterHandle.createRaw(compress_window_bits);

        return PerMessageDeflate{
            deflater: move deflater,
            inflater: move inflater,
            compress_no_context_takeover: ours_nct,
            decompress_no_context_takeover: theirs_nct,
        };
    }

    /// Inflate one message onto `out`, failing if it exceeds `max_len` bytes.
    fn decompress(*_, in_buf: []const u8, out: ByteVecPtr, max_len: usize): void!InflateError {
        const reserved = unsafe { Bun__ByteVec__tryReserveExact(out, INFLATE_BUFFER_SIZE) };
        if (!reserved) {
            return error.OutOfMemory;
        }

        const rc = unsafe {
            Bun__WebSocketDeflate__inflateMessage(
                _.inflater.ptr,
                in_buf.ptr,
                in_buf.len,
                out,
                max_len,
            )
        };

        if (rc == INFLATE_ERR_OOM) {
            return error.OutOfMemory;
        }
        if (rc == INFLATE_ERR_TOO_LARGE) {
            return error.TooLarge;
        }
        if (rc < 0) {
            return error.Corrupt;
        }

        const has_ended = rc == INFLATE_OK_ENDED;
        if (has_ended || _.decompress_no_context_takeover) {
            _.inflater.resetAndWait();
        }
    }

    /// Compress one message onto `out`.
    fn compress(*_, in_buf: []const u8, out: ByteVecPtr): void!DeflateError {
        const rc = unsafe {
            Bun__WebSocketDeflate__deflateMessage(
                _.deflater.ptr,
                in_buf.ptr,
                in_buf.len,
                out,
            )
        };

        if (rc == DEFLATE_ERR_ALLOC) {
            return error.Alloc;
        }
        if (rc == DEFLATE_ERR_INVALID_STATE) {
            return error.InvalidState;
        }
        if (rc != DEFLATE_OK) {
            return error.StreamError;
        }

        if (_.compress_no_context_takeover) {
            _.deflater.reset();
        }
    }

    ~init() {
        _.deflater.~init();
        _.inflater.~init();
    }
}

/// Parent module references this type as `WebSocketDeflate`.
pub type WebSocketDeflate = PerMessageDeflate;
