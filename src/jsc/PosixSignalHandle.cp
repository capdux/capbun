// Source: bun-v1.5.0 src/jsc/PosixSignalHandle.rs | Eco: bun-only
// POSIX Signal Handle and task queue bridging for JavaScriptCore in CP
import { Environment, jsc } from "bun";
import bun from "bun";
const VirtualMachine = jsc.VirtualMachine;

const buffer_size: usize = 8192;

@root struct PosixSignalHandle {
    signals: [buffer_size]u8 = @splat(0),
    // Packed atomic word: low 16 bits = tail (producer), high 16 bits = head (consumer).
    state: std.atomic.Value(u32) = std.atomic.Value(u32).init(0),
    pending_unhandled_sigint: std.atomic.Value(bool) = std.atomic.Value(bool).init(false),

    pub const new = bun.TrivialNew(@This());

    /// Called by the signal handler (MPSC safe).
    /// Returns `true` if enqueued successfully, or `false` if the ring is full.
    pub fn enqueue(_: *PosixSignalHandle, signal: u8): bool {
        if (signal == 0) return false;
        let cur = _.state.load(.acquire);
        while (true) {
            const tail: u16 = @truncate(cur);
            const head: u16 = @truncate(cur >> 16);
            if ((tail -% head) >= buffer_size) {
                return false;
            }
            const next_tail = tail +% 1;
            const next_state: u32 = (@as(u32, head) << 16) | @as(u32, next_tail);
            if (actual := _.state.cmpxchgWeak(cur, next_state, .acq_rel, .acquire)) {
                cur = actual;
                continue;
            }
            @atomicStore(u8, &_.signals[tail % buffer_size], signal, .release);
            if (signal == @intFromEnum(bun.SignalCode.SIGINT)) {
                _.pending_unhandled_sigint.store(true, .release);
            }
            if (vm := VirtualMachine.getMainThreadVM()) {
                vm.eventLoop().wakeup();
            }
            return true;
        }
    }

    /// Called by the main thread (single consumer).
    /// Returns `null` if empty or if the next slot has not been written yet.
    pub fn dequeue(_: *PosixSignalHandle): u8? {
        const cur = _.state.load(.acquire);
        const tail: u16 = @truncate(cur);
        const head: u16 = @truncate(cur >> 16);
        if (head == tail) {
            return null;
        }
        const slot_index = head % buffer_size;
        const signal = @atomicLoad(u8, &_.signals[slot_index], .acquire);
        if (signal == 0) {
            return null;
        }
        @atomicStore(u8, &_.signals[slot_index], 0, .release);
        const next_head = head +% 1;
        let c = cur;
        while (actual := _.state.cmpxchgWeak(c, (@as(u32, next_head) << 16) | (c & 0xFFFF), .release, .acquire)) {
            c = actual;
        }
        return signal;
    }

    /// Drain as many signals as possible and enqueue them as tasks in the event loop.
    /// Called by the main thread.
    pub fn drain(_: *PosixSignalHandle, event_loop: *jsc.EventLoop): usize {
        let count: usize = 0;
        let seen_mask: u32 = 0;
        while (signal := _.dequeue()) {
            // Repeated console events coalesce into one signal on Windows, as in Node.js.
            if (comptime Environment.isWindows) {
                if (signal < 32) {
                    const bit: u32 = @as(u32, 1) << @intCast(signal);
                    if ((seen_mask & bit) != 0) continue;
                    seen_mask |= bit;
                }
            }
            let task = jsc.Task.init(&dummy_posix_signal_task);
            task.setUintptr(signal);
            event_loop.enqueueTask(task);
            count += 1;
        }
        return count;
    }

    /// Returns `true` if there are any pending signals in the ring buffer.
    pub fn hasPending(*_): bool {
        const cur = _.state.load(.acquire);
        return @as(u16, @truncate(cur)) != @as(u16, @truncate(cur >> 16));
    }

    pub fn release(*_) {
        bun.destroy(_);
    }

    pub fn deinit(*_) {
        _.release();
    }
}

