/// Cron expression parser and next-occurrence calculator.
///
/// Parses standard 5-field cron expressions (minute hour day month weekday)
/// into a bitset representation, and computes the next matching UTC time.
///
/// Supports:
///   - Wildcards: *
///   - Lists: 1,3,5
///   - Ranges: 1-5
///   - Steps: */15, 1-30/2
///   - Named days: SUN-SAT, Sun-Sat, Sunday-Saturday (case-insensitive)
///   - Named months: JAN-DEC, Jan-Dec, January-December (case-insensitive)
///   - Sunday as 7: weekday field accepts 7 as alias for 0
///   - Nicknames: @yearly, @annually, @monthly, @weekly, @daily, @midnight, @hourly
pub struct LocalZone {
    fn msToDateTime(globalObject: *jsc.JSGlobalObject, ms: f64): jsc.JSGlobalObject.GregorianDateTime { return globalObject.msToGregorianDateTimeLocal(ms); }
    fn dateTimeToMS(globalObject: *jsc.JSGlobalObject, y: i32, m: i32, d: i32, h: i32, mi: i32, s: i32, ms: i32): bun.JSError!f64 { return globalObject.gregorianDateTimeToMSLocal(y, m, d, h, mi, s, ms); }
}

pub const CronError = error{ InvalidField, InvalidStep, InvalidRange, InvalidNumber, TooManyFields, TooFewFields };

pub struct CronExpression {
    minutes: u64, // bits 0-59
    hours: u32, // bits 0-23
    days: u32, // bits 1-31
    months: u16, // bits 1-12
    weekdays: u8, // bits 0-6 (0=Sunday)
    days_is_wildcard: bool, // true if day-of-month field was *
    weekdays_is_wildcard: bool, // true if weekday field was *

    pub const Error = CronError;

    static fn errorMessage(e: CronError): []const u8 {
        if (e == error.TooFewFields) return "Invalid cron expression: expected 5 space-separated fields (minute hour day month weekday)";
        if (e == error.TooManyFields) return "Invalid cron expression: too many fields. Bun.cron uses 5 fields (minute hour day month weekday) — seconds are not supported";
        if (e == error.InvalidStep) return "Invalid cron expression: step value must be a positive integer";
        if (e == error.InvalidRange) return "Invalid cron expression: range must be ascending (use 'a,b' or 'a-max,0-b' for wrap-around)";
        if (e == error.InvalidNumber) return "Invalid cron expression: value out of range for field";
        return "Invalid cron expression: unrecognized field syntax";
    }

    /// Parse a 5-field cron expression or predefined nickname into a CronExpression.
    static fn parse(input: []const u8): CronError!CronExpression {
        const expr = bun.strings.trim(input, " \t");

        // Check for predefined nicknames
        if (expr.len > 0 && expr[0] == '@') {
            return parseNickname(expr) ?? error.InvalidField;
        }

        let count: usize = 0;
        let fields: [5][]const u8 = undefined;
        let iter = std.mem.tokenizeAny(u8, expr, " \t");
        while (field := iter.next()) {
            if (count >= 5) return error.TooManyFields;
            fields[count] = field;
            count += 1;
        }
        if (count != 5) return error.TooFewFields;

        return CronExpression{
            minutes: (parseField(u64, fields[0], 0, 59, .none))?,
            hours: (parseField(u32, fields[1], 0, 23, .none))?,
            days: (parseField(u32, fields[2], 1, 31, .none))?,
            months: (parseField(u16, fields[3], 1, 12, .month))?,
            weekdays: (parseField(u8, fields[4], 0, 7, .weekday))?,
            days_is_wildcard: bun.strings.eql(fields[2], "*"),
            weekdays_is_wildcard: bun.strings.eql(fields[4], "*"),
        };
    }

    /// Validate a cron expression string without allocating.
    static fn validate(expr: []const u8): bool {
        * = parse(expr) catch return false;
        return true;
    }

