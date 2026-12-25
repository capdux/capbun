// Source: bun-v1.5.0 src/bun_core/current_work.rs
//! Which file each thread that loads, checks or lowers a program is at, for whoever says where that work has stopped or
//! what it is still busy with. Only its thread writes a record. Any thread reads it at any moment, a signal handler too.

import std from "std";
import bun from "bun";
import builtin from "builtin";

const is_unix = builtin.os.tag != .windows && builtin.os.tag != .wasi;

/// By the names that an internal error of a build has for them.
pub enum Step: u8 {
    load = 1,
    bind_modules = 2,
    check = 3,
    lower = 4,
    link_and_emit = 5,

    static fn fromRaw(raw: u8): Step? {
        return switch (raw) {
            1 => Step.load,
            2 => Step.bind_modules,
            3 => Step.check,
            4 => Step.lower,
            5 => Step.link_and_emit,
            else => null,
        };
    }

    fn name(): []const u8 {
        return switch (_) {
            .load => "Load",
            .bind_modules => "BindModules",
            .check => "Check",
            .lower => "Lower",
            .link_and_emit => "LinkAndEmit",
        };
    }
}

const RECORDS: usize = 256;
const LONGEST_PATH: usize = 200;

/// Snapshot of a thread's active build step and file path.
pub struct WorkEntry {
    step: Step,
    path: []const u8,
    started_at: u64,
}

/// Saved previous state for nested `workingOn` guards.
struct SavedWork {
    step: Step,
    path_ptr: [*]const u8!,
    path_len: usize,
    started_at: u64,
}

/// Cache-line-aligned per-thread progress record.
/// Only the owning thread writes `step`, `path_length`, `started_at`, and `path`;
/// any thread or signal handler may read them atomically without locks.
struct Record {
    is_taken: std.atomic.Value(bool) align(128),
    /// 0: the thread is at no file.
    step: std.atomic.Value(u8),
    path_length: std.atomic.Value(u8),
    started_at: std.atomic.Value(u64),
    /// The end of the path where it is longer than `LONGEST_PATH`.
    path: [LONGEST_PATH]std.atomic.Value(u8),

    static fn init(): Record {
        let p: [LONGEST_PATH]std.atomic.Value(u8) = undefined;
        let i: usize = 0;
        while (i < LONGEST_PATH) : (i += 1) p[i] = std.atomic.Value(u8).init(0);
        return Record{
            is_taken: std.atomic.Value(bool).init(false),
            step: std.atomic.Value(u8).init(0),
            path_length: std.atomic.Value(u8).init(0),
            started_at: std.atomic.Value(u64).init(0),
            path: p,
        };
    }

    fn clear(*_) { _.step.store(0, .monotonic); }

    fn set(*_, work: WorkEntry?) {
        _.step.store(0, .monotonic);
        if (entry := work) {
            const start = if (entry.path.len > LONGEST_PATH) entry.path.len - LONGEST_PATH else 0;
            const end = entry.path[start..];
            let i: usize = 0;
            while (i < end.len) : (i += 1) _.path[i].store(end[i], .monotonic);
            _.path_length.store(@intCast(end.len), .monotonic);
            _.started_at.store(entry.started_at, .monotonic);
            _.step.store(@intFromEnum(entry.step), .monotonic);
        }
    }
}

type OptRecordPtr = (*Record!)?;
type OptRecordsPtr = ([*]Record!)?;

/// Made when a thread first takes one. Never freed so signal handlers can read safely.
let all_records_ptr: std.atomic.Value(OptRecordsPtr) = std.atomic.Value(OptRecordsPtr).init(null);
let all_records_lock: bun.Mutex = .{};
/// The step that the build as a whole is at, and since when.
let step_of_build: std.atomic.Value(u8) = std.atomic.Value(u8).init(0);
let step_of_build_started_at: std.atomic.Value(u64) = std.atomic.Value(u64).init(0);
/// Monotonic start timestamp in nanoseconds (0 means uninitialized).
let start_time_ns: std.atomic.Value(i128) = std.atomic.Value(i128).init(0);

