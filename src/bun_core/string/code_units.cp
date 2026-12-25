// Source: bun-v1.5.0 src/bun_core/string/code_units.rs
//! What `WTF::StringView` does, for an `EncodedSlice` of Latin-1 or UTF-16.

import std from "std";
import bun from "bun";
import builtin from "builtin";

pub err AllocError { OutOfMemory }

/// Borrowed view of either Latin-1 (`u8`) or UTF-16 (`u16`) code units.
pub union(enum) CodeUnits {
    u8: []const u8,
    u16: []const u16,
}

/// 256-bit ASCII/byte membership set.
pub struct ByteSet {
    bits: [4]u64,
    static fn empty(): ByteSet { return ByteSet{ bits: [ 0, 0, 0, 0 ] }; }
    @inline fn contains(byte: u8): bool { return (_.bits[byte >> 6] & (@as(u64, 1) << @as(u6, @truncate(byte)))) != 0; }
    @inline fn containsAll(units: []const u8): bool {
        for (unit of units) { if (!_.contains(unit)) return false; }
        return true;
    }
}

/// Owned dynamic UTF-8 byte buffer with deterministic RAII cleanup.
pub struct OwnedBytes {
    ptr: [*]u8! = undefined,
    len_val: usize = 0,
    cap_val: usize = 0,
    static fn empty(): OwnedBytes { return OwnedBytes{ ptr: undefined, len_val: 0, cap_val: 0 }; }
    static fn tryWithCapacity(cap: usize): OwnedBytes ! AllocError {
        if (cap == 0) return OwnedBytes.empty();
        if (cap > @as(usize, std.math.maxInt(i32))) return error.OutOfMemory;
        const buf = unsafe { bun.default_allocator.alloc(u8, cap) } catch return error.OutOfMemory;
        return OwnedBytes{ ptr: buf.ptr, len_val: 0, cap_val: buf.len };
    }
    fn slice(): []const u8 {
        if (_.len_val == 0) return "";
        return unsafe { _.ptr[0.._.len_val] };
    }
    fn appendAssumeCapacity(*_, byte: u8) {
        std.debug.assert(_.len_val < _.cap_val);
        unsafe { _.ptr[_.len_val] = byte; }
        _.len_val += 1;
    }
    ~init() {
        if (_.cap_val > 0) {
            unsafe { bun.default_allocator.free(_.ptr[0.._.cap_val]); }
            _.cap_val = 0;
            _.len_val = 0;
        }
    }
}

/// Borrowed or owned UTF-8 representation of an `EncodedSlice`.
pub union(enum) Utf8Bytes {
    borrowed: []const u8,
    owned: OwnedBytes,
    fn asSlice(): []const u8 {
        return switch (_) { .borrowed => |s| s, .owned => |o| o.slice() };
    }
    ~init() {
        switch (_) { .borrowed => {}, .owned => |*o| o.~init() }
    }
}

/// Result of splitting a slice around a delimiter element.
pub struct SplitPair { before: EncodedSlice, after: EncodedSlice }

const native_endian = builtin.cpu.arch.endian();
const EACH: u64 = 0x0101_0101_0101_0101;
const HIGH_BITS: u64 = 0x8080_8080_8080_8080;
const LOW7_BITS: u64 = 0x7f7f_7f7f_7f7f_7f7f;
const CASE_BITS: u64 = 0x2020_2020_2020_2020;

@inline fn toAsciiLowercase(unit: u16): u16 {
    const is_upper: u16 = if ((unit -% @as(u16, 'A')) < 26) 1 else 0;
    return unit | (is_upper << 5);
}

@inline fn readInt(comptime T: type, bytes: []const u8, endian: std.builtin.Endian): T {
    return std.mem.readInt(T, bytes[0..@sizeOf(T)], endian);
}

/// The first four bytes and the last four, in this order.
@inline fn ends(bytes: []const u8): u64? {
    if (bytes.len < 4) return null;
    const first: u64 = readInt(u32, bytes[0..4], .big);
    const last: u64 = readInt(u32, bytes[bytes.len - 4..], .big);
    return (first << 32) | last;
}

