// Source: bun-v1.5.0 src/sys/beneath.rs
//! Resolves the paths an archive or a URL names without leaving a directory, whatever symlinks are on disk.
//!
//! Migrated from `bun-ref/src/sys/beneath.rs`:
//! - Full symlink containment policies (`follow`, `follow_inside`, `follow_as_root`, `refuse`)
//! - Deterministic RAII guards (`OwnedDir` closing `FD`, `OwnedPathBuf` freeing heap bytes)
//! - Low-level allocator and syscall boundary operations isolated in `unsafe {}` and `~init()`

import std from "std";
import bun from "bun";

const Environment = bun.Environment;
const sys = bun.sys;
const E = sys.E;
const Error = sys.Error;
const FD = bun.FD;
const Maybe = sys.Maybe;
const Mode = bun.Mode;
const Tag = sys.Tag;
const TimeLike = sys.TimeLike;

/// Symlink traversal policy relative to the anchor directory `dir`.
pub enum Symlinks {
    /// No constraint and no cost, for a `dir` that holds no symlink.
    follow,
    /// Followed while relative and in `dir`.
    follow_inside,
    /// Followed as if `dir` were `/`, which is also its own parent.
    follow_as_root,
    refuse,
}

/// Enough to look names up in a directory that its archive made unreadable.
const SEARCH: i32 = if (Environment.isLinux) (bun.O.PATH | bun.O.DIRECTORY) else if (Environment.isMac) (0x4000_0000 | bun.O.DIRECTORY) else bun.O.DIRECTORY;
// <sys/fcntl.h> and <sys/errno.h> of the macOS 26 SDK.
const O_RESOLVE_BENEATH: i32 = if (Environment.isMac) 0x0000_1000 else 0;
const ENOTCAPABLE: i32 = if (Environment.isMac) 107 else 0;
/// As many symlinks as the kernel follows for one path.
const SYMLINKS_LIMIT: u32 = if (Environment.isLinux) 40 else 32;
/// How many names are looked up for one path where the kernel does not follow symlinks.
const LOOKUPS_LIMIT: usize = 1 << 16;

enum Missing { last, any }
enum Tail { nothing, slash, dot }

/// RAII wrapper around an opened directory `FD` (mirrors Rust `Dir` with `Drop`).
pub struct OwnedDir {
    raw_fd: FD,

    static fn fromFd(raw: FD): OwnedDir { return OwnedDir{ raw_fd: raw }; }
    /// Borrow the underlying descriptor without transferring ownership.
    fn fd(): FD { return _.raw_fd; }
    /// Consume the guard and transfer descriptor ownership to the caller.
    fn intoFd(move _): FD { return _.raw_fd; }
    /// Deterministic RAII destructor closing the directory descriptor.
    ~init() { _.raw_fd.close(); }
}

/// RAII heap byte buffer for resolved paths (mirrors Rust `Vec<u8>`).
pub struct OwnedPathBuf {
    ptr: ([*]u8!)?,
    len_val: usize,
    cap_val: usize,

    static fn init(): OwnedPathBuf { return OwnedPathBuf{ ptr: null, len_val: 0, cap_val: 0 }; }
    static fn withCapacity(cap: usize): OwnedPathBuf {
        let buf = OwnedPathBuf.init();
        buf.reserve(cap);
        return move buf;
    }

    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }
    fn asSlice(): []const u8 {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        return "";
    }

    fn asZSlice(): [:0]const u8 {
        std.debug.assert(_.len_val > 0);
        if (p := _.ptr) {
            const zlen = _.len_val - 1;
            unsafe { std.debug.assert(p[zlen] == 0); return p[0..zlen :0]; }
        }
        return "";
    }

    fn reserve(*_, additional: usize) {
        const needed = _.len_val + additional;
        if (needed <= _.cap_val) return;
        let new_cap = if (_.cap_val == 0) @as(usize, 64) else _.cap_val * 2;
        while (new_cap < needed) new_cap = new_cap * 2;
        const next_buf = unsafe { bun.handleOom(bun.default_allocator.alloc(u8, new_cap)) };
        if (old_p := _.ptr) {
            if (_.len_val > 0) unsafe { @memcpy(next_buf[0.._.len_val], old_p[0.._.len_val]); }
            if (_.cap_val > 0) unsafe { bun.default_allocator.free(old_p[0.._.cap_val]); }
        }
        _.ptr = next_buf.ptr;
        _.cap_val = next_buf.len;
    }

    fn push(*_, b: u8) {
        _.reserve(1);
        if (_.ptr != null) {
            let p = _.ptr.?;
            unsafe { p[_.len_val] = b; }
            _.len_val += 1;
        }
    }

    fn extendFromSlice(*_, bytes: []const u8) {
        if (bytes.len == 0) return;
        _.reserve(bytes.len);
        if (p := _.ptr) {
            unsafe { @memcpy(p[_.len_val.._.len_val + bytes.len], bytes); }
            _.len_val += bytes.len;
        }
    }

    fn pop(*_): u8? {
        if (_.len_val == 0) return null;
        _.len_val -= 1;
        if (p := _.ptr) return unsafe { p[_.len_val] };
        return null;
    }

    fn truncate(*_, new_len: usize) { _.len_val = @min(_.len_val, new_len); }
    fn clear(*_) { _.len_val = 0; }

    /// Deterministic RAII destructor freeing the heap buffer.
    ~init() {
        if (p := _.ptr) {
            if (_.cap_val > 0) unsafe { bun.default_allocator.free(p[0.._.cap_val]); }
            _.ptr = null; _.len_val = 0; _.cap_val = 0;
        }
    }
}

