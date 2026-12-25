// Source: bun-v1.5.0 src/http_types/date.rs
//! RFC 9110 §5.6.7 `IMF-fixdate`: `Sun, 06 Nov 1994 08:49:37 GMT`

import std from "std";

const S_PER_DAY: i64 = 86_400;
const MAX_DATE_MS: u64 = 8_640_000_000_000_000;
const WEEKDAYS: [7][]const u8 = [ "Thu", "Fri", "Sat", "Sun", "Mon", "Tue", "Wed" ];
const MONTHS: [12][]const u8 = [
    "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec",
];

struct CivilDate { year: i32, month: u8, day: u8 }

/// Howard Hinnant's `civil_from_days`: (year, month from 1, day from 1) since 1970-01-01.
fn civilFromDays(z_in: i64): CivilDate {
    const z = z_in + 719_468;
    const era = @divFloor(z, 146_097);
    const doe: u32 = @intCast(z - era * 146_097);
    const yoe = (doe - doe / 1460 + doe / 36_524 - doe / 146_096) / 365;
    const doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const mp = (5 * doy + 2) / 153;
    const d: u8 = @intCast(doy - (153 * mp + 2) / 5 + 1);
    const m: u8 = @intCast(if (mp < 10) mp + 3 else mp - 9);
    const adj: i64 = if (m <= 2) 1 else 0;
    return CivilDate{ year: @intCast(@as(i64, yoe) + era * 400 + adj), month: m, day: d };
}

fn writeDate(buffer: *[32]u8, seconds_in: i64, wrap_year: bool): []const u8 {
    const days = @divFloor(seconds_in, S_PER_DAY);
    const secs: u32 = @intCast(@mod(seconds_in, S_PER_DAY));
    const civil = civilFromDays(days);
    const year = if (wrap_year) @rem(civil.year, 9999) else civil.year;
    const wday: usize = @intCast(@mod(days, 7));
    const sign: []const u8 = if (year < 0) "-" else "";
    return std.fmt.bufPrint(buffer, "{s}, {d:0>2} {s} {s}{d:0>4} {d:0>2}:{d:0>2}:{d:0>2} GMT", .{
        WEEKDAYS[wday], civil.day, MONTHS[@as(usize, civil.month) - 1], sign,
        @abs(year), secs / 3600, (secs / 60) % 60, secs % 60,
    }) catch unreachable;
}

/// Empty for 0.
pub fn writeHttpDate(buffer: *[32]u8, timestamp_ms: u64): []const u8 {
    if (timestamp_ms == 0) return "";
    return writeDate(buffer, @intCast(timestamp_ms / 1000), true);
}

/// As `Date.prototype.toUTCString()`. `null` for a time that no `Date` has.
pub fn writeUtcString(buffer: *[32]u8, timestamp_ms: i64): ([]const u8)? {
    if (@abs(timestamp_ms) > MAX_DATE_MS) return null;
    return writeDate(buffer, @divFloor(timestamp_ms, 1000), false);
}