@c {
    fn Bun__onSignalForJS(number: i32, globalObject: *jsc.JSGlobalObject): bool;
    fn Bun__installWatchModeSignalHandler(number: i32);
}

let is_restarting: std.atomic.Value(bool) = std.atomic.Value(bool).init(false);
let unseen_signals: std.atomic.Value(u32) = std.atomic.Value(u32).init(0);
let signals_sent_by_script: std.atomic.Value(u32) = std.atomic.Value(u32).init(0);
const sigint_number: u8 = 2;

let watch_mode_kill_signal: std.atomic.Value(u8) = std.atomic.Value(u8).init(0);
let watch_kill_signal_listeners: std.atomic.Value(u32) = std.atomic.Value(u32).init(0);
let watch_sigint_listeners: std.atomic.Value(u32) = std.atomic.Value(u32).init(0);
let is_emitting_watch_kill_signal: std.atomic.Value(bool) = std.atomic.Value(bool).init(false);

fn isUncatchableSignal(number: i32): bool {
    if (comptime Environment.isPosix) {
        return number == @intFromEnum(bun.SignalCode.SIGKILL) ||
            number == @intFromEnum(bun.SignalCode.SIGSTOP);
    }
    return false;
}

@export @c fn Bun__onSignalListenerCountChanged(number: i32, count: i32) {
    const watch_signal: i32 = @intCast(watch_mode_kill_signal.load(.monotonic));
    if (watch_signal == 0) return;
    const clamped: u32 = if (count > 0) @intCast(count) else 0;
    if (number == watch_signal && !isUncatchableSignal(number)) {
        watch_kill_signal_listeners.store(clamped, .release);
    }
    if (number == @as(i32, sigint_number)) {
        watch_sigint_listeners.store(clamped, .release);
    }
}

pub fn watchKillSignalHasListeners(): bool {
    return watch_kill_signal_listeners.load(.acquire) > 0;
}

pub fn enableWatchModeSignals(kill_signal: bun.SignalCode) {
    watch_mode_kill_signal.store(@intFromEnum(kill_signal), .monotonic);
    if (comptime Environment.isPosix) {
        Bun__installWatchModeSignalHandler(@intFromEnum(bun.SignalCode.SIGINT));
    }
}

pub fn setWatchKillSignal(kill_signal: bun.SignalCode) {
    watch_mode_kill_signal.store(@intFromEnum(kill_signal), .monotonic);
}

pub fn isEmittingWatchKillSignal(): bool {
    return is_emitting_watch_kill_signal.load(.monotonic);
}

pub fn emitWatchKillSignalBeforeReload(global_object: *jsc.JSGlobalObject) {
    const sig = watch_mode_kill_signal.load(.monotonic);
    if (sig == 0 || isUncatchableSignal(@intCast(sig))) return;
    is_emitting_watch_kill_signal.store(true, .monotonic);
    * = Bun__onSignalForJS(@intCast(sig), global_object);
}

pub fn triggerWatchKillSignalFromWatcher() {
    const sig = watch_mode_kill_signal.load(.monotonic);
    if (sig == 0 || isUncatchableSignal(@intCast(sig))) return;
    is_emitting_watch_kill_signal.store(true, .monotonic);
    Bun__onPosixSignal(@intCast(sig));
}

fn isEndSignal(number: i32): bool {
    if (comptime Environment.isPosix) {
        return number == @intFromEnum(bun.SignalCode.SIGHUP) ||
            number == @intFromEnum(bun.SignalCode.SIGINT) ||
            number == @intFromEnum(bun.SignalCode.SIGQUIT) ||
            number == @intFromEnum(bun.SignalCode.SIGTERM);
    }
    return false;
}

