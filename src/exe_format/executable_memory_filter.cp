// Source: bun-v1.5.0 src/exe_format/executable_memory_filter.rs | Eco: standalone
//! Linux seccomp-BPF executable memory filter generator and nsswitch.conf service scanner.
import builtin from "builtin";
import bun from "bun";

@c pub struct Instruction {
    code: u16 = 0,
    jump_if_true: u8 = 0,
    jump_if_false: u8 = 0,
    value: u32 = 0,

    fn eql(other: Instruction): bool {
        return _.code == other.code &&
            _.jump_if_true == other.jump_if_true &&
            _.jump_if_false == other.jump_if_false &&
            _.value == other.value;
    }
}

pub struct AddrRange {
    start: u64 = 0,
    end: u64 = 0,

    fn eql(other: AddrRange): bool {
        return _.start == other.start && _.end == other.end;
    }
}

/// RAII owned growable buffer isolating allocator calls inside `unsafe {}` and `~init()`.
pub struct OwnedList<T> {
    ptr: [*]T! = undefined,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): OwnedList<T> { return OwnedList<T>{ ptr: undefined, len_val: 0, cap_val: 0 }; }
    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }
    fn slice(): []const T {
        if (_.len_val == 0) { let empty: [0]T = undefined; return empty[0..0]; }
        return unsafe { _.ptr[0.._.len_val] };
    }
    fn sliceMut(*_): []T {
        if (_.len_val == 0) { let empty: [0]T = undefined; return empty[0..0]; }
        return unsafe { _.ptr[0.._.len_val] };
    }
    fn append(*_, item: T) {
        if (_.len_val == _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                const buf = if (_.cap_val == 0) bun.handleOom(bun.default_allocator.alloc(T, new_cap))
                    else bun.handleOom(bun.default_allocator.realloc(_.ptr[0.._.cap_val], new_cap));
                _.ptr = buf.ptr;
                _.cap_val = buf.len;
            }
        }
        unsafe { _.ptr[_.len_val] = item; }
        _.len_val += 1;
    }
    fn removeAt(*_, idx: usize): T {
        const val = unsafe { _.ptr[idx] };
        let i = idx;
        while (i + 1 < _.len_val) : (i += 1) {
            unsafe { _.ptr[i] = _.ptr[i + 1]; }
        }
        _.len_val -= 1;
        return val;
    }
    ~init() {
        if (_.cap_val > 0) {
            unsafe { bun.default_allocator.free(_.ptr[0.._.cap_val]); }
            _.len_val = 0;
            _.cap_val = 0;
        }
    }
}

const LOAD_WORD: u16 = 0x20;
const JUMP_ALWAYS: u16 = 0x05;
const JUMP_IF_EQUAL: u16 = 0x15;
const JUMP_IF_GREATER: u16 = 0x25;
const JUMP_IF_GREATER_OR_EQUAL: u16 = 0x35;
const JUMP_IF_ANY_BIT_SET: u16 = 0x45;
const RETURN: u16 = 0x06;

const NUMBER: u32 = 0;
const ARCHITECTURE: u32 = 4;
const INSTRUCTION_POINTER: u32 = 8;
fn argument(index: u32): u32 {
    return 16 + 8 * index;
}
const HIGH_HALF: u32 = 4;

const ALLOW: u32 = 0x7fff_0000;
const FAIL_WITH: u32 = 0x0005_0000;
const EACCES: u32 = 13;
const ENOSYS: u32 = 38;
const REFUSE: u32 = FAIL_WITH | EACCES;
const NO_SUCH_CALL: u32 = FAIL_WITH | ENOSYS;

const IS_X86_64: bool = builtin.cpu.arch == .x86_64;
const THIS_ARCHITECTURE: u32 = if (IS_X86_64) 0xc000_003e else 0xc000_00b7;
const MMAP: u32 = if (IS_X86_64) 9 else 222;
const MPROTECT: u32 = if (IS_X86_64) 10 else 226;
const MREMAP: u32 = if (IS_X86_64) 25 else 216;
const SHMAT: u32 = if (IS_X86_64) 30 else 196;
const PTRACE: u32 = if (IS_X86_64) 101 else 117;
const PERSONALITY: u32 = if (IS_X86_64) 135 else 92;
const PKEY_MPROTECT: u32 = if (IS_X86_64) 329 else 288;

