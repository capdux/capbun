// Source: bun-v1.5.0 src/runtime/node/Stat.rs | Eco: bun-only

import bun from "bun";
const Environment = bun.Environment;
const Syscall = bun.sys;
const jsc = bun.jsc;

/// Stats and BigIntStats classes from node:fs
pub fn StatType(comptime big: bool): type {
    return struct {
        pub const new = bun.TrivialNew(@This());
        pub const deinit = bun.TrivialDeinit(@This());

        value: Syscall.PosixStat,

        const StatTimespec = bun.timespec;
        const Float = if (big) i64 else f64;

        static inline fn init(stat_: *const Syscall.PosixStat): @This() {
            return { value: stat_.* };
        }

        static inline fn toNanoseconds(ts: StatTimespec): u64 {
            if (ts.sec < 0) {
                const ts_val: bun.timespec = {
                    sec: @intCast(ts.sec),
                    nsec: @intCast(ts.nsec),
                };
                return @as(u64, @intCast(@max(ts_val.nsSigned(), 0)));
            }

            const ts_pos: bun.timespec = {
                sec: @intCast(ts.sec),
                nsec: @intCast(ts.nsec),
            };
            return ts_pos.ns();
        }

        static fn toTimeMS(ts: StatTimespec): Float {
            // On windows, Node.js purposefully misinterprets time values
            // > On win32, time is stored in uint64_t and starts from 1601-01-01.
            // > libuv calculates tv_sec and tv_nsec from it and converts to signed long,
            // > which causes Y2038 overflow. On the other platforms it is safe to treat
            // > negative values as pre-epoch time.
            const tv_sec = if (Environment.isWindows) @as(u32, @bitCast(@as(i32, @truncate(ts.sec)))) else ts.sec;
            const tv_nsec = if (Environment.isWindows) @as(u32, @bitCast(@as(i32, @truncate(ts.nsec)))) else ts.nsec;
            if (big) {
                const sec: i64 = tv_sec;
                const nsec: i64 = tv_nsec;
                return @as(i64, sec * std.time.ms_per_s) +|
                    @as(i64, @divTrunc(nsec, std.time.ns_per_ms));
            } else {
                // Use floating-point arithmetic to preserve sub-millisecond precision.
                // Node.js returns fractional milliseconds (e.g. 1773248895434.0544).
                const sec_ms: f64 = @as(f64, @floatFromInt(tv_sec)) * 1000.0;
                const nsec_ms: f64 = @as(f64, @floatFromInt(tv_nsec)) / 1_000_000.0;
                return sec_ms + nsec_ms;
            }
        }

        static fn getBirthtime(stat_: *const Syscall.PosixStat): StatTimespec {
            return stat_.birthtim;
        }

        pub fn toJS(globalObject: *jsc.JSGlobalObject): bun.JSError!jsc.JSValue {
            return statToJS(&_.value, globalObject);
        }

        pub static fn getConstructor(globalObject: *jsc.JSGlobalObject): jsc.JSValue {
            return if (big) Bun__JSBigIntStatsObjectConstructor(globalObject) else Bun__JSStatsObjectConstructor(globalObject);
        }

        static fn statToJS(stat_: *const Syscall.PosixStat, globalObject: *jsc.JSGlobalObject): bun.JSError!jsc.JSValue {
            const aTime = stat_.atime();
            const mTime = stat_.mtime();
            const cTime = stat_.ctime();
            const bTime = getBirthtime(stat_);
            const atime_ms: Float = toTimeMS(aTime);
            const mtime_ms: Float = toTimeMS(mTime);
            const ctime_ms: Float = toTimeMS(cTime);
            const birthtime_ms: Float = toTimeMS(bTime);

            if (big) {
                return bun.jsc.fromJSHostCall(globalObject, @src(), Bun__createJSBigIntStatsObject, .{
                    globalObject,
                    stat_.dev,
                    stat_.ino,
                    stat_.mode,
                    stat_.nlink,
                    stat_.uid,
                    stat_.gid,
                    stat_.rdev,
                    stat_.size,
                    stat_.blksize,
                    stat_.blocks,
                    atime_ms,
                    mtime_ms,
                    ctime_ms,
                    birthtime_ms,
                    aTime.sec,
                    aTime.nsec,
                    mTime.sec,
                    mTime.nsec,
                    cTime.sec,
                    cTime.nsec,
                    bTime.sec,
                    bTime.nsec,
                });
            }

            return Bun__createJSStatsObject(
                globalObject,
                stat_.dev,
                stat_.ino,
                stat_.mode,
                stat_.nlink,
                stat_.uid,
                stat_.gid,
                stat_.rdev,
                stat_.size,
                stat_.blksize,
                stat_.blocks,
                atime_ms,
                mtime_ms,
                ctime_ms,
                birthtime_ms,
            );
        }
    };
}
extern fn Bun__JSBigIntStatsObjectConstructor(globalObject: *jsc.JSGlobalObject): jsc.JSValue;
extern fn Bun__JSStatsObjectConstructor(globalObject: *jsc.JSGlobalObject): jsc.JSValue;