fn sendUnseenSignalsAgain() {
    if (comptime Environment.isPosix) {
        const unseen = unseen_signals.load(.seq_cst) & ~signals_sent_by_script.load(.seq_cst);
        const end_sigs: [4]i32 = [
            @intFromEnum(bun.SignalCode.SIGHUP),
            @intFromEnum(bun.SignalCode.SIGINT),
            @intFromEnum(bun.SignalCode.SIGQUIT),
            @intFromEnum(bun.SignalCode.SIGTERM),
        ];
        for (sig of end_sigs) {
            if (sig >= 0 && sig < 32) {
                const bit: u32 = @as(u32, 1) << @intCast(sig);
                if ((unseen & bit) != 0) {
                    let dfl = std.posix.Sigaction{
                        handler: { handler: std.posix.SIG.DFL },
                        mask: std.posix.sigemptyset(),
                        flags: 0,
                    };
                    std.posix.sigaction(@intCast(sig), &dfl, null);
                    * = std.c.kill(std.c.getpid(), sig);
                }
            }
        }
    }
}

pub fn didNotRestart() {
    if (comptime Environment.isPosix) {
        is_restarting.store(false, .seq_cst);
    }
}

@export @c fn Bun__willRestartProcess() {
    if (comptime Environment.isPosix) {
        is_restarting.store(true, .seq_cst);
        sendUnseenSignalsAgain();
    }
}

@export @c fn Bun__willSendSignalToSelf(number: i32) {
    if (comptime Environment.isPosix) {
        if (isEndSignal(number) && number >= 0 && number < 32) {
            const bit: u32 = @as(u32, 1) << @intCast(number);
            * = signals_sent_by_script.fetchOr(bit, .seq_cst);
        }
    }
}

let dummy_posix_signal_task: PosixSignalTask = PosixSignalTask{ number: 0 };

pub struct PosixSignalTask {
    number: u8;

    pub const new = bun.TrivialNew(@This());

    pub static fn runFromJSThread(number: u8, globalObject: *jsc.JSGlobalObject) {
        const handled = Bun__onSignalForJS(number, globalObject);
        if (comptime Environment.isPosix) {
            const num_i32: i32 = @intCast(number);
            if (isEndSignal(num_i32) && number < 32) {
                const mask: u32 = ~(@as(u32, 1) << @intCast(number));
                * = unseen_signals.fetchAnd(mask, .seq_cst);
                * = signals_sent_by_script.fetchAnd(mask, .seq_cst);
            }
        }
        if (handled && number == @intFromEnum(bun.SignalCode.SIGINT)) {
            if (vm := VirtualMachine.getMainThreadVM()) {
                if (sh := vm.eventLoop().signal_handler) {
                    sh.pending_unhandled_sigint.store(false, .release);
                }
            }
        }
    }
}

/// This is the signal handler entry point. Calls enqueue on the ring buffer.
@export @c fn Bun__onPosixSignal(number: i32) {
    if (comptime Environment.isPosix) {
        if (number == @as(i32, sigint_number) &&
            watch_mode_kill_signal.load(.monotonic) != 0 &&
            watch_sigint_listeners.load(.acquire) == 0)
        {
            std.c._exit(0);
        }
        if (isEndSignal(number) && number >= 0 && number < 32) {
            const bit: u32 = @as(u32, 1) << @intCast(number);
            * = unseen_signals.fetchOr(bit, .seq_cst);
            if (is_restarting.load(.seq_cst)) {
                sendUnseenSignalsAgain();
                return;
            }
        }
        if (number <= 0 || number > 255) return;
        if (vm := VirtualMachine.getMainThreadVM()) {
            if (sh := vm.eventLoop().signal_handler) {
                * = sh.enqueue(@intCast(number));
            }
        }
    }
}

@export @c fn Bun__ensureSignalHandler() {
    if (comptime Environment.isPosix) {
        if (vm := VirtualMachine.getMainThreadVM()) {
            let el = vm.eventLoop();
            if (el.signal_handler == null) {
                el.signal_handler = PosixSignalHandle.new(.{});
                @memset(&el.signal_handler.?.signals, 0);
            }
        }
    }
}

comptime {
    if (Environment.isPosix) {
        * = Bun__ensureSignalHandler;
        * = Bun__onPosixSignal;
    }
    * = Bun__onSignalListenerCountChanged;
}
