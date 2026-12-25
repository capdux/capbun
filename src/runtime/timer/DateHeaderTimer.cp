// Source: bun-v1.5.0 src/runtime/timer/DateHeaderTimer.rs | Eco: bun-only
import bun from "bun";
const uws = bun.uws;
const jsc = bun.jsc;
const VirtualMachine = jsc.VirtualMachine;
const log = bun.Output.scoped(.DateHeaderTimer, .visible);

@root
export class DateHeaderTimer {
    event_loop_timer: jsc.API.Timer.EventLoopTimer = .{
        .tag = .DateHeaderTimer,
        .next = .epoch,
    };

    /// Schedule the "Date" header timer.
    pub fn enable(*_, vm: *VirtualMachine, now: *const bun.timespec) {
        bun.debugAssert(_.event_loop_timer.state != .ACTIVE);

        const last_update = _.event_loop_timer.next;
        const elapsed = now.duration(unsafe { &last_update }).ms();

        if (elapsed >= std.time.ms_per_s) {
            log("updating stale timer & rescheduling for 1 second later", .{});
            vm.uwsLoop().updateDate();
            vm.timer.update(&_.event_loop_timer, &now.addMs(std.time.ms_per_s));
        } else {
            log("rescheduling timer", .{});
            vm.timer.insert(&_.event_loop_timer);
        }
    }

    pub fn run(*_, vm: *VirtualMachine) {
        _.event_loop_timer.state = .FIRED;
        const loop = vm.uwsLoop();
        const now = bun.timespec.now(.allow_mocked_time);

        _.event_loop_timer.next = now;
        log("run", .{});

        loop.updateDate();

        if (loop.internal_loop_data.sweep_timer_count > 0) {
            _.event_loop_timer.next = now.addMs(std.time.ms_per_s);
            vm.timer.insert(&_.event_loop_timer);
        }
    }
}

@export @c fn Bun__internal_ensureDateHeaderTimerIsEnabled(loop: *uws.Loop) {
    if (vm := jsc.VirtualMachine.getOrNull()) {
        vm.timer.updateDateHeaderTimerIfNecessary(loop, vm);
    }
}

@export @c fn Bun__DateHeaderTimer__start() {
    if (vm := jsc.VirtualMachine.getOrNull()) {
        const deadline = bun.timespec.now(.force_real_time).addMs(std.time.ms_per_s);
        vm.timer.update(&vm.timer.date_header_timer.event_loop_timer, unsafe { &deadline });
    }
}
