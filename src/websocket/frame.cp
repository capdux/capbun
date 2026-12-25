// Source: bun-v1.5.0 src/websocket/frame.rs | Eco: standalone
// This code is based on https://github.com/frmdstryr/zhp/blob/a4b5700c289c3619647206144e10fb414113a888/src/websocket.zig
// Thank you @frmdstryr.

// Logically a u4; values are 0x0..=0xF so u8 is layout-safe.
pub enum Opcode: u8 {
    Continue = 0x0,
    Text = 0x1,
    Binary = 0x2,
    Res3 = 0x3,
    Res4 = 0x4,
    Res5 = 0x5,
    Res6 = 0x6,
    Res7 = 0x7,
    Close = 0x8,
    Ping = 0x9,
    Pong = 0xA,
    ResB = 0xB,
    ResC = 0xC,
    ResD = 0xD,
    ResE = 0xE,
    ResF = 0xF,

    fn isControl(): bool {
        return (@intFromEnum(_) & 0x8) != 0;
    }

    fn toU8(): u8 {
        return @intFromEnum(_);
    }

    @inline
    static fn fromRaw(n: u8): Opcode? {
        if (n <= 0xF) {
            return Opcode.ofFirstByte(n);
        }
        return null;
    }

    /// The opcode in the first byte of a frame.
    @inline
    static fn ofFirstByte(byte: u8): Opcode {
        return switch (byte & 0xF) {
            0x0 => .Continue,
            0x1 => .Text,
            0x2 => .Binary,
            0x3 => .Res3,
            0x4 => .Res4,
            0x5 => .Res5,
            0x6 => .Res6,
            0x7 => .Res7,
            0x8 => .Close,
            0x9 => .Ping,
            0xA => .Pong,
            0xB => .ResB,
            0xC => .ResC,
            0xD => .ResD,
            0xE => .ResE,
            else => .ResF,
        };
    }
}

/// RFC 6455 §5.5: a control frame's payload is at most 125 bytes.
pub const MAX_CONTROL_PAYLOAD: usize = 125;
/// With more bytes unsent a Ping gets no answer, or a peer could exhaust our memory (RFC 6455 §5.5.3).
pub const AUTO_PONG_BACKPRESSURE_LIMIT: usize = 16 * 1024 * 1024;

/// Status codes allowed in a Close frame (RFC 6455 §7.4).
pub fn isValidCloseCode(code: u16): bool {
    return (code >= 1000 && code <= 1003)
        || (code >= 1007 && code <= 1014)
        || (code >= 3000 && code <= 4999);
}

// A packed u16 bitfield: transparent u16 + manual shift accessors.
// Field order is LSB-first:
//   bits 0..=6   len: u7
//   bit  7       mask: bool
//   bits 8..=11  opcode: Opcode (u4)
//   bits 12..=13 rsv: u2       (default 0)   — rsv2 and rsv3
//   bit  14      compressed: bool (default false) — rsv1
//   bit  15      final: bool   (default true)
pub struct WebsocketHeader {
    bits: u16,

    static const LEN_SHIFT: u4 = 0;
    static const LEN_MASK: u16 = 0b0111_1111;
    static const MASK_SHIFT: u4 = 7;
    static const OPCODE_SHIFT: u4 = 8;
    static const OPCODE_MASK: u16 = 0b1111;
    static const RSV_SHIFT: u4 = 12;
    static const RSV_MASK: u16 = 0b11;
    static const COMPRESSED_SHIFT: u4 = 14;
    static const FINAL_SHIFT: u4 = 15;
    static const MASK_LENGTH: usize = 4;
    static const HEADER_LENGTH: usize = 2;

    /// Construct with the standard defaults
    /// (`rsv = 0`, `compressed = false`, `final = true`).
    static fn init(payload_len: u8, is_masked: bool, op: Opcode): WebsocketHeader {
        let bits: u16 = 0;
        bits |= (u16(payload_len) & WebsocketHeader.LEN_MASK) << WebsocketHeader.LEN_SHIFT;
        bits |= u16(@intFromBool(is_masked)) << WebsocketHeader.MASK_SHIFT;
        bits |= (u16(op.toU8()) & WebsocketHeader.OPCODE_MASK) << WebsocketHeader.OPCODE_SHIFT;
        // rsv = 0
        // compressed = false
        bits |= @as(u16, 1) << WebsocketHeader.FINAL_SHIFT; // final = true
        return WebsocketHeader{ bits: bits };
    }

