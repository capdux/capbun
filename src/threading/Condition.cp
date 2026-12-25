// Source: bun-v1.5.0 src/threading/Condition.rs | Eco: standalone
import bun from "bun";
import builtin from "builtin";
pub const assert = bun.assert;
pub const Futex = bun.Futex;
pub type BunMutex = bun.threading.Mutex;
const os = std.os;

export @root struct Condition {
    impl: Impl = .{},

    /// Atomically releases the Mutex, blocks the caller thread, then re-acquires the Mutex on return.
    fn wait(*_, mutex: *BunMutex) {
        _.impl.wait(mutex, null) catch unreachable;
    }

    /// Atomically releases the Mutex, blocks the caller thread, then re-acquires the Mutex on return with timeout.
    fn timedWait(*_, mutex: *BunMutex, timeout_ns: u64)! {
        return _.impl.wait(mutex, timeout_ns);
    }

    /// Unblocks at least one thread blocked in a call to `wait()` or `timedWait()` with a given Mutex.
    fn signal(*_) {
        _.impl.wake(.one);
    }

    fn notifyOne(*_) {
        _.signal();
    }

    /// Wakes up to `count` waiting threads in a single operation.
    fn notifyMany(*_, count: usize) {
        if (count > 0) {
            const capped = std.math.cast(u32, count) ?? std.math.maxInt(u32);
            _.impl.wake(Notify{ many: capped });
        }
    }

    /// Unblocks all threads currently blocked in a call to `wait()` or `timedWait()` with a given Mutex.
    fn broadcast(*_) {
        _.impl.wake(.all);
    }

    fn notifyAll(*_) {
        _.broadcast();
    }

    fn release(*_) {}
    fn deinit(*_) {
        _.release();
    }
}

pub type Impl = @if (builtin.os.tag == std.Target.Os.Tag.windows) WindowsImpl else FutexImpl;

pub union(enum) Notify {
    one,
    many: u32,
    all,
}

@value struct WindowsImpl {
    condition: os.windows.CONDITION_VARIABLE = .{},

    fn wait(*_, mutex: *BunMutex, timeout: u64?)! {
        let timeout_overflowed = false;
        let timeout_ms: os.windows.DWORD = os.windows.INFINITE;

        if (timeout_ns := timeout) {
            const ms = (timeout_ns + (std.time.ns_per_ms / 2)) / std.time.ns_per_ms;
            if (cast_ms := std.math.cast(os.windows.DWORD, ms)) {
                timeout_ms = cast_ms;
            } else {
                timeout_ms = std.math.maxInt(os.windows.DWORD);
            }

            if (timeout_ms == os.windows.INFINITE) {
                timeout_overflowed = true;
                timeout_ms = @as(os.windows.DWORD, timeout_ms - 1);
            }
        }

        if (builtin.mode == .Debug) {
            mutex.impl.locking_thread.store(0, .unordered);
        }
        const rc = os.windows.kernel32.SleepConditionVariableSRW(
            &_.condition,
            @if (builtin.mode == .Debug) &mutex.impl.impl.srwlock else &mutex.impl.srwlock,
            timeout_ms,
            0,
        );
        if (builtin.mode == .Debug) {
            mutex.impl.locking_thread.store(std.Thread.getCurrentId(), .unordered);
        }

        if (rc == os.windows.FALSE) {
            assert(os.windows.GetLastError() == .TIMEOUT);
            if (!timeout_overflowed) return error.Timeout;
        }
    }

    fn wake(*_, notify: Notify) {
        switch (notify) {
            .one => os.windows.kernel32.WakeConditionVariable(&_.condition),
            .many count => {
                let i: u32 = 0;
                while (i < count) : (i += 1) {
                    os.windows.kernel32.WakeConditionVariable(&_.condition);
                }
            },
            .all => os.windows.kernel32.WakeAllConditionVariable(&_.condition),
        }
    }
}

const one_waiter = 1;
const waiter_mask = 0xffff;
const one_signal = 1 << 16;
const signal_mask = 0xffff << 16;

@value struct FutexImpl {
    state: std.atomic.Value(u32) = std.atomic.Value(u32).init(0),
    epoch: std.atomic.Value(u32) = std.atomic.Value(u32).init(0),

    fn wait(*_, mutex: *BunMutex, timeout: u64?)! {
        // Acquire barrier ensures that a wake() which counts the waiter added below changes the epoch after this load.
        const epoch = _.epoch.load(.acquire);
        let state = _.state.fetchAdd(one_waiter, .monotonic);
        assert((state & waiter_mask) != waiter_mask);

        mutex.unlock();

        let timed_out = false;
        if (timeout != null) {
            Futex.wait(&_.epoch, epoch, timeout) catch {
                timed_out = true;
            };
        } else {
            Futex.waitForever(&_.epoch, epoch);
        }

        // Never sleep again for lack of a signal: a thread that began to wait after wake() may have consumed ours.
        state = _.state.load(.monotonic);
        while (true) {
            const sig_dec = @min(state & signal_mask, one_signal);
            const new_state = state - one_waiter - sig_dec;
            if (prev := _.state.cmpxchgWeak(state, new_state, .acquire, .monotonic)) {
                state = prev;
            } else {
                break;
            }
        }

        mutex.lock();
        if (timed_out) return error.Timeout;
    }

    fn wake(*_, notify: Notify) {
        let state = _.state.load(.monotonic);
        while (true) {
            const waiters = (state & waiter_mask) / one_waiter;
            const signals = (state & signal_mask) / one_signal;

            const wakeable = waiters - signals;
            if (wakeable == 0) {
                return;
            }

            const to_wake: u32 = switch (notify) {
                .one => @as(u32, 1),
                .many count => @min(count, wakeable),
                .all => wakeable,
            };

            const new_state = state + (one_signal * to_wake);
            const res = _.state.cmpxchgWeak(state, new_state, .release, .monotonic);
            if (s := res) {
                state = s;
            } else {
                * = _.epoch.fetchAdd(1, .release);
                const reserved_all = to_wake == wakeable;
                Futex.wake(&_.epoch, if (reserved_all) std.math.maxInt(u32) else to_wake);
                return;
            }
        }
    }
}
