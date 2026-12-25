// Source: bun-v1.5.0 src/node_path/tidy.rs | Eco: standalone
// `path.posix` for 8-bit characters.

const SLASH: u8 = '/';
const DOT: u8 = '.';

pub struct PathRange {
    start: usize,
    end: usize,

    @inline fn len(): usize { return _.end - _.start; }
}

pub struct ParsedPosixLatin1 {
    root: PathRange,
    dir: PathRange,
    base: PathRange,
    ext: PathRange,
    name: PathRange,
}

pub struct RelativePosixLatin1 {
    ups: usize,
    rest: usize,
}

pub union(enum) DirnameResult {
    prefix: usize,
    literal: []const u8,
}

/// Fast ASCII check for a path or a part of one.
@inline pub fn isAscii(text: []const u8): bool {
    const HIGHEST_64: u64 = ((0x80808080 as u64) << 32) | @as(u64, 0x80808080);
    const HIGHEST_32: u32 = 0x80808080;
    const len = text.len;
    if (len >= 16) {
        let seen: u64 = std.mem.readInt(u64, text[len - 16 ..][0..8], .little) |
            std.mem.readInt(u64, text[len - 8 ..][0..8], .little);
        let at: usize = 0;
        while (at + 16 < len) : (at += 16) {
            seen |= std.mem.readInt(u64, text[at..][0..8], .little) |
                std.mem.readInt(u64, text[at + 8 ..][0..8], .little);
        }
        return (seen & HIGHEST_64) == 0;
    }
    if (len >= 8) {
        const first = std.mem.readInt(u64, text[0..8], .little);
        const last = std.mem.readInt(u64, text[len - 8 ..][0..8], .little);
        return ((first | last) & HIGHEST_64) == 0;
    }
    if (len >= 4) {
        const first = std.mem.readInt(u32, text[0..4], .little);
        const last = std.mem.readInt(u32, text[len - 4 ..][0..4], .little);
        return ((first | last) & HIGHEST_32) == 0;
    }
    return len == 0 || (text[0] | text[len / 2] | text[len - 1]) < 0x80;
}

/// Whether the part of `path` that starts at `start` is "." or "..".
@inline fn isDotsAt(path: []const u8, start: usize): bool {
    const rem = path[start..];
    if (rem.len == 0 || rem[0] != DOT) return false;
    if (rem.len == 1 || rem[1] == SLASH) return true;
    return rem[1] == DOT && (rem.len == 2 || rem[2] == SLASH);
}

fn indexOfUntidySlashOrNonAscii(path: []const u8): usize? {
    let i: usize = 0;
    while (i < path.len) : (i += 1) {
        const b = path[i];
        if (b >= 0x80) return i;
        if (b == SLASH && i + 1 < path.len) {
            const nxt = path[i + 1];
            if (nxt == SLASH || (nxt == DOT && isDotsAt(path, i + 1))) return i;
        }
    }
    return null;
}

fn indexOfUntidySlash(path: []const u8): usize? {
    let i: usize = 0;
    while (i < path.len) : (i += 1) {
        if (path[i] == SLASH && i + 1 < path.len) {
            const nxt = path[i + 1];
            if (nxt == SLASH || (nxt == DOT && isDotsAt(path, i + 1))) return i;
        }
    }
    return null;
}

/// Whether every character of `path` is ASCII and no part between two slashes is empty, "." or "..".
@inline pub fn isTidyAsciiPosix(path: []const u8): bool {
    return path.len > 0 && !(path[0] == DOT && isDotsAt(path, 0)) && indexOfUntidySlashOrNonAscii(path) == null;
}

@inline fn endOfTidyParts(path: []const u8, start: usize, limit: usize): usize {
    if (found := indexOfUntidySlash(path[start..limit])) return start + found;
    return limit;
}

@inline fn lastSlash(path: []const u8, end: usize): usize? {
    return std.mem.lastIndexOfScalar(u8, path[0..end], SLASH);
}