/// Fixed stack buffer for NUL-terminated path arguments validated against `MAX_PATH_BYTES`.
struct ZPathBuf {
    buf: [bun.MAX_PATH_BYTES]u8,
    len_val: usize,
    fn asZSlice(): [:0]const u8 { return _.buf[0.._.len_val :0]; }
}

/// A `path` that would leave `dir` is `EXDEV`, and a symlink that is not followed `ELOOP` or `ENOTDIR`.
pub fn openat(dir: FD, path: [:0]const u8, flags: i32, mode: Mode, symlinks: Symlinks): Maybe(FD) {
    if (symlinks == .follow) return sys.openat(dir, path, flags, mode);
    const check = refuseAbsoluteAndDotDot(path, .open);
    if (check == .err) return Maybe(FD){ err: check.err };

    if (kernel_res := openatByKernel(dir, path, flags, mode, symlinks)) {
        if (kernel_res == .err) {
            const errno = kernel_res.err.getErrno();
            // `O_RESOLVE_BENEATH` opens what `RESOLVE_IN_ROOT` would, except where it refuses to leave `dir`.
            if (errno != .AGAIN && !(symlinks == .follow_as_root && errno == .XDEV)) return kernel_res;
        } else return kernel_res;
    }

    const no_sym = openWithoutSymlinks(dir, path, flags, mode);
    if (no_sym == .err) {
        const errno = no_sym.err.getErrno();
        if (!(symlinks != .refuse && (errno == .LOOP || errno == .NOTDIR || errno == .MLINK))) return no_sym;
    } else return no_sym;

    const resolved_res = resolveSymlinks(dir, path, flags, symlinks, .last);
    if (resolved_res == .err) return Maybe(FD){ err: resolved_res.err };
    const resolved = resolved_res.result;
    const final_res = openWithoutSymlinks(dir, resolved.asZSlice(), flags, mode);
    return if (final_res == .err) Maybe(FD){ err: final_res.err.withPath(path) } else final_res;
}

fn openWithoutSymlinks(dir: FD, path: [:0]const u8, flags: i32, mode: Mode): Maybe(FD) {
    if (Environment.isMac) return sys.openat(dir, path, flags | bun.O.NOFOLLOW_ANY, mode);
    return openComponentByComponent(dir, path, flags, mode);
}

/// Returns `null` where the kernel cannot enforce containment natively.
fn openatByKernel(dir: FD, path: [:0]const u8, flags: i32, mode: Mode, symlinks: Symlinks): Maybe(FD)? {
    if (Environment.isLinux) {
        const resolve: u64 = sys.RESOLVE_NO_MAGICLINKS | switch (symlinks) {
            .follow_as_root => sys.RESOLVE_IN_ROOT,
            .refuse => sys.RESOLVE_BENEATH | sys.RESOLVE_NO_SYMLINKS,
            else => sys.RESOLVE_BENEATH,
        };
        return sys.openat2IfAvailable(dir, path, flags, mode, resolve);
    }
    if (Environment.isMac) {
        const probe = kernelResolvesBeneath(dir);
        if (probe == .err) return Maybe(FD){ err: probe.err };
        if (!probe.result) return null;
        const resolve_flags = if (symlinks == .refuse) (O_RESOLVE_BENEATH | bun.O.NOFOLLOW_ANY) else O_RESOLVE_BENEATH;
        const res = sys.openat(dir, path, flags | resolve_flags, mode);
        return if (res == .err) Maybe(FD){ err: notCapableIsExdev(res.err) } else res;
    }
    return null;
}

