// Source: bun-v1.5.0 src/paths/path_ops.rs
//! In-place push, join, resolve and relative. Generic over unit and style, not over the backend.

import std from "std";
import bun from "bun";
import * as path_unit from "./path_unit.cp";
import * as path_style from "./path_style.cp";

const Root = path_style.Root;
const VolumeKind = path_style.VolumeKind;
const SliceRange = path_style.SliceRange;

/// The most a result can outgrow its inputs: the `./` that `preventNewVolume` inserts.
pub const NORMALIZE_OVERHEAD: usize = 2;
pub const NAMESPACE_OVERHEAD: usize = 6 + NORMALIZE_OVERHEAD;

pub const LONG_PATH_PREFIX: [4]u8 = ['\\', '\\', '?', '\\'];
pub const NT_PATH_PREFIX: [4]u8 = ['\\', '?', '?', '\\'];

/// Result bundle returned by `resolveAndWriteRelative`'s spare-buffer closure.
struct RelativeMetrics {
    dotdots: usize,
    rest_len: usize,
    root: Root,
}

/// A path's buffer during one edit. The capacity is already reserved.
///
/// Ownership & borrowing contract (migrated from Rust `EditBuf<'a, U, S>`):
/// - `data[0..len]` is initialized; `data[len..]` is spare capacity for in-place writes.
/// - Read-only accessors borrow `_`; all mutating operations require exclusive `*_`.
/// - `nulTerminate(move _)` consumes the edit buffer to finalize the trailing NUL sentinel.
pub fn EditBuf(comptime U: type, comptime WIN32: bool): type {
    const Unit = path_unit.PathUnit(U);
    const S = path_style.Style(WIN32);

    return struct {
        /// `data[0..len]` is initialized.
        data: []U,
        len: usize,

        /// SAFETY: `data[0..len]` is initialized and `data.len` has spare capacity for the edit.
        static fn init(data: []U, len: usize): @This() {
            return @This(){
                data: data,
                len: len,
            };
        }

        /// Consumes the edit buffer, writes the trailing NUL, and returns the length without NUL.
        fn nulTerminate(move _): usize {
            _.data[_.len] = Unit.fromU8(0);
            return _.len;
        }

        /// Read-only view over the initialized prefix `data[0..len]`.
        fn asSlice(): []const U {
            return _.data[0.._.len];
        }

        /// Exclusive mutable view over the initialized prefix `data[0..len]`.
        fn asMutSlice(*_): []U {
            return _.data[0.._.len];
        }

        fn truncate(*_, new_len: usize) {
            _.len = @min(_.len, new_len);
        }

        fn pushAscii(*_, ascii: u8) {
            _.data[_.len] = Unit.fromU8(ascii);
            _.len += 1;
        }

        fn extendFromSlice(*_, comptime C: type, units: []const C) {
            _.len += Unit.copyOrTranscode(C, units, _.data[_.len..]);
        }

        /// Lets `f` read the initialized path while appending into the spare capacity.
        fn appendWith(
            *_,
            ctx: auto,
            comptime f: anytype,
        ): RelativeMetrics {
            const path = _.data[0.._.len];
            let appended = @This().init(_.data[_.len..], 0);
            const result = f(ctx, path, *appended);
            _.len += appended.len;
            return result;
        }

        /// Replaces `data[range.start..range.end]` with `with`, shifting the tail in place.
        fn splice(*_, range: SliceRange, with: []const U) {
            std.debug.assert(range.start <= range.end && range.end <= _.len);
            const with_end = range.start + with.len;
            const tail_len = _.len - range.end;
            if (tail_len > 0 && with_end != range.end) {
                if (with_end < range.end) {
                    std.mem.copyForwards(U, _.data[with_end..with_end + tail_len], _.data[range.end.._.len]);
                } else {
                    std.mem.copyBackwards(U, _.data[with_end..with_end + tail_len], _.data[range.end.._.len]);
                }
            }
            if (with.len > 0) {
                @memcpy(_.data[range.start..with_end], with);
            }
            _.len = with_end + tail_len;
        }

        /// Replaces the first `prefix_len` units with `count` repetitions of `../`.
        fn replacePrefixWithDotdots(*_, prefix_len: usize, count: usize) {
            std.debug.assert(prefix_len <= _.len);
            const kept = _.len - prefix_len;
            const target = 3 * count;
            if (kept > 0 && target != prefix_len) {
                if (target < prefix_len) {
                    std.mem.copyForwards(U, _.data[target..target + kept], _.data[prefix_len.._.len]);
                } else {
                    std.mem.copyBackwards(U, _.data[target..target + kept], _.data[prefix_len.._.len]);
                }
            }
            _.len = 0;
            let i: usize = 0;
            while (i < count) : (i += 1) {
                _.pushAscii('.');
                _.pushAscii('.');
                _.pushAscii('/');
            }
            _.len += kept;
        }

        fn pushTrailingSep(*_) {
            if (_.len > 0 && !S.hasTrailingSep(U, _.asSlice())) {
                _.pushAscii(S.SEP);
            }
        }

        fn convertSeps(*_, start: usize) {
            S.toNativeInPlace(U, _.asMutSlice()[start..]);
        }

        /// Inserts `./` if collapsing exposed a volume: `a\..\C:\b` becomes `.\C:\b`.
        /// `\\` gets a third separator.
        fn preventNewVolume(*_, before: Root) {
            if (WIN32 &&
                before.kind == .none &&
                Root.parse(WIN32, U, _.asSlice()).kind != .none)
            {
                @branchHint(.cold);
                const dot = Unit.fromU8('.');
                const sep = Unit.fromU8(S.SEP);
                const cur = _.asSlice();
                if (cur.len >= 2 && S.isSep(U, cur[0]) && S.isSep(U, cur[1])) {
                    const one_sep: [1]U = [sep];
                    _.splice(SliceRange{ start: 2, end: 2 }, one_sep[0..]);
                } else {
                    const dot_sep: [2]U = [dot, sep];
                    _.splice(SliceRange{ start: before.len, end: before.len }, dot_sep[0..]);
                }
            }
        }

        // ── push ──

        fn push(*_, comptime C: type, part: TrimmedPart(C)) {
            if (part.needs_sep) {
                _.pushAscii(S.SEP);
            }
            const start = _.len;
            _.extendFromSlice(C, part.text);
            _.convertSeps(start);
            if (root := part.root_to_preserve) {
                _.preventNewVolume(root);
            }
        }

        fn pushAll(*_, comptime C: type, parts: []const []const C) {
            for (part of parts) {
                const trimmed = TrimmedPart(C).init(WIN32, U, _.asSlice(), part);
                _.push(C, trimmed);
            }
        }

        /// Applies `push` trimming to the text at `start..`. `old_len` is the length before the separator.
        fn trimAppendedPart(*_, old_len: usize, start: usize) {
            const full = _.asSlice();
            const prefix = full[0..old_len];
            const part = full[start..];
            const root = rootToPreserve(WIN32, U, U, prefix, part);
            const kept = trimmedRange(WIN32, U, part, old_len == 0);
            if (kept.isEmpty()) {
                _.truncate(old_len);
                return;
            }
            _.truncate(start + kept.end);
            if (kept.start > 0) {
                let empty: [0]U = undefined;
                _.splice(SliceRange{ start: start, end: start + kept.start }, empty[0..0]);
            }
            _.convertSeps(start);
            if (r := root) {
                _.preventNewVolume(r);
            }
        }

        // ── normalize, join ──

        /// First step of normalizing. Leaves `/` as the separator, none at the end, and returns the new root.
        fn normalizeToSlashes(*_, root_in: Root): Root {
            let root = root_in;
            const path = _.asMutSlice();
            const components_start = root.len;
            if (WIN32) {
                S.toPortableInPlace(U, path);
                if (root.kind == .drive) {
                    path[0] = Unit.toAsciiUpper(path[0]);
                } else if (root.kind == .unc || root.kind == .device) {
                    root = collapseVolumeSeps(U, path, root);
                }
            }
            const new_len = normalizeComponents(U, path, components_start, root.len, !root.isAbsolute());
            _.truncate(new_len);
            return root;
        }

        fn finishNormalize(*_, root: Root, trailing_sep: bool) {
            if (_.len == root.len && !root.isAbsolute()) {
                _.pushAscii('.');
            }
            const needs_sep = if (_.len > root.len)
                trailing_sep
            else
                (root.kind == .unc && root.len == root.volume_len);
            if (needs_sep) {
                _.pushAscii('/');
            }
            _.convertSeps(0);
            _.preventNewVolume(root);
        }

        /// Skips a leading `./`, except after a UNC or device prefix, where `.` can be the share.
        fn appendPart(*_, comptime C: type, part_in: []const C, kind: VolumeKind) {
            const CUnit = path_unit.PathUnit(C);
            _.pushTrailingSep();
            let part = part_in;
            if (part.len >= 2 &&
                CUnit.eqAscii(part[0], '.') &&
                S.isSep(C, part[1]) &&
                (kind == .none || kind == .drive))
            {
                part = part[2..];
            }
            _.extendFromSlice(C, part);
        }

        /// Returns the root. Later parts can complete a volume but not start one.
        fn concatParts(*_, comptime C: type, parts: []const []const C): Root {
            let idx: usize = 0;
            while (idx < parts.len && parts[idx].len == 0) : (idx += 1) {}
            if (_.len == 0 && idx < parts.len) {
                _.extendFromSlice(C, parts[idx]);
                idx += 1;
            }
            const root = Root.parse(WIN32, U, _.asSlice());
            while (idx < parts.len) : (idx += 1) {
                if (parts[idx].len == 0) continue;
                _.appendPart(C, parts[idx], root.kind);
            }
            if (root.kind == .none) return root;
            return Root.parse(WIN32, U, _.asSlice());
        }

        fn join(*_, comptime C: type, parts: []const []const C) {
            const root = _.concatParts(C, parts);
            const trailing_sep = _.len > root.len && S.hasTrailingSep(U, _.asSlice());
            const norm_root = _.normalizeToSlashes(root);
            _.finishNormalize(norm_root, trailing_sep);
        }

        fn pushInside(*_, comptime C: type, part: []const C) {
            const old_len = _.len;
            const root = rootToPreserve(WIN32, U, C, _.asSlice(), part[0..0]);
            _.pushTrailingSep();
            const start = _.len;
            _.extendFromSlice(C, part);
            const added = _.asMutSlice()[start..];
            S.toPortableInPlace(U, added);
            const added_len = normalizeComponents(U, added, 0, 0, false);
            if (added_len == 0) {
                _.truncate(old_len);
                return;
            }
            _.truncate(start + added_len);
            _.convertSeps(start);
            if (r := root) {
                _.preventNewVolume(r);
            }
        }

        // ── resolve ──

        /// Drops the path if it is on another volume. Returns the length of `volume` in `U`s.
        fn setVolume(*_, comptime C: type, current_volume_len: usize, volume: []const C): usize {
            const old_len = _.len;
            _.extendFromSlice(C, volume);
            const path = _.asMutSlice();
            const volume_len = path.len - old_len;
            if (old_len == 0 || current_volume_len == 0) {
                std.mem.rotate(U, path, old_len);
            } else if (path_style.eqIgnoreCaseAndSep(U, path[0..current_volume_len], path[old_len..])) {
                _.truncate(old_len);
            } else {
                std.mem.copyForwards(U, path[0..volume_len], path[old_len..]);
                _.truncate(volume_len);
            }
            return volume_len;
        }

        /// On POSIX, the caller has already skipped to `lastAbsolutePosixPart`.
        fn concatForResolve(*_, comptime C: type, parts: []const []const C): Root {
            if (!WIN32) {
                return _.concatParts(C, parts);
            }
            // Fast paths: only relative parts follow the one to start at.
            let last_rooted_idx: usize? = null;
            let last_rooted_val: Root = Root.withoutVolume(false);
            let i: usize = parts.len;
            while (i > 0) {
                i -= 1;
                const r = Root.parse(WIN32, C, parts[i]);
                if (r.len > 0) {
                    last_rooted_idx = i;
                    last_rooted_val = r;
                    break;
                }
            }
            if (last := last_rooted_idx) {
                if (last_rooted_val.isFullyQualified(WIN32)) {
                    _.truncate(0);
                    return _.concatParts(C, parts[last..]);
                }
            }
            const current = Root.parse(WIN32, U, _.asSlice());
            if (last_rooted_idx == null && !isBareDrive(U, current, _.asSlice())) {
                return _.concatParts(C, parts);
            }
            let first: usize? = null;
            if (_.len == 0) {
                let p_idx: usize = 0;
                while (p_idx < parts.len) : (p_idx += 1) {
                    if (parts[p_idx].len > 0) {
                        first = p_idx;
                        break;
                    }
                }
            }
            const base = ResolveBase(C).find(WIN32, parts, first);
            const is_absolute = base.is_absolute ||
                current.isAbsolute() ||
                isBareDrive(U, current, _.asSlice());

            let kind: VolumeKind = current.kind;
            let volume_len: usize = current.volume_len;
            if (base.volume.len == 0) {
                if (base.start != null) {
                    _.truncate(current.volume_len);
                }
            } else {
                if (base.start != null) {
                    _.truncate(0);
                }
                kind = base.kind;
                volume_len = _.setVolume(C, current.volume_len, base.volume);
            }
            if (kind == .drive &&
                is_absolute &&
                !S.hasLeadingSep(U, _.asSlice()[volume_len..]))
            {
                const sep_arr: [1]U = [Unit.fromU8(S.SEP)];
                _.splice(SliceRange{ start: volume_len, end: volume_len }, sep_arr[0..]);
            }

            const start_idx = base.start ?? 0;
            let k: usize = start_idx;
            while (k < parts.len) : (k += 1) {
                const part = parts[k];
                const pv_len = Root.parse(WIN32, C, part).volume_len;
                const part_volume = part[0..pv_len];
                const rest = part[pv_len..];
                const is_on_other_volume = part_volume.len > 0 &&
                    !path_style.eqIgnoreCaseAndSep(C, base.volume, part_volume);
                if (rest.len == 0 || is_on_other_volume) {
                    continue;
                }
                if (_.len == 0 || (kind == .drive && _.len == volume_len)) {
                    _.extendFromSlice(C, rest);
                } else {
                    _.appendPart(C, rest, kind);
                }
            }
            if (kind == .none) {
                return Root.withoutVolume(is_absolute);
            }
            return Root.parse(WIN32, U, _.asSlice());
        }

        fn resolve(*_, comptime C: type, parts: []const []const C) {
            const root = _.concatForResolve(C, parts);
            const norm_root = _.normalizeToSlashes(root);
            _.finishNormalize(norm_root, false);
        }

        // ── relative ──

        fn writeRelative(*_, relative: Relative(U)) {
            std.debug.assert(_.len == 0);
            let i: usize = 0;
            while (i < relative.dotdots) : (i += 1) {
                _.pushTrailingSep();
                _.pushAscii('.');
                _.pushAscii('.');
            }
            if (relative.rest.len == 0) {
                return;
            }
            _.pushTrailingSep();
            _.extendFromSlice(U, relative.rest);
            _.finishNormalize(relative.root, false);
        }

        fn writeResolved(*_, operand: Unresolved(U)): Root {
            std.debug.assert(_.len == 0);
            _.extendFromSlice(u8, operand.base);
            const one: [1][]const U = [operand.path];
            const root = _.concatForResolve(U, one[0..]);
            return _.normalizeToSlashes(root);
        }

        /// Slow path: resolves both operands into the buffer, then compacts the result over them.
        fn resolveAndWriteRelative(*_, from_op: Unresolved(U), to_op: Unresolved(U)) {
            const from_root = _.writeResolved(from_op);
            const Ctx = struct {
                from_root: Root,
                to_op: Unresolved(U),
            };
            const compute = struct {
                static fn call(ctx: Ctx, from_slice: []const U, spare: *@This()): RelativeMetrics {
                    const to_root = spare.writeResolved(ctx.to_op);
                    const rel = Relative(U).init(
                        WIN32,
                        Resolved(U){ path: from_slice, root: ctx.from_root },
                        Resolved(U){ path: spare.asSlice(), root: to_root },
                    );
                    return RelativeMetrics{
                        dotdots: rel.dotdots,
                        rest_len: rel.rest.len,
                        root: rel.root,
                    };
                }
            };
            const metrics = _.appendWith(Ctx{ from_root: from_root, to_op: to_op }, compute.call);
            _.replacePrefixWithDotdots(_.len - metrics.rest_len, metrics.dotdots);
            if (metrics.rest_len == 0) {
                _.truncate(if (_.len > 0) _.len - 1 else 0);
            }
            if (_.len > 0) {
                _.finishNormalize(metrics.root, false);
            }
        }

        // ── `\\?\` and `\??\` ──

        /// Normalizes what gets `prefix`, because Win32 does not normalize what follows it.
        fn addNamespacePrefix(*_, prefix_bytes: [4]u8) {
            const root_in = Root.parse(WIN32, U, _.asSlice());
            const is_nt = std.mem.eql(u8, prefix_bytes[0..], NT_PATH_PREFIX[0..]);
            if (!is_nt && root_in.kind == .device && _.asSlice().len > 1 && S.isSep(U, _.asSlice()[1])) {
                _.convertSeps(0);
                return;
            }
            const root = _.normalizeToSlashes(root_in);
            _.finishNormalize(root, false);
            const prefix: [4]U = [
                Unit.fromU8(prefix_bytes[0]),
                Unit.fromU8(prefix_bytes[1]),
                Unit.fromU8(prefix_bytes[2]),
                Unit.fromU8(prefix_bytes[3]),
            ];
            if (root.kind == .drive) {
                if (root.isAbsolute()) {
                    _.splice(SliceRange{ start: 0, end: 0 }, prefix[0..]);
                }
            } else if (root.kind == .unc) {
                _.splice(SliceRange{ start: 0, end: 1 }, Unit.UNC);
                _.splice(SliceRange{ start: 0, end: 0 }, prefix[0..]);
            } else if (root.kind == .device) {
                const path = _.asMutSlice();
                @memcpy(path[0..3], prefix[0..3]);
                if (path.len >= 6 && Unit.eqAscii(path[5], ':')) {
                    path[4] = Unit.toAsciiUpper(path[4]);
                }
            } else if (root.kind == .none) {
                // Prefix `\a` too, so that NT fails the lookup instead of opening `\Device\..`.
                if (is_nt && root.isAbsolute()) {
                    _.splice(SliceRange{ start: 0, end: 0 }, prefix[0..]);
                }
            }
        }

        fn stripNtPrefix(*_) {
            const path = _.asSlice();
            if (!Root.parse(WIN32, U, path).hasNtPrefix(U, path)) {
                return;
            }
            const inner = S.withoutLeadingSep(U, path[3..]);
            if (S.isAbsolute(U, inner)) {
                let empty: [0]U = undefined;
                _.splice(SliceRange{ start: 0, end: path.len - inner.len }, empty[0..0]);
            } else if (share := S.stripPrefix(U, inner, Unit.UNC)) {
                let comps = path_style.Components(WIN32, U).init(share);
                if (server := comps.next()) {
                    const is_special = server.len == 1 &&
                        (Unit.eqAscii(server[0], '.') || Unit.eqAscii(server[0], '?'));
                    if (!is_special) {
                        const two_seps: [2]U = [Unit.fromU8(S.SEP), Unit.fromU8(S.SEP)];
                        _.splice(SliceRange{ start: 0, end: path.len - share.len }, two_seps[0..]);
                    }
                }
            }
        }
    };
}

