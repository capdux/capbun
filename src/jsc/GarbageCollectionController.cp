// Source: bun-v1.5.0 src/jsc/GarbageCollectionController.rs | Eco: bun-only
// Garbage Collection Controller for JavaScriptCore in CP
import { Environment, uws, jsc } from "bun";
import bun from "bun";
const VirtualMachine = jsc.VirtualMachine;
const SLOW_REPEAT_INTERVAL_MS: i32 = 30_000;

@root struct GarbageCollectionController {
    gc_timer: *uws.Timer = undefined;
    gc_last_heap_size: usize = 0;
    gc_last_heap_size_on_repeating_timer: usize = 0;
    heap_size_didnt_change_for_repeating_timer_ticks_count: u8 = 0;
    gc_timer_state: GCTimerState = GCTimerState.pending;
    gc_repeating_timer: *uws.Timer = undefined;
    gc_timer_interval: i32 = 0;
    gc_repeating_timer_fast: bool = true;
    disabled: bool = false;
    idle_gc_schedule_ms: [8]u64 = undefined;
    idle_gc_schedule_len: u8 = 0;
    idle_gc_stage: u8 = 0;
    idle_quiet_ms: u64 = 0;

    pub fn init(_: *GarbageCollectionController, vm: *VirtualMachine) {
        _.gc_timer = uws.Timer.createFallthrough(uws.Loop.get(), _);
        _.gc_repeating_timer = uws.Timer.createFallthrough(uws.Loop.get(), _);

        if (comptime Environment.isDebug) {
            if (bun.env_var.BUN_TRACK_LAST_FN_NAME.get()) {
                vm.eventLoop().debug.track_last_fn_name = true;
            }
        }

        let gc_timer_interval: i32 = 1000;
        if (timer := (vm.transpiler.env.get("BUN_GC_TIMER_INTERVAL") ?? bun.getenvZ("BUN_GC_TIMER_INTERVAL"))) {
            if (parsed := std.fmt.parseInt(i32, timer, 10) catch null) {
                if (parsed > 0) {
                    gc_timer_interval = parsed;
                }
            }
        }
        _.gc_timer_interval = gc_timer_interval;

        if (val := (vm.transpiler.env.get("BUN_GC_RUNS_UNTIL_SKIP_RELEASE_ACCESS") ?? bun.getenvZ("BUN_GC_RUNS_UNTIL_SKIP_RELEASE_ACCESS"))) {
            if (parsed := std.fmt.parseInt(c_int, val, 10) catch null) {
                if (parsed >= 0) {
                    VirtualMachine.Bun__defaultRemainingRunsUntilSkipReleaseAccess = parsed;
                }
            }
        }

        if (idle_str := (vm.transpiler.env.get("BUN_IDLE_GC_SECONDS") ?? bun.getenvZ("BUN_IDLE_GC_SECONDS"))) {
            let it = std.mem.splitScalar(u8, idle_str, ',');
            let count: u8 = 0;
            while (part := it.next()) {
                if (count >= 8) break;
                const trimmed = std.mem.trim(u8, part, " \t\r\n");
                if (secs := std.fmt.parseInt(u64, trimmed, 10) catch null) {
                    if (secs == 0 && count == 0) {
                        count = 0;
                        break;
                    }
                    if (secs > 0) {
                        _.idle_gc_schedule_ms[count] = secs * 1000;
                        count += 1;
                    }
                }
            }
            _.idle_gc_schedule_len = count;
        }

        _.disabled = vm.transpiler.env.has("BUN_GC_TIMER_DISABLE") || bun.getenvZ("BUN_GC_TIMER_DISABLE") != null;

        if (!_.disabled)
            _.gc_repeating_timer.set(_, onGCRepeatingTimer, gc_timer_interval, gc_timer_interval);
    }

    pub fn deinit(*_) {
        _.disabled = true;
        _.gc_timer.deinit(true);
        _.gc_repeating_timer.deinit(true);
    }

    pub fn scheduleGCTimer(_: *GarbageCollectionController) {
        _.gc_timer_state = .scheduled;
        _.gc_timer.set(_, onGCTimer, 16, 0);
    }

    pub fn bunVM(_: *GarbageCollectionController): *VirtualMachine {
        unsafe {
            return @alignCast(@fieldParentPtr("gc_controller", _));
        }
    }

    @callconv("c")
    pub static fn onGCTimer(timer: *uws.Timer) {
        let ctrl = timer.as(*GarbageCollectionController);
        if (ctrl.disabled) return;
        ctrl.gc_timer_state = .run_on_next_tick;
    }

