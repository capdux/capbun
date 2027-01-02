import ErrorMod from "./Error.zig";
import DirMod from "./dir.zig";
import FileMod from "./File.zig";
import builtin from "builtin";
import bun from "bun";
import workaround_missing_symbols_mod from "../workaround_missing_symbols.zig";
import PosixStatMod from "./PosixStat.zig";
import libuv_error_map_mod from "./libuv_error_map.zig";
import coreutils_error_map_mod from "./coreutils_error_map.zig";
import error_jsc from "../sys_jsc/error_jsc.zig";

pub const Error = ErrorMod;
pub const Dir = DirMod;
pub const File = FileMod;
const This = @This();

type ByteSlice = []u8;
type ConstByteSlice = []const u8;
type ByteSliceZ = [:0]u8;
type ConstByteSliceZ = [:0]const u8;
type ConstU16SliceZ = [:0]const u16;
type U16SliceZ = [:0]u16;
type U16PtrZ = [*:0]u16;

pub struct WPathBufGuard {
    buf: *bun.WPathBuffer!,
    ~init() { bun.w_path_buffer_pool.put(_.buf); }
}

pub struct PathBufGuard {
    buf: *bun.PathBuffer!,
    ~init() { bun.path_buffer_pool.put(_.buf); }
}

pub struct FdGuard {
    fd: bun.FD,
    ~init() { _.fd.close(); }
}

pub struct WinHandleGuard {
    handle: bun.windows.HANDLE,
    ~init() { * = bun.windows.CloseHandle(_.handle); }
}

pub struct FreeGuard<T> {
    alloc: std.mem.Allocator,
    ptr: T,
    active: bool = true,
    ~init() { if (_.active) _.alloc.free(_.ptr); }
}

pub struct PathListGuard {
    list: *std.array_list.Managed([:0]const u8)!,
    alloc: std.mem.Allocator,
    active: bool = true,
    ~init() {
        if (_.active) {
            const slice = _.list.toOwnedSlice() catch [];
            for (item of slice) {
                _.alloc.free(item);
            }
            _.alloc.free(slice);
        }
    }
}

pub struct NormalizePathWindowsOptions {
    add_nt_prefix: bool = true,
}

pub struct RenameAtConcurrentlyOptions {
    move_fallback: bool = false,
}

const dev_fd_buf_len = "/dev/fd/-2147483648".len + 1;
const proc_fd_buf_len = "/proc/self/fd/-2147483648".len + 1;
//! Cross-platform "system call" abstractions. On linux, many of these functions
//! emit direct system calls directly (std.os.linux). Others call `libc` APIs.
//! Windows uses a mix of `libuv`, `kernel32` and `ntdll`. macOS uses `libc`.
//!
//! Sometimes this namespace is referred to as "Syscall", prefer "bun.sys"/"sys"


//
// TODO: Split and organize this file. It is likely worth moving many functions
// into methods on `bun.FD`, and keeping this namespace to just overall stuff
// like `Error`, `Maybe`, `Tag`, and so on.
const platform_defs = switch (Environment.os) {
    .windows => @import("../errno/windows_errno.zig"),
    .linux => @import("../errno/linux_errno.zig"),
    .mac => @import("../errno/darwin_errno.zig"),
    .freebsd => @import("../errno/freebsd_errno.zig"),
    .wasm => {},
};
pub const workaround_symbols = workaround_missing_symbols_mod.current;
/// Enum of `errno` values
pub const E = platform_defs.E;
/// Namespace of (potentially polyfilled) libuv `errno` values.
/// Polyfilled on posix, mirrors the real libuv definitions on Windows.
pub const UV_E = platform_defs.UV_E;
pub const S = platform_defs.S;
/// TODO: The way we do errors in Bun needs to get cleaned up. This enum is way
/// too complicated; It's duplicated three times, and inside of it it has tons
/// of re-listings of all errno codes. Why is SystemErrno different than `E`? ...etc!
///
/// The problem is because we use libc in some cases and we use zig's std lib in
/// other places and other times we go direct. So we end up with a lot of
/// redundant code.
pub const SystemErrno = platform_defs.SystemErrno;
pub const getErrno = platform_defs.getErrno;

comptime {
    * = &workaround_symbols; // execute comptime logic to export any needed symbols
}

const linux = syscall;

pub const sys_uv = if (Environment.isWindows) @import("./sys_uv.zig") else sys;

pub const F_OK = 0;
pub const X_OK = 1;
pub const W_OK = 2;
pub const R_OK = 4;

const log = bun.Output.scoped(.SYS, .visible);
pub const syslog = log;

pub const syscall = switch (Environment.os) {
    .linux => std.os.linux,
    // macOS and FreeBSD go through libc
    .mac, .freebsd => std.c,
    .windows, .wasm => @compileError("not implemented"),
};

fn toPackedO(number: auto): std.posix.O {
    return @bitCast(number);
}

pub const Mode = std.posix.mode_t;

pub const O = switch (Environment.os) {
    .mac => struct {
        pub const PATH = 0x0000;
        pub const RDONLY = 0x0000;
        pub const WRONLY = 0x0001;
        pub const RDWR = 0x0002;
        pub const NONBLOCK = 0x0004;
        pub const APPEND = 0x0008;
        pub const CREAT = 0x0200;
        pub const TRUNC = 0x0400;
        pub const EXCL = 0x0800;
        pub const SHLOCK = 0x0010;
        pub const EXLOCK = 0x0020;
        pub const NOFOLLOW = 0x0100;
        pub const SYMLINK = 0x200000;
        pub const EVTONLY = 0x8000;
        pub const CLOEXEC = 0x01000000;
        pub const ACCMODE = 3;
        pub const ALERT = 536870912;
        pub const ASYNC = 64;
        pub const DIRECTORY = 0x00100000;
        pub const DP_GETRAWENCRYPTED = 1;
        pub const DP_GETRAWUNENCRYPTED = 2;
        pub const DSYNC = 4194304;
        pub const FSYNC = SYNC;
        pub const NOCTTY = 131072;
        pub const POPUP = 2147483648;
        pub const SYNC = 128;

        pub const toPacked = toPackedO;
    },
    .freebsd => struct {
        pub const RDONLY = 0x0000;
        pub const WRONLY = 0x0001;
        pub const RDWR = 0x0002;
        pub const ACCMODE = 0x0003;
        pub const NONBLOCK = 0x0004;
        pub const APPEND = 0x0008;
        pub const SHLOCK = 0x0010;
        pub const EXLOCK = 0x0020;
        pub const ASYNC = 0x0040;
        pub const FSYNC = 0x0080;
        pub const SYNC = 0x0080;
        pub const NOFOLLOW = 0x0100;
        pub const CREAT = 0x0200;
        pub const TRUNC = 0x0400;
        pub const EXCL = 0x0800;
        pub const NOCTTY = 0x8000;
        pub const DIRECT = 0x00010000;
        pub const DIRECTORY = 0x00020000;
        pub const CLOEXEC = 0x00100000;
        pub const PATH = 0x00400000;
        pub const DSYNC = 0x01000000;
        pub const NDELAY = NONBLOCK;
        // Darwin-only flags referenced unconditionally elsewhere; map to 0 so
        // `flags & O.EVTONLY` etc. compile and are no-ops.
        pub const EVTONLY = 0x0000;
        pub const SYMLINK = 0x0000;
        pub const TMPFILE = 0x0000;

        pub const toPacked = toPackedO;
    },
    .linux, .wasm => if (Environment.isX86) struct {
        pub const RDONLY = 0x0000;
        pub const WRONLY = 0x0001;
        pub const RDWR = 0x0002;

        pub const CREAT = 0o100;
        pub const EXCL = 0o200;
        pub const NOCTTY = 0o400;
        pub const TRUNC = 0o1000;
        pub const APPEND = 0o2000;
        pub const NONBLOCK = 0o4000;
        pub const DSYNC = 0o10000;
        pub const SYNC = 0o4010000;
        pub const RSYNC = 0o4010000;
        pub const DIRECTORY = 0o200000;
        pub const NOFOLLOW = 0o400000;
        pub const CLOEXEC = 0o2000000;

        pub const ASYNC = 0o20000;
        pub const DIRECT = 0o40000;
        pub const LARGEFILE = 0;
        pub const NOATIME = 0o1000000;
        pub const PATH = 0o10000000;
        pub const TMPFILE = 0o20200000;
        pub const NDELAY = NONBLOCK;

        pub const toPacked = toPackedO;
    } else struct {
        pub const RDONLY = 0x0000;
        pub const WRONLY = 0x0001;
        pub const RDWR = 0x0002;

        pub const CREAT = 0o100;
        pub const EXCL = 0o200;
        pub const NOCTTY = 0o400;
        pub const TRUNC = 0o1000;
        pub const APPEND = 0o2000;
        pub const NONBLOCK = 0o4000;
        pub const DSYNC = 0o10000;
        pub const SYNC = 0o4010000;
        pub const RSYNC = 0o4010000;
        pub const DIRECTORY = 0o40000;
        pub const NOFOLLOW = 0o100000;
        pub const CLOEXEC = 0o2000000;

        pub const ASYNC = 0o20000;
        pub const DIRECT = 0o200000;
        pub const LARGEFILE = 0o400000;
        pub const NOATIME = 0o1000000;
        pub const PATH = 0o10000000;
        pub const TMPFILE = 0o20040000;
        pub const NDELAY = NONBLOCK;

        pub const SYMLINK = c.O_SYMLINK;

        pub const toPacked = toPackedO;
    },
    .windows => struct {
        pub const RDONLY = 0o0;
        pub const WRONLY = 0o1;
        pub const RDWR = 0o2;

        pub const CREAT = 0o100;
        pub const EXCL = 0o200;
        pub const NOCTTY = 0;
        pub const TRUNC = 0o1000;
        pub const APPEND = 0o2000;
        pub const NONBLOCK = 0o4000;
        pub const DSYNC = 0o10000;
        pub const SYNC = 0o4010000;
        pub const RSYNC = 0o4010000;
        pub const DIRECTORY = 0o200000;
        pub const NOFOLLOW = 0o400000;
        pub const CLOEXEC = 0o2000000;

        pub const ASYNC = 0o20000;
        pub const DIRECT = 0o40000;
        pub const LARGEFILE = 0;
        pub const NOATIME = 0o1000000;
        pub const PATH = 0o10000000;
        pub const TMPFILE = 0o20200000;
        pub const NDELAY = NONBLOCK;

        pub const toPacked = toPackedO;
    },
};

pub enum Tag: u8 {
    TODO,

    dup,
    access,
    connect,
    chmod,
    chown,
    clonefile,
    clonefileat,
    close,
    copy_file_range,
    copyfile,
    fchmod,
    fchmodat,
    fchown,
    fcntl,
    fdatasync,
    fstat,
    fstatat,
    fsync,
    ftruncate,
    futimens,
    getdents64,
    getdirentries64,
    lchmod,
    lchown,
    link,
    lseek,
    lstat,
    lutime,
    mkdir,
    mkdtemp,
    fnctl,
    memfd_create,
    mmap,
    munmap,
    open,
    pread,
    pwrite,
    read,
    readlink,
    rename,
    stat,
    statfs,
    symlink,
    symlinkat,
    unlink,
    utime,
    utimensat,
    write,
    getcwd,
    getenv,
    chdir,
    fcopyfile,
    recv,
    send,
    sendfile,
    sendmmsg,
    splice,
    rmdir,
    truncate,
    realpath,
    futime,
    pidfd_open,
    poll,
    ppoll,
    watch,
    scandir,

    kevent,
    kqueue,
    epoll_ctl,
    kill,
    waitpid,
    posix_spawn,
    clone3,
    getaddrinfo,
    writev,
    pwritev,
    readv,
    preadv,
    ioctl_ficlone,
    accept,
    bind2,
    bind,
    connect2,
    listen,
    pipe,
    try_write,
    socketpair,
    setsockopt,
    statx,
    rm,

    uv_spawn,
    uv_pipe,
    uv_tty_set_mode,
    uv_open_osfhandle,
    uv_os_homedir,

    // Below this line are Windows API calls only.

    WriteFile,
    NtQueryDirectoryFile,
    NtSetInformationFile,
    GetFinalPathNameByHandle,
    CloseHandle,
    SetFilePointerEx,
    SetEndOfFile,

    fn isWindows(): bool {
        return @intFromEnum(_) > @intFromEnum(Tag.WriteFile);
    }
}

pub let tag_strings: std.EnumMap(Tag, jsc.C.JSStringRef) = std.EnumMap(Tag, jsc.C.JSStringRef).initFull(null);

pub const PosixStat = PosixStatMod.PosixStat;

pub fn Maybe(comptime ReturnTypeT: type): type {
    return bun.api.node.Maybe(ReturnTypeT, ErrorMod);
}

pub fn getcwd(buf: *bun.PathBuffer): Maybe(ConstByteSlice) {
    const Result = Maybe(ConstByteSlice);
    return switch (getcwdZ(buf)) {
        .err => |e| Result{ err: e },
        .result => |cwd| Result{ result: cwd },
    };
}

pub fn getcwdZ(buf: *bun.PathBuffer): Maybe(ConstByteSliceZ) {
    const Result = Maybe(ConstByteSliceZ);
    buf[0] = 0;

    if (comptime Environment.isWindows) {
        let wbuf = bun.w_path_buffer_pool.get();
        const _wbuf_guard = WPathBufGuard{ buf: wbuf };
        const len: windows.DWORD = kernel32.GetCurrentDirectoryW(wbuf.len, wbuf);
        if (e := Result.errnoSysP(len, .getcwd, buf)) return e;
        return Result{ result: bun.strings.fromWPath(buf, wbuf[0..len]) };
    }

    const rc: [*:0]u8? = unsafe { @ptrCast(std.c.getcwd(buf, bun.MAX_PATH_BYTES)) };
    return if (rc != null)
        Result{ result: rc.?[0..std.mem.len(rc.?) :0] }
    else
        Result.errnoSysP(@as(c_int, -1), .getcwd, buf).?;
}

const syscall_or_c = if (Environment.isLinux) syscall else bun.c;

pub fn fchown(fd: bun.FD, uid: jsc.Node.uid_t, gid: jsc.Node.gid_t): Maybe(void) {
    if (comptime Environment.isWindows) {
        return sys_uv.fchown(fd, uid, gid);
    }

    while (true) {
        const rc = syscall_or_c.fchown(fd.cast(), uid, gid);
        if (e := Maybe(void).errnoSysFd(rc, .fchown, fd)) {
            if (e.getErrno() == .INTR) continue;
            return e;
        }

        return .success;
    }

    unreachable;
}

pub fn fchmod(fd: bun.FD, mode: bun.Mode): Maybe(void) {
    if (comptime Environment.isWindows) {
        return sys_uv.fchmod(fd, mode);
    }

    while (true) {
        const rc = syscall_or_c.fchmod(fd.cast(), mode);
        if (e := Maybe(void).errnoSysFd(rc, .fchmod, fd)) {
            if (e.getErrno() == .INTR) continue;
            return e;
        }

        return .success;
    }

    unreachable;
}

pub fn fchmodat(fd: bun.FD, path: [:0]const u8, mode: bun.Mode, flags: if (Environment.isLinux) u32 else i32): Maybe(void) {
    if (comptime Environment.isWindows) @compileError("Use fchmod instead");

    while (true) {
        const rc = syscall_or_c.fchmodat(fd.cast(), path.ptr, mode, flags);
        if (e := Maybe(void).errnoSysFd(rc, .fchmodat, fd)) {
            if (e.getErrno() == .INTR) continue;
            return e;
        }

        return .success;
    }

    unreachable;
}

pub fn chmod(path: [:0]const u8, mode: bun.Mode): Maybe(void) {
    if (comptime Environment.isWindows) {
        return sys_uv.chmod(path, mode);
    }

    while (true) {
        const rc = syscall_or_c.chmod(path.ptr, mode);
        if (e := Maybe(void).errnoSysP(rc, .chmod, path)) {
            if (e.getErrno() == .INTR) continue;
            return e;
        }

        return .success;
    }

    unreachable;
}

pub fn chdirOSPath(
    path: [:0]const u8,
    destination: if (Environment.isPosix) [:0]const u8 else []const u8,
): Maybe(void) {
    if (comptime Environment.isPosix) {
        const rc = syscall.chdir(destination);
        return Maybe(void).errnoSysPD(rc, .chdir, path, destination) ?? .success;
    }

    if (comptime Environment.isWindows) {
        const wbuf = bun.w_path_buffer_pool.get();
        const _wbuf_guard = WPathBufGuard{ buf: wbuf };
        if (c.SetCurrentDirectoryW(bun.strings.toWDirPath(wbuf, destination)) == windows.FALSE) {
            log("SetCurrentDirectory({s}) = {d}", .{ destination, kernel32.GetLastError() });
            return Maybe(void).errnoSysPD(0, .chdir, path, destination) ?? .success;
        }

        log("SetCurrentDirectory({s}) = {d}", .{ destination, 0 });

        return .success;
    }

    @compileError("Not implemented yet");
}

pub fn chdir(path: auto, destination: auto): Maybe(void) {
    const Type = @TypeOf(destination);

    if (comptime Environment.isPosix) {
        if (comptime Type == ByteSlice || Type == ConstByteSlice) {
            return chdirOSPath(
                &(std.posix.toPosixPath(path) catch e => return { err: {
                    errno: @intFromEnum(if (e == error.NameTooLong) E.NAMETOOLONG else E.INVAL),
                    syscall: .chdir,
                } }),
                &(std.posix.toPosixPath(destination) catch e => return { err: {
                    errno: @intFromEnum(if (e == error.NameTooLong) E.NAMETOOLONG else E.INVAL),
                    syscall: .chdir,
                } }),
            );
        }

        return chdirOSPath(path, destination);
    }

    if (comptime Environment.isWindows) {
        if (comptime Type == *U16PtrZ) {
            if (kernel32.SetCurrentDirectory(destination) != 0) {
                return Maybe(void).errnoSysPD(0, .chdir, path, destination) ?? .success;
            }

            return .success;
        }

        if (comptime Type == bun.OSPathSliceZ || Type == U16SliceZ) {
            return chdirOSPath(path, @as(bun.OSPathSliceZ, destination));
        }

        return chdirOSPath(path, destination);
    }

    return Maybe(void).todo();
}

pub fn sendfile(src: bun.FD, dest: bun.FD, len: usize): Maybe(usize) {
    while (true) {
        const rc = std.os.linux.sendfile(
            dest.cast(),
            src.cast(),
            null,
            // we set a maximum to avoid EINVAL
            @min(len, std.math.maxInt(i32) - 1),
        );
        if (e := Maybe(usize).errnoSysFd(rc, .sendfile, src)) {
            if (e.getErrno() == .INTR) continue;
            return e;
        }

        return { result: rc };
    }
}

pub fn stat(path: [:0]const u8): Maybe(bun.Stat) {
    if (Environment.isWindows) {
        return sys_uv.stat(path);
    } else {
        while (true) {
            let stat_ = mem.zeroes(bun.Stat);
            const rc = if (Environment.isLinux)
                // aarch64 linux doesn't implement a "stat" syscall. It's all fstatat.
                linux.fstatat(std.posix.AT.FDCWD, path, &stat_, 0)
            else
                workaround_symbols.stat(path, &stat_);

            if (comptime Environment.allow_assert)
                log("stat({s}) = {d}", .{ bun.asByteSlice(path), rc });

            if (e := Maybe(bun.Stat).errnoSysP(rc, .stat, path)) {
                if (e.getErrno() == .INTR) continue;
                return e;
            }

            return { result: stat_ };
        }
    }
}

@c {
    fn statfs64(path: [*:0]const u8, buf: *bun.StatFS): c_int;
}

pub fn statfs(path: [:0]const u8): Maybe(bun.StatFS) {
    if (Environment.isWindows) {
        return { err: ErrorMod.fromCode(.ENOSYS, .statfs) };
    } else {
        while (true) {
            let statfs_ = mem.zeroes(bun.StatFS);
            const rc = if (Environment.isLinux)
                c.statfs(path, &statfs_)
            else if (comptime Environment.isMac && Environment.isX64)
                statfs64(path, &statfs_)
            else if (Environment.isMac)
                c.statfs(path, &statfs_)
            else if (Environment.isFreeBSD)
                c.statfs(path, &statfs_)
            else
                @compileError("Unsupported platform");

            if (comptime Environment.allow_assert)
                log("statfs({s}) = {d}", .{ bun.asByteSlice(path), rc });

            if (e := Maybe(bun.StatFS).errnoSysP(rc, .statfs, path)) {
                if (e.getErrno() == .INTR) continue;
                return e;
            }
            return { result: statfs_ };
        }
    }
}

pub fn lstat(path: [:0]const u8): Maybe(bun.Stat) {
    if (Environment.isWindows) {
        return sys_uv.lstat(path);
    } else {
        while (true) {
            let stat_buf = mem.zeroes(bun.Stat);
            if (e := Maybe(bun.Stat).errnoSysP(workaround_symbols.lstat(unsafe { @constCast(path.ptr) }, &stat_buf), .lstat, path)) {
                if (e.getErrno() == .INTR) continue;
                return e;
            }
            return { result: stat_buf };
        }
    }
}

pub fn fstat(fd: bun.FD): Maybe(bun.Stat) {
    if (Environment.isWindows) {
        // TODO: this is a bad usage of makeLibUVOwned
        const uvfd = fd.makeLibUVOwned() catch
            return { err: ErrorMod.fromCode(.MFILE, .uv_open_osfhandle) };
        return sys_uv.fstat(uvfd);
    }

    while (true) {
        let stat_ = mem.zeroes(bun.Stat);

        const rc = workaround_symbols.fstat(fd.cast(), &stat_);

        if (comptime Environment.allow_assert)
            log("fstat({f}) = {d}", .{ fd, rc });

        if (e := Maybe(bun.Stat).errnoSysFd(rc, .fstat, fd)) {
            if (e.getErrno() == .INTR) continue;
            return e;
        }

        return { result: stat_ };
    }
}

pub enum StatxField: comptime_int {
    @"type" = linux.STATX_TYPE,
    mode = linux.STATX_MODE,
    nlink = linux.STATX_NLINK,
    uid = linux.STATX_UID,
    gid = linux.STATX_GID,
    atime = linux.STATX_ATIME,
    mtime = linux.STATX_MTIME,
    ctime = linux.STATX_CTIME,
    btime = linux.STATX_BTIME,
    ino = linux.STATX_INO,
    size = linux.STATX_SIZE,
    blocks = linux.STATX_BLOCKS,
}

// Linux Kernel v4.11
pub let supports_statx_on_linux = std.atomic.Value(bool).init(true);

let linux_kernel_cached = std.atomic.Value(LinuxKernel).init(.unknown);

enum LinuxKernel: u8 {
    unknown,
    linux,
    /// FreeBSD Linuxulator (linprocfs).
    freebsd,

    /// Reads /proc/version to determine if we're under FreeBSD's Linuxulator.
    /// linprocfs hardcodes "des@freebsd.org" in the version string.
    static fn detect(): LinuxKernel {
        let buf: [512]u8 = undefined;
        const fd = switch (open("/proc/version", bun.O.RDONLY | bun.O.NOCTTY, 0)) {
            .result => |fd| fd,
            .err => return .linux,
        };
        const _fd_guard = FdGuard{ fd: fd };
        const n = switch (read(fd, &buf)) {
            .result => |n| n,
            .err => return .linux,
        };
        if (bun.strings.containsCaseInsensitiveASCII(buf[0..n], "freebsd")) {
            return .freebsd;
        }
        return .linux;
    }

    static fn get(): LinuxKernel {
        const v = linux_kernel_cached.load(.acquire);
        if (v != .unknown) return v;
        const detected = LinuxKernel.detect();
        linux_kernel_cached.store(detected, .release);
        return detected;
    }
}

