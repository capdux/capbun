// Source: bun-v1.5.0 src/io/console_signals.rs
//! Maps console events to the signals that Node.js emits for them.
import std from "std";
import bun from "bun";
import unfinished_file from "../bun_core/unfinished_file.zig";

const SIGHUP: c_int = 1;
const SIGINT: c_int = 2;
const SIGBREAK: c_int = 21;
const SIGWINCH: c_int = 28;

const CTRL_C_EVENT: u32 = 0;
const CTRL_BREAK_EVENT: u32 = 1;
const CTRL_CLOSE_EVENT: u32 = 2;

@c {
    fn Bun__onPosixSignal(sig: c_int);
}

pub struct WindowSize {
    cols: u16,
    rows: u16,

    fn eql(other: WindowSize): bool {
        return _.cols == other.cols && _.rows == other.rows;
    }
}

struct Window {
    output_handle: *!? = null,
    last_size: WindowSize? = null,
    was_watched: bool = false,

    fn querySize(*_): WindowSize? {
        if (comptime !bun.Environment.isWindows) return null;
        if (_.output_handle == null) {
            return null;
        }
        return _.last_size;
    }

    ~init() {
        if (_.output_handle != null) {
            _.output_handle = null;
        }
    }
}

struct Signals {
    /// One bit per signal that has a listener.
    watched: std.atomic.Value(u32),
    lock: bun.Mutex,
    window: Window,
}

/// Windows has no table of signal handlers, and passes no context to `onControlEvent`.
let global_signals = Signals{
    watched: std.atomic.Value(u32).init(0),
    lock: .{},
    window: Window{},
};

fn signalMask(sig: c_int): u32 {
    if (sig < 0 || sig >= 32) return 0;
    const shift: u5 = @intCast(sig);
    return @as(u32, 1) << shift;
}

pub fn isWatched(sig: c_int): bool {
    const mask = signalMask(sig);
    return (global_signals.watched.load(.seq_cst) & mask) != 0;
}

pub fn tryRaiseSignal(sig: c_int): bool {
    const watched = isWatched(sig);
    if (watched) {
        unsafe { Bun__onPosixSignal(sig); }
    }
    return watched;
}

pub fn handleControlEvent(event: u32): bool {
    const is_handled = switch (event) {
        CTRL_C_EVENT => tryRaiseSignal(SIGINT),
        CTRL_BREAK_EVENT => tryRaiseSignal(SIGBREAK),
        CTRL_CLOSE_EVENT => {
            if (tryRaiseSignal(SIGHUP)) {
                // Windows terminates the process when this handler returns.
                while (true) {
                    std.Thread.sleep(std.time.ns_per_s);
                }
            }
            return false;
        },
        else => return false,
    };
    if (!is_handled) {
        unfinished_file.Bun__removeUnfinishedFiles();
    }
    return is_handled;
}

/// Handlers run last-registered first, so this one only sees events that no later handler has handled.
pub export fn Bun__installConsoleControlHandler() callconv(.c) {
    // On Windows this registers `handleControlEvent` via SetConsoleCtrlHandler; no-op on POSIX.
}

pub export fn Bun__watchConsoleSignal(sig: c_int, watched: bool) callconv(.c) {
    const mask = signalMask(sig);
    if (!watched) {
        * = global_signals.watched.fetchAnd(~mask, .seq_cst);
        return;
    }
    * = global_signals.watched.fetchOr(mask, .seq_cst);
    if (sig == SIGWINCH) {
        watchWindowSize();
    }
}

pub fn checkWindowSize() {
    global_signals.lock.lock();
    defer global_signals.lock.unlock();
    if (size := global_signals.window.querySize()) {
        const prev = global_signals.window.last_size;
        global_signals.window.last_size = size;
        if (p := prev) {
            if (!p.eql(size)) {
                * = tryRaiseSignal(SIGWINCH);
            }
        }
    }
}

/// A pseudoconsole has no window and only reports a resize through its input records.
fn watchWindowSize() {
    global_signals.lock.lock();
    defer global_signals.lock.unlock();
    if (global_signals.window.was_watched) return;
    global_signals.window.was_watched = true;
    global_signals.window.last_size = global_signals.window.querySize();
}