/// The bits in which eight bytes differ, but for the case of letters.
@inline fn differenceIgnoringCase(a: u64, b: u64): u64 {
    const lowercase = (a | CASE_BITS) & LOW7_BITS;
    const is_from_a = lowercase +% (EACH * @as(u64, 0x80 - 'a'));
    const is_after_z = lowercase +% (EACH * @as(u64, 0x7f - 'z'));
    const is_letter = is_from_a & ~is_after_z & ~a & HIGH_BITS;
    return (a ^ b) & ~(is_letter >> 2);
}

@inline fn wordHasAsciiUppercase(word: u64): bool {
    const ascii = word & LOW7_BITS;
    const is_from_a = ascii +% (EACH * @as(u64, 0x80 - 'A'));
    const is_after_z = ascii +% (EACH * @as(u64, 0x7f - 'Z'));
    return (is_from_a & ~is_after_z & ~word & HIGH_BITS) != 0;
}

@inline fn latin1HasAsciiUppercase(units: []const u8): bool {
    if (units.len >= 8) {
        let i: usize = 0;
        while (i + 8 <= units.len) : (i += 8) {
            if (wordHasAsciiUppercase(readInt(u64, units[i..i + 8], native_endian))) return true;
        }
        return wordHasAsciiUppercase(readInt(u64, units[units.len - 8..], native_endian));
    }
    if (packed := ends(units)) return wordHasAsciiUppercase(packed);
    for (b of units) {
        if (b >= 'A' && b <= 'Z') return true;
    }
    return false;
}

/// They have the same length.
@inline pub fn bytesEq(a: []const u8, b_in: []const u8): bool {
    const b = b_in[0..a.len];
    if (a.len < 8) {
        if (a.len >= 4) {
            return readInt(u32, a[0..4], native_endian) == readInt(u32, b[0..4], native_endian)
                && readInt(u32, a[a.len - 4..], native_endian) == readInt(u32, b[b.len - 4..], native_endian);
        }
        if (a.len >= 2) {
            return readInt(u16, a[0..2], native_endian) == readInt(u16, b[0..2], native_endian)
                && readInt(u16, a[a.len - 2..], native_endian) == readInt(u16, b[b.len - 2..], native_endian);
        }
        return a.len == 0 || a[0] == b[0];
    }
    if (a.len >= 16) {
        if (!std.mem.eql(u8, a[0..16], b[0..16]) || !std.mem.eql(u8, a[a.len - 16..], b[b.len - 16..])) return false;
        return a.len <= 32 || a.ptr == b.ptr || std.mem.eql(u8, a, b);
    }
    return readInt(u64, a[0..8], native_endian) == readInt(u64, b[0..8], native_endian)
        && readInt(u64, a[a.len - 8..], native_endian) == readInt(u64, b[b.len - 8..], native_endian);
}

/// The bits in which any of the first and the last eight bytes differ, at the place they have in a byte.
@inline fn differenceOfEnds(a: []const u8, b: []const u8): u64 {
    if (a.len >= 8) {
        return (readInt(u64, a[0..8], native_endian) ^ readInt(u64, b[0..8], native_endian))
            | (readInt(u64, a[a.len - 8..], native_endian) ^ readInt(u64, b[b.len - 8..], native_endian));
    }
    if (a.len >= 4) {
        return @as(u64, readInt(u32, a[0..4], native_endian) ^ readInt(u32, b[0..4], native_endian))
            | @as(u64, readInt(u32, a[a.len - 4..], native_endian) ^ readInt(u32, b[b.len - 4..], native_endian));
    }
    if (a.len >= 2) {
        return @as(u64, readInt(u16, a[0..2], native_endian) ^ readInt(u16, b[0..2], native_endian))
            | @as(u64, readInt(u16, a[a.len - 2..], native_endian) ^ readInt(u16, b[b.len - 2..], native_endian));
    }
    if (a.len == 1) return @as(u64, a[0] ^ b[0]);
    return 0;
}

fn latin1EqIgnoreAsciiCaseSlow(a: []const u8, b: []const u8): bool {
    if (a.len >= 8) {
        if (differenceIgnoringCase(readInt(u64, a[a.len - 8..], native_endian), readInt(u64, b[b.len - 8..], native_endian)) != 0) return false;
        let i: usize = 0;
        while (i + 8 <= a.len) : (i += 8) {
            if (differenceIgnoringCase(readInt(u64, a[i..i + 8], native_endian), readInt(u64, b[i..i + 8], native_endian)) != 0) return false;
        }
        return true;
    }
    if (ea := ends(a)) {
        if (eb := ends(b)) return differenceIgnoringCase(ea, eb) == 0;
    }
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (std.ascii.toLower(a[i]) != std.ascii.toLower(b[i])) return false;
    }
    return true;
}