const PROT_WRITE: u32 = 2;
const PROT_EXEC: u32 = 4;
const MAP_SHARED: u32 = 1;
const MAP_ANONYMOUS: u32 = 0x20;
const SHM_EXEC: u32 = 0o100000;
const FIRST_NUMBER_OF_THE_X32_CALLS: u32 = 0x4000_0000;

const READ_IMPLIES_EXEC: u32 = 0x0040_0000;
const ASKS_FOR_THE_PERSONALITY: u32 = 0xffff_ffff;

const MOST_RANGES: usize = 24;

union(enum) Target {
    Next: void,
    Label: usize,
}

struct PendingInst {
    code: u16,
    if_true: Target,
    if_false: Target,
    value: u32,
}

struct Assembler {
    instructions: OwnedList<PendingInst>,
    positions: OwnedList<usize?>,

    static fn init(): Assembler {
        return Assembler{
            instructions: OwnedList<PendingInst>.init(),
            positions: OwnedList<usize?>.init(),
        };
    }

    fn label(*_): usize {
        _.positions.append(null);
        return _.positions.len() - 1;
    }

    fn place(*_, lbl: usize) {
        const pos = _.instructions.len();
        unsafe { _.positions.ptr[lbl] = pos; }
    }

    fn load(*_, offset: u32) {
        _.instructions.append(PendingInst{
            code: LOAD_WORD,
            if_true: Target{ Next: undefined },
            if_false: Target{ Next: undefined },
            value: offset,
        });
    }

    fn jump(*_, test_op: u16, value: u32, if_true: Target, if_false: Target) {
        _.instructions.append(PendingInst{
            code: test_op,
            if_true: if_true,
            if_false: if_false,
            value: value,
        });
    }

    fn jumpAlways(*_, to: usize) {
        _.instructions.append(PendingInst{
            code: JUMP_ALWAYS,
            if_true: Target{ Label: to },
            if_false: Target{ Next: undefined },
            value: 0,
        });
    }

    fn answer(*_, value: u32) {
        _.instructions.append(PendingInst{
            code: RETURN,
            if_true: Target{ Next: undefined },
            if_false: Target{ Next: undefined },
            value: value,
        });
    }

    fn answerAt(*_, lbl: usize, value: u32) {
        _.place(lbl);
        _.answer(value);
    }

    fn distance(origin: usize, target: Target): usize {
        return switch (target) {
            .Next => 0,
            .Label lbl => _.positions.slice()[lbl].? - origin - 1,
        };
    }

    fn finish(move _): OwnedList<Instruction> {
        let out = OwnedList<Instruction>.init();
        const items = _.instructions.slice();
        let at: usize = 0;
        while (at < items.len) : (at += 1) {
            const inst = items[at];
            if (inst.code == JUMP_ALWAYS) {
                out.append(Instruction{
                    code: inst.code,
                    jump_if_true: 0,
                    jump_if_false: 0,
                    value: @intCast(_.distance(at, inst.if_true)),
                });
            } else {
                const dt = _.distance(at, inst.if_true);
                const df = _.distance(at, inst.if_false);
                std.debug.assert(dt <= 255 && df <= 255);
                out.append(Instruction{
                    code: inst.code,
                    jump_if_true: @intCast(dt),
                    jump_if_false: @intCast(df),
                    value: inst.value,
                });
            }
        }
        return move out;
    }

