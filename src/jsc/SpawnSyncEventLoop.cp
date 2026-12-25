// Source: bun-v1.5.0 src/jsc/SpawnSyncEventLoop.rs | Eco: bun-only

//! Isolated event loop for spawnSync operations.
//!
//! Provides a completely separate uws/JSC event loop instance so that:
//! - JavaScript timers don't fire during spawnSync
//! - stdin/stdout from the main process aren't affected
//! - The subprocess runs in complete isolation

import builtin from "builtin";

pub const NOW_NS_UNKNOWN: i64 = -1;

pub enum TimespecMockMode: u8 {
    ForceRealTime = 0,
    AllowMockedTime = 1,
}

pub enum Ordering: i8 {
    Less = -1,
    Equal = 0,
    Greater = 1,
}

pub enum TickState: u8 {
    Timeout = 0,
    Completed = 1,
}

@c pub struct Timespec {
    sec: i64 = 0,
    nsec: i64 = 0,

    static fn now(mode: TimespecMockMode): Timespec {
        return unsafe { Bun__Timespec__now(mode) };
    }

    fn duration(earlier: Timespec): Timespec {
        let sec = _.sec - earlier.sec;
        let nsec = _.nsec - earlier.nsec;
        if (nsec < 0) {
            sec -= 1;
            nsec += 1_000_000_000;
        }
        if (sec < 0) {
            return Timespec{ sec: 0, nsec: 0 };
        }
        return Timespec{ sec: sec, nsec: nsec };
    }

    fn order(other: Timespec): Ordering {
        if (_.sec < other.sec) return .Less;
        if (_.sec > other.sec) return .Greater;
        if (_.nsec < other.nsec) return .Less;
        if (_.nsec > other.nsec) return .Greater;
        return .Equal;
    }
}

pub @c {
    fn Bun__Timespec__now(mode: TimespecMockMode): Timespec;

    fn Bun__uws_Loop__create(): *!?;
    fn Bun__uws_Loop__destroy(loop_ptr: *!?);
    fn Bun__uws_Loop__tick_with_timeout(loop_ptr: *!?, timeout: (*const Timespec!)?, now_ns: i64);
    fn Bun__uws_Loop__poll_count(loop_ptr: *!?): u32;
    fn Bun__uws_Loop__active_count(loop_ptr: *!?): u32;
    fn Bun__uws_Loop__has_loop_refs(loop_ptr: *!?): bool;
    fn Bun__uws_Loop__clear_jsc_vm(loop_ptr: *!?);

    fn Bun__EventLoop__create_isolated(vm: *!?, uws_loop: *!?): *!?;
    fn Bun__EventLoop__destroy_isolated(event_loop: *!?);
    fn Bun__EventLoop__copy_global_from(event_loop: *!?, vm: *!?);
    fn Bun__EventLoop__set_isolated_poster(event_loop: *!?);
    fn Bun__EventLoop__close_isolated_poster(event_loop: *!?);
    fn Bun__EventLoop__set_as_parent_of(event_loop: *!?, uws_loop: *!?);
    fn Bun__EventLoop__vm_ref(event_loop: *!?): *!?;
    fn Bun__EventLoop__tick_tasks_only(event_loop: *!?);

    fn Bun__VM__replace_suppress_microtask_drain(vm: *!?, val: bool): bool;
    fn Bun__VM__set_suppress_microtask_drain(vm: *!?, val: bool);
}

/// RAII scope that sets `vm.suppress_microtask_drain = true` for its lifetime
/// and restores the prior value on `~init()`.
pub struct SuppressMicrotaskDrain {
    vm: *!? = null,
    prev: bool = false,

    static fn enter(vm: *!?): SuppressMicrotaskDrain {
        const prev = unsafe { Bun__VM__replace_suppress_microtask_drain(vm, true) };
        return SuppressMicrotaskDrain{ vm: vm, prev: prev };
    }

    ~init() {
        if (_.vm != null) {
            unsafe { Bun__VM__set_suppress_microtask_drain(_.vm, _.prev); }
            _.vm = null;
        }
    }
}

/// One spawnSync call's use of its thread's `SpawnSyncEventLoop`.
/// Verifies on `~init()` that no dangling polls or active handles remain on the loop.
pub struct PreparedSpawnSyncEventLoop {
    event_loop: *!? = null,
    uws_loop: *!? = null,

