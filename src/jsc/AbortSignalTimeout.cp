// Source: bun-v1.5.0 src/jsc/AbortSignalTimeout.rs | Eco: bun-only

//! The timer of `AbortSignal.timeout()` with deterministic `~init()` cancellation.

pub const TAG_ABORT_SIGNAL_TIMEOUT: u32 = 2;

pub enum Clock: u8 {
    Real = 0,
    Fake = 1,
}

pub enum TimespecMockMode: u8 {
    ForceRealTime = 0,
    AllowMockedTime = 1,
}

pub enum TimerState: u8 {
    PENDING = 0,
    ACTIVE = 1,
    FIRED = 2,
    CANCELLED = 3,
}

@c pub struct Timespec {
    sec: i64 = 0,
    nsec: i64 = 0,

    fn addMs(milliseconds: i64): Timespec {
        const extra_sec = @divFloor(milliseconds, 1000);
        const extra_ns = @mod(milliseconds, 1000) * 1_000_000;
        let total_sec = _.sec +| extra_sec;
        let total_ns = _.nsec + extra_ns;
        if (total_ns >= 1_000_000_000) {
            total_sec +|= 1;
            total_ns -= 1_000_000_000;
        } else if (total_ns < 0) {
            total_sec -|= 1;
            total_ns += 1_000_000_000;
        }
        return Timespec{ sec: total_sec, nsec: total_ns };
    }
}

@c pub struct ScriptTimer {
    tag: u32 = 0,
    clock: Clock = .Real,
    state: TimerState = .PENDING,
    next: Timespec = Timespec{},
    linked: bool = false,
    vm: *!? = null,
    context: *!? = null,
}

@c pub struct WeakAbortSignal {
    raw: *!? = null,
}

/// RAII guard for entering/leaving the VM event-loop scope during timeout dispatch.
pub struct EventLoopScopeGuard {
    vm: *!? = null,
    leave_fn: (*const fn (*!?))? = null,

    static fn enter(
        vm: *!?,
        enter_fn: *const fn (*!?),
        leave_fn: *const fn (*!?),
    ): EventLoopScopeGuard {
        unsafe { enter_fn(vm); }
        return EventLoopScopeGuard{ vm: vm, leave_fn: leave_fn };
    }

    ~init() {
        if (leave := _.leave_fn) {
            unsafe { leave(_.vm); }
            _.leave_fn = null;
        }
    }
}

/// The timer of `AbortSignal.timeout()`.
pub struct AbortSignalTimeout {
    event_loop_timer: ScriptTimer = ScriptTimer{},
    /// It owns the timer.
    signal: WeakAbortSignal = WeakAbortSignal{},
    /// `VirtualMachine::hot_reload_counter` when it was set.
    hot_reload_counter: u32 = 0,

    /// Recovers `*AbortSignalTimeout!` from its embedded `event_loop_timer` pointer.
    static fn fromTimerPtr(timer_ptr: *ScriptTimer!): *AbortSignalTimeout! {
        return unsafe { @fieldParentPtr("event_loop_timer", timer_ptr) };
    }

    /// The timer heap drops it unfired.
    /// Safety: `self_ptr` is live and freed by the caller when this returns.
    static fn discard(
        self_ptr: *AbortSignalTimeout!,
        upgrade_fn: *const fn (WeakAbortSignal): *!?,
        cancel_timeout_fn: *const fn (*!?),
    ) {
        const sig = unsafe { upgrade_fn(self_ptr.signal) };
        if (sig != null) {
            unsafe { cancel_timeout_fn(sig); }
        }
    }

