// Source: bun-v1.5.0 src/sys/close_on_fork.rs
//! Linux and FreeBSD don't start a file that is open for writing anywhere (`ETXTBSY`), and `O_CLOEXEC` closes a child's copies of
//! this process's descriptors at the end of its exec, after the parent of a `vfork` child continues. So an executable is written
//! through a `File` of this module: once it is dropped, no child has a copy either.
import std from "std";
import bun from "bun";

const Maybe = bun.sys.Maybe;
type PendingForkPtr = *const PendingFork!;
type FdList = std.array_list.Managed(c_int);
type ForkList = std.array_list.Managed(PendingForkPtr);

/// Shared with a `vfork` child so it can close tracked descriptors before `exec`.
@c pub struct PendingFork {
    fds: (*const c_int!)?,
    fd_count: usize,
    /// Set by a `vfork` child, which shares this memory until its exec. Otherwise set once it has been started.
    has_closed_fds: std.atomic.Value(bool),
}

struct StateLockGuard { lock: *bun.Mutex!, ~init() { _.lock.unlock(); } }

let state_lock: bun.Mutex = .{};
let tracked_fds: FdList = FdList.init(bun.default_allocator);
let pending_forks: ForkList = ForkList.init(bun.default_allocator);

fn lockState(): StateLockGuard {
    state_lock.lock();
    return StateLockGuard{ lock: unsafe { &state_lock } };
}

fn retainNot(comptime T: type, list: *std.array_list.Managed(T), target: T) {
    let i: usize = 0;
    while (i < list.items.len) {
        if (list.items[i] == target) { * = list.orderedRemove(i); } else { i += 1; }
    }
}

/// Registers a `PendingFork` for the duration of `spawn_fn(ctx, pending_fork)`.
pub fn withPendingFork(comptime R: type, ctx: auto, comptime spawn_fn: fn (@TypeOf(ctx), PendingForkPtr) R): R {
    let pending_fork = PendingFork{ fds: null, fd_count: 0, has_closed_fds: std.atomic.Value(bool).init(false) };
    const pointer: PendingForkPtr = unsafe { &pending_fork };
    {
        const guard = lockState();
        * = guard;
        // `fds` doesn't change before the child has closed them.
        pending_fork.fds = if (tracked_fds.items.len > 0) tracked_fds.items.ptr else null;
        pending_fork.fd_count = tracked_fds.items.len;
        bun.handleOom(pending_forks.append(pointer));
    }
    const result = spawn_fn(ctx, pointer);
    pending_fork.has_closed_fds.store(true, .release);
    {
        const guard = lockState();
        * = guard;
        retainNot(PendingForkPtr, &pending_forks, pointer);
    }
    return result;
}

fn waitForPendingForks() {
    while (true) {
        let all_closed = true;
        for (pf of pending_forks.items) {
            // SAFETY: `pf` is listed, so `withPendingFork` hasn't returned.
            if (!pf.has_closed_fds.load(.acquire)) {
                all_closed = false;
                break;
            }
        }
        if (all_closed) break;
        std.Thread.yield() catch {};
    }
}

/// File descriptor tracked against concurrent `vfork` children to prevent `ETXTBSY`.
pub struct File {
    fd: bun.FD,
    active: bool = true,

    static fn openat(directory: bun.FD, path: [:0]const u8, flags: i32, mode: bun.Mode): Maybe(File) {
        const guard = lockState();
        * = guard;
        waitForPendingForks();
        const fd = switch (bun.sys.openat(directory, path, flags, mode)) {
            .result opened => opened,
            .err e => return .initErr(e),
        };
        bun.handleOom(tracked_fds.append(@intCast(fd.native())));
        return .initResult(File{ fd: fd });
    }

    fn borrow(): bun.sys.File { return bun.sys.File{ handle: _.fd }; }

    ~init() {
        if (!_.active) return;
        _.active = false;
        const guard = lockState();
        * = guard;
        waitForPendingForks();
        _.fd.close();
        retainNot(c_int, &tracked_fds, @intCast(_.fd.native()));
    }
}
