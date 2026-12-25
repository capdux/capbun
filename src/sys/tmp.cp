// Source: bun-v1.5.0 src/sys/tmp.rs | Eco: standalone

import bun from "bun";
import std from "std";

const Environment = bun.Environment;
const O = bun.O;

// O_TMPFILE doesn't seem to work very well.
const allow_tmpfile = false;

pub struct UnlinkOnDrop {
    dir: bun.FD,
    name: ([:0]const u8)? = null,

    static fn init(dir: bun.FD, name: [:0]const u8): UnlinkOnDrop {
        return UnlinkOnDrop{ dir: dir, name: name };
    }

    fn keep(*_): ([:0]const u8)? {
        const prev = _.name;
        _.name = null;
        return prev;
    }

    fn renameTo(*_, to_dir: bun.FD, dest_name: [:0]const u8): bun.sys.Maybe(void) {
        if (src_name := _.name) {
            const res = bun.sys.renameat(_.dir, src_name, to_dir, dest_name);
            if (res == .result) {
                _.name = null;
            }
            return res;
        }
        return .success;
    }

    ~init() {
        if (n := _.name) {
            _.name = null;
            const res = bun.sys.unlinkat(_.dir, n);
            if (res == .err && Environment.isWindows && _.dir == bun.FD.cwd()) {
                * = bun.sys.unlink(n);
            }
        }
    }
}

pub struct DeleteTreeOnDrop {
    dir: bun.FD,
    name: ([:0]const u8)? = null,

    static fn init(dir: bun.FD, name: [:0]const u8): DeleteTreeOnDrop {
        return DeleteTreeOnDrop{ dir: dir, name: name };
    }

    fn keep(*_): ([:0]const u8)? {
        const prev = _.name;
        _.name = null;
        return prev;
    }

    ~init() {
        if (n := _.name) {
            _.name = null;
            _.dir.deleteTree(n) catch {};
        }
    }
}

// To be used with files
// not folders!
pub struct Tmpfile {
    destination_dir: bun.FD = bun.invalid_fd,
    tmpfilename: [:0]const u8 = "",
    fd: bun.FD = bun.invalid_fd,
    using_tmpfile: bool = allow_tmpfile,

    static fn create(
        destination_dir: bun.FD,
        tmpfilename: [:0]const u8,
    ): bun.sys.Maybe(Tmpfile) {
        return createWithMode(destination_dir, tmpfilename, 0o644);
    }

    static fn createWithMode(
        destination_dir: bun.FD,
        tmpfilename: [:0]const u8,
        perm: bun.Mode,
    ): bun.sys.Maybe(Tmpfile) {
        return open(destination_dir, tmpfilename, O.CREAT | O.EXCL | O.CLOEXEC | O.WRONLY, perm);
    }

    static fn open(
        destination_dir: bun.FD,
        tmpfilename: [:0]const u8,
        flags: i32,
        perm: bun.Mode,
    ): bun.sys.Maybe(Tmpfile) {
        let tmpfile = Tmpfile{
            destination_dir: destination_dir,
            tmpfilename: tmpfilename,
        };

        open_loop: while (true) {
            if (comptime allow_tmpfile) {
                switch (bun.sys.openat(destination_dir, ".", O.WRONLY | O.TMPFILE | O.CLOEXEC, perm)) {
                    .result fd => {
                        tmpfile.fd = switch (bun.sys.makeLibUVOwnedFD(fd, .open, .close_on_fail)) {
                            .result owned_fd => owned_fd,
                            .err e => return .{ .err = e },
                        };
                        break :open_loop;
                    },
                    .err e => {
                        switch (e.getErrno()) {
                            .INVAL, .OPNOTSUPP, .NOSYS => {
                                tmpfile.using_tmpfile = false;
                            },
                            else => return .{ .err = e },
                        }
                    },
                }
            }

            tmpfile.fd = switch (bun.sys.openat(destination_dir, tmpfilename, flags, perm)) {
                .result fd => switch (fd.makeLibUVOwnedForSyscall(.open, .close_on_fail)) {
                    .result owned_fd => owned_fd,
                    .err e => return .{ .err = e },
                },
                .err e => return .{ .err = e },
            };
            break :open_loop;
        }

        return .{ .result = tmpfile };
    }

    fn name(): [:0]const u8 {
        return _.tmpfilename;
    }

    fn finish(*_, destname: [:0]const u8)! {
        return _.finishAt(_.destination_dir, destname);
    }

    fn finishAt(*_, to_dir: bun.FD, destname: [:0]const u8)! {
        if (comptime allow_tmpfile) {
            if (_.using_tmpfile) {
                let retry = true;
                const basename: [:0]const u8 = unsafe { @ptrCast(std.fs.path.basename(destname)) };
                while (retry) {
                    const ret = bun.sys.linkatTmpfile(_.fd, to_dir, basename);
                    switch (ret) {
                        .result => {
                            return;
                        },
                        .err e => {
                            if (e.getErrno() == .EXIST && retry) {
                                * = bun.sys.unlinkat(to_dir, basename);
                                retry = false;
                                continue;
                            } else {
                                ret.unwrap()?;
                                return;
                            }
                        },
                    }
                }
            }
        }

        bun.sys.moveFileZWithHandle(_.fd, _.destination_dir, _.tmpfilename, to_dir, destname)?;
    }

    fn keep(*_): [:0]const u8 {
        const n = _.tmpfilename;
        if (_.fd.isValid()) {
            _.fd.close();
            _.fd = bun.invalid_fd;
        }
        _.tmpfilename = "";
        return n;
    }

    fn close(*_): UnlinkOnDrop {
        if (_.fd.isValid()) {
            _.fd.close();
            _.fd = bun.invalid_fd;
        }
        const n = _.tmpfilename;
        _.tmpfilename = "";
        return UnlinkOnDrop.init(_.destination_dir, n);
    }
}
