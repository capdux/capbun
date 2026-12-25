// Source: bun-v1.5.0 src/sql/mysql/protocol/EncodeInt.rs | Eco: standalone
import bun from "bun";

const BoundedArrayU8_9 = bun.BoundedArray(u8, 9);

export struct DecodeLengthIntResult {
    value: u64,
    bytes_read: usize,
}

pub fn encodeLengthInt(value: u64): BoundedArrayU8_9 {
    let array = BoundedArrayU8_9{};
    let le: [8]u8 = undefined;
    std.mem.writeInt(u64, &le, value, .little);
    if (value < 0xfb) {
        array.len = 1;
        array.buffer[0] = le[0];
    } else if (value < 0xffff) {
        array.len = 3;
        array.buffer[0] = 0xfc;
        @memcpy(array.buffer[1..3], le[0..2]);
    } else if (value < 0xffffff) {
        array.len = 4;
        array.buffer[0] = 0xfd;
        @memcpy(array.buffer[1..4], le[0..3]);
    } else {
        array.len = 9;
        array.buffer[0] = 0xfe;
        @memcpy(array.buffer[1..9], &le);
    }
    return array;
}

pub fn decodeLengthInt(bytes: []const u8): DecodeLengthIntResult? {
    if (bytes.len == 0) return null;
    const first_byte = bytes[0];
    switch (first_byte) {
        0xfc => {
            if (bytes.len < 3) return null;
            return DecodeLengthIntResult{
                value: @as(u64, bytes[1]) | (@as(u64, bytes[2]) << 8),
                bytes_read: 3,
            };
        },
        0xfd => {
            if (bytes.len < 4) return null;
            return DecodeLengthIntResult{
                value: @as(u64, bytes[1]) | (@as(u64, bytes[2]) << 8) | (@as(u64, bytes[3]) << 16),
                bytes_read: 4,
            };
        },
        0xfe => {
            if (bytes.len < 9) return null;
            return DecodeLengthIntResult{
                value: std.mem.readInt(u64, bytes[1..9], .little),
                bytes_read: 9,
            };
        },
        else => return DecodeLengthIntResult{ value: @as(u64, first_byte), bytes_read: 1 },
    }
}
