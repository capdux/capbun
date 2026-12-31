type string = []const u8;

import std from "std";
import bun from "bun";
const Environment = bun.Environment;
const Global = bun.Global;
const Output = bun.Output;
const strings = bun.strings;
const Wyhash = std.hash.Wyhash;
const Allocator = std.mem.Allocator;

import PackageManager from "./PackageManager.zig";
import Lockfile from "./lockfile.zig";
import Resolution from "./resolution.zig";
import Dependency from "./dependency.zig";
import Repository from "./repository.zig";
import Npm from "./npm.zig";

const MAGIC: []const u8 = "BUNCACHEPACK\x00v1\n";
const KIND_END: u8 = 0;
const KIND_PACKAGE: u8 = 1;
const KIND_FILE: u8 = 2;
const KIND_SYMLINK: u8 = 3;
const KIND_DIRECTORY: u8 = 4;
const KIND_CHECKSUM: u8 = 5;

const MAX_PACK_PATH_LEN: usize = if (bun.MAX_PATH_BYTES < 4096) bun.MAX_PATH_BYTES - 1 else 4095;
const IO_BUFFER_LEN: usize = 1024 * 1024;

const PackTag = enum {
    npm,
    github,
    git,
    remote_tarball,
}

fn isAsciiDigit(c: u8): bool {
    return c >= '0' && c <= '9';
}

fn isLowerHex(c: u8): bool {
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
}

fn isUpperHex(c: u8): bool {
    return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'F');
}

fn isAsciiGraphic(c: u8): bool {
    return c >= 0x21 && c <= 0x7e;
}

fn isSafeRelativePath(path: []const u8): bool {
    if (path.len == 0 || path.len > MAX_PACK_PATH_LEN) return false;
    let i: usize = 0;
    let comp_start: usize = 0;
    while (i <= path.len) : (i += 1) {
        if (i < path.len && (path[i] == '\\' || path[i] == 0)) return false;
        if (i == path.len || path[i] == '/') {
            const comp = path[comp_start..i];
            if (comp.len == 0 || strings.eqlComptime(comp, ".") || strings.eqlComptime(comp, "..")) return false;
            comp_start = i + 1;
        }
    }
    return true;
}

fn isSafeSymlinkTarget(rel_path: []const u8, target: []const u8): bool {
    if (target.len == 0 || target.len > MAX_PACK_PATH_LEN) return false;
    if (target[0] == '/' || std.mem.indexOfScalar(u8, target, 0) != null) return false;
    if (std.mem.indexOfScalar(u8, target, '\\') != null) return false;

    // Count directory depth of rel_path (components before filename).
    let base_depth: isize = 0;
    for (ch of rel_path) {
        if (ch == '/') base_depth += 1;
    }

    // Strict rule: reject any ".." after a named component, and never climb above root.
    let seen_named = false;
    let depth: isize = base_depth;
    let i: usize = 0;
    let comp_start: usize = 0;
    while (i <= target.len) : (i += 1) {
        if (i == target.len || target[i] == '/') {
            const comp = target[comp_start..i];
            comp_start = i + 1;
            if (comp.len == 0 || strings.eqlComptime(comp, ".")) continue;
            if (strings.eqlComptime(comp, "..")) {
                if (seen_named) return false;
                depth -= 1;
                if (depth < 0) return false;
            } else {
                seen_named = true;
                depth += 1;
            }
        }
    }
    return true;
}

fn withoutCacheVersion(name: []const u8): ([]const u8)? {
    const idx = std.mem.lastIndexOf(u8, name, "@@@") ?? return null;
    const suffix = name[idx + 3 ..];
    if (suffix.len == 0) return null;
    for (ch of suffix) {
        if (!isAsciiDigit(ch)) return null;
    }
    return name[0..idx];
}

fn withoutHex16(s: []const u8, sigil: u8, upper: bool): ([]const u8)? {
    if (s.len == 0 || s[0] != sigil) return s;
    if (s.len <= 16) return null;
    for (ch of s[1..17]) {
        const ok = if (upper) isUpperHex(ch) else isLowerHex(ch);
        if (!ok) return null;
    }
    return s[17..];
}

fn isNpmEntryVersion(s: []const u8): bool {
    let rest = s;
    let dots: usize = 0;
    while (dots < 3) : (dots += 1) {
        let len: usize = 0;
        while (len < rest.len && isAsciiDigit(rest[len])) : (len += 1) {}
        if (len == 0) return false;
        rest = rest[len..];
        if (dots < 2) {
            if (rest.len == 0 || rest[0] != '.') return false;
            rest = rest[1..];
        }
    }
    rest = withoutHex16(rest, '-', false) ?? return false;
    rest = withoutHex16(rest, '+', true) ?? return false;
    if (std.mem.startsWith(u8, rest, "@@") && !std.mem.startsWith(u8, rest, "@@@")) {
        const after_host_prefix = rest[2..];
        const end_idx = std.mem.indexOf(u8, after_host_prefix, "@@@") ?? return false;
        const host = after_host_prefix[0..end_idx];
        if (host.len == 0) return false;
        for (ch of host) {
            if (ch == '@' || ch == '/') return false;
        }
        rest = after_host_prefix[end_idx..];
    }
    if (!std.mem.startsWith(u8, rest, "@@@")) return false;
    const after = rest[3..];
    let dlen: usize = 0;
    while (dlen < after.len && isAsciiDigit(after[dlen])) : (dlen += 1) {}
    if (dlen == 0) return false;
    const tail = after[dlen..];
    if (tail.len == 0) return true;
    if (tail.len > 2 && tail[0] == '@' && tail[1] == '@') {
        const host = tail[2..];
        if (host.len == 0) return false;
        for (ch of host) {
            if (ch == '@' || ch == '/') return false;
        }
        return true;
    }
    return false;
}

