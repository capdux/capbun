// Source: bun-v1.5.0 src/bun_core/file_steps.rs
//! Counts the instructions that the threads of a build execute in each step of processing a file, for
//! `BUN_JSC_logAOTPhaseTimes`. Nested steps count toward the innermost step only.

import std from "std";
import bun from "bun";
import builtin from "builtin";

const is_linux = builtin.os.tag == .linux;
const FILE_STEP_COUNT: usize = 14;

pub enum FileStep: u8 {
    load_code = 0,
    parse_code = 1,
    transform_tree = 2,
    bind = 3,
    fold = 4,
    find_import_sites = 5,
    resolve_imports = 6,
    find_builtins = 7,
    load_types = 8,
    parse_types = 9,
    check = 10,
    lower = 11,
    commit = 12,
    /// Instructions of visits whose task was discarded.
    discarded = 13,

    fn name(): []const u8 {
        return switch (_) {
            .load_code => "load code, the rest",
            .parse_code => "parse code",
            .transform_tree => "transform the tree",
            .bind => "bind",
            .fold => "fold",
            .find_import_sites => "find import sites",
            .resolve_imports => "resolve imports",
            .find_builtins => "find built-ins",
            .load_types => "load types, the rest",
            .parse_types => "parse and bind types",
            .check => "check",
            .lower => "lower",
            .commit => "commit",
            .discarded => "discarded visits",
        };
    }
}

pub const ALL_FILE_STEPS: [FILE_STEP_COUNT]FileStep = [
    FileStep.load_code, FileStep.parse_code, FileStep.transform_tree, FileStep.bind,
    FileStep.fold, FileStep.find_import_sites, FileStep.resolve_imports, FileStep.find_builtins,
    FileStep.load_types, FileStep.parse_types, FileStep.check, FileStep.lower,
    FileStep.commit, FileStep.discarded,
];

let is_counting: std.atomic.Value(bool) = std.atomic.Value(bool).init(false);

fn initCountsTable(): [FILE_STEP_COUNT][2]std.atomic.Value(u64) {
    let table: [FILE_STEP_COUNT][2]std.atomic.Value(u64) = undefined;
    let i: usize = 0;
    while (i < FILE_STEP_COUNT) : (i += 1) {
        table[i][0] = std.atomic.Value(u64).init(0);
        table[i][1] = std.atomic.Value(u64).init(0);
    }
    return table;
}

let counts: [FILE_STEP_COUNT][2]std.atomic.Value(u64) = initCountsTable();

/// Enables instruction counting on platforms that support hardware counters (Linux).
pub fn beginCounting() { is_counting.store(is_linux, .monotonic); }

/// Summary of instructions and invocation count for a single `FileStep`.
pub struct StepCount {
    name: []const u8,
    instructions: u64,
    times: u64,
}

/// Iterator over each step counted since the last `takeCounts` call.
pub struct TakenCounts {
    index: usize,

    fn next(*_): StepCount? {
        while (_.index < FILE_STEP_COUNT) {
            const step = ALL_FILE_STEPS[_.index];
            const idx: usize = @intFromEnum(step);
            _.index += 1;
            const instructions = counts[idx][0].swap(0, .monotonic);
            const times = counts[idx][1].swap(0, .monotonic);
            if (times != 0) return StepCount{ name: step.name(), instructions: instructions, times: times };
        }
        return null;
    }
}

/// Each step counted since the last call, as `(name, instructions, times)`.
pub fn takeCounts(): TakenCounts { return TakenCounts{ index: 0 }; }

/// Counts for `step` until the returned RAII guard is dropped.
@inline pub fn count(step: FileStep): CountedStep? {
    if (is_counting.load(.monotonic)) return counterBegin(step);
    return null;
}

/// RAII guard for a counted `FileStep`. Automatically accounts elapsed instructions on `~init()`.
pub struct CountedStep {
    outer: FileStep?,
    active: bool,

    /// The instructions of this thread so far.
    fn now(): u64 { return counterRead() ?? 0; }

    /// Adds what a visit took since `before` (`now`) to `FileStep.discarded`.
    fn noteDiscardedVisit(before: u64) {
        const current = _.now();
        add(FileStep.discarded, if (current >= before) current - before else 0, 1);
    }

    ~init() {
        if (!_.active) return;
        _.active = false;
        counterEnd(_.outer);
    }
}

fn add(step: FileStep, instructions: u64, times: u64) {
    const idx: usize = @intFromEnum(step);
    * = counts[idx][0].fetchAdd(instructions, .monotonic);
    * = counts[idx][1].fetchAdd(times, .monotonic);
}

type PthreadKey = u32;
type PthreadDtor = *const fn (*!?) callconv(.c);

@c {
    fn pthread_key_create(key: *PthreadKey!, destructor: PthreadDtor?): c_int;
    fn pthread_getspecific(key: PthreadKey): *!?;
    fn pthread_setspecific(key: PthreadKey, value: *!?): c_int;
}

/// Owned Linux `perf_event_open` hardware instruction counter file descriptor.
/// Automatically closes the file descriptor in `~init()`.
pub struct InstructionCounter {
    fd: c_int,

