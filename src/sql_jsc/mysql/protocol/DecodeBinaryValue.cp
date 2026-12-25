// Source: bun-v1.5.0 src/sql_jsc/mysql/protocol/DecodeBinaryValue.rs | Eco: bun-only
import std from "std";
import bun from "bun";
import types from "../../../sql/mysql/MySQLTypes.zig";
import NewReaderMod from "../../../sql/mysql/protocol/NewReader.zig";
import SQLDataCellMod from "../../shared/SQLDataCell.zig";
import MySQLValueMod from "../MySQLValue.zig";

const NewReader = NewReaderMod.NewReader;
const SQLDataCell = SQLDataCellMod.SQLDataCell;
const Value = MySQLValueMod.Value;
const DateTime = Value.DateTime;
const Time = Value.Time;
const jsc = bun.jsc;
const debug = bun.Output.scoped(.MySQLDecodeBinaryValue, .visible);

pub const binary_charset: u16 = 63;

pub struct DeinitGuard<T> {
    ptr: *T!,
    ~init() {
        unsafe { _.ptr.deinit(); }
    }
}

pub fn decodeBinaryValue(globalObject: *jsc.JSGlobalObject, field_type: types.FieldType, column_length: u32, raw: bool, bigint: bool, unsigned: bool, binary: bool, character_set: u16, comptime Context: type, reader: NewReader(Context)): anyerror!SQLDataCell {
    debug("decodeBinaryValue: {s}", .{@tagName(field_type)});
    return switch (field_type) {
        .MYSQL_TYPE_TINY => {
            if (raw) {
                let data = reader.read(1)?;
                const _data_guard = DeinitGuard<@TypeOf(data)>{ ptr: unsafe { &data } };
                return SQLDataCell.raw(&data);
            }
            const val = reader.byte()?;
            if (unsigned) return SQLDataCell.uint4(val);
            const ival: i8 = @bitCast(val);
            return SQLDataCell.int4(ival);
        },
        .MYSQL_TYPE_SHORT => {
            if (raw) {
                let data = reader.read(2)?;
                const _data_guard = DeinitGuard<@TypeOf(data)>{ ptr: unsafe { &data } };
                return SQLDataCell.raw(&data);
            }
            if (unsigned) return SQLDataCell.uint4(reader.int(u16)?);
            return SQLDataCell.int4(reader.int(i16)?);
        },
        .MYSQL_TYPE_YEAR => {
            if (raw) {
                let data = reader.read(2)?;
                const _data_guard = DeinitGuard<@TypeOf(data)>{ ptr: unsafe { &data } };
                return SQLDataCell.raw(&data);
            }
            return SQLDataCell.uint4(reader.int(u16)?);
        },
        .MYSQL_TYPE_INT24 => {
            if (raw) {
                let data = reader.read(4)?;
                const _data_guard = DeinitGuard<@TypeOf(data)>{ ptr: unsafe { &data } };
                return SQLDataCell.rawBytes(data.slice()[0..3]);
            }
            if (unsigned) return SQLDataCell.uint4(reader.int(u32)? & 0xFFFFFF);
            const raw_val = reader.int(i32)?;
            return SQLDataCell.int4(raw_val);
        },
        .MYSQL_TYPE_LONG => {
            if (raw) {
                let data = reader.read(4)?;
                const _data_guard = DeinitGuard<@TypeOf(data)>{ ptr: unsafe { &data } };
                return SQLDataCell.raw(&data);
            }
            if (unsigned) return SQLDataCell.uint4(reader.int(u32)?);
            return SQLDataCell.int4(reader.int(i32)?);
        },
        .MYSQL_TYPE_LONGLONG => {
            if (raw) {
                let data = reader.read(8)?;
                const _data_guard = DeinitGuard<@TypeOf(data)>{ ptr: unsafe { &data } };
                return SQLDataCell.raw(&data);
            }
            if (unsigned) {
                const val = reader.int(u64)?;
                if (val <= std.math.maxInt(u32)) return SQLDataCell.uint4(@intCast(val));
                if (bigint) return SQLDataCell.uint8(val);
                let buffer: [22]u8 = undefined;
                const slice = std.fmt.bufPrint(&buffer, "{d}", .{val}) catch unreachable;
                return SQLDataCell.string(slice);
            }
            const val = reader.int(i64)?;
            if (val >= std.math.minInt(i32) && val <= std.math.maxInt(i32)) return SQLDataCell.int4(@intCast(val));
            if (bigint) return SQLDataCell.int8(val);
            let buffer: [22]u8 = undefined;
            const slice = std.fmt.bufPrint(&buffer, "{d}", .{val}) catch unreachable;
            return SQLDataCell.string(slice);
        },
        .MYSQL_TYPE_FLOAT => {
            if (raw) {
                let data = reader.read(4)?;
                const _data_guard = DeinitGuard<@TypeOf(data)>{ ptr: unsafe { &data } };
                return SQLDataCell.raw(&data);
            }
            const fval: f32 = @bitCast(reader.int(u32)?);
            return SQLDataCell.float8(fval);
        },
        .MYSQL_TYPE_DOUBLE => {
            if (raw) {
                let data = reader.read(8)?;
                const _data_guard = DeinitGuard<@TypeOf(data)>{ ptr: unsafe { &data } };
                return SQLDataCell.raw(&data);
            }
            return SQLDataCell.float8(@bitCast(reader.int(u64)?));
        },
        .MYSQL_TYPE_TIME => {
            const length = reader.byte()?;
            if (length != 0 && length != 8 && length != 12) return error.InvalidBinaryValue;
            let data = reader.read(length)?;
            const _data_guard = DeinitGuard<@TypeOf(data)>{ ptr: unsafe { &data } };
            if (raw) return SQLDataCell.raw(&data);
            if (length == 0) return SQLDataCell.string("00:00:00");
            const time = Time.fromData(&data)?;
            const total_hours: u64 = @as(u64, time.hours) + @as(u64, time.days) * 24;
            let buffer: [32]u8 = undefined;
            const sign = if (time.negative) "-" else "";
            const slice = if (total_hours > 99)
                std.fmt.bufPrint(&buffer, "{s}{d:0>3}:{d:0>2}:{d:0>2}", .{ sign, total_hours, time.minutes, time.seconds }) catch return error.InvalidBinaryValue
            else
                std.fmt.bufPrint(&buffer, "{s}{d:0>2}:{d:0>2}:{d:0>2}", .{ sign, total_hours, time.minutes, time.seconds }) catch return error.InvalidBinaryValue;
            return SQLDataCell.string(slice);
        },
        .MYSQL_TYPE_DATE, .MYSQL_TYPE_TIMESTAMP, .MYSQL_TYPE_DATETIME => {
            const length = reader.byte()?;
            if (length != 0 && length != 4 && length != 7 && length != 11) return error.InvalidBinaryValue;
            let data = reader.read(length)?;
            const _data_guard = DeinitGuard<@TypeOf(data)>{ ptr: unsafe { &data } };
            if (raw) return SQLDataCell.raw(&data);
            if (length == 0) return SQLDataCell.date(std.math.nan(f64));
            const time = DateTime.fromData(&data)?;
            return SQLDataCell.date(time.toJSTimestamp(globalObject)?);
        },
        .MYSQL_TYPE_NEWDECIMAL => {
            let string_data = reader.encodeLenString()?;
            const _string_data_guard = DeinitGuard<@TypeOf(string_data)>{ ptr: unsafe { &string_data } };
            if (raw) return SQLDataCell.raw(&string_data);
            return SQLDataCell.string(string_data.slice());
        },
        .MYSQL_TYPE_ENUM,
        .MYSQL_TYPE_SET,
        .MYSQL_TYPE_GEOMETRY,
        .MYSQL_TYPE_STRING,
        .MYSQL_TYPE_VARCHAR,
        .MYSQL_TYPE_VAR_STRING,
        .MYSQL_TYPE_TINY_BLOB,
        .MYSQL_TYPE_MEDIUM_BLOB,
        .MYSQL_TYPE_LONG_BLOB,
        .MYSQL_TYPE_BLOB => {
            let string_data = reader.encodeLenString()?;
            const _string_data_guard = DeinitGuard<@TypeOf(string_data)>{ ptr: unsafe { &string_data } };
            if (raw || (binary && character_set == binary_charset)) {
                return SQLDataCell.raw(&string_data);
            }
            return SQLDataCell.string(string_data.slice());
        },
        .MYSQL_TYPE_JSON => {
            let string_data = reader.encodeLenString()?;
            const _string_data_guard = DeinitGuard<@TypeOf(string_data)>{ ptr: unsafe { &string_data } };
            if (raw) return SQLDataCell.raw(&string_data);
            return SQLDataCell.json(string_data.slice());
        },
        .MYSQL_TYPE_BIT => {
            let data = reader.encodeLenString()?;
            const _data_guard = DeinitGuard<@TypeOf(data)>{ ptr: unsafe { &data } };
            if (column_length == 1 && !raw) {
                const slice = data.slice();
                return SQLDataCell.boolCell(slice.len > 0 && slice[0] == 1);
            }
            return SQLDataCell.raw(&data);
        },
        else => {
            let data = reader.read(column_length)?;
            const _data_guard = DeinitGuard<@TypeOf(data)>{ ptr: unsafe { &data } };
            return SQLDataCell.raw(&data);
        },
    };
}