fn isSafeLockfilePackageName(name: []const u8): bool {
    if (name.len == 0 || name.len > 214) return false;
    if (Dependency.containsControlCharacter(name)) return false;
    if (std.mem.indexOfScalar(u8, name, '\\') != null) return false;
    if (std.mem.indexOfScalar(u8, name, ':') != null) return false;
    if (std.mem.indexOf(u8, name, "..") != null) return false;
    return true;
}

fn isNpmEntryPackageName(name: []const u8): bool {
    if (!isSafeLockfilePackageName(name)) return false;
    if (name[0] == '.' || std.mem.indexOf(u8, name, "/.") != null) return false;
    const scoped = Dependency.isScopedPackageName(name) catch return false;
    let slashes: usize = 0;
    for (ch of name) {
        if (ch == '/') slashes += 1;
    }
    return slashes == (if (scoped) @as(usize, 1) else @as(usize, 0));
}

fn isSafeResolvedTag(tag: []const u8): bool {
    if (tag.len == 0 || tag.len > 255) return false;
    if (tag[0] == '-') return false;
    if (strings.eqlComptime(tag, ".") || strings.eqlComptime(tag, "..")) return false;
    for (ch of tag) {
        if (!isAsciiGraphic(ch) || ch == '/' || ch == '\\') return false;
    }
    return true;
}

fn entryTag(name: []const u8): PackTag? {
    if (!isSafeRelativePath(name)) return null;
    for (ch of name) {
        if (!isAsciiGraphic(ch)) return null;
    }
    let comp_start: usize = 0;
    let i: usize = 0;
    while (i <= name.len) : (i += 1) {
        if (i == name.len || name[i] == '/') {
            if (i - comp_start > 255) return null;
            comp_start = i + 1;
        }
    }
    if (std.mem.startsWith(u8, name, "@T@")) {
        const id = withoutCacheVersion(name[3..]) ?? return null;
        if (!isSafeResolvedTag(id)) return null;
        return .remote_tarball;
    }
    if (std.mem.startsWith(u8, name, "@GH@")) {
        const id = withoutCacheVersion(name[4..]) ?? return null;
        if (!isSafeResolvedTag(id)) return null;
        return .github;
    }
    if (std.mem.startsWith(u8, name, "@G@")) {
        const id = name[3..];
        if (!isSafeResolvedTag(id) || std.mem.indexOfScalar(u8, id, '@') != null) return null;
        return .git;
    }
    const search_start: usize = if (name[0] == '@') 1 else 0;
    const rel_at = std.mem.indexOfScalar(u8, name[search_start..], '@') ?? return null;
    const at = search_start + rel_at;
    if (at < 1) return null;
    if (!isNpmEntryPackageName(name[0..at])) return null;
    if (!isNpmEntryVersion(name[at + 1 ..])) return null;
    return .npm;
}

fn isEntryCompleteAt(cache_dir: std.fs.Dir, name: []const u8, tag: PackTag): bool {
    const marker: ([]const u8)? = switch (tag) {
        .npm => "package.json",
        .git => ".bun-tag",
        .github, .remote_tarball => null,
    };
    let sub = cache_dir.openDir(name, .{}) catch return false;
    defer sub.close();
    if (m := marker) {
        let f = sub.openFile(m, .{}) catch return false;
        f.close();
    }
    return true;
}

struct PackWriter {
    file: std.fs.File,
    pos: u64 = 0,
    hasher: Wyhash,

    fn writeAllRaw(*_, bytes: []const u8)! {
        _.file.writeAll(bytes)?;
        _.pos += bytes.len;
    }

    fn writeHashed(*_, bytes: []const u8)! {
        _.hasher.update(bytes);
        _.writeAllRaw(bytes)?;
    }

    fn writeHeader(*_, kind: u8, path: []const u8, mode: u32, size: u64)! {
        let prefix: [5]u8 = undefined;
        prefix[0] = kind;
        std.mem.writeInt(u32, prefix[1..5], @intCast(path.len), .little);
        _.writeHashed(&prefix)?;
        if (path.len > 0) {
            _.writeHashed(path)?;
        }
        let meta: [12]u8 = undefined;
        std.mem.writeInt(u32, meta[0..4], mode, .little);
        std.mem.writeInt(u64, meta[4..12], size, .little);
        _.writeHashed(&meta)?;
    }

    fn patchU64(*_, offset: u64, value: u64)! {
        let buf: [8]u8 = undefined;
        std.mem.writeInt(u64, &buf, value, .little);
        _.file.pwriteAll(&buf, offset)?;
    }
}

struct PackReader {
    file: std.fs.File,
    len: u64,
    pos: u64 = 0,
    record: u64 = 0,
    hasher: Wyhash,

    fn readExact(*_, out: []u8, update_hash: bool)! {
        let got: usize = 0;
        while (got < out.len) {
            const n = _.file.read(out[got..])?;
            if (n == 0) return error.TruncatedPack;
            if (update_hash) {
                _.hasher.update(out[got .. got + n]);
            }
            got += n;
        }
        _.pos += out.len;
    }

    fn skip(*_, n: u64)! {
        if (n > _.len -| _.pos) return error.TruncatedPack;
        _.pos += n;
        _.file.seekTo(_.pos)?;
    }
}

struct RecordHeader {
    kind: u8,
    path_len: usize,
    mode: u32,
    size: u64,
}

