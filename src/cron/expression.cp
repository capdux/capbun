// Source: bun-v1.5.0 src/cron/expression.rs | Eco: standalone
//! Cron expression parser, next-run matcher, and standalone RAII `ByteBuf`.

/// Owned growable byte buffer with RAII destructor; isolates allocator calls in `unsafe {}`.
pub struct ByteBuf {
    ptr: [*]u8! = undefined,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): ByteBuf { return ByteBuf{ ptr: undefined, len_val: 0, cap_val: 0 }; }

    ~init() {
        if (_.cap_val > 0) {
            unsafe { std.heap.c_allocator.free(_.ptr[0.._.cap_val]); }
            _.len_val = 0;
            _.cap_val = 0;
        }
    }

    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }
    fn pop(*_) { if (_.len_val > 0) _.len_val -= 1; }
    fn slice(): []const u8 { return if (_.len_val == 0) "" else unsafe { _.ptr[0.._.len_val] }; }

    fn ensure(*_, add: usize) {
        const needed = _.len_val + add;
        if (needed <= _.cap_val) return;
        let new_cap: usize = if (_.cap_val == 0) 64 else _.cap_val;
        while (new_cap < needed) new_cap *= 2;
        unsafe {
            const mem = if (_.cap_val == 0)
                std.heap.c_allocator.alloc(u8, new_cap) catch @panic("OOM")
            else
                std.heap.c_allocator.realloc(_.ptr[0.._.cap_val], new_cap) catch @panic("OOM");
            _.ptr = mem.ptr;
        }
        _.cap_val = new_cap;
    }

    fn push(*_, b: u8) {
        _.ensure(1);
        unsafe { _.ptr[_.len_val] = b; }
        _.len_val += 1;
    }

    fn append(*_, s: []const u8) {
        if (s.len == 0) return;
        _.ensure(s.len);
        unsafe { @memcpy(_.ptr[_.len_val.._.len_val + s.len], s); }
        _.len_val += s.len;
    }

    fn appendU32(*_, val: u32) {
        if (val == 0) { _.push('0'); return; }
        let tmp: [10]u8 = undefined;
        let n: usize = 0;
        let v = val;
        while (v > 0) { tmp[n] = @as(u8, @intCast(v % 10)) + '0'; v /= 10; n += 1; }
        while (n > 0) { n -= 1; _.push(tmp[n]); }
    }

    fn appendU32Pad2(*_, val: u32) {
        if (val < 10) _.push('0');
        _.appendU32(val);
    }
}

pub err CronError { InvalidField, InvalidStep, InvalidRange, InvalidNumber, TooManyFields, TooFewFields }

pub fn cronErrorMessage(e: CronError): []const u8 {
    if (e == error.InvalidField) return "Invalid cron expression: unrecognized field syntax";
    if (e == error.InvalidStep) return "Invalid cron expression: step value must be a positive integer";
    if (e == error.InvalidRange) return "Invalid cron expression: range must be ascending (use 'a,b' or 'a-max,0-b' for wrap-around)";
    if (e == error.InvalidNumber) return "Invalid cron expression: value out of range for field";
    if (e == error.TooManyFields) return "Invalid cron expression: too many fields. Bun.cron uses 5 fields (minute hour day month weekday) \xe2\x80\x94 seconds are not supported";
    return "Invalid cron expression: expected 5 space-separated fields (minute hour day month weekday)";
}

/// `month` and `day` count from 1, `weekday` from Sunday.
pub struct WallClock { year: i32, month: i32, day: i32, hour: i32, minute: i32, weekday: i32 }

/// Ascending iterator over set bits in a 64-bit mask.
pub struct ValueIter {
    set: u64,
    bit: u32 = 0,

    fn next(*_): u32? {
        while (_.bit < 64) {
            const b = _.bit;
            _.bit += 1;
            if (((_.set >> @as(u6, @intCast(b))) & 1) != 0) return b;
        }
        return null;
    }
}

/// Ascending.
pub fn values(set: u64): ValueIter { return ValueIter{ set: set, bit: 0 }; }

/// Bit `n` of a field is set if the value `n` matches.
pub struct CronExpression {
    minutes: u64,
    hours: u64,
    days: u64,
    months: u64,
    /// 0 is Sunday.
    weekdays: u64,
    /// Neither the day nor the weekday was written `*`, so POSIX has either of them match.
    day_or_weekday: bool,

