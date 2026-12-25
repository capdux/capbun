// Source: bun-v1.5.0 src/http1/chunked.rs | Eco: standalone

import byte_sets from "./byte_sets.cp";
import http1_err from "./error.cp";

const CONTENT = byte_sets.CONTENT;
const QUOTED_TEXT = byte_sets.QUOTED_TEXT;
const TOKEN = byte_sets.TOKEN;
const Http1Error = http1_err.Http1Error;

const MAX_SIZE_DIGITS: usize = 16;
const MAX_SIZE_LINE_LEN: usize = 16 * 1024;
const MAX_TRAILERS_LEN: u64 = 64 * 1024;
const AFTER_ALL_DATA: []const u8 = "\r\n0\r\n\r\n";

/// What the next byte belongs to, in the order of the message.
enum State: u8 {
    Size = 0,
    Extension = 1,
    QuotedExtension = 2,
    EscapedExtension = 3,
    SizeLf = 4,
    Data = 5,
    DataCr = 6,
    DataLf = 7,
    TrailerStart = 8,
    TrailerName = 9,
    TrailerValue = 10,
    TrailerLf = 11,
    LastLf = 12,
    Done = 13,
}

err Stop {
    Invalid,
    Short,
}

/// Caller-owned zero-allocation output buffer for decoded chunked body bytes.
pub struct ChunkBuffer {
    buf: []u8,
    len_val: usize = 0,

    static fn fromSlice(buf: []u8): ChunkBuffer {
        return ChunkBuffer{ buf: buf, len_val: 0 };
    }

    fn len(): usize { return _.len_val; }
    fn capacity(): usize { return _.buf.len; }
    fn slice(): []const u8 { return _.buf[0.._.len_val]; }

    fn truncate(*_, new_len: usize) {
        if (new_len < _.len_val) _.len_val = new_len;
    }

    fn extendFromSlice(*_, data: []const u8): bool {
        if (_.buf.len - _.len_val < data.len) return false;
        @memcpy(_.buf[_.len_val.._.len_val + data.len], data);
        _.len_val += data.len;
        return true;
    }
}

/// Decodes a chunked body (RFC 9112 §7.1) read by read, dropping extensions and trailers.
pub struct ChunkedDecoder {
    state: State = .Size,
    /// Of the chunk size line so far.
    line_len: usize = 0,
    /// Of the chunk's data, or of `MAX_TRAILERS_LEN` after the last chunk.
    remaining: u64 = 0,

    static fn init(): ChunkedDecoder {
        return ChunkedDecoder{ state: .Size, line_len: 0, remaining: 0 };
    }

    /// Appends the data in `input_in` to `body`. Once the message has ended, returns what is left.
    fn decode(*_, input_in: []const u8, body: *ChunkBuffer): (([]const u8)?) ! Http1Error {
        let input = input_in;
        const capacity = body.len() + input.len;
        while (!_.hasWholeBody()) {
            let next: []const u8 = "";
            if (_.isInExtension()) {
                next = _.skipExtension(input) catch |e| {
                    if (e == error.Short) return null;
                    return error.MalformedChunk;
                };
            } else {
                // A copy stays in registers.
                let copy = _.*;
                const step = copy.decodeChunks(input, body, capacity);
                _.* = copy;
                next = step catch |e| {
                    if (e == error.Short) return null;
                    return error.MalformedChunk;
                };
            }
            input = next;
        }
        // A shortcut: few messages have trailers.
        if (_.state == .TrailerStart && input.len >= 2 && input[0] == '\r' && input[1] == '\n') {
            _.state = .Done;
            return input[2..];
        }
        return _.skipTrailers(input);
    }

    /// Whether the last chunk has arrived.
    fn hasWholeBody(): bool {
        return @intFromEnum(_.state) >= @intFromEnum(State.TrailerStart);
    }

    fn isInExtension(): bool {
        const s = @intFromEnum(_.state);
        return @intFromEnum(State.Size) < s && s < @intFromEnum(State.SizeLf);
    }

