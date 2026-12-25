// Source: bun-v1.5.0 src/crash_handler/packed_text.rs | Eco: standalone
// The text of a panic as a crash report's link holds it: a zlib stream (RFC 1950) of one
// block with deflate's fixed codes (RFC 1951, 3.2.6). Written in a process that has
// crashed, so nothing here allocates or can panic.

/// The room that the text has in the link, in base64.
pub const MAX_ENCODED_LEN: usize = 2048;
pub const MAX_PACKED_LEN: usize = MAX_ENCODED_LEN / 4 * 3;

/// The method with its window of 32 KB, and the level "best".
const ZLIB_HEADER: [2]u8 = [0x78, 0xda];
const CHECKSUM_LEN: usize = 4;

pub struct Code {
    bits: u32;
    len: u32;
}

/// The last block, with fixed codes.
const BLOCK_HEADER: Code = Code{ bits: 0b011, len: 3 };
const END_OF_BLOCK: Code = Code{ bits: 0, len: 7 };
const MAX_TEXT_BITS: u32 = u32((MAX_PACKED_LEN - 2 - CHECKSUM_LEN) * 8) - BLOCK_HEADER.len - END_OF_BLOCK.len;

/// A code goes into the stream from its highest bit on.
pub fn codeOf(byte: u8): Code {
    let raw_code: u32 = 0;
    let len: u32 = 0;
    if (byte < 144) {
        raw_code = 0x30 + u32(byte);
        len = 8;
    } else {
        raw_code = 0x190 + u32(byte - 144);
        len = 9;
    }
    const shift: u5 = @intCast(32 - len);
    return Code{
        bits: @bitReverse(raw_code) >> shift,
        len: len,
    };
}

/// As much of `text` as fits, without a part of a UTF-8 character at its end.
fn beginningThatFits(text: []const u8): []const u8 {
    let room: u32 = MAX_TEXT_BITS;
    let count: usize = 0;
    while (count < text.len) : (count += 1) {
        const needed = codeOf(text[count]).len;
        if (room < needed) break;
        room -= needed;
    }

    const min_end: usize = if (count >= 3) count - 3 else 0;
    let end: usize = count;
    while (true) {
        const in_char = end < text.len && (text[end] & 0xc0) == 0x80;
        if (!in_char) {
            return text[0..end];
        }
        if (end == min_end) break;
        end -= 1;
    }
    return text[0..count];
}

/// `text` has at most `MAX_PACKED_LEN` bytes, so neither sum overflows.
pub fn adler32(text: []const u8): u32 {
    let low: u32 = 1;
    let high: u32 = 0;
    let i: usize = 0;
    while (i < text.len) : (i += 1) {
        low +%= u32(text[i]);
        high +%= low;
    }
    return ((high % 65521) << 16) | (low % 65521);
}

pub struct PackedText {
    bytes: [MAX_PACKED_LEN]u8;
    len: usize;
    /// Fewer than eight pending bits.
    pending: Code;

    /// Packs the beginning of `text` that fits within `MAX_PACKED_LEN`.
    static fn init(text: []const u8): PackedText {
        let packed = PackedText{
            bytes: [0; MAX_PACKED_LEN],
            len: 0,
            pending: Code{ bits: 0, len: 0 },
        };
        const slice = beginningThatFits(text);
        packed.push(ZLIB_HEADER[0..2]);
        packed.pushCode(BLOCK_HEADER);
        let i: usize = 0;
        while (i < slice.len) : (i += 1) {
            packed.pushCode(codeOf(slice[i]));
        }
        packed.pushCode(END_OF_BLOCK);
        if (packed.pending.len > 0) {
            const tail: [1]u8 = [u8(packed.pending.bits & 0xff)];
            packed.push(tail[0..1]);
        }
        let checksum: [4]u8 = [0; 4];
        std.mem.writeInt(u32, checksum[0..4], adler32(slice), .big);
        packed.push(checksum[0..4]);
        return packed;
    }

    fn asBytes(): []const u8 {
        const clamped = if (_.len <= MAX_PACKED_LEN) _.len else MAX_PACKED_LEN;
        return _.bytes[0..clamped];
    }

    fn encodedLen(): usize {
        return (_.len * 4 + 2) / 3;
    }

