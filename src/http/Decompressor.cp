// Source: bun-v1.5.0 src/http/Decompressor.rs | Eco: decouple
// Streaming HTTP response body decompressor (zlib / brotli / zstd)

import bun from "bun";
import { Encoding } from "../http_types/Encoding.cp";

pub fn hasZlibHeader(buffer: string): bool {
    if (buffer.len < 2) return false;
    const cmf = buffer[0];
    const flg = buffer[1];
    return (cmf & 0x0f) == 8 && (cmf >> 4) <= 7 && (((@as(u16, cmf) << 8) | flg) % 31) == 0;
}

/// What to do with a compressed stream that still waits for input at the end of the body.
export enum UnfinishedStream {
    reject,
    accept,
}

export enum Decompressor {
    zlib: *bun.zlib.ZlibReaderArrayList,
    brotli: *bun.brotli.BrotliReaderArrayList,
    zstd: *bun.zstd.ZstdReaderArrayList,
    none,

    fn release(*_) {
        switch (_.*) {
            .brotli(that) => { that.deinit(); _.* = .none; },
            .zlib(that) => { that.deinit(); _.* = .none; },
            .zstd(that) => { that.deinit(); _.* = .none; },
            .none => {},
        }
    }

    fn deinit(*_) { _.release(); }

    /// Inside a stream: another `decompressChunk` may produce output with no new input.
    fn isMidStream(): bool {
        return switch (_) {
            .zlib(r) => r.state != .End && r.state != .Error && !r.needs_reset,
            .brotli(r) => r.state != .End && r.state != .Error,
            .zstd(r) => r.state == .Inflating,
            .none => false,
        };
    }

    fn updateBuffers(*_, encoding: Encoding, buffer: string, body_out_str: *bun.MutableString, is_done: bool): !bool {
        if (!encoding.isCompressed()) return true;
        if (_.* == .none) {
            switch (encoding) {
                .gzip, .deflate => {
                    if (encoding == Encoding.deflate && buffer.len < 2 && !is_done) return false;
                    const windowBits: i32 = if (encoding == Encoding.gzip) (bun.zlib.MAX_WBITS | 16) else if (hasZlibHeader(buffer)) 0 else (0 - bun.zlib.MAX_WBITS);
                    let reader = bun.zlib.ZlibReaderArrayList.initWithOptionsAndListAllocator(buffer, *body_out_str.list, body_out_str.allocator, bun.http.default_allocator, .{ .windowBits = windowBits })?;
                    _.* = .{ .zlib = reader };
                    return true;
                },
                .brotli => {
                    let reader = bun.brotli.BrotliReaderArrayList.newWithOptions(buffer, *body_out_str.list, body_out_str.allocator, .{ .params = .{ .LARGE_WINDOW = false, .DISABLE_RING_BUFFER_REALLOCATION = false } })?;
                    _.* = .{ .brotli = reader };
                    return true;
                },
                .zstd => {
                    let reader = bun.zstd.ZstdReaderArrayList.initWithListAllocator(buffer, *body_out_str.list, body_out_str.allocator, bun.http.default_allocator)?;
                    _.* = .{ .zstd = reader };
                    return true;
                },
                else => @panic("Invalid encoding. This code should not be reachable"),
            }
        }
        switch (_.*) {
            .zlib(reader) => {
                if (reader.state == .End || reader.state == .Error) return true;
                reader.zlib.next_in = buffer.ptr;
                reader.zlib.avail_in = @intCast(@min(buffer.len, std.math.maxInt(u32)));
                const initial = body_out_str.list.items.len;
                body_out_str.list.expandToCapacity();
                if (body_out_str.list.capacity == initial) {
                    body_out_str.list.ensureUnusedCapacity(body_out_str.allocator, 4096)?;
                    body_out_str.list.expandToCapacity();
                }
                reader.list = body_out_str.list;
                reader.zlib.next_out = unsafe { @ptrCast(&body_out_str.list.items[initial]) };
                reader.zlib.avail_out = @intCast(@min(body_out_str.list.capacity - initial, std.math.maxInt(u32)));
                reader.zlib.total_out = @intCast(@min(initial, std.math.maxInt(bun.zlib.uLong)));
            },
            .brotli(reader) => {
                reader.input = buffer; reader.total_in = 0; reader.list = body_out_str.list;
                reader.total_out = @intCast(@min(body_out_str.list.items.len, std.math.maxInt(u32)));
            },
            .zstd(reader) => {
                reader.input = buffer; reader.total_in = 0; reader.list = body_out_str.list;
                reader.total_out = @intCast(@min(body_out_str.list.items.len, std.math.maxInt(u32)));
            },
            else => @panic("Invalid encoding. This code should not be reachable"),
        }
        return true;
    }

    fn readBounded(*_, is_done: bool, max_out: usize): !void {
        switch (_.*) {
            .zlib(zlib) => { if (zlib.state != .End && zlib.state != .Error) zlib.readBounded(is_done, max_out)?; },
            .brotli(brotli) => brotli.readBounded(is_done, max_out)?,
            .zstd(reader) => reader.readBounded(is_done, max_out)?,
            .none => {},
        }
    }

    /// Feed one body chunk through the decoder, returning input bytes consumed.
    fn decompressChunk(
        *_,
        encoding: Encoding,
        buffer: string,
        body_out_str: *bun.MutableString,
        max_output: usize,
        is_done: bool,
        unfinished: UnfinishedStream,
    ): !usize {
        if (!encoding.isCompressed()) return buffer.len;
        const effective_done = is_done && unfinished == UnfinishedStream.reject;
        const initialized = _.updateBuffers(encoding, buffer, body_out_str, effective_done)?;
        if (!initialized) return 0;
        _.readBounded(effective_done, max_output)?;
        const rem = _.unconsumedLen();
        _.clearInput();
        return buffer.len -| rem;
    }

    fn readAll(*_, is_done: bool): !void { _.readBounded(is_done, std.math.maxInt(usize))?; }

    fn hasPendingOutput(): bool {
        return switch (_) {
            .zlib(r) => r.state != .End && r.state != .Error && (r.has_pending_output || r.zlib.avail_in > 0),
            .brotli(r) => r.state != .End && r.state != .Error && (r.has_pending_output || r.total_in < r.input.len),
            .zstd(r) => r.state != .End && r.state != .Error && (r.has_pending_output || r.total_in < r.input.len),
            .none => false,
        };
    }

    fn unconsumedLen(): usize {
        return switch (_) {
            .zlib(r) => r.zlib.avail_in,
            .brotli(r) => r.input.len -| r.total_in,
            .zstd(r) => r.input.len -| r.total_in,
            .none => 0,
        };
    }

    fn clearInput(*_) {
        switch (_.*) {
            .zlib(r) => r.zlib.avail_in = 0,
            .brotli(r) => { r.input = ""; r.total_in = 0; },
            .zstd(r) => { r.input = ""; r.total_in = 0; },
            .none => {},
        }
    }
}
