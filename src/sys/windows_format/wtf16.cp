// Source: bun-v1.5.0 src/sys/windows_format/wtf16.rs | Eco: standalone

//! Conversion between WTF-8 and WTF-16 (UTF-16 that may contain unpaired surrogates).

pub const UNICODE_REPLACEMENT: u32 = 0xFFFD;

pub enum EncodeError: u8 { Malformed, TooLong }
pub struct EncodeResult { len: usize = 0, err: EncodeError? = null }
pub struct CodePointAt { code_point: u32, sequence_len: usize }

let empty_bytes: [0]u8 = undefined;

/// Owned WTF-8 byte buffer with deterministic `~init()` RAII release.
pub struct OwnedBytes {
    ptr: ([*]u8)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): OwnedBytes { return OwnedBytes{}; }
    fn len(): usize { return _.len_val; }
    fn slice(): []const u8 {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        return "";
    }
    fn sliceMut(*_): []u8 {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        return empty_bytes[0..0];
    }
    fn allocExact(*_, n: usize) {
        if (n == 0) return;
        const buf = unsafe { std.heap.c_allocator.alloc(u8, n) catch @panic("OOM") };
        _.ptr = buf.ptr;
        _.len_val = n;
        _.cap_val = n;
    }
    ~init() {
        if (p := _.ptr) { if (_.cap_val > 0) unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); } }
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
    }
}

pub fn wtf8CodepointAt(text: []const u8, offset: usize): CodePointAt {
    if (offset >= text.len) return CodePointAt{ code_point: UNICODE_REPLACEMENT, sequence_len: 1 };
    const b0: u32 = text[offset];
    if (b0 < 0x80) return CodePointAt{ code_point: b0, sequence_len: 1 };
    if (b0 >= 0xC2 && b0 <= 0xDF && offset + 1 < text.len) {
        const b1: u32 = text[offset + 1];
        if ((b1 & 0xC0) == 0x80) return CodePointAt{ code_point: ((b0 & 0x1F) << 6) | (b1 & 0x3F), sequence_len: 2 };
    } else if (b0 >= 0xE0 && b0 <= 0xEF && offset + 2 < text.len) {
        const b1: u32 = text[offset + 1];
        const b2: u32 = text[offset + 2];
        if ((b1 & 0xC0) == 0x80 && (b2 & 0xC0) == 0x80 && !(b0 == 0xE0 && b1 < 0xA0)) {
            return CodePointAt{ code_point: ((b0 & 0x0F) << 12) | ((b1 & 0x3F) << 6) | (b2 & 0x3F), sequence_len: 3 };
        }
    } else if (b0 >= 0xF0 && b0 <= 0xF4 && offset + 3 < text.len) {
        const b1: u32 = text[offset + 1];
        const b2: u32 = text[offset + 2];
        const b3: u32 = text[offset + 3];
        if ((b1 & 0xC0) == 0x80 && (b2 & 0xC0) == 0x80 && (b3 & 0xC0) == 0x80 &&
            !(b0 == 0xF0 && b1 < 0x90) && !(b0 == 0xF4 && b1 > 0x8F))
        {
            return CodePointAt{ code_point: ((b0 & 0x07) << 18) | ((b1 & 0x3F) << 12) | ((b2 & 0x3F) << 6) | (b3 & 0x3F), sequence_len: 4 };
        }
    }
    return CodePointAt{ code_point: UNICODE_REPLACEMENT, sequence_len: 1 };
}

pub fn encodeSurrogatePair(cp: u32): [2]u16 {
    const adjusted = cp - 0x10000;
    return [@as(u16, @intCast(0xD800 + (adjusted >> 10))), @as(u16, @intCast(0xDC00 + (adjusted & 0x3FF)))];
}