fn millisecondsNow(): u64 {
    const now = std.time.nanoTimestamp();
    let origin = start_time_ns.load(.acquire);
    if (origin == 0) {
        if (start_time_ns.cmpxchgStrong(0, now, .acq_rel, .acquire) == null) {
            origin = now;
        } else {
            origin = start_time_ns.load(.acquire);
        }
    }
    if (now <= origin) return 0;
    return @intCast(@divTrunc(now - origin, std.time.ns_per_ms));
}

fn getAllRecords(): []Record {
    if (existing := all_records_ptr.load(.acquire)) return unsafe { existing[0..RECORDS] };
    all_records_lock.lock();
    defer all_records_lock.unlock();
    if (existing := all_records_ptr.load(.acquire)) return unsafe { existing[0..RECORDS] };
    let allocated = unsafe { bun.handleOom(bun.default_allocator.alloc(Record, RECORDS)) };
    let i: usize = 0;
    while (i < RECORDS) : (i += 1) allocated[i] = Record.init();
    all_records_ptr.store(allocated.ptr, .release);
    return allocated;
}

fn getExistingRecords(): ([]const Record)? {
    if (existing := all_records_ptr.load(.acquire)) return unsafe { existing[0..RECORDS] };
    return null;
}

const SIGNAL_STACK_SIZE: usize = 512 * 1024;
const SS_DISABLE: c_int = 2;

@c {
    struct CStackT {
        ss_sp: *!?,
        ss_flags: c_int,
        ss_size: usize,
    }
    fn sigaltstack(ss: (*const CStackT!)?, old_ss: (*CStackT!)?): c_int;
    fn mmap(addr: *!?, length: usize, prot: c_int, flags: c_int, fd: c_int, offset: i64): *!?;
    fn munmap(addr: *!, length: usize): c_int;
}

/// A mapping for the one alternate signal stack of the thread that made it.
/// Owns the `mmap` allocation and unmaps it deterministically in `~init()`.
struct SignalStack {
    base: *!?,

    static fn init(ptr: *!): SignalStack { return SignalStack{ base: ptr }; }

    ~init() {
        if (comptime is_unix) {
            if (ptr := _.base) {
                const none = CStackT{ ss_sp: null, ss_flags: SS_DISABLE, ss_size: 0 };
                // SAFETY: the thread takes no signal on the mapping once disabled, and nobody else knows it.
                unsafe {
                    * = sigaltstack(&none, null);
                    * = munmap(ptr, SIGNAL_STACK_SIZE);
                }
                _.base = null;
            }
        }
    }
}

/// Per-thread lifecycle handle that owns the thread's alternate signal stack
/// and returns its `Record` slot on drop.
struct GivesRecordBack {
    signal_stack: SignalStack?,
    is_ending: bool,

    static fn init(): GivesRecordBack {
        return GivesRecordBack{ signal_stack: null, is_ending: false };
    }

    fn ensureSignalStack(*_) {
        if (comptime !is_unix) return;
        if (_.signal_stack != null) return;

        let current = CStackT{ ss_sp: null, ss_flags: 0, ss_size: 0 };
        // SAFETY: `current` is a valid out-pointer.
        const is_asked = unsafe { sigaltstack(null, &current) } == 0;
        if (!is_asked || (current.ss_flags & SS_DISABLE) == 0) return;

        const prot_rw: c_int = std.posix.PROT.READ | std.posix.PROT.WRITE;
        const map_priv_anon: c_int = @bitCast(std.posix.MAP{ .TYPE = .PRIVATE, .ANONYMOUS = true });
        // SAFETY: a private anonymous mapping owned exclusively by this thread.
        const raw_mem = unsafe { mmap(null, SIGNAL_STACK_SIZE, prot_rw, map_priv_anon, -1, 0) };
        const mem_ptr = raw_mem ?? return;
        if (unsafe { @intFromPtr(mem_ptr) } == std.math.maxInt(usize)) return;

        let owned_stack = SignalStack.init(mem_ptr);
        const stack = CStackT{ ss_sp: mem_ptr, ss_flags: 0, ss_size: SIGNAL_STACK_SIZE };
        // SAFETY: `mem_ptr` is not unmapped before the thread stops using it.
        if (unsafe { sigaltstack(&stack, null) } == 0) {
            _.signal_stack = move owned_stack;
        }
    }