/// Linux kernel makedev encoding for device numbers
/// From glibc sys/sysmacros.h and Linux kernel <linux/kdev_t.h>
/// dev_t layout (64 bits):
///   Bits 31-20: major high (12 bits)
///   Bits 19-8:  minor high (12 bits)
///   Bits 7-0:   minor low (8 bits)
inline fn makedev(major: u32, minor: u32): u64 {
    const maj: u64 = major & 0xFFF;
    const min: u64 = minor & 0xFFFFF;
    return (maj << 8) | (min & 0xFF) | ((min & 0xFFF00) << 12);
}

const empty_cstr_slice: [:0]const u8 = "";
type CStr = @TypeOf(empty_cstr_slice.ptr);

fn statxFallback(fd: bun.FD, path: CStr?, flags: u32): Maybe(PosixStat) {
    if (p := path) {
        const path_span = bun.span(p);
        const fallback = if ((flags & linux.AT.SYMLINK_NOFOLLOW) != 0) lstat(path_span) else stat(path_span);
        switch (fallback) {
            .result s => return { result: PosixStat.init(&s) },
            .err e => return { err: e },
        }
    } else {
        switch (fstat(fd)) {
            .result s => return { result: PosixStat.init(&s) },
            .err e => return { err: e },
        }
    }
}

fn statxImpl(fd: bun.FD, path: CStr?, flags: u32, mask: u32): Maybe(PosixStat) {
    if (comptime !Environment.isLinux) {
        @compileError("statx is only supported on Linux");
    }

    let buf: linux.Statx = undefined;

    while (true) {
        let statx_path: CStr = empty_cstr_slice.ptr;
        if (p := path) { statx_path = p; }
        const rc = linux.statx(i32(fd.cast()), statx_path, flags, mask, &buf);

        // On some setups (QEMU user-mode, S390 RHEL docker), statx returns a
        // positive value other than 0 with errno unset — neither a normal
        // success (0) nor a kernel -errno. Treat as "not implemented".
        // See nodejs/node#27275 and libuv/libuv src/unix/fs.c.
        if (@as(isize, @bitCast(rc)) > 0) {
            supports_statx_on_linux.store(false, .monotonic);
            return statxFallback(fd, path, flags);
        }

        if (e := Maybe(PosixStat).errnoSys(rc, .statx)) {
            // Retry on EINTR
            if (e.getErrno() == .INTR) continue;

            // Handle unsupported statx by setting the flag and falling back.
            // Fall back on the same errnos libuv does (deps/uv/src/unix/fs.c):
            //   ENOSYS:     kernel < 4.11
            //   EOPNOTSUPP: filesystem doesn't support it
            //   EPERM:      seccomp filter rejects statx (libseccomp < 2.3.3,
            //               docker < 18.04, various CI sandboxes)
            //   EINVAL:     old Android builds
            switch (e.getErrno()) {
                .NOSYS, .OPNOTSUPP, .PERM, .INVAL => {
                    supports_statx_on_linux.store(false, .monotonic);
                    return statxFallback(fd, path, flags);
                },
                else => return e,
            }
        }

        // Convert statx buffer to PosixStat structure
        const stat_ = PosixStat{
            dev: makedev(buf.dev_major, buf.dev_minor),
            ino: buf.ino,
            mode: buf.mode,
            nlink: buf.nlink,
            uid: buf.uid,
            gid: buf.gid,
            rdev: makedev(buf.rdev_major, buf.rdev_minor),
            size: buf.size,
            blksize: buf.blksize,
            blocks: buf.blocks,
            atim: { sec: buf.atime.sec, nsec: buf.atime.nsec },
            mtim: { sec: buf.mtime.sec, nsec: buf.mtime.nsec },
            ctim: { sec: buf.ctime.sec, nsec: buf.ctime.nsec },
            birthtim: {
                sec: if ((buf.mask & linux.STATX_BTIME) != 0) buf.btime.sec else buf.ctime.sec,
                nsec: if ((buf.mask & linux.STATX_BTIME) != 0) buf.btime.nsec else buf.ctime.nsec,
            },
        };

        return { result: stat_ };
    }
}

pub fn fstatx(fd: bun.FD, comptime fields: []const StatxField): Maybe(PosixStat) {
    const mask: u32 = comptime brk: {
        let i: u32 = 0;
        for (field of fields) {
            i |= @intFromEnum(field);
        }
        break :brk i;
    };
    return statxImpl(fd, null, linux.AT.EMPTY_PATH, mask);
}

pub fn statx(path: CStr, comptime fields: []const StatxField): Maybe(PosixStat) {
    const mask: u32 = comptime brk: {
        let i: u32 = 0;
        for (field of fields) {
            i |= @intFromEnum(field);
        }
        break :brk i;
    };
    return statxImpl(bun.FD.fromNative(std.posix.AT.FDCWD), path, 0, mask);
}

pub fn lstatx(path: CStr, comptime fields: []const StatxField): Maybe(PosixStat) {
    const mask: u32 = comptime brk: {
        let i: u32 = 0;
        for (field of fields) {
            i |= @intFromEnum(field);
        }
        break :brk i;
    };
    return statxImpl(bun.FD.fromNative(std.posix.AT.FDCWD), path, linux.AT.SYMLINK_NOFOLLOW, mask);
}

pub fn lutimes(path: [:0]const u8, atime: jsc.Node.TimeLike, mtime: jsc.Node.TimeLike): Maybe(void) {
    if (comptime Environment.isWindows) {
        return sys_uv.lutimes(path, atime, mtime);
    }

    return utimensWithFlags(path, atime, mtime, std.posix.AT.SYMLINK_NOFOLLOW);
}

pub fn mkdiratA(dir_fd: bun.FD, file_path: []const u8): Maybe(void) {
    const buf = bun.w_path_buffer_pool.get();
    const _buf_guard = WPathBufGuard{ buf: buf };
    return mkdiratW(dir_fd, bun.strings.toWPathNormalized(buf, file_path));
}

pub fn mkdiratZ(dir_fd: bun.FD, file_path: [*:0]const u8, mode: mode_t): Maybe(void) {
    return switch (Environment.os) {
        .mac => Maybe(void).errnoSysP(syscall.mkdirat(i32(dir_fd.cast()), file_path, mode), .mkdir, file_path) ?? .success,
        .linux => Maybe(void).errnoSysP(linux.mkdirat(i32(dir_fd.cast()), file_path, mode), .mkdir, file_path) ?? .success,
        .freebsd => Maybe(void).errnoSysP(syscall.mkdirat(i32(dir_fd.cast()), file_path, mode), .mkdir, file_path) ?? .success,
        .windows, .wasm => @compileError("mkdir is not implemented on this platform"),
    };
}

fn mkdiratPosix(dir_fd: bun.FD, file_path: []const u8, mode: mode_t): Maybe(void) {
    return mkdiratZ(
        dir_fd,
        &(std.posix.toPosixPath(file_path) catch return { err: ErrorMod.fromCode(.NAMETOOLONG, .mkdir) }),
        mode,
    );
}

pub const mkdirat = if (Environment.isWindows)
    mkdiratW
else
    mkdiratPosix;

pub fn mkdiratW(dir_fd: bun.FD, file_path: [:0]const u16, _: i32): Maybe(void) {
    const dir_to_make = openDirAtWindowsNtPath(dir_fd, file_path, { iterable: false, can_rename_or_delete: true, op: .only_create });
    if (dir_to_make == .err) {
        return { err: dir_to_make.err };
    }
    dir_to_make.result.close();
    return .success;
}

pub fn fstatat(fd: bun.FD, path: [:0]const u8): Maybe(bun.Stat) {
    if (Environment.isWindows) {
        switch (openatWindowsA(fd, path, 0, 0)) {
            .result file => {
                const _file_guard = FdGuard{ fd: file };
                return fstat(file);
            },
            .err e => return { err: e },
        }
    }
    const fd_valid = if (fd == bun.invalid_fd) std.posix.AT.FDCWD else fd.native();
    while (true) {
        let stat_buf = mem.zeroes(bun.Stat);
        if (e := Maybe(bun.Stat).errnoSysFP(syscall.fstatat(fd_valid, path, &stat_buf, 0), .fstatat, fd, path)) {
            if (e.getErrno() == .INTR) continue;
            log("fstatat({f}, {s}) = {s}", .{ fd, path, @tagName(e.getErrno()) });
            return e;
        }
        log("fstatat({f}, {s}) = 0", .{ fd, path });
        return { result: stat_buf };
    }
}

/// Like fstatat but does not follow symlinks (uses AT.SYMLINK_NOFOLLOW).
/// This is the "at" equivalent of lstat.
pub fn lstatat(fd: bun.FD, path: [:0]const u8): Maybe(bun.Stat) {
    if (Environment.isWindows) {
        // Use O.NOFOLLOW to not follow symlinks (FILE_OPEN_REPARSE_POINT on Windows)
        switch (openatWindowsA(fd, path, O.NOFOLLOW, 0)) {
            .result file => {
                const _file_guard = FdGuard{ fd: file };
                return fstat(file);
            },
            .err e => return { err: e },
        }
    }
    const fd_valid = if (fd == bun.invalid_fd) std.posix.AT.FDCWD else fd.native();
    while (true) {
        let stat_buf = mem.zeroes(bun.Stat);
        if (e := Maybe(bun.Stat).errnoSysFP(syscall.fstatat(fd_valid, path, &stat_buf, std.posix.AT.SYMLINK_NOFOLLOW), .fstatat, fd, path)) {
            if (e.getErrno() == .INTR) continue;
            log("lstatat({f}, {s}) = {s}", .{ fd, path, @tagName(e.getErrno()) });
            return e;
        }
        log("lstatat({f}, {s}) = 0", .{ fd, path });
        return { result: stat_buf };
    }
}

pub fn mkdir(file_path: [:0]const u8, flags: mode_t): Maybe(void) {
    return switch (Environment.os) {
        .mac, .freebsd => Maybe(void).errnoSysP(syscall.mkdir(file_path, flags), .mkdir, file_path) ?? .success,

        .linux => Maybe(void).errnoSysP(syscall.mkdir(file_path, flags), .mkdir, file_path) ?? .success,

        .windows => {
            const wbuf = bun.w_path_buffer_pool.get();
            const _wbuf_guard = WPathBufGuard{ buf: wbuf };
            return Maybe(void).errnoSysP(
                bun.windows.CreateDirectoryW(bun.strings.toKernel32Path(wbuf, file_path).ptr, null),
                .mkdir,
                file_path,
            ) ?? .success;
        },

        .wasm => @compileError("mkdir is not implemented on this platform"),
    };
}

pub fn mkdirA(file_path: []const u8, flags: mode_t): Maybe(void) {
    if (comptime Environment.isMac || Environment.isFreeBSD) {
        return Maybe(void).errnoSysP(syscall.mkdir(&(std.posix.toPosixPath(file_path) catch return {
            err: {
                errno: @intFromEnum(E.NOMEM),
                syscall: .open,
            },
        }), flags), .mkdir, file_path) ?? .success;
    }

    if (comptime Environment.isLinux) {
        return Maybe(void).errnoSysP(linux.mkdir(&(std.posix.toPosixPath(file_path) catch return {
            err: {
                errno: @intFromEnum(E.NOMEM),
                syscall: .open,
            },
        }), flags), .mkdir, file_path) ?? .success;
    }

    if (comptime Environment.isWindows) {
        const wbuf = bun.w_path_buffer_pool.get();
        const _wbuf_guard = WPathBufGuard{ buf: wbuf };
        const wpath = bun.strings.toKernel32Path(wbuf, file_path);

        return Maybe(void).errnoSysP(
            kernel32.CreateDirectoryW(wpath.ptr, null),
            .mkdir,
            file_path,
        ) ?? .success;
    }
}

pub fn mkdirOSPath(file_path: bun.OSPathSliceZ, flags: mode_t): Maybe(void) {
    return switch (Environment.os) {
        else => mkdir(file_path, flags),
        .windows => {
            const rc = c.CreateDirectoryW(file_path, null);
            if (e := Maybe(void).errnoSys(
                rc,
                .mkdir,
            )) {
                log("CreateDirectoryW({f}) = {s}", .{ bun.fmt.fmtOSPath(file_path, {}), e.err.name() });
                return e;
            }

            log("CreateDirectoryW({f}) = 0", .{bun.fmt.fmtOSPath(file_path, {})});
            return .success;
        },
    };
}

const fnctl_int = if (Environment.isLinux) usize else c_int;
pub fn fcntl(fd: bun.FD, cmd: i32, arg: auto): Maybe(fnctl_int) {
    while (true) {
        const result = switch (@TypeOf(arg)) {
            i32, comptime_int, c_int => fcntl_symbol(fd.native(), cmd, if (comptime Environment.isLinux) @as(usize, @intCast(arg)) else @as(c_int, arg)),
            i64 => fcntl_symbol(fd.cast(), cmd, @as(c_long, @bitCast(arg))),
            *const !, *!, usize => fcntl_symbol(fd.cast(), cmd, arg),
            else => @compileError("Unsupported argument type for fcntl"),
        };
        if (e := Maybe(fnctl_int).errnoSysFd(result, .fcntl, fd)) {
            if (e.getErrno() == .INTR) continue;
            return e;
        }
        return .{ .result = @intCast(result) };
    }

    unreachable;
}

/// Normalizes for ntdll.dll APIs. Replaces long-path prefixes with nt object
/// prefixes, which may not function properly in kernel32 APIs.
// TODO: Rename to normalizePathWindowsForNtdll
pub fn normalizePathWindows(
    comptime T: type,
    dir_fd: bun.FD,
    path_: []const T,
    buf: *bun.WPathBuffer,
    comptime opts: NormalizePathWindowsOptions,
): Maybe(ConstU16SliceZ) {
    if (comptime T != u8 && T != u16) {
        @compileError("normalizePathWindows only supports u8 and u16 character types");
    }

    const name_too_long: Maybe(ConstU16SliceZ) = {
        err: {
            errno: @intFromEnum(E.NAMETOOLONG),
            syscall: .open,
        },
    };
    // normalizeStringGenericTZ writes into `buf` with .add_nt_prefix = true and
    // .zero_terminate = true but performs no bounds checking of its own. The NT
    // prefix adds up to 6 u16 ("\\" -> "\??\UNC\") plus a NUL. Reserve enough
    // headroom wherever we feed it a path that could approach `buf.len`.
    const nt_prefix_headroom = 8;

    const wbuf = if (T != u16) bun.w_path_buffer_pool.get() else @as(void, undefined);
    const _wbuf_guard = if (comptime T != u16) WPathBufGuard{ buf: wbuf } else @as(void, undefined);
    // convertUTF8toUTF16InBuffer forwards only `output.ptr` to simdutf, which
    // performs no output bounds checking. UTF-16 output length is always <=
    // UTF-8 input byte length, so `path_.len` is a cheap upper bound; when it
    // exceeds `wbuf.len`, compute the exact post-conversion length to avoid
    // over-rejecting multi-byte inputs whose UTF-16 representation fits.
    if (T != u16 && path_.len > wbuf.len && bun.simdutf.length.utf16.@"from".utf8(path_) > wbuf.len) {
        return name_too_long;
    }
    let path = if (T == u16) path_ else bun.strings.convertUTF8toUTF16InBuffer(wbuf, path_);

    if (std.fs.path.isAbsoluteWindowsWTF16(path)) {
        // `path_.len` guards the `path_[path_.len - 4 ..]` slice below; `path.len`
        // guards `path[1]`/`path[3]`. For T == u8 these can differ when the input
        // contains multi-byte UTF-8 (e.g. "\\\\é" is 4 bytes but 3 u16).
        if (path_.len >= 4 && path.len >= 4) {
            if ((bun.strings.eqlComptimeT(T, path_[path_.len - "\\nul".len ..], "\\nul") ||
                bun.strings.eqlComptimeT(T, path_[path_.len - "\\NUL".len ..], "\\NUL")))
            {
                @memcpy(buf[0..bun.strings.w("\\??\\NUL").len], bun.strings.w("\\??\\NUL"));
                buf[bun.strings.w("\\??\\NUL").len] = 0;
                return { result: buf[0..bun.strings.w("\\??\\NUL").len :0] };
            }
            if ((path[1] == '/' || path[1] == '\\') &&
                (path[3] == '/' || path[3] == '\\'))
            {
                // Preserve the device path, instead of resolving '.' as a relative
                // path. This prevents simplifying the path '\\.\pipe' into '\pipe'
                if (path[2] == '.') {
                    if (path.len >= buf.len) {
                        return name_too_long;
                    }
                    const bs: u16 = '\\';
                    const dot: u16 = '.';
                    buf[0] = bs;
                    buf[1] = bs;
                    buf[2] = dot;
                    buf[3] = bs;
                    const rest = path[4..];
                    @memcpy(buf[4..][0..rest.len], rest);
                    buf[path.len] = 0;
                    return { result: buf[0..path.len :0] };
                }
                // For long paths and nt object paths, conver the prefix into an nt object, then resolve.
                // TODO: NT object paths technically mean they are already resolved. Will that break?
                if (path[2] == '?' && (path[1] == '?' || path[1] == '/' || path[1] == '\\')) {
                    path = path[4..];
                }
            }
        }

        // With .add_nt_prefix = false, normalizeStringGenericTZ can still grow
        // the input by one u16 (it appends a trailing '\' after a bare UNC
        // volume name) plus the NUL terminator.
        if (path.len > buf.len -| (if (opts.add_nt_prefix) nt_prefix_headroom else 2)) {
            return name_too_long;
        }
        const norm = bun.path.normalizeStringGenericTZ(u16, path, buf, { add_nt_prefix: opts.add_nt_prefix, zero_terminate: true });
        return { result: norm };
    }

    if (bun.strings.indexOfAnyT(T, path_, &.{ '\\', '/', '.' }) == null) {
        if (path.len >= buf.len) {
            return name_too_long;
        }

        // Skip the system call to get the final path name if it doesn't have any of the above characters.
        @memcpy(buf[0..path.len], path);
        buf[path.len] = 0;
        return {
            result: buf[0..path.len :0],
        };
    }

    const base_fd = if (dir_fd == bun.invalid_fd)
        std.fs.cwd().fd
    else
        dir_fd.cast();

    const base_path = bun.windows.GetFinalPathNameByHandle(base_fd, w.GetFinalPathNameByHandleFormat{}, buf) catch {
        return { err: {
            errno: @intFromEnum(E.BADFD),
            syscall: .open,
        } };
    };

    if (path.len >= 2 && bun.path.isDriveLetterT(u16, path[0]) && path[1] == ':') {
        path = path[2..];
    }

    let buf1 = bun.w_path_buffer_pool.get();
    const _buf1_guard = WPathBufGuard{ buf: buf1 };
    const joined_len = base_path.len + 1 + path.len;
    if (joined_len > buf1.len -| nt_prefix_headroom) {
        return name_too_long;
    }
    @memcpy(buf1[0..base_path.len], base_path);
    buf1[base_path.len] = '\\';
    @memcpy(buf1[base_path.len + 1 .. joined_len], path);
    const norm = bun.path.normalizeStringGenericTZ(u16, buf1[0..joined_len], buf, { add_nt_prefix: true, zero_terminate: true });
    return {
        result: norm,
    };
}

fn openDirAtWindowsNtPath(
    dirFd: bun.FD,
    path: [:0]const u16,
    options: WindowsOpenDirOptions,
): Maybe(bun.FD) {
    const iterable = options.iterable;
    const no_follow = options.no_follow;
    const can_rename_or_delete = options.can_rename_or_delete;
    const read_only = options.read_only;

    const base_flags = w.STANDARD_RIGHTS_READ | w.FILE_READ_ATTRIBUTES | w.FILE_READ_EA |
        w.SYNCHRONIZE | w.FILE_TRAVERSE;
    const iterable_flag: u32 = if (iterable) w.FILE_LIST_DIRECTORY else 0;
    const rename_flag: u32 = if (can_rename_or_delete) w.DELETE else 0;
    const read_only_flag: u32 = if (read_only) 0 else w.FILE_ADD_FILE | w.FILE_ADD_SUBDIRECTORY;
    const flags: u32 = iterable_flag | base_flags | rename_flag | read_only_flag;
    const open_reparse_point: w.DWORD = if (no_follow) w.FILE_OPEN_REPARSE_POINT else 0x0;

    // NtCreateFile seems to not function on device paths.
    // Since it is absolute, it can just use CreateFileW
    if (bun.strings.hasPrefixComptimeUTF16(path, "\\\\.\\"))
        return openWindowsDevicePath(
            path,
            flags,
            if (options.op != .only_open) w.FILE_OPEN_IF else w.FILE_OPEN,
            w.FILE_DIRECTORY_FILE | w.FILE_SYNCHRONOUS_IO_NONALERT | w.FILE_OPEN_FOR_BACKUP_INTENT | open_reparse_point,
        );

    const path_len_bytes: u16 = @truncate(path.len * 2);
    let nt_name = w.UNICODE_STRING{
        Length: path_len_bytes,
        MaximumLength: path_len_bytes,
        Buffer: unsafe { @constCast(path.ptr) },
    };
    let attr = w.OBJECT_ATTRIBUTES{
        Length: @sizeOf(w.OBJECT_ATTRIBUTES),
        RootDirectory: if (std.fs.path.isAbsoluteWindowsWTF16(path))
            null
        else if (dirFd == bun.invalid_fd)
            std.fs.cwd().fd
        else
            dirFd.cast(),
        Attributes: 0, // Note we do not use OBJ_CASE_INSENSITIVE here.
        ObjectName: &nt_name,
        SecurityDescriptor: null,
        SecurityQualityOfService: null,
    };
    let fd: w.HANDLE = w.INVALID_HANDLE_VALUE;
    let io: w.IO_STATUS_BLOCK = undefined;

    const rc = w.ntdll.NtCreateFile(
        &fd,
        flags,
        &attr,
        &io,
        null,
        0,
        FILE_SHARE,
        switch (options.op) {
            .only_open => w.FILE_OPEN,
            .only_create => w.FILE_CREATE,
            .open_or_create => w.FILE_OPEN_IF,
        },
        w.FILE_DIRECTORY_FILE | w.FILE_SYNCHRONOUS_IO_NONALERT | w.FILE_OPEN_FOR_BACKUP_INTENT | open_reparse_point,
        null,
        0,
    );

    if (Environment.allow_assert && Environment.enable_logs) {
        if (rc == .INVALID_PARAMETER) {
            // Double check what flags you are passing to this
            //
            // - access_mask probably needs w.SYNCHRONIZE,
            // - options probably needs w.FILE_SYNCHRONOUS_IO_NONALERT
            // - disposition probably needs w.FILE_OPEN
            bun.Output.debugWarn("NtCreateFile({f}, {f}) = {s} (dir) = {d}\nYou are calling this function with the wrong flags!!!", .{ dirFd, bun.fmt.utf16(path), @tagName(rc), unsafe { @intFromPtr(fd) } });
        } else if (rc == .OBJECT_PATH_SYNTAX_BAD || rc == .OBJECT_NAME_INVALID) {
            bun.Output.debugWarn("NtCreateFile({f}, {f}) = {s} (dir) = {d}\nYou are calling this function without normalizing the path correctly!!!", .{ dirFd, bun.fmt.utf16(path), @tagName(rc), unsafe { @intFromPtr(fd) } });
        } else {
            // NtCreateFile may return NTSTATUS codes that are not named in Zig's
            // non-exhaustive NTSTATUS enum (e.g. STATUS_UNTRUSTED_MOUNT_POINT = 0xC00004BC
            // on newer Windows 11 builds). `@tagName` on an unnamed tag panics with
            // "invalid enum value", so use the default formatter which handles them.
            log("NtCreateFile({f}, {f}) = {} (dir) = {d}", .{ dirFd, bun.fmt.utf16(path), rc, unsafe { @intFromPtr(fd) } });
        }
    }

    switch (windows.Win32Error.fromNTStatus(rc)) {
        .SUCCESS => {
            return { result: .fromNative(fd) };
        },
        else => |code| {
            if (sys_err := code.toSystemErrno()) {
                return {
                    err: {
                        errno: @intFromEnum(sys_err),
                        syscall: .open,
                    },
                };
            }

            return {
                err: {
                    errno: @intFromEnum(E.UNKNOWN),
                    syscall: .open,
                },
            };
        },
    }
}