fn readRecordHeader(r: *PackReader, path_buf: []u8): !RecordHeader {
    r.record += 1;
    let prefix: [5]u8 = undefined;
    r.readExact(&prefix, true)?;
    const kind = prefix[0];
    const path_len: usize = std.mem.readInt(u32, prefix[1..5], .little);
    if (path_len > MAX_PACK_PATH_LEN || path_len > path_buf.len) {
        return error.PathTooLong;
    }
    if (path_len > 0) {
        r.readExact(path_buf[0..path_len], true)?;
    }
    let meta: [12]u8 = undefined;
    r.readExact(&meta, true)?;
    const mode = std.mem.readInt(u32, meta[0..4], .little);
    const size = std.mem.readInt(u64, meta[4..12], .little);
    if (size > r.len -| r.pos) return error.TruncatedPack;
    return RecordHeader{
        kind: kind,
        path_len: path_len,
        mode: mode,
        size: size,
    };
}

fn packErrMsg(e: anyerror): []const u8 {
    return switch (e) {
        error.TruncatedPack => "truncated pack file",
        error.PathTooLong => "path is too long",
        error.UnsafeSymlink => "cache entry has symlink that may point outside it",
        error.UnsafeEntryPath => "cache entry path cannot be packed",
        error.FileChanged => "file changed while packing",
        error.FileNotFound => "ENOENT",
        error.PathAlreadyExists => "EEXIST",
        error.IsDir => "EISDIR",
        error.NotDir => "ENOTDIR",
        error.InvalidUtf8 => "EILSEQ",
        else => @errorName(e),
    };
}

fn failPack(is_unpack: bool, msg: []const u8): noreturn {
    const verb: []const u8 = if (is_unpack) "unpack" else "pack";
    Output.errGeneric("bun pm cache {s} failed: {s}", .{ verb, msg });
    Output.flush();
    Global.exit(1);
}

fn failPackRecord(is_unpack: bool, msg: []const u8, record: u64, path: []const u8): noreturn {
    const verb: []const u8 = if (is_unpack) "unpack" else "pack";
    if (path.len > 0) {
        Output.errGeneric("bun pm cache {s} failed: {s} (record #{d}: \"{s}\")", .{ verb, msg, record, path });
    } else {
        Output.errGeneric("bun pm cache {s} failed: {s} (record #{d})", .{ verb, msg, record });
    }
    Output.flush();
    Global.exit(1);
}

fn packDirRecursive(
    allocator: Allocator,
    w: *PackWriter,
    dir: std.fs.Dir,
    rel_prefix: []const u8,
    io_buf: []u8,
    file_count: *usize,
    total_bytes: *u64,
    dry_run: bool,
    err_rel_buf: []u8,
    err_rel_len: *usize,
)! {
    let names = std.array_list.Managed([]u8).init(allocator);
    let kinds = std.array_list.Managed(std.fs.File.Kind).init(allocator);
    defer {
        for (n of names.items) allocator.free(n);
        names.deinit();
        kinds.deinit();
    }
    let iter = dir.iterate();
    while (entry := iter.next() catch null) {
        const dup = allocator.dupe(u8, entry.name)?;
        names.append(dup)?;
        let kind = entry.kind;
        if (kind == .unknown) {
            if (st := std.posix.fstatat(dir.fd, entry.name, std.posix.AT.SYMLINK_NOFOLLOW) catch null) {
                const mode = st.mode & std.posix.S.IFMT;
                kind = if (mode == std.posix.S.IFDIR) .directory else if (mode == std.posix.S.IFLNK) .sym_link else if (mode == std.posix.S.IFREG) .file else .unknown;
            }
        }
        kinds.append(kind)?;
    }

    // Sort entry names for deterministic pack output.
    let a: usize = 0;
    while (a < names.items.len) : (a += 1) {
        let b: usize = a + 1;
        while (b < names.items.len) : (b += 1) {
            if (std.mem.order(u8, names.items[b], names.items[a]) == .lt) {
                const tn = names.items[a];
                names.items[a] = names.items[b];
                names.items[b] = tn;
                const tk = kinds.items[a];
                kinds.items[a] = kinds.items[b];
                kinds.items[b] = tk;
            }
        }
    }

    let i: usize = 0;
    while (i < names.items.len) : (i += 1) {
        const name = names.items[i];
        const kind = kinds.items[i];
        const rel = if (rel_prefix.len == 0)
            allocator.dupe(u8, name)?
        else
            std.fmt.allocPrint(allocator, "{s}/{s}", .{ rel_prefix, name })?;
        defer allocator.free(rel);
        if (!isSafeRelativePath(rel)) return error.UnsafeEntryPath;

        if (kind == .directory) {
            if (!dry_run) {
                w.writeHeader(KIND_DIRECTORY, rel, 0o755, 0)?;
            }
            let sub = dir.openDir(name, .{ .iterate = true })?;
            defer sub.close();
            packDirRecursive(allocator, w, sub, rel, io_buf, file_count, total_bytes, dry_run, err_rel_buf, err_rel_len)?;
        } else if (kind == .file) {
            let f = dir.openFile(name, .{})?;
            defer f.close();
            const st = f.stat()?;
            const mode: u32 = @intCast(st.mode & 0o777);
            const fsize: u64 = st.size;
            file_count.* += 1;
            total_bytes.* += fsize;
            if (!dry_run) {
                w.writeHeader(KIND_FILE, rel, mode, fsize)?;
                let remaining: u64 = fsize;
                while (remaining > 0) {
                    const want: usize = @intCast(@min(remaining, io_buf.len));
                    const n = f.read(io_buf[0..want])?;
                    if (n == 0) return error.FileChanged;
                    w.writeHashed(io_buf[0..n])?;
                    remaining -= n;
                }
            }
        } else if (kind == .sym_link) {
            let link_buf: bun.PathBuffer = undefined;
            const target = dir.readLink(name, &link_buf)?;
            if (!isSafeSymlinkTarget(rel, target)) {
                const n = @min(rel.len, err_rel_buf.len);
                @memcpy(err_rel_buf[0..n], rel[0..n]);
                err_rel_len.* = n;
                return error.UnsafeSymlink;
            }
            if (!dry_run) {
                w.writeHeader(KIND_SYMLINK, rel, 0o777, target.len)?;
                w.writeHashed(target)?;
            }
        }
    }
}