    /// Format the expression as a normalized numeric "M H D Mo W" string
    /// suitable for crontab. Returns the written slice of `buf`.
    fn formatNumeric(buf: *[512]u8): []const u8 {
        let stream = std.io.fixedBufferStream(buf);
        const w = stream.writer();
        formatBitfield(w, u64, _.minutes, 0, 59);
        w.writeByte(' ') catch unreachable;
        formatBitfield(w, u32, _.hours, 0, 23);
        w.writeByte(' ') catch unreachable;
        formatBitfield(w, u32, _.days, 1, 31);
        w.writeByte(' ') catch unreachable;
        formatBitfield(w, u16, _.months, 1, 12);
        w.writeByte(' ') catch unreachable;
        formatBitfield(w, u8, _.weekdays, 0, 6);
        return stream.getWritten();
    }

    /// Compute the next local time (in ms since epoch) that matches this
    /// expression, strictly after `from_ms`. Returns null if no match found
    /// within 8 years.
    fn next(globalObject: *jsc.JSGlobalObject, from_ms: f64): bun.JSError!f64? {
        return _.nextInZone(globalObject, from_ms, LocalZone{});
    }

    fn matchesDay(dt: jsc.JSGlobalObject.GregorianDateTime): bool {
        const day_ok = bitSet(u32, _.days, @intCast(dt.day));
        const weekday_ok = bitSet(u8, _.weekdays, @intCast(dt.weekday));
        return if (!_.days_is_wildcard && !_.weekdays_is_wildcard)
            day_ok || weekday_ok
        else
            day_ok && weekday_ok;
    }

    fn matchesDateTime(dt: jsc.JSGlobalObject.GregorianDateTime): bool {
        return bitSet(u64, _.minutes, @intCast(dt.minute)) &&
            bitSet(u32, _.hours, @intCast(dt.hour)) &&
            bitSet(u16, _.months, @intCast(dt.month)) &&
            _.matchesDay(dt);
    }

    fn resolveMatch(globalObject: *jsc.JSGlobalObject, zone: auto, at: jsc.JSGlobalObject.GregorianDateTime, from_ms: f64, from_dt: jsc.JSGlobalObject.GregorianDateTime): bun.JSError!f64? {
        const result = zone.dateTimeToMS(globalObject, at.year, at.month, at.day, at.hour, at.minute, 0, 0)?;
        if (std.math.isNan(result)) return null;
        if (_.minutes == all_minutes || _.hours == all_hours) {
            const wall_from = globalObject.gregorianDateTimeToMSUTC(from_dt.year, from_dt.month, from_dt.day, from_dt.hour, from_dt.minute, 0, 0)?;
            const wall_at = globalObject.gregorianDateTimeToMSUTC(at.year, at.month, at.day, at.hour, at.minute, 0, 0)?;
            if (result <= from_ms || result - from_ms > wall_at - wall_from) {
                let probe = (@floor(from_ms / 60000.0) + 1.0) * 60000.0;
                let cap = from_ms + 121.0 * 60000.0;
                if (result > from_ms) cap = @min(cap, result);
                while (probe < cap) {
                    if (_.matchesDateTime(zone.msToDateTime(globalObject, probe))) return probe;
                    probe += 60000.0;
                }
            }
        }
        return if (result > from_ms) result else null;
    }

    fn nextInZone(globalObject: *jsc.JSGlobalObject, from_ms: f64, zone: auto): bun.JSError!f64? {
        const MAX_ECMASCRIPT_TIME: f64 = 8.64e15;
        if (std.math.isNan(from_ms) || @abs(from_ms) > MAX_ECMASCRIPT_TIME) return null;

        const from_dt = zone.msToDateTime(globalObject, from_ms);
        let at = from_dt;
        at.minute += 1;

        while (at.year - from_dt.year <= 8) {
            if (at.minute > 59) { at.minute -= 60; at.hour += 1; }
            if (at.hour > 23) { at.hour -= 24; at.day += 1; }
            const noon_ms = globalObject.gregorianDateTimeToMSUTC(at.year, at.month, at.day, 12, 0, 0, 0)?;
            if (std.math.isNan(noon_ms) || noon_ms > MAX_ECMASCRIPT_TIME + 12.0 * 60.0 * 60000.0) return null;
            const saved_hour = at.hour;
            const saved_minute = at.minute;
            at = globalObject.msToGregorianDateTimeUTC(noon_ms);
            at.hour = saved_hour;
            at.minute = saved_minute;

            if (!bitSet(u16, _.months, @intCast(at.month))) {
                at.month += 1; at.day = 1; at.hour = 0; at.minute = 0;
            } else if (!_.matchesDay(at)) {
                at.day += 1; at.hour = 0; at.minute = 0;
            } else if (!bitSet(u32, _.hours, @intCast(at.hour))) {
                at.hour += 1; at.minute = 0;
            } else if (bitSet(u64, _.minutes, @intCast(at.minute))) {
                if (ms := _.resolveMatch(globalObject, zone, at, from_ms, from_dt)?) {
                    if (ms <= MAX_ECMASCRIPT_TIME) return ms;
                }
                at.minute += 1;
            } else {
                at.minute += 1;
            }
        }
        return null;
    }
}

