// Source: bun-v1.5.0 src/bun_core/idna.rs
//! Internationalized domain names: <https://www.unicode.org/reports/tr46/>

import std from "std";
import bun from "bun";
import icu_idna from "./string/immutable/icu_idna.cp";
import icu_props from "./string/immutable/icu_properties.cp";
import cu from "./string/code_units.cp";

pub err IdnaError { OutOfMemory, Invalid }

pub enum Mode {
    default,
    /// An invalid label is no failure.
    lenient,
}

/// The `UIDNA_ERROR_*` bits that `CheckHyphens` and `VerifyDnsLength` stand for. Both are false.
const IGNORED_ERRORS: u32 = 0x3f;
/// A label of the DNS has 63 bytes at most.
const MAX_CODE_POINTS: usize = 256;
const MAX_STRING_BYTES: usize = @as(usize, std.math.maxInt(i32));

/// Owned UTF-16 buffer with deterministic RAII deallocation.
struct OwnedU16Buf {
    ptr: [*]u16! = undefined,
    len_val: usize = 0,
    cap_val: usize = 0,
    static fn empty(): OwnedU16Buf { return OwnedU16Buf{ ptr: undefined, len_val: 0, cap_val: 0 }; }
    static fn tryZeroed(length: usize): OwnedU16Buf ! IdnaError {
        if (length == 0) return OwnedU16Buf.empty();
        const buf = unsafe { bun.default_allocator.alloc(u16, length) } catch return error.OutOfMemory;
        @memset(buf, 0);
        return OwnedU16Buf{ ptr: buf.ptr, len_val: buf.len, cap_val: buf.len };
    }
    fn slice(): []const u16 {
        if (_.len_val == 0) { let empty_u16: [0]u16 = undefined; return empty_u16[0..0]; }
        return unsafe { _.ptr[0.._.len_val] };
    }
    fn sliceMut(*_): []u16 {
        if (_.len_val == 0) { let empty_u16: [0]u16 = undefined; return empty_u16[0..0]; }
        return unsafe { _.ptr[0.._.len_val] };
    }
    ~init() {
        if (_.cap_val > 0) {
            unsafe { bun.default_allocator.free(_.ptr[0.._.cap_val]); }
            _.cap_val = 0;
            _.len_val = 0;
        }
    }
}

/// Owned converted IDNA output with deterministic RAII deallocation.
pub struct ConvertedName {
    buf: OwnedU16Buf,
    errors: u32,
    fn utf16(): []const u16 { return _.buf.slice(); }
    ~init() { _.buf.~init(); }
}

/// The name, and its `UIDNA_ERROR_*` bits.
fn convert(form: icu_idna.Form, name: cu.EncodedSlice): ConvertedName ! IdnaError {
    let owned_input = OwnedU16Buf.empty();
    let utf16_input: []const u16 = undefined;
    switch (name.codeUnits()) {
        .u16 => |u16_slice| { utf16_input = u16_slice; },
        .u8 => |u8_slice| {
            owned_input = OwnedU16Buf.tryZeroed(u8_slice.len)?;
            let dst = owned_input.sliceMut();
            let i: usize = 0;
            while (i < u8_slice.len) : (i += 1) dst[i] = u8_slice[i];
            utf16_input = owned_input.slice();
        },
    }

    let stack_buf: [256]u16 = undefined;
    @memset(stack_buf[0..], 0);
    let heap_buf = OwnedU16Buf.empty();
    let out: []u16 = stack_buf[0..];
    let outcome = icu_idna.convertName(form, utf16_input, out);

    switch (outcome) {
        .needs_room_for => |needed| {
            if (needed > MAX_STRING_BYTES / @sizeOf(u16)) return error.OutOfMemory;
            heap_buf = OwnedU16Buf.tryZeroed(needed)?;
            out = heap_buf.sliceMut();
            outcome = icu_idna.convertName(form, utf16_input, out);
        },
        else => {},
    }

    switch (outcome) {
        .written => |w| {
            if (w.length > out.len) return error.Invalid;
            let result_buf = OwnedU16Buf.tryZeroed(w.length)?;
            if (w.length > 0) @memcpy(result_buf.sliceMut(), out[0..w.length]);
            return ConvertedName{ buf: move result_buf, errors: w.errors };
        },
        .out_of_memory => return error.OutOfMemory,
        .needs_room_for, .failed => return error.Invalid,
    }
}

