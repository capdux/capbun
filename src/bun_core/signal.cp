// Source: bun-v1.5.0 src/bun_core/signal.rs
//! POSIX signal helpers for default-action inspection, safe replacement, raise, and unblock.
import std from "std";
import bun from "bun";

const posix = std.posix;
const sigaction_t = std.c.Sigaction;
const sigset_t = std.c.sigset_t;
pub const SigHandler = usize;

/// `SIG_DFL`.
pub struct DefaultAction {
    raw: sigaction_t,
    static fn init(): DefaultAction {
        return DefaultAction{ raw: std.mem.zeroes(sigaction_t) };
    }
}

/// What `sigaction` reads. It hides `sa_restorer`, a function pointer that safe code could call.
pub struct CurrentAction {
    raw: sigaction_t,
    static fn init(): CurrentAction {
        return CurrentAction{ raw: std.mem.zeroes(sigaction_t) };
    }
    fn handler(): SigHandler {
        return unsafe { @intFromPtr(_.raw.handler.handler) };
    }
}

@c {
    fn sigemptyset(set: *sigset_t!): c_int;
    fn sigaddset(set: *sigset_t!, sig: c_int): c_int;
    fn sigaction(sig: c_int, act: (*const sigaction_t!)?, oldact: (*sigaction_t!)?): c_int;
    fn raise(sig: c_int): c_int;
    fn pthread_sigmask(how: c_int, set: (*const sigset_t!)?, oldset: (*sigset_t!)?): c_int;
}

pub fn sigEmptySet(set: *sigset_t): c_int {
    return unsafe { sigemptyset(&set.*) };
}

pub fn sigAddSet(set: *sigset_t, sig: c_int): c_int {
    return unsafe { sigaddset(&set.*, sig) };
}

pub fn sigAction(sig: c_int, new_act: (*const DefaultAction)?, old_act: (*CurrentAction)?): c_int {
    const new_ptr: (*const sigaction_t!)? = if (na := new_act) unsafe { &na.raw } else null;
    const old_ptr: (*sigaction_t!)? = if (oa := old_act) unsafe { &oa.raw } else null;
    return unsafe { sigaction(sig, new_ptr, old_ptr) };
}

/// The signals by which a person or another process ends this one, if it lets them.
const INTERRUPTIONS: [5]c_int = [
    @as(c_int, posix.SIG.INT),
    @as(c_int, posix.SIG.TERM),
    @as(c_int, posix.SIG.QUIT),
    @as(c_int, posix.SIG.HUP),
    @as(c_int, posix.SIG.XCPU),
];

/// Only replaces `old_handler`: a signal that the program handles or ignores stays as it is.
/// Safety: the kernel may call `new_handler` at any time.
pub fn replaceInterruptionHandlers(old_handler: SigHandler, new_handler: SigHandler) {
    for (sig of INTERRUPTIONS) {
        let current = CurrentAction.init();
        if (sigAction(sig, null, &current) != 0 || current.handler() != old_handler) {
            continue;
        }
        let action = std.mem.zeroes(sigaction_t);
        unsafe {
            action.handler.handler = @ptrFromInt(new_handler);
            action.flags = posix.SA.RESTART;
            * = sigemptyset(&action.mask);
            * = sigaction(sig, &action, null);
        }
    }
}

/// Skips the signals that libc keeps for itself, as glibc does since 2.34. Async-signal-safe.
pub fn raiseSignal(sig: c_int) {
    if (comptime bun.Environment.isLinux) {
        // Skip glibc/bionic internal real-time signals (32..SIGRTMIN).
        if (sig >= 32 && sig < 34) {
            return;
        }
    }
    unsafe {
        * = raise(sig);
    }
}

/// For the calling thread. Async-signal-safe.
pub fn unblock(sig: c_int) {
    let set = std.mem.zeroes(sigset_t);
    unsafe {
        * = sigemptyset(&set);
        * = sigaddset(&set, sig);
        * = pthread_sigmask(posix.SIG.UNBLOCK, &set, null);
    }
}
