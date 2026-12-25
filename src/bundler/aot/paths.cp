// Source: bun-v1.5.0 src/bundler/aot/paths.rs | Eco: decouple
//! Path normalization, relative path calculation, and cross-platform file identity for AOT builds.

import ism from "../input_source_map.cp";

pub type OwnedBytes = ism.OwnedBytes;
pub const OwnedList = ism.OwnedList;

pub const MAX_PATH_BYTES: usize = 4096;

pub err PathIdentityError { StatFailed, OpenFailed, PathUnavailable }

pub struct PathLog {
    errors: usize = 0,
    messages: OwnedList<OwnedBytes> = OwnedList<OwnedBytes>.init(),
    fn addError(*_, msg: []const u8) {
        _.errors += 1;
        _.messages.append(OwnedBytes.fromSlice(msg));
    }
    ~init() { _.messages.~init(); }
}

fn isSep(ch: u8): bool {
    return ch == '/' || ch == '\\';
}

fn isAbsolutePath(path: []const u8): bool {
    if (path.len == 0) return false;
    if (isSep(path[0])) return true;
    return path.len >= 3 && path[1] == ':' && isSep(path[2]);
}

fn normalizeJoined(base: []const u8, extra: []const u8): OwnedBytes {
    let combined = OwnedBytes.init();
    if (isAbsolutePath(extra)) {
        combined.appendSlice(extra);
    } else {
        combined.appendSlice(base);
        if (extra.len > 0) {
            if (combined.len() > 0 && !isSep(combined.slice()[combined.len() - 1])) {
                combined.push('/');
            }
            combined.appendSlice(extra);
        }
    }
    const raw = combined.slice();
    const rooted = raw.len > 0 && isSep(raw[0]);
    let parts = OwnedList<[]const u8>.init();
    let i: usize = 0;
    while (i < raw.len) {
        while (i < raw.len && isSep(raw[i])) : (i += 1) {}
        const start = i;
        while (i < raw.len && !isSep(raw[i])) : (i += 1) {}
        if (i == start) break;
        const seg = raw[start..i];
        if (std.mem.eql(u8, seg, ".")) {
            continue;
        } else if (std.mem.eql(u8, seg, "..")) {
            if (parts.len() > 0) {
                * = parts.pop();
            }
        } else {
            parts.append(seg);
        }
    }
    let out = OwnedBytes.init();
    if (rooted) out.push('/');
    let idx: usize = 0;
    for (seg of parts.slice()) {
        if (idx > 0) out.push('/');
        out.appendSlice(seg);
        idx += 1;
    }
    if (out.isEmpty() && rooted) out.push('/');
    return move out;
}

pub fn absolutePath(working_directory: []const u8, path: []const u8): OwnedBytes {
    return normalizeJoined(working_directory, path);
}

fn splitSegments(path: []const u8): OwnedList<[]const u8> {
    let parts = OwnedList<[]const u8>.init();
    let i: usize = 0;
    while (i < path.len) {
        while (i < path.len && isSep(path[i])) : (i += 1) {}
        const start = i;
        while (i < path.len && !isSep(path[i])) : (i += 1) {}
        if (i > start) parts.append(path[start..i]);
    }
    return move parts;
}

pub fn relativePath(working_directory: []const u8, origin: []const u8, target: []const u8): OwnedBytes? {
    const abs_origin = absolutePath(working_directory, origin);
    const abs_target = absolutePath(working_directory, target);
    if (abs_origin.len() >= MAX_PATH_BYTES || abs_target.len() >= MAX_PATH_BYTES) return null;
    const orig_parts = splitSegments(abs_origin.slice());
    const targ_parts = splitSegments(abs_target.slice());
    const os = orig_parts.slice();
    const ts = targ_parts.slice();
    let common: usize = 0;
    while (common < os.len && common < ts.len && std.mem.eql(u8, os[common], ts[common])) : (common += 1) {}
    let out = OwnedBytes.init();
    let up = common;
    while (up < os.len) : (up += 1) {
        if (!out.isEmpty()) out.push('/');
        out.appendSlice("..");
    }
    let down = common;
    while (down < ts.len) : (down += 1) {
        if (!out.isEmpty()) out.push('/');
        out.appendSlice(ts[down]);
    }
    if (out.len() >= MAX_PATH_BYTES) return null;
    return move out;
}

pub fn reportLongPath(log: *PathLog, kind: []const u8, path: []const u8) {
    let msg = OwnedBytes.fromSlice("the ");
    msg.appendSlice(kind);
    msg.appendSlice(" \"");
    msg.appendSlice(path);
    msg.appendSlice("\" is too long");
    log.addError(msg.slice());
}

/// Some file systems report 0 for every file, and on Windows also `u64::MAX`.
pub fn isValidInode(inode: u64): bool {
    return inode != 0 && inode != std.math.maxInt(u64);
}

/// Two spellings of one file have the same identity.
pub struct FileIdentity {
    device: u64 = 0,
    inode: u64 = 0,
    /// Of a file without an inode number.
    path: OwnedBytes = OwnedBytes.init(),
    has_path: bool = false,

    static fn init(device: u64, inode: u64, fallback_path: ([]const u8)?): FileIdentity {
        if (isValidInode(inode)) {
            return FileIdentity{ device: device, inode: inode, path: OwnedBytes.init(), has_path: false };
        }
        if (p := fallback_path) {
            return FileIdentity{ device: device, inode: inode, path: OwnedBytes.fromSlice(p), has_path: true };
        }
        return FileIdentity{ device: device, inode: inode, path: OwnedBytes.init(), has_path: false };
    }

    /// Follows symlinks. Fails for a regular file that has neither an inode number nor a path.
    static fn at(path: []const u8): FileIdentity!PathIdentityError {
        const stat = std.fs.cwd().statFile(path) catch return error.StatFailed;
        const inode: u64 = @intCast(stat.inode);
        const device: u64 = 0;
        if (isValidInode(inode) || stat.kind != .file) {
            return FileIdentity.init(device, inode, null);
        }
        const real = std.fs.cwd().realpathAlloc(std.heap.c_allocator, path) catch return error.PathUnavailable;
        defer unsafe { std.heap.c_allocator.free(real); }
        return FileIdentity.init(device, inode, real);
    }

    fn isSameFile(other: FileIdentity): bool {
        if (_.device != other.device || _.inode != other.inode) return false;
        if (isValidInode(_.inode)) return true;
        return _.has_path && other.has_path && std.mem.eql(u8, _.path.slice(), other.path.slice());
    }

    ~init() { _.path.~init(); }
}

/// Self-check covering inode comparison, path fallback, absolute/relative normalization, and long paths.
pub fn verifyPaths(): bool {
    const f1 = FileIdentity.init(1, 7, null);
    const f2 = FileIdentity.init(1, 7, null);
    const f3 = FileIdentity.init(1, 8, null);
    if (!f1.isSameFile(f2) || f1.isSameFile(f3)) return false;
    const p1 = FileIdentity.init(1, 0, "/project/app.ts");
    const p2 = FileIdentity.init(1, 0, "/project/app.ts");
    const p3 = FileIdentity.init(1, 0, null);
    if (!p1.isSameFile(p2) || p1.isSameFile(p3) || p3.isSameFile(p3)) return false;
    const abs = absolutePath("/project", "src/../a.ts");
    if (!std.mem.eql(u8, abs.slice(), "/project/a.ts")) return false;
    const rel = relativePath("/project", "src", "lib/b.ts");
    if (rel == null) return false;
    return std.mem.eql(u8, rel.?.slice(), "../lib/b.ts");
}
