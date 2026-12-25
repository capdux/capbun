// Source: bun-v1.5.0 src/sql/mysql/protocol/HandshakeResponse41.rs | Eco: standalone
import bun from "bun";
import Capabilities from "../Capabilities.zig";
import CharacterSetMod from "./CharacterSet.zig";
import DataMod from "../../shared/Data.zig";
import EncodeIntMod from "./EncodeInt.zig";
import NewWriterMod from "./NewWriter.zig";
import PacketWriterMod from "./PacketWriter.cp";

const CharacterSet = CharacterSetMod.CharacterSet;
const MariaDBCapabilities = Capabilities.MariaDBCapabilities;
const Data = DataMod.Data;
const encodeLengthInt = EncodeIntMod.encodeLengthInt;
const NewWriter = NewWriterMod.NewWriter;
const writeWrap = NewWriterMod.writeWrap;
const ByteBuf = PacketWriterMod.ByteBuf;
const PacketWriter = PacketWriterMod.PacketWriter;
const AttrMap = bun.StringHashMapUnmanaged(string);
const debug = bun.Output.scoped(.MySQLConnection, .hidden);

pub const UTF8MB4_GENERAL_CI: u8 = 45;

pub fn writeSslRequest(capability_flags: Capabilities, mariadb_capability_flags: MariaDBCapabilities, out: *ByteBuf)! {
    let packet = PacketWriter.start(out, 1)?;
    packet.int4(@bitCast(capability_flags.toInt()))?;
    packet.int4(0)?;
    packet.int1(UTF8MB4_GENERAL_CI)?;
    const padding: [19]u8 = [0; 19];
    packet.write(padding[0..])?;
    packet.int4(@bitCast(mariadb_capability_flags.toInt()))?;
    packet.end()?;
}

@root struct HandshakeResponse41 {
    capability_flags: Capabilities,
    mariadb_capability_flags: MariaDBCapabilities = MariaDBCapabilities{},
    max_packet_size: u32 = 0xFFFFFF,
    character_set: CharacterSet = CharacterSet.default,
    username: Data,
    auth_response: Data,
    database: Data,
    auth_plugin_name: Data,
    connect_attrs: AttrMap = AttrMap{},
    sequence_id: u8,

    pub fn deinit(*_) {
        _.username.deinit();
        _.auth_response.deinit();
        _.database.deinit();
        _.auth_plugin_name.deinit();

        let it = _.connect_attrs.iterator();
        while (entry := it.next()) {
            unsafe {
                bun.default_allocator.free(entry.key_ptr.*);
                bun.default_allocator.free(entry.value_ptr.*);
            }
        }
        _.connect_attrs.deinit(bun.default_allocator);
    }

    pub fn writeInternal(*_, comptime Context: type, writer: NewWriter(Context)): anyerror!void {
        let packet = writer.start(_.sequence_id)?;
        _.capability_flags.CLIENT_CONNECT_ATTRS = _.connect_attrs.count() > 0;

        const caps = _.capability_flags.toInt();
        writer.int4(caps)?;
        debug("Client capabilities: [{f}] 0x{x:0>8} sequence_id: {d}", .{ _.capability_flags, caps, _.sequence_id });

        writer.int4(_.max_packet_size)?;
        writer.int1(@intFromEnum(_.character_set))?;

        const padding: [19]u8 = [0; 19];
        writer.write(padding[0..])?;
        writer.int4(_.mariadb_capability_flags.toInt())?;
        writer.writeZ(_.username.slice())?;

        const auth_data = _.auth_response.slice();
        if (_.capability_flags.CLIENT_PLUGIN_AUTH_LENENC_CLIENT_DATA) {
            writer.writeLengthEncodedString(auth_data)?;
        } else if (_.capability_flags.CLIENT_SECURE_CONNECTION) {
            const auth_len: u8 = std.math.cast(u8, auth_data.len) ?? return error.Overflow;
            writer.int1(auth_len)?;
            writer.write(auth_data)?;
        } else {
            writer.writeZ(auth_data)?;
        }

        if (_.capability_flags.CLIENT_CONNECT_WITH_DB && _.database.slice().len > 0) {
            writer.writeZ(_.database.slice())?;
        }
        if (_.capability_flags.CLIENT_PLUGIN_AUTH) {
            writer.writeZ(_.auth_plugin_name.slice())?;
        }
        if (_.capability_flags.CLIENT_CONNECT_ATTRS) {
            let total_length: usize = 0;
            let it = _.connect_attrs.iterator();
            while (entry := it.next()) {
                total_length += encodeLengthInt(entry.key_ptr.len).len + entry.key_ptr.len;
                total_length += encodeLengthInt(entry.value_ptr.len).len + entry.value_ptr.len;
            }
            writer.writeLengthEncodedInt(total_length)?;
            it = _.connect_attrs.iterator();
            while (entry := it.next()) {
                unsafe {
                    writer.writeLengthEncodedString(entry.key_ptr.*)?;
                    writer.writeLengthEncodedString(entry.value_ptr.*)?;
                }
            }
        }
        if (_.capability_flags.CLIENT_ZSTD_COMPRESSION_ALGORITHM) {
            bun.assertf(false, "zstd compression algorithm is not supported", .{});
        }
        packet.end()?;
    }

    pub const write = writeWrap(HandshakeResponse41, writeInternal).write;
}