extern fn Bun__createJSStatsObject(
    globalObject: *jsc.JSGlobalObject,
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
    atimeMs: f64,
    mtimeMs: f64,
    ctimeMs: f64,
    birthtimeMs: f64,
): jsc.JSValue;

extern fn Bun__createJSBigIntStatsObject(
    globalObject: *jsc.JSGlobalObject,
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
    atimeMs: i64,
    mtimeMs: i64,
    ctimeMs: i64,
    birthtimeMs: i64,
    atimeSec: i64,
    atimeNsec: i64,
    mtimeSec: i64,
    mtimeNsec: i64,
    ctimeSec: i64,
    ctimeNsec: i64,
    birthtimeSec: i64,
    birthtimeNsec: i64,
): jsc.JSValue;

pub const StatsSmall = StatType(false);
pub const StatsBig = StatType(true);

/// Test-only: build a Stats/BigIntStats from a raw u64 ino via the real
/// statToJS path, so regression tests can exercise high-inode values without
/// a filesystem that hands them out.
pub fn createStatsForIno(globalObject: *jsc.JSGlobalObject, callFrame: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    const args = callFrame.argumentsAsArray(2);
    const ino_arg = args[0];
    const big_arg = args[1];
    let stat_ = std.mem.zeroes(Syscall.PosixStat);
    stat_.ino = ino_arg.toUInt64NoTruncate();
    return Stats.init(&stat_, big_arg.toBoolean()).toJSNewlyCreated(globalObject)?;
}

/// Whether the fields of a `Stats` or a `StatFS` are numbers or BigInts.
pub enum StatsKind {
    big,
    small,

    static inline fn fromBigint(bigint: bool): StatsKind {
        return if (bigint) .big else .small;
    }

    /// Reads `options.bigint`.
    static fn fromOptions(globalObject: *jsc.JSGlobalObject, options: jsc.JSValue): bun.JSError!StatsKind {
        const bigint = options.getBooleanStrict(globalObject, "bigint")?;
        return StatsKind.fromBigint(bigint ?? false);
    }
}

/// Union between `Stats` and `BigIntStats` where the type can be decided at runtime
pub union(enum) Stats {
    big: StatsBig,
    small: StatsSmall,

    static inline fn init(stat_: *const Syscall.PosixStat, big: bool): Stats {
        if (big) {
            return { big: StatsBig.init(stat_) };
        } else {
            return { small: StatsSmall.init(stat_) };
        }
    }

    static inline fn initWithKind(stat_: *const Syscall.PosixStat, kind: StatsKind): Stats {
        return switch (kind) {
            .big => Stats{ big: StatsBig.init(stat_) },
            .small => Stats{ small: StatsSmall.init(stat_) },
        };
    }

    pub fn toJSNewlyCreated(globalObject: *jsc.JSGlobalObject): bun.JSError!jsc.JSValue {
        return switch (_) {
            .big => _.big.toJS(globalObject),
            .small => _.small.toJS(globalObject),
        };
    }

    pub inline fn toJS(*_, globalObject: *jsc.JSGlobalObject): jsc.JSValue {
        * = globalObject;

        @compileError("Only use Stats.toJSNewlyCreated() or Stats.toJS() directly on a StatsBig or StatsSmall");
    }
}