pub fn maxJoinedLen(comptime U: type, comptime C: type, parts: []const []const C): usize {
    const Unit = path_unit.PathUnit(U);
    let len: usize = 0;
    for (part of parts) {
        len += 1 + Unit.maxLenFor(C, part);
    }
    return len + NORMALIZE_OVERHEAD;
}

// ── push ──

/// A trimmed `push` argument, measured once for reserving and for writing.
pub fn TrimmedPart(comptime C: type): type {
    return struct {
        text: []const C,
        needs_sep: bool,
        root_to_preserve: Root?,

        static fn init(
            comptime WIN32: bool,
            comptime P: type,
            path: []const P,
            part: []const C,
        ): @This() {
            const S = path_style.Style(WIN32);
            const r = trimmedRange(WIN32, C, part, path.len == 0);
            const text = part[r.start..r.end];
            return @This(){
                text: text,
                needs_sep: text.len > 0 && path.len > 0 && !S.hasTrailingSep(P, path),
                root_to_preserve: rootToPreserve(WIN32, P, C, path, part),
            };
        }

        fn maxLen(comptime U: type): usize {
            const Unit = path_unit.PathUnit(U);
            const overhead: usize = if (_.root_to_preserve != null) NORMALIZE_OVERHEAD else 0;
            const sep_len: usize = if (_.needs_sep) 1 else 0;
            return sep_len + Unit.maxLenFor(C, _.text) + overhead;
        }
    };
}

