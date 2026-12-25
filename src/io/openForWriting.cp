// Source: bun-v1.5.0 src/io/openForWriting.rs | Eco: standalone
import * as bun from "bun";
import * as std from "std";
const Environment = bun.Environment;
type SentinelConstU8 = [:0]const u8;
type SentinelU8 = [:0]u8;

/// Not meaningful on Windows, where nothing reads it.
pub enum WriteTarget {
    file,
    pipe,
    socket,
    tty,

    fn isPollable(): bool { return _ != .file; }
}

pub struct OpenedForWriting {
    fd: bun.FD,
    target: WriteTarget,
    nonblocking: bool,
}

pub fn openForWritingTarget(
    dir: bun.FD,
    input_path: anytype,
    input_flags: i32,
    mode: bun.Mode,
    force_sync: bool,
    comptime isPollable: *const fn (mode: bun.Mode) bool,
): bun.sys.Maybe(OpenedForWriting) {
    return openForWritingTargetImpl(dir, input_path, input_flags, mode, force_sync, isPollable, bun.sys.openat);
}

pub fn openForWritingTargetImpl(
    dir: bun.FD,
    input_path: anytype,
    input_flags: i32,
    mode: bun.Mode,
    force_sync: bool,
    comptime isPollable: *const fn (mode: bun.Mode) bool,
    comptime openat: *const fn (dir: bun.FD, path: [:0]const u8, flags: i32, mode: bun.Mode) bun.sys.Maybe(bun.FD),
): bun.sys.Maybe(OpenedForWriting) {
    const PathT = @TypeOf(input_path);
    if (PathT != bun.webcore.PathOrFileDescriptor && PathT != SentinelConstU8 && PathT != SentinelU8) {
        @compileError("Only string or PathOrFileDescriptor is supported but got: " + @typeName(PathT));
    }

    let is_nonblocking = false;
    const result = if (PathT == bun.webcore.PathOrFileDescriptor) {
        match (input_path) {
            .path(path) => (brk: {
                is_nonblocking = true;
                break :brk bun.sys.openatA(dir, path.slice(), input_flags, mode);
            }),
            .fd(fd_) => bun.sys.dupWithFlags(fd_, 0),
        }
    } else {
        openat(dir, input_path, input_flags, mode)
    };
    const fd = match (result) {
        .err(e) => return .{ .err = e },
        .result(fd_val) => fd_val,
    };

    if (comptime (Environment.isPosix)) {
        const stat = match (bun.sys.fstat(fd)) {
            .err(e) => {
                fd.close();
                return .{ .err = e };
            },
            .result(s) => s,
        };
        const target: WriteTarget = if (std.posix.S.ISSOCK(stat.mode))
            .socket
        else if (isPollable(stat.mode))
            .pipe
        else if (std.posix.isatty(fd.native()))
            .tty
        else
            .file;

        if (force_sync || target == .tty) {
            // As in Node: https://github.com/nodejs/node/pull/1771#issuecomment-119351671
            * = bun.sys.updateNonblocking(fd, false);
            is_nonblocking = false;
        } else if (!is_nonblocking) {
            const flags = match (bun.sys.getFcntlFlags(fd)) {
                .result(fl) => fl,
                .err(e) => {
                    fd.close();
                    return .{ .err = e };
                },
            };
            is_nonblocking = (flags & (bun.O.NONBLOCK as @TypeOf(flags))) != 0;
            if (!is_nonblocking) {
                if (bun.sys.setNonblocking(fd) == .result) {
                    is_nonblocking = true;
                }
            }
        }
        return .{ .result = OpenedForWriting{ fd: fd, target: target, nonblocking: is_nonblocking && target.isPollable() } };
    }

    if (comptime (Environment.isWindows)) {
        const target: WriteTarget = if ((bun.windows.GetFileType(fd.cast()) & bun.windows.FILE_TYPE_PIPE) != 0 && !force_sync) .pipe else .file;
        return .{ .result = OpenedForWriting{ fd: fd, target: target, nonblocking: false } };
    }
}

pub fn openForWriting(
    dir: bun.FD,
    input_path: anytype,
    input_flags: i32,
    mode: bun.Mode,
    pollable: *bool,
    is_socket: *bool,
    force_sync: bool,
    out_nonblocking: *bool,
    comptime Ctx: type,
    ctx: auto,
    comptime onForceSyncOrIsaTTY: *const fn (Ctx),
    comptime isPollable: *const fn (mode: bun.Mode) bool,
): bun.sys.Maybe(bun.FD) {
    return openForWritingImpl(
        dir, input_path, input_flags, mode, pollable, is_socket,
        force_sync, out_nonblocking, Ctx, ctx, onForceSyncOrIsaTTY, isPollable, bun.sys.openat,
    );
}

pub fn openForWritingImpl(
    dir: bun.FD,
    input_path: anytype,
    input_flags: i32,
    mode: bun.Mode,
    pollable: *bool,
    is_socket: *bool,
    force_sync: bool,
    out_nonblocking: *bool,
    comptime Ctx: type,
    ctx: auto,
    comptime onForceSyncOrIsaTTY: *const fn (Ctx),
    comptime isPollable: *const fn (mode: bun.Mode) bool,
    comptime openat: *const fn (dir: bun.FD, path: [:0]const u8, flags: i32, mode: bun.Mode) bun.sys.Maybe(bun.FD),
): bun.sys.Maybe(bun.FD) {
    * = Ctx;
    const opened = match (openForWritingTargetImpl(dir, input_path, input_flags, mode, force_sync, isPollable, openat)) {
        .err(e) => return .{ .err = e },
        .result(res) => res,
    };

    pollable.* = opened.target.isPollable();
    if (comptime (Environment.isPosix)) {
        is_socket.* = opened.target == .socket;
        if (opened.target == .tty) {
            if (Ctx == void) {
                onForceSyncOrIsaTTY(undefined);
            } else {
                onForceSyncOrIsaTTY(ctx);
            }
        }
        out_nonblocking.* = opened.nonblocking;
    }
    return .{ .result = opened.fd };
}