    fn jumpIfCalledFrom(*_, ranges: []const AddrRange, inside: usize, outside: usize) {
        for (range of ranges) {
            const at_or_above_start = _.label();
            const next_range = _.label();
            const start_high: u32 = @intCast(range.start >> 32);
            const start_low: u32 = @truncate(range.start);
            const end_high: u32 = @intCast(range.end >> 32);
            const end_low: u32 = @truncate(range.end);

            _.load(INSTRUCTION_POINTER + HIGH_HALF);
            _.jump(JUMP_IF_GREATER, start_high, Target{ Label: at_or_above_start }, Target{ Next: undefined });
            _.jump(JUMP_IF_EQUAL, start_high, Target{ Next: undefined }, Target{ Label: next_range });
            _.load(INSTRUCTION_POINTER);
            _.jump(JUMP_IF_GREATER_OR_EQUAL, start_low, Target{ Next: undefined }, Target{ Label: next_range });
            _.place(at_or_above_start);
            _.load(INSTRUCTION_POINTER + HIGH_HALF);
            _.jump(JUMP_IF_GREATER, end_high, Target{ Label: next_range }, Target{ Next: undefined });
            _.jump(JUMP_IF_EQUAL, end_high, Target{ Next: undefined }, Target{ Label: inside });
            _.load(INSTRUCTION_POINTER);
            _.jump(JUMP_IF_GREATER_OR_EQUAL, end_low, Target{ Next: undefined }, Target{ Label: inside });
            _.place(next_range);
        }
        _.jumpAlways(outside);
    }
}

fn sortRangesByStart(items: []AddrRange) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j = i;
        while (j > 0 && items[j - 1].start > key.start) : (j -= 1) {
            items[j] = items[j - 1];
        }
        items[j] = key;
    }
}

pub fn fewRanges(ranges: []const AddrRange): OwnedList<AddrRange> {
    let sorted = OwnedList<AddrRange>.init();
    for (range of ranges) {
        if (range.start < range.end) sorted.append(range);
    }
    sortRangesByStart(sorted.sliceMut());
    let merged = OwnedList<AddrRange>.init();
    for (range of sorted.slice()) {
        if (merged.len() > 0) {
            const last_idx = merged.len() - 1;
            const last = merged.slice()[last_idx];
            if (range.start <= last.end) {
                const new_end = @max(last.end, range.end);
                unsafe { merged.ptr[last_idx].end = new_end; }
                continue;
            }
        }
        merged.append(range);
    }
    while (merged.len() > MOST_RANGES) {
        let best_at: usize = 0;
        let best_gap: u64 = merged.slice()[1].start - merged.slice()[0].end;
        let at: usize = 1;
        while (at + 1 < merged.len()) : (at += 1) {
            const gap = merged.slice()[at + 1].start - merged.slice()[at].end;
            if (gap < best_gap) {
                best_gap = gap;
                best_at = at;
            }
        }
        const next_range = merged.removeAt(best_at + 1);
        unsafe { merged.ptr[best_at].end = next_range.end; }
    }
    return move merged;
}

pub enum Libraries: u8 {
    MayBeLoaded = 0,
    AreNeverLoaded = 1,
}