pub fn encodeWtf8Rune(out: *[4]u8, cp: u32): usize {
    if (cp < 0x80) { out[0] = @intCast(cp); return 1; }
    if (cp < 0x800) {
        out[0] = @intCast(0xC0 | (cp >> 6));
        out[1] = @intCast(0x80 | (cp & 0x3F));
        return 2;
    }
    if (cp < 0x10000) {
        out[0] = @intCast(0xE0 | (cp >> 12));
        out[1] = @intCast(0x80 | ((cp >> 6) & 0x3F));
        out[2] = @intCast(0x80 | (cp & 0x3F));
        return 3;
    }
    out[0] = @intCast(0xF0 | (cp >> 18));
    out[1] = @intCast(0x80 | ((cp >> 12) & 0x3F));
    out[2] = @intCast(0x80 | ((cp >> 6) & 0x3F));
    out[3] = @intCast(0x80 | (cp & 0x3F));
    return 4;
}

pub fn encode(text: []const u8, buf: []u16): EncodeResult {
    let offset: usize = 0;
    let len: usize = 0;
    while (offset < text.len) {
        const byte = text[offset];
        const cp_at = if (byte >= 1 && byte < 0x80) CodePointAt{ code_point: byte, sequence_len: 1 } else wtf8CodepointAt(text, offset);
        offset += cp_at.sequence_len;
        if (cp_at.sequence_len == 1 && (cp_at.code_point == 0 || cp_at.code_point == UNICODE_REPLACEMENT)) {
            return EncodeResult{ err: .Malformed };
        }
        let unit: u16 = 0;
        if (cp_at.code_point <= 0xFFFF) {
            unit = @intCast(cp_at.code_point);
        } else {
            const pair = encodeSurrogatePair(cp_at.code_point);
            if (len >= buf.len) return EncodeResult{ err: .TooLong };
            buf[len] = pair[0];
            len += 1;
            unit = pair[1];
        }
        if (len >= buf.len) return EncodeResult{ err: .TooLong };
        buf[len] = unit;
        len += 1;
    }
    if (len >= buf.len) return EncodeResult{ err: .TooLong };
    buf[len] = 0;
    return EncodeResult{ len: len, err: null };
}

fn nextWtf16Codepoint(units: []const u16, idx: *usize): u32 {
    const i = idx.*;
    const u = units[i];
    if (u >= 0xD800 && u <= 0xDBFF && i + 1 < units.len) {
        const next = units[i + 1];
        if (next >= 0xDC00 && next <= 0xDFFF) {
            idx.* = i + 2;
            return 0x10000 + ((@as(u32, u - 0xD800) << 10) | @as(u32, next - 0xDC00));
        }
    }
    idx.* = i + 1;
    return u;
}

/// Returns the length written, or `null` if `buf` is too small.
pub fn decode(units: []const u16, buf: []u8): usize? {
    let len: usize = 0;
    let i: usize = 0;
    while (i < units.len) {
        let bytes: [4]u8 = [0, 0, 0, 0];
        const seq_len = encodeWtf8Rune(&bytes, nextWtf16Codepoint(units, &i));
        if (len + seq_len > buf.len) return null;
        @memcpy(buf[len..len + seq_len], bytes[0..seq_len]);
        len += seq_len;
    }
    return len;
}

pub fn decodedLen(units: []const u16): usize {
    let total: usize = 0;
    let i: usize = 0;
    while (i < units.len) {
        let bytes: [4]u8 = [0, 0, 0, 0];
        total += encodeWtf8Rune(&bytes, nextWtf16Codepoint(units, &i));
    }
    return total;
}

/// Decodes `units` up to the first NUL (or end of slice) into an owned WTF-8 buffer.
pub fn decodeUntilNul(units: []const u16): OwnedBytes {
    let end: usize = 0;
    while (end < units.len && units[end] != 0) : (end += 1) {}
    const prefix = units[0..end];
    let out = OwnedBytes.init();
    out.allocExact(decodedLen(prefix));
    * = decode(prefix, out.sliceMut());
    return move out;
}
