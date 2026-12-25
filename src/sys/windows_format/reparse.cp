// Source: bun-v1.5.0 src/sys/windows_format/reparse.rs | Eco: standalone
//! `REPARSE_DATA_BUFFER`: a tag, the data length, two reserved bytes, and the data.

import wtf16 from "./wtf16.cp";

pub const MAXIMUM_REPARSE_DATA_BUFFER_SIZE: usize = 16 * 1024;

const IO_REPARSE_TAG_MOUNT_POINT: u32 = 0xA000_0003;
const IO_REPARSE_TAG_SYMLINK: u32 = 0xA000_000C;
const IO_REPARSE_TAG_LX_SYMLINK: u32 = 0xA000_001D;
const IO_REPARSE_TAG_APPEXECLINK: u32 = 0x8000_001B;

const HEADER_LEN: usize = 8;
// Relative to the data that follows the header.
const SYMLINK_PATH_BUFFER_OFFSET: usize = 12;
const MOUNT_POINT_PATH_BUFFER_OFFSET: usize = 8;
const LX_SYMLINK_VERSION: u32 = 2;

const NT_OBJECT_PREFIX: [8]u8 = ['\\', 0, '?', 0, '?', 0, '\\', 0];
const VERBATIM_PREFIX_U16: [4]u16 = ['\\', '\\', '?', '\\'];

pub fn isLinkTag(tag: u32): bool {
    return tag == IO_REPARSE_TAG_MOUNT_POINT ||
        tag == IO_REPARSE_TAG_SYMLINK ||
        tag == IO_REPARSE_TAG_LX_SYMLINK ||
        tag == IO_REPARSE_TAG_APPEXECLINK;
}

fn isSepByte(b: u8): bool {
    return b == '/' || b == '\\';
}

fn isSepU16(unit: u16): bool {
    return unit == '/' || unit == '\\';
}

fn readU16Le(bytes: []const u8, offset: usize): u16 {
    return @as(u16, bytes[offset]) | (@as(u16, bytes[offset + 1]) << 8);
}

fn readU32Le(bytes: []const u8, offset: usize): u32 {
    return @as(u32, bytes[offset]) |
        (@as(u32, bytes[offset + 1]) << 8) |
        (@as(u32, bytes[offset + 2]) << 16) |
        (@as(u32, bytes[offset + 3]) << 24);
}

fn writeU16Le(out: []u8, offset: usize, value: u16) {
    out[offset] = @intCast(value & 0xFF);
    out[offset + 1] = @intCast((value >> 8) & 0xFF);
}

fn writeU32Le(out: []u8, offset: usize, value: u32) {
    out[offset] = @intCast(value & 0xFF);
    out[offset + 1] = @intCast((value >> 8) & 0xFF);
    out[offset + 2] = @intCast((value >> 16) & 0xFF);
    out[offset + 3] = @intCast((value >> 24) & 0xFF);
}

fn nextUtf16LeCodepoint(bytes: []const u8, idx: *usize): u32 {
    const i = idx.*;
    const u = readU16Le(bytes, i);
    if (u >= 0xD800 && u <= 0xDBFF && i + 3 < bytes.len) {
        const next = readU16Le(bytes, i + 2);
        if (next >= 0xDC00 && next <= 0xDFFF) {
            idx.* = i + 4;
            return 0x10000 + ((@as(u32, u - 0xD800) << 10) | @as(u32, next - 0xDC00));
        }
    }
    idx.* = i + 2;
    return u;
}

fn decodedLenUtf16Le(bytes: []const u8): usize {
    const even_len = bytes.len - (bytes.len & 1);
    let total: usize = 0;
    let i: usize = 0;
    while (i < even_len) {
        let tmp: [4]u8 = [0, 0, 0, 0];
        total += wtf16.encodeWtf8Rune(&tmp, nextUtf16LeCodepoint(bytes[0..even_len], &i));
    }
    return total;
}

fn decodeUtf16Le(bytes: []const u8, buf: []u8): usize? {
    const even_len = bytes.len - (bytes.len & 1);
    let written: usize = 0;
    let i: usize = 0;
    while (i < even_len) {
        let tmp: [4]u8 = [0, 0, 0, 0];
        const seq_len = wtf16.encodeWtf8Rune(&tmp, nextUtf16LeCodepoint(bytes[0..even_len], &i));
        if (written + seq_len > buf.len) return null;
        @memcpy(buf[written .. written + seq_len], tmp[0..seq_len]);
        written += seq_len;
    }
    return written;
}

pub union(enum) LinkTarget {
    utf16: []const u8,
    /// `\server\share`: a UNC path without its first backslash (UTF-16LE bytes).
    unc: []const u8,
    utf8: []const u8,

    /// Length in WTF-8 bytes.
    fn len(): usize {
        return switch (_) {
            .utf16 path => decodedLenUtf16Le(path),
            .unc path => 1 + decodedLenUtf16Le(path),
            .utf8 bytes => bytes.len,
        };
    }