pub fn program(code_of_this_process: []const AddrRange, libraries: Libraries): OwnedList<Instruction> {
    const own_code = switch (libraries) {
        .MayBeLoaded => OwnedList<AddrRange>.init(),
        .AreNeverLoaded => fewRanges(code_of_this_process),
    };
    let filter = Assembler.init();
    const no_such_call = filter.label();
    const never = filter.label();
    const far_map = filter.label();
    const map_lbl = filter.label();
    const protect = filter.label();
    const remap = filter.label();
    const attach = filter.label();
    const personality = filter.label();

    filter.load(ARCHITECTURE);
    filter.jump(JUMP_IF_EQUAL, THIS_ARCHITECTURE, Target{ Next: undefined }, Target{ Label: no_such_call });
    filter.load(NUMBER);
    if (IS_X86_64) {
        filter.jump(JUMP_IF_GREATER_OR_EQUAL, FIRST_NUMBER_OF_THE_X32_CALLS, Target{ Label: no_such_call }, Target{ Next: undefined });
    }
    filter.jump(JUMP_IF_EQUAL, MMAP, Target{ Label: far_map }, Target{ Next: undefined });
    filter.jump(JUMP_IF_EQUAL, MPROTECT, Target{ Label: protect }, Target{ Next: undefined });
    filter.jump(JUMP_IF_EQUAL, PKEY_MPROTECT, Target{ Label: protect }, Target{ Next: undefined });
    filter.jump(JUMP_IF_EQUAL, MREMAP, Target{ Label: remap }, Target{ Next: undefined });
    filter.jump(JUMP_IF_EQUAL, SHMAT, Target{ Label: attach }, Target{ Next: undefined });
    filter.jump(JUMP_IF_EQUAL, PERSONALITY, Target{ Label: personality }, Target{ Next: undefined });
    filter.jump(JUMP_IF_EQUAL, PTRACE, Target{ Label: never }, Target{ Next: undefined });
    filter.answer(ALLOW);
    filter.answerAt(no_such_call, NO_SUCH_CALL);
    filter.answerAt(never, REFUSE);
    filter.place(far_map);
    filter.jumpAlways(map_lbl);

    const allow_p = filter.label();
    const refuse_p = filter.label();
    filter.place(protect);
    filter.load(argument(2));
    filter.jump(JUMP_IF_ANY_BIT_SET, PROT_EXEC, Target{ Label: refuse_p }, Target{ Label: allow_p });
    filter.place(attach);
    filter.load(argument(2));
    filter.jump(JUMP_IF_ANY_BIT_SET, SHM_EXEC, Target{ Label: refuse_p }, Target{ Label: allow_p });
    filter.place(personality);
    filter.load(argument(0));
    filter.jump(JUMP_IF_EQUAL, ASKS_FOR_THE_PERSONALITY, Target{ Label: allow_p }, Target{ Next: undefined });
    filter.jump(JUMP_IF_ANY_BIT_SET, READ_IMPLIES_EXEC, Target{ Label: refuse_p }, Target{ Label: allow_p });
    filter.answerAt(allow_p, ALLOW);
    filter.answerAt(refuse_p, REFUSE);

    const has_a_size = filter.label();
    const allow_r = filter.label();
    const refuse_r = filter.label();
    filter.place(remap);
    filter.load(argument(1));
    filter.jump(JUMP_IF_EQUAL, 0, Target{ Next: undefined }, Target{ Label: has_a_size });
    filter.load(argument(1) + HIGH_HALF);
    filter.jump(JUMP_IF_EQUAL, 0, Target{ Label: refuse_r }, Target{ Next: undefined });
    filter.place(has_a_size);
    filter.jumpIfCalledFrom(own_code.slice(), refuse_r, allow_r);
    filter.answerAt(allow_r, ALLOW);
    filter.answerAt(refuse_r, REFUSE);

    const allow_m = filter.label();
    const refuse_m = filter.label();
    filter.place(map_lbl);
    filter.load(argument(2));
    filter.jump(JUMP_IF_ANY_BIT_SET, PROT_EXEC, Target{ Next: undefined }, Target{ Label: allow_m });
    filter.jump(JUMP_IF_ANY_BIT_SET, PROT_WRITE, Target{ Label: refuse_m }, Target{ Next: undefined });
    filter.load(argument(3));
    filter.jump(JUMP_IF_ANY_BIT_SET, MAP_ANONYMOUS | MAP_SHARED, Target{ Label: refuse_m }, Target{ Next: undefined });
    filter.jumpIfCalledFrom(own_code.slice(), refuse_m, allow_m);
    filter.answerAt(allow_m, ALLOW);
    filter.answerAt(refuse_m, REFUSE);

    return filter.finish();
}

fn trimAscii(s: []const u8): []const u8 {
    let start: usize = 0;
    while (start < s.len && isAsciiSpace(s[start])) : (start += 1) {}
    let end = s.len;
    while (end > start && isAsciiSpace(s[end - 1])) : (end -= 1) {}
    return s[start..end];
}

fn isAsciiSpace(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == 0x0c;
}

