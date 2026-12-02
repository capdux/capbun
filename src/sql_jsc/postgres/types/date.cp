import std from "std";
import bun from "bun";
import DataMod from "../../../sql/shared/Data.zig";
import int_types from "../../../sql/postgres/types/int_types.zig";
import datetime_text from "../../shared/datetime_text.zig";

const Data = DataMod.Data;
const short = int_types.short;
const jsc = bun.jsc;
const JSValue = jsc.JSValue;

struct DerefGuard<T> { ptr: *T!, ~init() { unsafe { _.ptr.deref(); } } }
struct DeinitGuard<T> { ptr: *T!, ~init() { unsafe { _.ptr.deinit(); } } }

pub const to = 1184;
pub const from: [3]short = [ @as(short, 1082), @as(short, 1114), @as(short, 1184) ];

const POSTGRES_EPOCH_DATE = 946684800000;

pub fn fromBinary(bytes: []const u8): f64 {
    const microseconds = std.mem.readInt(i64, bytes[0..8], .big);
    if (microseconds == std.math.maxInt(i64)) return std.math.inf(f64);
    if (microseconds == std.math.minInt(i64)) return 0.0 - std.math.inf(f64);
    return @floatFromInt(@divFloor(microseconds, std.time.us_per_ms) + POSTGRES_EPOCH_DATE);
}

pub fn timestamptzTextToMsUTC(globalObject: *jsc.JSGlobalObject, bytes: []const u8): f64? {
    const parsed = datetime_text.parsePostgresTimestamptz(bytes) ?? return null;
    const dt = parsed.dt;
    const wall_clock_as_utc = globalObject.gregorianDateTimeToMSUTC(
        dt.year,
        @as(i32, dt.month),
        @as(i32, dt.day),
        @as(i32, dt.hour),
        @as(i32, dt.minute),
        @as(i32, dt.second),
        @as(i32, @intCast(dt.microsecond / 1000)),
    ) catch return null;
    return wall_clock_as_utc - @as(f64, @floatFromInt(parsed.offset_seconds)) * 1000.0;
}

pub fn fromJS(globalObject: *jsc.JSGlobalObject, value: JSValue): bun.JSError!i64 {
    let double_value: f64 = 0;
    if (value.isDate()) {
        double_value = value.getUnixTimestamp();
    } else if (value.isNumber()) {
        double_value = value.asNumber();
    } else if (value.isString()) {
        let str = value.toBunString(globalObject) catch @panic("unreachable");
        const _str_guard = unsafe { DerefGuard<@TypeOf(str)>{ ptr: &str } };
        double_value = str.parseDate(globalObject)?;
    } else {
        return 0;
    }

    if (std.math.isNan(double_value) || std.math.isInf(double_value)) return globalObject.throwInvalidArguments("Invalid date", .{});
    const min_ms: f64 = -9223372036854775.0 + @as(f64, POSTGRES_EPOCH_DATE);
    const max_ms: f64 = 9223372036854775.0 + @as(f64, POSTGRES_EPOCH_DATE);
    if (double_value < min_ms || double_value > max_ms) return globalObject.throwInvalidArguments("Date out of range", .{});
    const unix_timestamp: i64 = @intFromFloat(double_value);
    const us: i128 = (@as(i128, unix_timestamp) - @as(i128, POSTGRES_EPOCH_DATE)) * @as(i128, std.time.us_per_ms);
    if (us < std.math.minInt(i64) || us > std.math.maxInt(i64)) return globalObject.throwInvalidArguments("Date out of range", .{});
    return @intCast(us);
}

pub fn toJS(globalObject: *jsc.JSGlobalObject, value: anytype): JSValue {
    switch (@TypeOf(value)) {
        i64 => {
            const ms = @divFloor(value, std.time.us_per_ms) + POSTGRES_EPOCH_DATE;
            return JSValue.fromDateNumber(globalObject, @floatFromInt(ms));
        },
        *Data => {
            const _val_guard = unsafe { DeinitGuard<Data>{ ptr: value } };
            return JSValue.fromDateString(globalObject, value.sliceZ().ptr);
        },
        else => @compileError("unsupported type"),
    }
}
