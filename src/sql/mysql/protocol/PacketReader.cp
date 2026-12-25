// Source: bun-v1.5.0 src/sql/mysql/protocol/PacketReader.rs | Eco: standalone
import builtin from "builtin";

pub err PacketReaderError {
    MalformedPacket,
    InvalidEncodedLength,
    InvalidEncodedInteger,
}

pub struct EncodedLenInt {
    value: u64,
    bytes_read: usize,
}

/// Decodes a MySQL length-encoded integer from the front of `data`.
pub fn decodeLengthInt(data: []const u8): EncodedLenInt? {
    if (data.len == 0) return null;
    const first = data[0];
    if (first < 0xfb) return EncodedLenInt{ value: @as(u64, first), bytes_read: 1 };
    if (first == 0xfc) {
        if (data.len < 3) return null;
        return EncodedLenInt{ value: @as(u64, std.mem.readInt(u16, data[1..3], .little)), bytes_read: 3 };
    }
    if (first == 0xfd) {
        if (data.len < 4) return null;
        const val = @as(u64, data[1]) | (@as(u64, data[2]) << 8) | (@as(u64, data[3]) << 16);
        return EncodedLenInt{ value: val, bytes_read: 4 };
    }
    if (first == 0xfe) {
        if (data.len < 9) return null;
        return EncodedLenInt{ value: std.mem.readInt(u64, data[1..9], .little), bytes_read: 9 };
    }
    return null;
}

/// Cursor-backed reader over a single MySQL packet payload.
pub struct PacketReader {
    buffer: []const u8,
    offset: usize = 0,

    static fn init(data: []const u8): PacketReader { return PacketReader{ buffer: data, offset: 0 }; }
    static fn initAt(data: []const u8, offset: usize): PacketReader { return PacketReader{ buffer: data, offset: offset }; }

    fn peek(): []const u8 {
        if (_.offset >= _.buffer.len) return "";
        return _.buffer[_.offset..];
    }

    fn read(*_, count: usize): ([]const u8)!PacketReaderError {
        if (count > _.buffer.len - _.offset) return error.MalformedPacket;
        const start = _.offset;
        _.offset += count;
        return _.buffer[start .. start + count];
    }

    fn skip(*_, count: isize) {
        if (count >= 0) {
            _.offset = @min(_.buffer.len, _.offset + @as(usize, @intCast(count)));
        } else {
            const back = @as(usize, @intCast(-count));
            _.offset = if (back >= _.offset) 0 else _.offset - back;
        }
    }

    fn readZ(*_): ([]const u8)!PacketReaderError {
        const rem = _.peek();
        if (idx := std.mem.indexOfScalar(u8, rem, 0)) {
            const start = _.offset;
            _.offset += idx + 1;
            return _.buffer[start .. start + idx];
        }
        return error.MalformedPacket;
    }

    fn byte(*_): u8!PacketReaderError {
        const data = _.read(1)?;
        return data[0];
    }

    fn int(*_, comptime I: type): I!PacketReaderError {
        const size = @sizeOf(I);
        const data = _.read(size)?;
        return std.mem.readInt(I, data[0..size], builtin.cpu.arch.endian());
    }

    /// MySQL's binary result-row protocol transmits `MYSQL_TYPE_INT24` as a fixed 4-byte field.
    fn intU24(*_): u32!PacketReaderError {
        const s = _.read(4)?;
        return @as(u32, s[0]) | (@as(u32, s[1]) << 8) | (@as(u32, s[2]) << 16);
    }

    /// Consume 4 bytes, decode the low 3 little-endian bytes and sign-extend to i32.
    fn intI24(*_): i32!PacketReaderError {
        const u = _.intU24()?;
        const signed: i32 = @bitCast(u);
        return (signed << 8) >> 8;
    }

    fn encodeLenString(*_): ([]const u8)!PacketReaderError {
        if (res := decodeLengthInt(_.peek())) {
            _.skip(@intCast(res.bytes_read));
            return _.read(@intCast(res.value));
        }
        return error.InvalidEncodedLength;
    }

    fn encodedLenInt(*_): u64!PacketReaderError {
        if (res := decodeLengthInt(_.peek())) {
            _.skip(@intCast(res.bytes_read));
            return res.value;
        }
        return error.InvalidEncodedInteger;
    }
}