fn sliceContainsBytes(haystack: []const []const u8, needle: []const u8): bool {
    for (item of haystack) {
        if (std.mem.eql(u8, item, needle)) return true;
    }
    return false;
}

/// The services that /etc/nsswitch.conf lists for `databases`. glibc loads `libnss_<service>.so.2` at the first lookup.
pub fn nameServices(configuration: []const u8, databases: []const []const u8): OwnedList<[]const u8> {
    let services = OwnedList<[]const u8>.init();
    let line_it = std.mem.splitScalar(u8, configuration, '\n');
    while (raw_line := line_it.next()) {
        const line = if (hash := std.mem.indexOfScalar(u8, raw_line, '#')) raw_line[0..hash] else raw_line;
        const colon = std.mem.indexOfScalar(u8, line, ':') ?? continue;
        const database = trimAscii(line[0..colon]);
        const list = line[colon + 1..];
        if (!sliceContainsBytes(databases, database)) continue;
        // `[NOTFOUND=return]` follows a service.
        let part_it = std.mem.splitScalar(u8, list, ']');
        while (part := part_it.next()) {
            const names = if (open_br := std.mem.indexOfScalar(u8, part, '[')) part[0..open_br] else part;
            let tok_it = std.mem.tokenizeAny(u8, names, " \t\r");
            while (svc_name := tok_it.next()) {
                if (!sliceContainsBytes(services.slice(), svc_name)) {
                    services.append(svc_name);
                }
            }
        }
    }
    return move services;
}

// ── BPF Filter Interpreter & Verification Suite ───────────────────────────

pub struct SyscallRecord {
    number: u32,
    architecture: u32,
    caller_ip: u64,
    arguments: [6]u64,
}

pub fn makeCall(number: u32, caller_ip: u64, arguments: []const u64): SyscallRecord {
    let all: [6]u64 = [0, 0, 0, 0, 0, 0];
    let i: usize = 0;
    while (i < arguments.len && i < 6) : (i += 1) {
        all[i] = arguments[i];
    }
    return SyscallRecord{
        number: number,
        architecture: THIS_ARCHITECTURE,
        caller_ip: caller_ip,
        arguments: all,
    };
}

fn readHalf(value: u64, is_high: bool): u32 {
    return if (is_high) @intCast(value >> 32) else @truncate(value);
}

fn readWord(call_rec: SyscallRecord, offset: u32): u32 {
    if (offset == NUMBER) return call_rec.number;
    if (offset == ARCHITECTURE) return call_rec.architecture;
    if (offset == 8 || offset == 12) return readHalf(call_rec.caller_ip, offset == 12);
    const arg_idx: usize = (@as(usize, offset) - 16) / 8;
    return readHalf(call_rec.arguments[arg_idx], offset % 8 == 4);
}

/// Evaluates a compiled seccomp-BPF filter program against a simulated syscall record.
pub fn runProgram(prog: []const Instruction, call_rec: SyscallRecord): u32 {
    let at: usize = 0;
    let held: u32 = 0;
    while (true) {
        const inst = prog[at];
        if (inst.code == LOAD_WORD) {
            held = readWord(call_rec, inst.value);
            at += 1;
            continue;
        }
        if (inst.code == RETURN) return inst.value;
        if (inst.code == JUMP_ALWAYS) {
            at += 1 + @as(usize, inst.value);
            continue;
        }
        const is_true: bool = if (inst.code == JUMP_IF_EQUAL)
            held == inst.value
        else if (inst.code == JUMP_IF_GREATER)
            held > inst.value
        else if (inst.code == JUMP_IF_GREATER_OR_EQUAL)
            held >= inst.value
        else if (inst.code == JUMP_IF_ANY_BIT_SET)
            (held & inst.value) != 0
        else
            unreachable;
        const delta: usize = if (is_true) inst.jump_if_true else inst.jump_if_false;
        at += 1 + delta;
    }
}