fn trimmedRange(comptime WIN32: bool, comptime C: type, part: []const C, is_first: bool): SliceRange {
    const S = path_style.Style(WIN32);
    // Fast path: no outer separator and no leading `./`.
    if (part.len >= 2 &&
        !S.isSep(C, part[0]) &&
        !S.isSep(C, part[1]) &&
        !S.isSep(C, part[part.len - 1]))
    {
        return SliceRange{ start: 0, end: part.len };
    }
    return trimmedRangeSlow(WIN32, C, part, is_first);
}

fn trimmedRangeSlow(comptime WIN32: bool, comptime C: type, part: []const C, is_first: bool): SliceRange {
    const S = path_style.Style(WIN32);
    const root_len: usize = if (is_first) S.root(C, part).len else 0;
    const end = path_style.lenWithoutTrailingSep(WIN32, C, part, root_len);
    if (root_len > 0) {
        return SliceRange{ start: 0, end: end };
    }
    const rest = skipLeadingSepsAndDots(WIN32, C, part[0..end]);
    if (is_first && rest.len == 0) {
        return SliceRange{ start: 0, end: @min(end, 1) };
    }
    return SliceRange{ start: end - rest.len, end: end };
}

fn skipLeadingSepsAndDots(comptime WIN32: bool, comptime C: type, path_in: []const C): []const C {
    const S = path_style.Style(WIN32);
    const Unit = path_unit.PathUnit(C);
    let path = path_in;
    while (true) {
        path = S.withoutLeadingSep(C, path);
        if (path.len == 1 && Unit.eqAscii(path[0], '.')) {
            let empty: [0]C = undefined;
            return empty[0..0];
        }
        if (path.len >= 2 && Unit.eqAscii(path[0], '.') && S.isSep(C, path[1])) {
            path = path[2..];
            continue;
        }
        return path;
    }
}