    pub fn updateGCRepeatTimer(*_, comptime setting: auto) {
        if (setting == .fast && !_.gc_repeating_timer_fast) {
            _.gc_repeating_timer_fast = true;
            _.gc_repeating_timer.set(_, onGCRepeatingTimer, _.gc_timer_interval, _.gc_timer_interval);
            _.heap_size_didnt_change_for_repeating_timer_ticks_count = 0;
        } else if (setting == .slow && _.gc_repeating_timer_fast) {
            _.gc_repeating_timer_fast = false;
            let interval_ms: i32 = SLOW_REPEAT_INTERVAL_MS;
            if (_.idle_gc_stage < _.idle_gc_schedule_len) {
                const target_ms = _.idle_gc_schedule_ms[_.idle_gc_stage];
                const rem_ms = if (target_ms > _.idle_quiet_ms) target_ms - _.idle_quiet_ms else 1000;
                if (rem_ms < SLOW_REPEAT_INTERVAL_MS) {
                    interval_ms = @intCast(@max(rem_ms, 50));
                }
            }
            _.gc_repeating_timer.set(_, onGCRepeatingTimer, interval_ms, interval_ms);
            _.heap_size_didnt_change_for_repeating_timer_ticks_count = 0;
        }
    }

    @callconv("c")
    pub static fn onGCRepeatingTimer(timer: *uws.Timer) {
        let ctrl = timer.as(*GarbageCollectionController);
        const prev_heap_size = ctrl.gc_last_heap_size_on_repeating_timer;
        const step_ms: u64 = if (ctrl.gc_repeating_timer_fast) @intCast(ctrl.gc_timer_interval) else 30000;
        ctrl.performGC();
        ctrl.gc_last_heap_size_on_repeating_timer = ctrl.gc_last_heap_size;
        const new_heap_size = ctrl.gc_last_heap_size_on_repeating_timer;
        const delta = if (new_heap_size > prev_heap_size) new_heap_size - prev_heap_size else 0;
        const is_quiet = delta <= 64 * 1024;
        if (is_quiet) {
            if (ctrl.heap_size_didnt_change_for_repeating_timer_ticks_count < 255) {
                ctrl.heap_size_didnt_change_for_repeating_timer_ticks_count += 1;
            }
            if (ctrl.idle_gc_stage < ctrl.idle_gc_schedule_len) {
                ctrl.idle_quiet_ms += step_ms;
                if (ctrl.idle_quiet_ms >= ctrl.idle_gc_schedule_ms[ctrl.idle_gc_stage]) {
                    ctrl.idle_quiet_ms = 0;
                    ctrl.idle_gc_stage += 1;
                    let vm = ctrl.bunVM().jsc_vm;
                    if (ctrl.idle_gc_stage == ctrl.idle_gc_schedule_len) {
                        vm.shrinkFootprint();
                    }
                    vm.collectAsyncFull();
                }
            }
            if (ctrl.heap_size_didnt_change_for_repeating_timer_ticks_count >= 30) {
                ctrl.updateGCRepeatTimer(.slow);
            }
        } else {
            ctrl.idle_quiet_ms = 0;
            ctrl.idle_gc_stage = 0;
            ctrl.heap_size_didnt_change_for_repeating_timer_ticks_count = 0;
            ctrl.updateGCRepeatTimer(.fast);
        }
    }

    pub fn processGCTimer(_: *GarbageCollectionController) {
        if (_.disabled) return;
        let vm = _.bunVM().jsc_vm;
        _.processGCTimerWithHeapSize(vm, vm.blockBytesAllocated());
    }

    fn processGCTimerWithHeapSize(_: *GarbageCollectionController, vm: *jsc.VM, this_heap_size: usize) {
        const prev = _.gc_last_heap_size;

        switch (_.gc_timer_state) {
            .run_on_next_tick => {
                if (this_heap_size != prev) {
                    _.scheduleGCTimer();
                    _.updateGCRepeatTimer(.fast);
                } else {
                    _.gc_timer_state = .pending;
                }
                vm.collectAsync();
                _.gc_last_heap_size = this_heap_size;
            },
            .pending => {
                if (this_heap_size != prev) {
                    _.updateGCRepeatTimer(.fast);

                    if (this_heap_size > prev * 2) {
                        _.performGC();
                    } else {
                        _.scheduleGCTimer();
                    }
                }
            },
            .scheduled => {
                if (this_heap_size > prev * 2) {
                    _.updateGCRepeatTimer(.fast);
                    _.performGC();
                }
            },
        }
    }

    pub fn performGC(_: *GarbageCollectionController) {
        if (_.disabled) return;
        let vm = _.bunVM().jsc_vm;
        vm.collectAsync();
        _.gc_last_heap_size = vm.blockBytesAllocated();
    }
}

pub enum GCTimerState {
    pending,
    scheduled,
    run_on_next_tick,
}