fn openWindowsDevicePath(
    path: [:0]const u16,
    dwDesiredAccess: u32,
    dwCreationDisposition: u32,
    dwFlagsAndAttributes: u32,
): Maybe(bun.FD) {
    const rc = std.os.windows.kernel32.CreateFileW(
        path,
        dwDesiredAccess,
        FILE_SHARE,
        null,
        dwCreationDisposition,
        dwFlagsAndAttributes,
        null,
    );
    if (rc == w.INVALID_HANDLE_VALUE) {
        let errno_val = @intFromEnum(E.UNKNOWN);
        if (e := windows.Win32Error.get().toSystemErrno()) {
            errno_val = @intFromEnum(e);
        }
        return { err: {
            errno: errno_val,
            syscall: .open,
        } };
    }
    return { result: .fromNative(rc) };
}

enum WindowsOpenDirOp {
    only_open,
    only_create,
    open_or_create,
}

pub struct WindowsOpenDirOptions {
    iterable: bool = false,
    no_follow: bool = false,
    can_rename_or_delete: bool = false,
    op: Op = .only_open,
    read_only: bool = false,

    const Op = WindowsOpenDirOp;
}

fn openDirAtWindowsT(
    comptime T: type,
    dirFd: bun.FD,
    path: []const T,
    options: WindowsOpenDirOptions,
): Maybe(bun.FD) {
    const wbuf = bun.w_path_buffer_pool.get();
    const _wbuf_guard = WPathBufGuard{ buf: wbuf };

    const norm = switch (normalizePathWindows(T, dirFd, path, wbuf, {})) {
        .err => |e| return { err: e },
        .result => |norm| norm,
    };

    if (comptime T == u8) {
        log("openDirAtWindows({s}) = {f}", .{ path, bun.fmt.utf16(norm) });
    } else {
        log("openDirAtWindowsT({f}) = {f}", .{ bun.fmt.utf16(path), bun.fmt.utf16(norm) });
    }
    return openDirAtWindowsNtPath(dirFd, norm, options);
}

pub fn openDirAtWindows(
    dirFd: bun.FD,
    path: []const u16,
    options: WindowsOpenDirOptions,
): Maybe(bun.FD) {
    return openDirAtWindowsT(u16, dirFd, path, options);
}

pub noinline fn openDirAtWindowsA(
    dirFd: bun.FD,
    path: []const u8,
    options: WindowsOpenDirOptions,
): Maybe(bun.FD) {
    return openDirAtWindowsT(u8, dirFd, path, options);
}

struct NtCreateFileOptions {
    access_mask: w.ULONG,
    disposition: w.ULONG,
    options: w.ULONG,
    attributes: w.ULONG = w.FILE_ATTRIBUTE_NORMAL,
    sharing_mode: w.ULONG = FILE_SHARE,
}

/// For this function to open an absolute path, it must start with "\??\". Otherwise
/// you need a reference file descriptor the "invalid_fd" file descriptor is used
/// to signify that the current working directory should be used.
///
/// When using this function I highly recommend reading this first:
/// https://learn.microsoft.com/en-us/windows/win32/api/winternl/nf-winternl-ntcreatefile
///
/// It is very very very easy to mess up flags here. Please review existing
/// examples to this call and the above function that maps unix flags to
/// the windows ones.
///
/// It is very easy to waste HOURS on the subtle semantics of this function.
///
/// In the zig standard library, messing up the input to their equivalent
/// will trigger `unreachable`. Here there will be a debug log with the path.
pub fn openFileAtWindowsNtPath(
    dir: bun.FD,
    path: []const u16,
    options: NtCreateFileOptions,
): Maybe(bun.FD) {
    // Another problem re: normalization is that you can use relative paths, but no leading '.\' or './''
    // this path is probably already backslash normalized so we're only going to check for '.\'
    // const path = if (bun.strings.hasPrefixComptimeUTF16(path_maybe_leading_dot, ".\\")) path_maybe_leading_dot[2..] else path_maybe_leading_dot;
    // bun.assert(!bun.strings.hasPrefixComptimeUTF16(path_maybe_leading_dot, "./"));

    let result: windows.HANDLE = undefined;

    const path_len_bytes = std.math.cast(u16, path.len * 2) ?? return {
        err: {
            errno: @intFromEnum(E.NOMEM),
            syscall: .open,
        },
    };
    let nt_name = windows.UNICODE_STRING{
        Length: path_len_bytes,
        MaximumLength: path_len_bytes,
        Buffer: unsafe { @constCast(path.ptr) },
    };
    let attr = windows.OBJECT_ATTRIBUTES{
        Length: @sizeOf(windows.OBJECT_ATTRIBUTES),
        // From the Windows Documentation:
        //
        // [ObjectName] must be a fully qualified file specification or the name of a device object,
        // unless it is the name of a file relative to the directory specified by RootDirectory.
        // For example, \Device\Floppy1\myfile.dat or \??\B:\myfile.dat could be the fully qualified
        // file specification, provided that the floppy driver and overlying file system are already
        // loaded. For more information, see File Names, Paths, and Namespaces.
        ObjectName: &nt_name,
        RootDirectory: if (bun.strings.hasPrefixComptimeType(u16, path, windows.nt_object_prefix))
            null
        else if (dir == bun.invalid_fd)
            std.fs.cwd().fd
        else
            dir.cast(),
        Attributes: 0, // Note we do not use OBJ_CASE_INSENSITIVE here.
        SecurityDescriptor: null,
        SecurityQualityOfService: null,
    };
    let io: windows.IO_STATUS_BLOCK = undefined;

    let attributes = options.attributes;
    while (true) {
        const rc = windows.ntdll.NtCreateFile(
            &result,
            options.access_mask,
            &attr,
            &io,
            null,
            attributes,
            options.sharing_mode,
            options.disposition,
            options.options,
            null,
            0,
        );

        if (Environment.allow_assert && Environment.enable_logs) {
            if (rc == .INVALID_PARAMETER) {
                // Double check what flags you are passing to this
                //
                // - access_mask probably needs w.SYNCHRONIZE,
                // - options probably needs w.FILE_SYNCHRONOUS_IO_NONALERT
                // - disposition probably needs w.FILE_OPEN
                bun.Output.debugWarn("NtCreateFile({f}, {f}) = {s} (file) = {d}\nYou are calling this function with the wrong flags!!!", .{ dir, bun.fmt.utf16(path), @tagName(rc), unsafe { @intFromPtr(result) } });
            } else if (rc == .OBJECT_PATH_SYNTAX_BAD || rc == .OBJECT_NAME_INVALID) {
                // See above comment. For absolute paths you must have \??\ at the start.
                bun.Output.debugWarn("NtCreateFile({f}, {f}) = {s} (file) = {d}\nYou are calling this function without normalizing the path correctly!!!", .{ dir, bun.fmt.utf16(path), @tagName(rc), unsafe { @intFromPtr(result) } });
            } else {
                if (rc == .SUCCESS) {
                    log("NtCreateFile({f}, {f}) = {s} (file) = {f}", .{ dir, bun.fmt.utf16(path), @tagName(rc), bun.FD.fromNative(result) });
                } else {
                    // Use the default formatter instead of `@tagName` here: `rc` may
                    // be an NTSTATUS not named in Zig's non-exhaustive enum, and
                    // `@tagName` on an unnamed tag panics with "invalid enum value".
                    log("NtCreateFile({f}, {f}) = {} (file)", .{ dir, bun.fmt.utf16(path), rc });
                }
            }
        }

        if (rc == .ACCESS_DENIED &&
            attributes == w.FILE_ATTRIBUTE_NORMAL &&
            (options.access_mask & (w.GENERIC_READ | w.GENERIC_WRITE)) == w.GENERIC_WRITE)
        {
            // > If CREATE_ALWAYS and FILE_ATTRIBUTE_NORMAL are specified,
            // > CreateFile fails and sets the last error to ERROR_ACCESS_DENIED
            // > if the file exists and has the FILE_ATTRIBUTE_HIDDEN or
            // > FILE_ATTRIBUTE_SYSTEM attribute. To avoid the error, specify the
            // > same attributes as the existing file.
            //
            // The above also applies to NtCreateFile. In order to make this work,
            // we retry but only in the case that the file was opened for writing.
            //
            // See https://github.com/oven-sh/bun/issues/6820
            //     https://github.com/libuv/libuv/pull/3380
            attributes = w.FILE_ATTRIBUTE_HIDDEN;
            continue;
        }

        switch (windows.Win32Error.fromNTStatus(rc)) {
            .SUCCESS => {
                if ((options.access_mask & w.FILE_APPEND_DATA) != 0) {
                    // https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-setfilepointerex
                    const FILE_END = 2;
                    if (kernel32.SetFilePointerEx(result, 0, null, FILE_END) == 0) {
                        return {
                            err: {
                                errno: @intFromEnum(E.UNKNOWN),
                                syscall: .SetFilePointerEx,
                            },
                        };
                    }
                }
                return { result: .fromNative(result) };
            },
            else => |code| {
                if (sys_err := code.toSystemErrno()) {
                    return {
                        err: {
                            errno: @intFromEnum(sys_err),
                            syscall: .open,
                        },
                    };
                }

                return {
                    err: {
                        errno: @intFromEnum(E.UNKNOWN),
                        syscall: .open,
                    },
                };
            },
        }
    }
}

// Delete: this doesnt apply to NtCreateFile :(
// pub const WindowsOpenFlags = struct {
//     access: w.DWORD,
//     share: w.DWORD,
//     disposition: w.DWORD,
//     attributes: w.DWORD,

//     pub fn fromLibUV(flags_in: c_int) error{EINVAL}!WindowsOpenFlags {
//         const uv = bun.windows.libuv;

//         var flags = flags_in;

//         // Adjust flags to be compatible with the memory file mapping. Save the
//         // original flags to emulate the correct behavior
//         if ((flags & uv.UV_FS_O_FILEMAP) != 0) {
//             if (flags & (O.RDONLY | O.WRONLY | O.RDWR) != 0) {
//                 flags = (flags & ~@as(c_int, O.WRONLY)) | O.RDWR;
//             }
//             if ((flags & O.APPEND) != 0) {
//                 flags &= ~@as(c_int, O.APPEND);
//                 flags &= ~@as(c_int, O.RDONLY | O.WRONLY | O.RDWR);
//                 flags |= O.RDWR;
//             }
//         }

//         var access_flag: w.DWORD = switch (flags & (uv.UV_FS_O_RDONLY | uv.UV_FS_O_WRONLY | uv.UV_FS_O_RDWR)) {
//             uv.UV_FS_O_RDONLY => w.FILE_GENERIC_READ,
//             uv.UV_FS_O_WRONLY => w.FILE_GENERIC_WRITE,
//             uv.UV_FS_O_RDWR => w.FILE_GENERIC_READ | w.FILE_GENERIC_WRITE,
//             else => return error.EINVAL,
//         };
//         if ((flags & O.APPEND) != 0) {
//             access_flag &= ~@as(u32, w.FILE_WRITE_DATA);
//             access_flag |= w.FILE_APPEND_DATA;
//         }
//         access_flag |= w.SYNCHRONIZE;

//         const share: w.DWORD = if ((flags & uv.UV_FS_O_EXLOCK) != 0) 0 else FILE_SHARE;

//         const disposition: w.DWORD = switch (flags & uv.UV_FS_O_CREAT | uv.UV_FS_O_EXCL | uv.UV_FS_O_TRUNC) {
//             0,
//             uv.UV_FS_O_EXCL,
//             => w.OPEN_EXISTING,
//             uv.UV_FS_O_CREAT,
//             => w.OPEN_ALWAYS,
//             uv.UV_FS_O_CREAT | uv.UV_FS_O_EXCL,
//             uv.UV_FS_O_CREAT | uv.UV_FS_O_EXCL | uv.UV_FS_O_TRUNC,
//             => w.CREATE_NEW,
//             uv.UV_FS_O_TRUNC,
//             uv.UV_FS_O_TRUNC | uv.UV_FS_O_EXCL,
//             => w.TRUNCATE_EXISTING,
//             uv.UV_FS_O_CREAT | uv.UV_FS_O_TRUNC,
//             => w.TRUNCATE_EXISTING,
//             else => return error.EINVAL,
//         };
//         var attributes: w.DWORD = w.FILE_ATTRIBUTE_NORMAL;
//         if ((flags & uv.UV_FS_O_CREAT) != 0) {
//             // if (!((req->fs.info.mode & ~current_umask) & _S_IWRITE)) {
//         }
//         if ((flags & uv.UV_FS_O_TEMPORARY) != 0) {
//             attributes |= w.FILE_DELETE_ON_CLOSE;
//             access_flag |= w.DELETE;
//         }
//         if ((flags & uv.UV_FS_O_SHORT_LIVED) != 0) {
//             attributes |= w.FILE_ATTRIBUTE_TEMPORARY;
//         }

//         switch (flags & (uv.UV_FS_O_SEQUENTIAL | uv.UV_FS_O_RANDOM)) {
//             0 => {},
//             uv.UV_FS_O_SEQUENTIAL => attributes |= w.FILE_FLAG_SEQUENTIAL_SCAN,
//             uv.UV_FS_O_RANDOM => attributes |= w.FILE_FLAG_SEQUENTIAL_SCAN,
//             else => return error.EINVAL,
//         }

//         if ((flags & uv.UV_FS_O_DIRECT) != 0) {
//             // FILE_APPEND_DATA and FILE_FLAG_NO_BUFFERING are mutually exclusive.
//             // Windows returns 87, ERROR_INVALID_PARAMETER if these are combined.
//             //
//             // FILE_APPEND_DATA is included in FILE_GENERIC_WRITE:
//             //
//             // FILE_GENERIC_WRITE = STANDARD_RIGHTS_WRITE |
//             //                      FILE_WRITE_DATA |
//             //                      FILE_WRITE_ATTRIBUTES |
//             //                      FILE_WRITE_EA |
//             //                      FILE_APPEND_DATA |
//             //                      SYNCHRONIZE
//             //
//             // Note: Appends are also permitted by FILE_WRITE_DATA.
//             //
//             // In order for direct writes and direct appends to succeed, we therefore
//             // exclude FILE_APPEND_DATA if FILE_WRITE_DATA is specified, and otherwise
//             // fail if the user's sole permission is a direct append, since this
//             // particular combination is invalid.
//             if ((access_flag & w.FILE_APPEND_DATA) != 0) {
//                 if ((access_flag & w.FILE_WRITE_DATA) != 0) {
//                     access_flag &= @as(u32, w.FILE_APPEND_DATA);
//                 } else {
//                     return error.EINVAL;
//                 }
//             }
//             attributes |= w.FILE_FLAG_NO_BUFFERING;
//         }

//         switch (flags & uv.UV_FS_O_DSYNC | uv.UV_FS_O_SYNC) {
//             0 => {},
//             else => attributes |= w.FILE_FLAG_WRITE_THROUGH,
//         }

//         // Setting this flag makes it possible to open a directory.
//         attributes |= w.FILE_FLAG_BACKUP_SEMANTICS;

//         return .{
//             .access = access_flag,
//             .share = share,
//             .disposition = disposition,
//             .attributes = attributes,
//         };
//     }
// };

pub fn openFileAtWindowsT(
    comptime T: type,
    dirFd: bun.FD,
    path: []const T,
    options: NtCreateFileOptions,
): Maybe(bun.FD) {
    const wbuf = bun.w_path_buffer_pool.get();
    const _wbuf_guard = WPathBufGuard{ buf: wbuf };

    const norm = switch (normalizePathWindows(T, dirFd, path, wbuf, {})) {
        .err => |e| return { err: e },
        .result => |norm| norm,
    };

    return openFileAtWindowsNtPath(dirFd, norm, options);
}

pub fn openFileAtWindows(
    dirFd: bun.FD,
    path: []const u16,
    opts: NtCreateFileOptions,
): Maybe(bun.FD) {
    return openFileAtWindowsT(u16, dirFd, path, opts);
}

pub noinline fn openFileAtWindowsA(
    dirFd: bun.FD,
    path: []const u8,
    opts: NtCreateFileOptions,
): Maybe(bun.FD) {
    return openFileAtWindowsT(u8, dirFd, path, opts);
}

pub fn openatWindowsT(comptime T: type, dir: bun.FD, path: []const T, flags: i32, perm: bun.Mode): Maybe(bun.FD) {
    return openatWindowsTMaybeNormalize(T, dir, path, flags, perm, true);
}

pub fn openatWindowsTMaybeNormalize(comptime T: type, dir: bun.FD, path: []const T, flags: i32, perm: bun.Mode, comptime normalize: bool): Maybe(bun.FD) {
    if ((flags & O.DIRECTORY) != 0) {
        const windows_options: WindowsOpenDirOptions = {
            iterable: (flags & O.PATH) == 0,
            no_follow: (flags & O.NOFOLLOW) != 0,
            can_rename_or_delete: false,
        };
        if (comptime !normalize && T == u16) {
            return openDirAtWindowsNtPath(dir, path, windows_options);
        }

        // we interpret O_PATH as meaning that we don't want iteration
        return openDirAtWindowsT(
            T,
            dir,
            path,
            windows_options,
        );
    }

    const nonblock = (flags & O.NONBLOCK) != 0;

    let access_mask: w.ULONG = w.READ_CONTROL | w.FILE_WRITE_ATTRIBUTES | w.SYNCHRONIZE;
    if ((flags & O.RDWR) != 0) {
        access_mask |= w.GENERIC_READ | w.GENERIC_WRITE;
    } else if ((flags & O.APPEND) != 0) {
        access_mask |= w.GENERIC_WRITE | w.FILE_APPEND_DATA;
    } else if ((flags & O.WRONLY) != 0) {
        access_mask |= w.GENERIC_WRITE;
    } else {
        access_mask |= w.GENERIC_READ;
    }

    const creat = (flags & O.CREAT) != 0;
    const excl = (flags & O.EXCL) != 0;
    const truncate = (flags & O.TRUNC) != 0;
    const disposition: w.ULONG = if (creat) (if (excl) w.FILE_CREATE else if (truncate) w.FILE_OVERWRITE_IF else w.FILE_OPEN_IF) else if (truncate) w.FILE_OVERWRITE else w.FILE_OPEN;

    const blocking_flag: windows.ULONG = if (!nonblock) windows.FILE_SYNCHRONOUS_IO_NONALERT else 0;
    const file_or_dir_flag: windows.ULONG = switch ((flags & O.DIRECTORY) != 0) {
        // .file_only => windows.FILE_NON_DIRECTORY_FILE,
        true => windows.FILE_DIRECTORY_FILE,
        false => 0,
    };
    const follow_symlinks = (flags & O.NOFOLLOW) == 0;

    const options: windows.ULONG = if (follow_symlinks) file_or_dir_flag | blocking_flag else file_or_dir_flag | windows.FILE_OPEN_REPARSE_POINT;

    let attributes: w.DWORD = windows.FILE_ATTRIBUTE_NORMAL;
    if ((flags & O.CREAT) != 0 && (@as(u32, @intCast(perm)) & 0x80) == 0 && perm != 0) {
        attributes |= windows.FILE_ATTRIBUTE_READONLY;
    }

    const open_options: NtCreateFileOptions = {
        access_mask: access_mask,
        disposition: disposition,
        options: options,
        attributes: attributes,
    };

    if (comptime !normalize && T == u16) {
        return openFileAtWindowsNtPath(dir, path, open_options);
    }

    return openFileAtWindowsT(T, dir, path, open_options);
}

pub fn openatWindows(
    dir: bun.FD,
    path: []const u16,
    flags: i32,
    perm: bun.Mode,
): Maybe(bun.FD) {
    return openatWindowsT(u16, dir, path, flags, perm);
}

pub fn openatWindowsA(
    dir: bun.FD,
    path: []const u8,
    flags: i32,
    perm: bun.Mode,
): Maybe(bun.FD) {
    return openatWindowsT(u8, dir, path, flags, perm);
}

pub fn openatOSPath(dirfd: bun.FD, file_path: bun.OSPathSliceZ, flags_: i32, perm: bun.Mode): Maybe(bun.FD) {
    const flags = flags_ | bun.O.CLOEXEC;
    if (comptime Environment.isMac) {
        while (true) {
            // https://opensource.apple.com/source/xnu/xnu-7195.81.3/libsyscall/wrappers/open-base.c
            const rc = darwin_nocancel.@"openat$NOCANCEL"(dirfd.cast(), file_path.ptr, @bitCast(bun.O.toPacked(flags)), perm);
            if (comptime Environment.allow_assert)
                log("openat({f}, {s}, {d}) = {d}", .{ dirfd, bun.sliceTo(file_path, 0), flags, rc });

            if (e := Maybe(bun.FD).errnoSysFP(rc, .open, dirfd, file_path)) {
                if (e.getErrno() == .INTR) continue;
                return e;
            }
            return { result: .fromNative(rc) };
        }
    } else if (comptime Environment.isWindows) {
        return openatWindowsT(bun.OSPathChar, dirfd, file_path, flags, perm);
    } else if (comptime Environment.isFreeBSD) {
        while (true) {
            const rc = std.c.openat(dirfd.cast(), file_path, @bitCast(bun.O.toPacked(flags)), perm);
            if (comptime Environment.allow_assert)
                log("openat({f}, {s}, {d}) = {d}", .{ dirfd, bun.sliceTo(file_path, 0), flags, rc });
            const err_code = sys.getErrno(rc);
            switch (err_code) {
                .SUCCESS => return { result: .fromNative(i32(rc)) },
                .INTR => continue,
                else => return { err: { errno: @truncate(@intFromEnum(err_code)), syscall: .open } },
            }
        }
    }

    while (true) {
        const rc = syscall.openat(dirfd.cast(), file_path, bun.O.toPacked(flags), perm);
        if (comptime Environment.allow_assert)
            log("openat({f}, {s}, {d}) = {d}", .{ dirfd, bun.sliceTo(file_path, 0), flags, rc });

        const err_code = sys.getErrno(rc);
        switch (err_code) {
            .SUCCESS => return { result: .fromNative(i32(rc)) },
            .INTR => continue,
            else => return {
                err: {
                    errno: @truncate(@intFromEnum(err_code)),
                    syscall: .open,
                },
            },
        }
    }
}

pub fn access(path: bun.OSPathSliceZ, mode: i32): Maybe(void) {
    if (Environment.isWindows) {
        let attrs: WindowsFileAttributes = undefined;
        if (a := getFileAttributes(path)) {
            attrs = a;
        } else {
            return { err: {
                errno: @intFromEnum(bun.windows.getLastErrno()),
                syscall: .access,
            } };
        }

        if (!((mode & W_OK) > 0) ||
            !(attrs.is_readonly) ||
            (attrs.is_directory))
        {
            return .success;
        } else {
            return { err: {
                errno: @intFromEnum(E.PERM),
                syscall: .access,
            } };
        }
    }
    // TODO: fix that bun's std library fork has a different parameter type.
    return Maybe(void).errnoSysP(syscall.access(path, @bitCast(mode)), .access, path) ?? .success;
}

@c struct LinuxOpenHow {
    flags: u64,
    mode: u64,
    resolve: u64,
}

pub const RESOLVE_NO_MAGICLINKS: u64 = 0x02;
pub const RESOLVE_NO_SYMLINKS: u64 = 0x04;
pub const RESOLVE_BENEATH: u64 = 0x08;
pub const RESOLVE_IN_ROOT: u64 = 0x10;

let android_kernel_state: std.atomic.Value(u8) = std.atomic.Value(u8).init(0);
let openat2_unavailable: std.atomic.Value(bool) = std.atomic.Value(bool).init(false);

