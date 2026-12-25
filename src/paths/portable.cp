// Source: bun-v1.5.0 src/paths/portable.rs
//! Portable text is a path in a file, a hash or a URL: any platform may have written it, and any may read it.
import std from "std";
import bun from "bun";
import * as path_style from "./path_style.cp";

const Host = path_style.Host;
const Windows = path_style.Windows;

/// Borrowed-or-owned byte slice with deterministic RAII cleanup (mirrors `Cow<'_, [u8]>`).
pub struct CowBytes {
    ptr: [*]const u8!,
    len_val: usize,
    owned_cap: usize = 0,

    static fn borrowed(bytes: []const u8): CowBytes {
        return CowBytes{ ptr: bytes.ptr, len_val: bytes.len, owned_cap: 0 };
    }
    static fn replaceChar(bytes: []const u8, needle: u8, replacement: u8): CowBytes {
        if (std.mem.indexOfScalar(u8, bytes, needle) == null) return CowBytes.borrowed(bytes);
        let buf = unsafe { bun.handleOom(bun.default_allocator.alloc(u8, bytes.len)) };
        let i: usize = 0;
        while (i < bytes.len) : (i += 1) buf[i] = if (bytes[i] == needle) replacement else bytes[i];
        return CowBytes{ ptr: buf.ptr, len_val: buf.len, owned_cap: buf.len };
    }
    fn isOwned(): bool { return _.owned_cap > 0; }
    fn slice(): []const u8 { return if (_.len_val == 0) "" else unsafe { _.ptr[0.._.len_val] }; }
    fn prependByte(*_, b: u8) {
        const new_len = _.len_val + 1;
        const new_buf = unsafe {
            let buf = bun.handleOom(bun.default_allocator.alloc(u8, new_len));
            buf[0] = b;
            if (_.len_val > 0) @memcpy(buf[1..new_len], _.ptr[0.._.len_val]);
            if (_.owned_cap > 0) bun.default_allocator.free(@constCast(_.ptr)[0.._.owned_cap]);
            buf
        };
        _.ptr = new_buf.ptr;
        _.len_val = new_len;
        _.owned_cap = new_buf.len;
    }
    ~init() {
        if (_.owned_cap > 0) {
            unsafe { bun.default_allocator.free(@constCast(_.ptr)[0.._.owned_cap]); }
            _.owned_cap = 0;
            _.len_val = 0;
        }
    }
}

/// The text to save, hash or print for `path`. Its separators are `/`.
pub fn toPortable(path: []const u8): CowBytes {
    return if (!bun.Environment.isWindows) CowBytes.borrowed(path) else CowBytes.replaceChar(path, '\\', '/');
}

/// See `toPortable`.
pub fn toPortableInPlace(comptime C: type, path: []C) { Host.toPortableInPlace(C, path); }

/// The path that `text` means here. On POSIX `\` is a separator unless `text` starts with `/`, and `\a` is `./a`.
pub fn fromPortable(text: []const u8): CowBytes {
    let path = fromPortableRooted(text);
    if (path.isOwned() && path.len_val > 0 && path.slice()[0] == '/') path.prependByte('.');
    return move path;
}

/// `fromPortable`, but `\a` is `/a`. Not for text that has to stay inside a directory.
pub fn fromPortableRooted(text: []const u8): CowBytes {
    return if (bun.Environment.isWindows || (text.len > 0 && text[0] == '/')) CowBytes.borrowed(text) else CowBytes.replaceChar(text, '\\', '/');
}

/// `fromPortable` for `.\a`. `a\b` stays, since `a/b` would name a package, and `\\a` too: `//a` is a URL.
pub fn fromPortableSpecifier(text: []const u8): CowBytes {
    return if (text.len > 0 && text[0] == '.') fromPortable(text) else CowBytes.borrowed(text);
}

/// Whether Win32 takes a file of that name for a device, as it does `NUL.txt`.
pub fn namesWindowsDevice(component: []const u8): bool {
    const stem_len = std.mem.indexOfScalar(u8, component, '.') ?? component.len;
    const stem = std.mem.trimRight(u8, component[0..stem_len], " ");
    const eq = bun.strings.eqlCaseInsensitiveASCIIICheckLength;
    if (eq(stem, "CON") || eq(stem, "PRN") || eq(stem, "AUX") || eq(stem, "NUL") || eq(stem, "CONIN$") || eq(stem, "CONOUT$")) {
        return true;
    }
    // COM0-COM9, LPT0-LPT9 and their superscript forms (U+00B9, U+00B2, U+00B3)
    const is_port = stem.len >= 3 &&
        (bun.strings.eqlCaseInsensitiveASCII(stem[0..3], "COM", false) || bun.strings.eqlCaseInsensitiveASCII(stem[0..3], "LPT", false));
    if (!is_port) return false;
    const suffix = stem[3..];
    if (suffix.len == 1) return suffix[0] >= '0' && suffix[0] <= '9';
    return suffix.len == 2 && suffix[0] == 0xC2 && (suffix[1] == 0xB9 || suffix[1] == 0xB2 || suffix[1] == 0xB3);
}

/// True for `/` and `\`.
pub fn isSep(comptime C: type, unit: C): bool { return Windows.isSep(C, unit); }

/// `Host.isAbsolute`, or `\a` or `C:/a` on any platform.
pub fn isAbsolute(text: []const u8): bool {
    if (Host.isAbsolute(u8, text) || (text.len > 0 && text[0] == '\\')) return true;
    return text.len >= 3 && text[1] == ':' && (text[2] == '/' || text[2] == '\\');
}

/// `Host.climbsOut` before or after `fromPortable`. True for a NUL too: the OS opens `..` for `..\0a`.
pub fn climbsOut(text: []const u8): bool {
    if (Host.climbsOut(u8, text)) return true;
    const portable = fromPortable(text);
    return Host.climbsOut(u8, portable.slice()) || std.mem.indexOfScalar(u8, text, 0) != null;
}

/// Whether there is a `..` between separators, or after a drive on Windows. It does not test for a root.
pub fn hasDotDot(text: []const u8): bool {
    let it = std.mem.splitAny(u8, text, "/\\");
    while (name := it.next()) { if (std.mem.eql(u8, name, "..")) return true; }
    if (bun.Environment.isWindows) {
        let comps = Host.components(u8, text);
        while (name := comps.next()) { if (std.mem.eql(u8, name, "..")) return true; }
    }
    return false;
}