/// `part` can only form a volume if `path` is empty, or one or two separators.
fn rootToPreserve(
    comptime WIN32: bool,
    comptime P: type,
    comptime C: type,
    path: []const P,
    part: []const C,
): Root? {
    if (!WIN32) {
        return null;
    }
    const S = path_style.Style(WIN32);
    if (path.len == 0) {
        return Root.parse(WIN32, C, part);
    }
    if (path.len == 1 && S.isSep(P, path[0])) {
        return Root.withoutVolume(true);
    }
    if (path.len == 2 && S.isSep(P, path[0]) && S.isSep(P, path[1])) {
        return Root.withoutVolume(true);
    }
    return null;
}

// ── normalize, join ──

/// Node's `normalizeString` in place: compacts `path[read..]` to `start` and returns the new length.
fn normalizeComponents(
    comptime U: type,
    path_in: []U,
    read_in: usize,
    start: usize,
    allow_above_root: bool,
): usize {
    const Unit = path_unit.PathUnit(U);
    const slash = Unit.fromU8('/');
    const dot = Unit.fromU8('.');
    const end = path_style.lenWithoutTrailingSep(false, U, path_in, read_in);
    let path = path_in[0..end];
    let read = read_in;
    let write = start;
    // End of the leading run of `..`, which a later `..` must not pop.
    let floor = write;
    while (read < end) {
        if (path[read] == slash) {
            read += 1;
            continue;
        }
        if (path[read] == dot) {
            if (read + 1 == end || path[read + 1] == slash) {
                read += 2;
                continue;
            }
            if (path[read + 1] == dot && (read + 2 == end || path[read + 2] == slash)) {
                read += 3;
                if (write > floor) {
                    const last_slash = Unit.lastIndexOfSlash(path[floor..write]) ?? 0;
                    write = floor + last_slash;
                } else if (allow_above_root) {
                    if (write > start) {
                        path[write] = slash;
                        write += 1;
                    }
                    path[write] = dot;
                    path[write + 1] = dot;
                    write += 2;
                    floor = write;
                }
                continue;
            }
        }
        const rest = path[read..];
        const comp_len = Unit.indexOfUntidySlash(rest) ?? rest.len;
        if (write > start) {
            path[write] = slash;
            write += 1;
        }
        if (write != read) {
            std.mem.copyForwards(U, path[write..write + comp_len], path[read..read + comp_len]);
        }
        write += comp_len;
        read += comp_len + 1;
    }
    return write;
}