fn lessThanStr(_: void, a: []u8, b: []u8): bool {
    return std.mem.order(u8, a, b) == .lt;
}

pub fn execPack(pm: *PackageManager, allocator: Allocator, dest_path: []const u8, display_path: []const u8, dry_run: bool) {
    const start_ns = std.time.nanoTimestamp();
    const res_slice = pm.lockfile.buffers.resolutions.items;
    const empty_ctx: void = undefined;
    let reachable_set = Lockfile.reachable.packages(allocator, pm.lockfile, res_slice, Lockfile.reachable.Options.install(pm)) catch e => {
        failPack(false, @errorName(e));
    };
    defer reachable_set.deinit();

    const cache_dir = pm.getCacheDirectory();
    let entries = std.array_list.Managed([]u8).init(allocator);
    defer {
        for (e of entries.items) allocator.free(e);
        entries.deinit();
    }
    let seen = std.StringHashMap(void).init(allocator);
    defer seen.deinit();

    const pkg_metas = pm.lockfile.packages.items(.meta);
    const pkg_names = pm.lockfile.packages.items(.name);
    const pkg_resolutions = pm.lockfile.packages.items(.resolution);
    const str_buf = pm.lockfile.buffers.string_bytes.items;
    let missing_count: usize = 0;

    let pkg_id: usize = 0;
    while (pkg_id < pkg_resolutions.len) : (pkg_id += 1) {
        if (!reachable_set.isSet(pkg_id)) continue;
        const resolution = &pkg_resolutions[pkg_id];
        if (resolution.tag != .npm && resolution.tag != .git && resolution.tag != .github && resolution.tag != .remote_tarball && resolution.tag != .local_tarball) {
            continue;
        }
        const name = pkg_names[pkg_id].slice(str_buf);
        let folder_buf: bun.PathBuffer = undefined;
        const resolved = PackageManager.computeCacheDirAndSubpath(
            pm,
            name,
            resolution,
            &folder_buf,
            null,
            pkg_metas[pkg_id].integrity,
        );
        const subpath = resolved.cache_dir_subpath;
        if (subpath.len == 0) continue;
        if (!PackageManager.isPackageInCacheAt(cache_dir, subpath, resolution.tag)) {
            missing_count += 1;
            continue;
        }
        const sub_slice: []const u8 = subpath;
        if (seen.contains(sub_slice)) continue;
        if (entryTag(sub_slice) == null) {
            failPack(false, "cache entry name cannot be packed");
        }
        const dup = allocator.dupe(u8, sub_slice) catch e => failPack(false, @errorName(e));
        entries.append(dup) catch e => failPack(false, @errorName(e));
        seen.put(dup, undefined) catch e => failPack(false, @errorName(e));
        * = pkg_metas;
    }

    std.mem.sort([]u8, entries.items, empty_ctx, lessThanStr);

    let file_count: usize = 0;
    let total_bytes: u64 = 0;
    let io_buf = allocator.alloc(u8, IO_BUFFER_LEN) catch e => failPack(false, @errorName(e));
    defer allocator.free(io_buf);

    if (!dry_run) {
        ensureParentDirs(std.fs.cwd(), dest_path) catch {};
        const tmp_path = std.fmt.allocPrint(allocator, "{s}.tmp.{d}", .{ dest_path, bun.c.getpid() }) catch e => failPack(false, packErrMsg(e));
        defer allocator.free(tmp_path);
        let out_file = std.fs.cwd().createFile(tmp_path, .{ .truncate = true }) catch e => failPack(false, packErrMsg(e));
        let pw = PackWriter{
            file: out_file,
            pos: 0,
            hasher: Wyhash.init(0),
        };
        pw.writeAllRaw(MAGIC) catch e => {
            out_file.close();
            std.fs.cwd().deleteFile(tmp_path) catch {};
            failPack(false, packErrMsg(e));
        };

        for (entry_name of entries.items) {
            pw.writeHeader(KIND_PACKAGE, entry_name, 0, 0) catch e => {
                out_file.close();
                std.fs.cwd().deleteFile(tmp_path) catch {};
                failPack(false, packErrMsg(e));
            };
            const body_start = pw.pos;
            pw.hasher = Wyhash.init(0);
            pw.hasher.update(entry_name);

            let pkg_dir = cache_dir.openDir(entry_name, .{ .iterate = true }) catch e => {
                out_file.close();
                std.fs.cwd().deleteFile(tmp_path) catch {};
                failPack(false, packErrMsg(e));
            };
            let err_rel_buf: bun.PathBuffer = undefined;
            let err_rel_len: usize = 0;
            packDirRecursive(allocator, &pw, pkg_dir, "", io_buf, &file_count, &total_bytes, false, &err_rel_buf, &err_rel_len) catch e => {
                pkg_dir.close();
                out_file.close();
                std.fs.cwd().deleteFile(tmp_path) catch {};
                if (e == error.UnsafeSymlink && err_rel_len > 0) {
                    const detail = std.fmt.allocPrint(allocator, "{s}: \"{s}/{s}\"", .{ packErrMsg(e), entry_name, err_rel_buf[0..err_rel_len] }) catch packErrMsg(e);
                    failPack(false, detail);
                }
                failPack(false, packErrMsg(e));
            };
            pkg_dir.close();

            pw.writeHeader(KIND_CHECKSUM, "", 0, 8) catch e => {
                out_file.close();
                std.fs.cwd().deleteFile(tmp_path) catch {};
                failPack(false, packErrMsg(e));
            };
            const checksum = pw.hasher.final();
            let csum_buf: [8]u8 = undefined;
            std.mem.writeInt(u64, &csum_buf, checksum, .little);
            pw.writeAllRaw(&csum_buf) catch e => {
                out_file.close();
                std.fs.cwd().deleteFile(tmp_path) catch {};
                failPack(false, packErrMsg(e));
            };
            pw.patchU64(body_start - 8, pw.pos - body_start) catch e => {
                out_file.close();
                std.fs.cwd().deleteFile(tmp_path) catch {};
                failPack(false, packErrMsg(e));
            };
        }

        pw.writeHeader(KIND_END, "", 0, 0) catch e => {
            out_file.close();
            std.fs.cwd().deleteFile(tmp_path) catch {};
            failPack(false, packErrMsg(e));
        };
        out_file.close();
        std.fs.cwd().rename(tmp_path, dest_path) catch e => {
            std.fs.cwd().deleteFile(tmp_path) catch {};
            failPack(false, packErrMsg(e));
        };
    } else {
        let dummy_file: std.fs.File = undefined;
        let pw = PackWriter{ file: dummy_file, pos: 0, hasher: Wyhash.init(0) };
        for (entry_name of entries.items) {
            let pkg_dir = cache_dir.openDir(entry_name, .{ .iterate = true }) catch continue;
            let err_rel_buf: bun.PathBuffer = undefined;
            let err_rel_len: usize = 0;
            packDirRecursive(allocator, &pw, pkg_dir, "", io_buf, &file_count, &total_bytes, true, &err_rel_buf, &err_rel_len) catch {};
            pkg_dir.close();
        }
    }

    if (missing_count > 0) {
        Output.warn("skipping {d} package{s} not in cache (run bun install first)", .{
            missing_count,
            if (missing_count == 1) "" else "s",
        });
    }
    const verb: []const u8 = if (dry_run) "Would pack" else "Packed";
    const dur_ms = @divTrunc(std.time.nanoTimestamp() - start_ns, 1_000_000);
    Output.prettyln("{s} {d} package{s} ({d} file{s}, {f}) into {s} [{d}ms]", .{
        verb,
        entries.items.len,
        if (entries.items.len == 1) "" else "s",
        file_count,
        if (file_count == 1) "" else "s",
        bun.fmt.size(total_bytes, .{}),
        display_path,
        dur_ms,
    });
    Output.flush();
}

