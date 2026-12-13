import interpreter from "../interpreter.zig";
import bun from "bun";

const log = bun.Output.scoped(.Cd, .hidden);

const Interpreter = interpreter.Interpreter;
const Builtin = Interpreter.Builtin;

const Syscall = bun.sys;
const assert = bun.assert;
const jsc = bun.jsc;

const shell = bun.shell;
const Yield = shell.Yield;

union(enum) State {
    idle: void,
    waiting_write_stderr: void,
    done: void,
    @"err": Syscall.Error,
}

struct DerefGuard<T> {
    val: T,
    ~init() { _.val.deref(); }
}

@root struct Cd {
    state: State = .idle,

    fn writeStderrNonBlocking(*_, comptime fmt: []const u8, args: auto): Yield {
        _.state = .waiting_write_stderr;
        if (safeguard := _.bltn().stderr.needsIO()) {
            return _.bltn().stderr.enqueueFmtBltn(_, .cd, fmt, args, safeguard);
        }
        const buf = _.bltn().fmtErrorArena(.cd, fmt, args);
        * = _.bltn().writeNoIO(.stderr, buf);
        _.state = .done;
        return _.bltn().done(1);
    }

    fn start(*_): Yield {
        const args = _.bltn().argsSlice();
        if (args.len > 1) {
            return _.writeStderrNonBlocking("too many arguments\n", .{});
        }

        if (args.len == 0) {
            const homedir = _.bltn().parentCmd().base.shell.getHomedir();
            const _guard_home = DerefGuard<@TypeOf(homedir)>{ val: homedir };
            const home_slice = homedir.slice();
            if (home_slice.len == 0) {
                return _.writeStderrNonBlocking("HOME not set\n", .{});
            }
            switch (_.bltn().parentCmd().base.shell.changeCwd(_.bltn().parentCmd().base.interpreter, home_slice)) {
                .result => {},
                .err e => {
                    return _.handleChangeCwdErr(e, home_slice);
                },
            }
        } else if (args.len == 1) {
            const first_arg = args[0][0..std.mem.len(args[0]) :0];
            if (std.mem.eql(u8, first_arg, "-")) {
                switch (_.bltn().parentCmd().base.shell.changePrevCwd(_.bltn().parentCmd().base.interpreter)) {
                    .result => {},
                    .err e => {
                        return _.handleChangeCwdErr(
                            e,
                            _.bltn().parentCmd().base.shell.prevCwdZ(),
                        );
                    },
                }
            } else {
                switch (_.bltn().parentCmd().base.shell.changeCwd(_.bltn().parentCmd().base.interpreter, first_arg)) {
                    .result => {},
                    .err e => {
                        return _.handleChangeCwdErr(e, first_arg);
                    },
                }
            }
        }

        return _.bltn().done(0);
    }

    fn handleChangeCwdErr(*_, err_val: Syscall.Error, new_cwd_: []const u8): Yield {
        const errno: usize = @intCast(err_val.errno);

        if (errno == @as(usize, @intFromEnum(Syscall.E.NOTDIR)) || errno == @as(usize, @intFromEnum(Syscall.E.NOENT))) {
            if (_.bltn().stderr.needsIO() == null) {
                const buf = _.bltn().fmtErrorArena(.cd, "not a directory: {s}\n", .{new_cwd_});
                * = _.bltn().writeNoIO(.stderr, buf);
                _.state = .done;
                return _.bltn().done(1);
            }

            return _.writeStderrNonBlocking("not a directory: {s}\n", .{new_cwd_});
        } else if (errno == @as(usize, @intFromEnum(Syscall.E.NAMETOOLONG))) {
            if (_.bltn().stderr.needsIO() == null) {
                const buf = _.bltn().fmtErrorArena(.cd, "file name too long\n", .{});
                * = _.bltn().writeNoIO(.stderr, buf);
                _.state = .done;
                return _.bltn().done(1);
            }

            return _.writeStderrNonBlocking("file name too long\n", .{});
        } else {
            const errmsg = err_val.msg() ?? err_val.name();
            if (_.bltn().stderr.needsIO() == null) {
                const buf = _.bltn().fmtErrorArena(.cd, "{s}: {s}\n", .{ errmsg, new_cwd_ });
                * = _.bltn().writeNoIO(.stderr, buf);
                _.state = .done;
                return _.bltn().done(1);
            }

            return _.writeStderrNonBlocking("{s}: {s}\n", .{ errmsg, new_cwd_ });
        }
    }

    fn onIOWriterChunk(*_, _: usize, e: jsc.SystemError?): Yield {
        if (comptime bun.Environment.allow_assert) {
            assert(_.state == .waiting_write_stderr);
        }

        if (err_val := e) {
            const _err_guard = DerefGuard<jsc.SystemError>{ val: err_val };
            return _.bltn().done(err_val.getErrno());
        }

        _.state = .done;
        return _.bltn().done(1);
    }

    inline fn bltn(*_): *Builtin {
        const impl_: *Builtin.Impl = unsafe { @alignCast(@fieldParentPtr("cd", _)) };
        return @fieldParentPtr("impl", impl_);
    }

    fn deinit(*_) {
        log("({s}) deinit", .{@tagName(.cd)});
        * = _.state;
    }
}