fn collapseVolumeSeps(comptime U: type, path: []U, root: Root): Root {
    @branchHint(.cold);
    const Unit = path_unit.PathUnit(U);
    // The first three units (`\\s`, `\\?`, `\??`) are never collapsed.
    const START: usize = 3;
    let write: usize = START;
    let read: usize = START;
    while (read < root.len) : (read += 1) {
        if (!(Unit.eqAscii(path[read], '/') && Unit.eqAscii(path[write - 1], '/'))) {
            path[write] = path[read];
            write += 1;
        }
    }
    return Root{
        kind: root.kind,
        volume_len: write - (root.len - root.volume_len),
        len: write,
    };
}

// ── resolve ──

/// POSIX only: the parts before it need not be copied or reserved.
pub fn lastAbsolutePosixPart(comptime WIN32: bool, comptime C: type, parts: []const []const C): usize? {
    if (WIN32) {
        return null;
    }
    const S = path_style.Style(WIN32);
    let i = parts.len;
    while (i > 0) {
        i -= 1;
        if (S.isAbsolute(C, parts[i])) return i;
    }
    return null;
}

/// A bare `C:` counts as `C:\`: it is usually a trimmed root, not a drive-relative path.
fn isBareDrive(comptime C: type, root: Root, path: []const C): bool {
    return root.kind == .drive && root.volume_len == path.len;
}

