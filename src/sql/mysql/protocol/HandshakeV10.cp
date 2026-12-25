// Source: bun-v1.5.0 src/sql/mysql/protocol/HandshakeV10.rs | Eco: standalone
import Capabilities from "../Capabilities.zig";
import CharacterSetMod from "./CharacterSet.zig";
import DataMod from "../../shared/Data.zig";
import StatusFlagsMod from "../StatusFlags.zig";
import NewReaderMod from "./NewReader.zig";
import PacketWriterMod from "./PacketWriter.cp";

const CharacterSet = CharacterSetMod.CharacterSet;
const MariaDBCapabilities = Capabilities.MariaDBCapabilities;
const Data = DataMod.Data;
const StatusFlags = StatusFlagsMod.StatusFlags;
const NewReader = NewReaderMod.NewReader;
const decoderWrap = NewReaderMod.decoderWrap;
const ByteBuf = PacketWriterMod.ByteBuf;
const empty_u8: [0]u8 = undefined;

struct DataGuard {
    data: Data,
    ~init() { _.data.deinit(); }
}

@root struct HandshakeV10 {
    protocol_version: u8 = 10,
    server_version: Data = .empty,
    connection_id: u32 = 0,
    auth_plugin_data_part_1: [8]u8 = undefined,
    auth_plugin_data_part_2: []const u8 = empty_u8[0..0],
    auth_plugin_data: [20]u8 = [0; 20],
    _auth_part_2_buf: ByteBuf = ByteBuf{},
    capability_flags: Capabilities = Capabilities{},
    mariadb_capability_flags: MariaDBCapabilities = MariaDBCapabilities{},
    character_set: CharacterSet = CharacterSet.default,
    status_flags: StatusFlags = StatusFlags{},
    auth_plugin_name: Data = .empty,

    pub fn deinit(*_) {
        _.server_version.deinit();
        _._auth_part_2_buf.~init();
        _.auth_plugin_data_part_2 = empty_u8[0..0];
        _.auth_plugin_name.deinit();
    }

    pub fn decodeInternal(*_, comptime Context: type, reader: NewReader(Context)): anyerror!void {
        _.protocol_version = reader.int(u8)?;
        if (_.protocol_version != 10) return error.UnsupportedProtocolVersion;

        _.server_version = reader.readZ()?;
        _.connection_id = reader.int(u32)?;

        let auth_data_guard = DataGuard{ data: reader.read(8)? };
        @memcpy(unsafe { &_.auth_plugin_data_part_1 }, auth_data_guard.data.slice());
        @memcpy(_.auth_plugin_data[0..8], auth_data_guard.data.slice());

        * = reader.int(u8)?;

        const capabilities_lower = reader.int(u16)?;
        _.character_set = @enumFromInt(reader.int(u8)?);
        _.status_flags = StatusFlags.fromInt(reader.int(u16)?);

        const capabilities_upper = reader.int(u16)?;
        _.capability_flags = Capabilities.fromInt(@as(u32, capabilities_upper) << 16 | capabilities_lower);

        let auth_plugin_data_len = reader.int(u8)?;
        if (auth_plugin_data_len < 21) auth_plugin_data_len = 21;

        reader.skip(6);
        const mariadb_flags = reader.int(u32)?;
        if (!_.capability_flags.CLIENT_LONG_PASSWORD) {
            _.mariadb_capability_flags = MariaDBCapabilities.fromInt(mariadb_flags);
        }

        const remaining_auth_len = @max(13, auth_plugin_data_len - 8);
        let auth_data_2_guard = DataGuard{ data: reader.read(remaining_auth_len)? };
        const part2 = auth_data_2_guard.data.slice();
        @memcpy(_.auth_plugin_data[8..20], part2[0..12]);
        _._auth_part_2_buf.~init();
        _._auth_part_2_buf = ByteBuf.fromSlice(part2)?;
        _.auth_plugin_data_part_2 = _._auth_part_2_buf.slice();

        if (_.capability_flags.CLIENT_PLUGIN_AUTH) {
            _.auth_plugin_name = reader.readZ()?;
        }
    }

    pub const decode = decoderWrap(HandshakeV10, decodeInternal).decode;
}
