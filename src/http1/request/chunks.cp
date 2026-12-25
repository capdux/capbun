// Source: bun-v1.5.0 src/http1/request/chunks.rs | Eco: standalone

import byte_sets from "../byte_sets.cp";
import req_err from "./error.cp";
import head from "./head.cp";

const ABOVE_SPACE = byte_sets.ABOVE_SPACE;
const RequestError = req_err.RequestError;
const splitRun = head.splitRun;
const strayCrInTrailers = head.strayCrInTrailers;

/// What the next byte belongs to.
pub union(enum) Body {
    none, content, chunk_size, chunk_extension, chunk_size_lf,
    chunk_data, trailers, after_trailers, tunnel, failed: RequestError,
}

/// Owned byte buffer with deterministic RAII cleanup (`~init()`).
pub struct ByteBuf {
    ptr: [*]u8! = undefined,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): ByteBuf { return ByteBuf{ ptr: undefined, len_val: 0, cap_val: 0 }; }
    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }
    fn slice(): []const u8 {
        if (_.len_val == 0) { let empty: [0]u8 = undefined; return empty[0..0]; }
        return unsafe { _.ptr[0.._.len_val] };
    }
    fn clear(*_) { _.len_val = 0; }
    fn push(*_, byte: u8) { const arr: [1]u8 = [ byte ]; _.extendFromSlice(arr[0..1]); }
    fn extendFromSlice(*_, data: []const u8) {
        if (data.len == 0) return;
        const needed = _.len_val + data.len;
        if (needed > _.cap_val) {
            let new_cap: usize = if (_.cap_val == 0) 64 else _.cap_val;
            while (new_cap < needed) { new_cap = @max(new_cap * 2, needed); }
            unsafe {
                const buf = if (_.cap_val == 0) std.heap.c_allocator.alloc(u8, new_cap) catch @panic("OOM") else std.heap.c_allocator.realloc(_.ptr[0.._.cap_val], new_cap) catch @panic("OOM");
                _.ptr = buf.ptr; _.cap_val = buf.len;
            }
        }
        unsafe { @memcpy(_.ptr[_.len_val..needed], data); }
        _.len_val = needed;
    }
    fn take(*_): ByteBuf {
        const out = ByteBuf{ ptr: _.ptr, len_val: _.len_val, cap_val: _.cap_val };
        _.ptr = undefined; _.len_val = 0; _.cap_val = 0;
        return move out;
    }
    ~init() {
        if (_.cap_val > 0) { unsafe { std.heap.c_allocator.free(_.ptr[0.._.cap_val]); } _.len_val = 0; _.cap_val = 0; }
    }
}

pub fn startChunk(body: *Body, remaining: *u64, has_size_digit: *bool) {
    body.* = .chunk_size; remaining.* = 0; has_size_digit.* = false;
}

/// Takes the next data from `input`. It is empty at the end of the body.
@inline pub fn nextChunk(
    body: *Body, remaining: *u64, has_size_digit: *bool, extension_len: *usize,
    trailers: *ByteBuf, input: *[]const u8, max_trailers_len: usize, has_lenient_values: bool,
): ([]const u8)? {
    if (body.* == .after_trailers) { body.* = .none; }
    while (input.*.len > 0) {
        const byte = input.*[0];
        const rest = input.*[1..];
        switch (body.*) {
            .chunk_size, .chunk_extension, .chunk_size_lf => {
                input.* = readSizeLine(body, remaining, has_size_digit, extension_len, input.*);
                if (body.* != .chunk_data || remaining.* != 2) continue;
                remaining.* = 0;
                if (input.*.len >= 2 && input.*[0] == '\r' && input.*[1] == '\n') { body.* = .after_trailers; input.* = input.*[2..]; return ""; }
                body.* = .trailers;
            },
            .chunk_data => {
                const data = readData(body, remaining, has_size_digit, input);
                if (data.len > 0) return data;
            },
            .trailers => {
                input.* = rest;
                trailers.push(byte);
                const tr = trailers.slice();
                if (tr.len > max_trailers_len) { body.* = Body{ failed: .trailers_too_large }; }
                else if (std.mem.eql(u8, tr, "\r\n") || (tr.len >= 4 && std.mem.eql(u8, tr[tr.len - 4..], "\r\n\r\n"))) { body.* = .after_trailers; return ""; }
                else if (byte == '\n' && !std.mem.endsWith(u8, tr, "\r\n")) { body.* = Body{ failed: .invalid_chunked_encoding }; }
                else if (byte != '\n' && tr.len >= 2 && tr[tr.len - 2] == '\r') { body.* = Body{ failed: strayCrInTrailers(tr[0..tr.len - 2], has_lenient_values) }; }
            },
            .none, .content, .tunnel, .after_trailers, .failed => break,
        }
    }
    return null;
}

fn readSizeLine(body: *Body, remaining: *u64, has_size_digit: *bool, extension_len: *usize, input_in: []const u8): []const u8 {
    let input = input_in;
    if (body.* == .chunk_size) {
        if (!has_size_digit.*) { extension_len.* = 0; }
        while (input.len > 0) {
            if (digit := hexDigit(input[0])) {
                if ((remaining.* >> 54) != 0) { body.* = Body{ failed: .invalid_chunked_encoding }; return input; }
                remaining.* = (remaining.* << 4) | @as(u64, digit);
                has_size_digit.* = true;
                input = input[1..];
            } else { break; }
        }
        if (input.len > 0 && input[0] == ';') { body.* = .chunk_extension; }
    }
    if (body.* == .chunk_extension) {
        const ext = splitRun(input, ABOVE_SPACE);
        extension_len.* += ext.head.len;
        input = ext.tail;
    }
    if (body.* != .chunk_size_lf) {
        if (input.len == 0) return input;
        if (input[0] == '\r') { body.* = .chunk_size_lf; input = input[1..]; } else { body.* = Body{ failed: .invalid_chunked_encoding }; }
    }
    if (input.len == 0) return input;
    if (body.* == .chunk_size_lf && input[0] == '\n' && has_size_digit.*) {
        body.* = .chunk_data; remaining.* += 2;
        return input[1..];
    }
    body.* = Body{ failed: .invalid_chunked_encoding };
    return input;
}

/// Data is not delivered if what `input` has of the line end after it is wrong.
fn readData(body: *Body, remaining: *u64, has_size_digit: *bool, input: *[]const u8): []const u8 {
    const split_pos = @min(input.*.len, std.math.cast(usize, remaining.*) ?? std.math.maxInt(usize));
    const chunk = input.*[0..split_pos];
    const rest = input.*[split_pos..];
    const data_len: usize = @min(chunk.len, std.math.cast(usize, remaining.* -| 2) ?? std.math.maxInt(usize));
    const data = chunk[0..data_len];
    const expected: []const u8 = if (remaining.* == 1) "\n" else "\r\n";
    if (!std.mem.startsWith(u8, expected, chunk[data_len..])) {
        body.* = Body{ failed: .chunk_terminator_expected };
        return "";
    }
    input.* = rest;
    remaining.* -= @as(u64, chunk.len);
    if (remaining.* == 0) { startChunk(body, remaining, has_size_digit); }
    return data;
}

@inline fn hexDigit(byte: u8): u8? {
    if (byte >= '0' && byte <= '9') return byte - '0';
    if (byte >= 'a' && byte <= 'f') return byte - 'a' + 10;
    if (byte >= 'A' && byte <= 'F') return byte - 'A' + 10;
    return null;
}
