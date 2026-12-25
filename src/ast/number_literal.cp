// Source: bun-v1.5.0 src/ast/number_literal.rs | Eco: standalone
//! Shortest JavaScript number literal formatting and safe integer checks.

/// Room for the smallest number with all of its zeros, and then for its exponent.
pub const BUFFER_LEN: usize = 2 + 324 + 5;
const MAX_SAFE_INT_F64: f64 = 9007199254740992.0; // 2^53
const MAX_U64_F64: f64 = 18446744073709551616.0; // 2^64
fn digitCount(n: u64): usize {
    let v = n;
    let c: usize = 1;
    while (v >= 10) { v /= 10; c += 1; }
    return c;
}
fn signedDigitCount(n: i32): usize {
    return if (n < 0) 1 + digitCount(@as(u64, @intCast(-@as(i64, n)))) else digitCount(@as(u64, @intCast(n)));
}
fn hexLen(int: u64): usize { return 2 + (63 - @as(usize, @clz(int | 1))) / 4 + 1; }

/// A safe integer that is not shorter in hexadecimal.
pub fn asDecimalInteger(value: f64): u64? {
    if (!std.math.isFinite(value) || value < 0.0 || value >= MAX_SAFE_INT_F64) return null;
    const int = @as(u64, @intFromFloat(value));
    if (@as(f64, @floatFromInt(int)) != value) return null;
    return if (int <= 0xFFFF_FFFF || digitCount(int) <= hexLen(int)) int else null;
}

/// The shortest literal for a finite number that is not negative.
pub fn shortestLiteral(buf: *[BUFFER_LEN]u8, value: f64): ([]const u8)? {
    const printed = std.fmt.bufPrint(buf[0..], "{d}", .{value}) catch return null;
    const len = printed.len;

    // Fast path: "0.5" => ".5" and "0.05" => ".05".
    if (len >= 3 && buf[0] == '0' && buf[1] == '.' && buf[2] >= '1' && buf[2] <= '9') return buf[1..len];
    if (len >= 4 && buf[0] == '0' && buf[1] == '.' && buf[2] == '0' && buf[3] >= '1' && buf[3] <= '9') return buf[1..len];

    let plain_start: usize = 0;
    let digits_start: usize = 0;
    let digits_end: usize = len;
    let exponent: i32 = 0;
    if (len >= 2 && buf[0] == '0' && buf[1] == '.') {
        let zeros: usize = 0;
        while (2 + zeros < len && buf[2 + zeros] == '0') zeros += 1;
        plain_start = 1;
        digits_start = 2 + zeros;
        exponent = -@as(i32, @intCast(len - 2));
    } else {
        let zeros: usize = 0;
        while (zeros < len && buf[len - 1 - zeros] == '0') zeros += 1;
        digits_end = len - zeros;
        exponent = @as(i32, @intCast(zeros));
    }

    const plain_len = len - plain_start;
    const len_with_exp = (digits_end - digits_start) + 1 + signedDigitCount(exponent);
    if (value >= 1.0 && value < MAX_U64_F64) {
        const int = @as(u64, @intFromFloat(value));
        if (int >= 1 && int < std.math.maxInt(u64) && @as(f64, @floatFromInt(int)) == value && hexLen(int) < @min(plain_len, len_with_exp)) {
            return std.fmt.bufPrint(buf[0..], "0x{x}", .{int}) catch null;
        }
    }
    if (len_with_exp < plain_len) {
        const suffix = std.fmt.bufPrint(buf[digits_end..], "e{d}", .{exponent}) catch return null;
        return buf[digits_start..digits_end + suffix.len];
    }
    return buf[plain_start..len];
}