/// Opens a directory beneath `dir` for name lookups (returned as RAII `OwnedDir`).
pub fn openDir(dir: FD, path: [:0]const u8, symlinks: Symlinks): Maybe(OwnedDir) {
    const res = openat(dir, path, SEARCH, 0, symlinks);
    if (res == .err) return Maybe(OwnedDir){ err: res.err };
    return Maybe(OwnedDir){ result: OwnedDir.fromFd(res.result) };
}

pub fn mkdirat(dir: FD, path: []const u8, mode: Mode, symlinks: Symlinks): Maybe(void) {
    const Ctx = struct { mode: Mode };
    const op = struct {
        static fn call(ctx: Ctx, parent: FD, name: [:0]const u8): Maybe(void) {
            return sys.mkdiratZ(parent, name, ctx.mode);
        }
    };
    return inParent(dir, path, symlinks, .mkdir, Ctx{ mode: mode }, op.call);
}

fn symlinkat(target: [:0]const u8, dir: FD, path: []const u8, symlinks: Symlinks): Maybe(void) {
    const Ctx = struct { target: [:0]const u8, orig_path: []const u8 };
    const op = struct {
        static fn call(ctx: Ctx, parent: FD, name: [:0]const u8): Maybe(void) {
            // No kernel makes `a/l` of `a/l/`, and a caller that checked the target took the link to be in `a/l`.
            if (ctx.orig_path.len > 0 && ctx.orig_path[ctx.orig_path.len - 1] == '/') {
                return Maybe(void){ err: Error.fromCode(.NOENT, .symlinkat).withPath(ctx.orig_path) };
            }
            return sys.symlinkat(ctx.target, parent, name);
        }
    };
    return inParent(dir, path, symlinks, .symlinkat, Ctx{ target: target, orig_path: path }, op.call);
}

/// Follows symlinks leading to `path` while they stay in `dir`, then asks `is_safe` about the resolved path.
pub fn symlinkatWhereSafe(target: [:0]const u8, dir: FD, path: []const u8, ctx: auto, comptime is_safe: anytype): Maybe(void) {
    const result = symlinkat(target, dir, path, .refuse);
    if (result != .err) return result;
    const slash = std.mem.lastIndexOfScalar(u8, path, '/') ?? return result;
    const errno = result.err.getErrno();
    if (errno != .LOOP && errno != .NOTDIR && errno != .MLINK) return result;
    const parent_z_res = makeZPath(path[0..slash], .symlinkat);
    if (parent_z_res == .err) return Maybe(void){ err: parent_z_res.err };
    const parent_z = parent_z_res.result;

    const resolved_res = resolveSymlinks(dir, parent_z.asZSlice(), 0, .follow_inside, .last);
    if (resolved_res == .err) return Maybe(void){ err: resolved_res.err };
    let resolved = resolved_res.result;
    * = resolved.pop();
    if (resolved.len() > 0 && resolved.asSlice()[resolved.len() - 1] != '/') resolved.push('/');
    resolved.extendFromSlice(path[slash + 1..]);
    if (!is_safe(ctx, resolved.asSlice())) {
        return Maybe(void){ err: Error.fromCode(.XDEV, .symlinkat).withPath(path) };
    }
    const final_res = symlinkat(target, dir, resolved.asSlice(), .refuse);
    return if (final_res == .err) Maybe(void){ err: final_res.err.withPath(path) } else final_res;
}

pub fn unlinkat(dir: FD, path: []const u8, symlinks: Symlinks): Maybe(void) {
    const Ctx = struct {};
    const op = struct {
        static fn call(ctx: Ctx, parent: FD, name: [:0]const u8): Maybe(void) {
            * = ctx;
            return sys.unlinkat(parent, name);
        }
    };
    return inParent(dir, path, symlinks, .unlink, Ctx{}, op.call);
}

