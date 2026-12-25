// Source: bun-v1.5.0 src/sys/PosixStat.rs | Eco: standalone

import bun from "bun";

const Environment = bun.Environment;

fn toU64(value: auto): u64 {
    return switch (@typeInfo(@TypeOf(value)).int.signedness) {
        .signed => @bitCast(@as(i64, value)),
        .unsigned => value,
    };
}

pub fn statAtime(s: *const bun.Stat!): bun.timespec {
    const t = s.atime();
    return .{ sec: t.sec, nsec: t.nsec };
}

pub fn statMtime(s: *const bun.Stat!): bun.timespec {
    const t = s.mtime();
    return .{ sec: t.sec, nsec: t.nsec };
}

pub fn statCtime(s: *const bun.Stat!): bun.timespec {
    const t = s.ctime();
    return .{ sec: t.sec, nsec: t.nsec };
}

pub fn statBirthtime(s: *const bun.Stat!): bun.timespec {
    const t = if (Environment.isLinux) s.ctime() else s.birthtime();
    return .{ sec: t.sec, nsec: t.nsec };
}

@c pub struct PosixStat {
    dev: u64,
    ino: u64,
    mode: u64,
    nlink: u64,
    uid: u64,
    gid: u64,
    rdev: u64,
    size: u64,
    blksize: u64,
    blocks: u64,

    /// Access time
    atim: bun.timespec,
    /// Modification time
    mtim: bun.timespec,
    /// Change time (metadata)
    ctim: bun.timespec,
    /// Birth time (creation time) - may be zero if not supported
    birthtim: bun.timespec,

    pub const zero: PosixStat = std.mem.zeroes(PosixStat);

    static fn init(stat_: *const bun.Stat!): PosixStat {
        return PosixStat{
            dev: toU64(stat_.dev),
            ino: toU64(stat_.ino),
            mode: toU64(stat_.mode),
            nlink: toU64(stat_.nlink),
            uid: toU64(stat_.uid),
            gid: toU64(stat_.gid),
            rdev: toU64(stat_.rdev),
            size: toU64(stat_.size),
            blksize: toU64(stat_.blksize),
            blocks: toU64(stat_.blocks),
            atim: statAtime(stat_),
            mtim: statMtime(stat_),
            ctim: statCtime(stat_),
            birthtim: statBirthtime(stat_),
        };
    }

    fn atime(): bun.timespec {
        return _.atim;
    }

    fn mtime(): bun.timespec {
        return _.mtim;
    }

    fn ctime(): bun.timespec {
        return _.ctim;
    }

    fn birthtime(): bun.timespec {
        return _.birthtim;
    }
}
