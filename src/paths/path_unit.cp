// Source: bun-v1.5.0 src/paths/path_unit.rs
//! What a path does differently for `u8` (WTF-8) and `u16` (WTF-16).

import std from "std";
import bun from "bun";

const NUL_U8: u8 = 0;
const NUL_U16: u16 = 0;

const SLASH_U16: u16 = '/';
const DOT_U16: u16 = '.';
const COLON_U16: u16 = ':';

const DOT_U8_SLICE: []const u8 = ".";
const DOT_DOT_U8_SLICE: []const u8 = "..";
const UNC_U8_SLICE: []const u8 = "UNC";

const DOT_U16_BUF: [1]u16 = [DOT_U16];
const DOT_DOT_U16_BUF: [2]u16 = [DOT_U16, DOT_U16];
const UNC_U16_BUF: [3]u16 = ['U', 'N', 'C'];

/// `PathUnit` specialization for `u8` (WTF-8) code units.
pub struct PathUnitU8 {
    static const ZSlice = [:0]const u8;
    static const PATH_MAX: usize = bun.MAX_PATH_BYTES;
    static const NUL: *const u8! = &NUL_U8;
    static const IS_U16: bool = false;
    static const DOT: []const u8 = DOT_U8_SLICE;
    static const DOT_DOT: []const u8 = DOT_DOT_U8_SLICE;
    static const UNC: []const u8 = UNC_U8_SLICE;

    static fn fromU8(c: u8): u8 { return c; }
    static fn eqAscii(unit: u8, c: u8): bool { return unit == c; }
    static fn toAsciiUpper(unit: u8): u8 {
        return if (unit >= 'a' && unit <= 'z') unit - 32 else unit;
    }

    /// SAFETY: `ptr[0..=len]` is readable and `ptr[len]` is NUL.
    static fn zsliceFromRaw(ptr: [*]const u8!, len: usize): [:0]const u8 {
        unsafe {
            std.debug.assert(ptr[len] == 0);
            return ptr[0..len :0];
        }
    }

    /// Upper bound on the converted length. Exact if there is nothing to transcode.
    static fn maxLenFor(comptime C: type, src: []const C): usize {
        if (C == u8) return src.len;
        if (C == u16) return 3 * src.len;
        @compileError("PathUnitU8.maxLenFor expects u8 or u16");
    }

    /// `dst` is at least `maxLenFor(C, src)` long. Returns the number of units written.
    static fn copyOrTranscode(comptime C: type, src: []const C, dst: []u8): usize {
        if (C == u8) {
            if (src.len > 0) @memcpy(dst[0..src.len], src);
            return src.len;
        }
        if (C == u16) {
            const res = bun.strings.convertUTF16toUTF8InBuffer(dst, src);
            return res.written;
        }
        @compileError("PathUnitU8.copyOrTranscode expects u8 or u16");
    }

    /// The length of a leading `X:`. Win32 accepts any UTF-16 unit for `X`, not only a letter.
    static fn driveLen(path: []const u8): usize {
        if (path.len >= 2 && path[1] == ':') return 2;
        if (path.len >= 3 && path[0] >= 0xC2 && path[0] <= 0xDF && path[1] >= 0x80 && path[1] <= 0xBF && path[2] == ':') return 3;
        if (path.len >= 4 && path[3] == ':' && path[2] >= 0x80 && path[2] <= 0xBF &&
            ((path[0] == 0xE0 && path[1] >= 0xA0 && path[1] <= 0xBF) ||
             (path[0] >= 0xE1 && path[0] <= 0xEF && path[1] >= 0x80 && path[1] <= 0xBF))) return 4;
        return 0;
    }

    static fn indexOfUntidySlash(path: []const u8): usize? { return indexOfUntidySlashImpl(u8, path); }
    static fn lastIndexOfSlash(path: []const u8): usize? { return std.mem.lastIndexOfScalar(u8, path, '/'); }

    static fn countSlashes(path: []const u8): usize {
        let count: usize = 0;
        for (unit of path) { if (unit == '/') count += 1; }
        return count;
    }

    static fn commonPrefixLength(a: []const u8, b: []const u8): usize {
        const limit = @min(a.len, b.len);
        let i: usize = 0;
        while (i < limit && a[i] == b[i]) : (i += 1) {}
        return i;
    }
}

/// `PathUnit` specialization for `u16` (WTF-16) code units.
pub struct PathUnitU16 {
    static const ZSlice = [:0]const u16;
    static const PATH_MAX: usize = bun.PATH_MAX_WIDE;
    static const NUL: *const u16! = &NUL_U16;
    static const IS_U16: bool = true;
    static const DOT: []const u16 = DOT_U16_BUF[0..];
    static const DOT_DOT: []const u16 = DOT_DOT_U16_BUF[0..];
    static const UNC: []const u16 = UNC_U16_BUF[0..];

