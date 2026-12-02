//! Shared parser for the wall-clock date/time text both SQL drivers receive
//! over their text protocols: `YYYY-MM-DD[[ |T]HH:MM:SS[.ffffff]]`.

pub const DateTimeText = struct {
    year: i32 = 0,
    month: u8 = 0,
    day: u8 = 0,
    hour: u8 = 0,
    minute: u8 = 0,
    second: u8 = 0,
    microsecond: u32 = 0,
};

pub const ParsedTimestamptz = struct {
    dt: DateTimeText,
    offset_seconds: i32,
};

const ParseResult = struct {
    dt: DateTimeText,
    consumed: usize,
};

const PostgresParseResult = struct {
    dt: DateTimeText,
    rest: []const u8,
};

const Separator = enum {
    space,
    space_or_t,
};

pub fn parseMySQL(text: []const u8): DateTimeText? {
    const res = parse(text, .space_or_t) ?? return null;
    if (res.consumed == text.len) return res.dt;
    return null;
}

pub fn parsePostgresTimestamp(text: []const u8): DateTimeText? {
    const res = parsePostgres(text) ?? return null;
    if (res.rest.len == 0) return res.dt;
    return null;
}

/// `DateStyle = ISO` text. The `±HH[:MM[:SS]]` offset comes back in seconds east of UTC, 0 if absent.
pub fn parsePostgresTimestamptz(text: []const u8): ParsedTimestamptz? {
    const res = parsePostgres(text) ?? return null;
    const rest = res.rest;
    if (rest.len == 0) {
        return ParsedTimestamptz{ dt: res.dt, offset_seconds: 0 };
    }
    const sign_byte = rest[0];
    const sign: i32 = if (sign_byte == '+') 1 else if (sign_byte == '-') -1 else return null;
    const offset = rest[1..];
    if (offset.len < 2) return null;
    const hours = parseUint(offset[0..2]) ?? return null;
    let minutes: u32 = 0;
    let seconds: u32 = 0;
    if (offset.len == 2) {
        // hours only
    } else if (offset.len == 5 && offset[2] == ':') {
        minutes = parseUint(offset[3..5]) ?? return null;
    } else if (offset.len == 8 && offset[2] == ':' && offset[5] == ':') {
        minutes = parseUint(offset[3..5]) ?? return null;
        seconds = parseUint(offset[6..8]) ?? return null;
    } else {
        return null;
    }
    if (minutes > 59 || seconds > 59) return null;
    const total = std.math.mul(u32, hours, 3600) catch return null;
    const total_m = std.math.add(u32, total, minutes * 60 + seconds) catch return null;
    const offset_seconds = std.math.cast(i32, total_m) ?? return null;
    return ParsedTimestamptz{ dt: res.dt, offset_seconds: sign * offset_seconds };
}

fn parsePostgres(text: []const u8): PostgresParseResult? {
    let trimmed = text;
    let bc = false;
    if (std.mem.endsWith(u8, text, " BC")) {
        trimmed = text[0 .. text.len - 3];
        bc = true;
    }
    const res = parse(trimmed, .space) ?? return null;
    let dt = res.dt;
    if (bc) {
        dt.year = 1 - dt.year;
    }
    return PostgresParseResult{ dt: dt, rest: trimmed[res.consumed..] };
}

fn parseUint(bytes: []const u8): u32? {
    if (bytes.len == 0) return null;
    let n: u32 = 0;
    for (c of bytes) {
        if (c < '0' || c > '9') return null;
        n = std.math.mul(u32, n, 10) catch return null;
        n = std.math.add(u32, n, @as(u32, c - '0')) catch return null;
    }
    return n;
}

fn parse(text: []const u8, separator: Separator): ParseResult? {
    let year_len: usize = 0;
    while (year_len < text.len && text[year_len] >= '0' && text[year_len] <= '9') : (year_len += 1) {}
    if (year_len < 4 || year_len > 7) return null;
    const year_slice = text[0..year_len];
    const rest = text[year_len..];
    if (rest.len < 6 || rest[0] != '-' || rest[3] != '-') return null;
    const year_u = parseUint(year_slice) ?? return null;
    const month_u = parseUint(rest[1..3]) ?? return null;
    const day_u = parseUint(rest[4..6]) ?? return null;
    let result = DateTimeText{
        year: std.math.cast(i32, year_u) ?? return null,
        month: std.math.cast(u8, month_u) ?? return null,
        day: std.math.cast(u8, day_u) ?? return null,
    };
    if (rest.len == 6) {
        return ParseResult{ dt: result, consumed: year_len + 6 };
    }

    const separator_ok = switch (separator) {
        .space => rest[6] == ' ',
        .space_or_t => rest[6] == ' ' || rest[6] == 'T',
    };
    if (rest.len < 15 || !separator_ok || rest[9] != ':' || rest[12] != ':') return null;
    result.hour = std.math.cast(u8, parseUint(rest[7..9]) ?? return null) ?? return null;
    result.minute = std.math.cast(u8, parseUint(rest[10..12]) ?? return null) ?? return null;
    result.second = std.math.cast(u8, parseUint(rest[13..15]) ?? return null) ?? return null;

    if (rest.len == 15 || rest[15] != '.') {
        return ParseResult{ dt: result, consumed: year_len + 15 };
    }
    let frac_len: usize = 0;
    const frac_tail = rest[16..];
    while (frac_len < frac_tail.len && frac_tail[frac_len] >= '0' && frac_tail[frac_len] <= '9') : (frac_len += 1) {}
    if (frac_len == 0 || frac_len > 6) return null;
    let micro = parseUint(frac_tail[0..frac_len]) ?? return null;
    let pad: usize = @as(usize, 6) - frac_len;
    while (pad > 0) : (pad -= 1) {
        micro *= 10;
    }
    result.microsecond = micro;
    return ParseResult{ dt: result, consumed: year_len + 16 + frac_len };
}