@inline fn lastSlashOrDot(path: []const u8, end: usize): usize? {
    let i = end;
    while (i > 0) {
        i -= 1;
        if (path[i] == SLASH || path[i] == DOT) return i;
    }
    return null;
}

@inline fn endWithoutSlashes(path: []const u8, least: usize): usize {
    let end = path.len;
    while (end > least && path[end - 1] == SLASH) : (end -= 1) {}
    return end;
}

fn endsWithDotDot(written: []const u8): bool {
    const n = written.len;
    if (n == 2) return written[0] == DOT && written[1] == DOT;
    return n >= 3 && written[n - 3] == SLASH && written[n - 2] == DOT && written[n - 1] == DOT;
}

fn normalizeStringPosixLatin1(path: []const u8, allow_above_root: bool, to: []u8): usize {
    std.debug.assert(to.len >= path.len);
    const limit = endWithoutSlashes(path, 0);
    let length: usize = 0;
    let at: usize = 0;
    while (at < limit) {
        if (path[at] == SLASH) { at += 1; continue; }
        if (path[at] == DOT) {
            if (at + 1 == limit || path[at + 1] == SLASH) { at += 2; continue; }
            if (path[at + 1] == DOT && (at + 2 == limit || path[at + 2] == SLASH)) {
                at += 3;
                const written = to[0..length];
                if (length != 0 && !endsWithDotDot(written)) {
                    length = lastSlash(written, length) ?? 0;
                } else if (allow_above_root) {
                    if (length != 0) { to[length] = SLASH; length += 1; }
                    to[length] = DOT;
                    to[length + 1] = DOT;
                    length += 2;
                }
                continue;
            }
        }
        const end = endOfTidyParts(path, at, limit);
        if (length != 0) { to[length] = SLASH; length += 1; }
        @memcpy(to[length .. length + (end - at)], path[at..end]);
        length += end - at;
        at = end + 1;
    }
    return length;
}

/// `buffer` has room for two characters more than `path` has.
pub fn normalizePosixLatin1(path: []const u8, buffer: []u8): []const u8 {
    if (path.len == 0) return ".";
    std.debug.assert(buffer.len >= path.len + 2);
    const is_abs = path[0] == SLASH;
    const ends_slash = path[path.len - 1] == SLASH;
    let length = normalizeStringPosixLatin1(path, !is_abs, buffer[1..]);
    if (length == 0) {
        if (is_abs) return "/";
        return if (ends_slash) "./" else ".";
    }
    buffer[0] = SLASH;
    if (ends_slash) { buffer[1 + length] = SLASH; length += 1; }
    const start: usize = if (is_abs) 0 else 1;
    return buffer[start .. 1 + length];
}

/// Resolves one absolute path. `buffer` has room for one character more than `path` has.
pub fn resolveAbsolutePosixLatin1(path: []const u8, buffer: []u8): []const u8 {
    std.debug.assert(path.len > 0 && path[0] == SLASH && buffer.len > path.len);
    const length = normalizeStringPosixLatin1(path, false, buffer[1..]);
    buffer[0] = SLASH;
    return buffer[0 .. 1 + length];
}

pub fn basenamePosixLatin1(path: []const u8): PathRange {
    const end = endWithoutSlashes(path, 0);
    let start: usize = 0;
    if (s := lastSlash(path, end)) start = s + 1;
    return PathRange{ start: start, end: end };
}

pub fn basenameWithoutSuffixPosixLatin1(path: []const u8, suffix: []const u8): PathRange {
    std.debug.assert(suffix.len > 0 && suffix.len <= path.len);
    if (std.mem.eql(u8, suffix, path)) return PathRange{ start: 0, end: 0 };
    const name = basenamePosixLatin1(path);
    if (name.len() < suffix.len) {
        if (std.mem.endsWith(u8, suffix, path[name.start..name.end])) return PathRange{ start: name.start, end: path.len };
        return name;
    }
    if (name.len() > suffix.len && std.mem.endsWith(u8, path[0..name.end], suffix)) {
        return PathRange{ start: name.start, end: name.end - suffix.len };
    }
    return name;
}