    static fn fromU8(c: u8): u16 { return c as u16; }
    static fn eqAscii(unit: u16, c: u8): bool { return unit == (c as u16); }
    static fn toAsciiUpper(unit: u16): u16 {
        return if (unit >= 'a' && unit <= 'z') unit - 32 else unit;
    }

    /// SAFETY: `ptr[0..=len]` is readable and `ptr[len]` is NUL.
    static fn zsliceFromRaw(ptr: [*]const u16!, len: usize): [:0]const u16 {
        unsafe {
            std.debug.assert(ptr[len] == 0);
            return ptr[0..len :0];
        }
    }

    /// Upper bound on the converted length. Exact if there is nothing to transcode.
    static fn maxLenFor(comptime C: type, src: []const C): usize {
        return src.len;
    }

    /// `dst` is at least `maxLenFor(C, src)` long. Returns the number of units written.
    static fn copyOrTranscode(comptime C: type, src: []const C, dst: []u16): usize {
        if (C == u8) {
            const res = bun.strings.convertUTF8toUTF16InBuffer(dst, src);
            return res.len;
        }
        if (C == u16) {
            if (src.len > 0) @memcpy(dst[0..src.len], src);
            return src.len;
        }
        @compileError("PathUnitU16.copyOrTranscode expects u8 or u16");
    }

    /// The length of a leading `X:`.
    static fn driveLen(path: []const u16): usize {
        if (path.len >= 2 && path[1] == COLON_U16) return 2;
        return 0;
    }

    static fn indexOfUntidySlash(path: []const u16): usize? { return indexOfUntidySlashImpl(u16, path); }
    static fn lastIndexOfSlash(path: []const u16): usize? { return std.mem.lastIndexOfScalar(u16, path, SLASH_U16); }

    static fn countSlashes(path: []const u16): usize {
        let count: usize = 0;
        for (unit of path) { if (unit == SLASH_U16) count += 1; }
        return count;
    }

    static fn commonPrefixLength(a: []const u16, b: []const u16): usize {
        const limit = @min(a.len, b.len);
        let i: usize = 0;
        while (i < limit && a[i] == b[i]) : (i += 1) {}
        return i;
    }
}

/// Comptime selector for `PathUnit` (`u8` or `u16`).
pub fn PathUnit(comptime U: type): type {
    if (U == u8) return PathUnitU8;
    if (U == u16) return PathUnitU16;
    @compileError("PathUnit only supports u8 and u16");
}

fn isUntidyAt(comptime U: type, path: []const U, at: usize): bool {
    const slash = PathUnit(U).fromU8('/');
    const dot = PathUnit(U).fromU8('.');
    if (path[at] != slash) return false;
    const rem = path.len - (at + 1);
    if (rem == 0) return false;
    const next = path[at + 1];
    if (next == slash) return true;
    if (next != dot) return false;
    if (rem == 1) return true;
    const third = path[at + 2];
    if (third == slash) return true;
    if (third != dot) return false;
    return rem == 2 || path[at + 3] == slash;
}

fn hasSuspectBlock(comptime U: type, block: []const U): bool {
    const slash = PathUnit(U).fromU8('/');
    const one = PathUnit(U).fromU8(1);
    // `&` and `|` let this be vectorized. `.` is `/` without its lowest bit.
    let found_any = false;
    let at: usize = 0;
    while (at < 16) : (at += 1) {
        const suspect = (block[at] == slash) && ((block[at + 1] | one) == slash);
        found_any = found_any || suspect;
    }
    return found_any;
}

fn indexOfUntidySlashImpl(comptime U: type, path: []const U): usize? {
    const BLOCK: usize = 16;
    let start: usize = 0;
    while (start + BLOCK + 1 <= path.len) : (start += BLOCK) {
        if (hasSuspectBlock(U, path[start..start + BLOCK + 1])) {
            let at = start;
            while (at < start + BLOCK) : (at += 1) {
                if (isUntidyAt(U, path, at)) return at;
            }
        }
    }
    // Overlaps the block before it, in place of a scalar loop.
    if (path.len >= BLOCK + 1 && !hasSuspectBlock(U, path[path.len - (BLOCK + 1)..])) {
        return null;
    }
    let at = start;
    while (at < path.len) : (at += 1) {
        if (isUntidyAt(U, path, at)) return at;
    }
    return null;
}
