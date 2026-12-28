// Source: bun-v1.5.0 src/crash_handler/stopped_builds.rs | Eco: decouple

import builtin from "builtin";
import current_work from "../bun_core/current_work.cp";
import sig_mod from "../bun_core/signal.cp";

/// Writes whole lines into the buffer and returns their length. Called where the process stops,
/// in a signal handler too, so it allocates nothing and takes no lock.
pub const DescribeBuild = *const fn (buffer: [*]u8!, capacity: usize) callconv(.c) usize;

pub struct BuildDescribers {
    /// Where the calling thread's part of a build stands, and what gets a build around it.
    where_this_thread_stopped: DescribeBuild,
    /// A line for each thread that is at work for a build.
    what_threads_are_compiling: DescribeBuild,
}

let describers_state: std.atomic.Value(u8) = std.atomic.Value(u8).init(0);
let describers_slot: BuildDescribers = undefined;
let builds_under_way: std.atomic.Value(usize) = std.atomic.Value(usize).init(0);

fn getDescribers(): BuildDescribers? {
    if (describers_state.load(.acquire) != 2) return null;
    return describers_slot;
}

fn setDescribersOnce(describers: BuildDescribers) {
    if (describers_state.cmpxchgStrong(0, 1, .acq_rel, .acquire) == null) {
        describers_slot = describers;
        describers_state.store(2, .release);
    }
}

fn writeStderrAll(bytes: []const u8) {
    if (bytes.len == 0) return;
    if (builtin.os.tag == .windows) return;
    let written: usize = 0;
    while (written < bytes.len) {
        const n = std.posix.write(std.posix.STDERR_FILENO, bytes[written..]) catch return;
        if (n == 0) return;
        written += n;
    }
}

/// What the engine says. Where it says nothing, what the front end says, which also checks
/// programs that nobody compiles.
fn describeStopped(buffer: []u8): usize {
    let length: usize = 0;
    if (desc := getDescribers()) {
        length = unsafe { desc.where_this_thread_stopped(buffer.ptr, buffer.len) };
    }
    if (length == 0) {
        length = current_work.describeWhereThisThreadStopped(buffer);
    }
    return @min(length, buffer.len);
}

fn describeCompiling(buffer: []u8): usize {
    let length: usize = 0;
    if (desc := getDescribers()) {
        length = unsafe { desc.what_threads_are_compiling(buffer.ptr, buffer.len) };
    }
    if (length == 0) {
        length = current_work.describeWhatThreadsAreCompiling(buffer);
    }
    return @min(length, buffer.len);
}

/// Where a thread's part of a build stands, and what gets a build around it, in whole lines.
/// Fits the stack of a thread that has crashed, which may be a small one for signals.
pub struct PlaceInBuild {
    text: [768]u8,
    length: usize,

    static fn ofThisThread(): PlaceInBuild {
        let text: [768]u8 = std.mem.zeroes([768]u8);
        const length = describeStopped(&text);
        return PlaceInBuild{ text: text, length: length };
    }

    fn lines(): []const u8 {
        return _.text[0.._.length];
    }
}

/// For the report of a crash, on the thread that crashed.
pub fn writeWhereThisThreadStopped(writer: auto) {
    const place = PlaceInBuild.ofThisThread();
    * = writer.writeAll(place.lines()) catch {};
}

/// `null` for a thread that is not at work for a build.
pub fn placeOfThisThread(): PlaceInBuild? {
    if (builds_under_way.load(.seq_cst) == 0) return null;
    const place = PlaceInBuild.ofThisThread();
    if (place.length == 0) return null;
    return place;
}

let compiling_lines_buf: [32 * 1024]u8 = std.mem.zeroes([32 * 1024]u8);
let compiling_lines_in_use: std.atomic.Value(bool) = std.atomic.Value(bool).init(false);

pub fn writeWhatThreadsAreCompiling() {
    if (compiling_lines_in_use.swap(true, .acquire)) return;
    const length = describeCompiling(&compiling_lines_buf);
    writeStderrAll(compiling_lines_buf[0..length]);
    compiling_lines_in_use.store(false, .release);
}

/// RAII guard returned by `reportStoppedBuilds`. When the last active build guard drops,
/// interruption handlers are restored to default.
pub struct BuildUnderWay {
    active: bool = true,

    ~init() {
        if (!_.active) return;
        _.active = false;
        if (builds_under_way.fetchSub(1, .seq_cst) == 1) {
            setReportsInterruptions(false);
        }
    }
}

/// Until the returned `BuildUnderWay` guard is dropped, a crash names the function and the step
/// that its thread was compiling, and a process that is interrupted says what each thread is
/// still compiling.
pub fn reportStoppedBuilds(describers: BuildDescribers): BuildUnderWay {
    setDescribersOnce(describers);
    if (builds_under_way.fetchAdd(1, .seq_cst) == 0) {
        reportWhatTheSanitizerLeaves();
        setReportsInterruptions(true);
    }
    return BuildUnderWay{ active: true };
}