/// What `path.win32.resolve` finds when it scans the parts from last to first.
fn ResolveBase(comptime C: type): type {
    return struct {
        /// The last volume. Empty if no part has one.
        volume: []const C,
        kind: VolumeKind,
        /// The last absolute part that is not on another volume.
        start: usize?,
        is_absolute: bool,

        static fn find(
            comptime WIN32: bool,
            parts: []const []const C,
            first: usize?,
        ): @This() {
            let empty_vol: [0]C = undefined;
            let base = @This(){
                volume: empty_vol[0..0],
                kind: .none,
                start: null,
                is_absolute: false,
            };
            let idx = parts.len;
            while (idx > 0) {
                idx -= 1;
                const part = parts[idx];
                const root = Root.parse(WIN32, C, part);
                const is_first = if (f := first) f == idx else false;
                const is_abs = root.isAbsolute() || (is_first && isBareDrive(C, root, part));
                base.is_absolute = base.is_absolute || is_abs;
                if (root.kind != .none) {
                    if (base.volume.len == 0) {
                        base.volume = part[0..root.volume_len];
                        base.kind = root.kind;
                    } else if (!path_style.eqIgnoreCaseAndSep(C, base.volume, part[0..root.volume_len])) {
                        continue;
                    }
                }
                if (is_abs && base.start == null) {
                    base.start = idx;
                }
                if (base.start != null && base.volume.len > 0) {
                    break;
                }
            }
            return base;
        }
    };
}