    /// Returns the length written, or `null` if `buf` is too small.
    fn decode(buf: []u8): usize? {
        return switch (_) {
            .utf16 path => decodeUtf16Le(path, buf),
            .unc path => {
                if (buf.len == 0) return null;
                buf[0] = '\\';
                if (n := decodeUtf16Le(path, buf[1..])) {
                    return 1 + n;
                }
                return null;
            },
            .utf8 bytes => {
                if (buf.len < bytes.len) return null;
                @memcpy(buf[0..bytes.len], bytes);
                return bytes.len;
            },
        };
    }
}

fn hasWin32Prefix(path: []const u8): bool {
    if (path.len >= 2 && path[1] == ':') return true;
    if (path.len >= 2 && isSepByte(path[0]) && isSepByte(path[1])) return true;
    if (path.len >= 4 && isSepByte(path[0]) && path[1] == '?' && path[2] == '?' && isSepByte(path[3])) {
        return true;
    }
    return false;
}

fn sliceToNul(bytes: []const u8): []const u8 {
    let i: usize = 0;
    while (i < bytes.len && bytes[i] != 0) : (i += 1) {}
    return bytes[0..i];
}

fn utf16LeToNul(bytes: []const u8): []const u8 {
    const even_len = bytes.len - (bytes.len & 1);
    let i: usize = 0;
    while (i < even_len) : (i += 2) {
        if (bytes[i] == 0 && bytes[i + 1] == 0) return bytes[0..i];
    }
    return bytes[0..even_len];
}

/// `data` starts with `SubstituteNameOffset` and `SubstituteNameLength`.
fn parseSubstituteName(data: []const u8, path_buffer: []const u8): ([]const u8)? {
    if (data.len < 4) return null;
    const offset: usize = readU16Le(data, 0);
    const length: usize = readU16Le(data, 2);
    if (offset > path_buffer.len || length > path_buffer.len - offset) return null;
    return utf16LeToNul(path_buffer[offset .. offset + length]);
}

fn startsWithDriveLetter(name: []const u8): bool {
    if (name.len < 4) return false;
    if (name[1] != 0 || !std.ascii.isAlphabetic(name[0])) return false;
    if (name[2] != ':' || name[3] != 0) return false;
    return name.len == 4 || (name.len >= 6 && name[4] == '\\' && name[5] == 0);
}

fn stripNtObjectPrefix(name: []const u8): ([]const u8)? {
    if (name.len < NT_OBJECT_PREFIX.len) return null;
    if (!std.mem.eql(u8, name[0..NT_OBJECT_PREFIX.len], NT_OBJECT_PREFIX[0..])) return null;
    return name[NT_OBJECT_PREFIX.len..];
}

struct HeaderSplit {
    tag: u32,
    data: []const u8,
}

/// Returns the tag and the data.
fn splitHeader(buffer: []const u8): HeaderSplit? {
    if (buffer.len < HEADER_LEN) return null;
    const tag = readU32Le(buffer, 0);
    const data_len: usize = readU16Le(buffer, 4);
    const rest = buffer[HEADER_LEN..];
    if (data_len > rest.len) return null;
    return HeaderSplit{ tag: tag, data: rest[0..data_len] };
}

/// Whether `buffer` has a symlink or mount point tag but no substitute name.
pub fn isMissingSubstituteName(buffer: []const u8): bool {
    if (buffer.len < 4) return false;
    const tag = readU32Le(buffer, 0);
    let path_offset: usize = 0;
    if (tag == IO_REPARSE_TAG_SYMLINK) {
        path_offset = SYMLINK_PATH_BUFFER_OFFSET;
    } else if (tag == IO_REPARSE_TAG_MOUNT_POINT) {
        path_offset = MOUNT_POINT_PATH_BUFFER_OFFSET;
    } else {
        return false;
    }
    if (h := splitHeader(buffer)) {
        if (h.data.len < path_offset) return true;
        return parseSubstituteName(h.data, h.data[path_offset..]) == null;
    }
    return true;
}