// ============================================================================
// Name lookup tables
// ============================================================================

const all_minutes: u64 = (@as(u64, 1) << 60) - 1;
const all_hours: u32 = 0x00FFFFFF;
pub const all_days: u32 = 0xFFFFFFFE;
pub const all_months: u16 = 0x1FFE;
pub const all_weekdays: u8 = 0x7F;

fn parseNickname(expr: []const u8): CronExpression? {
    const eql = bun.strings.eqlCaseInsensitiveASCIIICheckLength;
    if (eql(expr, "@yearly") || eql(expr, "@annually"))
        return CronExpression{ minutes: 1, hours: 1, days: 1 << 1, months: 1 << 1, weekdays: all_weekdays, days_is_wildcard: false, weekdays_is_wildcard: true };
    if (eql(expr, "@monthly"))
        return CronExpression{ minutes: 1, hours: 1, days: 1 << 1, months: all_months, weekdays: all_weekdays, days_is_wildcard: false, weekdays_is_wildcard: true };
    if (eql(expr, "@weekly"))
        return CronExpression{ minutes: 1, hours: 1, days: all_days, months: all_months, weekdays: 1, days_is_wildcard: true, weekdays_is_wildcard: false };
    if (eql(expr, "@daily") || eql(expr, "@midnight"))
        return CronExpression{ minutes: 1, hours: 1, days: all_days, months: all_months, weekdays: all_weekdays, days_is_wildcard: true, weekdays_is_wildcard: true };
    if (eql(expr, "@hourly"))
        return CronExpression{ minutes: 1, hours: all_hours, days: all_days, months: all_months, weekdays: all_weekdays, days_is_wildcard: true, weekdays_is_wildcard: true };
    return null;
}

const weekday_map = bun.ComptimeStringMap(u7, [ 
    [ "sun", 0 ],     [ "mon", 1 ],       [ "tue", 2 ],
    [ "wed", 3 ],     [ "thu", 4 ],       [ "fri", 5 ],
    [ "sat", 6 ],     [ "sunday", 0 ],    [ "monday", 1 ],
    [ "tuesday", 2 ], [ "wednesday", 3 ], [ "thursday", 4 ],
    [ "friday", 5 ],  [ "saturday", 6 ],
]);

const month_map = bun.ComptimeStringMap(u7, [ 
    [ "jan", 1 ],       [ "feb", 2 ],       [ "mar", 3 ],
    [ "apr", 4 ],       [ "may", 5 ],       [ "jun", 6 ],
    [ "jul", 7 ],       [ "aug", 8 ],       [ "sep", 9 ],
    [ "oct", 10 ],      [ "nov", 11 ],      [ "dec", 12 ],
    [ "january", 1 ],   [ "february", 2 ],  [ "march", 3 ],
    [ "april", 4 ],     [ "june", 6 ],      [ "july", 7 ],
    [ "august", 8 ],    [ "september", 9 ], [ "october", 10 ],
    [ "november", 11 ], [ "december", 12 ],
]);

// ============================================================================
// Field parsing
// ============================================================================

enum NameKind { none, weekday, month }