/// Whether `xn--` is anywhere in `text`, in either case.
@inline pub fn hasPunycodePrefix(text: cu.EncodedSlice): bool {
    const prefix: [4]u8 = [ 'x', 'n', '-', '-' ];
    return text.len >= 4 && text.containsAscii('-') && text.containsIgnoreAsciiCase(4, &prefix);
}

/// As https://github.com/nodejs/node/blob/9f5000e0f2a2^/src/node_i18n.cc
pub fn toAscii(name: cu.EncodedSlice, mode: Mode): ConvertedName ! IdnaError {
    const converted = convert(icu_idna.Form.ascii, name)?;
    if (mode == .default && (converted.errors & ~IGNORED_ERRORS) != 0) return error.Invalid;
    return move converted;
}

/// An invalid label is no failure.
pub fn toUnicode(name: cu.EncodedSlice): ConvertedName ! IdnaError {
    return convert(icu_idna.Form.unicode, name);
}

/// Whether the `xn--` labels of `host` are valid. The URL parser does not decode those of an ASCII host.
pub fn hasValidPunycode(host: cu.EncodedSlice): bool {
    if (!hasPunycodePrefix(host)) return true;
    let verdict = Verdict.unknown;
    if (host.isAscii()) {
        switch (host.codeUnits()) {
            .u8 => |u8_host| { verdict = checkHost(u8, u8_host); },
            .u16 => |u16_host| { verdict = checkHost(u16, u16_host); },
        }
    }
    return switch (verdict) {
        .valid => true,
        .invalid => false,
        .unknown => {
            if (converted := convert(icu_idna.Form.ascii, host) catch null) {
                return (converted.errors & ~IGNORED_ERRORS) == 0;
            }
            return false;
        },
    };
}

/// What ICU would say of an ASCII name, as `icu::UTS46::processLabel` finds it.
enum Verdict { valid, invalid, unknown }

fn checkHost(comptime T: type, host: []const T): Verdict {
    let verdict = Verdict.valid;
    let start: usize = 0;
    let i: usize = 0;
    while (i <= host.len) : (i += 1) {
        if (i == host.len || host[i] == @as(T, '.')) {
            switch (checkLabel(T, host[start..i])) {
                .valid => {},
                .invalid => return Verdict.invalid,
                .unknown => { verdict = Verdict.unknown; },
            }
            start = i + 1;
        }
    }
    return verdict;
}

fn checkLabel(comptime T: type, label: []const T): Verdict {
    const hyphen = @as(T, '-');
    if (label.len < 4) return Verdict.valid;
    const x = @as(u32, label[0]);
    const n = @as(u32, label[1]);
    if ((x | 0x20) != 'x' || (n | 0x20) != 'n' || label[2] != hyphen || label[3] != hyphen) {
        return Verdict.valid;
    }
    const encoded = label[4..];
    // Other ways to write an ASCII label.
    if (encoded.len == 0 || (encoded.len > 1 && encoded[encoded.len - 1] == hyphen)) return Verdict.invalid;
    if (encoded.len > MAX_CODE_POINTS) return Verdict.unknown;

    let decoded_buf: [MAX_CODE_POINTS]u21 = undefined;
    const decoded_len = decodePunycode(T, encoded, decoded_buf[0..]) ?? return Verdict.invalid;
    if (decoded_len == 0) return Verdict.unknown;
    const first = decoded_buf[0];

    let utf16_buf: [MAX_CODE_POINTS * 2]u16 = undefined;
    let utf16_len: usize = 0;
    let depends_on_context = false;
    for (cp of decoded_buf[0..decoded_len]) {
        if (cp == 0xFFFD) return Verdict.invalid;
        if (cp == 0x200C || cp == 0x200D || (cp >= 0x80 && icu_props.isRightToLeftOrArabicNumber(cp))) {
            depends_on_context = true;
        }
        if (cp <= 0xFFFF) {
            utf16_buf[utf16_len] = @intCast(cp);
            utf16_len += 1;
        } else {
            const adj: u32 = @as(u32, cp) - 0x10000;
            utf16_buf[utf16_len] = @intCast(0xD800 + (adj >> 10));
            utf16_buf[utf16_len + 1] = @intCast(0xDC00 + (adj & 0x3FF));
            utf16_len += 2;
        }
    }
    const mapped = icu_idna.isMappedForIdna(utf16_buf[0..utf16_len]) ?? return Verdict.unknown;
    if (!mapped) return Verdict.invalid;
    if (icu_props.isMark(first)) return Verdict.invalid;
    if (depends_on_context) return Verdict.unknown;
    return Verdict.valid;
}