/// They have the same length.
@inline pub fn latin1EqIgnoreAsciiCase(a: []const u8, b_in: []const u8): bool {
    const b = b_in[0..a.len];
    const diff = differenceOfEnds(a, b);
    if ((diff & ~CASE_BITS) != 0) return false;
    if (diff == 0 && a.len <= 16) return true;
    return latin1EqIgnoreAsciiCaseSlow(a, b);
}

/// As `std.mem.order(u8, a, b)`, without a call for short slices.
@inline pub fn cmpShort(a: []const u8, b: []const u8): std.math.Order {
    const common = if (a.len < b.len) a.len else b.len;
    const x = a[0..common];
    const y = b[0..common];
    let order = std.math.Order.eq;
    if (common >= 8) {
        let i: usize = 0;
        let found = false;
        while (i + 8 <= common) : (i += 8) {
            const wx = readInt(u64, x[i..i + 8], .big);
            const wy = readInt(u64, y[i..i + 8], .big);
            if (wx != wy) {
                order = std.math.order(wx, wy);
                found = true;
                break;
            }
        }
        if (!found) order = std.math.order(readInt(u64, x[common - 8..], .big), readInt(u64, y[common - 8..], .big));
    } else if (ex := ends(x)) {
        if (ey := ends(y)) order = std.math.order(ex, ey);
    } else {
        let i: usize = 0;
        while (i < common) : (i += 1) {
            if (x[i] != y[i]) {
                order = std.math.order(x[i], y[i]);
                break;
            }
        }
    }
    if (order != .eq) return order;
    return std.math.order(a.len, b.len);
}

/// The lowest bit that is set is in the lowest byte that is `character`.
@inline fn findInChunk(chunk: u64, character: u8): u64 {
    const zero_where_equal = chunk ^ (EACH * @as(u64, character));
    return (zero_where_equal -% EACH) & ~zero_where_equal & HIGH_BITS;
}

@inline fn indexInChunk(comptime T: type, chunk: []const T, unit: T): usize? {
    let found: u16 = 0;
    let at: usize = 0;
    while (at < 16) : (at += 1) {
        if (chunk[at] == unit) found |= @as(u16, 1) << @as(u4, @intCast(at));
    }
    if (found != 0) return @as(usize, @ctz(found));
    return null;
}

fn utf16NearIndexOf(units: []const u16, unit: u16): usize? {
    const limit = if (units.len < 4) units.len else 4;
    let i: usize = 0;
    while (i < limit) : (i += 1) {
        if (units[i] == unit) return i;
    }
    return utf16IndexOf(units, unit);
}

fn utf16IndexOf(units: []const u16, unit: u16): usize? {
    const near_len = if (units.len < 64) units.len else 64;
    const near = units[0..near_len];
    if (near.len < 16) {
        let i: usize = 0;
        while (i < near.len) : (i += 1) {
            if (near[i] == unit) return i;
        }
        return null;
    }
    let start: usize = 0;
    while (start + 16 <= near.len) : (start += 16) {
        if (idx := indexInChunk(u16, near[start..start + 16], unit)) return start + idx;
    }
    if (idx := indexInChunk(u16, near[near.len - 16..], unit)) return (near.len - 16) + idx;
    if (idx := std.mem.indexOfScalar(u16, units[near_len..], unit)) return near_len + idx;
    return null;
}

/// Copies what `text` has before `stop`, and returns its length.
/// `to` is no shorter than `text`, and is overwritten past the copy.
@inline pub fn copyReplacingUntil(comptime OLD: u8, comptime NEW: u8, text: []const u8, stop: u8, to: []u8): usize {
    let length: usize = 0;
    while (length + 16 <= text.len) {
        let j: usize = 0;
        while (j < 16) : (j += 1) {
            const b = text[length + j];
            to[length + j] = if (b == OLD) NEW else b;
        }
        if (idx := indexInChunk(u8, text[length..length + 16], stop)) return length + idx;
        length += 16;
    }
    while (length < text.len) : (length += 1) {
        const b = text[length];
        if (b == stop) break;
        to[length] = if (b == OLD) NEW else b;
    }
    return length;
}