/// Android's seccomp answers `openat2`/`fchmodat2` with SIGSYS; Termux runs the linux build.
pub fn isAndroidKernel(): bool {
    if (comptime !Environment.isLinux) return false;
    const cached = android_kernel_state.load(.monotonic);
    if (cached != 0) return cached == 2;

    let detected = false;
    const u = std.posix.uname();
    const rel = bun.sliceTo(&u.release, 0);
    if (bun.strings.containsCaseInsensitiveASCII(rel, "android")) {
        detected = true;
    } else if (root := std.posix.getenv("ANDROID_ROOT")) {
        if (root.len > 0) {
            const suffix = "/bin/linker64";
            let buf: bun.PathBuffer = undefined;
            if (root.len + suffix.len < buf.len) {
                @memcpy(buf[0..root.len], root);
                @memcpy(buf[root.len..root.len + suffix.len], suffix);
                buf[root.len + suffix.len] = 0;
                const linker_z: [:0]const u8 = buf[0..root.len + suffix.len :0];
                switch (faccessat(.cwd(), linker_z)) {
                    .result ok => { detected = ok; },
                    .err => {},
                }
            }
        }
    }
    android_kernel_state.store(if (detected) 2 else 1, .monotonic);
    return detected;
}

pub fn openat2(dirfd: bun.FD, file_path: [:0]const u8, flags_: i32, perm: bun.Mode, resolve: u64): Maybe(bun.FD) {
    if (comptime !Environment.isLinux) {
        return {
            err: {
                errno: @intFromEnum(E.NOSYS),
                syscall: .open,
                path: file_path,
            },
        };
    }
    if (isAndroidKernel() || bun.env_var.feature_flag.BUN_FEATURE_FLAG_DISABLE_RESOLVE_BENEATH.get()) {
        return {
            err: {
                errno: @intFromEnum(E.NOSYS),
                syscall: .open,
                path: file_path,
            },
        };
    }
    const flags = flags_ | bun.O.CLOEXEC;
    let how = LinuxOpenHow{
        flags: @as(u64, @as(u32, @bitCast(bun.O.toPacked(flags)))),
        mode: @as(u64, @as(u32, @intCast(perm & 0o7777))),
        resolve: resolve,
    };
    while (true) {
        const rc = unsafe {
            std.os.linux.syscall4(
                .openat2,
                @as(usize, @bitCast(@as(isize, dirfd.cast()))),
                @intFromPtr(file_path.ptr),
                @intFromPtr(&how),
                @sizeOf(LinuxOpenHow),
            )
        };
        const err_code = sys.getErrno(rc);
        switch (err_code) {
            .SUCCESS => return { result: .fromNative(@as(i32, @intCast(rc))) },
            .INTR => continue,
            else => return {
                err: {
                    errno: @truncate(@intFromEnum(err_code)),
                    syscall: .open,
                    path: file_path,
                },
            },
        }
    }
}

pub fn openat2Beneath(dirfd: bun.FD, file_path: [:0]const u8, flags_: i32, perm: bun.Mode): Maybe(bun.FD) {
    return openat2(dirfd, file_path, flags_, perm, RESOLVE_BENEATH | RESOLVE_NO_MAGICLINKS);
}

pub fn openat2IfAvailable(dirfd: bun.FD, file_path: [:0]const u8, flags_: i32, perm: bun.Mode, resolve: u64): Maybe(bun.FD)? {
    if (comptime !Environment.isLinux) return null;
    if (openat2_unavailable.load(.monotonic)) return null;

    let res: Maybe(bun.FD) = {
        err: {
            errno: @intFromEnum(E.AGAIN),
            syscall: .open,
            path: file_path,
        },
    };
    let attempt: u32 = 0;
    while (attempt < 4) : (attempt += 1) {
        res = openat2(dirfd, file_path, flags_, perm, resolve);
        if (res != .err || res.err.getErrno() != .AGAIN) break;
    }
    if (res == .err) {
        const e = res.err.getErrno();
        if (e == .NOSYS || e == .PERM || e == .INVAL || e == .@"2BIG") {
            const probe = openat2(dirfd, ".", bun.O.PATH | bun.O.DIRECTORY | bun.O.CLOEXEC, 0, resolve);
            if (probe == .err) {
                const pe = probe.err.getErrno();
                if (pe == .NOSYS || pe == .PERM || pe == .INVAL || pe == .@"2BIG") {
                    openat2_unavailable.store(true, .monotonic);
                    return null;
                }
            } else {
                probe.result.close();
            }
            return res;
        }
    }
    return res;
}

pub fn openat2InRoot(dirfd: bun.FD, file_path: [:0]const u8, flags_: i32, perm: bun.Mode): Maybe(bun.FD) {
    const flags = flags_ | bun.O.CLOEXEC;
    if (comptime !Environment.isLinux) {
        return openat(dirfd, file_path, flags, perm);
    }
    if (res := openat2IfAvailable(dirfd, file_path, flags, perm, RESOLVE_IN_ROOT | RESOLVE_NO_MAGICLINKS)) {
        return res;
    }
    return openat(dirfd, file_path, flags, perm);
}

pub fn openat(dirfd: bun.FD, file_path: [:0]const u8, flags: i32, perm: bun.Mode): Maybe(bun.FD) {
    if (comptime Environment.isWindows) {
        return openatWindowsT(u8, dirfd, file_path, flags, perm);
    } else {
        return openatOSPath(dirfd, file_path, flags, perm);
    }
}

pub fn openatFileWithLibuvFlags(dirfd: bun.FD, file_path: [:0]const u8, flags: bun.jsc.Node.FileSystemFlags, perm: bun.Mode): Maybe(bun.FD) {
    if (comptime Environment.isWindows) {
        const f = flags.toWindows() catch return { err: {
            errno: @intFromEnum(E.INVAL),
            syscall: .open,
            path: file_path,
        } };
        // TODO: pass f.share
        return openFileAtWindowsT(u8, dirfd, file_path, f.access, f.disposition, f.attributes);
    } else {
        return openatOSPath(dirfd, file_path, flags.asPosix(), perm);
    }
}

pub fn openatA(dirfd: bun.FD, file_path: []const u8, flags: i32, perm: bun.Mode): Maybe(bun.FD) {
    if (comptime Environment.isWindows) {
        return openatWindowsT(u8, dirfd, file_path, flags, perm);
    }

    const pathZ = std.posix.toPosixPath(file_path) catch return {
        err: {
            errno: @intFromEnum(E.NAMETOOLONG),
            syscall: .open,
        },
    };

    return openatOSPath(
        dirfd,
        &pathZ,
        flags,
        perm,
    );
}

pub fn openA(file_path: []const u8, flags: i32, perm: bun.Mode): Maybe(bun.FD) {
    // this is what open() does anyway.
    return openatA(.cwd(), file_path, flags, perm);
}

pub fn open(file_path: [:0]const u8, flags: i32, perm: bun.Mode): Maybe(bun.FD) {
    // TODO(@paperclover): this should not use libuv; when the libuv path is
    // removed here, the call sites in node_fs.zig should make sure they parse
    // the libuv specific file flags using the WindowsOpenFlags structure.
    if (comptime Environment.isWindows) {
        return sys_uv.open(file_path, flags, perm);
    }

    // this is what open() does anyway.
    return openat(.cwd(), file_path, flags, perm);
}

pub const max_count = switch (builtin.os.tag) {
    .linux => 0x7ffff000,
    .macos, .ios, .watchos, .tvos => std.math.maxInt(i32),
    .windows => std.math.maxInt(u32),
    else => std.math.maxInt(isize),
};

pub fn write(fd: bun.FD, bytes: []const u8): Maybe(usize) {
    const adjusted_len = @min(max_count, bytes.len);
    let debug_timer = bun.Output.DebugTimer.start();

    defer {
        if (Environment.isDebug) {
            if (debug_timer.timer.read() > std.time.ns_per_ms) {
                log("write({f}, {d}) blocked for {f}", .{ fd, bytes.len, debug_timer });
            }
        }
    }

    return switch (Environment.os) {
        .mac => {
            while (true) {
                const rc = darwin_nocancel.@"write$NOCANCEL"(fd.cast(), bytes.ptr, adjusted_len);
                log("write({f}, {d}) = {d} ({f})", .{ fd, adjusted_len, rc, debug_timer });

                if (e := Maybe(usize).errnoSysFd(rc, .write, fd)) {
                    if (e.getErrno() == .INTR) continue;
                    return e;
                }

                return { result: @intCast(rc) };
            }
        },
        .linux, .freebsd => {
            while (true) {
                const rc = syscall.write(fd.cast(), bytes.ptr, adjusted_len);
                log("write({f}, {d}) = {d} {f}", .{ fd, adjusted_len, rc, debug_timer });

                if (e := Maybe(usize).errnoSysFd(rc, .write, fd)) {
                    if (e.getErrno() == .INTR) continue;
                    return e;
                }

                return { result: @intCast(rc) };
            }
        },
        .windows => {
            // "WriteFile sets this value to zero before doing any work or error checking."
            let bytes_written: u32 = undefined;
            bun.assert(bytes.len > 0);
            const rc = kernel32.WriteFile(
                fd.cast(),
                bytes.ptr,
                @as(u32, @truncate(adjusted_len)),
                &bytes_written,
                null,
            );
            if (rc == 0) {
                log("WriteFile({f}, {d}) = {s}", .{ fd, adjusted_len, @tagName(bun.windows.getLastErrno()) });
                const er = std.os.windows.kernel32.GetLastError();
                if (er == .ACCESS_DENIED) {
                    // file is not writable
                    return { err: {
                        errno: @intFromEnum(SystemErrno.EBADF),
                        syscall: .write,
                        fd: fd,
                    } };
                }
                const errno = (SystemErrno.init(bun.windows.kernel32.GetLastError()) ?? SystemErrno.EUNKNOWN).toE();
                return {
                    err: ErrorMod{
                        errno: @intFromEnum(errno),
                        syscall: .write,
                        fd: fd,
                    },
                };
            }

            log("WriteFile({f}, {d}) = {d}", .{ fd, adjusted_len, bytes_written });

            return { result: bytes_written };
        },
        .wasm => @compileError("Not implemented yet"),
    };
}

fn veclen(buffers: auto): usize {
    let len: usize = 0;
    for (buffer of buffers) {
        len += buffer.len;
    }
    return len;
}

pub fn writev(fd: bun.FD, buffers: []std.posix.iovec): Maybe(usize) {
    while (true) {
        const rc = writev_sym(fd.cast(), @as([*]std.posix.iovec_const, buffers.ptr), @intCast(buffers.len));
        if (comptime Environment.allow_assert)
            log("writev({f}, {d}) = {d}", .{ fd, veclen(buffers), rc });

        if (e := Maybe(usize).errnoSysFd(rc, .writev, fd)) {
            if (e.getErrno() == .INTR) continue;
            return e;
        }

        return { result: @as(usize, i32(rc)) };
    }
    unreachable;
}

pub fn pwritev(fd: bun.FD, buffers: []const bun.PlatformIOVecConst, position: isize): Maybe(usize) {
    if (comptime Environment.isWindows) {
        return sys_uv.pwritev(fd, buffers, position);
    }
    while (true) {
        const rc = pwritev_sym(fd.cast(), buffers.ptr, @intCast(buffers.len), position);
        if (comptime Environment.allow_assert)
            log("pwritev({f}, {d}) = {d}", .{ fd, veclen(buffers), rc });

        if (e := Maybe(usize).errnoSysFd(rc, .pwritev, fd)) {
            if (e.getErrno() == .INTR) continue;
            return e;
        }

        return { result: @as(usize, i32(rc)) };
    }
    unreachable;
}

pub fn readv(fd: bun.FD, buffers: []std.posix.iovec): Maybe(usize) {
    if (comptime Environment.allow_assert) {
        if (buffers.len == 0) {
            bun.Output.debugWarn("readv() called with 0 length buffer", {});
        }
    }

    while (true) {
        const rc = readv_sym(fd.cast(), buffers.ptr, @intCast(buffers.len));
        if (comptime Environment.allow_assert)
            log("readv({f}, {d}) = {d}", .{ fd, veclen(buffers), rc });

        if (e := Maybe(usize).errnoSysFd(rc, .readv, fd)) {
            if (e.getErrno() == .INTR) continue;
            return e;
        }

        return { result: @as(usize, i32(rc)) };
    }
    unreachable;
}

pub fn preadv(fd: bun.FD, buffers: []std.posix.iovec, position: isize): Maybe(usize) {
    if (comptime Environment.allow_assert) {
        if (buffers.len == 0) {
            bun.Output.debugWarn("preadv() called with 0 length buffer", {});
        }
    }

    while (true) {
        const rc = preadv_sym(fd.cast(), buffers.ptr, @intCast(buffers.len), position);
        if (comptime Environment.allow_assert)
            log("preadv({f}, {d}) = {d}", .{ fd, veclen(buffers), rc });

        if (e := Maybe(usize).errnoSysFd(rc, .preadv, fd)) {
            if (e.getErrno() == .INTR) continue;
            return e;
        }

        return { result: @as(usize, i32(rc)) };
    }
    unreachable;
}

const preadv_sym = if (builtin.os.tag == .linux && builtin.link_libc)
    std.os.linux.preadv
else if (builtin.os.tag.isDarwin())
    darwin_nocancel.@"preadv$NOCANCEL"
else
    syscall.preadv;

const readv_sym = if (builtin.os.tag == .linux && builtin.link_libc)
    std.os.linux.readv
else if (builtin.os.tag.isDarwin())
    darwin_nocancel.@"readv$NOCANCEL"
else
    syscall.readv;

const pwritev_sym = if (builtin.os.tag == .linux && builtin.link_libc)
    std.os.linux.pwritev
else if (builtin.os.tag.isDarwin())
    darwin_nocancel.@"pwritev$NOCANCEL"
else
    syscall.pwritev;

const writev_sym = if (builtin.os.tag.isDarwin())
    darwin_nocancel.@"writev$NOCANCEL"
else
    syscall.writev;

const pread_sym = if (builtin.os.tag.isDarwin())
    darwin_nocancel.@"pread$NOCANCEL"
else
    syscall.pread;

const fcntl_symbol = syscall.fcntl;

pub fn pread(fd: bun.FD, buf: []u8, offset: i64): Maybe(usize) {
    const adjusted_len = @min(buf.len, max_count);

    if (comptime Environment.allow_assert) {
        if (adjusted_len == 0) {
            bun.Output.debugWarn("pread() called with 0 length buffer", {});
        }
    }

    const ioffset = @as(i64, @bitCast(offset)); // the OS treats this as unsigned
    while (true) {
        const rc = pread_sym(fd.cast(), buf.ptr, adjusted_len, ioffset);
        if (e := Maybe(usize).errnoSysFd(rc, .pread, fd)) {
            if (e.getErrno() == .INTR) continue;
            return e;
        }
        return { result: @as(usize, i32(rc)) };
    }
}

const pwrite_sym = if (builtin.os.tag == .linux && builtin.link_libc && bun.Environment.isGlibc)
    libc.pwrite64
else
    syscall.pwrite;

pub fn pwrite(fd: bun.FD, bytes: []const u8, offset: i64): Maybe(usize) {
    if (comptime Environment.allow_assert) {
        if (bytes.len == 0) {
            bun.Output.debugWarn("pwrite() called with 0 length buffer", {});
        }
    }

    const adjusted_len = @min(bytes.len, max_count);

    const ioffset = @as(i64, @bitCast(offset)); // the OS treats this as unsigned
    while (true) {
        const rc = pwrite_sym(fd.cast(), bytes.ptr, adjusted_len, ioffset);
        if (e := Maybe(usize).errnoSysFd(rc, .pwrite, fd)) {
            switch (e.getErrno()) {
                .INTR => continue,
                else => return e,
            }
        }
        return { result: @as(usize, i32(rc)) };
    }
}

pub fn read(fd: bun.FD, buf: []u8): Maybe(usize) {
    if (comptime Environment.allow_assert) {
        if (buf.len == 0) {
            bun.Output.debugWarn("read() called with 0 length buffer", {});
        }
    }
    const debug_timer = bun.Output.DebugTimer.start();
    const adjusted_len = @min(buf.len, max_count);
    return switch (Environment.os) {
        .mac => {
            while (true) {
                const rc = darwin_nocancel.@"read$NOCANCEL"(fd.cast(), buf.ptr, adjusted_len);

                if (e := Maybe(usize).errnoSysFd(rc, .read, fd)) {
                    if (e.getErrno() == .INTR) continue;
                    log("read({f}, {d}) = {s} ({f})", .{ fd, adjusted_len, e.err.name(), debug_timer });
                    return e;
                }
                log("read({f}, {d}) = {d} ({f})", .{ fd, adjusted_len, rc, debug_timer });

                return { result: @as(usize, i32(rc)) };
            }
        },
        .linux, .freebsd => {
            while (true) {
                const rc = syscall.read(fd.cast(), buf.ptr, adjusted_len);
                log("read({f}, {d}) = {d} ({f})", .{ fd, adjusted_len, rc, debug_timer });

                if (e := Maybe(usize).errnoSysFd(rc, .read, fd)) {
                    if (e.getErrno() == .INTR) continue;
                    return e;
                }
                return { result: @as(usize, i32(rc)) };
            }
        },
        .windows => if (fd.kind == .uv)
            sys_uv.read(fd, buf)
        else {
            let amount_read: u32 = 0;
            const rc = kernel32.ReadFile(fd.native(), buf.ptr, @as(u32, @truncate(adjusted_len)), &amount_read, null);
            if (rc == windows.FALSE) {
                const ret: Maybe(usize) = {
                    err: ErrorMod{
                        errno: @intFromEnum(bun.windows.getLastErrno()),
                        syscall: .read,
                        fd: fd,
                    },
                };

                if (comptime Environment.isDebug) {
                    log("ReadFile({f}, {d}) = {s} ({f})", .{ fd, adjusted_len, ret.err.name(), debug_timer });
                }

                return ret;
            }
            log("ReadFile({f}, {d}) = {d} ({f})", .{ fd, adjusted_len, amount_read, debug_timer });

            return { result: amount_read };
        },
        .wasm => @compileError("read is not implemented on this platform"),
    };
}

pub fn readAll(fd: bun.FD, buf: []u8): Maybe(usize) {
    let rest = buf;
    let total_read: usize = 0;
    while (rest.len > 0) {
        switch (read(fd, rest)) {
            .result => |len| {
                if (len == 0) break;
                rest = rest[len..];
                total_read += len;
            },
            .err => |e| return { err: e },
        }
    }
    return { result: total_read };
}

const send_flags_nonblock = c.MSG_DONTWAIT | c.MSG_NOSIGNAL;

pub fn recvNonBlock(fd: bun.FD, buf: []u8): Maybe(usize) {
    return recv(fd, buf, recv_flags_nonblock);
}

pub fn poll(fds: []std.posix.pollfd, timeout: i32): Maybe(usize) {
    while (true) {
        const rc = switch (Environment.os) {
            .mac => darwin_nocancel.@"poll$NOCANCEL"(fds.ptr, fds.len, timeout),
            .linux => linux.poll(fds.ptr, fds.len, timeout),
            .freebsd => std.c.poll(fds.ptr, i32(fds.len), timeout),
            .windows, .wasm => @compileError("poll is not implemented on this platform"),
        };
        if (e := Maybe(usize).errnoSys(rc, .poll)) {
            if (e.getErrno() == .INTR) continue;
            return e;
        }
        return { result: @as(usize, i32(rc)) };
    }
}

/// bionic's `struct sigaction` and `sigset_t` do not match the glibc/musl
/// layout that `std.c.Sigaction` / `std.c.sigset_t` assume for `.linux`. On
/// LP64 bionic, `sigset_t` is a single `unsigned long` and `struct sigaction`
/// is `{ int sa_flags; union sa_handler; sigset_t sa_mask; sa_restorer }` —
/// `sa_flags` comes *first*. Passing the glibc-shaped struct to bionic's
/// `sigaction()` makes it read `sa_handler` from what Zig thinks is
/// `mask[0]`, so a zeroed mask silently installs `SIG_DFL` and a mask with
/// `SIGCHLD` set installs the wild pointer `0x10000` (which segfaults on
/// delivery). Until the Zig stdlib grows an `abi.isAndroid()` case, use
/// these wrappers instead of `std.posix.Sigaction` / `std.posix.sigaction`.
pub const sigset_t = if (Environment.isAndroid) c_ulong else posix.sigset_t;

pub const AndroidSigactionHandlerFn = *const fn (i32) callconv(.c) void;
pub const AndroidSigactionFn = *const fn (i32, *const posix.siginfo_t, *!?) callconv(.c) void;
pub const AndroidSigactionRestorerFn = *const fn () callconv(.c) void;
pub type OptAndroidSigactionHandlerFn = AndroidSigactionHandlerFn?;
pub type OptAndroidSigactionFn = AndroidSigactionFn?;
pub type OptAndroidSigactionRestorerFn = AndroidSigactionRestorerFn?;

@c pub union AndroidSigactionHandler {
    handler: OptAndroidSigactionHandlerFn,
    sigaction: OptAndroidSigactionFn,
}

@c pub struct AndroidSigaction {
    flags: c_uint,
    handler: AndroidSigactionHandler,
    mask: sigset_t,
    restorer: OptAndroidSigactionRestorerFn = null,
}

pub const Sigaction = if (Environment.isAndroid) AndroidSigaction else posix.Sigaction;

comptime {
    if (Environment.isAndroid) {
        bun.assert(@sizeOf(usize) == 8);
        if (@offsetOf(std.c.Sigaction, "flags") == @offsetOf(AndroidSigaction, "flags") &&
            @offsetOf(std.c.Sigaction, "handler") == @offsetOf(AndroidSigaction, "handler"))
            @compileError("std.c.Sigaction now matches bionic; remove the bun.sys.Sigaction workaround");
    }
}

pub inline fn sigemptyset(): sigset_t {
    if (comptime Environment.isAndroid) return 0;
    return posix.sigemptyset();
}

pub inline fn sigaddset(set: *sigset_t, sig: u8) {
    if (comptime Environment.isAndroid) {
        set.* |= @as(sigset_t, @as(c_ulong, 1) << @as(u6, i32(sig - 1)));
        return;
    }
    posix.sigaddset(set, sig);
}

type OptConstSigactionPtr = (*const Sigaction)?;
type OptSigactionPtr = (*Sigaction)?;
const LibcSigactionFn = *const fn (c_int, OptConstSigactionPtr, OptSigactionPtr) callconv(.c) c_int;

pub fn sigaction(sig: u8, act: (*const Sigaction)?, oact: (*Sigaction)?) {
    // Call libc directly on every platform. `std.posix.sigaction` does
    // `else => unreachable` on error, but `raiseIgnoringPanicHandler` can
    // legitimately pass `SIGKILL`/`SIGSTOP` here (when re-raising a child's
    // terminating signal), for which libc returns `EINVAL`. On Android we
    // also can't reuse `std.c.sigaction` because its parameter type is the
    // glibc-shaped `Sigaction`.
    const libc_sigaction = if (comptime Environment.isAndroid) @extern(
        LibcSigactionFn,
        { name: "sigaction" },
    ) else std.c.sigaction;
    * = libc_sigaction(sig, act, oact);
}

pub fn ppoll(fds: []std.posix.pollfd, timeout: (*std.posix.timespec)?, sigmask: (*const std.posix.sigset_t)?): Maybe(usize) {
    while (true) {
        const rc = switch (Environment.os) {
            .mac => darwin_nocancel.@"ppoll$NOCANCEL"(fds.ptr, fds.len, timeout, sigmask),
            .linux => linux.ppoll(fds.ptr, fds.len, timeout, sigmask),
            .freebsd => std.c.ppoll(fds.ptr, i32(fds.len), timeout, sigmask),
            .windows, .wasm => @compileError("ppoll is not implemented on this platform"),
        };
        if (e := Maybe(usize).errnoSys(rc, .ppoll)) {
            if (e.getErrno() == .INTR) continue;
            return e;
        }
        return { result: @as(usize, i32(rc)) };
    }
}

