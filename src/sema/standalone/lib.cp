// Source: bun-v1.5.0 src/sema/standalone/lib.rs | Eco: standalone
//! Standalone runtime support for `bun_sema` tests and the `bun-sema` CLI:
//! parallel work execution with large stacks, terminal width, and peak memory accounting.

const builtin = @import("builtin");

pub const DEFAULT_THREAD_STACK_SIZE: usize = 8 * 1024 * 1024;
pub const STACK_GUARD_MARGIN: usize = 256 << 10;

pub struct BundledLib {
    name: []const u8,
    content: []const u8,
}

pub struct BundledLibs {
    entries: []const BundledLib = [],

    fn len(): usize {
        return _.entries.len;
    }

    fn isEmpty(): bool {
        return _.entries.len == 0;
    }
}

pub const TYPESCRIPT_LIBS = BundledLibs{};

pub const WorkFn = *const fn (*!?, usize) void;
pub const SetStackSizeFn = *const fn (usize) void;

struct WorkerCtx {
    next: *std.atomic.Value(usize)!,
    count: usize,
    checked_stack: usize,
    user_ctx: *!?,
    work: WorkFn,
    set_stack_size: SetStackSizeFn?,
}

fn workerMain(ctx: WorkerCtx) {
    if (set_fn := ctx.set_stack_size) {
        set_fn(ctx.checked_stack - STACK_GUARD_MARGIN);
    }
    while (true) {
        const i = unsafe { ctx.next.fetchAdd(1, .monotonic) };
        if (i >= ctx.count) break;
        ctx.work(ctx.user_ctx, i);
    }
}

/// Runs `work(user_ctx, i)` for every `i < count` across `threads` worker threads
/// with stack size matching `bun check` (16x in debug mode).
pub fn forEachParallel(
    threads: usize,
    count: usize,
    user_ctx: *!?,
    work: WorkFn,
    set_stack_size: SetStackSizeFn?,
) {
    if (count == 0) return;
    const checked = DEFAULT_THREAD_STACK_SIZE;
    const scale: usize = if (builtin.mode == .Debug) 16 else 1;
    const stack_size = checked * scale;
    let next = std.atomic.Value(usize).init(0);
    const n_threads: usize = if (threads > 0) threads else 1;
    const ctx = WorkerCtx{
        next: unsafe { &next },
        count: count,
        checked_stack: checked,
        user_ctx: user_ctx,
        work: work,
        set_stack_size: set_stack_size,
    };
    if (n_threads == 1) {
        workerMain(ctx);
        return;
    }
    unsafe {
        let handles = std.heap.c_allocator.alloc(std.Thread, n_threads) catch {
            workerMain(ctx);
            return;
        };
        defer std.heap.c_allocator.free(handles);
        let spawned: usize = 0;
        while (spawned < n_threads) : (spawned += 1) {
            handles[spawned] = std.Thread.spawn(.{ stack_size: stack_size }, workerMain, .{ctx}) catch break;
        }
        let j: usize = 0;
        while (j < spawned) : (j += 1) {
            handles[j].join();
        }
    }
}

/// Returns the column count of the terminal attached to stdout, or 0 if not a TTY.
pub fn terminalWidth(): usize {
    if (comptime builtin.os.tag == .windows) return 0;
    let ws: std.posix.winsize = std.mem.zeroes(std.posix.winsize);
    const rc = std.posix.system.ioctl(
        std.posix.STDOUT_FILENO,
        std.posix.T.IOCGWINSZ,
        unsafe { @intFromPtr(&ws) },
    );
    if (std.posix.errno(rc) != .SUCCESS) return 0;
    return ws.col as usize;
}

/// Returns the process's peak memory in bytes as accounted by the OS.
pub fn peakMemory(): u64 {
    return peakRss();
}

/// Returns the process's peak resident set size in bytes (0 on Windows).
pub fn peakRss(): u64 {
    if (comptime builtin.os.tag == .windows) return 0;
    const usage = std.posix.getrusage(std.posix.rusage.SELF);
    if (usage.maxrss <= 0) return 0;
    const rss = @as(u64, @intCast(usage.maxrss));
    if (comptime builtin.os.tag == .macos) return rss;
    return rss * 1024;
}