struct DeferredLink {
    rel: []u8,
    target: []u8,
}

fn ensureParentDirs(root: std.fs.Dir, rel: []const u8)! {
    if (slash := std.mem.lastIndexOfScalar(u8, rel, '/')) {
        root.makePath(rel[0..slash])?;
    }
}

fn createIndexLinkForNpm(cache_dir: std.fs.Dir, entry_name: []const u8) {
    const search_start: usize = if (entry_name.len > 0 && entry_name[0] == '@') 1 else 0;
    const rel_at = std.mem.indexOfScalar(u8, entry_name[search_start..], '@') ?? return;
    const at = search_start + rel_at;
    if (at < 1) return;
    const pkg_name = entry_name[0..at];
    const version_part = entry_name[at + 1 ..];
    const idx_name = version_part;
    if (pkg_name.len == 0 || idx_name.len == 0) return;

    let idx_dir = cache_dir.makeOpenPath(pkg_name, .{}) catch return;
    defer idx_dir.close();
    const is_scoped = std.mem.indexOfScalar(u8, pkg_name, '/') != null;
    let target_buf: bun.PathBuffer = undefined;
    const target = std.fmt.bufPrint(&target_buf, "{s}{s}", .{ if (is_scoped) "../../" else "../", entry_name }) catch return;
    idx_dir.symLink(target, idx_name, .{ .is_directory = true }) catch {};
}

struct StagedPkg {
    entry_name: []u8,
    stage_rel: []u8,
    tag: PackTag,
}

fn cleanupStage(cache_dir: std.fs.Dir, stage_root: []const u8) {
    cache_dir.deleteTree(stage_root) catch {};
}

