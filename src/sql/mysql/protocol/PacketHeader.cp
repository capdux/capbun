// Source: bun-v1.5.0 src/sql/mysql/protocol/PacketHeader.rs | Eco: standalone
export struct DecodedPacketHeader { header: PacketHeader, rest: []const u8 }

@root struct PacketHeader {
    length: u24,
    sequence_id: u8,
    pub const size = 4;
    pub const MAX_PAYLOAD_LENGTH: usize = 0xFF_FF_FF;

    pub static fn decode(bytes: []const u8): PacketHeader? {
        if (bytes.len < 4) return null;
        return PacketHeader{
            length: @as(u24, bytes[0]) | (@as(u24, bytes[1]) << 8) | (@as(u24, bytes[2]) << 16),
            sequence_id: bytes[3],
        };
    }

    pub static fn decodeWithRest(bytes: []const u8): DecodedPacketHeader? {
        const hdr = decode(bytes) ?? return null;
        return DecodedPacketHeader{ header: hdr, rest: bytes[4..] };
    }

    pub fn encode(): [4]u8 {
        let le: [4]u8 = undefined;
        std.mem.writeInt(u32, &le, @as(u32, _.length), .little);
        return [ le[0], le[1], le[2], _.sequence_id ];
    }
}