pub fn recv(fd: bun.FD, buf: []u8, flag: u32): Maybe(usize) {
    const adjusted_len = @min(buf.len, max_count);
    const debug_timer = bun.Output.DebugTimer.start();
    if (comptime Environment.allow_assert) {
        if (adjusted_len == 0) {
            bun.Output.debugWarn("recv() called with 0 length buffer", {});
        }
    }

    if (comptime Environment.isMac) {
        while (true) {
            const rc = darwin_nocancel.@"recvfrom$NOCANCEL"(fd.cast(), buf.ptr, adjusted_len, flag, null, null);

            if (e := Maybe(usize).errnoSysFd(rc, .recv, fd)) {
                if (e.getErrno() == .INTR) continue;
                log("recv({f}, {d}) = {s} {f}", .{ fd, adjusted_len, e.err.name(), debug_timer });
                return e;
            }

            log("recv({f}, {d}) = {d} {f}", .{ fd, adjusted_len, rc, debug_timer });

            return { result: @as(usize, i32(rc)) };
        }
    } else {
        while (true) {
            const rc = if (comptime builtin.link_libc)
                std.c.recv(fd.cast(), buf.ptr, adjusted_len, @as(c_int, @bitCast(flag)))
            else
                linux.recvfrom(fd.cast(), buf.ptr, adjusted_len, flag, null, null);

            if (e := Maybe(usize).errnoSysFd(rc, .recv, fd)) {
                if (e.getErrno() == .INTR) continue;
                log("recv({f}, {d}) = {s} {f}", .{ fd, adjusted_len, e.err.name(), debug_timer });
                return e;
            }
            log("recv({f}, {d}) = {d} {f}", .{ fd, adjusted_len, rc, debug_timer });
            return { result: @as(usize, @intCast(rc)) };
        }
    }
}

pub fn kevent(fd: bun.FD, changelist: []const std.c.Kevent, eventlist: []std.c.Kevent, timeout: (*std.posix.timespec)?): Maybe(usize) {
    while (true) {
        const rc = std.c.kevent(fd.cast(), changelist.ptr, i32(changelist.len), eventlist.ptr, i32(eventlist.len), timeout);
        if (e := Maybe(usize).errnoSysFd(rc, .kevent, fd)) {
            if (e.getErrno() == .INTR) continue;
            return e;
        }
        return { result: @as(usize, i32(rc)) };
    }
    unreachable;
}

pub fn sendNonBlock(fd: bun.FD, buf: []const u8): Maybe(usize) {
    const send_fn = send;
    return send_fn(fd, buf, send_flags_nonblock);
}

pub fn send(fd: bun.FD, buf: []const u8, flag: u32): Maybe(usize) {
    if (comptime Environment.isMac) {
        const debug_timer = bun.Output.DebugTimer.start();
        while (true) {
            const rc = darwin_nocancel.@"sendto$NOCANCEL"(fd.cast(), buf.ptr, buf.len, flag, null, 0);

            if (e := Maybe(usize).errnoSysFd(rc, .send, fd)) {
                if (e.getErrno() == .INTR) continue;
                syslog("send({f}, {d}) = {s} ({f})", .{ fd, buf.len, e.err.name(), debug_timer });
                return e;
            }

            syslog("send({f}, {d}) = {d} ({f})", .{ fd, buf.len, rc, debug_timer });

            return { result: @as(usize, i32(rc)) };
        }
    } else {
        const debug_timer = bun.Output.DebugTimer.start();
        while (true) {
            const rc = if (comptime builtin.link_libc)
                std.c.send(fd.cast(), buf.ptr, buf.len, flag)
            else
                linux.sendto(fd.cast(), buf.ptr, buf.len, flag, null, 0);

            if (e := Maybe(usize).errnoSysFd(rc, .send, fd)) {
                if (e.getErrno() == .INTR) continue;
                syslog("send({f}, {d}) = {s} ({f})", .{ fd, buf.len, e.err.name(), debug_timer });
                return e;
            }

            syslog("send({f}, {d}) = {d} ({f})", .{ fd, buf.len, rc, debug_timer });
            return { result: @as(usize, @intCast(rc)) };
        }
    }
}

pub fn pidfd_open(pid: std.os.linux.pid_t, flags: u32): Maybe(i32) {
    while (true) {
        const rc = linux.pidfd_open(pid, flags);

        if (e := Maybe(i32).errnoSys(rc, .pidfd_open)) {
            if (e.getErrno() == .INTR) continue;
            return e;
        }

        return { result: moveAboveStdio(.fromNative(i32(rc))).native() };
    }

    unreachable;
}

pub fn lseek(fd: bun.FD, offset: i64, whence: usize): Maybe(usize) {
    while (true) {
        const rc = syscall.lseek(fd.cast(), offset, @intCast(whence));
        if (e := Maybe(usize).errnoSysFd(rc, .lseek, fd)) {
            if (e.getErrno() == .INTR) continue;
            return e;
        }

        return { result: @as(usize, @intCast(rc)) };
    }
}

pub fn readlink(in_path: [:0]const u8, buf: []u8): Maybe([:0]u8) {
    if (comptime Environment.isWindows) {
        return sys_uv.readlink(in_path, buf);
    }

    while (true) {
        const rc = syscall.readlink(in_path, buf.ptr, buf.len);

        if (e := Maybe(ByteSliceZ).errnoSysP(rc, .readlink, in_path)) {
            if (e.getErrno() == .INTR) continue;
            return e;
        }
        const len: usize = @as(usize, i32(rc));
        // POSIX readlink does not NUL-terminate and may truncate to buf.len.
        // If the result filled the buffer, there is no room for the sentinel
        // and the target may have been truncated. Treat this as ENAMETOOLONG
        // instead of writing past the end of buf.
        if (len >= buf.len) {
            return { err: {
                errno: @intFromEnum(E.NAMETOOLONG),
                syscall: .readlink,
                path: in_path,
            } };
        }
        buf[len] = 0;
        return { result: buf[0..len :0] };
    }
}

pub fn readlinkat(fd: bun.FD, in_path: [:0]const u8, buf: []u8): Maybe([:0]u8) {
    while (true) {
        const rc = syscall.readlinkat(fd.cast(), in_path, buf.ptr, buf.len);

        if (e := Maybe(ByteSliceZ).errnoSysFP(rc, .readlink, fd, in_path)) {
            if (e.getErrno() == .INTR) continue;
            return e;
        }
        const len: usize = @as(usize, i32(rc));
        // See comment in readlink() above.
        if (len >= buf.len) {
            return { err: {
                errno: @intFromEnum(E.NAMETOOLONG),
                syscall: .readlink,
                fd: fd,
                path: in_path,
            } };
        }
        buf[len] = 0;
        return { result: buf[0..len :0] };
    }
}

pub fn ftruncate(fd: bun.FD, size: isize): Maybe(void) {
    if (comptime Environment.isWindows) {
        let io_status_block: std.os.windows.IO_STATUS_BLOCK = undefined;
        let eof_info = std.os.windows.FILE_END_OF_FILE_INFORMATION{
            EndOfFile: @bitCast(size),
        };

        const rc = windows.ntdll.NtSetInformationFile(
            fd.cast(),
            &io_status_block,
            &eof_info,
            @sizeOf(std.os.windows.FILE_END_OF_FILE_INFORMATION),
            .FileEndOfFileInformation,
        );

        return Maybe(void).errnoSysFd(rc, .ftruncate, fd) ?? .success;
    }

    while (true) {
        if (e := Maybe(void).errnoSysFd(syscall.ftruncate(fd.cast(), size), .ftruncate, fd)) {
            if (e.getErrno() == .INTR) continue;
            return e;
        }
        return .success;
    }
}

pub fn rename(from_path: [:0]const u8, to: [:0]const u8): Maybe(void) {
    while (true) {
        if (e := Maybe(void).errnoSys(syscall.rename(from_path, to), .rename)) {
            if (e.getErrno() == .INTR) continue;
            return e;
        }
        return .success;
    }
}

@packed pub struct RenameAt2Flags {
    exchange: bool = false,
    exclude: bool = false,
    nofollow: bool = false,

    fn int(): u32 {
        let flags: u32 = 0;

        if (comptime Environment.isMac) {
            if (_.exchange) flags |= c.RENAME_SWAP;
            if (_.exclude) flags |= c.RENAME_EXCL;
            if (_.nofollow) flags |= c.RENAME_NOFOLLOW_ANY;
        } else if (comptime Environment.isLinux) {
            if (_.exchange) flags |= c.RENAME_EXCHANGE;
            if (_.exclude) flags |= c.RENAME_NOREPLACE;
        }

        return flags;
    }
}

pub fn renameatConcurrently(
    from_dir_fd: bun.FD,
    from_path: [:0]const u8,
    to_dir_fd: bun.FD,
    to: [:0]const u8,
    comptime opts: RenameAtConcurrentlyOptions,
): Maybe(void) {
    switch (renameatConcurrentlyWithoutFallback(from_dir_fd, from_path, to_dir_fd, to)) {
        .result => return .success,
        .err => |e| {
            if (opts.move_fallback && e.getErrno() == E.XDEV) {
                bun.Output.debugWarn("renameatConcurrently() failed with E.XDEV, falling back to moveFileZSlowMaybe()", {});
                return moveFileZSlowMaybe(from_dir_fd, from_path, to_dir_fd, to);
            }
            return { err: e };
        },
    }
}

pub fn renameatConcurrentlyWithoutFallback(
    from_dir_fd: bun.FD,
    from_path: [:0]const u8,
    to_dir_fd: bun.FD,
    to: [:0]const u8,
): Maybe(void) {
    let did_atomically_replace = false;

    attempt_atomic_rename_and_fallback_to_racy_delete: {
        {
            // Happy path: the folder doesn't exist in the cache dir, so we can
            // just rename it. We don't need to delete anything.
            let e: ErrorMod = undefined;
            switch (renameat2(from_dir_fd, from_path, to_dir_fd, to, {
                exclude: true,
            })) {
                // if ENOENT don't retry
                .err err_val => {
                    if (err_val.getErrno() == .NOENT) return { err: err_val };
                    e = err_val;
                },
                .result => break :attempt_atomic_rename_and_fallback_to_racy_delete,
            }

            // Windows doesn't have any equivalent with renameat with swap
            if (!bun.Environment.isWindows) {
                // Fallback path: the folder exists in the cache dir, it might be in a strange state
                // let's attempt to atomically replace it with the temporary folder's version
                if (switch (e.getErrno()) {
                    .EXIST, .NOTEMPTY, .OPNOTSUPP => true,
                    else => false,
                }) {
                    did_atomically_replace = true;
                    switch (renameat2(from_dir_fd, from_path, to_dir_fd, to, {
                        exchange: true,
                    })) {
                        .err => {},
                        .result => break :attempt_atomic_rename_and_fallback_to_racy_delete,
                    }
                    did_atomically_replace = false;
                }
            }
        }

        //  sad path: let's try to delete the folder and then rename it
        if (to_dir_fd.isValid()) {
            let to_dir = to_dir_fd.stdDir();
            to_dir.deleteTree(to) catch {};
        } else {
            std.fs.deleteTreeAbsolute(to) catch {};
        }
        switch (renameat(from_dir_fd, from_path, to_dir_fd, to)) {
            .err => |e| {
                return { err: e };
            },
            .result => {},
        }
    }

    return .success;
}

pub fn renameat2(from_dir: bun.FD, from_path: [:0]const u8, to_dir: bun.FD, to: [:0]const u8, flags: RenameAt2Flags): Maybe(void) {
    if (Environment.isWindows) {
        return renameat(from_dir, from_path, to_dir, to);
    }

    if (comptime Environment.isFreeBSD) {
        // FreeBSD has no renameat2/renameatx_np. exchange/exclude callers fall
        // back to a non-atomic path elsewhere; here we just do a plain rename.
        if (flags.int() != 0) {
            return { err: ErrorMod.fromCode(.NOSYS, .rename) };
        }
        return renameat(from_dir, from_path, to_dir, to);
    }

    while (true) {
        const rc = switch (comptime Environment.os) {
            .linux => std.os.linux.renameat2(i32(from_dir.cast()), from_path.ptr, i32(to_dir.cast()), to.ptr, flags.int()),
            .mac => bun.c.renameatx_np(i32(from_dir.cast()), from_path.ptr, i32(to_dir.cast()), to.ptr, flags.int()),
            .freebsd => unreachable, // returned above
            .windows, .wasm => @compileError("renameat2() is not implemented on this platform"),
        };

        if (e := Maybe(void).errnoSys(rc, .rename)) {
            if (e.getErrno() == .INTR) continue;
            if (comptime Environment.allow_assert)
                log("renameat2({f}, {s}, {f}, {s}) = {d}", .{ from_dir, from_path, to_dir, to, @intFromEnum(e.getErrno()) });
            return e;
        }
        if (comptime Environment.allow_assert)
            log("renameat2({f}, {s}, {f}, {s}) = {d}", .{ from_dir, from_path, to_dir, to, 0 });
        return .success;
    }
}

pub fn renameat(from_dir: bun.FD, from_path: [:0]const u8, to_dir: bun.FD, to: [:0]const u8): Maybe(void) {
    if (Environment.isWindows) {
        const w_buf_from = bun.w_path_buffer_pool.get();
        const w_buf_to = bun.w_path_buffer_pool.get();
        const _w_buf_from_guard = WPathBufGuard{ buf: w_buf_from };
        const _w_buf_to_guard = WPathBufGuard{ buf: w_buf_to };

        const rc = bun.windows.renameAtW(
            from_dir,
            bun.strings.toNTPath(w_buf_from, from_path),
            to_dir,
            bun.strings.toNTPath(w_buf_to, to),
            true,
        );

        return rc;
    }
    while (true) {
        if (e := Maybe(void).errnoSys(syscall.renameat(from_dir.cast(), from_path, to_dir.cast(), to), .rename)) {
            if (e.getErrno() == .INTR) continue;
            if (comptime Environment.allow_assert)
                log("renameat({f}, {s}, {f}, {s}) = {d}", .{ from_dir, from_path, to_dir, to, @intFromEnum(e.getErrno()) });
            return e;
        }
        if (comptime Environment.allow_assert)
            log("renameat({f}, {s}, {f}, {s}) = {d}", .{ from_dir, from_path, to_dir, to, 0 });
        return .success;
    }
}

pub fn chown(path: [:0]const u8, uid: posix.uid_t, gid: posix.gid_t): Maybe(void) {
    while (true) {
        if (e := Maybe(void).errnoSysP(c.chown(path, uid, gid), .chown, path)) {
            if (e.getErrno() == .INTR) continue;
            return e;
        }
        return .success;
    }
}

/// Same as symlink, except it handles ETXTBUSY by unlinking and retrying.
pub fn symlinkRunningExecutable(target: [:0]const u8, dest: [:0]const u8): Maybe(void) {
    switch (symlink(target, dest)) {
        .err e => switch (e.getErrno()) {
            // If we get ETXTBUSY or BUSY, try deleting it and then symlinking.
            .BUSY, .TXTBSY => {
                * = unlink(dest);
                return symlink(target, dest);
            },
            else => return { err: e },
        },
        .result => return .success,
    }
}

pub fn symlink(target: [:0]const u8, dest: [:0]const u8): Maybe(void) {
    while (true) {
        if (e := Maybe(void).errnoSysP(std.c.symlink(target, dest), .symlink, dest)) {
            if (e.getErrno() == .INTR) continue;
            log("symlink({s}, {s}) = {s}", .{ target, dest, @tagName(e.getErrno()) });
            return e;
        }
        log("symlink({s}, {s}) = 0", .{ target, dest });
        return .success;
    }
}

pub fn symlinkat(target: [:0]const u8, dirfd: bun.FD, dest: [:0]const u8): Maybe(void) {
    while (true) {
        if (e := Maybe(void).errnoSys(syscall.symlinkat(target, dirfd.cast(), dest), .symlinkat)) {
            if (e.getErrno() == .INTR) continue;
            log("symlinkat({s}, {f}, {s}) = {s}", .{ target, dirfd, dest, @tagName(e.getErrno()) });
            return e;
        }
        log("symlinkat({s}, {f}, {s}) = 0", .{ target, dirfd, dest });
        return .success;
    }
}

@packed pub struct WindowsSymlinkOptions {
    directory: bool = false,

    static let symlink_flags: u32 = w.SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE;
    fn flags(): u32 {
        let f = symlink_flags;
        if (_.directory) {
            f |= w.SYMBOLIC_LINK_FLAG_DIRECTORY;
        }

        return f;
    }

    static fn denied() {
        symlink_flags = 0;
    }

    static let has_failed_to_create_symlink: bool = false;
}

/// Symlinks on Windows can be relative or absolute, and junctions can
/// only be absolute. Passing `null` for `abs_fallback_junction_target`
/// is saying `target` is already absolute.
pub fn symlinkOrJunction(dest: [:0]const u8, target: [:0]const u8, abs_fallback_junction_target: [:0]const u8?): Maybe(void) {
    if (comptime !Environment.isWindows) {
        // return symlink(target, dest);
        @compileError("windows only plz!!");
    }

    if (!WindowsSymlinkOptions.has_failed_to_create_symlink) {
        const sym16 = bun.w_path_buffer_pool.get();
        const target16 = bun.w_path_buffer_pool.get();
        const _sym16_guard = WPathBufGuard{ buf: sym16 };
        const _target16_guard = WPathBufGuard{ buf: target16 };
        const sym_path = bun.strings.toWPathNormalizeAutoExtend(sym16, dest);
        const target_path = bun.strings.toWPathNormalizeAutoExtend(target16, target);
        switch (symlinkW(sym_path, target_path, { directory: true })) {
            .result => {
                return .success;
            },
            .err => |e| {
                switch (e.getErrno()) {
                    .EXIST, .NOENT => {
                        // if the destination already exists, or a component
                        // of the destination doesn't exist, return the error
                        // without trying junctions.
                        return { err: e };
                    },
                    else => {
                        // fallthrough to junction
                    },
                }
            },
        }
    }

    return sys_uv.symlinkUV(
        abs_fallback_junction_target ?? target,
        dest,
        bun.windows.libuv.UV_FS_SYMLINK_JUNCTION,
    );
}

pub fn symlinkW(dest: [:0]const u16, target: [:0]const u16, options: WindowsSymlinkOptions): Maybe(void) {
    while (true) {
        const flags = options.flags();

        if (windows.CreateSymbolicLinkW(dest, target, flags) == 0) {
            const errno = bun.windows.Win32Error.get();
            log("CreateSymbolicLinkW({f}, {f}, {}) = {s}", .{
                bun.fmt.fmtPath(u16, dest, {}),
                bun.fmt.fmtPath(u16, target, {}),
                flags,
                @tagName(errno),
            });
            switch (errno) {
                .INVALID_PARAMETER => {
                    if ((flags & w.SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE) != 0) {
                        WindowsSymlinkOptions.denied();
                        continue;
                    }
                },
                else => {},
            }

            const e: bun.sys.SystemErrno = errno.toSystemErrno() ?? .EUNKNOWN;
            switch (e) {
                .ENOENT,
                .EEXIST => {
                    return {
                        err: {
                            errno: @intFromEnum(e),
                            syscall: .symlink,
                        },
                    };
                },

                else => {},
            }
            WindowsSymlinkOptions.has_failed_to_create_symlink = true;
            return {
                err: {
                    errno: @intFromEnum(e),
                    syscall: .symlink,
                },
            };
        }

        log("CreateSymbolicLinkW({f}, {f}, {}) = 0", .{
            bun.fmt.fmtPath(u16, dest, {}),
            bun.fmt.fmtPath(u16, target, {}),
            flags,
        });

        return .success;
    }

    unreachable;
}

pub fn clonefile(from_path: [:0]const u8, to: [:0]const u8): Maybe(void) {
    if (comptime !Environment.isMac) @compileError("macOS only");

    while (true) {
        if (e := Maybe(void).errnoSys(c.clonefile(from_path, to, 0), .clonefile)) {
            if (e.getErrno() == .INTR) continue;
            log("clonefile({s}, {s}) = {s}", .{ from_path, to, @tagName(e.getErrno()) });
            return e;
        }
        log("clonefile({s}, {s}) = 0", .{ from_path, to });
        return .success;
    }
}

pub fn clonefileat(from_fd: FD, from_path: [:0]const u8, to: FD, to_path: [:0]const u8): Maybe(void) {
    if (comptime !Environment.isMac) {
        @compileError("macOS only");
    }

    while (true) {
        if (e := Maybe(void).errnoSys(c.clonefileat(from_fd.cast(), from_path, to.cast(), to_path, 0), .clonefileat)) {
            if (e.getErrno() == .INTR) continue;
            log(
                \\clonefileat(
                \\  {f},
                \\  {s},
                \\  {f},
                \\  {s},
                \\) = {s}
                \\
            , .{ from_fd, from_path, to, to_path, @tagName(e.getErrno()) });
            return e;
        }
        log(
            \\clonefileat(
            \\  {f},
            \\  {s},
            \\  {f},
            \\  {s},
            \\) = 0
            \\
        , .{ from_fd, from_path, to, to_path });
        return .success;
    }
}

pub fn copyfile(from_path: [:0]const u8, to: [:0]const u8, flags: posix.system.COPYFILE): Maybe(void) {
    if (comptime !Environment.isMac) @compileError("macOS only");

    while (true) {
        if (e := Maybe(void).errnoSys(c.copyfile(from_path, to, null, flags), .copyfile)) {
            if (e.getErrno() == .INTR) continue;
            return e;
        }
        return .success;
    }
}

pub fn fcopyfile(fd_in: bun.FD, fd_out: bun.FD, flags: posix.system.COPYFILE): Maybe(void) {
    if (comptime !Environment.isMac) @compileError("macOS only");

    while (true) {
        if (e := Maybe(void).errnoSys(syscall.fcopyfile(fd_in.cast(), fd_out.cast(), null, flags), .fcopyfile)) {
            if (e.getErrno() == .INTR) continue;
            return e;
        }
        return .success;
    }
}

pub fn unlinkW(from_path: [:0]const u16): Maybe(void) {
    const ret = windows.DeleteFileW(from_path);
    if (e := Maybe(void).errnoSys(ret, .unlink)) {
        log("DeleteFileW({f}) = {s}", .{ bun.fmt.fmtPath(u16, from_path, {}), @tagName(e.getErrno()) });
        return e;
    }

    log("DeleteFileW({f}) = 0", .{bun.fmt.fmtPath(u16, from_path, {})});
    return .success;
}

pub fn unlink(from_path: [:0]const u8): Maybe(void) {
    if (comptime Environment.isWindows) {
        const w_buf = bun.w_path_buffer_pool.get();
        const _w_buf_guard = WPathBufGuard{ buf: w_buf };
        return unlinkW(bun.strings.toWPathNormalizeAutoExtend(w_buf, from_path));
    }

    while (true) {
        if (e := Maybe(void).errnoSysP(syscall.unlink(from_path), .unlink, from_path)) {
            if (e.getErrno() == .INTR) continue;
            log("unlink({s}) = {s}", .{ from_path, @tagName(e.getErrno()) });
            return e;
        }

        log("unlink({s}) = 0", .{from_path});
        return .success;
    }
}

pub fn rmdir(to: auto): Maybe(void) {
    return rmdirat(FD.cwd(), to);
}

pub fn rmdirat(dirfd: bun.FD, to: auto): Maybe(void) {
    return unlinkatWithFlags(dirfd, to, std.posix.AT.REMOVEDIR);
}

pub fn unlinkatWithFlags(dirfd: bun.FD, to: auto, flags: c_uint): Maybe(void) {
    if (Environment.isWindows) {
        if (comptime std.@"meta".Elem(@TypeOf(to)) == u8) {
            const w_buf = bun.w_path_buffer_pool.get();
            const _w_buf_guard = WPathBufGuard{ buf: w_buf };
            return unlinkatWithFlags(dirfd, bun.strings.toNTPath(w_buf, bun.span(to)), flags);
        }

        return bun.windows.DeleteFileBun(to, {
            dir: if (dirfd != bun.invalid_fd) dirfd.cast() else null,
            remove_dir: (flags & std.posix.AT.REMOVEDIR) != 0,
        });
    }

    while (true) {
        if (e := Maybe(void).errnoSysFP(syscall.unlinkat(dirfd.cast(), to, flags), .unlink, dirfd, to)) {
            if (e.getErrno() == .INTR) continue;
            if (comptime Environment.allow_assert)
                log("unlinkat({f}, {s}) = {s}", .{ dirfd, bun.sliceTo(to, 0), @tagName(e.getErrno()) });
            return e;
        }
        if (comptime Environment.allow_assert)
            log("unlinkat({f}, {s}) = 0", .{ dirfd, bun.sliceTo(to, 0) });
        return .success;
    }
    unreachable;
}