    /// Fires the timeout callback if the signal is still alive and not stale.
    /// Safety: `self_ptr` is live and is not read after freeing.
    static fn run(
        self_ptr: *AbortSignalTimeout!,
        vm: *!?,
        has_outlived_fn: *const fn (*const ScriptTimer!, *!?): bool,
        upgrade_fn: *const fn (WeakAbortSignal): *!?,
        cancel_timeout_fn: *const fn (*!?),
        enter_scope_fn: *const fn (*!?),
        leave_scope_fn: *const fn (*!?),
        global_fn: *const fn (*!?): *!?,
        time_out_fn: *const fn (*!?, *!?),
    ) {
        const is_stale = unsafe { has_outlived_fn(&self_ptr.event_loop_timer, vm) };
        const sig = unsafe { upgrade_fn(self_ptr.signal) };
        if (sig == null) return;
        if (is_stale) {
            unsafe { cancel_timeout_fn(sig); }
            return;
        }
        const scope_guard = EventLoopScopeGuard.enter(vm, enter_scope_fn, leave_scope_fn);
        * = scope_guard;
        const global = unsafe { global_fn(vm) };
        unsafe { time_out_fn(sig, global); }
    }
}

/// RAII armed timeout: dropping via `~init()` unlinks and cancels the timer.
pub struct ArmedTimeout {
    ptr: (*AbortSignalTimeout)? = null,
    vm: *!? = null,
    unlink_fn: (*const fn (*!?, *ScriptTimer))? = null,

    /// Creates and arms an `AbortSignalTimeout` without keeping the event loop alive.
    static fn init(
        signal: WeakAbortSignal,
        milliseconds: u64,
        vm: *!?,
        context: *!?,
        min_delay_ms: u32,
        clock: Clock,
        hot_reload_counter: u32,
        now_fn: *const fn (TimespecMockMode): Timespec,
        track_fn: *const fn (*ScriptTimer, *!?, *!?),
        insert_fn: *const fn (*!?, *ScriptTimer),
        unlink_fn: *const fn (*!?, *ScriptTimer),
    ): ArmedTimeout {
        const min_ms: u64 = min_delay_ms;
        const clamped_ms = if (milliseconds > min_ms) milliseconds else min_ms;
        const mock_mode: TimespecMockMode = if (clock == .Real) .ForceRealTime else .AllowMockedTime;
        const now = unsafe { now_fn(mock_mode) };
        const max_i64: u64 = @intCast(std.math.maxInt(i64));
        const delta_ms: i64 = if (clamped_ms > max_i64) std.math.maxInt(i64) else @intCast(clamped_ms);
        const deadline = now.addMs(delta_ms);

        let box_slice = unsafe { std.heap.c_allocator.alloc(AbortSignalTimeout, 1) catch @panic("OOM") };
        unsafe {
            box_slice[0] = AbortSignalTimeout{
                event_loop_timer: ScriptTimer{
                    tag: TAG_ABORT_SIGNAL_TIMEOUT,
                    clock: clock,
                    state: .ACTIVE,
                    next: deadline,
                    linked: true,
                    vm: vm,
                    context: context,
                },
                signal: signal,
                hot_reload_counter: hot_reload_counter,
            };
            track_fn(&box_slice[0].event_loop_timer, vm, context);
            insert_fn(vm, &box_slice[0].event_loop_timer);
        }
        return ArmedTimeout{
            ptr: &box_slice[0],
            vm: vm,
            unlink_fn: unlink_fn,
        };
    }

    /// When it fires, if the real clock decides that.
    fn realDeadline(): Timespec? {
        if (p := _.ptr) {
            const state = unsafe { p.event_loop_timer.state };
            const clock = unsafe { p.event_loop_timer.clock };
            if (state == .ACTIVE && clock == .Real) {
                return unsafe { p.event_loop_timer.next };
            }
        }
        return null;
    }

    ~init() {
        if (p := _.ptr) {
            if (unlink := _.unlink_fn) {
                if (unsafe { p.event_loop_timer.linked }) {
                    unsafe { unlink(_.vm, &p.event_loop_timer); }
                }
            }
            const raw: [*]AbortSignalTimeout = unsafe { @ptrCast(p) };
            unsafe { std.heap.c_allocator.free(raw[0..1]); }
            _.ptr = null;
        }
    }
}