@inline fn indexInWord(bytes: []const u8, character: u8): usize? {
    const found = findInChunk(readInt(u64, bytes, .little), character);
    if (found != 0) return @as(usize, @ctz(found)) / 8;
    return null;
}

/// It is none of the first eight `units`.
fn latin1IndexAfterEight(units: []const u8, character: u8): usize? {
    if (units.len >= 24) {
        if (idx := indexInChunk(u8, units[8..24], character)) return 8 + idx;
        return std.mem.indexOfScalarPos(u8, units, 24, character);
    }
    if (units.len >= 16) {
        if (idx := indexInChunk(u8, units[units.len - 16..], character)) return (units.len - 16) + idx;
        return null;
    }
    if (units.len >= 8) {
        if (idx := indexInWord(units[units.len - 8..], character)) return (units.len - 8) + idx;
    }
    return null;
}

/// For a loop over many short parts, each of which would pay for a call.
@inline fn nearIndexOf(units: []const u8, character: u8): usize? {
    if (units.len < 8) return std.mem.indexOfScalar(u8, units, character);
    if (idx := indexInWord(units[0..8], character)) return idx;
    return latin1IndexAfterEight(units, character);
}

@inline fn shortLatin1Contains(units: []const u8, character: u8): bool {
    if (units.len >= 8) {
        if (findInChunk(readInt(u64, units[units.len - 8..], native_endian), character) != 0) return true;
        let i: usize = 0;
        while (i + 8 <= units.len) : (i += 8) {
            if (findInChunk(readInt(u64, units[i..i + 8], native_endian), character) != 0) return true;
        }
        return false;
    }
    if (packed := ends(units)) return findInChunk(packed, character) != 0;
    return std.mem.indexOfScalar(u8, units, character) != null;
}

@inline fn trimUnits(comptime T: type, input: []const T, predicate: fn (u16) bool): []const T {
    let start: usize = 0;
    let end: usize = input.len;
    while (start < end && predicate(@as(u16, input[start]))) start += 1;
    while (end > start && predicate(@as(u16, input[end - 1]))) end -= 1;
    return input[start..end];
}

fn isAllAscii(units: []const u8): bool {
    let acc: u8 = 0;
    for (b of units) acc |= b;
    return acc < 0x80;
}

/// Iterator returned by `EncodedSlice.splitAscii`.
pub struct SplitAsciiIter {
    rest: EncodedSlice?,
    separator: u8,

    fn next(*_): EncodedSlice? {
        const all = _.rest ?? return null;
        _.rest = null;
        if (pair := all.splitOnceAscii(_.separator)) {
            _.rest = pair.after;
            return pair.before;
        }
        return all;
    }
}

/// Iterator returned by `EncodedSlice.nonEmptyParts`.
pub struct NonEmptyPartsIter {
    rest: EncodedSlice,
    separator: u8,

    fn next(*_): EncodedSlice? {
        let start: usize = 0;
        while (start < _.rest.len) {
            const unit = _.rest.get(start) ?? break;
            if (unit != @as(u16, _.separator)) break;
            start += 1;
        }
        const all = _.rest.substring(start);
        if (all.len == 0) {
            _.rest = EncodedSlice.empty();
            return null;
        }
        if (pair := all.splitOnceAscii(_.separator)) {
            _.rest = pair.after;
            return pair.before;
        }
        _.rest = EncodedSlice.empty();
        return all;
    }
}