// ── relative ──

/// An absolute, normalized operand of `relative`.
pub fn Resolved(comptime U: type): type {
    const Unit = path_unit.PathUnit(U);
    return struct {
        path: []const U,
        root: Root,

        /// Non-null if `path` is already absolute and normalized.
        static fn tryBorrow(comptime WIN32: bool, path: []const U): @This()? {
            const S = path_style.Style(WIN32);
            if (WIN32 || path.len == 0 || !Unit.eqAscii(path[0], '/')) {
                return null;
            }
            if (Unit.indexOfUntidySlash(path) != null) {
                return null;
            }
            return @This(){
                path: S.withoutTrailingSep(U, path),
                root: Root.withoutVolume(true),
            };
        }

        fn volume(): []const U {
            return _.path[0.._.root.volume_len];
        }
    };
}

/// An operand of `relative` that must first be resolved against `base`.
pub fn Unresolved(comptime U: type): type {
    const Unit = path_unit.PathUnit(U);
    return struct {
        base: []const u8,
        path: []const U,

        /// Builds a pair of `Unresolved` operands with a caller-supplied top-level directory
        /// resolver (evaluated at most once, because `process.chdir()` on another thread changes it).
        static fn pairWithBase(
            comptime WIN32: bool,
            from_path: []const U,
            to_path: []const U,
            top_level_dir: []const u8,
        ): [2]@This() {
            const S = path_style.Style(WIN32);
            const from_base: []const u8 = if (S.isFullyQualified(U, from_path)) "" else top_level_dir;
            const to_base: []const u8 = if (S.isFullyQualified(U, to_path)) "" else top_level_dir;
            const out: [2]@This() = [
                @This(){ base: from_base, path: from_path },
                @This(){ base: to_base, path: to_path },
            ];
            return out;
        }

        fn maxLen(): usize {
            return Unit.maxLenFor(u8, _.base) + 1 + _.path.len + NORMALIZE_OVERHEAD;
        }
    };
}