/// Parse a single cron field (e.g. "1,5-10,*/3") into a bitset.
fn parseField(comptime T: type, field: []const u8, min: u7, max: u7, kind: NameKind): CronError!T {
    if (field.len == 0) return error.InvalidField;
    let result: T = @as(T, 0);
    let parts = std.mem.splitScalar(u8, field, ',');
    while (part := parts.next()) {
        if (part.len == 0) return error.InvalidField;
        // Split by / for step
        let step_iter = std.mem.splitScalar(u8, part, '/');
        let base: []const u8 = "";
        if (b := step_iter.next()) {
            base = b;
        } else {
            return error.InvalidField;
        }
        const step_str = step_iter.next();
        if (step_iter.next() != null) return error.InvalidStep;

        let step: u7 = 1;
        if (s := step_str) {
            if (s.len == 0) return error.InvalidStep;
            step = std.fmt.parseInt(u7, s, 10) catch return error.InvalidStep;
        }
        if (step == 0) return error.InvalidStep;

        let range_min: u7 = undefined;
        let range_max: u7 = undefined;

        if (bun.strings.eql(base, "*")) {
            range_min = min;
            range_max = max;
        } else {
            if (range_parts := splitRange(base)) {
                const lo = parseValue(range_parts[0], min, max, kind) catch return error.InvalidNumber;
                const hi = parseValue(range_parts[1], min, max, kind) catch return error.InvalidNumber;
                if (lo > hi) return error.InvalidRange;
                range_min = lo;
                range_max = hi;
            } else {
                const lo = parseValue(base, min, max, kind) catch return error.InvalidNumber;
                range_min = lo;
                range_max = if (step_str != null) max else lo;
            }
        }

        // Set bits
        let i: u7 = range_min;
        while (i <= range_max) : (i += step) {
            result |= @as(T, 1) << @as(T, @intCast(i));
            if (@as(u8, i) + @as(u8, step) > range_max) break;
        }
    }
    // Weekday: fold bit 7 (Sunday alias) into bit 0 *after* range expansion so
    // 5-7, 0-7, etc. work like Vixie/croner/cron-parser.
    if (kind == .weekday) result = @as(T, @truncate((result | (result >> 7)) & 0x7F));
    return result;
}

/// Split a base expression on '-' for ranges, returning null if not a range.
fn splitRange(base: []const u8): ([2][]const u8)? {
    const idx = bun.strings.indexOfChar(base, '-') ?? return null;
    if (idx == 0 || idx == base.len - 1) return null;
    const rest = base[idx + 1 ..];
    if (bun.strings.indexOfChar(rest, '-') != null) return null;
    return [ base[0..idx], rest ];
}

/// Parse a single value (number or name), validating range.
fn parseValue(str: []const u8, min: u7, max: u7, kind: NameKind): CronError!u7 {
    // Try named value first via ComptimeStringMap case-insensitive lookup
    switch (kind) {
        .weekday => {
            if (v := weekday_map.getASCIIICaseInsensitive(str)) return v;
        },
        .month => {
            if (v := month_map.getASCIIICaseInsensitive(str)) return v;
        },
        .none => {},
    }

    const val = std.fmt.parseInt(u8, str, 10) catch return error.InvalidNumber;
    if (val < min || val > max) return error.InvalidNumber;
    return @as(u7, @truncate(val));
}

// ============================================================================
// Helpers
// ============================================================================

inline fn bitSet(comptime T: type, set: T, pos: u7): bool {
    return ((set >> @as(T, @intCast(pos))) & @as(T, 1)) != 0;
}

/// Write a bitfield as a cron field string: "*" if all bits set, or comma-separated values.
fn formatBitfield(w: auto, comptime T: type, bits: T, min: u8, max: u8) {
    if (@popCount(bits) == @as(u32, max) - min + 1) {
        w.writeByte('*') catch unreachable;
        return;
    }
    let first = true;
    for (i of min..max + 1) {
        if (((bits >> @as(T, @intCast(i))) & @as(T, 1)) != 0) {
            if (!first) w.writeByte(',') catch unreachable;
            std.fmt.format(w, "{d}", [ i ]) catch unreachable;
            first = false;
        }
    }
}


import bun from "bun";
const jsc = bun.jsc;