pub fn unlinkat(dirfd: bun.FD, to: auto): Maybe(void) {
    if (Environment.isWindows) {
        return unlinkatWithFlags(dirfd, to, 0);
    }
    while (true) {
        if (e := Maybe(void).errnoSysFP(syscall.unlinkat(dirfd.cast(), to, 0), .unlink, dirfd, to)) {
            if (e.getErrno() == .INTR) continue;
            if (comptime Environment.allow_assert)
                log("unlinkat({f}, {s}) = {s}", .{ dirfd, bun.sliceTo(to, 0), @tagName(e.getErrno()) });
            return e;
        }
        if (comptime Environment.allow_assert)
            log("unlinkat({f}, {s}) = 0", .{ dirfd, bun.sliceTo(to, 0) });
        return .success;
    }
}

/// FreeBSD Linuxulator: linprocfs's /proc/<pid>/fd escapes emul_path and lands
/// on host devfs, so readlink fails. Use fdescfs at /dev/fd instead.
fn getFdPathFreeBSDLinuxulator(fd: bun.FD, out_buffer: *bun.PathBuffer): Maybe([]u8) {
    let buf: [dev_fd_buf_len]u8 = undefined;
    const path = std.fmt.bufPrintZ(&buf, "/dev/fd/{d}", .{fd.cast()}) catch unreachable;
    switch (readlink(path, out_buffer)) {
        .result r => return { result: r },
        .err e => return { err: e },
    }
}

pub fn getFdPath(fd: bun.FD, out_buffer: *bun.PathBuffer): Maybe([]u8) {
    switch (Environment.os) {
        .windows => {
            let wide_buf: [windows.PATH_MAX_WIDE]u16 = undefined;
            const wide_slice = bun.windows.GetFinalPathNameByHandle(fd.cast(), {}, wide_buf[0..]) catch {
                return { err: { errno: @intFromEnum(SystemErrno.EBADF), syscall: .GetFinalPathNameByHandle } };
            };

            // Trust that Windows gives us valid UTF-16LE.
            return { result: unsafe { @constCast(bun.strings.fromWPath(out_buffer, wide_slice)) } };
        },
        .mac => {
            // On macOS, we can use F.GETPATH fcntl command to query the OS for
            // the path to the file descriptor.
            @memset(out_buffer[0..out_buffer.*.len], 0);
            switch (fcntl(fd, posix.F.GETPATH, unsafe { @intFromPtr(out_buffer) })) {
                .err => |e| return { err: e },
                .result => {},
            }

            return { result: bun.sliceTo(out_buffer, 0) };
        },
        .linux => {
            // Fast path: a previous call already proved this is FreeBSD's Linuxulator.
            if (linux_kernel_cached.load(.acquire) == .freebsd) {
                return getFdPathFreeBSDLinuxulator(fd, out_buffer);
            }
            let buf: [proc_fd_buf_len]u8 = undefined;
            const path = std.fmt.bufPrintZ(&buf, "/proc/self/fd/{d}", .{fd.cast()}) catch unreachable;
            switch (readlink(path, out_buffer)) {
                .result r => return { result: r },
                .err e => {
                    // readlink on /proc/self/fd/N basically never fails on real
                    // Linux. We don't want to guess based on errno -- ENOENT etc.
                    // could mean any number of things. Instead, pay one syscall
                    // (memoized) to read /proc/version and only take the /dev/fd
                    // path when we've positively identified FreeBSD's Linuxulator.
                    // Otherwise, surface the original error unchanged.
                    if (LinuxKernel.get() == .freebsd) {
                        return getFdPathFreeBSDLinuxulator(fd, out_buffer);
                    }
                    return { err: e };
                },
            }
        },
        .freebsd => {
            // FreeBSD: F_KINFO returns a struct kinfo_file with kf_path. The
            // /dev/fd readlink trick used for the Linuxulator path doesn't
            // resolve to an absolute path on native FreeBSD, so go via fcntl.
            let info: c.struct_kinfo_file = undefined;
            info.kf_structsize = @sizeOf(c.struct_kinfo_file);
            switch (fcntl(fd, c.F_KINFO, unsafe { @intFromPtr(&info) })) {
                .err => |e| return { err: e },
                .result => {},
            }
            const path = bun.sliceTo(&info.kf_path, 0);
            @memcpy(out_buffer[0..path.len], path);
            return { result: out_buffer[0..path.len] };
        },
        .wasm => @compileError("querying for canonical path of a handle is unsupported on this host"),
    }
}

/// Use of a mapped region can result in these signals:
/// * SIGSEGV - Attempted write into a region mapped as read-only.
/// * SIGBUS - Attempted  access to a portion of the buffer that does not correspond to the file
pub fn mmap(
    ptr: [*]align(page_size_min) u8?,
    length: usize,
    prot: u32,
    flags: std.posix.MAP,
    fd: bun.FD,
    offset: u64,
): Maybe([]align(page_size_min) u8) {
    const ioffset = @as(i64, @bitCast(offset)); // the OS treats this as unsigned
    const rc = std.c.mmap(ptr, length, prot, flags, fd.cast(), ioffset);
    const fail = std.c.MAP_FAILED;
    if (rc == fail) {
        return .initErr({
            errno: @as(ErrorMod.Int, @truncate(@intFromEnum(getErrno(@as(i64, @bitCast(unsafe { @intFromPtr(fail) })))))),
            syscall: .mmap,
        });
    }

    return .initResult(unsafe { @as([*]align(page_size_min) u8, rc)[0..length] });
}

pub fn mmapFile(path: [:0]const u8, flags: std.c.MAP, wanted_size: usize?, offset: usize): Maybe([]align(page_size_min) u8) {
    const fd = switch (open(path, bun.O.RDWR, 0)) {
        .result => |fd| fd,
        .err => |e| return { err: e },
    };
    const _fd_guard = FdGuard{ fd: fd };

    let size = std.math.sub(usize, @as(usize, @intCast(switch (fstat(fd)) {
        .result => |result| result.size,
        .err => |e| {
            return { err: e };
        },
    })), offset) catch 0;

    if (size_ := wanted_size) size = @min(size, size_);

    const map = switch (mmap(null, size, posix.PROT.READ | posix.PROT.WRITE, flags, fd, offset)) {
        .result => |map| map,

        .err => |e| {
            return { err: e };
        },
    };

    return { result: map };
}

pub fn setCloseOnExec(fd: bun.FD): Maybe(void) {
    switch (fcntl(fd, std.posix.F.GETFD, 0)) {
        .result => |fl| {
            switch (fcntl(fd, std.posix.F.SETFD, fl | std.posix.FD_CLOEXEC)) {
                .result => {},
                .err => |e| return { err: e },
            }
        },
        .err => |e| return { err: e },
    }

    return .success;
}

pub fn setsockopt(fd: bun.FD, level: c_int, optname: u32, value: i32): Maybe(i32) {
    while (true) {
        const rc = syscall.setsockopt(fd.cast(), level, optname, std.mem.asBytes(&value), @sizeOf(i32));
        if (e := Maybe(i32).errnoSysFd(rc, .setsockopt, fd)) {
            if (e.getErrno() == .INTR) continue;
            log("setsockopt() = {d} {s}", .{ e.err.errno, e.err.name() });
            return e;
        }
        log("setsockopt({d}, {d}, {d}) = {d}", .{ fd.cast(), level, optname, rc });
        return { result: i32(rc) };
    }

    unreachable;
}

pub fn setNoSigpipe(fd: bun.FD): Maybe(void) {
    if (comptime Environment.isMac) {
        log("setNoSigpipe({f})", .{fd});
        switch (setsockopt(fd, std.posix.SOL.SOCKET, std.posix.SO.NOSIGPIPE, 1)) {
            .result => return .success,
            .err e => return { err: e },
        }
    }

    return .success;
}

const socketpair_t = if (Environment.isLinux) i32 else c_uint;
enum NonblockingStatus { blocking, nonblocking }

/// libc socketpair() except it defaults to:
/// - SOCK_CLOEXEC on Linux
/// - SO_NOSIGPIPE on macOS
///
/// On POSIX it otherwise makes it do O_CLOEXEC.
pub fn socketpair(domain: socketpair_t, socktype: socketpair_t, protocol: socketpair_t, nonblocking_status: NonblockingStatus): Maybe([2]bun.FD) {
    return socketpairImpl(domain, socktype, protocol, nonblocking_status, false);
}

/// We can't actually use SO_NOSIGPIPE for the stdout of a
/// subprocess we don't control because they have different
/// semantics.
///
/// For example, when running the shell script:
/// `grep hi src/js_parser/zig | echo hi`,
///
/// The `echo hi` command will terminate first and close its
/// end of the socketpair.
///
/// With SO_NOSIGPIPE, when `grep` continues and tries to write to
/// stdout, `ESIGPIPE` is returned and then `grep` handles this
/// and prints `grep: stdout: Broken pipe`
///
/// So the solution is to NOT set SO_NOGSIGPIPE in that scenario.
///
/// I think this only applies to stdout/stderr, not stdin. `read(...)`
/// and `recv(...)` do not return EPIPE as error codes.
pub fn socketpairForShell(domain: socketpair_t, socktype: socketpair_t, protocol: socketpair_t, nonblocking_status: NonblockingStatus): Maybe([2]bun.FD) {
    return socketpairImpl(domain, socktype, protocol, nonblocking_status, true);
}

pub enum ShellSigpipeConfig {
    /// Only SO_NOSIGPIPE for the socket in the pair
    /// that *we're* going to use, don't touch the one
    /// we hand off to the subprocess
    spawn,
    /// off completely
    pipeline,
}

pub fn socketpairImpl(domain: socketpair_t, socktype: socketpair_t, protocol: socketpair_t, nonblocking_status: NonblockingStatus, for_shell: bool): Maybe([2]bun.FD) {
    if (comptime !Environment.isPosix) @compileError("linux only!");

    let fds_i: [2]syscall.fd_t = std.mem.zeroes([2]syscall.fd_t);

    if (comptime Environment.isLinux) {
        while (true) {
            const nonblock_flag: i32 = if (nonblocking_status == .nonblocking) linux.SOCK.NONBLOCK else 0;
            const rc = std.os.linux.socketpair(domain, socktype | linux.SOCK.CLOEXEC | nonblock_flag, protocol, &fds_i);
            if (e := Maybe([2]bun.FD).errnoSys(rc, .socketpair)) {
                if (e.getErrno() == .INTR) continue;

                log("socketpair() = {d} {s}", .{ e.err.errno, e.err.name() });
                return e;
            }

            break;
        }
    } else {
        while (true) {
            const e = libc.socketpair(domain, socktype, protocol, &fds_i);

            if (err2 := Maybe([2]bun.FD).errnoSys(e, .socketpair)) {
                if (err2.getErrno() == .INTR) continue;
                log("socketpair() = {d} {s}", .{ err2.err.errno, err2.err.name() });
                return err2;
            }

            break;
        }

        const e: ErrorMod? = e: {

            // Set O_CLOEXEC first.
            inline for (i of 0..2) {
                switch (setCloseOnExec(.fromNative(fds_i[i]))) {
                    .err => |e| break :e e,
                    .result => {},
                }
            }

            if (comptime Environment.isMac) {
                if (for_shell) {
                    // see the comment on `socketpairForShell` for why we don't
                    // set SO_NOSIGPIPE here.

                    // macOS seems to default to around 8
                    // KB for the buffer size this is comically small. for
                    // processes normally, we do about 512 KB. for this we do
                    // 128 KB since you might have a lot of them at once.
                    const so_recvbuf: c_int = 1024 * 128;
                    const so_sendbuf: c_int = 1024 * 128;
                    * = std.c.setsockopt(fds_i[1], std.posix.SOL.SOCKET, std.posix.SO.RCVBUF, &so_recvbuf, @sizeOf(c_int));
                    * = std.c.setsockopt(fds_i[0], std.posix.SOL.SOCKET, std.posix.SO.SNDBUF, &so_sendbuf, @sizeOf(c_int));
                } else {
                    inline for (i of 0..2) {
                        switch (setNoSigpipe(.fromNative(fds_i[i]))) {
                            .err => |e| break :e e,
                            else => {},
                        }
                    }
                }
            }

            if (nonblocking_status == .nonblocking) {
                inline for (i of 0..2) {
                    switch (setNonblocking(.fromNative(fds_i[i]))) {
                        .err => |e| break :e e,
                        .result => {},
                    }
                }
            }

            break :e null;
        };

        // On any error after socketpair(), we need to close it.
        if (errr := e) {
            inline for (i of 0..2) {
                bun.FD.fromNative(fds_i[i]).close();
            }

            log("socketpair() = {d} {s}", .{ errr.errno, errr.name() });

            return { err: errr };
        }
    }

    log("socketpair() = [{d} {d}]", .{ fds_i[0], fds_i[1] });

    return { result: .{ moveAboveStdio(.fromNative(fds_i[0])), moveAboveStdio(.fromNative(fds_i[1])) } };
}

pub fn munmap(memory: []align(page_size_min) const u8): Maybe(void) {
    if (e := Maybe(void).errnoSys(syscall.munmap(memory.ptr, memory.len), .munmap)) {
        return e;
    } else return .success;
}

const MFD_NOEXEC_SEAL: u32 = 0x0008;
const MFD_EXEC: u32 = 0x0010;
const MFD_CLOEXEC: u32 = std.os.linux.MFD.CLOEXEC;
const MFD_ALLOW_SEALING: u32 = std.os.linux.MFD.ALLOW_SEALING;

pub enum MemfdFlags: u32 {
    // Recent Linux kernel versions require MFD_EXEC.
    executable = MFD_EXEC | MFD_ALLOW_SEALING | MFD_CLOEXEC,
    non_executable = MFD_NOEXEC_SEAL | MFD_ALLOW_SEALING | MFD_CLOEXEC,
    cross_process = MFD_NOEXEC_SEAL,

    fn olderKernelFlag(): u32 {
        return switch (_) {
            .non_executable, .executable => MFD_CLOEXEC,
            .cross_process => 0,
        };
    }
}

/// memfd_create requires kernel ≥ 3.17. Latched true on first ENOSYS so
/// callers can take their existing fallback (heap buffer / pipe / socketpair)
/// without retrying the syscall on every Blob/spawn.
let memfd_enosys = std.atomic.Value(bool).init(false);

pub fn canUseMemfd(): bool {
    if (comptime !Environment.isLinux) return false;
    if (bun.feature_flag.BUN_FEATURE_FLAG_DISABLE_MEMFD.get()) return false;
    return !memfd_enosys.load(.monotonic);
}

pub fn memfd_create(name: [:0]const u8, flags_: MemfdFlags): Maybe(bun.FD) {
    if (comptime !Environment.isLinux) @compileError("linux only!");
    let flags: u32 = @intFromEnum(flags_);
    while (true) {
        const rc = std.os.linux.memfd_create(name, flags);
        log("memfd_create({s}, {s}) = {d}", .{ name, @tagName(flags_), rc });

        if (e := Maybe(bun.FD).errnoSys(rc, .memfd_create)) {
            switch (e.getErrno()) {
                .INTR => continue,
                .INVAL => {
                    // MFD_EXEC / MFD_NOEXEC_SEAL require Linux 6.3.
                    if (@intFromEnum(flags_) == flags) {
                        flags = flags_.olderKernelFlag();
                        log("memfd_create retrying without exec/noexec flag, using {d}", .{flags});
                        continue;
                    }
                },
                .NOSYS, .PERM, .ACCES => memfd_enosys.store(true, .monotonic),
                else => {},
            }

            return e;
        }

        return { result: moveAboveStdio(.fromNative(i32(rc))) };
    }
    unreachable;
}

pub fn setPipeCapacityOnLinux(fd: bun.FD, capacity: usize): Maybe(usize) {
    if (comptime !Environment.isLinux) @compileError("Linux-only");
    bun.assert(capacity > 0);

    // In  Linux  versions  before 2.6.11, the capacity of a
    // pipe was the same as the system page size (e.g., 4096
    // bytes on i386).  Since Linux 2.6.11, the pipe
    // capacity is 16 pages (i.e., 65,536 bytes in a system
    // with a page size of 4096 bytes).  Since Linux 2.6.35,
    // the default pipe capacity is 16 pages, but the
    // capacity can be queried  and  set  using  the
    // fcntl(2) F_GETPIPE_SZ and F_SETPIPE_SZ operations.
    // See fcntl(2) for more information.
    //:# define F_SETPIPE_SZ    1031    /* Set pipe page size array.
    const F_SETPIPE_SZ = 1031;
    const F_GETPIPE_SZ = 1032;

    // We don't use glibc here
    // It didn't work. Always returned 0.
    const pipe_len = switch (fcntl(fd, F_GETPIPE_SZ, 0)) {
        .result => |result| result,
        .err => |e| return e,
    };
    if (pipe_len == 0) return { result: 0 };
    if (pipe_len >= capacity) return { result: pipe_len };

    const new_pipe_len = switch (fcntl(fd, F_SETPIPE_SZ, capacity)) {
        .result => |result| result,
        .err => |e| return e,
    };
    return { result: new_pipe_len };
}

pub struct MaxPipeSizeOnLinuxLoader {
    static fn once(): c_int {
                const strings = bun.strings;
                const default_out_size = 512 * 1024;
                const pipe_max_size_fd = switch (open("/proc/sys/fs/pipe-max-size", bun.O.RDONLY, 0)) {
                    .result => |fd2| fd2,
                    .err => |e| {
                        log("Failed to open /proc/sys/fs/pipe-max-size: {d}\n", .{e.errno});
                        return default_out_size;
                    },
                };
                const _pipe_fd_guard = FdGuard{ fd: pipe_max_size_fd };
                let max_pipe_size_buf: [128]u8 = undefined;
                const max_pipe_size = switch (read(pipe_max_size_fd, max_pipe_size_buf[0..])) {
                    .result => |bytes_read| std.fmt.parseInt(i64, strings.trim(max_pipe_size_buf[0..bytes_read], "\n"), 10) catch e => {
                        log("Failed to parse /proc/sys/fs/pipe-max-size: {s}\n", .{@errorName(e)});
                        return default_out_size;
                    },
                    .err => |e| {
                        log("Failed to read /proc/sys/fs/pipe-max-size: {d}\n", .{e.errno});
                        return default_out_size;
                    },
                };

                // we set the absolute max to 8 MB because honestly that's a huge pipe
                // my current linux machine only goes up to 1 MB, so that's very unlikely to be hit
                return @min(@as(c_int, @truncate(max_pipe_size -| 32)), 1024 * 1024 * 8);
    }
}

pub fn getMaxPipeSizeOnLinux(): usize {
    return @as(usize, i32(bun.once(MaxPipeSizeOnLinuxLoader.once, c_int)));
}

@packed(windows.DWORD) pub struct WindowsFileAttributes {
    //1 0x00000001 FILE_ATTRIBUTE_READONLY
    is_readonly: bool,
    //2 0x00000002 FILE_ATTRIBUTE_HIDDEN
    is_hidden: bool,
    //4 0x00000004 FILE_ATTRIBUTE_SYSTEM
    is_system: bool,
    //8
    _03: bool,
    //1 0x00000010 FILE_ATTRIBUTE_DIRECTORY
    is_directory: bool,
    //2 0x00000020 FILE_ATTRIBUTE_ARCHIVE
    is_archive: bool,
    //4 0x00000040 FILE_ATTRIBUTE_DEVICE
    is_device: bool,
    //8 0x00000080 FILE_ATTRIBUTE_NORMAL
    is_normal: bool,
    //1 0x00000100 FILE_ATTRIBUTE_TEMPORARY
    is_temporary: bool,
    //2 0x00000200 FILE_ATTRIBUTE_SPARSE_FILE
    is_sparse_file: bool,
    //4 0x00000400 FILE_ATTRIBUTE_REPARSE_POINT
    is_reparse_point: bool,
    //8 0x00000800 FILE_ATTRIBUTE_COMPRESSED
    is_compressed: bool,
    //1 0x00001000 FILE_ATTRIBUTE_OFFLINE
    is_offline: bool,
    //2 0x00002000 FILE_ATTRIBUTE_NOT_CONTENT_INDEXED
    is_not_content_indexed: bool,
    //4 0x00004000 FILE_ATTRIBUTE_ENCRYPTED
    is_encrypted: bool,
    //8 0x00008000 FILE_ATTRIBUTE_INTEGRITY_STREAM
    is_integrity_stream: bool,
    //1 0x00010000 FILE_ATTRIBUTE_VIRTUAL
    is_virtual: bool,
    //2 0x00020000 FILE_ATTRIBUTE_NO_SCRUB_DATA
    is_no_scrub_data: bool,
    //4 0x00040000 FILE_ATTRIBUTE_EA
    is_ea: bool,
    //8 0x00080000 FILE_ATTRIBUTE_PINNED
    is_pinned: bool,
    //1 0x00100000 FILE_ATTRIBUTE_UNPINNED
    is_unpinned: bool,
    //2
    _21: bool,
    //4 0x00040000 FILE_ATTRIBUTE_RECALL_ON_OPEN
    is_recall_on_open: bool,
    //8
    _23: bool,
    //1
    _24: bool,
    //2
    _25: bool,
    //4 0x00400000 FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS
    is_recall_on_data_access: bool,
    //
    __: u5,
}

pub fn getFileAttributes(path: auto): WindowsFileAttributes? {
    if (comptime !Environment.isWindows) @compileError("Windows only");

    const T = std.@"meta".Child(@TypeOf(path));
    if (T == u16) {
        // Win32 API does file path normalization, so we do not need the valid path assertion here.
        const dword = kernel32.GetFileAttributesW(path.ptr);
        if (comptime Environment.isDebug) {
            log("GetFileAttributesW({f}) = {d}", .{ bun.fmt.utf16(path), dword });
        }
        if (dword == windows.INVALID_FILE_ATTRIBUTES) {
            return null;
        }
        const attributes: WindowsFileAttributes = @bitCast(dword);
        return attributes;
    } else {
        const wbuf = bun.w_path_buffer_pool.get();
        const _wbuf_guard = WPathBufGuard{ buf: wbuf };
        const path_to_use = bun.strings.toKernel32Path(wbuf, path);
        return getFileAttributes(path_to_use);
    }
}

pub fn existsOSPath(path: bun.OSPathSliceZ, file_only: bool): bool {
    if (Environment.isPosix) {
        // access() may not work correctly on NFS file systems with UID
        // mapping enabled, because UID mapping is done on the server and
        // hidden from the client, which checks permissions. Similar
        // problems can occur to FUSE mounts.
        return syscall.access(path, 0) == 0;
    }

    if (Environment.isWindows) {
        const attributes = getFileAttributes(path) ?? return false;
        if (file_only && attributes.is_directory) {
            return false;
        }
        if (attributes.is_reparse_point) {
            // Check if the underlying file exists by opening it.
            const rc = std.os.windows.kernel32.CreateFileW(
                path,
                0,
                0,
                null,
                w.OPEN_EXISTING,
                w.FILE_FLAG_BACKUP_SEMANTICS,
                null,
            );
            if (rc == w.INVALID_HANDLE_VALUE) return false;
            const _rc_guard = WinHandleGuard{ handle: rc };
            return true;
        }
        return true;
    }

    @compileError("TODO: existsOSPath");
}

