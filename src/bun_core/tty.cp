// Source: bun-v1.5.0 src/bun_core/tty.rs | Eco: standalone

import builtin from "builtin";

/// Terminal size as reported by the tty (`struct winsize` on POSIX).
@c pub struct Winsize {
    row: u16 = 0;
    col: u16 = 0;
    xpixel: u16 = 0;
    ypixel: u16 = 0;
}

pub enum Mode: c_int { normal = 0, raw = 1, io = 2 }
pub enum SetAttrWhen: c_int { drain = 1, now = 0 }

const TermiosStorage = if (builtin.os.tag != .windows) std.posix.termios else u8;

/// Per-handle raw-mode state (libuv's `uv_tty_t` fields): the mode this handle
/// last applied plus the termios it captured when leaving `Mode.normal`.
@c pub struct State {
    mode: c_int = 0;
    orig_termios: TermiosStorage = std.mem.zeroes(TermiosStorage);

    static fn init(): State {
        return std.mem.zeroes(State);
    }

    fn setMode(*_, fd: c_int, mode: Mode, when: SetAttrWhen): c_int {
        if (comptime builtin.os.tag != .windows) {
            return setModeWithSnapshot(fd, mode, when, unsafe { &_.mode }, unsafe { &_.orig_termios });
        }
        return setModeWhen(fd, mode, when);
    }
}

/// RAII guard: sets `fd` to `Mode.raw` on construction and restores `Mode.normal` on drop.
pub struct RawModeGuard {
    fd: c_int;
    state: State;

    static fn init(fd: c_int): RawModeGuard {
        let st = State.init();
        * = st.setMode(fd, .raw, .drain);
        return RawModeGuard{ fd: fd, state: st };
    }

    ~init() {
        * = _.state.setMode(_.fd, .normal, .drain);
    }
}

pub fn setMode(fd: c_int, mode: Mode): c_int { return setModeWhen(fd, mode, .drain); }
pub fn setModeWhen(fd: c_int, mode: Mode, when: SetAttrWhen): c_int {
    unsafe { return Bun__ttySetMode(fd, @intFromEnum(mode), @intFromEnum(when)); }
}
pub fn setModeWithSnapshot(fd: c_int, mode: Mode, when: SetAttrWhen, current_mode: *i32!, orig_termios: *!): c_int {
    unsafe { return Bun__ttySetModeWithSnapshot(fd, @intFromEnum(mode), @intFromEnum(when), current_mode, orig_termios); }
}
extern fn Bun__ttySetMode(fd: c_int, mode: c_int, drain: c_int): c_int;
extern fn Bun__ttySetModeWithSnapshot(fd: c_int, mode: c_int, drain: c_int, current_mode: *i32!, orig_termios: *!): c_int;