const TEST_READ: u64 = 1;
const TEST_WRITE: u64 = PROT_WRITE;
const TEST_EXECUTE: u64 = PROT_EXEC;
const TEST_PRIVATE: u64 = 2;
const TEST_SHARED: u64 = MAP_SHARED;
const TEST_SHARED_VALIDATE: u64 = 3;
const TEST_ANONYMOUS: u64 = MAP_ANONYMOUS;
const TEST_FIXED: u64 = 0x10;
const TEST_MAY_MOVE: u64 = 1;
const TEST_OWN: [3]AddrRange = [
    AddrRange{ start: 0x5555_0000_1000, end: 0x5555_0800_0000 },
    AddrRange{ start: 0x7ffe_ffff_f000, end: 0x7fff_0000_2000 },
    AddrRange{ start: 0x7fff_2000_0000, end: 0x7fff_2000_1000 },
];
const TEST_INSIDE: [6]u64 = [
    0x5555_0000_1000,
    0x5555_07ff_ffff,
    0x7ffe_ffff_f000,
    0x7fff_0000_0000,
    0x7fff_0000_1fff,
    0x7fff_2000_0fff,
];
const TEST_OUTSIDE: [8]u64 = [
    0,
    0x5555_0000_0fff,
    0x5555_0800_0000,
    0x5554_0000_2000,
    0x7ffe_ffff_efff,
    0x7fff_0000_2000,
    0x7fff_2000_1000,
    ((0xffff_ffff as u64) << 32) | 0xff60_0000,
];

fn verifyAnswer(filter: []const Instruction, expected: u32, number: u32, args: []const u64): bool {
    for (ip of TEST_INSIDE) {
        if (runProgram(filter, makeCall(number, ip, args)) != expected) return false;
    }
    for (ip of TEST_OUTSIDE) {
        if (runProgram(filter, makeCall(number, ip, args)) != expected) return false;
    }
    return true;
}

fn verifyRefusedFromOwnCodeOnly(filter: []const Instruction, number: u32, args: []const u64): bool {
    for (ip of TEST_INSIDE) {
        if (runProgram(filter, makeCall(number, ip, args)) != REFUSE) return false;
    }
    for (ip of TEST_OUTSIDE) {
        if (runProgram(filter, makeCall(number, ip, args)) != ALLOW) return false;
    }
    return true;
}