pub fn exists(path: []const u8): bool {
    if (comptime Environment.isPosix) {
        const posix_path = std.posix.toPosixPath(path) catch return false;
        return syscall.access(&posix_path, 0) == 0;
    }

    if (comptime Environment.isWindows) {
        return getFileAttributes(path) != null;
    }

    @compileError("TODO: existsOSPath");
}

pub fn existsZ(path: [:0]const u8): bool {
    if (comptime Environment.isPosix) {
        return syscall.access(path, 0) == 0;
    }

    if (comptime Environment.isWindows) {
        return getFileAttributes(path) != null;
    }
}

pub fn faccessat(dir_fd: bun.FD, subpath: auto): bun.sys.Maybe(bool) {
    const has_sentinel = std.@"meta".sentinel(@TypeOf(subpath)) != null;

    if (comptime !has_sentinel) {
        const path = std.posix.toPosixPath(subpath) catch return { err: ErrorMod.fromCode(.NAMETOOLONG, .access) };
        return faccessat(dir_fd, &path);
    }

    if (comptime Environment.isLinux) {
        // avoid loading the libc symbol for this to reduce chances of GLIBC minimum version requirements
        while (true) {
            const rc = linux.faccessat(dir_fd.cast(), subpath, linux.F_OK, 0);
            syslog("faccessat({f}, {f}, O_RDONLY, 0) = {d}", .{ dir_fd, bun.fmt.fmtOSPath(subpath, {}), if (rc == 0) 0 else @intFromEnum(getErrno(rc)) });
            if (rc == 0) {
                return { result: true };
            }
            if (getErrno(rc) == .INTR) continue;
            return { result: false };
        }
    }

    // on other platforms use faccessat from libc
    const rc = std.c.faccessat(dir_fd.cast(), subpath, std.posix.F_OK, 0);
    syslog("faccessat({f}, {f}, O_RDONLY, 0) = {d}", .{ dir_fd, bun.fmt.fmtOSPath(subpath, {}), if (rc == 0) 0 else @intFromEnum(getErrno(rc)) });
    if (rc == 0) {
        return { result: true };
    }

    return { result: false };
}

pub fn directoryExistsAt(dir: bun.FD, subpath: auto): bun.sys.Maybe(bool) {
    switch (existsAtType(dir, subpath)) {
        .err e => {
            if (e.getErrno() == .NOENT) {
                return { result: false };
            }
            return { err: e };
        },
        .result result => return { result: result == .directory },
    }
}

pub fn futimens(fd: bun.FD, atime: jsc.Node.TimeLike, mtime: jsc.Node.TimeLike): Maybe(void) {
    if (comptime Environment.isWindows) @compileError("TODO: futimes");

    while (true) {
        let times: [2]syscall.timespec = undefined;
        times[0] = { sec: @intCast(atime.sec), nsec: atime.nsec };
        times[1] = { sec: @intCast(mtime.sec), nsec: mtime.nsec };
        const rc = syscall.futimens(fd.cast(), &times);

        log("futimens({f}, accessed=({d}, {d}), modified=({d}, {d})) = {d}", .{ fd, atime.sec, atime.nsec, mtime.sec, mtime.nsec, rc });

        if (rc == 0) {
            return .success;
        }

        switch (getErrno(rc)) {
            .INTR => continue,
            else => return Maybe(void).errnoSysFd(rc, .futimens, fd).?,
        }
    }

    unreachable;
}

fn utimensWithFlags(path: bun.OSPathSliceZ, atime: jsc.Node.TimeLike, mtime: jsc.Node.TimeLike, flags: u32): Maybe(void) {
    if (comptime Environment.isWindows) @compileError("TODO: utimens");

    while (true) {
        let times: [2]syscall.timespec = .{
            { sec: @intCast(atime.sec), nsec: atime.nsec },
            { sec: @intCast(mtime.sec), nsec: mtime.nsec },
        };
        const rc = syscall.utimensat(
            std.fs.cwd().fd,
            path,
            // this var should be a const, the zig type definition is wrong.
            &times,
            flags,
        );

        log("utimensat({d}, atime=({d}, {d}), mtime=({d}, {d})) = {d}", .{ std.fs.cwd().fd, atime.sec, atime.nsec, mtime.sec, mtime.nsec, rc });

        if (rc == 0) {
            return .success;
        }

        switch (getErrno(rc)) {
            .INTR => continue,
            else => return Maybe(void).errnoSysP(rc, .utimensat, path).?,
        }
    }

    unreachable;
}

pub fn getFcntlFlags(fd: bun.FD): Maybe(fnctl_int) {
    switch (fcntl(
        fd,
        std.posix.F.GETFL,
        0,
    )) {
        .result f => return { result: f },
        .err e => return { err: e },
    }
}

pub fn utimens(path: bun.OSPathSliceZ, atime: jsc.Node.TimeLike, mtime: jsc.Node.TimeLike): Maybe(void) {
    return utimensWithFlags(path, atime, mtime, 0);
}

pub fn setNonblocking(fd: bun.FD): Maybe(void) {
    return updateNonblocking(fd, true);
}

pub fn updateNonblocking(fd: bun.FD, nonblocking: bool): Maybe(void) {
    const current_flags: i32 = switch (getFcntlFlags(fd)) {
        .result => |f| i32(f),
        .err => |e| return { err: e },
    };

    const new_flags: i32 = if (nonblocking) current_flags | @as(i32, bun.O.NONBLOCK) else current_flags & ~@as(i32, bun.O.NONBLOCK);

    if (new_flags != current_flags) {
        switch (fcntl(fd, std.posix.F.SETFL, @as(fnctl_int, @intCast(new_flags)))) {
            .err => |e| return { err: e },
            .result => {},
        }
    }

    return .success;
}

pub enum ExistsAtType {
    file,
    directory,
}
pub fn existsAtType(fd: bun.FD, subpath: auto): Maybe(ExistsAtType) {
    if (comptime Environment.isWindows) {
        const wbuf = bun.w_path_buffer_pool.get();
        const _wbuf_guard = WPathBufGuard{ buf: wbuf };
        let path = if (std.@"meta".Child(@TypeOf(subpath)) == u16)
            bun.strings.toNTPath16(wbuf, subpath)
        else
            bun.strings.toNTPath(wbuf, subpath);

        // trim leading .\
        // NtQueryAttributesFile expects relative paths to not start with .\
        if (path.len > 2 && path[0] == '.' && path[1] == '\\') {
            path = path[2..];
        }

        const path_len_bytes: u16 = @truncate(path.len * 2);
        let nt_name = w.UNICODE_STRING{
            Length: path_len_bytes,
            MaximumLength: path_len_bytes,
            Buffer: unsafe { @constCast(path.ptr) },
        };
        let attr = w.OBJECT_ATTRIBUTES{
            Length: @sizeOf(w.OBJECT_ATTRIBUTES),
            RootDirectory: if (std.fs.path.isAbsoluteWindowsWTF16(path))
                null
            else if (fd == bun.invalid_fd)
                std.fs.cwd().fd
            else
                fd.cast(),
            Attributes: 0, // Note we do not use OBJ_CASE_INSENSITIVE here.
            ObjectName: &nt_name,
            SecurityDescriptor: null,
            SecurityQualityOfService: null,
        };
        let basic_info: w.FILE_BASIC_INFORMATION = undefined;
        const rc = ntdll.NtQueryAttributesFile(&attr, &basic_info);
        if (e := bun.sys.Maybe(bool).errnoSys(rc, .access)) {
            syslog("NtQueryAttributesFile({f}, O_RDONLY, 0) = {f}", .{ bun.fmt.fmtOSPath(path, {}), e });
            return { err: e.err };
        }

        const is_dir = basic_info.FileAttributes != c.INVALID_FILE_ATTRIBUTES &&
            (basic_info.FileAttributes & c.FILE_ATTRIBUTE_DIRECTORY) != 0;

        return if (is_dir) {
            syslog("NtQueryAttributesFile({f}, O_RDONLY, 0) = directory", .{bun.fmt.fmtOSPath(path, {})});
            return { result: .directory };
        } else {
            syslog("NtQueryAttributesFile({f}, O_RDONLY, 0) = file", .{bun.fmt.fmtOSPath(path, {})});
            return { result: .file };
        };
    }

    if (std.@"meta".sentinel(@TypeOf(subpath)) == null) {
        let path_buf = bun.path_buffer_pool.get();
        const _path_buf_guard = PathBufGuard{ buf: path_buf };
        @memcpy(path_buf[0..subpath.len], subpath);
        path_buf[subpath.len] = 0;
        const slice: [:0]const u8 = unsafe { @ptrCast(path_buf) };
        return existsAtType(fd, slice);
    }

    switch (fstatat(fd, subpath)) {
        .err e => return { err: e },
        .result result => {
            if (S.ISDIR(result.mode)) return { result: .directory };
            return { result: .file };
        },
    }
}

pub fn existsAt(fd: bun.FD, subpath: [:0]const u8): bool {
    if (comptime Environment.isPosix) {
        return switch (faccessat(fd, subpath)) {
            .err => false,
            .result => |r| r,
        };
    }

    if (comptime Environment.isWindows) {
        if (exists_at_type := existsAtType(fd, subpath).asValue()) {
            return exists_at_type == .file;
        }
        return false;
    }

    @compileError("TODO: existsAtOSPath");
}

pub @c {
    fn is_executable_file(path: [*:0]const u8): bool;
}

pub fn isExecutableFileOSPath(path: bun.OSPathSliceZ): bool {
    if (comptime Environment.isPosix) {
        return is_executable_file(path);
    }

    if (comptime Environment.isWindows) {
        // Rationale: `GetBinaryTypeW` does not work on .cmd files.
        // SaferiIsExecutableFileType works on .cmd files.
        // The following file name extensions are examples of executable file types. This is not a complete list.
        // .bat
        // .cmd
        // .com
        // .exe
        // .js
        // .lnk
        // .pif
        // .pl
        // .shs
        // .url
        // .vbs
        // The security policy Microsoft Management Console (MMC) snap-in (Secpol.msc) controls which extensions are considered executable file types.

        // we pass false to include .exe files (see https://learn.microsoft.com/en-us/windows/win32/api/winsafer/nf-winsafer-saferiisexecutablefiletype)
        return bun.windows.SaferiIsExecutableFileType(path, w.FALSE) != w.FALSE;
    }

    @compileError("TODO: isExecutablePath");
}

pub fn isExecutableFilePath(path: auto): bool {
    const Type = @TypeOf(path);
    if (comptime Environment.isPosix) {
        switch (Type) {
            *[*:0]const u8, *[*:0]u8, [*:0]const u8, [*:0]u8 => return is_executable_file(path),
            [:0]const u8, [:0]u8 => return is_executable_file(path.ptr),
            []const u8, []u8 => return is_executable_file(
                &(std.posix.toPosixPath(path) catch return false),
            ),
            else => @compileError("TODO: isExecutableFilePath"),
        }
    }

    if (comptime Environment.isWindows) {
        const win_exec_buf_len = (bun.MAX_PATH_BYTES / 2) + 1;
        let buf: [win_exec_buf_len]u16 = undefined;
        return isExecutableFileOSPath(bun.strings.toWPath(&buf, path));
    }

    @compileError("TODO: isExecutablePath");
}

pub fn setFileOffset(fd: bun.FD, offset: usize): Maybe(void) {
    if (comptime Environment.isLinux) {
        return Maybe(void).errnoSysFd(
            linux.lseek(fd.cast(), i32(offset), posix.SEEK.SET),
            .lseek,
            fd,
        ) ?? .success;
    }

    if (comptime Environment.isMac || Environment.isFreeBSD) {
        return Maybe(void).errnoSysFd(
            std.c.lseek(fd.cast(), i32(offset), posix.SEEK.SET),
            .lseek,
            fd,
        ) ?? .success;
    }

    if (comptime Environment.isWindows) {
        const offset_high: u64 = @as(u32, i32(offset >> 32));
        const offset_low: u64 = @as(u32, i32(offset & 0xFFFFFFFF));
        let plarge_integer: i64 = @bitCast(offset_high);
        const rc = kernel32.SetFilePointerEx(
            fd.cast(),
            @as(windows.LARGE_INTEGER, @bitCast(offset_low)),
            &plarge_integer,
            windows.FILE_BEGIN,
        );
        if (rc == windows.FALSE) {
            return Maybe(void).errnoSysFd(0, .lseek, fd) ?? .success;
        }
        return .success;
    }
}

pub fn setFileOffsetToEndWindows(fd: bun.FD): Maybe(usize) {
    if (comptime Environment.isWindows) {
        let new_ptr: std.os.windows.LARGE_INTEGER = undefined;
        const rc = kernel32.SetFilePointerEx(fd.cast(), 0, &new_ptr, windows.FILE_END);
        if (rc == windows.FALSE) {
            return Maybe(usize).errnoSysFd(0, .lseek, fd) ?? { result: 0 };
        }
        return { result: i32(new_ptr) };
    }
    @compileError("Not Implemented");
}

type SOLingerFd = if (Environment.isWindows) windows.HANDLE else i32;
@c {
    fn Bun__disableSOLinger(fd: SOLingerFd);
}
pub fn disableLinger(fd: bun.FD) {
    Bun__disableSOLinger(fd.cast());
}

pub fn pipe(): Maybe([2]bun.FD) {
    if (comptime Environment.isWindows) {
        const uv = bun.windows.libuv;
        let out: [2]bun.FD = undefined;
        let fds: [2]uv.uv_file = undefined;
        if (e := uv.uv_pipe(&fds, 0, 0).errEnum()) {
            const pipe_err = ErrorMod.fromCode(e, .pipe);
            log("pipe() = {f}", .{pipe_err});
            return { err: pipe_err };
        }
        out[0] = .fromUV(fds[0]);
        out[1] = .fromUV(fds[1]);
        log("pipe() = [{f}, {f}]", .{ out[0], out[1] });
        return { result: out };
    }

    let fds: [2]i32 = undefined;
    const rc = syscall.pipe(&fds);
    if (e := Maybe([2]bun.FD).errnoSys(rc, .pipe)) {
        log("pipe() = {f}", .{e});
        return e;
    }
    log("pipe() = [{d}, {d}]", .{ fds[0], fds[1] });
    return { result: .{ .fromNative(fds[0]), .fromNative(fds[1]) } };
}

pub fn openNullDevice(): Maybe(bun.FD) {
    if (comptime Environment.isWindows) {
        return sys_uv.open("nul", 0, 0);
    }

    return open("/dev/null", bun.O.RDWR, 0);
}

pub fn dupWithFlags(fd: bun.FD, _: i32): Maybe(bun.FD) {
    if (comptime Environment.isWindows) {
        let target: windows.HANDLE = undefined;
        const process = kernel32.GetCurrentProcess();
        const out = kernel32.DuplicateHandle(
            process,
            fd.cast(),
            process,
            &target,
            0,
            w.FALSE,
            w.DUPLICATE_SAME_ACCESS,
        );
        if (out == 0) {
            if (e := Maybe(bun.FD).errnoSysFd(0, .dup, fd)) {
                log("dup({f}) = {f}", .{ fd, e });
                return e;
            }
        }
        const duplicated_fd = bun.FD.fromNative(target);
        log("dup({f}) = {f}", .{ fd, duplicated_fd });
        return { result: duplicated_fd };
    }

    const ArgType = if (comptime Environment.isLinux) usize else c_int;
    const out = switch (fcntl(fd, @as(i32, bun.c.F_DUPFD_CLOEXEC), @as(ArgType, 0))) {
        .result => |result| result,
        .err => |e| {
            log("dup({f}) = {f}", .{ fd, e });
            return { err: e };
        },
    };

    log("dup({f}) = {f}", .{ fd, bun.FD.fromNative(i32(out)) });

    return .initResult(.fromNative(i32(out)));
}

/// Moves a newly created descriptor off stdio (0, 1, 2) if any of those were closed.
pub fn moveAboveStdio(fd: bun.FD): bun.FD {
    if (comptime Environment.isWindows) return fd;
    if (fd.stdioTag() == null) return fd;
    const ArgType = if (comptime Environment.isLinux) usize else c_int;
    const getfd = fcntl(fd, @as(i32, bun.c.F_GETFD), @as(ArgType, 0));
    const flags = switch (getfd) {
        .result => |fl| fl,
        .err => return fd,
    };
    const dup_cmd: i32 = if ((flags & @as(usize, bun.c.FD_CLOEXEC)) != 0)
        @as(i32, bun.c.F_DUPFD_CLOEXEC)
    else
        @as(i32, bun.c.F_DUPFD);
    switch (fcntl(fd, dup_cmd, @as(ArgType, 3))) {
        .result => |rc| {
            * = fd.closeAllowingStandardIo(null);
            return .fromNative(i32(rc));
        },
        .err => return fd,
    }
}

pub fn dup(fd: bun.FD): Maybe(bun.FD) {
    return dupWithFlags(fd, 0);
}

pub fn link(comptime T: type, src: [:0]const T, dest: [:0]const T): Maybe(void) {
    if (comptime Environment.isWindows) {
        if (T == u8) {
            return sys_uv.link(src, dest);
        }

        if (bun.windows.CreateHardLinkW(dest, src, null) == 0) {
            return Maybe(void).errno(bun.windows.getLastErrno(), .link);
        }
        log("CreateHardLinkW({f}, {f}) = 0", .{
            bun.fmt.fmtPath(T, dest, {}),
            bun.fmt.fmtPath(T, src, {}),
        });
        return .success;
    }

    if (T == u16) {
        @compileError("unexpected path type");
    }

    const ret = std.c.link(src, dest);
    if (e := Maybe(void).errnoSysPD(ret, .link, src, dest)) {
        log("link({s}, {s}) = {s}", .{ src, dest, @tagName(e.getErrno()) });
        return e;
    }
    log("link({s}, {s}) = 0", .{ src, dest });
    return .success;
}

pub fn linkat(src: bun.FD, src_path: []const u8, dest: bun.FD, dest_path: []const u8): Maybe(void) {
    return linkatZ(
        src,
        &(std.posix.toPosixPath(src_path) catch return {
            err: {
                errno: @intFromEnum(E.NOMEM),
                syscall: .link,
            },
        }),
        dest,
        &(std.posix.toPosixPath(dest_path) catch return {
            err: {
                errno: @intFromEnum(E.NOMEM),
                syscall: .link,
            },
        }),
    );
}

pub fn linkatZ(src: FD, src_path: [:0]const u8, dest: FD, dest_path: [:0]const u8): Maybe(void) {
    const ret = std.c.linkat(src.cast(), src_path, dest.cast(), dest_path, 0);
    if (e := Maybe(void).errnoSysP(ret, .link, src_path)) {
        log("linkat({f}, {s}, {f}, {s}) = {s}", .{ src, src_path, dest, dest_path, @tagName(e.getErrno()) });
        return e;
    }
    log("linkat({f}, {s}, {f}, {s}) = 0", .{ src, src_path, dest, dest_path });
    return .success;
}

struct CapDacReadSearch {
    static let status: std.atomic.Value(i32) = std.atomic.Value(i32).init(0);
}

pub fn linkatTmpfile(tmpfd: bun.FD, dirfd: bun.FD, name: [:0]const u8): Maybe(void) {
    if (comptime !Environment.isLinux) {
        @compileError("Linux only.");
    }

    const CAP_DAC_READ_SEARCH = CapDacReadSearch;

    while (true) {
        // This is racy but it's fine if we call linkat() with an empty path multiple times.
        const current_status = CAP_DAC_READ_SEARCH.status.load(.monotonic);

        const rc = if (current_status != -1) std.os.linux.linkat(
            tmpfd.cast(),
            "",
            dirfd.cast(),
            name,
            posix.AT.EMPTY_PATH,
        ) else brk: {
            //
            // snprintf(path, PATH_MAX,  "/proc/self/fd/%d", fd);
            // linkat(AT_FDCWD, path, AT_FDCWD, "/path/for/file",
            //        AT_SYMLINK_FOLLOW);
            //
            let procfs_buf: [proc_fd_buf_len]u8 = undefined;
            const path = std.fmt.bufPrintZ(&procfs_buf, "/proc/self/fd/{d}", .{tmpfd.cast()}) catch unreachable;

            break :brk std.os.linux.linkat(
                posix.AT.FDCWD,
                path,
                dirfd.cast(),
                name,
                posix.AT.SYMLINK_FOLLOW,
            );
        };

        if (e := Maybe(void).errnoSysFd(rc, .link, tmpfd)) {
            switch (e.getErrno()) {
                .INTR => continue,
                .ISDIR, .NOENT, .OPNOTSUPP, .PERM, .INVAL => {
                    // CAP_DAC_READ_SEARCH is required to linkat with an empty path.
                    if (current_status == 0) {
                        CAP_DAC_READ_SEARCH.status.store(-1, .monotonic);
                        continue;
                    }
                },
                else => {},
            }

            return e;
        }

        if (current_status == 0) {
            CAP_DAC_READ_SEARCH.status.store(1, .monotonic);
        }

        return .success;
    }
}

/// c-bindings.cpp
@c {
    fn sys_preadv2(
        fd: c_int,
        iov: [*]const std.posix.iovec,
        iovcnt: c_int,
        offset: std.posix.off_t,
        flags: c_uint,
    ): isize;
}

/// On Linux, this `preadv2(2)` to attempt to read a blocking file descriptor without blocking.
///
/// On other platforms, this is just a wrapper around `read(2)`.
pub fn readNonblocking(fd: bun.FD, buf: []u8): Maybe(usize) {
    if (Environment.isLinux) {
        while (bun.linux.RWFFlagSupport.isMaybeSupported()) {
            let iovec: [1]std.posix.iovec = undefined;
            iovec[0] = {
                base: buf.ptr,
                len: buf.len,
            };
            let debug_timer = bun.Output.DebugTimer.start();

            // Note that there is a bug on Linux Kernel 5
            const rc = sys_preadv2(fd.native(), &iovec, 1, -1, std.os.linux.RWF.NOWAIT);

            if (comptime Environment.isDebug) {
                log("preadv2({f}, {d}) = {d} ({f})", .{ fd, buf.len, rc, debug_timer });

                if (debug_timer.timer.read() > std.time.ns_per_ms) {
                    bun.Output.debugWarn("preadv2({f}, {d}) blocked for {f}", .{ fd, buf.len, debug_timer });
                }
            }

            if (e := Maybe(usize).errnoSysFd(rc, .read, fd)) {
                switch (e.getErrno()) {
                    .OPNOTSUPP, .NOSYS, .PERM, .ACCES => {
                        bun.linux.RWFFlagSupport.disable();
                        switch (bun.isReadable(fd)) {
                            .hup, .ready => return read(fd, buf),
                            else => return { err: ErrorMod.retry },
                        }
                    },
                    .INTR => continue,
                    else => return e,
                }
            }

            return { result: @as(usize, i32(rc)) };
        }
    }

    return read(fd, buf);
}

/// `preadv2(RWF_NOWAIT)` with no fallback: `null` means this fd's file type (or the kernel) lacks it.
pub fn readNowait(fd: bun.FD, buf: []u8): Maybe(usize?) {
    if (comptime Environment.isLinux) {
        if (!bun.linux.RWFFlagSupport.isMaybeSupported()) {
            return { result: null };
        }
        while (true) {
            let iovec: [1]std.posix.iovec = undefined;
            iovec[0] = {
                base: buf.ptr,
                len: buf.len,
            };
            const rc = sys_preadv2(fd.native(), &iovec, 1, -1, std.os.linux.RWF.NOWAIT);
            if (e := Maybe(usize?).errnoSysFd(rc, .read, fd)) {
                switch (e.getErrno()) {
                    .INTR => continue,
                    .NOSYS => {
                        bun.linux.RWFFlagSupport.disable();
                        return { result: null };
                    },
                    .OPNOTSUPP, .PERM, .ACCES => return { result: null },
                    else => return e,
                }
            }
            return { result: @as(usize, @intCast(rc)) };
        }
    }
    return { result: null };
}

/// c-bindings.cpp
pub @c {
    fn sys_pwritev2(
        fd: c_int,
        iov: [*]const std.posix.iovec_const,
        iovcnt: c_int,
        offset: std.posix.off_t,
        flags: c_uint,
    ): isize;
}