pub fn execUnpack(pm: *PackageManager, allocator: Allocator, src_path: []const u8, dry_run: bool) {
    const start_ns = std.time.nanoTimestamp();
    let in_file = std.fs.cwd().openFile(src_path, .{}) catch e => failPack(true, packErrMsg(e));
    defer in_file.close();
    const st = in_file.stat() catch e => failPack(true, packErrMsg(e));

    let pr = PackReader{
        file: in_file,
        len: st.size,
        pos: 0,
        record: 0,
        hasher: Wyhash.init(0),
    };
    let magic_buf: [16]u8 = undefined;
    pr.readExact(&magic_buf, false) catch failPack(true, "not a bun cache pack");
    if (!std.mem.eql(u8, &magic_buf, MAGIC)) {
        failPack(true, "not a bun cache pack");
    }

    const cache_dir = pm.getCacheDirectory();
    const cache_info = PackageManager.fetchCacheDirectoryPath(pm.env, &pm.options);
    let io_buf = allocator.alloc(u8, IO_BUFFER_LEN) catch e => failPack(true, packErrMsg(e));
    defer allocator.free(io_buf);
    let path_buf: [4096]u8 = undefined;
    let prev_name: ([]u8)? = null;
    defer if (p := prev_name) allocator.free(p);

    let stage_root_buf: bun.PathBuffer = undefined;
    const stage_root = std.fmt.bufPrint(&stage_root_buf, ".unpack-tmp-{d}", .{bun.c.getpid()}) catch failPack(true, "path is too long");
    let staged = std.array_list.Managed(StagedPkg).init(allocator);
    defer {
        for (sp of staged.items) {
            allocator.free(sp.entry_name);
            allocator.free(sp.stage_rel);
        }
        staged.deinit();
        if (!dry_run) cleanupStage(cache_dir, stage_root);
    }

    let total_pkgs: usize = 0;
    let new_pkgs: usize = 0;
    let cached_pkgs: usize = 0;
    let total_bytes: u64 = 0;

    while (true) {
        const hdr = readRecordHeader(&pr, &path_buf) catch e => {
            if (!dry_run) cleanupStage(cache_dir, stage_root);
            failPackRecord(true, packErrMsg(e), pr.record, "");
        };
        if (hdr.kind == KIND_END) {
            if (hdr.mode != 0) {
                if (!dry_run) cleanupStage(cache_dir, stage_root);
                failPackRecord(true, "malformed record", pr.record, "");
            }
            if (hdr.path_len != 0 || hdr.size != 0 || pr.pos != pr.len) {
                if (!dry_run) cleanupStage(cache_dir, stage_root);
                failPack(true, "trailing bytes after pack");
            }
            break;
        }
        if (hdr.kind != KIND_PACKAGE) {
            if (!dry_run) cleanupStage(cache_dir, stage_root);
            failPackRecord(true, "record outside of a package", pr.record, path_buf[0..hdr.path_len]);
        }
        if (hdr.mode != 0) {
            if (!dry_run) cleanupStage(cache_dir, stage_root);
            failPackRecord(true, "malformed record", pr.record, path_buf[0..hdr.path_len]);
        }
        const entry_name_tmp = path_buf[0..hdr.path_len];
        const tag = entryTag(entry_name_tmp) ?? {
            if (!dry_run) cleanupStage(cache_dir, stage_root);
            failPackRecord(true, "invalid cache entry name", pr.record, entry_name_tmp);
        };
        if (p := prev_name) {
            if (std.mem.order(u8, entry_name_tmp, p) != .gt) {
                if (!dry_run) cleanupStage(cache_dir, stage_root);
                failPackRecord(true, "packages out of order", pr.record, entry_name_tmp);
            }
            allocator.free(p);
        }
        const entry_name_owned = allocator.dupe(u8, entry_name_tmp) catch e => failPack(true, packErrMsg(e));
        prev_name = entry_name_owned;
        const entry_name: []const u8 = entry_name_owned;
        const pkg_end = pr.pos + hdr.size;
        total_pkgs += 1;

        if (isEntryCompleteAt(cache_dir, entry_name, tag)) {
            cached_pkgs += 1;
            pr.skip(hdr.size) catch {
                if (!dry_run) cleanupStage(cache_dir, stage_root);
                failPackRecord(true, "truncated pack file", pr.record, entry_name);
            };
            continue;
        }

        new_pkgs += 1;
        let stage_rel_buf: bun.PathBuffer = undefined;
        const stage_rel = std.fmt.bufPrint(&stage_rel_buf, "{s}/{d}", .{ stage_root, new_pkgs }) catch failPack(true, "path is too long");
        let stage_dir_opt: std.fs.Dir? = null;
        if (!dry_run) {
            stage_dir_opt = cache_dir.makeOpenPath(stage_rel, .{ .iterate = true }) catch e => {
                cleanupStage(cache_dir, stage_root);
                failPack(true, packErrMsg(e));
            };
        }

        pr.hasher = Wyhash.init(0);
        pr.hasher.update(entry_name);
        let saw_checksum = false;
        let saw_package_json = false;
        let saw_bun_tag = false;
        let seen_dirs = std.StringHashMap(void).init(allocator);
        let seen_entries = std.StringHashMap(void).init(allocator);
        let seen_symlinks = std.StringHashMap(void).init(allocator);
        defer {
            let dit = seen_dirs.keyIterator();
            while (k := dit.next()) allocator.free(k.*);
            seen_dirs.deinit();
            let eit = seen_entries.keyIterator();
            while (k := eit.next()) allocator.free(k.*);
            seen_entries.deinit();
            let sit = seen_symlinks.keyIterator();
            while (k := sit.next()) allocator.free(k.*);
            seen_symlinks.deinit();
        }
        let links = std.array_list.Managed(DeferredLink).init(allocator);
        defer {
            for (lk of links.items) {
                allocator.free(lk.rel);
                allocator.free(lk.target);
            }
            links.deinit();
        }

        while (pr.pos < pkg_end) {
            const inner = readRecordHeader(&pr, &path_buf) catch e => {
                if (*sd := stage_dir_opt) sd.close();
                if (!dry_run) cleanupStage(cache_dir, stage_root);
                failPackRecord(true, packErrMsg(e), pr.record, entry_name);
            };
            if (inner.size > pkg_end -| pr.pos) {
                if (*sd := stage_dir_opt) sd.close();
                if (!dry_run) cleanupStage(cache_dir, stage_root);
                failPackRecord(true, "record runs past end of package", pr.record, path_buf[0..inner.path_len]);
            }
            const rel = path_buf[0..inner.path_len];
            if (inner.kind == KIND_CHECKSUM) {
                if (rel.len != 0 || inner.size != 8 || pkg_end - pr.pos != 8) {
                    if (*sd := stage_dir_opt) sd.close();
                    if (!dry_run) cleanupStage(cache_dir, stage_root);
                    failPackRecord(true, "malformed checksum record", pr.record, "");
                }
                const computed = pr.hasher.final();
                let stored_buf: [8]u8 = undefined;
                pr.readExact(&stored_buf, false) catch {
                    if (*sd := stage_dir_opt) sd.close();
                    if (!dry_run) cleanupStage(cache_dir, stage_root);
                    failPackRecord(true, "truncated pack file", pr.record, "");
                };
                const stored = std.mem.readInt(u64, &stored_buf, .little);
                if (stored != computed) {
                    if (*sd := stage_dir_opt) sd.close();
                    if (!dry_run) cleanupStage(cache_dir, stage_root);
                    failPackRecord(true, "checksum mismatch", pr.record, entry_name);
                }
                saw_checksum = true;
                break;
            }
            if (!isSafeRelativePath(rel)) {
                if (*sd := stage_dir_opt) sd.close();
                if (!dry_run) cleanupStage(cache_dir, stage_root);
                failPackRecord(true, "unsafe path", pr.record, rel);
            }
            if (seen_entries.contains(rel)) {
                if (inner.kind == KIND_SYMLINK) {
                    if (inner.size <= MAX_PACK_PATH_LEN) {
                        const tbuf = allocator.alloc(u8, @intCast(inner.size)) catch e => failPack(true, packErrMsg(e));
                        defer allocator.free(tbuf);
                        pr.readExact(tbuf, true) catch {};
                        if (!isSafeSymlinkTarget(rel, tbuf)) {
                            if (*sd := stage_dir_opt) sd.close();
                            if (!dry_run) cleanupStage(cache_dir, stage_root);
                            failPackRecord(true, "unsafe symlink target", pr.record, rel);
                        }
                    }
                    if (*sd := stage_dir_opt) sd.close();
                    if (!dry_run) cleanupStage(cache_dir, stage_root);
                    failPackRecord(true, "symlink collides with another entry", pr.record, rel);
                }
                if (*sd := stage_dir_opt) sd.close();
                if (!dry_run) cleanupStage(cache_dir, stage_root);
                failPackRecord(true, "EEXIST", pr.record, rel);
            }
            if (slash := std.mem.lastIndexOfScalar(u8, rel, '/')) {
                const parent = rel[0..slash];
                // Walk all ancestor prefixes to detect symlink/file-as-parent collisions.
                let scan_i: usize = 0;
                while (scan_i < parent.len) : (scan_i += 1) {
                    if (parent[scan_i] == '/') {
                        const anc = parent[0..scan_i];
                        if (seen_entries.contains(anc) && !seen_dirs.contains(anc)) {
                            if (*sd := stage_dir_opt) sd.close();
                            if (!dry_run) cleanupStage(cache_dir, stage_root);
                            const msg = if (inner.kind == KIND_SYMLINK && seen_symlinks.contains(anc)) "symlink collides with another entry" else if (seen_symlinks.contains(anc)) "ENOENT" else "ENOTDIR";
                            failPackRecord(true, msg, pr.record, rel);
                        }
                    }
                }
                if (seen_entries.contains(parent) && !seen_dirs.contains(parent)) {
                    if (*sd := stage_dir_opt) sd.close();
                    if (!dry_run) cleanupStage(cache_dir, stage_root);
                    const msg = if (inner.kind == KIND_SYMLINK && seen_symlinks.contains(parent)) "symlink collides with another entry" else if (seen_symlinks.contains(parent)) "ENOENT" else "ENOTDIR";
                    failPackRecord(true, msg, pr.record, rel);
                }
                if (inner.kind != KIND_SYMLINK && !seen_dirs.contains(parent)) {
                    if (*sd := stage_dir_opt) sd.close();
                    if (!dry_run) cleanupStage(cache_dir, stage_root);
                    failPackRecord(true, "ENOENT", pr.record, rel);
                }
            }
            const rel_key = allocator.dupe(u8, rel) catch e => failPack(true, packErrMsg(e));
            seen_entries.put(rel_key, undefined) catch e => failPack(true, packErrMsg(e));
            if (inner.kind == KIND_DIRECTORY) {
                if (inner.size != 0) {
                    if (*sd := stage_dir_opt) sd.close();
                    if (!dry_run) cleanupStage(cache_dir, stage_root);
                    failPackRecord(true, "directory record with contents", pr.record, rel);
                }
                const dir_key = allocator.dupe(u8, rel) catch e => failPack(true, packErrMsg(e));
                seen_dirs.put(dir_key, undefined) catch e => failPack(true, packErrMsg(e));
                if (*sd := stage_dir_opt) {
                    sd.makePath(rel) catch e => {
                        sd.close();
                        cleanupStage(cache_dir, stage_root);
                        failPackRecord(true, packErrMsg(e), pr.record, rel);
                    };
                }
            } else if (inner.kind == KIND_FILE) {
                if (strings.eqlComptime(rel, "package.json")) saw_package_json = true;
                if (strings.eqlComptime(rel, ".bun-tag")) saw_bun_tag = true;
                total_bytes += inner.size;
                let out_f_opt: std.fs.File? = null;
                if (*sd := stage_dir_opt) {
                    ensureParentDirs(sd, rel) catch e => {
                        sd.close();
                        cleanupStage(cache_dir, stage_root);
                        failPackRecord(true, packErrMsg(e), pr.record, rel);
                    };
                    const mode: std.posix.mode_t = @intCast((inner.mode & 0o755) | 0o600);
                    out_f_opt = sd.createFile(rel, .{ .truncate = true, .mode = mode }) catch e => {
                        sd.close();
                        cleanupStage(cache_dir, stage_root);
                        failPackRecord(true, packErrMsg(e), pr.record, rel);
                    };
                }
                let remaining = inner.size;
                while (remaining > 0) {
                    const want: usize = @intCast(@min(remaining, io_buf.len));
                    pr.readExact(io_buf[0..want], true) catch {
                        if (*of := out_f_opt) of.close();
                        if (*sd := stage_dir_opt) sd.close();
                        if (!dry_run) cleanupStage(cache_dir, stage_root);
                        failPackRecord(true, "truncated pack file", pr.record, rel);
                    };
                    if (*of := out_f_opt) {
                        of.writeAll(io_buf[0..want]) catch e => {
                            of.close();
                            if (*sd := stage_dir_opt) sd.close();
                            cleanupStage(cache_dir, stage_root);
                            failPackRecord(true, packErrMsg(e), pr.record, rel);
                        };
                    }
                    remaining -= want;
                }
                if (*of := out_f_opt) of.close();
            } else if (inner.kind == KIND_SYMLINK) {
                if (inner.size > MAX_PACK_PATH_LEN) {
                    if (*sd := stage_dir_opt) sd.close();
                    if (!dry_run) cleanupStage(cache_dir, stage_root);
                    failPackRecord(true, "symlink target is too long", pr.record, rel);
                }
                const target_buf = allocator.alloc(u8, @intCast(inner.size)) catch e => failPack(true, packErrMsg(e));
                pr.readExact(target_buf, true) catch {
                    allocator.free(target_buf);
                    if (*sd := stage_dir_opt) sd.close();
                    if (!dry_run) cleanupStage(cache_dir, stage_root);
                    failPackRecord(true, "truncated pack file", pr.record, rel);
                };
                if (!isSafeSymlinkTarget(rel, target_buf)) {
                    allocator.free(target_buf);
                    if (*sd := stage_dir_opt) sd.close();
                    if (!dry_run) cleanupStage(cache_dir, stage_root);
                    failPackRecord(true, "unsafe symlink target", pr.record, rel);
                }
                const rel_dup = allocator.dupe(u8, rel) catch e => failPack(true, packErrMsg(e));
                const sym_key = allocator.dupe(u8, rel) catch e => failPack(true, packErrMsg(e));
                seen_symlinks.put(sym_key, undefined) catch e => failPack(true, packErrMsg(e));
                links.append(DeferredLink{ rel: rel_dup, target: target_buf }) catch e => failPack(true, packErrMsg(e));
            } else {
                if (*sd := stage_dir_opt) sd.close();
                if (!dry_run) cleanupStage(cache_dir, stage_root);
                failPackRecord(true, "unknown kind of record", pr.record, rel);
            }
        }

        if (!saw_checksum) {
            if (*sd := stage_dir_opt) sd.close();
            if (!dry_run) cleanupStage(cache_dir, stage_root);
            failPackRecord(true, "record runs past end of package", pr.record, entry_name);
        }
        if (tag == .npm && !saw_package_json) {
            if (*sd := stage_dir_opt) sd.close();
            if (!dry_run) cleanupStage(cache_dir, stage_root);
            failPackRecord(true, "package is incomplete", pr.record, entry_name);
        }
        if (tag == .git && !saw_bun_tag) {
            if (*sd := stage_dir_opt) sd.close();
            if (!dry_run) cleanupStage(cache_dir, stage_root);
            failPackRecord(true, "package is incomplete", pr.record, entry_name);
        }

        if (*sd := stage_dir_opt) {
            for (lk of links.items) {
                ensureParentDirs(sd, lk.rel) catch {};
                sd.symLink(lk.target, lk.rel, .{}) catch e => {
                    sd.close();
                    cleanupStage(cache_dir, stage_root);
                    const msg = if (e == error.PathAlreadyExists) "symlink collides with another entry" else packErrMsg(e);
                    failPackRecord(true, msg, pr.record, lk.rel);
                };
            }
            sd.close();
            const en_dup = allocator.dupe(u8, entry_name) catch e => failPack(true, packErrMsg(e));
            const sr_dup = allocator.dupe(u8, stage_rel) catch e => failPack(true, packErrMsg(e));
            staged.append(StagedPkg{ entry_name: en_dup, stage_rel: sr_dup, tag: tag }) catch e => failPack(true, packErrMsg(e));
        }
        * = cache_info;
    }

    // Phase 2: Entire pack verified! Commit all staged packages atomically.
    let ignored_incomplete: usize = 0;
    if (!dry_run) {
        for (sp of staged.items) {
            if (slash := std.mem.lastIndexOfScalar(u8, sp.entry_name, '/')) {
                cache_dir.makePath(sp.entry_name[0..slash]) catch {};
            }
            // Don't touch an existing entry (complete or incomplete dir, or non-dir file).
            if (existing := cache_dir.openDir(sp.entry_name, .{}) catch null) {
                let ex_mut = existing;
                ex_mut.close();
                if (new_pkgs > 0) new_pkgs -= 1;
                if (isEntryCompleteAt(cache_dir, sp.entry_name, sp.tag)) {
                    cached_pkgs += 1;
                } else {
                    ignored_incomplete += 1;
                }
                continue;
            }
            cache_dir.rename(sp.stage_rel, sp.entry_name) catch e => {
                if (e == error.PathAlreadyExists || e == error.DirNotEmpty || e == error.NotDir || e == error.IsDir) {
                    if (new_pkgs > 0) new_pkgs -= 1;
                    if (e == error.NotDir) {
                        ignored_incomplete += 1;
                    } else if (isEntryCompleteAt(cache_dir, sp.entry_name, sp.tag)) {
                        cached_pkgs += 1;
                    } else {
                        ignored_incomplete += 1;
                    }
                    continue;
                }
                cleanupStage(cache_dir, stage_root);
                failPack(true, packErrMsg(e));
            };
            if (sp.tag == .npm) {
                createIndexLinkForNpm(cache_dir, sp.entry_name);
            }
        }
        cleanupStage(cache_dir, stage_root);
    }
    if (ignored_incomplete > 0) {
        Output.warn("ignoring {d} incomplete cache entr{s}", .{
            ignored_incomplete,
            if (ignored_incomplete == 1) "y" else "ies",
        });
    }

    const verb: []const u8 = if (dry_run) "Would unpack" else "Unpacked";
    const dur_ms = @divTrunc(std.time.nanoTimestamp() - start_ns, 1_000_000);
    Output.prettyln("{s} {d} package{s} ({d} new, {d} already cached, {f}) [{d}ms]", .{
        verb,
        total_pkgs,
        if (total_pkgs == 1) "" else "s",
        new_pkgs,
        cached_pkgs,
        bun.fmt.size(total_bytes, .{}),
        dur_ms,
    });
    Output.flush();
}