/// Worst case: every `/a` in `from_op` becomes `../`.
pub fn maxRelativeLen(comptime U: type, from_op: Unresolved(U), to_op: Unresolved(U)): usize {
    const from_max = from_op.maxLen();
    return 3 * ((from_max + 1) / 2) + to_op.maxLen() + NORMALIZE_OVERHEAD;
}

/// `dotdots` times `..`, then `rest`.
pub fn Relative(comptime U: type): type {
    const Unit = path_unit.PathUnit(U);
    return struct {
        dotdots: usize,
        rest: []const U,
        root: Root,

        static fn init(
            comptime WIN32: bool,
            from_res: Resolved(U),
            to_res: Resolved(U),
        ): @This() {
            const S = path_style.Style(WIN32);
            if (from_res.root.isAbsolute() != to_res.root.isAbsolute() ||
                (WIN32 && !path_style.eqPath(WIN32, U, from_res.volume(), to_res.volume())))
            {
                return @This(){
                    dotdots: 0,
                    rest: to_res.path,
                    root: to_res.root,
                };
            }
            const from_tail = from_res.path[from_res.root.len..];
            const to_tail = to_res.path[to_res.root.len..];
            let common = path_style.commonPathPrefixLen(WIN32, U, from_tail, to_tail);
            const from_is_boundary = common >= from_tail.len || Unit.eqAscii(from_tail[common], '/');
            const to_is_boundary = common >= to_tail.len || Unit.eqAscii(to_tail[common], '/');
            if (!(from_is_boundary && to_is_boundary)) {
                common = Unit.lastIndexOfSlash(from_tail[0..common]) ?? 0;
            }
            const from_rest = S.withoutLeadingSep(U, from_tail[common..]);
            const dotdots: usize = if (from_rest.len == 0) 0 else 1 + Unit.countSlashes(from_rest);
            return @This(){
                dotdots: dotdots,
                rest: S.withoutLeadingSep(U, to_tail[common..]),
                root: Root.withoutVolume(false),
            };
        }

        fn maxLen(comptime WIN32: bool): usize {
            const overhead: usize = if (WIN32) NORMALIZE_OVERHEAD else 0;
            return 3 * _.dotdots + _.rest.len + overhead;
        }
    };
}
