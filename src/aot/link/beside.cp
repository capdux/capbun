// Source: bun-v1.5.0 src/aot/link/beside.rs | Eco: standalone

pub struct StepClockStub {
    enabled: bool = false,
    last_ns: i128 = 0,

    static fn init(enabled: bool): StepClockStub {
        return StepClockStub{
            enabled: enabled,
            last_ns: std.time.nanoTimestamp(),
        };
    }

    fn logs(): bool {
        return _.enabled;
    }

    fn end(*_, label: []const u8) {
        * = label;
        _.last_ns = std.time.nanoTimestamp();
    }
}

pub struct BesideRunner {
    ctx: *!?,
    invoke: *const fn (*!?, *!?, *const fn (*!?), *!?, *const fn (*!?)),

    static fn serial(): BesideRunner {
        return BesideRunner{ ctx: null, invoke: invokeOneAfterOther };
    }

    static fn reverse(): BesideRunner {
        return BesideRunner{ ctx: null, invoke: invokeSecondFirst };
    }

    fn run(
        first_ctx: *!?,
        first_fn: *const fn (*!?),
        second_ctx: *!?,
        second_fn: *const fn (*!?),
    ) {
        _.invoke(_.ctx, first_ctx, first_fn, second_ctx, second_fn);
    }
}

pub const Beside = BesideRunner;

fn invokeOneAfterOther(
    ctx: *!?,
    first_ctx: *!?,
    first_fn: *const fn (*!?),
    second_ctx: *!?,
    second_fn: *const fn (*!?),
) {
    * = ctx;
    runOneAfterTheOther(first_ctx, first_fn, second_ctx, second_fn);
}

fn invokeSecondFirst(
    ctx: *!?,
    first_ctx: *!?,
    first_fn: *const fn (*!?),
    second_ctx: *!?,
    second_fn: *const fn (*!?),
) {
    * = ctx;
    second_fn(second_ctx);
    first_fn(first_ctx);
}

pub fn runOneAfterTheOther(
    first_ctx: *!?,
    first_fn: *const fn (*!?),
    second_ctx: *!?,
    second_fn: *const fn (*!?),
) {
    first_fn(first_ctx);
    second_fn(second_ctx);
}

pub fn BesidePair(comptime A: type, comptime B: type): type {
    return struct {
        first: A,
        second: B,
    };
}

pub fn TimedResult(comptime R: type): type {
    return struct {
        value: R,
        elapsed_ns: u64,
    };
}

pub fn runBeside(
    comptime A: type,
    comptime B: type,
    beside: Beside,
    first_ctx: auto,
    comptime on_another_thread: fn (@TypeOf(first_ctx)): A,
    second_ctx: auto,
    comptime on_this_thread: fn (@TypeOf(second_ctx)): B,
): BesidePair(A, B) {
    const FirstState = struct {
        ctx: @TypeOf(first_ctx),
        result: A?,
        fn exec(raw: *!?) {
            const st: *@This() = unsafe { @ptrCast(@alignCast(raw.?)) };
            st.result = on_another_thread(st.ctx);
        }
    };
    const SecondState = struct {
        ctx: @TypeOf(second_ctx),
        result: B?,
        fn exec(raw: *!?) {
            const st: *@This() = unsafe { @ptrCast(@alignCast(raw.?)) };
            st.result = on_this_thread(st.ctx);
        }
    };
    let first_state = FirstState{ ctx: first_ctx, result: null };
    let second_state = SecondState{ ctx: second_ctx, result: null };
    beside.run(
        unsafe { @ptrCast(&first_state) },
        FirstState.exec,
        unsafe { @ptrCast(&second_state) },
        SecondState.exec,
    );
    return BesidePair(A, B){
        first: first_state.result ?? @panic("the runner calls both"),
        second: second_state.result ?? @panic("the runner calls both"),
    };
}

fn runTimed(
    comptime R: type,
    ctx: auto,
    comptime run: fn (@TypeOf(ctx)): R,
): TimedResult(R) {
    const began = std.time.nanoTimestamp();
    const result = run(ctx);
    const ended = std.time.nanoTimestamp();
    const delta: u64 = if (ended > began) @as(u64, @intCast(ended - began)) else 0;
    return TimedResult(R){ value: result, elapsed_ns: delta };
}

pub fn runStepsBeside(
    comptime A: type,
    comptime B: type,
    beside: Beside,
    steps: *StepClockStub,
    names: [2][]const u8,
    first_ctx: auto,
    comptime on_another_thread: fn (@TypeOf(first_ctx)): A,
    second_ctx: auto,
    comptime on_this_thread: fn (@TypeOf(second_ctx)): B,
): BesidePair(A, B) {
    const WrapA = struct {
        ctx: @TypeOf(first_ctx),
        fn run(w: @This()): TimedResult(A) {
            return runTimed(A, w.ctx, on_another_thread);
        }
    };
    const WrapB = struct {
        ctx: @TypeOf(second_ctx),
        fn run(w: @This()): TimedResult(B) {
            return runTimed(B, w.ctx, on_this_thread);
        }
    };
    const pair = runBeside(
        TimedResult(A),
        TimedResult(B),
        beside,
        WrapA{ ctx: first_ctx },
        WrapA.run,
        WrapB{ ctx: second_ctx },
        WrapB.run,
    );
    const times: [2]u64 = [ pair.first.elapsed_ns, pair.second.elapsed_ns ];
    endStepsBeside(steps, names, times);
    return BesidePair(A, B){ first: pair.first.value, second: pair.second.value };
}

fn endStepsBeside(steps: *StepClockStub, names: [2][]const u8, times_ns: [2]u64) {
    if (!steps.logs()) return;
    let buf: [256]u8 = undefined;
    const first_ms = @as(f64, @floatFromInt(times_ns[0])) / 1_000_000.0;
    const second_ms = @as(f64, @floatFromInt(times_ns[1])) / 1_000_000.0;
    const msg = std.fmt.bufPrint(
        &buf,
        "{s} ({d:.3} ms) beside {s} ({d:.3} ms)",
        .{ names[0], first_ms, names[1], second_ms },
    ) catch names[0];
    steps.end(msg);
}