    /// Five fields, or a nickname.
    static fn parse(input: []const u8): CronExpression!CronError {
        const expr = trimSpacesTabs(input);
        if (expr.len > 0 && expr[0] == '@') {
            if (nick := lookupNickname(expr)) return nick;
            return error.InvalidField;
        }
        let pos: usize = 0;
        let parts: [5][]const u8 = undefined;
        let count: usize = 0;
        while (tok := nextToken(expr, *pos)) {
            if (count >= 5) return error.TooManyFields;
            parts[count] = tok;
            count += 1;
        }
        if (count < 5) return error.TooFewFields;

        const minutes = parseField(parts[0], 0, 59, .None)?;
        const hours = parseField(parts[1], 0, 23, .None)?;
        const days = parseField(parts[2], 1, 31, .None)?;
        const months = parseField(parts[3], 1, 12, .Month)?;
        // 7 becomes Sunday after ranges are expanded, so that `5-7` ascends.
        const raw_wd = parseField(parts[4], 0, 7, .Weekday)?;
        const weekdays = (raw_wd | (raw_wd >> 7)) & ALL_WEEKDAYS;
        const day_or_weekday = !std.mem.eql(u8, parts[2], "*") && !std.mem.eql(u8, parts[4], "*");
        return CronExpression{ minutes: minutes, hours: hours, days: days, months: months, weekdays: weekdays, day_or_weekday: day_or_weekday };
    }

    /// The five fields as the OS schedulers see them: `null` where every value matches.
    fn restrictedFields(): [5](u64?) {
        let out: [5](u64?) = [
            if (_.minutes != ALL_MINUTES) _.minutes else null,
            if (_.hours != ALL_HOURS) _.hours else null,
            if (_.days != ALL_DAYS) _.days else null,
            if (_.months != ALL_MONTHS) _.months else null,
            if (_.weekdays != ALL_WEEKDAYS) _.weekdays else null,
        ];
        return out;
    }

    fn matchesDay(at: WallClock): bool {
        const d = hasBit(_.days, at.day);
        const w = hasBit(_.weekdays, at.weekday);
        return if (_.day_or_weekday) (d || w) else (d && w);
    }

    fn matches(at: WallClock): bool {
        return hasBit(_.minutes, at.minute) && hasBit(_.hours, at.hour) && hasBit(_.months, at.month) && _.matchesDay(at);
    }

    /// The instant after `from_ms` for the matching time `at`.
    fn resolveMatch(zone: auto, at: WallClock, from_ms: f64, from_clock: WallClock): (f64?)! {
        const result = zone.instant(at)?;
        // The walk steps over the repeated hour, in which a `*` minute or hour fires again.
        if (_.minutes == ALL_MINUTES || _.hours == ALL_HOURS) {
            const utc = zone.utc();
            const wall_from = utc.instant(from_clock)?;
            const wall_at = utc.instant(at)?;
            if (result <= from_ms || result - from_ms > wall_at - wall_from) {
                let probe = (@floor(from_ms / MINUTE_MS) + 1.0) * MINUTE_MS;
                let cap = from_ms + (MAX_DST_SHIFT_MIN + 1.0) * MINUTE_MS;
                if (result > from_ms && result < cap) cap = result;
                while (probe < cap) {
                    if (_.matches(zone.wallClock(probe))) return probe;
                    probe += MINUTE_MS;
                }
            }
        }
        return if (result > from_ms) result else null;
    }

    /// The first match strictly after `from_ms`, within 8 years and within `zone.maxMs()`.
    fn next(zone: auto, from_ms: f64): (f64?)! {
        const max_ms = zone.maxMs();
        if (std.math.isNan(from_ms) || @abs(from_ms) > max_ms) return null;
        const from_clock = zone.wallClock(from_ms);
        let at = from_clock;
        at.minute += 1;

        while (at.year - from_clock.year <= 8) {
            if (at.minute > 59) { at.minute -= 60; at.hour += 1; }
            if (at.hour > 23) { at.hour -= 24; at.day += 1; }
            const utc = zone.utc();
            const noon_at = WallClock{ year: at.year, month: at.month, day: at.day, hour: 12, minute: 0, weekday: at.weekday };
            const noon_ms = utc.instant(noon_at)?;
            if (noon_ms > max_ms + 12.0 * 60.0 * MINUTE_MS) return null;
            const norm = utc.wallClock(noon_ms);
            at = WallClock{ year: norm.year, month: norm.month, day: norm.day, hour: at.hour, minute: at.minute, weekday: norm.weekday };

            if (!hasBit(_.months, at.month)) {
                at.month += 1; at.day = 1; at.hour = 0; at.minute = 0;
            } else if (!_.matchesDay(at)) {
                at.day += 1; at.hour = 0; at.minute = 0;
            } else if (!hasBit(_.hours, at.hour)) {
                at.hour += 1; at.minute = 0;
            } else if (hasBit(_.minutes, at.minute)) {
                const resolved = _.resolveMatch(zone, at, from_ms, from_clock)?;
                if (ms := resolved) {
                    if (ms <= max_ms) return ms;
                }
                at.minute += 1;
            } else {
                at.minute += 1;
            }
        }
        return null;
    }