const BASE: u32 = 36;
const T_MIN: u32 = 1;
const T_MAX: u32 = 26;

fn adaptBias(raw_delta: u32, length: u32, is_first: bool): u32 {
    let delta: u32 = if (is_first) raw_delta / 700 else raw_delta / 2;
    delta += delta / length;
    let count: u32 = 0;
    while (delta > (BASE - T_MIN) * T_MAX / 2) {
        delta = delta / (BASE - T_MIN);
        count += BASE;
    }
    return count + (BASE - T_MIN + 1) * delta / (delta + 38);
}
fn digitValue(unit: u32): u32? {
    if (unit > 0xFF) return null;
    const b: u8 = @intCast(unit);
    return switch (b) {
        'a'..='z' => @as(u32, b - 'a'),
        'A'..='Z' => @as(u32, b - 'A'),
        '0'..='9' => @as(u32, b - '0') + 26,
        else => null,
    };
}
fn toUnicodeScalar(value: u32): u21? {
    if (value > 0x10FFFF || (value >= 0xD800 && value <= 0xDFFF)) return null;
    return @intCast(value);
}
fn lastIndexOfHyphen(comptime T: type, slice: []const T): usize? {
    let i = slice.len;
    while (i > 0) {
        i -= 1;
        if (slice[i] == @as(T, '-')) return i;
    }
    return null;
}

/// RFC 3492. It fails where `u_strFromPunycode` does. Each code point takes a unit of `encoded`, at least.
fn decodePunycode(comptime T: type, encoded: []const T, decoded_buf: []u21): usize? {
    const MAX: u32 = @intCast(std.math.maxInt(i32));
    let basic: []const T = encoded[0..0];
    let digits: []const T = encoded;
    if (delim := lastIndexOfHyphen(T, encoded)) {
        if (delim > 0) {
            basic = encoded[0..delim];
            digits = encoded[delim + 1..];
        }
    }
    let decoded_len: usize = 0;
    for (unit of basic) {
        const cp = toUnicodeScalar(@as(u32, unit)) ?? return null;
        decoded_buf[decoded_len] = if (cp >= 'A' && cp <= 'Z') cp + 32 else cp;
        decoded_len += 1;
    }
    let n: u32 = 0x80;
    let i: u32 = 0;
    let bias: u32 = 72;
    let pos: usize = 0;
    while (pos < digits.len) {
        const old_i = i;
        let weight: u32 = 1;
        let k: u32 = BASE;
        while (true) : (k += BASE) {
            if (pos >= digits.len) return null;
            const digit = digitValue(@as(u32, digits[pos])) ?? return null;
            pos += 1;
            if (digit > (MAX - i) / weight) return null;
            i += digit * weight;
            const diff: u32 = if (k > bias) k - bias else 0;
            const threshold: u32 = if (diff < T_MIN) T_MIN else if (diff > T_MAX) T_MAX else diff;
            if (digit < threshold) break;
            if (weight > MAX / (BASE - threshold)) return null;
            weight *= BASE - threshold;
        }
        const count: u32 = @intCast(decoded_len + 1);
        bias = adaptBias(i - old_i, count, old_i == 0);
        const add_val = i / count;
        if (n > std.math.maxInt(u32) - add_val) return null;
        n += add_val;
        i = i % count;
        let moved = toUnicodeScalar(n) ?? return null;
        let idx: usize = @intCast(i);
        while (idx < decoded_len) : (idx += 1) {
            const tmp = decoded_buf[idx];
            decoded_buf[idx] = moved;
            moved = tmp;
        }
        decoded_buf[decoded_len] = moved;
        decoded_len += 1;
        i += 1;
    }
    return decoded_len;
}