fn verifySingleForm(filter: []const Instruction): bool {
    const u64_max: u64 = std.math.maxInt(u64);
    let a1: [6]u64 = [0, 4096, TEST_READ | TEST_WRITE, TEST_PRIVATE | TEST_ANONYMOUS, u64_max, 0];
    let a2: [6]u64 = [0, 4096, TEST_READ, TEST_SHARED, 3, 0];
    let a3: [3]u64 = [0x1000, 4096, TEST_READ];
    let a4: [3]u64 = [0x1000, 4096, 0];
    let a5: [4]u64 = [0x1000, 4096, TEST_READ | TEST_WRITE, 1];
    let a6: [3]u64 = [1, 0, 0];
    if (!verifyAnswer(filter, ALLOW, MMAP, a1[0..6])) return false;
    if (!verifyAnswer(filter, ALLOW, MMAP, a2[0..6])) return false;
    if (!verifyAnswer(filter, ALLOW, MPROTECT, a3[0..3])) return false;
    if (!verifyAnswer(filter, ALLOW, MPROTECT, a4[0..3])) return false;
    if (!verifyAnswer(filter, ALLOW, PKEY_MPROTECT, a5[0..4])) return false;
    if (!verifyAnswer(filter, ALLOW, SHMAT, a6[0..3])) return false;

    const other_calls: [7]u32 = if (IS_X86_64)
        [0, 11, 59, 56, 317, 157, 319]
    else
        [63, 215, 221, 220, 277, 167, 279];
    let exec_args: [4]u64 = [TEST_EXECUTE, TEST_EXECUTE, TEST_EXECUTE, TEST_EXECUTE];
    for (num of other_calls) {
        if (!verifyAnswer(filter, ALLOW, num, exec_args[0..4])) return false;
    }

    const exec_prots: [3]u64 = [TEST_EXECUTE, TEST_READ | TEST_EXECUTE, TEST_READ | TEST_WRITE | TEST_EXECUTE];
    for (access of exec_prots) {
        let mp_args: [3]u64 = [0x1000, 4096, access];
        let pk_args: [4]u64 = [0x1000, 4096, access, 0];
        if (!verifyAnswer(filter, REFUSE, MPROTECT, mp_args[0..3])) return false;
        if (!verifyAnswer(filter, REFUSE, PKEY_MPROTECT, pk_args[0..4])) return false;
    }

    let w1: [6]u64 = [0, 4096, TEST_READ | TEST_EXECUTE, TEST_PRIVATE | TEST_ANONYMOUS, u64_max, 0];
    let w2: [6]u64 = [0, 4096, TEST_READ | TEST_EXECUTE, TEST_SHARED | TEST_ANONYMOUS, u64_max, 0];
    let w3: [6]u64 = [0, 4096, TEST_READ | TEST_EXECUTE, TEST_SHARED, 3, 0];
    let w4: [6]u64 = [0, 4096, TEST_READ | TEST_EXECUTE, TEST_SHARED_VALIDATE, 3, 0];
    let w5: [6]u64 = [0, 4096, TEST_READ | TEST_WRITE | TEST_EXECUTE, TEST_PRIVATE, 3, 0];
    let w6: [3]u64 = [1, 0, SHM_EXEC];
    if (!verifyAnswer(filter, REFUSE, MMAP, w1[0..6])) return false;
    if (!verifyAnswer(filter, REFUSE, MMAP, w2[0..6])) return false;
    if (!verifyAnswer(filter, REFUSE, MMAP, w3[0..6])) return false;
    if (!verifyAnswer(filter, REFUSE, MMAP, w4[0..6])) return false;
    if (!verifyAnswer(filter, REFUSE, MMAP, w5[0..6])) return false;
    if (!verifyAnswer(filter, REFUSE, SHMAT, w6[0..3])) return false;

    let rem_zero: [4]u64 = [0x1000, 0, 4096, TEST_MAY_MOVE];
    if (!verifyAnswer(filter, REFUSE, MREMAP, rem_zero[0..4])) return false;

    const ptrace_reqs: [4]u64 = [0, 4, 16, 0x4206];
    for (req of ptrace_reqs) {
        let pt_args: [4]u64 = [req, 1234, 0x1000, 0];
        if (!verifyAnswer(filter, REFUSE, PTRACE, pt_args[0..4])) return false;
    }

    let p1: [1]u64 = [READ_IMPLIES_EXEC];
    let p2: [1]u64 = [READ_IMPLIES_EXEC | 0x0004_0000];
    let p3: [1]u64 = [ASKS_FOR_THE_PERSONALITY];
    let p4: [1]u64 = [0x0004_0000];
    if (!verifyAnswer(filter, REFUSE, PERSONALITY, p1[0..1])) return false;
    if (!verifyAnswer(filter, REFUSE, PERSONALITY, p2[0..1])) return false;
    if (!verifyAnswer(filter, ALLOW, PERSONALITY, p3[0..1])) return false;
    if (!verifyAnswer(filter, ALLOW, PERSONALITY, p4[0..1])) return false;

    let foreign_args: [4]u64 = [0, 4096, TEST_READ | TEST_EXECUTE, TEST_PRIVATE | TEST_ANONYMOUS];
    for (ip of TEST_INSIDE) {
        let rec = makeCall(192, ip, foreign_args[0..4]);
        rec.architecture = 0x4000_0003;
        if (runProgram(filter, rec) != NO_SUCH_CALL) return false;
    }
    if (IS_X86_64) {
        if (!verifyAnswer(filter, NO_SUCH_CALL, MMAP + FIRST_NUMBER_OF_THE_X32_CALLS, foreign_args[0..4])) {
            return false;
        }
    }
    return true;
}

