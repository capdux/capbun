// Source: bun-v1.5.0 src/paths/path_style.rs
//! The syntax of each platform. Not exported: other crates get that of the platform they run on.

import std from "std";
import bun from "bun";
import * as path_unit from "./path_unit.cp";

pub enum VolumeKind {
    none,
    /// `C:`
    drive,
    /// `\\server\share`
    unc,
    /// `\\?\C:`, `\\.\pipe`, `\??\UNC\server\share`
    device,
}

/// Half-open index range `[start, end)`.
pub struct SliceRange {
    start: usize,
    end: usize,

    fn isEmpty(): bool {
        return _.start >= _.end;
    }
}

/// Return bundle for `lastComponent`: parsed `Root` plus range of last component.
pub struct LastComponentResult {
    root: Root,
    range: SliceRange,
}

/// The leading part that `..` cannot climb out of.
pub struct Root {
    kind: VolumeKind,
    volume_len: usize,
    /// `volume_len` plus the separator after it, if any.
    len: usize,

    static fn parse(comptime WIN32: bool, comptime C: type, path: []const C): Root {
        if (WIN32) {
            return Root.parseWindows(C, path);
        }
        return Root.withoutVolume(Style(WIN32).hasLeadingSep(C, path));
    }

    static fn withoutVolume(is_absolute: bool): Root {
        return Root{
            kind: .none,
            volume_len: 0,
            len: if (is_absolute) 1 else 0,
        };
    }

    static fn parseWindows(comptime C: type, path: []const C): Root {
        const S = Style(true);
        const Unit = path_unit.PathUnit(C);
        if (!(path.len > 0 && S.isSep(C, path[0]))) {
            const volume_len = Unit.driveLen(path);
            if (volume_len == 0) {
                return Root.withoutVolume(false);
            }
            const has_sep = volume_len < path.len && S.isSep(C, path[volume_len]);
            return Root{
                kind: .drive,
                volume_len: volume_len,
                len: volume_len + (if (has_sep) @as(usize, 1) else @as(usize, 0)),
            };
        }
        if (path.len > 2 && S.isSep(C, path[1]) && !S.isSep(C, path[2])) {
            const is_dot_or_q = Unit.eqAscii(path[2], '.') || Unit.eqAscii(path[2], '?');
            if (is_dot_or_q && (path.len == 3 || S.isSep(C, path[3]))) {
                return Root.parseUncOrDevice(C, path, .device, 3);
            }
            return Root.parseUncOrDevice(C, path, .unc, 2);
        }
        // `\??\` is only recognized with backslashes.
        if (path.len >= 3 && Unit.eqAscii(path[0], '\\') &&
            Unit.eqAscii(path[1], '?') && Unit.eqAscii(path[2], '?') &&
            (path.len == 3 || Unit.eqAscii(path[3], '\\')))
        {
            return Root.parseUncOrDevice(C, path, .device, 3);
        }
        return Root.withoutVolume(true);
    }

    static fn parseUncOrDevice(
        comptime C: type,
        path: []const C,
        kind: VolumeKind,
        prefix_len: usize,
    ): Root {
        @branchHint(.cold);
        const Unit = path_unit.PathUnit(C);
        let comps = Components(true, C).init(path[prefix_len..]);
        let volume_len = prefix_len;
        const first = comps.next();
        if (first != null) {
            volume_len = path.len - comps.rest.len;
        }
        if (kind == .unc) {
            if (comps.next() != null) {
                volume_len = path.len - comps.rest.len;
            }
        } else if (first_comp := first) {
            if (eqIgnoreCaseAndSep(C, first_comp, Unit.UNC)) {
                if (comps.next() != null) {
                    volume_len = path.len - comps.rest.len;
                }
                if (comps.next() != null) {
                    volume_len = path.len - comps.rest.len;
                }
            }
        }
        return Root{
            kind: kind,
            volume_len: volume_len,
            len: volume_len + (if (volume_len < path.len) @as(usize, 1) else @as(usize, 0)),
        };
    }

    fn isAbsolute(): bool {
        return _.len > _.volume_len || _.kind == .unc || _.kind == .device;
    }

    fn isFullyQualified(comptime WIN32: bool): bool {
        return _.isAbsolute() && (!WIN32 || _.kind != .none);
    }