    /// The numeric form, which every OS scheduler's entry carries: `*` or a list in each field.
    fn writeTo(out: *ByteBuf) {
        const fields = _.restrictedFields();
        let sep: []const u8 = "";
        for (field of fields) {
            if (set := field) {
                let it = values(set);
                while (v := it.next()) {
                    out.append(sep);
                    out.appendU32(v);
                    sep = ",";
                }
            } else {
                out.append(sep);
                out.push('*');
            }
            sep = " ";
        }
    }
}

const MINUTE_MS: f64 = 60000.0;
const MAX_DST_SHIFT_MIN: f64 = 120.0;

const ALL_MINUTES: u64 = (@as(u64, 1) << 60) - 1;
pub const ALL_HOURS: u64 = (@as(u64, 1) << 24) - 1;
pub const ALL_DAYS: u64 = (@as(u64, 1) << 32) - 2;
const ALL_MONTHS: u64 = (@as(u64, 1) << 13) - 2;
const ALL_WEEKDAYS: u64 = (@as(u64, 1) << 7) - 1;

const HOURLY = CronExpression{ minutes: 1, hours: ALL_HOURS, days: ALL_DAYS, months: ALL_MONTHS, weekdays: ALL_WEEKDAYS, day_or_weekday: false };
const DAILY = CronExpression{ minutes: 1, hours: 1, days: ALL_DAYS, months: ALL_MONTHS, weekdays: ALL_WEEKDAYS, day_or_weekday: false };
const WEEKLY = CronExpression{ minutes: 1, hours: 1, days: ALL_DAYS, months: ALL_MONTHS, weekdays: 1, day_or_weekday: false };
const MONTHLY = CronExpression{ minutes: 1, hours: 1, days: 2, months: ALL_MONTHS, weekdays: ALL_WEEKDAYS, day_or_weekday: false };
const YEARLY = CronExpression{ minutes: 1, hours: 1, days: 2, months: 2, weekdays: ALL_WEEKDAYS, day_or_weekday: false };

enum NamedKind { None, Month, Weekday }

fn eqlIgnoreCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        const ca = if (a[i] >= 'A' && a[i] <= 'Z') a[i] + 32 else a[i];
        if (ca != b[i]) return false;
    }
    return true;
}

pub fn trimSpacesTabs(s: []const u8): []const u8 {
    let start: usize = 0;
    while (start < s.len && (s[start] == ' ' || s[start] == '\t')) start += 1;
    let end = s.len;
    while (end > start && (s[end - 1] == ' ' || s[end - 1] == '\t')) end -= 1;
    return s[start..end];
}

fn nextToken(s: []const u8, pos: *usize): ([]const u8)? {
    let p = pos.*;
    while (p < s.len && (s[p] == ' ' || s[p] == '\t')) p += 1;
    if (p >= s.len) { pos.* = p; return null; }
    const start = p;
    while (p < s.len && s[p] != ' ' && s[p] != '\t') p += 1;
    pos.* = p;
    return s[start..p];
}

fn parseDecimalU8(s: []const u8): u8? {
    if (s.len == 0) return null;
    let acc: u16 = 0;
    for (c of s) {
        if (c < '0' || c > '9') return null;
        acc = acc * 10 + @as(u16, c - '0');
        if (acc > 255) return null;
    }
    return @as(u8, @intCast(acc));
}

fn lookupNickname(s: []const u8): CronExpression? {
    if (eqlIgnoreCase(s, "@yearly") || eqlIgnoreCase(s, "@annually")) return YEARLY;
    if (eqlIgnoreCase(s, "@monthly")) return MONTHLY;
    if (eqlIgnoreCase(s, "@weekly")) return WEEKLY;
    if (eqlIgnoreCase(s, "@daily") || eqlIgnoreCase(s, "@midnight")) return DAILY;
    if (eqlIgnoreCase(s, "@hourly")) return HOURLY;
    return null;
}