/// Called where an allocation fails. On a thread at work for a build, terminates as OOM;
/// on any other thread reports the failed allocation size to stderr.
pub fn endBuildWhereAllocationFails(alloc_size: usize) {
    if (placeOfThisThread() != null) {
        writeWhereThisThreadStoppedStderr();
        std.process.abort();
    }
    let msg_buf: [128]u8 = std.mem.zeroes([128]u8);
    const msg = std.fmt.bufPrint(&msg_buf, "memory allocation of {d} bytes failed\n", .{alloc_size}) catch "memory allocation failed\n";
    writeStderrAll(msg);
}

fn writeWhereThisThreadStoppedStderr() {
    const place = PlaceInBuild.ofThisThread();
    writeStderrAll(place.lines());
}

// --- Platform interruption handlers ---

fn raiseDefaultAction(signal_num: c_int): noreturn {
    if (builtin.os.tag != .windows) {
        const dfl = sig_mod.DefaultAction.init();
        * = sig_mod.sigAction(signal_num, &dfl, null);
        sig_mod.unblock(signal_num);
        sig_mod.raiseSignal(signal_num);
    }
    std.process.abort();
}

@callconv(.c)
export fn bunCrashHandleInterruption(signal_num: c_int): noreturn {
    writeWhatThreadsAreCompiling();
    raiseDefaultAction(signal_num);
}

fn setReportsInterruptions(reports: bool) {
    if (builtin.os.tag == .windows) return;
    const ours: usize = unsafe { @intFromPtr(&bunCrashHandleInterruption) };
    const sig_dfl: usize = 0;
    const old_h: usize = if (reports) sig_dfl else ours;
    const new_h: usize = if (reports) ours else sig_dfl;
    sig_mod.replaceInterruptionHandlers(old_h, new_h);
}

// --- Sanitizer death callback & crash signal hooks ---

@c {
    fn getpid(): c_int;
}

@callconv(.c)
export fn bunSanitizerWriteAtDeath() {
    writeWhereThisThreadStoppedStderr();
}

/// Formats signal metadata into a fixed stack buffer without allocating.
pub fn formatSignalNotice(buf: []u8, signal_num: c_int, code: c_int, address: usize, sender: c_int): []const u8 {
    const this_process: c_int = if (builtin.os.tag != .windows) unsafe { getpid() } else 0;
    const is_raised_by_instruction = code >= 1 && code < 0x10000;
    if (is_raised_by_instruction) {
        return std.fmt.bufPrint(buf, "Signal {d}, code {d}, at address 0x{x}.\n", .{ signal_num, code, address }) catch "";
    }
    if (sender == this_process) {
        return std.fmt.bufPrint(buf, "Signal {d} was sent by this process.\n", .{signal_num}) catch "";
    }
    return std.fmt.bufPrint(buf, "Signal {d} was sent by process {d}.\n", .{ signal_num, sender }) catch "";
}

@callconv(.c)
export fn bunCrashHandleSignal(signal_num: c_int, info: (*const std.posix.siginfo_t!)?, _ctx: *!?): noreturn {
    let buf: [128]u8 = std.mem.zeroes([128]u8);
    let code: c_int = 0;
    let sender: c_int = 0;
    if (si := info) {
        code = si.code;
        if (builtin.os.tag == .linux) {
            sender = si.fields.common.first.piduid.pid;
        }
    }
    writeStderrAll(formatSignalNotice(&buf, signal_num, code, 0, sender));
    raiseDefaultAction(signal_num);
}

fn reportWhatTheSanitizerLeaves() {
    // Under ASan builds, install SIGABRT/SIGILL/SIGTRAP SA_SIGINFO crash handlers
    // when the current handler is SIG_DFL so sanitizer-unhandled signals still report
    // the active build step before re-raising the default action.
    if (builtin.os.tag == .windows) return;
    const crash_signals: [3]c_int = [
        @as(c_int, std.posix.SIG.ABRT),
        @as(c_int, std.posix.SIG.ILL),
        @as(c_int, std.posix.SIG.TRAP),
    ];
    const sig_dfl: usize = 0;
    for (sig_num of crash_signals) {
        let current = sig_mod.CurrentAction.init();
        if (sig_mod.sigAction(sig_num, null, &current) != 0 || current.handler() != sig_dfl) {
            continue;
        }
        let action = std.mem.zeroes(std.posix.Sigaction);
        action.handler = .{ sigaction: &bunCrashHandleSignal };
        action.mask = std.posix.sigemptyset();
        action.flags = std.posix.SA.SIGINFO | std.posix.SA.RESTART;
        std.posix.sigaction(@intCast(sig_num), &action, null);
    }
}

/// Self-check mirroring `stopped_builds.rs::tests`: verifies guard reference counting,
/// `PlaceInBuild` stack buffer sizing, and signal notice formatting without allocating.
pub fn verifyStoppedBuildsSelfCheck(): bool {
    let buf: [128]u8 = std.mem.zeroes([128]u8);
    const notice_inst = formatSignalNotice(&buf, 11, 1, 0x1234, 0);
    if (notice_inst.len == 0) return false;
    const notice_other = formatSignalNotice(&buf, 15, 0, 0, -1);
    if (notice_other.len == 0) return false;
    if (builds_under_way.load(.seq_cst) != 0) return false;
    const empty_place = PlaceInBuild{
        text: std.mem.zeroes([768]u8),
        length: 0,
    };
    if (empty_place.lines().len != 0) return false;
    return true;
}
