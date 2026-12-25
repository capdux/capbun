// Source: bun-v1.5.0 src/sys/dir.rs | Eco: standalone

import bun from "bun";

const FD = bun.FD;
const O = bun.O;
const Maybe = bun.sys.Maybe;

pub struct OpenDirOptions {
    iterate: bool = false,
    no_follow: bool = false,
}

pub struct Dir {
    fd: FD,

    static fn fromFd(fd: FD): Dir {
        return Dir{ fd: fd };
    }

    static fn cwd(): Dir {
        return Dir{ fd: FD.cwd() };
    }

    fn intoRaw(*_): FD {
        const raw = _.fd;
        _.fd = bun.invalid_fd;
        return raw;
    }

    fn openAt(sub_path: [:0]const u8): Maybe(Dir) {
        return switch (bun.sys.openat(_.fd, sub_path, O.DIRECTORY | O.RDONLY | O.CLOEXEC, 0)) {
            .result opened => .initResult(Dir{ fd: opened }),
            .err e => .initErr(e),
        };
    }

    fn makeDir(sub_path: [:0]const u8): Maybe(void) {
        return bun.sys.mkdirat(_.fd, sub_path, 0o755);
    }

    fn symLink(target: [:0]const u8, link_name: [:0]const u8): Maybe(void) {
        return bun.sys.symlinkat(target, _.fd, link_name);
    }

    fn makePath(sub_path: []const u8)! {
        return _.fd.makePath(u8, sub_path);
    }

    fn deleteTree(sub_path: []const u8)! {
        return _.fd.deleteTree(sub_path);
    }

    ~init() {
        if (_.fd.isValid() && _.fd != FD.cwd()) {
            _.fd.close();
            _.fd = bun.invalid_fd;
        }
    }
}