/// `null` if the reparse point is not a link.
pub fn parseLinkTarget(buffer: []const u8): LinkTarget? {
    const h = splitHeader(buffer) ?? return null;
    if (h.tag == IO_REPARSE_TAG_SYMLINK) {
        if (h.data.len < SYMLINK_PATH_BUFFER_OFFSET) return null;
        const name = parseSubstituteName(h.data, h.data[SYMLINK_PATH_BUFFER_OFFSET..]) ?? return null;
        if (after := stripNtObjectPrefix(name)) {
            if (startsWithDriveLetter(after)) {
                return LinkTarget{ utf16: after };
            }
            if (after.len >= 8 &&
                (after[0] == 'U' || after[0] == 'u') && after[1] == 0 &&
                (after[2] == 'N' || after[2] == 'n') && after[3] == 0 &&
                (after[4] == 'C' || after[4] == 'c') && after[5] == 0 &&
                after[6] == '\\' && after[7] == 0)
            {
                return LinkTarget{ unc: after[6..] };
            }
        }
        return LinkTarget{ utf16: name };
    }
    // A mount point whose target is a volume name is a mounted volume, not a link.
    if (h.tag == IO_REPARSE_TAG_MOUNT_POINT) {
        if (h.data.len < MOUNT_POINT_PATH_BUFFER_OFFSET) return null;
        const name = parseSubstituteName(h.data, h.data[MOUNT_POINT_PATH_BUFFER_OFFSET..]) ?? return null;
        const after = stripNtObjectPrefix(name) ?? return null;
        if (!startsWithDriveLetter(after)) return null;
        return LinkTarget{ utf16: after };
    }
    if (h.tag == IO_REPARSE_TAG_APPEXECLINK) {
        if (h.data.len < 4) return null;
        const string_count = readU32Le(h.data, 0);
        if (string_count < 3) return null;
        const raw = h.data[4..];
        const even_len = raw.len - (raw.len & 1);
        const strings = raw[0..even_len];
        const package = utf16LeToNul(strings);
        if (package.len == 0 || package.len + 2 > strings.len) return null;
        const after_pkg = strings[package.len + 2 ..];
        const entry_point = utf16LeToNul(after_pkg);
        if (entry_point.len == 0 || entry_point.len + 2 > after_pkg.len) return null;
        const after_ep = after_pkg[entry_point.len + 2 ..];
        const path = utf16LeToNul(after_ep);
        if (path.len > 4 && startsWithDriveLetter(path)) {
            return LinkTarget{ utf16: path };
        }
        return null;
    }
    if (h.tag == IO_REPARSE_TAG_LX_SYMLINK) {
        if (h.data.len < 4 || readU32Le(h.data, 0) != LX_SYMLINK_VERSION) return null;
        const path = sliceToNul(h.data[4..]);
        if (hasWin32Prefix(path)) return null;
        return LinkTarget{ utf8: path };
    }
    return null;
}

pub err JunctionError {
    RelativeTarget,
    TooLong,
}

/// `target` is `X:\…` or starts with `\\?\`.
pub fn encodeJunction(target: []const u16): wtf16.OwnedBytes ! JunctionError {
    let effective: []const u16 = target;
    if (target.len >= 4 && std.mem.eql(u16, target[0..4], VERBATIM_PREFIX_U16[0..])) {
        effective = target[4..];
    } else if (target.len >= 3 && target[0] < 128 && std.ascii.isAlphabetic(@intCast(target[0])) &&
        target[1] == ':' && isSepU16(target[2]))
    {
        effective = target;
    } else {
        return error.RelativeTarget;
    }

    // Count normalized print_name units (collapsing consecutive separators to '\').
    let norm_units: usize = 0;
    let prev_backslash = false;
    for (unit of effective) {
        if (!isSepU16(unit)) {
            norm_units += 1;
            prev_backslash = false;
        } else if (!prev_backslash) {
            norm_units += 1;
            prev_backslash = true;
        }
    }

    const extra_print_backslash: usize = if (norm_units == 2) 1 else 0;
    const substitute_name_len: usize = NT_OBJECT_PREFIX.len + norm_units * 2;
    const print_name_len: usize = (norm_units + extra_print_backslash) * 2;
    const path_buffer_len: usize = substitute_name_len + 2 + print_name_len + 2;
    const data_len: usize = MOUNT_POINT_PATH_BUFFER_OFFSET + path_buffer_len;
    if (HEADER_LEN + data_len > MAXIMUM_REPARSE_DATA_BUFFER_SIZE) {
        return error.TooLong;
    }

    let out = wtf16.OwnedBytes.init();
    out.allocExact(HEADER_LEN + data_len);
    const dst = out.sliceMut();

    // Header: tag, data_len, reserved, then offset and length of each name.
    writeU32Le(dst, 0, IO_REPARSE_TAG_MOUNT_POINT);
    writeU16Le(dst, 4, @intCast(data_len));
    writeU16Le(dst, 6, 0);
    writeU16Le(dst, 8, 0);
    writeU16Le(dst, 10, @intCast(substitute_name_len));
    writeU16Le(dst, 12, @intCast(substitute_name_len + 2));
    writeU16Le(dst, 14, @intCast(print_name_len));

    let pos: usize = 16;
    @memcpy(dst[pos .. pos + NT_OBJECT_PREFIX.len], NT_OBJECT_PREFIX[0..]);
    pos += NT_OBJECT_PREFIX.len;

    const sub_norm_start = pos;
    prev_backslash = false;
    for (unit of effective) {
        if (!isSepU16(unit)) {
            writeU16Le(dst, pos, unit);
            pos += 2;
            prev_backslash = false;
        } else if (!prev_backslash) {
            writeU16Le(dst, pos, '\\');
            pos += 2;
            prev_backslash = true;
        }
    }
    const sub_norm_end = pos;

    // NUL after substitute_name.
    writeU16Le(dst, pos, 0);
    pos += 2;

    // Copy normalized print_name bytes, append trailing '\' if length == 2 units, then NUL.
    const norm_bytes = sub_norm_end - sub_norm_start;
    @memcpy(dst[pos .. pos + norm_bytes], dst[sub_norm_start..sub_norm_end]);
    pos += norm_bytes;
    if (extra_print_backslash == 1) {
        writeU16Le(dst, pos, '\\');
        pos += 2;
    }
    writeU16Le(dst, pos, 0);

    return move out;
}
