// Source: bun-v1.5.0 src/sql/mysql/protocol/ColumnDefinition41.rs | Eco: standalone
import std from "std";
import types from "../MySQLTypes.zig";
import ColumnIdentifierMod from "../../shared/ColumnIdentifier.zig";
import DataMod from "../../shared/Data.zig";
import EncodeIntMod from "./EncodeInt.zig";
import NewReaderMod from "./NewReader.zig";

const ColumnIdentifier = ColumnIdentifierMod.ColumnIdentifier;
const Data = DataMod.Data;
const decodeLengthInt = EncodeIntMod.decodeLengthInt;
const NewReader = NewReaderMod.NewReader;
const decoderWrap = NewReaderMod.decoderWrap;
const EXTENDED_METADATA_FORMAT: u8 = 1;

fn extendedMetadataIsJson(bytes_in: []const u8): anyerror!bool {
    let bytes = bytes_in;
    let is_json = false;
    while (bytes.len > 0) {
        const kind = bytes[0];
        const rest = bytes[1..];
        const decoded = decodeLengthInt(rest) ?? return error.InvalidEncodedInteger;
        if (decoded.value > std.math.maxInt(usize)) return error.InvalidEncodedLength;
        const len: usize = @intCast(decoded.value);
        if (len > rest.len - decoded.bytes_read) return error.InvalidEncodedLength;
        const value_end = decoded.bytes_read + len;
        if (kind == EXTENDED_METADATA_FORMAT && std.mem.eql(u8, rest[decoded.bytes_read..value_end], "json")) is_json = true;
        bytes = rest[value_end..];
    }
    return is_json;
}

export enum Changed {
    Nothing,
    Description,
    Name,
}

export @packed struct ColumnFlags {
    NOT_NULL: bool = false, PRI_KEY: bool = false, UNIQUE_KEY: bool = false, MULTIPLE_KEY: bool = false,
    BLOB: bool = false, UNSIGNED: bool = false, ZEROFILL: bool = false, BINARY: bool = false,
    ENUM: bool = false, AUTO_INCREMENT: bool = false, TIMESTAMP: bool = false, SET: bool = false,
    NO_DEFAULT_VALUE: bool = false, ON_UPDATE_NOW: bool = false, _padding: u2 = 0,
    pub fn toInt(): u16 { return @bitCast(_); }
    pub static fn fromInt(flags: u16): ColumnFlags { return @bitCast(flags); }
}

@root struct ColumnDefinition41 {
    catalog: Data = Data.Empty, schema: Data = Data.Empty, table: Data = Data.Empty, org_table: Data = Data.Empty,
    name: Data = Data.Empty, org_name: Data = Data.Empty, fixed_length_fields_length: u64 = 0,
    character_set: u16 = 0, column_length: u32 = 0, column_type: types.FieldType = .MYSQL_TYPE_NULL,
    flags: ColumnFlags = ColumnFlags{}, decimals: u8 = 0, name_or_index: ColumnIdentifier = ColumnIdentifier{ name: .empty },

    pub fn deinit(*_)  {
        _.catalog.deinit(); _.schema.deinit(); _.table.deinit(); _.org_table.deinit();
        _.name.deinit(); _.org_name.deinit(); _.name_or_index.deinit();
    }

    pub fn resetName(*_) {
        _.name.deinit();
        _.name = Data.Empty;
    }

    pub fn decodeInternal(*_, comptime Context: type, reader: NewReader(Context)): anyerror!void {
        return _.decodeInternalWithOptions(Context, reader, false);
    }

    pub fn decodeInternalWithOptions(*_, comptime Context: type, reader: NewReader(Context), extended_type_info: bool): anyerror!void {
        _.catalog = reader.encodeLenString()?;
        _.schema = reader.encodeLenString()?;
        _.table = reader.encodeLenString()?;
        _.org_table = reader.encodeLenString()?;
        _.name = reader.encodeLenString()?;
        _.org_name = reader.encodeLenString()?;
        let json_format = false;
        if (extended_type_info) {
            let extended_data = reader.encodeLenString()?;
            defer extended_data.deinit();
            json_format = extendedMetadataIsJson(extended_data.slice())?;
        }
        _.fixed_length_fields_length = reader.encodedLenInt()?;
        _.character_set = reader.int(u16)?;
        _.column_length = reader.int(u32)?;
        let column_type: types.FieldType = @enumFromInt(reader.int(u8)?);
        if (json_format) {
            switch (column_type) {
                .MYSQL_TYPE_BLOB, .MYSQL_TYPE_TINY_BLOB, .MYSQL_TYPE_MEDIUM_BLOB, .MYSQL_TYPE_LONG_BLOB, .MYSQL_TYPE_STRING, .MYSQL_TYPE_VAR_STRING, .MYSQL_TYPE_VARCHAR => column_type = .MYSQL_TYPE_JSON,
                else => {},
            }
        }
        _.column_type = column_type;
        _.flags = ColumnFlags.fromInt(reader.int(u16)?);
        _.decimals = reader.int(u8)?;
        const unchanged = switch (_.name_or_index) { .name => |existing| std.mem.eql(u8, existing.slice(), _.name.slice()), else => false };
        if (!unchanged) {
            _.name_or_index.deinit();
            _.name_or_index = ColumnIdentifier.init(_.name)?;
        }
        reader.skip(2);
    }

    pub const decode = decoderWrap(ColumnDefinition41, decodeInternal).decode;

    pub fn decodeWithExtended(*_, context: anytype, extended_type_info: bool): anyerror!void {
        const Context = @TypeOf(context);
        if (@hasDecl(Context, "is_wrapped")) { _.decodeInternalWithOptions(Context, context, extended_type_info)?; } else { _.decodeInternalWithOptions(Context, { wrapped: context }, extended_type_info)?; }
    }
}