/// Borrowed slice of either Latin-1 (`u8`) or UTF-16 (`u16`) code units.
pub struct EncodedSlice {
    ptr: [*]const u8!,
    len: usize,
    is_16bit: bool,
    static fn empty(): EncodedSlice {
        const s: []const u8 = "";
        return EncodedSlice{ ptr: s.ptr, len: 0, is_16bit: false };
    }
    static fn latin1(units: []const u8): EncodedSlice { return EncodedSlice{ ptr: units.ptr, len: units.len, is_16bit: false }; }
    static fn utf16(units: []const u16): EncodedSlice { return EncodedSlice{ ptr: unsafe { @ptrCast(units.ptr) }, len: units.len, is_16bit: true }; }
    @inline fn slice(): []const u8 { std.debug.assert(!_.is_16bit); return unsafe { _.ptr[0.._.len] }; }
    @inline fn utf16Slice(): []const u16 {
        std.debug.assert(_.is_16bit);
        const p: [*]const u16! = unsafe { @ptrCast(@alignCast(_.ptr)) };
        return unsafe { p[0.._.len] };
    }
    @inline fn taggedPtr(): usize { return unsafe { @intFromPtr(_.ptr) } | (if (_.is_16bit) @as(usize, 1) else @as(usize, 0)); }
    @inline fn substring(start: usize): EncodedSlice {
        const s = if (start < _.len) start else _.len;
        if (_.is_16bit) return EncodedSlice.utf16(_.utf16Slice()[s..]);
        return EncodedSlice.latin1(_.slice()[s..]);
    }
    @inline fn trunc(new_len: usize): EncodedSlice {
        const n = if (new_len < _.len) new_len else _.len;
        if (_.is_16bit) return EncodedSlice.utf16(_.utf16Slice()[0..n]);
        return EncodedSlice.latin1(_.slice()[0..n]);
    }
    @inline fn codeUnits(): CodeUnits {
        if (_.is_16bit) return CodeUnits{ u16: _.utf16Slice() };
        return CodeUnits{ u8: _.slice() };
    }
    @inline fn get(index: usize): u16? {
        if (index >= _.len) return null;
        return switch (_.codeUnits()) { .u8 => |units| @as(u16, units[index]), .u16 => |units| units[index] };
    }
    @inline fn indexOfAscii(character: u8): usize? {
        return switch (_.codeUnits()) {
            .u8 => |units| std.mem.indexOfScalar(u8, units, character),
            .u16 => |units| utf16IndexOf(units, @as(u16, character)),
        };
    }
    @inline fn containsAscii(character: u8): bool {
        if (_.len > 32) return _.indexOfAscii(character) != null;
        return switch (_.codeUnits()) {
            .u8 => |units| shortLatin1Contains(units, character),
            .u16 => |units| {
                let found = false;
                const target: u16 = character;
                for (unit of units) { if (unit == target) found = true; }
                return found;
            },
        };
    }
    fn lastIndexOfAscii(character: u8): usize? {
        return switch (_.codeUnits()) {
            .u8 => |units| std.mem.lastIndexOfScalar(u8, units, character),
            .u16 => |units| std.mem.lastIndexOfScalar(u16, units, @as(u16, character)),
        };
    }
    /// What comes before and after the first `separator`.
    @inline fn splitOnceAscii(separator: u8): SplitPair? {
        return switch (_.codeUnits()) {
            .u8 => |units| {
                const idx = nearIndexOf(units, separator) ?? return null;
                return SplitPair{ before: EncodedSlice.latin1(units[0..idx]), after: EncodedSlice.latin1(units[idx + 1..]) };
            },
            .u16 => |units| {
                const idx = utf16NearIndexOf(units, @as(u16, separator)) ?? return null;
                return SplitPair{ before: EncodedSlice.utf16(units[0..idx]), after: EncodedSlice.utf16(units[idx + 1..]) };
            },
        };
    }
    /// As `split()` of JavaScript.
    @inline fn splitAscii(separator: u8): SplitAsciiIter { return SplitAsciiIter{ rest: _, separator: separator }; }
    /// As `splitAscii`, without what is empty.
    @inline fn nonEmptyParts(separator: u8): NonEmptyPartsIter { return NonEmptyPartsIter{ rest: _, separator: separator }; }
    @inline fn position(predicate: fn (u16) bool): usize? {
        let i: usize = 0;
        while (i < _.len) : (i += 1) { if (predicate(_.get(i) ?? 0)) return i; }
        return null;
    }
    @inline fn all(predicate: fn (u16) bool): bool { return _.countWhile(predicate) == _.len; }
    @inline fn count(predicate: fn (u16) bool): usize {
        let total: usize = 0;
        let i: usize = 0;
        while (i < _.len) : (i += 1) { if (predicate(_.get(i) ?? 0)) total += 1; }
        return total;
    }
    /// How many code units at the start satisfy `predicate`.
    @inline fn countWhile(predicate: fn (u16) bool): usize {
        let i: usize = 0;
        while (i < _.len && predicate(_.get(i) ?? 0)) : (i += 1) {}
        return i;
    }
    @inline fn trimStartMatches(predicate: fn (u16) bool): EncodedSlice { return _.substring(_.countWhile(predicate)); }
    @inline fn trimEndMatches(predicate: fn (u16) bool): EncodedSlice {
        let end = _.len;
        while (end > 0 && predicate(_.get(end - 1) ?? 0)) end -= 1;
        return _.trunc(end);
    }
    @inline fn trimMatches(predicate: fn (u16) bool): EncodedSlice {
        return switch (_.codeUnits()) {
            .u8 => |units| EncodedSlice.latin1(trimUnits(u8, units, predicate)),
            .u16 => |units| EncodedSlice.utf16(trimUnits(u16, units, predicate)),
        };
    }
    @inline fn isMadeOf(set: ByteSet): bool {
        return switch (_.codeUnits()) {
            .u8 => |units| set.containsAll(units),
            .u16 => |units| {
                for (u of units) { if (u > 0xFF || !set.contains(@intCast(u))) return false; }
                return true;
            },
        };
    }
    @inline fn isAscii(): bool {
        return switch (_.codeUnits()) {
            .u8 => |units| isAllAscii(units),
            .u16 => |units| {
                let acc: u16 = 0;
                for (u of units) acc |= u;
                return acc < 0x80;
            },
        };
    }
    /// An unpaired surrogate becomes U+FFFD. Fails for 2 GiB or more, or if there is no memory.
    @inline fn tryToUtf8(): Utf8Bytes ! AllocError {
        switch (_.codeUnits()) {
            .u8 => |ascii_bytes| { if (isAllAscii(ascii_bytes)) return Utf8Bytes{ borrowed: ascii_bytes }; },
            .u16 => {},
        }
        let owned = _.tryConvertToUtf8()?;
        return Utf8Bytes{ owned: move owned };
    }
    fn tryConvertToUtf8(): OwnedBytes ! AllocError {
        switch (_.codeUnits()) {
            .u8 => |u8_units| {
                let utf8_len: usize = 0;
                for (b of u8_units) utf8_len += if (b < 0x80) @as(usize, 1) else @as(usize, 2);
                let out = OwnedBytes.tryWithCapacity(utf8_len)?;
                for (b of u8_units) {
                    if (b < 0x80) { out.appendAssumeCapacity(b); } else {
                        out.appendAssumeCapacity(0xC0 | (b >> 6));
                        out.appendAssumeCapacity(0x80 | (b & 0x3F));
                    }
                }
                return move out;
            },
            .u16 => |u16_units| {
                let utf8_len: usize = 0;
                let i: usize = 0;
                while (i < u16_units.len) : (i += 1) {
                    const u = u16_units[i];
                    if (u < 0x80) { utf8_len += 1; } else if (u < 0x800) { utf8_len += 2; } else if (u >= 0xD800 && u <= 0xDBFF && i + 1 < u16_units.len && u16_units[i + 1] >= 0xDC00 && u16_units[i + 1] <= 0xDFFF) {
                        utf8_len += 4;
                        i += 1;
                    } else { utf8_len += 3; }
                }
                let out = OwnedBytes.tryWithCapacity(utf8_len)?;
                i = 0;
                while (i < u16_units.len) : (i += 1) {
                    const u = u16_units[i];
                    if (u < 0x80) { out.appendAssumeCapacity(@intCast(u)); } else if (u < 0x800) {
                        out.appendAssumeCapacity(@intCast(0xC0 | (u >> 6)));
                        out.appendAssumeCapacity(@intCast(0x80 | (u & 0x3F)));
                    } else if (u >= 0xD800 && u <= 0xDBFF && i + 1 < u16_units.len && u16_units[i + 1] >= 0xDC00 && u16_units[i + 1] <= 0xDFFF) {
                        const cp: u21 = 0x10000 + ((@as(u21, u - 0xD800) << 10) | @as(u21, u16_units[i + 1] - 0xDC00));
                        out.appendAssumeCapacity(@intCast(0xF0 | (cp >> 18)));
                        out.appendAssumeCapacity(@intCast(0x80 | ((cp >> 12) & 0x3F)));
                        out.appendAssumeCapacity(@intCast(0x80 | ((cp >> 6) & 0x3F)));
                        out.appendAssumeCapacity(@intCast(0x80 | (cp & 0x3F)));
                        i += 1;
                    } else if (u >= 0xD800 && u <= 0xDFFF) {
                        out.appendAssumeCapacity(0xEF); out.appendAssumeCapacity(0xBF); out.appendAssumeCapacity(0xBD);
                    } else {
                        out.appendAssumeCapacity(@intCast(0xE0 | (u >> 12)));
                        out.appendAssumeCapacity(@intCast(0x80 | ((u >> 6) & 0x3F)));
                        out.appendAssumeCapacity(@intCast(0x80 | (u & 0x3F)));
                    }
                }
                return move out;
            },
        }
    }
    @inline fn isLatin1(): bool {
        return switch (_.codeUnits()) {
            .u8 => true,
            .u16 => |units| { let acc: u16 = 0; for (u of units) acc |= u; return acc < 0x100; },
        };
    }
    @inline fn hasAsciiUppercase(): bool {
        return switch (_.codeUnits()) {
            .u8 => |units| latin1HasAsciiUppercase(units),
            .u16 => |units| { for (u of units) { if (u >= 'A' && u <= 'Z') return true; } return false; },
        };
    }
    @inline fn eqCodeUnits(other: EncodedSlice): bool { return _.len == other.len && (_.taggedPtr() == other.taggedPtr() || _.eqOfSameLength(other)); }
    @inline fn eqOfSameLength(other: EncodedSlice): bool {
        if (!_.is_16bit && !other.is_16bit) return bytesEq(_.slice(), other.slice());
        return _.wideEqCodeUnits(other);
    }
    fn wideEqCodeUnits(other: EncodedSlice): bool {
        if (_.is_16bit && other.is_16bit) return std.mem.eql(u16, _.utf16Slice(), other.utf16Slice());
        return _.wideEq(other, false);
    }
    @inline fn eqIgnoreAsciiCase(other: EncodedSlice): bool {
        return _.len == other.len && (_.taggedPtr() == other.taggedPtr() || _.eqIgnoreAsciiCaseOfSameLength(other));
    }
    @inline fn eqIgnoreAsciiCaseOfSameLength(other: EncodedSlice): bool {
        if (!_.is_16bit && !other.is_16bit) return latin1EqIgnoreAsciiCase(_.slice(), other.slice());
        return _.wideEq(other, true);
    }
    /// They have the same length.
    fn wideEq(other: EncodedSlice, fold_case: bool): bool {
        let i: usize = 0;
        while (i < _.len) : (i += 1) {
            const a_raw = _.get(i) ?? return false;
            const b_raw = other.get(i) ?? return false;
            const a = if (fold_case) toAsciiLowercase(a_raw) else a_raw;
            const b = if (fold_case) toAsciiLowercase(b_raw) else b_raw;
            if (a != b) return false;
        }
        return true;
    }
    fn hasPrefixIgnoreAsciiCase(prefix: []const u8): bool { return _.trunc(prefix.len).eqIgnoreAsciiCase(EncodedSlice.latin1(prefix)); }
    /// `needle` is in lowercase. It looks at one place after the other.
    @inline fn containsIgnoreAsciiCase(comptime N: usize, needle: *const [N]u8): bool {
        if (N == 0) return true;
        if (_.len < N) return false;
        let i: usize = 0;
        while (i + N <= _.len) : (i += 1) {
            let matched = true;
            let j: usize = 0;
            while (j < N) : (j += 1) {
                const target = needle[j];
                const lower_bit: u16 = if (target >= 'a' && target <= 'z') 0x20 else 0;
                if (((_.get(i + j) ?? 0) | lower_bit) != @as(u16, target)) { matched = false; break; }
            }
            if (matched) return true;
        }
        return false;
    }
    /// As `<` on the strings of JavaScript.
    @inline fn cmpCodeUnits(other: EncodedSlice): std.math.Order {
        if (!_.is_16bit && !other.is_16bit) return cmpShort(_.slice(), other.slice());
        return _.wideCmp(other);
    }
    fn wideCmp(other: EncodedSlice): std.math.Order {
        const common = if (_.len < other.len) _.len else other.len;
        let i: usize = 0;
        while (i < common) : (i += 1) {
            const a = _.get(i) ?? 0;
            const b = other.get(i) ?? 0;
            if (a != b) return std.math.order(a, b);
        }
        return std.math.order(_.len, other.len);
    }
}