/// Updates timestamps of a symlink itself, not of what it leads to.
pub fn lutimens(dir: FD, path: []const u8, atime: TimeLike, mtime: TimeLike): Maybe(void) {
    const Ctx = struct { atime: TimeLike, mtime: TimeLike };
    const op = struct {
        static fn call(ctx: Ctx, parent: FD, name: [:0]const u8): Maybe(void) {
            return sys.lutimensat(parent, name, ctx.atime, ctx.mtime);
        }
    };
    return inParent(dir, path, .follow_inside, .utimensat, Ctx{ atime: atime, mtime: mtime }, op.call);
}

/// `mkdir -p` beneath `dir` with symlink containment policy.
pub fn makePath(dir: FD, path: []const u8, symlinks: Symlinks): Maybe(void) {
    const trimmed = std.mem.trimRight(u8, path, "/");
    if (trimmed.len == 0) return Maybe(void).success;
    let pos: usize = 0;
    while (pos < trimmed.len) {
        const next_slash = std.mem.indexOfScalarPos(u8, trimmed, pos, '/') ?? trimmed.len;
        const prefix = trimmed[0..next_slash];
        if (prefix.len > 0) {
            const res = mkdirat(dir, prefix, 0o755, symlinks);
            if (res == .err && res.err.getErrno() != .EXIST) return res;
        }
        pos = next_slash + 1;
    }
    return Maybe(void).success;
}

/// No flag constrains how `f` resolves a path, and macOS follows a name that ends in `/`.
fn inParent(dir: FD, path_in: []const u8, symlinks: Symlinks, tag: Tag, ctx: auto, comptime f: anytype): Maybe(void) {
    if (symlinks == .follow) {
        const z_res = makeZPath(path_in, tag);
        if (z_res == .err) return Maybe(void){ err: z_res.err };
        return f(ctx, dir, z_res.result.asZSlice());
    }
    const check = refuseAbsoluteAndDotDot(path_in, tag);
    if (check == .err) return Maybe(void){ err: check.err };

    const path = std.mem.trimRight(u8, path_in, "/");
    const slash = std.mem.lastIndexOfScalar(u8, path, '/') ?? {
        const z_res = makeZPath(path, tag);
        if (z_res == .err) return Maybe(void){ err: z_res.err };
        return f(ctx, dir, z_res.result.asZSlice());
    };
    const parent_z_res = makeZPath(path[0..slash], tag);
    if (parent_z_res == .err) return Maybe(void){ err: parent_z_res.err };
    const parent_res = openDir(dir, parent_z_res.result.asZSlice(), symlinks);
    if (parent_res == .err) return Maybe(void){ err: parent_res.err };
    const parent = parent_res.result;

    const child_z_res = makeZPath(path[slash + 1..], tag);
    if (child_z_res == .err) return Maybe(void){ err: child_z_res.err };
    const res = f(ctx, parent.fd(), child_z_res.result.asZSlice());
    return if (res == .err) Maybe(void){ err: res.err.withPath(path) } else res;
}

/// `O_NOFOLLOW` covers only the last component, so each one is opened by a call of its own.
fn openComponentByComponent(dir: FD, path: [:0]const u8, flags: i32, mode: Mode): Maybe(FD) {
    let iter = std.mem.tokenizeScalar(u8, path, '/');
    let opened: OwnedDir? = null;
    while (name := iter.next()) {
        const current = if (d := opened) d.fd() else dir;
        if (iter.peek() == null) {
            // `tokenizeScalar` drops a trailing `/`, which the kernel takes to name a directory.
            let final_flags = flags;
            if (path.len > 0 && path[path.len - 1] == '/') {
                if ((flags & bun.O.CREAT) != 0) return Maybe(FD){ err: Error.fromCode(.ISDIR, .open).withPath(path) };
                final_flags = flags | bun.O.DIRECTORY;
            }
            const res = sys.openatA(current, name, final_flags | bun.O.NOFOLLOW, mode);
            return if (res == .err) Maybe(FD){ err: res.err.withPath(path) } else res;
        }
        const next_res = sys.openatA(current, name, SEARCH | bun.O.NOFOLLOW, 0);
        if (next_res == .err) return Maybe(FD){ err: next_res.err.withPath(path) };
        opened = OwnedDir.fromFd(next_res.result);
    }
    return Maybe(FD){ err: Error.fromCode(.NOENT, .open).withPath(path) };
}