/// Runs all self-tests covering BPF policy rules, range compaction, and nsswitch parsing.
pub fn verifyAllSelfTests(): bool {
    const f_may = program(TEST_OWN[0..3], .MayBeLoaded);
    const f_never = program(TEST_OWN[0..3], .AreNeverLoaded);
    if (!verifySingleForm(f_may.slice())) return false;
    if (!verifySingleForm(f_never.slice())) return false;

    let file1: [6]u64 = [0, 4096, TEST_READ | TEST_EXECUTE, TEST_PRIVATE, 3, 0];
    let file2: [6]u64 = [0x1000, 4096, TEST_READ | TEST_EXECUTE, TEST_PRIVATE | TEST_FIXED | 0x800, 3, 0];
    let move1: [5]u64 = [0x1000, 4096, 8192, TEST_MAY_MOVE, 0];
    let move2: [5]u64 = [0x1000, 1 << 32, 1 << 33, TEST_MAY_MOVE | 2, 0x7000_0000];
    if (!verifyAnswer(f_may.slice(), ALLOW, MMAP, file1[0..6])) return false;
    if (!verifyAnswer(f_may.slice(), ALLOW, MMAP, file2[0..6])) return false;
    if (!verifyAnswer(f_may.slice(), ALLOW, MREMAP, move1[0..5])) return false;
    if (!verifyAnswer(f_may.slice(), ALLOW, MREMAP, move2[0..5])) return false;

    if (!verifyRefusedFromOwnCodeOnly(f_never.slice(), MMAP, file1[0..6])) return false;
    if (!verifyRefusedFromOwnCodeOnly(f_never.slice(), MMAP, file2[0..6])) return false;
    if (!verifyRefusedFromOwnCodeOnly(f_never.slice(), MREMAP, move1[0..5])) return false;
    if (!verifyRefusedFromOwnCodeOnly(f_never.slice(), MREMAP, move2[0..5])) return false;

    // Range sorting, merging, and compaction.
    let sample: [5]AddrRange = [
        AddrRange{ start: 30, end: 40 },
        AddrRange{ start: 10, end: 20 },
        AddrRange{ start: 20, end: 25 },
        AddrRange{ start: 5, end: 5 },
        AddrRange{ start: 12, end: 14 },
    ];
    const compact = fewRanges(sample[0..5]);
    if (compact.len() != 2) return false;
    if (!compact.slice()[0].eql(AddrRange{ start: 10, end: 25 })) return false;
    if (!compact.slice()[1].eql(AddrRange{ start: 30, end: 40 })) return false;

    let many = OwnedList<AddrRange>.init();
    let k: u64 = 0;
    while (k < 100) : (k += 1) {
        const s = k * 1000 + k * k;
        many.append(AddrRange{ start: s, end: s + 10 });
    }
    const few = fewRanges(many.slice());
    if (few.len() != MOST_RANGES) return false;
    const many_filter = program(many.slice(), .AreNeverLoaded);
    for (r of many.slice()) {
        if (runProgram(many_filter.slice(), makeCall(MMAP, r.start, file1[0..6])) != REFUSE) return false;
    }
    if (runProgram(many_filter.slice(), makeCall(MMAP, @as(u64, 1) << 40, file1[0..6])) != ALLOW) return false;

    // nsswitch.conf parsing.
    const cfg = "# hosts: commented\npasswd:     sss files systemd\nshadow:     ldap\n\thosts : files mdns4_minimal [NOTFOUND=return] resolve[!UNAVAIL=return TRYAGAIN=continue]dns # myhostname\ngroup:sss files\nservices\nhosts_of_others: nis";
    let dbs: [4][]const u8 = ["hosts", "passwd", "group", "services"];
    const svcs = nameServices(cfg, dbs[0..4]);
    if (svcs.len() != 6) return false;
    if (!std.mem.eql(u8, svcs.slice()[0], "sss")) return false;
    if (!std.mem.eql(u8, svcs.slice()[5], "dns")) return false;
    return true;
}