    /// `\\?\` or `\??\`, but not `\\.\`.
    fn hasNtPrefix(comptime C: type, path: []const C): bool {
        const Unit = path_unit.PathUnit(C);
        return _.kind == .device && path.len > 2 && Unit.eqAscii(path[2], '?');
    }
}

pub fn lenWithoutTrailingSep(comptime WIN32: bool, comptime C: type, path: []const C, min_len: usize): usize {
    const S = Style(WIN32);
    let len = path.len;
    while (len > min_len && S.isSep(C, path[len - 1])) {
        len -= 1;
    }
    return len;
}

pub fn lastIndexOfSep(comptime WIN32: bool, comptime C: type, path: []const C): usize? {
    if (WIN32) {
        const S = Style(true);
        let i = path.len;
        while (i > 0) {
            i -= 1;
            if (S.isSep(C, path[i])) return i;
        }
        return null;
    }
    return path_unit.PathUnit(C).lastIndexOfSlash(path);
}

/// The range is empty if `path` has no component after its root.
pub fn lastComponent(comptime WIN32: bool, comptime C: type, path: []const C): LastComponentResult {
    const root = Root.parse(WIN32, C, path);
    const end = lenWithoutTrailingSep(WIN32, C, path, root.len);
    const sep = lastIndexOfSep(WIN32, C, path[root.len..end]);
    let start = root.len;
    if (s := sep) {
        start = root.len + s + 1;
    }
    return LastComponentResult{
        root: root,
        range: SliceRange{ start: start, end: end },
    };
}

pub fn stemLen(comptime C: type, basename: []const C): usize {
    const Unit = path_unit.PathUnit(C);
    const dot_val = Unit.fromU8('.');
    if (dot := std.mem.lastIndexOfScalar(C, basename, dot_val)) {
        if (dot > 0 && !std.mem.eql(C, basename, Unit.DOT_DOT)) {
            return dot;
        }
    }
    return basename.len;
}

fn foldCaseAndSep(comptime C: type, unit: C): C {
    const Unit = path_unit.PathUnit(C);
    if (Unit.eqAscii(unit, '\\')) {
        return Unit.fromU8('/');
    }
    return Unit.toAsciiUpper(unit);
}

pub fn eqIgnoreCaseAndSep(comptime C: type, a: []const C, b: []const C): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (foldCaseAndSep(C, a[i]) != foldCaseAndSep(C, b[i])) return false;
    }
    return true;
}

/// In units, under the style's rules for case and separators.
pub fn commonPathPrefixLen(comptime WIN32: bool, comptime C: type, a: []const C, b: []const C): usize {
    const identical = path_unit.PathUnit(C).commonPrefixLength(a, b);
    if (!WIN32) {
        return identical;
    }
    const limit = @min(a.len, b.len);
    let i = identical;
    while (i < limit && foldCaseAndSep(C, a[i]) == foldCaseAndSep(C, b[i])) : (i += 1) {}
    return i;
}

pub fn eqPath(comptime WIN32: bool, comptime C: type, a: []const C, b: []const C): bool {
    return std.mem.eql(C, a, b) || (WIN32 && eqIgnoreCaseAndSep(C, a, b));
}

/// Double-ended iterator over path components after the root.
pub fn Components(comptime WIN32: bool, comptime C: type): type {
    return struct {
        rest: []const C,

        static fn init(path_after_root: []const C): @This() {
            return @This(){ rest: path_after_root };
        }

        fn next(*_): ([]const C)? {
            const S = Style(WIN32);
            const rest = S.withoutLeadingSep(C, _.rest);
            if (rest.len == 0) return null;
            let split_at = rest.len;
            let i: usize = 0;
            while (i < rest.len) : (i += 1) {
                if (S.isSep(C, rest[i])) {
                    split_at = i;
                    break;
                }
            }
            const component = rest[0..split_at];
            _.rest = rest[split_at..];
            return component;
        }

        fn nextBack(*_): ([]const C)? {
            const rest = _.rest[0..lenWithoutTrailingSep(WIN32, C, _.rest, 0)];
            if (rest.len == 0) return null;
            const sep = lastIndexOfSep(WIN32, C, rest);
            let split_at: usize = 0;
            if (s := sep) {
                split_at = s + 1;
            }
            const component = rest[split_at..];
            _.rest = rest[0..split_at];
            return component;
        }
    };
}