pub fn dirnamePosixLatin1(path: []const u8): DirnameResult {
    if (path.len == 0) return DirnameResult{ literal: "." };
    if (end := lastSlash(path, endWithoutSlashes(path, 1))) {
        if (end == 0) return DirnameResult{ literal: "/" };
        if (end == 1 && path[0] == SLASH) return DirnameResult{ literal: "//" };
        return DirnameResult{ prefix: end };
    }
    return DirnameResult{ literal: "." };
}

pub fn extnamePosixLatin1(path: []const u8): PathRange {
    const end = endWithoutSlashes(path, 0);
    const dot = lastSlashOrDot(path, end) ?? return PathRange{ start: 0, end: 0 };
    if (path[dot] == SLASH || dot == 0 || path[dot - 1] == SLASH) return PathRange{ start: 0, end: 0 };
    if (dot + 1 == end && path[dot - 1] == DOT && (dot == 1 || path[dot - 2] == SLASH)) return PathRange{ start: 0, end: 0 };
    return PathRange{ start: dot, end: end };
}

pub fn parsePosixLatin1(path: []const u8): ParsedPosixLatin1 {
    const root: usize = if (path.len > 0 && path[0] == SLASH) 1 else 0;
    const end = endWithoutSlashes(path, root);
    let slash: usize? = null;
    if (s := lastSlash(path, end)) { if (s >= root) slash = s; }
    let start: usize = root;
    let start_part: usize = 0;
    if (s := slash) { start = s + 1; start_part = s + 1; }
    let dot: usize? = null;
    if (d := lastSlashOrDot(path, end)) {
        if (d > start && path[d] == DOT && !(d + 1 == end && d == start_part + 1 && path[start_part] == DOT)) {
            dot = d;
        }
    }
    let ext_range = PathRange{ start: 0, end: 0 };
    if (d := dot) ext_range = PathRange{ start: d, end: end };
    return ParsedPosixLatin1{
        root: PathRange{ start: 0, end: root },
        dir: PathRange{ start: 0, end: slash ?? root },
        base: PathRange{ start: start, end: end },
        ext: ext_range,
        name: PathRange{ start: start, end: dot ?? end },
    };
}

pub fn isResolvedAsciiPosix(path: []const u8): bool {
    return path.len > 0 && path[0] == SLASH && (path[path.len - 1] != SLASH || path.len == 1) && isTidyAsciiPosix(path);
}

fn commonPrefixLength(a: []const u8, b: []const u8): usize {
    const limit = @min(a.len, b.len);
    let i: usize = 0;
    while (i < limit && a[i] == b[i]) : (i += 1) {}
    return i;
}

fn countSlashes(s: []const u8): usize {
    let n: usize = 0;
    for (b of s) { if (b == SLASH) n += 1; }
    return n;
}

pub fn relativePosixLatin1(from_path: []const u8, to_path: []const u8): RelativePosixLatin1 {
    std.debug.assert(isResolvedAsciiPosix(from_path) && isResolvedAsciiPosix(to_path));
    const common = commonPrefixLength(from_path, to_path);
    let left_from: usize? = null;
    let rest: usize = 0;
    let matched = false;
    if (common == from_path.len) {
        if (common == to_path.len) { rest = common; matched = true; }
        else if (to_path[common] == SLASH) { rest = common + 1; matched = true; }
        else if (common == 1) { rest = 1; matched = true; }
    } else if (common == to_path.len) {
        if (from_path[common] == SLASH) { left_from = common + 1; rest = common; matched = true; }
        else if (common == 1) { left_from = 1; rest = 1; matched = true; }
    }
    if (!matched) {
        const slash = lastSlash(from_path, common) ?? 0;
        left_from = slash + 1;
        rest = slash;
    }
    let ups: usize = 0;
    if (s := left_from) ups = 1 + countSlashes(from_path[s..]);
    return RelativePosixLatin1{ ups: ups, rest: rest };
}