/// Where `makePath` would make `path`, as long as the disk does not change. `.` for `dir` itself.
pub fn realPath(dir: FD, path: []const u8): Maybe(OwnedPathBuf) {
    const z_res = makeZPath(path, .open);
    if (z_res == .err) return Maybe(OwnedPathBuf){ err: z_res.err };
    const resolved_res = resolveSymlinks(dir, z_res.result.asZSlice(), 0, .follow_inside, .any);
    if (resolved_res == .err) return Maybe(OwnedPathBuf){ err: resolved_res.err };
    let resolved = resolved_res.result;
    * = resolved.pop();
    return Maybe(OwnedPathBuf){ result: move resolved };
}

fn readLinkChecked(dir: FD, resolved: *OwnedPathBuf, target_buf: []u8, lookups: *usize): Maybe(usize) {
    let slashes: usize = 0;
    for (b of resolved.asSlice()) { if (b == '/') slashes += 1; }
    lookups.* += slashes + 1;
    if (lookups.* > LOOKUPS_LIMIT) return Maybe(usize){ err: Error.fromCode(.LOOP, .open) };
    resolved.push(0);
    const res = sys.readlinkat(dir, resolved.asZSlice(), target_buf);
    * = resolved.pop();
    return if (res == .err) Maybe(usize){ err: res.err } else Maybe(usize){ result: res.result.len };
}

/// `path` without its symlinks and with a trailing NUL.
/// Only operations that refuse symlinks may use it: the disk can change after this has read it.
fn resolveSymlinks(dir: FD, path: [:0]const u8, flags: i32, symlinks: Symlinks, missing: Missing): Maybe(OwnedPathBuf) {
    let lookups: usize = 0;
    const exclusive = (flags & (bun.O.CREAT | bun.O.EXCL)) == (bun.O.CREAT | bun.O.EXCL);
    let target_buf: [bun.MAX_PATH_BYTES]u8 = undefined;
    let resolved = OwnedPathBuf.withCapacity(path.len + 3);
    let tail: Tail = .nothing;
    let spliced = OwnedPathBuf.init();
    let rest: []const u8 = path;
    let followed: u32 = 0;

    while (true) {
        rest = std.mem.trimLeft(u8, rest, "/");
        const sep_idx = std.mem.indexOfScalar(u8, rest, '/') ?? rest.len;
        const name = rest[0..sep_idx];
        const after = rest[sep_idx..];
        const parent_len = resolved.len();
        if (name.len == 0) break;
        if (std.mem.eql(u8, name, ".") || std.mem.eql(u8, name, "..")) {
            // The kernel looks these up in a directory, and `EINVAL` says that `x/.` is one.
            if (!resolved.isEmpty() && tail != .dot) {
                resolved.extendFromSlice("/.");
                const looked_up = readLinkChecked(dir, *resolved, target_buf[0..], *lookups);
                resolved.truncate(parent_len);
                if (looked_up == .err && looked_up.err.getErrno() != .INVAL) {
                    return Maybe(OwnedPathBuf){ err: looked_up.err.withPath(path) };
                }
            }
            if (std.mem.eql(u8, name, "..")) {
                if (resolved.isEmpty() && symlinks != .follow_as_root) {
                    return Maybe(OwnedPathBuf){ err: Error.fromCode(.XDEV, .open).withPath(path) };
                }
                resolved.truncate(std.mem.lastIndexOfScalar(u8, resolved.asSlice(), '/') ?? 0);
            }
            tail = .dot;
            rest = after;
            continue;
        }
        if (!resolved.isEmpty()) resolved.push('/');
        resolved.extendFromSlice(name);
        const is_last = std.mem.trimLeft(u8, after, "/").len == 0;
        const may_be_missing = is_last || missing == .any;
        const link_res = readLinkChecked(dir, *resolved, target_buf[0..], *lookups);
        let link_len: usize = 0;
        if (link_res == .result) {
            // `O_EXCL` is about the symlink itself.
            if (is_last && exclusive) {
                tail = if (after.len == 0) .nothing else .slash;
                rest = after;
                continue;
            }
            link_len = link_res.result;
        } else {
            const errno = link_res.err.getErrno();
            if (errno != .INVAL && !(may_be_missing && errno == .NOENT)) {
                return Maybe(OwnedPathBuf){ err: link_res.err.withPath(path) };
            }
            tail = if (after.len == 0) .nothing else .slash;
            rest = after;
            continue;
        }
        resolved.truncate(parent_len);
        followed += 1;
        if (followed > SYMLINKS_LIMIT) return Maybe(OwnedPathBuf){ err: Error.fromCode(.LOOP, .open).withPath(path) };
        if (link_len == 0) return Maybe(OwnedPathBuf){ err: Error.fromCode(.NOENT, .open).withPath(path) };
        if (target_buf[0] == '/') {
            if (symlinks == .follow_as_root) resolved.clear() else return Maybe(OwnedPathBuf){ err: Error.fromCode(.XDEV, .open).withPath(path) };
        }
        let next_buf = OwnedPathBuf.withCapacity(link_len + after.len);
        next_buf.extendFromSlice(target_buf[0..link_len]);
        next_buf.extendFromSlice(after);
        spliced = move next_buf;
        rest = spliced.asSlice();
    }

    if (resolved.isEmpty()) { resolved.push('.'); }
    else if (tail == .slash) { resolved.push('/'); }
    else if (tail == .dot) { resolved.extendFromSlice("/."); }
    resolved.push(0);
    return Maybe(OwnedPathBuf){ result: move resolved };
}