/// Iterator over a path and its ancestors up to the root.
pub fn Ancestors(comptime WIN32: bool, comptime C: type): type {
    return struct {
        path: []const C,
        root: Root,
        next_val: ([]const C)?,

        static fn init(path: []const C): @This() {
            const root = Root.parse(WIN32, C, path);
            let first: ([]const C)? = null;
            if (path.len > 0) {
                const end = lenWithoutTrailingSep(WIN32, C, path, root.len);
                first = path[0..end];
            }
            return @This(){
                path: path,
                root: root,
                next_val: first,
            };
        }

        fn next(*_): ([]const C)? {
            let last: []const C = undefined;
            if (v := _.next_val) {
                last = v;
            } else return null;
            const sep = lastIndexOfSep(WIN32, C, last[_.root.len..]);
            if (s := sep) {
                const end = lenWithoutTrailingSep(WIN32, C, _.path[0.._.root.len + s], _.root.len);
                _.next_val = _.path[0..end];
            } else if (last.len > _.root.len && _.root.isAbsolute()) {
                const end = lenWithoutTrailingSep(WIN32, C, _.path[0.._.root.len], _.root.len);
                _.next_val = _.path[0..end];
            } else {
                _.next_val = null;
            }
            return last;
        }
    };
}

/// Platform-parameterized path syntax operations (`WIN32 = false` for POSIX, `true` for Windows).
pub fn Style(comptime WIN32: bool): type {
    return struct {
        /// `\` is a separator too, there are drives, shares and device prefixes, and ASCII case is ignored.
        static const IS_WIN32: bool = WIN32;
        /// The separator to write.
        static const SEP: u8 = if (WIN32) '\\' else '/';

        static fn isSep(comptime C: type, unit: C): bool {
            const Unit = path_unit.PathUnit(C);
            return Unit.eqAscii(unit, '/') || (WIN32 && Unit.eqAscii(unit, '\\'));
        }

        static fn toPortableInPlace(comptime C: type, path: []C) {
            if (WIN32) {
                const Unit = path_unit.PathUnit(C);
                const backslash = Unit.fromU8('\\');
                const slash = Unit.fromU8('/');
                for (*unit of path) {
                    if (unit.* == backslash) unit.* = slash;
                }
            }
        }

        static fn toNativeInPlace(comptime C: type, path: []C) {
            if (WIN32) {
                const Unit = path_unit.PathUnit(C);
                const slash = Unit.fromU8('/');
                const backslash = Unit.fromU8('\\');
                for (*unit of path) {
                    if (unit.* == slash) unit.* = backslash;
                }
            }
        }

        static fn hasLeadingSep(comptime C: type, path: []const C): bool {
            return path.len > 0 && @This().isSep(C, path[0]);
        }

        static fn hasTrailingSep(comptime C: type, path: []const C): bool {
            return path.len > 0 && @This().isSep(C, path[path.len - 1]);
        }

        static fn withoutLeadingSep(comptime C: type, path: []const C): []const C {
            let p = path;
            while (@This().hasLeadingSep(C, p)) {
                p = p[1..];
            }
            return p;
        }

        static fn withoutLeadingDotSlash(comptime C: type, path: []const C): []const C {
            const Unit = path_unit.PathUnit(C);
            if (path.len >= 2 && Unit.eqAscii(path[0], '.') && @This().isSep(C, path[1])) {
                return path[2..];
            }
            return path;
        }

        static fn withoutTrailingSep(comptime C: type, path: []const C): []const C {
            if (!@This().hasTrailingSep(C, path)) return path;
            const root_info = Root.parse(WIN32, C, path);
            const min_len = if (root_info.kind == .unc) root_info.volume_len else root_info.len;
            return path[0..lenWithoutTrailingSep(WIN32, C, path, min_len)];
        }

        static fn root(comptime C: type, path: []const C): []const C {
            return path[0..Root.parse(WIN32, C, path).len];
        }

        static fn volume(comptime C: type, path: []const C): []const C {
            return path[0..Root.parse(WIN32, C, path).volume_len];
        }

        static fn isAbsolute(comptime C: type, path: []const C): bool {
            return @This().hasLeadingSep(C, path) || (WIN32 && Root.parse(WIN32, C, path).isAbsolute());
        }

        static fn isFullyQualified(comptime C: type, path: []const C): bool {
            return Root.parse(WIN32, C, path).isFullyQualified(WIN32);
        }

        static fn withoutNtPrefix(comptime C: type, path: []const C): []const C {
            if (!WIN32 || !Root.parse(WIN32, C, path).hasNtPrefix(C, path)) {
                return path;
            }
            const inner = @This().withoutLeadingSep(C, path[3..]);
            return if (@This().isAbsolute(C, inner)) inner else path;
        }

        static fn dirname(comptime C: type, path: []const C): ([]const C)? {
            const res = lastComponent(WIN32, C, path);
            if (res.range.start > res.root.len) {
                return path[0..res.range.start - 1];
            } else if (!res.range.isEmpty() && res.root.isAbsolute()) {
                return path[0..res.root.len];
            }
            return null;
        }

        static fn dirnameOrRoot(comptime C: type, path: []const C): []const C {
            return @This().dirname(C, path) ?? @This().root(C, path);
        }

        static fn basename(comptime C: type, path: []const C): []const C {
            const root_info = Root.parse(WIN32, C, path);
            const sliced = if (root_info.kind == .drive) path[root_info.volume_len..] else path;
            let comps = Components(WIN32, C).init(sliced);
            if (last := comps.nextBack()) return last;
            let empty: [0]C = undefined;
            return empty[0..0];
        }

        static fn extension(comptime C: type, path: []const C): []const C {
            const base = @This().basename(C, path);
            return base[stemLen(C, base)..];
        }

        static fn stem(comptime C: type, path: []const C): []const C {
            const base = @This().basename(C, path);
            return base[0..stemLen(C, base)];
        }

        static fn stripPrefix(comptime C: type, path: []const C, dir: []const C): ([]const C)? {
            const root_info = Root.parse(WIN32, C, path);
            if (dir.len == 0) {
                return if (root_info.len == 0) path else null;
            }
            const trimmed_dir = dir[0..lenWithoutTrailingSep(WIN32, C, dir, 0)];
            if (path.len < trimmed_dir.len) return null;
            const start = path[0..trimmed_dir.len];
            const rest = path[trimmed_dir.len..];
            const is_boundary = @This().hasLeadingSep(C, rest) || (rest.len == 0 && trimmed_dir.len > 0);
            if (is_boundary && trimmed_dir.len >= root_info.volume_len && eqPath(WIN32, C, start, trimmed_dir)) {
                return @This().withoutLeadingSep(C, rest);
            }
            return null;
        }

        static fn components(comptime C: type, path: []const C): Components(WIN32, C) {
            return Components(WIN32, C).init(path[Root.parse(WIN32, C, path).len..]);
        }

        static fn ancestors(comptime C: type, path: []const C): Ancestors(WIN32, C) {
            return Ancestors(WIN32, C).init(path);
        }

        static fn climbsOut(comptime C: type, path: []const C): bool {
            const Unit = path_unit.PathUnit(C);
            if (@This().root(C, path).len > 0) return true;
            let depth: usize = 0;
            let comps = @This().components(C, path);
            while (comp := comps.next()) {
                if (comp.len == 1 && Unit.eqAscii(comp[0], '.')) {
                    continue;
                }
                if (std.mem.eql(C, comp, Unit.DOT_DOT)) {
                    if (depth == 0) return true;
                    depth -= 1;
                } else {
                    depth += 1;
                }
            }
            return false;
        }

        static fn commonAncestor(comptime C: type, paths: []const []const C): ([]const C)? {
            if (paths.len == 0) return null;
            let common = paths[0];
            let i: usize = 1;
            while (i < paths.len) : (i += 1) {
                const path = paths[i];
                let anc = @This().ancestors(C, common);
                let found: ([]const C)? = null;
                while (dir := anc.next()) {
                    if (@This().stripPrefix(C, path, dir) != null) {
                        found = dir;
                        break;
                    }
                }
                if (f := found) {
                    common = f;
                } else {
                    return null;
                }
            }
            return common;
        }
    };
}

pub const Posix = Style(false);
pub const Windows = Style(true);
pub const Host = Style(bun.Environment.isWindows);
