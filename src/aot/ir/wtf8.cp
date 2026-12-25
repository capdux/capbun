// Source: bun-v1.5.0 src/aot/ir/wtf8.rs | Eco: standalone

const SURROGATE_LEAD_BYTE: u8 = 0xED;
const SURROGATE_LENGTH: usize = 3;
const HIGH_SURROGATE_MIN: u32 = 0xD800;
const HIGH_SURROGATE_MAX: u32 = 0xDBFF;
const LOW_SURROGATE_MIN: u32 = 0xDC00;
const LOW_SURROGATE_MAX: u32 = 0xDFFF;

pub struct DecodedCodePoint { code_point: u32, length: usize }
pub struct SurrogatePairPos { start: usize, code_point: u32 }

fn isAllAscii(bytes: []const u8): bool {
    for (b of bytes) { if ((b & 0x80) != 0) return false; }
    return true;
}

pub fn isCanonicalWtf8(bytes: []const u8): bool {
    if (isAllAscii(bytes)) return true;
    let rest: []const u8 = bytes;
    let is_after_high_surrogate = false;
    while (rest.len > 0) {
        const decoded = decodeWtf8CodePoint(rest) ?? return false;
        if (is_after_high_surrogate && decoded.code_point >= LOW_SURROGATE_MIN && decoded.code_point <= LOW_SURROGATE_MAX) return false;
        is_after_high_surrogate = decoded.code_point >= HIGH_SURROGATE_MIN && decoded.code_point <= HIGH_SURROGATE_MAX;
        rest = rest[decoded.length..];
    }
    return true;
}

pub fn decodeWtf8CodePoint(bytes: []const u8): DecodedCodePoint? {
    if (bytes.len == 0) return null;
    const b0 = bytes[0];
    if (b0 < 0x80) return DecodedCodePoint{ code_point: @as(u32, b0), length: 1 };
    if (b0 >= 0xC2 && b0 <= 0xDF && bytes.len >= 2 && (bytes[1] & 0xC0) == 0x80) {
        return DecodedCodePoint{ code_point: ((@as(u32, b0 & 0x1F)) << 6) | @as(u32, bytes[1] & 0x3F), length: 2 };
    }
    if (b0 >= 0xE0 && b0 <= 0xEF && bytes.len >= 3 && (bytes[1] & 0xC0) == 0x80 && (bytes[2] & 0xC0) == 0x80) {
        const cp = ((@as(u32, b0 & 0x0F)) << 12) | ((@as(u32, bytes[1] & 0x3F)) << 6) | @as(u32, bytes[2] & 0x3F);
        if (cp >= 0x800) return DecodedCodePoint{ code_point: cp, length: 3 };
    }
    if (b0 >= 0xF0 && b0 <= 0xF4 && bytes.len >= 4 && (bytes[1] & 0xC0) == 0x80 && (bytes[2] & 0xC0) == 0x80 && (bytes[3] & 0xC0) == 0x80) {
        const cp = ((@as(u32, b0 & 0x07)) << 18) | ((@as(u32, bytes[1] & 0x3F)) << 12) | ((@as(u32, bytes[2] & 0x3F)) << 6) | @as(u32, bytes[3] & 0x3F);
        if (cp >= 0x10000 && cp <= 0x10FFFF) return DecodedCodePoint{ code_point: cp, length: 4 };
    }
    return null;
}

fn decodeSurrogatePair(bytes: []const u8): u32? {
    const first = decodeWtf8CodePoint(bytes) ?? return null;
    if (first.code_point < HIGH_SURROGATE_MIN || first.code_point > HIGH_SURROGATE_MAX) return null;
    const second = decodeWtf8CodePoint(bytes[first.length..]) ?? return null;
    if (second.code_point < LOW_SURROGATE_MIN || second.code_point > LOW_SURROGATE_MAX) return null;
    return 0x10000 + ((first.code_point - HIGH_SURROGATE_MIN) << 10) + (second.code_point - LOW_SURROGATE_MIN);
}

fn findSurrogatePair(bytes: []const u8, start_from: usize): SurrogatePairPos? {
    let pos = start_from;
    while (pos < bytes.len) {
        const found = std.mem.indexOfScalarPos(u8, bytes, pos, SURROGATE_LEAD_BYTE) ?? return null;
        if (cp := decodeSurrogatePair(bytes[found..])) return SurrogatePairPos{ start: found, code_point: cp };
        pos = found + 1;
    }
    return null;
}

pub fn joinSurrogatePairs(allocator: std.mem.Allocator, bytes: []const u8): (std.array_list.Managed(u8)?)! {
    let pair = findSurrogatePair(bytes, 0) ?? return null;
    let joined = std.array_list.Managed(u8).init(allocator);
    errdefer joined.deinit();
    let copied: usize = 0;
    while (true) {
        joined.appendSlice(bytes[copied..pair.start])?;
        let encoded: [4]u8 = [0, 0, 0, 0];
        const length = std.unicode.utf8Encode(@intCast(pair.code_point), &encoded) catch 0;
        joined.appendSlice(encoded[0..length])?;
        copied = pair.start + 2 * SURROGATE_LENGTH;
        if (next_pair := findSurrogatePair(bytes, copied)) { pair = next_pair; } else break;
    }
    joined.appendSlice(bytes[copied..])?;
    return move joined;
}