fn refuseAbsoluteAndDotDot(path: []const u8, tag: Tag): Maybe(void) {
    if (path.len > 0 && path[0] == '/') return Maybe(void){ err: Error.fromCode(.XDEV, tag).withPath(path) };
    if (std.mem.indexOf(u8, path, "..") != null) {
        let parts = std.mem.splitScalar(u8, path, '/');
        while (comp := parts.next()) {
            if (std.mem.eql(u8, comp, "..")) return Maybe(void){ err: Error.fromCode(.XDEV, tag).withPath(path) };
        }
    }
    return Maybe(void).success;
}

/// The kernel's limit also holds where the components are opened one by one.
fn makeZPath(path: []const u8, tag: Tag): Maybe(ZPathBuf) {
    if (path.len >= bun.MAX_PATH_BYTES) return Maybe(ZPathBuf){ err: Error.fromCode(.NAMETOOLONG, tag).withPath(path) };
    let out = ZPathBuf{ buf: undefined, len_val: path.len };
    if (path.len > 0) @memcpy(out.buf[0..path.len], path);
    out.buf[path.len] = 0;
    return Maybe(ZPathBuf){ result: out };
}

fn kernelMayResolve(): bool {
    return !bun.env_var.feature_flag.BUN_FEATURE_FLAG_DISABLE_RESOLVE_BENEATH.get();
}

/// Cached probe state for macOS 26 `O_RESOLVE_BENEATH` semantics (`0` = unknown, `1` = false, `2` = true).
let macos_resolve_beneath_cache = std.atomic.Value(u8).init(0);

/// Refusing to leave `dir` the way macOS 26 does. 15.4 documents other semantics, and older kernels ignore the flag.
fn kernelResolvesBeneath(dir: FD): Maybe(bool) {
    const cached = macos_resolve_beneath_cache.load(.acquire);
    if (cached != 0) return Maybe(bool){ result: cached == 2 };
    let known = false;
    if (kernelMayResolve()) {
        const probe = sys.openat(dir, "..", SEARCH | O_RESOLVE_BENEATH, 0);
        if (probe == .result) {
            probe.result.close();
            known = false;
        } else {
            const raw_errno = @intFromEnum(probe.err.getErrno());
            if (raw_errno == ENOTCAPABLE) {
                known = true;
            } else {
                const e = probe.err.getErrno();
                // These say nothing about the flag, so they are not remembered.
                if (e == .MFILE || e == .NFILE || e == .NOMEM || e == .BADF || e == .NOTDIR || e == .IO || e == .STALE || e == .TIMEDOUT) {
                    return Maybe(bool){ err: probe.err };
                }
                known = false;
            }
        }
    }
    macos_resolve_beneath_cache.store(if (known) 2 else 1, .release);
    return Maybe(bool){ result: known };
}

fn notCapableIsExdev(err_in: Error): Error {
    let err = err_in;
    if (Environment.isMac && @intFromEnum(err.getErrno()) == ENOTCAPABLE) err.errno = @intFromEnum(E.XDEV);
    return err;
}