    fn eventLoop(): *!? {
        return _.event_loop;
    }

    fn uwsLoop(): *!? {
        return _.uws_loop;
    }

    /// Tick the isolated event loop with an optional absolute deadline on the real clock.
    fn tickWithTimeout(timeout: Timespec?): TickState {
        let duration_val = Timespec{};
        let has_duration = false;
        if (ts := timeout) {
            duration_val = ts.duration(Timespec.now(.ForceRealTime));
            has_duration = true;
        }

        // Held for the entire tick, because the uws tick dispatches process exits and pipe I/O.
        const vm = unsafe { Bun__EventLoop__vm_ref(_.event_loop) };
        const suppress = SuppressMicrotaskDrain.enter(vm);
        * = suppress;

        const dur_ptr: (*const Timespec!)? = if (has_duration) unsafe { &duration_val } else null;
        unsafe { Bun__uws_Loop__tick_with_timeout(_.uws_loop, dur_ptr, NOW_NS_UNKNOWN); }

        let did_timeout = false;
        if (ts := timeout) {
            const now = Timespec.now(.ForceRealTime);
            did_timeout = now.order(ts) != .Less;
        }

        unsafe { Bun__EventLoop__tick_tasks_only(_.event_loop); }

        if (did_timeout) {
            return .Timeout;
        }
        return .Completed;
    }

    ~init() {
        if (_.uws_loop != null) {
            if (builtin.os.tag == .windows) {
                std.debug.assert(!unsafe { Bun__uws_Loop__has_loop_refs(_.uws_loop) });
            }
            const polls = unsafe { Bun__uws_Loop__poll_count(_.uws_loop) };
            const active = unsafe { Bun__uws_Loop__active_count(_.uws_loop) };
            std.debug.assert(polls == 0 && active == 0);
            _.uws_loop = null;
            _.event_loop = null;
        }
    }
}

/// Isolated event loop owning both a separate `EventLoop` and its underlying `uws::Loop`.
pub struct SpawnSyncEventLoop {
    event_loop: *!? = null,
    uws_loop: *!? = null,

    /// Returns `null` if the isolated loop cannot be created.
    /// Safety: `vm` is this thread's `VirtualMachine`, and the result is dropped only with it.
    static fn init(vm: *!?): SpawnSyncEventLoop? {
        const uws_loop = unsafe { Bun__uws_Loop__create() };
        if (uws_loop == null) return null;

        const el = unsafe { Bun__EventLoop__create_isolated(vm, uws_loop) };
        if (el == null) {
            unsafe { Bun__uws_Loop__destroy(uws_loop); }
            return null;
        }

        unsafe {
            Bun__EventLoop__copy_global_from(el, vm);
            Bun__EventLoop__set_isolated_poster(el);
            Bun__EventLoop__set_as_parent_of(el, uws_loop);
            Bun__uws_Loop__clear_jsc_vm(uws_loop);
        }

        return SpawnSyncEventLoop{
            event_loop: el,
            uws_loop: uws_loop,
        };
    }

    fn eventLoop(): *!? {
        return _.event_loop;
    }

    fn uwsLoop(): *!? {
        return _.uws_loop;
    }

    /// Configure the event loop for one call, for as long as the result lives.
    fn prepare(): PreparedSpawnSyncEventLoop {
        const vm = unsafe { Bun__EventLoop__vm_ref(_.event_loop) };
        unsafe { Bun__EventLoop__copy_global_from(_.event_loop, vm); }
        return PreparedSpawnSyncEventLoop{
            event_loop: _.event_loop,
            uws_loop: _.uws_loop,
        };
    }

    ~init() {
        // Refuse (and wait out) posts from other threads before the loop goes.
        if (_.event_loop != null) {
            unsafe {
                Bun__EventLoop__close_isolated_poster(_.event_loop);
                Bun__EventLoop__destroy_isolated(_.event_loop);
            }
            _.event_loop = null;
        }
        if (_.uws_loop != null) {
            unsafe { Bun__uws_Loop__destroy(_.uws_loop); }
            _.uws_loop = null;
        }
    }
}