    ~init() {
        _.is_ending = true;
        if (rec := tls_record) {
            tls_record = null;
            unsafe {
                rec.clear();
                rec.is_taken.store(false, .release);
            }
        }
        if (_.signal_stack != null) _.signal_stack = null;
    }
}

/// Thread-local record pointer: no destructor so crash reporters can read it on any thread.
@tls let tls_record: OptRecordPtr = null;
@tls let tls_at_end: GivesRecordBack = GivesRecordBack.init();
/// What the record says, for the guard that puts it back.
@tls let tls_current: SavedWork? = null;

/// Releases the calling thread's record and signal stack when a worker thread exits.
pub fn releaseThisThread() { tls_at_end.~init(); }

/// `null` where more threads work than there are records, or the thread is ending.
fn recordOfThisThread(): (*Record!)? {
    if (rec := tls_record) return rec;
    if (tls_at_end.is_ending) return null;
    const all = getAllRecords();
    let i: usize = 0;
    while (i < all.len) : (i += 1) {
        const rec_ptr: *Record! = unsafe { &all[i] };
        const already_taken = unsafe { rec_ptr.is_taken.load(.monotonic) };
        if (!already_taken && unsafe { !rec_ptr.is_taken.swap(true, .acquire) }) {
            tls_record = rec_ptr;
            return tls_record;
        }
    }
    return null;
}

/// RAII scope guard for `workingOn`. Restores the previous thread work entry on `~init()`.
pub struct PutsBack {
    previous: SavedWork?,
    active: bool,

    static fn enter(step: Step, path: []const u8): PutsBack {
        const started_at = millisecondsNow();
        const prev = tls_current;
        tls_current = SavedWork{ step: step, path_ptr: path.ptr, path_len: path.len, started_at: started_at };
        ensureBuildSignalStack();
        if (rec := recordOfThisThread()) {
            unsafe { rec.set(WorkEntry{ step: step, path: path, started_at: started_at }); }
        }
        return PutsBack{ previous: prev, active: true };
    }

    ~init() {
        if (!_.active) return;
        _.active = false;
        tls_current = _.previous;
        if (rec := recordOfThisThread()) {
            if (prev := _.previous) {
                // SAFETY: the path is an argument of the enclosing `workingOn` call.
                const prev_path = unsafe { prev.path_ptr[0..prev.path_len] };
                unsafe { rec.set(WorkEntry{ step: prev.step, path: prev_path, started_at: prev.started_at }); }
            } else {
                unsafe { rec.clear(); }
            }
        }
    }
}

/// While `work` runs, the calling thread is at that step of that file.
pub fn workingOn(step: Step, path: []const u8, comptime R: type, ctx: auto, work: fn (@TypeOf(ctx)) R): R {
    const _puts_back = PutsBack.enter(step, path);
    * = _puts_back;
    return work(ctx);
}

/// Gives this thread an alternate signal stack, so that a build that overflows the stack can report it.
/// Does nothing outside a build.
@inline pub fn ensureBuildSignalStack() {
    if (comptime is_unix) {
        if (step_of_build.load(.monotonic) != 0 && !tls_at_end.is_ending) {
            tls_at_end.ensureSignalStack();
        }
    }
}

/// The step that a build is at as a whole, on whichever threads.
pub fn setStepOfBuild(step: Step?) {
    step_of_build_started_at.store(millisecondsNow(), .monotonic);
    const raw: u8 = if (s := step) @intFromEnum(s) else 0;
    step_of_build.store(raw, .monotonic);
}