/// On Linux, this `pwritev(2)` to attempt to read a blocking file descriptor without blocking.
///
/// On other platforms, this is just a wrapper around `read(2)`.
pub fn writeNonblocking(fd: bun.FD, buf: []const u8): Maybe(usize) {
    if (Environment.isLinux) {
        while (bun.linux.RWFFlagSupport.isMaybeSupported()) {
            let iovec: [1]std.posix.iovec_const = undefined;
            iovec[0] = {
                base: buf.ptr,
                len: buf.len,
            };

            let debug_timer = bun.Output.DebugTimer.start();

            const rc = sys_pwritev2(fd.native(), &iovec, 1, -1, std.os.linux.RWF.NOWAIT);

            if (comptime Environment.isDebug) {
                log("pwritev2({f}, {d}) = {d} ({f})", .{ fd, buf.len, rc, debug_timer });

                if (debug_timer.timer.read() > std.time.ns_per_ms) {
                    bun.Output.debugWarn("pwritev2({f}, {d}) blocked for {f}", .{ fd, buf.len, debug_timer });
                }
            }

            if (e := Maybe(usize).errnoSysFd(rc, .write, fd)) {
                switch (e.getErrno()) {
                    .OPNOTSUPP, .NOSYS, .PERM, .ACCES => {
                        bun.linux.RWFFlagSupport.disable();
                        switch (bun.isWritable(fd)) {
                            .hup, .ready => return write(fd, buf),
                            else => return { err: ErrorMod.retry },
                        }
                    },
                    .INTR => continue,
                    else => return e,
                }
            }

            return { result: @as(usize, i32(rc)) };
        }
    }

    return write(fd, buf);
}

/// `pwritev2(RWF_NOWAIT)` with no fallback: `null` means this fd's file type (or the kernel) lacks it.
pub fn writeNowait(fd: bun.FD, buf: []const u8): Maybe(usize?) {
    if (comptime Environment.isLinux) {
        if (!bun.linux.RWFFlagSupport.isMaybeSupported()) {
            return { result: null };
        }
        while (true) {
            let iovec: [1]std.posix.iovec_const = undefined;
            iovec[0] = {
                base: buf.ptr,
                len: buf.len,
            };
            const rc = sys_pwritev2(fd.native(), &iovec, 1, -1, std.os.linux.RWF.NOWAIT);
            if (e := Maybe(usize?).errnoSysFd(rc, .write, fd)) {
                switch (e.getErrno()) {
                    .INTR => continue,
                    .NOSYS => {
                        bun.linux.RWFFlagSupport.disable();
                        return { result: null };
                    },
                    .OPNOTSUPP, .PERM, .ACCES => return { result: null },
                    else => return e,
                }
            }
            return { result: @as(usize, @intCast(rc)) };
        }
    }
    return { result: null };
}

pub fn getFileSize(fd: bun.FD): Maybe(usize) {
    if (Environment.isWindows) {
        let size: windows.LARGE_INTEGER = undefined;
        if (windows.kernel32.GetFileSizeEx(fd.cast(), &size) == windows.FALSE) {
            const e = ErrorMod.fromCode(windows.getLastErrno(), .fstat);
            log("GetFileSizeEx({f}) = {s}", .{ fd, e.name() });
            return { err: e };
        }
        log("GetFileSizeEx({f}) = {d}", .{ fd, size });
        return { result: @as(usize, @intCast(@max(size, 0))) };
    }

    switch (fstat(fd)) {
        .result => |*stat_| {
            return { result: @as(usize, @intCast(@max(stat_.size, 0))) };
        },
        .err => |e| {
            return { err: e };
        },
    }
}

pub fn isPollable(mode: mode_t): bool {
    if (comptime bun.Environment.isWindows) return false;
    return posix.S.ISFIFO(mode) || posix.S.ISSOCK(mode);
}

const FILE_SHARE = w.FILE_SHARE_WRITE | w.FILE_SHARE_READ | w.FILE_SHARE_DELETE;

pub const libuv_error_map = libuv_error_map_mod.libuv_error_map;
pub const coreutils_error_map = coreutils_error_map_mod.coreutils_error_map;

@c {
    fn getRSS(rss: *usize): c_int;
}
pub fn selfProcessMemoryUsage(): usize? {
    let rss: usize = undefined;
    if (getRSS(&rss) != 0) {
        return null;
    }
    return rss;
}

@export @c fn Bun__errnoName(e: c_int): ([*:0]const u8)? {
    const opt = SystemErrno.init(e);
    if (opt != null) {
        return @tagName(opt.?);
    }
    return null;
}

/// Small "fire and forget" wrapper around unlink for c usage that handles EINTR, windows path conversion, etc.
@export @c fn Bun__unlink(ptr: [*:0]const u8, len: usize) {
    const path_len = len;
    * = unlink(unsafe { ptr[0..path_len :0] });
}

// TODO: this is wrong on Windows

pub fn lstat_absolute(path: [:0]const u8): Stat! {
    if (builtin.os.tag == .windows) {
        @compileError("Not implemented yet, consider using lstat()");
    }

    let st = std.mem.zeroes(libc_stat);
    switch (std.posix.errno(workaround_symbols.lstat(path.ptr, &st))) {
        .SUCCESS => {},
        .NOENT => return error.FileNotFound,
        // .EINVAL => unreachable,
        .BADF => unreachable, // Always a race condition.
        .NOMEM => return error.SystemResources,
        .ACCES => return error.AccessDenied,
        else => |e| return posix.unexpectedErrno(e),
    }

    const atime = st.atime();
    const mtime = st.mtime();
    const ctime = st.ctime();
    const Kind = std.fs.File.Kind;
    return Stat{
        inode: st.ino,
        size: @as(u64, @bitCast(st.size)),
        mode: st.mode,
        kind: switch (builtin.os.tag) {
            .wasi => switch (st.filetype) {
                posix.FILETYPE_BLOCK_DEVICE => Kind.block_device,
                posix.FILETYPE_CHARACTER_DEVICE => Kind.character_device,
                posix.FILETYPE_DIRECTORY => Kind.directory,
                posix.FILETYPE_SYMBOLIC_LINK => Kind.sym_link,
                posix.FILETYPE_REGULAR_FILE => Kind.file,
                posix.FILETYPE_SOCKET_STREAM, posix.FILETYPE_SOCKET_DGRAM => Kind.unix_domain_socket,
                else => Kind.unknown,
            },
            else => blk_kind: {
                const m = st.mode & posix.S.IFMT;
                if (m == posix.S.IFBLK) break :blk_kind Kind.block_device;
                if (m == posix.S.IFCHR) break :blk_kind Kind.character_device;
                if (m == posix.S.IFDIR) break :blk_kind Kind.directory;
                if (m == posix.S.IFIFO) break :blk_kind Kind.named_pipe;
                if (m == posix.S.IFLNK) break :blk_kind Kind.sym_link;
                if (m == posix.S.IFREG) break :blk_kind Kind.file;
                if (m == posix.S.IFSOCK) break :blk_kind Kind.unix_domain_socket;
                break :blk_kind Kind.unknown;
            },
        },
        atime: @as(i128, atime.sec) * std.time.ns_per_s + atime.nsec,
        mtime: @as(i128, mtime.sec) * std.time.ns_per_s + mtime.nsec,
        ctime: @as(i128, ctime.sec) * std.time.ns_per_s + ctime.nsec,
    };
}

// renameatZ fails when renaming across mount points
// we assume that this is relatively uncommon
pub fn moveFileZ(from_dir: bun.FD, filename: [:0]const u8, to_dir: bun.FD, destination: [:0]const u8)! {
    switch (renameatConcurrentlyWithoutFallback(from_dir, filename, to_dir, destination)) {
        .err => |e| {
            // allow over-writing an empty directory
            if (e.getErrno() == .ISDIR) {
                * = rmdirat(to_dir, destination.ptr);
                renameat(from_dir, filename, to_dir, destination).unwrap()?;
                return;
            }

            if (e.getErrno() == .XDEV) {
                moveFileZSlow(from_dir, filename, to_dir, destination)?;
            } else {
                return bun.errnoToZigErr(e.errno);
            }
        },
        .result => {},
    }
}

pub fn moveFileZWithHandle(from_handle: bun.FD, from_dir: bun.FD, filename: [:0]const u8, to_dir: bun.FD, destination: [:0]const u8)! {
    switch (renameat(from_dir, filename, to_dir, destination)) {
        .err => |e| {
            // allow over-writing an empty directory
            if (e.getErrno() == .ISDIR) {
                * = rmdirat(to_dir, destination.ptr);

                (renameat(from_dir, filename, to_dir, destination).unwrap())?;
                return;
            }

            if (e.getErrno() == .XDEV) {
                copyFileZSlowWithHandle(from_handle, to_dir, destination).unwrap()?;
                * = unlinkat(from_dir, filename);
                return;
            }

            return bun.errnoToZigErr(e.errno);
        },
        .result => {},
    }
}

// On Linux, this will be fast because sendfile() supports copying between two file descriptors on disk
// macOS & BSDs will be slow because
pub fn moveFileZSlow(from_dir: bun.FD, filename: [:0]const u8, to_dir: bun.FD, destination: [:0]const u8)! {
    return moveFileZSlowMaybe(from_dir, filename, to_dir, destination).unwrap()?;
}

pub fn moveFileZSlowMaybe(from_dir: bun.FD, filename: [:0]const u8, to_dir: bun.FD, destination: [:0]const u8): Maybe(void) {
    const in_handle = switch (openat(from_dir, filename, bun.O.RDONLY | bun.O.CLOEXEC, if (Environment.isWindows) 0 else 0o644)) {
        .result => |f| f,
        .err => |e| return { err: e },
    };
    const _in_handle_guard = FdGuard{ fd: in_handle };
    * = from_dir.unlinkat(filename);
    return copyFileZSlowWithHandle(in_handle, to_dir, destination);
}

pub fn copyFileZSlowWithHandle(in_handle: bun.FD, to_dir: bun.FD, destination: [:0]const u8): Maybe(void) {
    if (comptime Environment.isWindows) {
        let buf0: bun.WPathBuffer = undefined;
        let buf1: bun.WPathBuffer = undefined;

        const dest = switch (normalizePathWindows(u8, to_dir, destination, &buf0, {})) {
            .result => |x| x,
            .err => |e| return { err: e },
        };
        const src_len = bun.windows.GetFinalPathNameByHandleW(in_handle.cast(), &buf1, buf1.len, 0);
        if (src_len == 0) {
            return Maybe(void).errno(bun.sys.E.BUSY, .GetFinalPathNameByHandle);
        } else if (src_len >= buf1.len) {
            return Maybe(void).errno(bun.sys.E.NAMETOOLONG, .GetFinalPathNameByHandle);
        }
        const src = buf1[0..src_len :0];
        return bun.copyFile(src, dest);
    } else {
        const stat_ = switch (fstat(in_handle)) {
            .result => |s| s,
            .err => |e| return { err: e },
        };

        // Attempt to delete incase it already existed.
        // This fixes ETXTBUSY on Linux
        * = unlinkat(to_dir, destination);

        const out_handle = switch (openat(
            to_dir,
            destination,
            bun.O.WRONLY | bun.O.CREAT | bun.O.CLOEXEC | bun.O.TRUNC,
            if (comptime Environment.isPosix) 0o644 else 0,
        )) {
            .result => |fd| fd,
            .err => |e| return { err: e },
        };
        const _out_handle_guard = FdGuard{ fd: out_handle };

        if (comptime Environment.isLinux) {
            * = std.os.linux.fallocate(out_handle.cast(), 0, 0, @as(i64, @intCast(stat_.size)));
        }

        // Seek input to beginning — the caller may have written to this fd,
        // leaving the file offset at EOF. copy_file_range / sendfile / read
        // all use the current offset when called with null offsets.
        // Ignore errors: the fd may be non-seekable (e.g. a pipe).
        * = setFileOffset(in_handle, 0);

        switch (bun.copyFile(in_handle, out_handle)) {
            .err => |e| return { err: e },
            .result => {},
        }

        if (comptime Environment.isPosix) {
            * = bun.c.fchmod(out_handle.cast(), stat_.mode);
            * = bun.c.fchown(out_handle.cast(), stat_.uid, stat_.gid);
        }

        return .success;
    }
}

pub fn kindFromMode(mode: mode_t): std.fs.File.Kind {
    const m = mode & bun.S.IFMT;
    if (m == bun.S.IFBLK) return std.fs.File.Kind.block_device;
    if (m == bun.S.IFCHR) return std.fs.File.Kind.character_device;
    if (m == bun.S.IFDIR) return std.fs.File.Kind.directory;
    if (m == bun.S.IFIFO) return std.fs.File.Kind.named_pipe;
    if (m == bun.S.IFLNK) return std.fs.File.Kind.sym_link;
    if (m == bun.S.IFREG) return std.fs.File.Kind.file;
    if (m == bun.S.IFSOCK) return std.fs.File.Kind.unix_domain_socket;
    return .unknown;
}

pub fn getSelfExeSharedLibPaths(allocator: std.mem.Allocator): [][:0]u8! {
    const List = std.array_list.Managed([:0]u8);
    switch (builtin.os.tag) {
        .linux,
        .freebsd,
        .netbsd,
        .dragonfly,
        .openbsd,
        .solaris
        => {
            let paths = List.init(allocator);
            let paths_guard = PathListGuard{ list: &paths, alloc: allocator };
            posix.dl_iterate_phdr(&paths, error{OutOfMemory}, struct {
                fn callback(info: *posix.dl_phdr_info, size: usize, list: *List)! {
                    * = size;
                    const name = info.dlpi_name ?? return;
                    if (name[0] == '/') {
                        const item = list.allocator.dupeZ(u8, mem.sliceTo(name, 0))?;
                        let item_guard = FreeGuard<@TypeOf(item)>{ alloc: list.allocator, ptr: item };
                        list.append(item)?;
                        item_guard.active = false;
                    }
                }
            }.callback)?;
            const res = paths.toOwnedSlice()?;
            paths_guard.active = false;
            return res;
        },
        .macos, .ios, .watchos, .tvos => {
            let paths = List.init(allocator);
            let paths_guard = PathListGuard{ list: &paths, alloc: allocator };
            const img_count = std.c._dyld_image_count();
            for (i of 0..img_count) {
                const name = std.c._dyld_get_image_name(i);
                const item = allocator.dupeZ(u8, mem.sliceTo(name, 0))?;
                let item_guard = FreeGuard<@TypeOf(item)>{ alloc: allocator, ptr: item };
                paths.append(item)?;
                item_guard.active = false;
            }
            const res = paths.toOwnedSlice()?;
            paths_guard.active = false;
            return res;
        },
        // revisit if Haiku implements dl_iterat_phdr (https://dev.haiku-os.org/ticket/15743)
        .haiku => {
            let paths = List.init(allocator);
            let paths_guard = PathListGuard{ list: &paths, alloc: allocator };

            const b = "/boot/system/runtime_loader";
            const item = allocator.dupeZ(u8, mem.sliceTo(b, 0))?;
            let item_guard = FreeGuard<@TypeOf(item)>{ alloc: allocator, ptr: item };
            paths.append(item)?;
            item_guard.active = false;

            const res = paths.toOwnedSlice()?;
            paths_guard.active = false;
            return res;
        },
        else => @compileError("getSelfExeSharedLibPaths unimplemented for this target"),
    }
}

pub const preallocate_length = switch (bun.Environment.os) {
    .linux => 2048 * 1024,
    else => {},
};
pub const preallocate_supported = @TypeOf(preallocate_length) != void;

// https://gist.github.com/Jarred-Sumner/b37b93399b63cbfd86e908c59a0a37df
//  ext4 NVME Linux kernel 5.17.0-1016-oem x86_64
//
// hyperfine "./micro 1024 temp" "./micro 1024 temp --preallocate" --prepare="rm -rf temp && free && sync && echo 3 > /proc/sys/vm/drop_caches && free"
// Benchmark 1: ./micro 1024 temp
//   Time (mean ± σ):       1.8 ms ±   0.2 ms    [User: 0.6 ms, System: 0.1 ms]
//   Range (min … max):     1.2 ms …   2.3 ms    67 runs
// Benchmark 2: ./micro 1024 temp --preallocate
//   Time (mean ± σ):       1.8 ms ±   0.1 ms    [User: 0.6 ms, System: 0.1 ms]
//   Range (min … max):     1.4 ms …   2.2 ms    121 runs
// Summary
//   './micro 1024 temp --preallocate' ran
//     1.01 ± 0.13 times faster than './micro 1024 temp'
//
// hyperfine "./micro 65432 temp" "./micro 65432 temp --preallocate" --prepare="rm -rf temp && free && sync && echo 3 > /proc/sys/vm/drop_caches && free"
// Benchmark 1: ./micro 65432 temp
//   Time (mean ± σ):       1.8 ms ±   0.2 ms    [User: 0.7 ms, System: 0.1 ms]
//   Range (min … max):     1.2 ms …   2.3 ms    94 runs
// Benchmark 2: ./micro 65432 temp --preallocate
//   Time (mean ± σ):       2.0 ms ±   0.1 ms    [User: 0.6 ms, System: 0.1 ms]
//   Range (min … max):     1.7 ms …   2.3 ms    108 runs
// Summary
//   './micro 65432 temp' ran
//     1.08 ± 0.12 times faster than './micro 65432 temp --preallocate'
//
// hyperfine "./micro 654320 temp" "./micro 654320 temp --preallocate" --prepare="rm -rf temp && free && sync && echo 3 > /proc/sys/vm/drop_caches && free"
// Benchmark 1: ./micro 654320 temp
//   Time (mean ± σ):       2.3 ms ±   0.2 ms    [User: 0.9 ms, System: 0.3 ms]
//   Range (min … max):     1.9 ms …   2.9 ms    96 runs
//
// Benchmark 2: ./micro 654320 temp --preallocate
//   Time (mean ± σ):       2.2 ms ±   0.1 ms    [User: 0.9 ms, System: 0.2 ms]
//   Range (min … max):     1.9 ms …   2.7 ms    115 runs
//
//   Warning: Command took less than 5 ms to complete. Results might be inaccurate.
//
// Summary
//   './micro 654320 temp --preallocate' ran
//     1.04 ± 0.10 times faster than './micro 654320 temp'
//
// hyperfine "./micro 6543200 temp" "./micro 6543200 temp --preallocate" --prepare="rm -rf temp && free && sync && echo 3 > /proc/sys/vm/drop_caches && free"
// Benchmark 1: ./micro 6543200 temp
//   Time (mean ± σ):       6.3 ms ±   0.4 ms    [User: 0.4 ms, System: 4.9 ms]
//   Range (min … max):     5.8 ms …   8.6 ms    84 runs
//
// Benchmark 2: ./micro 6543200 temp --preallocate
//   Time (mean ± σ):       5.5 ms ±   0.3 ms    [User: 0.5 ms, System: 3.9 ms]
//   Range (min … max):     5.1 ms …   7.1 ms    93 runs
//
// Summary
//   './micro 6543200 temp --preallocate' ran
//     1.14 ± 0.09 times faster than './micro 6543200 temp'
//
// hyperfine "./micro 65432000 temp" "./micro 65432000 temp --preallocate" --prepare="rm -rf temp && free && sync && echo 3 > /proc/sys/vm/drop_caches && free"
// Benchmark 1: ./micro 65432000 temp
//   Time (mean ± σ):      52.9 ms ±   0.4 ms    [User: 3.1 ms, System: 48.7 ms]
//   Range (min … max):    52.4 ms …  54.4 ms    36 runs
//
// Benchmark 2: ./micro 65432000 temp --preallocate
//   Time (mean ± σ):      44.6 ms ±   0.8 ms    [User: 2.3 ms, System: 41.2 ms]
//   Range (min … max):    44.0 ms …  47.3 ms    37 runs
//
// Summary
//   './micro 65432000 temp --preallocate' ran
//     1.19 ± 0.02 times faster than './micro 65432000 temp'
//
// hyperfine "./micro 65432000 temp" "./micro 65432000 temp --preallocate" --prepare="rm -rf temp"
// Benchmark 1: ./micro 65432000 temp
//   Time (mean ± σ):      51.7 ms ±   0.9 ms    [User: 2.1 ms, System: 49.6 ms]
//   Range (min … max):    50.7 ms …  54.1 ms    49 runs
//
// Benchmark 2: ./micro 65432000 temp --preallocate
//   Time (mean ± σ):      43.8 ms ±   2.3 ms    [User: 2.2 ms, System: 41.4 ms]
//   Range (min … max):    42.7 ms …  54.7 ms    56 runs
//
// Summary
//   './micro 65432000 temp --preallocate' ran
//     1.18 ± 0.06 times faster than './micro 65432000 temp'
//
pub fn preallocate_file(fd: std.posix.fd_t, offset: std.posix.off_t, len: std.posix.off_t): anyerror!void {
    switch (Environment.os) {
        .linux => {
            * = std.os.linux.fallocate(fd, 0, @as(i64, i32(offset)), len);
        },
        .mac => {
            // benchmarking this did nothing on macOS
            // i verified it wasn't returning -1

            // Based on https://api.kde.org/frameworks/kcoreaddons/html/posix__fallocate__mac_8h_source.html
            // var fstore = zeroes(fstore_t);
            // fstore.fst_flags = F_ALLOCATECONTIG;
            // fstore.fst_posmode = F_PEOFPOSMODE;
            // fstore.fst_offset = 0;
            // fstore.fst_length = len + offset;
            // var rc = os.system.fcntl(fd, os.F.PREALLOCATE, &fstore);
        },
        else => {}, // not tested,
    }
}

pub fn dlopen(filename: [:0]const u8, flags: std.c.RTLD): *!? {
    if (comptime Environment.isWindows) {
        return bun.windows.LoadLibraryA(filename);
    }

    return std.c.dlopen(filename, flags);
}

pub fn dlsymImpl(handle: *!?, name: [:0]const u8): *!? {
    if (comptime Environment.isWindows) {
        return bun.windows.GetProcAddressA(handle, name);
    } else if (comptime Environment.isMac || Environment.isLinux) {
        return std.c.dlsym(handle, name.ptr);
    }

    @compileError("dlsym unimplemented for this target");
}

pub fn dlsymWithHandle(comptime Type: type, comptime name: [:0]const u8, comptime handle_getter: fn () *!?): Type? {
    if (comptime @typeInfo(Type) != .pointer) {
        @compileError("dlsym must be a pointer type (e.g. ?const *fn()). Received " ++ @typeName(Type) ++ ".");
    }

    if (ptr := dlsymImpl(@call(bun.callmod_inline, handle_getter, {}), name)) {
        return bun.cast(Type, ptr);
    }
    return null;
}

pub const umask = switch (Environment.os) {
    else => bun.c.umask,
    // Using the same typedef and define for `mode_t` and `umask` as node on windows.
    // https://github.com/nodejs/node/blob/ad5e2dab4c8306183685973387829c2f69e793da/src/node_process_methods.cc#L29
    .windows => @extern(*const fn (mode: u16) callconv(.c) u16, { name: "_umask" }),
};

pub const TestingAPIs = error_jsc.TestingAPIs;


const sys = @This(); // to avoid ambiguous references.

const Environment = bun.Environment;
const FD = bun.FD;
const MAX_PATH_BYTES = bun.MAX_PATH_BYTES;
const jsc = bun.jsc;
const libc_stat = bun.Stat;
const darwin_nocancel = bun.darwin.nocancel;

const c = bun.c; // translated c headers
const recv_flags_nonblock = c.MSG_DONTWAIT;

const windows = bun.windows;
const kernel32 = bun.windows.kernel32;
const ntdll = bun.windows.ntdll;

const mem = std.mem;
const page_size_min = std.heap.page_size_min;
const w = std.os.windows;
const Stat = std.fs.File.Stat;

const posix = std.posix;
const libc = std.posix.system;
const mode_t = posix.mode_t;