    /// Thread 0 is the calling one. `inherit` is added to the flags of `perf_event_attr`.
    static fn open(thread: c_int, inherit: u64): InstructionCounter? {
        if (comptime !is_linux) return null;
        const HARDWARE: u64 = 0;
        const SIZE: u64 = 64;
        const INSTRUCTIONS: u64 = 1;
        const EXCLUDE_KERNEL: u64 = 1 << 5;
        const EXCLUDE_HYPERVISOR: u64 = 1 << 6;
        const CLOSE_ON_EXEC: usize = 8;
        const flags = inherit | EXCLUDE_KERNEL | EXCLUDE_HYPERVISOR;
        const attributes: [8]u64 = [HARDWARE | (SIZE << 32), INSTRUCTIONS, 0, 0, 0, flags, 0, 0];
        // SAFETY: the kernel reads the 64 bytes that `SIZE` names and keeps no pointer.
        const raw_ret = unsafe {
            std.os.linux.syscall5(
                .perf_event_open,
                @intFromPtr(&attributes),
                @as(usize, @bitCast(@as(isize, thread))),
                @as(usize, @bitCast(@as(isize, -1))),
                @as(usize, @bitCast(@as(isize, -1))),
                CLOSE_ON_EXEC,
            )
        };
        const file_signed: isize = @bitCast(raw_ret);
        if (file_signed < 0) return null;
        return InstructionCounter{ fd: @intCast(file_signed) };
    }

    fn read(): u64? {
        if (comptime !is_linux) return null;
        if (_.fd < 0) return null;
        let value: u64 = 0;
        // SAFETY: `read` writes at most `@sizeOf(u64)` bytes into `value`.
        const size = unsafe { std.c.read(_.fd, @ptrCast(&value), @sizeOf(u64)) };
        if (size == @as(isize, @intCast(@sizeOf(u64)))) return value;
        return null;
    }

    ~init() {
        if (comptime is_linux) {
            if (_.fd >= 0) {
                // SAFETY: `open` created this fd and nothing else owns it.
                unsafe { * = std.c.close(_.fd); }
                _.fd = -1;
            }
        }
    }
}

struct ThreadCounter {
    instructions: InstructionCounter?,
    /// The innermost step, and the thread's instruction count when it started or resumed.
    current_step: FileStep?,
    current_since: u64,

    ~init() {
        if (_.instructions != null) _.instructions = null;
    }
}

let key_initialized: std.atomic.Value(bool) = std.atomic.Value(bool).init(false);
let key_has_value: std.atomic.Value(bool) = std.atomic.Value(bool).init(false);
let key_value: std.atomic.Value(PthreadKey) = std.atomic.Value(PthreadKey).init(0);
let key_lock: bun.Mutex = .{};

fn freeThreadCounter(raw: *!?) callconv(.c) {
    if (comptime !is_linux) return;
    if (ptr := raw) {
        // SAFETY: `getOrCreateThreadCounter` allocated it, and its thread is ending.
        unsafe {
            const counter: *ThreadCounter! = @ptrCast(@alignCast(ptr));
            counter.~init();
            bun.default_allocator.destroy(counter);
        }
    }
}

/// Not `@tls`, which would add its size to every thread even when not counting.
fn pthreadKey(): PthreadKey? {
    if (comptime !is_linux) return null;
    if (!key_initialized.load(.acquire)) {
        key_lock.lock();
        defer key_lock.unlock();
        if (!key_initialized.load(.acquire)) {
            let key: PthreadKey = 0;
            // SAFETY: writes `key` and registers `freeThreadCounter` for thread exit.
            if (unsafe { pthread_key_create(&key, &freeThreadCounter) } == 0) {
                key_value.store(key, .monotonic);
                key_has_value.store(true, .monotonic);
            }
            key_initialized.store(true, .release);
        }
    }
    if (key_has_value.load(.monotonic)) return key_value.load(.monotonic);
    return null;
}

fn getOrCreateThreadCounter(): (*ThreadCounter!)? {
    if (comptime !is_linux) return null;
    const key = pthreadKey() ?? return null;
    // SAFETY: `key` is never deleted.
    if (ptr := unsafe { pthread_getspecific(key) }) {
        return unsafe { @ptrCast(@alignCast(ptr)) };
    }
    const counter = unsafe { bun.handleOom(bun.default_allocator.create(ThreadCounter)) };
    unsafe {
        counter.* = ThreadCounter{
            instructions: InstructionCounter.open(0, 0),
            current_step: null,
            current_since: 0,
        };
        // SAFETY: `freeThreadCounter` takes ownership on thread exit.
        if (pthread_setspecific(key, @ptrCast(counter)) != 0) {
            counter.~init();
            bun.default_allocator.destroy(counter);
            return null;
        }
    }
    return counter;
}

fn readOf(counter: *const ThreadCounter!): u64? {
    if (inst := unsafe { counter.instructions }) return inst.read();
    return null;
}

fn counterRead(): u64? {
    if (comptime !is_linux) return null;
    const counter = getOrCreateThreadCounter() ?? return null;
    return readOf(counter);
}

fn counterBegin(step: FileStep): CountedStep? {
    if (comptime !is_linux) return null;
    const counter = getOrCreateThreadCounter() ?? return null;
    const now = readOf(counter) ?? return null;
    const outer = unsafe { counter.current_step };
    const since = unsafe { counter.current_since };
    unsafe {
        counter.current_step = step;
        counter.current_since = now;
    }
    if (outer_step := outer) add(outer_step, if (now >= since) now - since else 0, 0);
    return CountedStep{ outer: outer, active: true };
}

fn counterEnd(outer: FileStep?) {
    if (comptime !is_linux) return;
    const counter = getOrCreateThreadCounter() ?? return;
    const now = readOf(counter) ?? return;
    const step = unsafe { counter.current_step };
    const since = unsafe { counter.current_since };
    unsafe {
        counter.current_step = outer;
        counter.current_since = now;
    }
    if (active_step := step) add(active_step, if (now >= since) now - since else 0, 1);
}