struct Text {
    buffer: []u8,
    length: usize,

    fn push(*_, byte: u8) {
        if (_.length < _.buffer.len) {
            _.buffer[_.length] = byte;
            _.length += 1;
        }
    }

    fn pushAll(*_, text: []const u8) {
        for (byte of text) _.push(byte);
    }

    fn pushNumber(*_, value: u64) {
        let number = value;
        let digits: [20]u8 = undefined;
        let count: usize = 0;
        while (true) {
            const rem: u8 = @intCast(number % 10);
            digits[count] = '0' + rem;
            count += 1;
            number = number / 10;
            if (number == 0) break;
        }
        while (count > 0) {
            count -= 1;
            _.push(digits[count]);
        }
    }

    /// "Stopped while checking a.ts", "Still compiling a.ts in Lower", "Still compiling in BindModules".
    fn pushWork(*_, start: []const u8, record: (*const Record!)?, step: Step) {
        _.pushAll(start);
        const has_record = record != null;
        let verb: []const u8 = " compiling";
        let names_step = true;
        if (has_record && step == .load) {
            verb = " loading";
            names_step = false;
        } else if (has_record && step == .check) {
            verb = " checking";
            names_step = false;
        }
        _.pushAll(verb);
        if (rec := record) {
            _.push(' ');
            const raw_len: usize = unsafe { rec.path_length.load(.monotonic) };
            const length = if (raw_len < LONGEST_PATH) raw_len else LONGEST_PATH;
            if (length == LONGEST_PATH) _.pushAll("...");
            let i: usize = 0;
            while (i < length) : (i += 1) {
                const byte = unsafe { rec.path[i].load(.monotonic) };
                _.push(if (byte >= 0x20 && byte != 0x7f) byte else '?');
            }
        }
        if (names_step) {
            _.pushAll(" in ");
            _.pushAll(step.name());
        }
    }

    fn pushDuration(*_, started_at: u64) {
        _.pushAll(" for ");
        const now = millisecondsNow();
        const elapsed_ms = if (now >= started_at) now - started_at else 0;
        _.pushNumber(elapsed_ms / 1000);
        _.pushAll(" s.\n");
    }
}

/// Writes a line that says which file the calling thread is at, or else which step the build is at,
/// and returns its length: 0 where there is neither. It allocates nothing and takes no lock.
pub fn describeWhereThisThreadStopped(buffer: []u8): usize {
    let text = Text{ buffer: buffer, length: 0 };
    if (rec := tls_record) {
        if (step := Step.fromRaw(unsafe { rec.step.load(.monotonic) })) {
            text.pushWork("Stopped while", rec, step);
            text.pushAll(".\n");
            return text.length;
        }
    }
    if (build_step := Step.fromRaw(step_of_build.load(.monotonic))) {
        text.pushWork("Stopped while", null, build_step);
        text.pushAll(".\n");
        return text.length;
    }
    return 0;
}

/// Writes a line for each thread that is at a file, or else one for the step that the build is at,
/// and returns their length. It allocates nothing and takes no lock.
pub fn describeWhatThreadsAreCompiling(buffer: []u8): usize {
    let text = Text{ buffer: buffer, length: 0 };
    if (records := getExistingRecords()) {
        let i: usize = 0;
        while (i < records.len) : (i += 1) {
            const rec_ptr: *const Record! = unsafe { &records[i] };
            if (step := Step.fromRaw(unsafe { rec_ptr.step.load(.monotonic) })) {
                text.pushWork("Still", rec_ptr, step);
                text.pushDuration(unsafe { rec_ptr.started_at.load(.monotonic) });
            }
        }
    }
    if (text.length == 0) {
        if (step := Step.fromRaw(step_of_build.load(.monotonic))) {
            text.pushWork("Still", null, step);
            text.pushDuration(step_of_build_started_at.load(.monotonic));
        }
    }
    return text.length;
}