fn lookupWeekday(s: []const u8): u8? {
    if (eqlIgnoreCase(s, "sun") || eqlIgnoreCase(s, "sunday")) return 0;
    if (eqlIgnoreCase(s, "mon") || eqlIgnoreCase(s, "monday")) return 1;
    if (eqlIgnoreCase(s, "tue") || eqlIgnoreCase(s, "tuesday")) return 2;
    if (eqlIgnoreCase(s, "wed") || eqlIgnoreCase(s, "wednesday")) return 3;
    if (eqlIgnoreCase(s, "thu") || eqlIgnoreCase(s, "thursday")) return 4;
    if (eqlIgnoreCase(s, "fri") || eqlIgnoreCase(s, "friday")) return 5;
    if (eqlIgnoreCase(s, "sat") || eqlIgnoreCase(s, "saturday")) return 6;
    return null;
}

fn lookupMonth(s: []const u8): u8? {
    if (eqlIgnoreCase(s, "jan") || eqlIgnoreCase(s, "january")) return 1;
    if (eqlIgnoreCase(s, "feb") || eqlIgnoreCase(s, "february")) return 2;
    if (eqlIgnoreCase(s, "mar") || eqlIgnoreCase(s, "march")) return 3;
    if (eqlIgnoreCase(s, "apr") || eqlIgnoreCase(s, "april")) return 4;
    if (eqlIgnoreCase(s, "may")) return 5;
    if (eqlIgnoreCase(s, "jun") || eqlIgnoreCase(s, "june")) return 6;
    if (eqlIgnoreCase(s, "jul") || eqlIgnoreCase(s, "july")) return 7;
    if (eqlIgnoreCase(s, "aug") || eqlIgnoreCase(s, "august")) return 8;
    if (eqlIgnoreCase(s, "sep") || eqlIgnoreCase(s, "september")) return 9;
    if (eqlIgnoreCase(s, "oct") || eqlIgnoreCase(s, "october")) return 10;
    if (eqlIgnoreCase(s, "nov") || eqlIgnoreCase(s, "november")) return 11;
    if (eqlIgnoreCase(s, "dec") || eqlIgnoreCase(s, "december")) return 12;
    return null;
}

fn parseValue(text: []const u8, min: u8, max: u8, kind: NamedKind): u8!CronError {
    if (kind == .Month) { if (m := lookupMonth(text)) return m; }
    else if (kind == .Weekday) { if (w := lookupWeekday(text)) return w; }
    if (n := parseDecimalU8(text)) { if (n >= min && n <= max) return n; }
    return error.InvalidNumber;
}

fn findByte(s: []const u8, target: u8): usize? {
    let i: usize = 0;
    while (i < s.len) : (i += 1) { if (s[i] == target) return i; }
    return null;
}

/// A list of `*`, `a` or `a-b`, each with an optional `/step`.
fn parseField(field: []const u8, min: u8, max: u8, kind: NamedKind): u64!CronError {
    let set: u64 = 0;
    let start: usize = 0;
    while (start <= field.len) {
        const rest = field[start..];
        const comma = findByte(rest, ',');
        const part = if (c := comma) rest[0..c] else rest;
        if (part.len == 0) return error.InvalidField;

        let base: []const u8 = part;
        let step_opt: u8? = null;
        if (slash := findByte(part, '/')) {
            base = part[0..slash];
            if (sv := parseDecimalU8(part[slash + 1..])) {
                if (sv >= 1 && sv <= 127) step_opt = sv else return error.InvalidStep;
            } else return error.InvalidStep;
        }

        let low: u8 = 0;
        let high: u8 = 0;
        if (std.mem.eql(u8, base, "*")) {
            low = min; high = max;
        } else if (dash := findByte(base, '-')) {
            const hi_part = base[dash + 1..];
            if (dash > 0 && findByte(hi_part, '-') == null) {
                low = parseValue(base[0..dash], min, max, kind)?;
                high = parseValue(hi_part, min, max, kind)?;
            } else {
                low = parseValue(base, min, max, kind)?;
                high = if (step_opt != null) max else low;
            }
        } else {
            low = parseValue(base, min, max, kind)?;
            high = if (step_opt != null) max else low;
        }
        if (low > high) return error.InvalidRange;

        const step: u16 = if (s := step_opt) @as(u16, s) else 1;
        let n: u16 = @as(u16, low);
        while (n <= @as(u16, high)) : (n += step) set |= @as(u64, 1) << @as(u6, @intCast(n));
        if (c := comma) start += c + 1 else break;
    }
    return set;
}

fn hasBit(set: u64, value: i32): bool {
    return value >= 0 && value < 64 && (((set >> @as(u6, @intCast(value))) & 1) != 0);
}