    fn push(*_, src: []const u8) {
        let i: usize = 0;
        while (i < src.len && _.len < MAX_PACKED_LEN) : (i += 1) {
            _.bytes[_.len] = src[i];
            _.len += 1;
        }
    }

    fn pushCode(*_, code: Code) {
        const shift: u5 = @intCast(_.pending.len);
        let bits: u32 = _.pending.bits | (code.bits << shift);
        let bit_len: u32 = _.pending.len + code.len;
        while (bit_len >= 8) {
            const out_byte: [1]u8 = [u8(bits & 0xff)];
            _.push(out_byte[0..1]);
            bits >>= 8;
            bit_len -= 8;
        }
        _.pending = Code{ bits: bits, len: bit_len };
    }
}

/// Stack-allocated decoded output for verifying packed crash-link streams without allocation.
pub struct UnpackedText {
    bytes: [MAX_PACKED_LEN]u8;
    len: usize;

    fn asBytes(): []const u8 {
        const clamped = if (_.len <= MAX_PACKED_LEN) _.len else MAX_PACKED_LEN;
        return _.bytes[0..clamped];
    }
}

struct BitReader {
    data: []const u8;
    byte_idx: usize;
    bit_idx: u3;

    fn readBit(*_): u32? {
        if (_.byte_idx >= _.data.len) return null;
        const b = _.data[_.byte_idx];
        const bit: u32 = u32((b >> _.bit_idx) & 1);
        if (_.bit_idx == 7) {
            _.bit_idx = 0;
            _.byte_idx += 1;
        } else {
            _.bit_idx += 1;
        }
        return bit;
    }

    fn readBits(*_, start: u32, count: usize): u32? {
        let acc = start;
        let i: usize = 0;
        while (i < count) : (i += 1) {
            const bit = _.readBit();
            if (v := bit) {
                acc = (acc << 1) | v;
            } else {
                return null;
            }
        }
        return acc;
    }

    fn remainingBits(): usize {
        if (_.byte_idx >= _.data.len) return 0;
        return (_.data.len - _.byte_idx) * 8 - usize(_.bit_idx);
    }
}

/// Reads a single fixed-code deflate block (RFC 1951, 3.2.6) and verifies its Adler-32.
/// Returns `null` on malformed header, repeat code, trailing non-zero bits, or bad checksum.
pub fn unpackFixed(packed_bytes: []const u8): UnpackedText? {
    if (packed_bytes.len < 2 + CHECKSUM_LEN) return null;
    if (packed_bytes[0] != ZLIB_HEADER[0] || packed_bytes[1] != ZLIB_HEADER[1]) return null;

    const block_end = packed_bytes.len - CHECKSUM_LEN;
    const block = packed_bytes[2..block_end];
    const expected_checksum = std.mem.readInt(u32, packed_bytes[block_end..packed_bytes.len][0..4], .big);

    let reader = BitReader{ data: block, byte_idx: 0, bit_idx: 0 };
    const b0 = reader.readBit() ?? return null;
    const b1 = reader.readBit() ?? return null;
    const b2 = reader.readBit() ?? return null;
    if (b0 != 1 || b1 != 1 || b2 != 0) return null;

    let out = UnpackedText{ bytes: [0; MAX_PACKED_LEN], len: 0 };
    while (true) {
        const code7 = reader.readBits(0, 7) ?? return null;
        if (code7 == 0) break;
        if (code7 <= 0b001_0111) return null;
        const code8 = reader.readBits(code7, 1) ?? return null;
        let decoded: u32 = 0;
        if (code8 >= 0x30 && code8 <= 0xbf) {
            decoded = code8 - 0x30;
        } else if (code8 >= 0xc8) {
            const code9 = reader.readBits(code8, 1) ?? return null;
            if (code9 < 0x190) return null;
            decoded = code9 - 0x190 + 144;
        } else {
            return null;
        }
        if (decoded > 255 || out.len >= MAX_PACKED_LEN) return null;
        out.bytes[out.len] = u8(decoded);
        out.len += 1;
    }

    if (reader.remainingBits() >= 8) return null;
    while (bit := reader.readBit()) {
        if (bit != 0) return null;
    }

    if (adler32(out.asBytes()) != expected_checksum) return null;
    return out;
}