    @inline
    fn len(): u8 {
        return u8((_.bits >> WebsocketHeader.LEN_SHIFT) & WebsocketHeader.LEN_MASK);
    }

    @inline
    fn mask(): bool {
        return ((_.bits >> WebsocketHeader.MASK_SHIFT) & 1) != 0;
    }

    @inline
    fn opcode(): Opcode {
        return Opcode.ofFirstByte(u8((_.bits >> WebsocketHeader.OPCODE_SHIFT) & 0xFF));
    }

    @inline
    fn rsv(): u8 {
        return u8((_.bits >> WebsocketHeader.RSV_SHIFT) & WebsocketHeader.RSV_MASK);
    }

    @inline
    fn compressed(): bool {
        return ((_.bits >> WebsocketHeader.COMPRESSED_SHIFT) & 1) != 0;
    }

    @inline
    fn setCompressed(*_, v: bool) {
        const bit: u16 = @as(u16, 1) << WebsocketHeader.COMPRESSED_SHIFT;
        _.bits = (_.bits & ~bit) | (u16(@intFromBool(v)) << WebsocketHeader.COMPRESSED_SHIFT);
    }

    @inline
    fn isFinal(): bool {
        return ((_.bits >> WebsocketHeader.FINAL_SHIFT) & 1) != 0;
    }

    @inline
    fn setFinal(*_, v: bool) {
        const bit: u16 = @as(u16, 1) << WebsocketHeader.FINAL_SHIFT;
        _.bits = (_.bits & ~bit) | (u16(@intFromBool(v)) << WebsocketHeader.FINAL_SHIFT);
    }

    fn toBytes(): [2]u8 {
        let out: [2]u8 = undefined;
        std.mem.writeInt(u16, &out, _.bits, .big);
        return out;
    }

    static fn packLength(length: usize): u8 {
        if (length <= 125) {
            return u8(length);
        }
        if (length <= 0xFFFF) {
            return 126;
        }
        return 127;
    }

    static fn lengthByteCount(byte_length: usize): usize {
        if (byte_length <= 125) {
            return 0;
        }
        if (byte_length <= 0xFFFF) {
            return @sizeOf(u16);
        }
        return @sizeOf(u64);
    }

    /// `masked` adds the 4-byte masking key that client frames carry.
    static fn frameSize(byte_length: usize, masked: bool): usize {
        const mask_bytes: usize = if (masked) WebsocketHeader.MASK_LENGTH else 0;
        return WebsocketHeader.HEADER_LENGTH
            + WebsocketHeader.lengthByteCount(byte_length)
            + mask_bytes
            + byte_length;
    }

    static fn fromSlice(bytes: [2]u8): WebsocketHeader {
        return WebsocketHeader{ bits: std.mem.readInt(u16, &bytes, .big) };
    }
}

/// The FIN and RSV1 bits of a frame that a server sends.
pub enum Flags: u8 {
    None = 0,
    Final = 0x80,
    FinalCompressed = 0xc0,

    fn toU8(): u8 {
        return @intFromEnum(_);
    }
}

/// Result of writing an unmasked server frame header into an output buffer.
pub struct UnmaskedHeadResult {
    head: []const u8,
    rest: []u8,
}

/// Writes what precedes `len` bytes that a server sends. Returns it, and the rest of `out`.
@inline
pub fn writeUnmaskedHead(
    out: []u8,
    opcode: Opcode,
    len: usize,
    flags: Flags,
): UnmaskedHeadResult {
    const a: u8 = flags.toU8() | opcode.toU8();
    const b: u8 = WebsocketHeader.packLength(len);
    let len_bytes: [8]u8 = undefined;
    std.mem.writeInt(u64, &len_bytes, u64(len), .big);
    const extra = WebsocketHeader.lengthByteCount(len);
    if (extra == 0) {
        out[0] = a;
        out[1] = b;
        return UnmaskedHeadResult{ head: out[0..2], rest: out[2..] };
    }
    if (extra == 2) {
        out[0] = a;
        out[1] = b;
        out[2] = len_bytes[6];
        out[3] = len_bytes[7];
        return UnmaskedHeadResult{ head: out[0..4], rest: out[4..] };
    }
    out[0] = a;
    out[1] = b;
    @memcpy(out[2..10], len_bytes[0..8]);
    return UnmaskedHeadResult{ head: out[0..10], rest: out[10..] };
}
