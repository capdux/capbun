// Source: bun-v1.5.0 src/hpack/integer.rs | Eco: standalone
//! Integers with a prefix (RFC 7541 §5.1).

import * as err_mod from "./error.cp";
pub type HpackError = err_mod.Error;
comptime {
    std.debug.assert(@bitSizeOf(usize) >= 64);
}

/// `first` holds the prefix, and `rest` is what follows it.
pub fn read(first: u8, prefix_bits: u32, rest: *([]const u8)): usize!HpackError {
    const shift_init: u3 = @intCast(8 - prefix_bits);
    const full: u8 = @as(u8, 0xFF) >> shift_init;
    const prefix: u8 = first & full;
    if (prefix < full) return usize(prefix);
    let value: usize = usize(full);
    const shifts: [5]u6 = [ 0, 7, 14, 21, 28 ];
    for (shift of shifts) {
        if (rest.len == 0) return error.Malformed;
        const byte: u8 = rest.*[0];
        rest.* = rest.*[1..];
        value += usize(byte & 0x7f) << shift;
        if (byte < 0x80) return value;
    }
    return error.Malformed;
}

/// `pattern` is what goes above the prefix.
pub fn write(pattern: u8, prefix_bits: u32, value: usize, sink: auto) {
    const shift_init: u3 = @intCast(8 - prefix_bits);
    const full: u8 = @as(u8, 0xFF) >> shift_init;
    if (value < usize(full)) {
        sink.push(pattern | @as(u8, @truncate(value)));
        return;
    }
    let rest: usize = value - usize(full);
    sink.push(pattern | full);
    while (rest >= 0x80) {
        sink.push(0x80 | @as(u8, @truncate(rest)));
        rest >>= 7;
    }
    sink.push(@as(u8, @truncate(rest)));
}

/// How many bytes `write` puts.
pub fn writtenLen(prefix_bits: u32, value: usize): usize {
    const shift_init: u3 = @intCast(8 - prefix_bits);
    const full: u8 = @as(u8, 0xFF) >> shift_init;
    if (value < usize(full)) return 1;
    let rest: usize = value - usize(full);
    let len: usize = 2;
    while (rest >= 0x80) {
        len += 1;
        rest >>= 7;
    }
    return len;
}