    /// Up to an extension or the trailer section.
    @inline fn decodeChunks(*_, input_in: []const u8, body: *ChunkBuffer, capacity: usize): ([]const u8) ! Stop {
        let input = input_in;
        while (true) {
            if (_.state == .Size) {
                input = _.parseSize(input)?;
                if (_.isInExtension()) return input;
            }
            if (_.state == .SizeLf) {
                input = expect('\n', input)?;
                if (_.remaining == 0) {
                    _.remaining = MAX_TRAILERS_LEN;
                    _.state = .TrailerStart;
                    return input;
                }
                _.state = .Data;
            }
            if (_.state == .Data) {
                _.line_len = 0;
                const max_usize: u64 = @as(u64, std.math.maxInt(usize));
                const len: usize = if (_.remaining > max_usize) std.math.maxInt(usize) else @intCast(_.remaining);
                if (input.len < len) {
                    if (!appendChunk(body, input, capacity)) return error.Invalid;
                    _.remaining -= @as(u64, input.len);
                    return error.Short;
                }
                const data = input[0..len];
                const rest = input[len..];
                if (body.len() == 0 && std.mem.startsWith(u8, AFTER_ALL_DATA, rest)) {
                    // No more data in this read, so copy only the chunk payload.
                    if (!body.extendFromSlice(data)) return error.Invalid;
                } else if (input.len >= 16 && len <= 16 && body.capacity() - body.len() >= 16) {
                    // Fixed 16-byte block copy avoids variable-length call overhead.
                    const end = body.len() + len;
                    if (!appendChunk(body, input[0..16], capacity)) return error.Invalid;
                    body.truncate(end);
                } else {
                    if (!appendChunk(body, data, capacity)) return error.Invalid;
                }
                input = rest;
                _.remaining = 0;
                _.state = .DataCr;
            }
            if (_.state == .DataCr) {
                input = expect('\r', input)?;
                _.state = .DataLf;
            }
            input = expect('\n', input)?;
            _.state = .Size;
        }
    }

    @inline fn parseSize(*_, input_in: []const u8): ([]const u8) ! Stop {
        let input = input_in;
        while (true) {
            if (input.len == 0) return error.Short;
            const byte = input[0];
            input = input[1..];
            if (digit := hexDigit(byte)) {
                if (_.line_len == MAX_SIZE_DIGITS) return error.Invalid;
                _.line_len += 1;
                _.remaining = (_.remaining << 4) | @as(u64, digit);
            } else {
                if (_.line_len == 0) return error.Invalid;
                if (byte == '\r') {
                    _.state = .SizeLf;
                } else if (byte == ';') {
                    _.state = .Extension;
                } else {
                    return error.Invalid;
                }
                return input;
            }
        }
    }

    fn skipExtension(*_, input_in: []const u8): ([]const u8) ! Stop {
        let input = input_in;
        while (true) {
            const plain: usize = if (_.state == .EscapedExtension) 0 else QUOTED_TEXT.prefixLen(input);
            _.line_len += plain;
            if (_.line_len > MAX_SIZE_LINE_LEN) return error.Invalid;
            if (plain >= input.len) return error.Short;
            const byte = input[plain];
            input = input[plain + 1..];
            if (_.state == .Extension && byte == '\r') {
                _.state = .SizeLf;
                return input;
            }
            if (!CONTENT.contains(byte)) return error.Invalid;
            if ((_.state == .Extension && byte == '"') || _.state == .EscapedExtension) {
                _.state = .QuotedExtension;
            } else if (_.state == .QuotedExtension && byte == '\\') {
                _.state = .EscapedExtension;
            } else {
                _.state = .Extension;
            }
            _.line_len += 1;
        }
    }

    /// The body is whole by now, so a byte that cannot be part of the section ends the message.
    fn skipTrailers(*_, input_in: []const u8): ([]const u8)? {
        let input = input_in;
        while (_.state != .Done) {
            if (input.len == 0) return null;
            const byte = input[0];
            const rest = input[1..];
            if (_.state == .TrailerStart && byte == '\r') {
                _.state = .LastLf;
                input = rest;
            } else if (_.state == .TrailerName && byte == ':') {
                _.state = .TrailerValue;
                input = rest;
            } else if (_.state == .TrailerValue && byte == '\r') {
                _.state = .TrailerLf;
                input = rest;
            } else if (_.state == .TrailerLf && byte == '\n') {
                _.state = .TrailerStart;
                input = rest;
            } else if (_.state == .LastLf && byte == '\n') {
                _.state = .Done;
                input = rest;
            } else if (_.state == .TrailerLf || _.state == .LastLf) {
                _.state = .Done;
            } else {
                const raw_len: usize = if (_.state == .TrailerValue) CONTENT.prefixLen(input) else TOKEN.prefixLen(input);
                const next_state: State = if (_.state == .TrailerValue) _.state else .TrailerName;
                const take_u64: u64 = @min(_.remaining, @as(u64, raw_len));
                _.remaining -= take_u64;
                _.state = if (take_u64 == 0) .Done else next_state;
                const take: usize = @intCast(take_u64);
                input = if (take <= input.len) input[take..] else "";
            }
        }
        return input;
    }
}

fn appendChunk(body: *ChunkBuffer, data: []const u8, capacity: usize): bool {
    * = capacity;
    return body.extendFromSlice(data);
}

fn expect(expected: u8, input: []const u8): ([]const u8) ! Stop {
    if (input.len == 0) return error.Short;
    if (input[0] == expected) return input[1..];
    return error.Invalid;
}

@inline fn hexDigit(byte: u8): u8? {
    if (byte >= '0' && byte <= '9') return byte - '0';
    if (byte >= 'a' && byte <= 'f') return byte - 'a' + 10;
    if (byte >= 'A' && byte <= 'F') return byte - 'A' + 10;
    return null;
}
