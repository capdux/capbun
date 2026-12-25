// Source: bun-v1.5.0 src/runtime/cli/fuzzilli_run_comparison.rs | Eco: standalone

//! Runs a program that `fuzzilli_compile_loop` compiled, runs the same file with `bun run`, and compares how the two ended.

pub type Fd = i32;
pub type Pid = i32;

pub const FINDING: u8 = 128;

pub const VERDICT_NAMES: [9][]const u8 = [
    "same",
    "refused-by-the-build",
    "same-failure",
    "documented-difference",
    "plain-bun-is-unsteady",
    "neither-finished",
    "plain-bun-crashed",
    "compiled-program-is-unsteady",
    "plain-bun-refuses-the-file",
];

pub const MAX_OUTPUT_BYTES: usize = 1 << 20;
pub const MAX_KEPT_OUTPUT_BYTES: usize = 64 << 10;
pub const MAX_INDEX_BYTES: i64 = 1 << 20;
pub const FUZZILLI_FD_FIRST: i32 = 100;
pub const FUZZILLI_FD_LAST: i32 = 103;

pub const SIGKILL_NUM: i32 = 9;
pub const SIGUSR1_NUM: i32 = 10;
pub const SIGUSR2_NUM: i32 = 12;
pub const SIGALRM_NUM: i32 = 14;
pub const SIGXCPU_NUM: i32 = 24;
pub const SIGXFSZ_NUM: i32 = 25;

pub const RLIMIT_CPU_ID: i32 = 0;
pub const RLIMIT_FSIZE_ID: i32 = 1;

/// What a compiled program says when it refuses a change of a built-in object.
pub const REFUSAL_OF_A_CHANGE_TO_A_BUILT_IN: []const u8 =
    "because built-in objects are read-only in a compiled executable";

/// How deep the stack goes is nobody's promise where `bun run` itself comes to its end.
pub const END_OF_THE_STACK: []const u8 = "Maximum call stack size exceeded";

/// What only a program that runs code from a string may hear.
pub const DOCUMENTED_MESSAGES_OF_CODE_FROM_STRINGS: [2][]const u8 = [
    "was not compiled into this executable",
    "Cannot load",
];

pub const RUNS_CODE_FROM_STRINGS: [3][]const u8 = [
    "eval(",
    "Function(",
    "node:vm",
];

/// What a program names when its output depends on something that docs/compiler/compatibility.mdx lists, or on the collector.
pub const DOCUMENTED_NAMES: [9][]const u8 = [
    ".caller",
    ".stack",
    "WeakRef",
    "FinalizationRegistry",
    "import.meta",
    "__filename",
    "__dirname",
    ".argv",
    ".raw",
];

/// What `bun run` says when it refuses a file that the compiler builds.
pub const REFUSALS_OF_BUN_RUN: [5][]const u8 = [
    "is a constant",
    "Left side of assignment is not a reference",
    "Unexpected token '...'",
    "Unexpected private name",
    "Ambiguous unary expression",
];

pub const TOP_LEVEL_KEYWORDS: [8][]const u8 = [
    "const ",
    "let ",
    "var ",
    "class ",
    "function ",
    "function* ",
    "async function ",
    "async function* ",
];

/// The exit code of the process that compiled and ran one program.
pub enum Verdict: u8 {
    Same = 0,
    RefusedByTheBuild = 1,
    SameFailure = 2,
    DocumentedDifference = 3,
    PlainBunIsUnsteady = 4,
    NeitherFinished = 5,
    PlainBunCrashed = 6,
    CompiledProgramIsUnsteady = 7,
    PlainBunRefusesTheFile = 8,
}

pub enum EndKind: u8 {
    Exited = 0,
    Signaled = 1,
    HitALimit = 2,
}

@c pub struct Limits {
    cpu_seconds: u32,
    wall_seconds: u32,
    memory_bytes: u64,
}

@c pub struct RawBytes {
    ptr: ([*]u8!)?,
    len: usize,
}

@c pub struct RawSlice {
    ptr: ([*]const u8!)?,
    len: usize,
}

@c pub struct NameSpan {
    start: usize,
    len: usize,
}

@c pub struct RawNameSpans {
    ptr: ([*]NameSpan!)?,
    len: usize,
    cap: usize,
}

pub @c {
    fn Bun__FuzzCmp__allocBytes(len: usize): ([*]u8!)?;
    fn Bun__FuzzCmp__freeBytes(ptr: ([*]u8!)?, len: usize);
    fn Bun__FuzzCmp__allocNameSpans(cap: usize): ([*]NameSpan!)?;
    fn Bun__FuzzCmp__freeNameSpans(ptr: ([*]NameSpan!)?, cap: usize);

    fn Bun__FuzzCmp__writeStderr(ptr: ([*]const u8!)?, len: usize);
    fn Bun__FuzzCmp__getenv(name_ptr: ([*]const u8!)?, name_len: usize, out: *RawBytes!): bool;
    fn Bun__FuzzCmp__wyhash(ptr: ([*]const u8!)?, len: usize): u64;
    fn Bun__FuzzCmp__mkdirRecursive(path_ptr: ([*]const u8!)?, path_len: usize): bool;
    fn Bun__FuzzCmp__mkdir(path_ptr: ([*]const u8!)?, path_len: usize, mode: u32): bool;
    fn Bun__FuzzCmp__openAppend(path_ptr: ([*]const u8!)?, path_len: usize, mode: u32): Fd;
    fn Bun__FuzzCmp__openOutput(path_ptr: ([*]const u8!)?, path_len: usize, mode: u32): Fd;
    fn Bun__FuzzCmp__lseekSet(fd: Fd, offset: i64): i64;
    fn Bun__FuzzCmp__lseekEnd(fd: Fd): i64;
    fn Bun__FuzzCmp__pread(fd: Fd, buf: [*]u8!, len: usize, offset: i64): isize;
    fn Bun__FuzzCmp__writeFd(fd: Fd, ptr: ([*]const u8!)?, len: usize): bool;
    fn Bun__FuzzCmp__writeFile(path_ptr: ([*]const u8!)?, path_len: usize, data_ptr: ([*]const u8!)?, data_len: usize): bool;
    fn Bun__FuzzCmp__readFile(path_ptr: ([*]const u8!)?, path_len: usize, out: *RawBytes!): bool;
    fn Bun__FuzzCmp__closeFd(fd: Fd);

    fn Bun__FuzzCmp__setLimit(resource: i32, cur: u64, max: u64);
    fn Bun__FuzzCmp__spawnAndExec(
        args_ptr: ([*]const RawSlice!)?,
        args_len: usize,
        removed_ptr: ([*]const RawSlice!)?,
        removed_len: usize,
        has_added: bool,
        added_ptr: ([*]const u8!)?,
        added_len: usize,
        has_keeps_open: bool,
        keeps_open_fd: Fd,
        stdout_fd: Fd,
        stderr_fd: Fd,
        cpu_seconds: u32,
        max_output_bytes: u64,
        fuzzilli_fd_first: i32,
        fuzzilli_fd_last: i32,
    ): Pid;
    fn Bun__FuzzCmp__nowNs(): u64;
    fn Bun__FuzzCmp__sleepUs(us: u64);
    fn Bun__FuzzCmp__waitpidNoHang(pid: Pid, out_status: *i32!): Pid;
    fn Bun__FuzzCmp__killGroup(pid: Pid, sig: i32);
    fn Bun__FuzzCmp__wifSignaled(status: i32): bool;
    fn Bun__FuzzCmp__wtermSig(status: i32): i32;
    fn Bun__FuzzCmp__wexitStatus(status: i32): i32;
}

fn toRawSlice(s: []const u8): RawSlice {
    if (s.len == 0) {
        return RawSlice{ ptr: null, len: 0 }
    }
    return RawSlice{ ptr: s.ptr, len: s.len }
}

fn containsBytes(haystack: []const u8, needle: []const u8): bool {
    return std.mem.indexOf(u8, haystack, needle) != null;
}

fn startsWithBytes(haystack: []const u8, prefix: []const u8): bool {
    return std.mem.startsWith(u8, haystack, prefix);
}

fn trimAsciiStart(s: []const u8): []const u8 {
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == 0x0c) {
            i += 1;
        } else {
            break;
        }
    }
    return s[i..];
}

fn isAsciiHexDigit(c: u8): bool {
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

fn isAsciiDigit(c: u8): bool {
    return c >= '0' && c <= '9';
}

fn isAsciiIdentChar(c: u8): bool {
    return (c >= '0' && c <= '9')
        || (c >= 'a' && c <= 'z')
        || (c >= 'A' && c <= 'Z')
        || c == '_'
        || c == '$';
}

fn floorLog2(value: usize): u32 {
    let v = if (value == 0) @as(usize, 1) else value;
    let bits: u32 = 0;
    while (v > 1) {
        v >>= 1;
        bits += 1;
    }
    return bits;
}

pub struct OwnedBytes {
    ptr: ([*]u8!)?,
    len: usize,
    cap: usize,

    static fn empty(): OwnedBytes {
        return OwnedBytes{ ptr: null, len: 0, cap: 0 }
    }

    static fn fromRaw(raw: RawBytes): OwnedBytes {
        return OwnedBytes{ ptr: raw.ptr, len: raw.len, cap: raw.len }
    }

    static fn alloc(cap: usize): OwnedBytes {
        if (cap == 0) {
            return OwnedBytes.empty();
        }
        const ptr = unsafe { Bun__FuzzCmp__allocBytes(cap) }
        if (ptr == null) {
            return OwnedBytes.empty();
        }
        return OwnedBytes{ ptr: ptr, len: 0, cap: cap }
    }

    static fn fromSlice(data: []const u8): OwnedBytes {
        let out = OwnedBytes.alloc(data.len);
        out.appendSlice(data);
        return out;
    }

    static fn concat2(a: []const u8, b: []const u8): OwnedBytes {
        let out = OwnedBytes.alloc(a.len + b.len);
        out.appendSlice(a);
        out.appendSlice(b);
        return out;
    }

    static fn concat3(a: []const u8, b: []const u8, c: []const u8): OwnedBytes {
        let out = OwnedBytes.alloc(a.len + b.len + c.len);
        out.appendSlice(a);
        out.appendSlice(b);
        out.appendSlice(c);
        return out;
    }

    fn asSlice(): []const u8 {
        if (_.len == 0) return "";
        if (p := _.ptr) {
            return unsafe { p[0.._.len] }
        }
        return "";
    }

    fn appendSlice(*_, data: []const u8) {
        if (data.len == 0) return;
        if (p := _.ptr) {
            const avail = if (_.cap > _.len) _.cap - _.len else @as(usize, 0);
            const n = if (data.len < avail) data.len else avail;
            if (n == 0) return;
            unsafe {
                std.mem.copyForwards(u8, p[_.len .. _.len + n], data[0..n]);
            }
            _.len += n;
        }
    }

    fn appendByte(*_, b: u8) {
        if (_.ptr != null) {
            let p = _.ptr.?;
            if (_.len < _.cap) {
                unsafe {
                    p[_.len] = b;
                }
                _.len += 1;
            }
        }
    }

    ~init() {
        if (_.ptr != null && _.cap > 0) {
            unsafe {
                Bun__FuzzCmp__freeBytes(_.ptr, _.cap);
            }
            _.ptr = null;
            _.len = 0;
            _.cap = 0;
        }
    }
}

pub struct TopLevelNames {
    ptr: ([*]NameSpan!)?,
    len: usize,
    cap: usize,

    static fn empty(): TopLevelNames {
        return TopLevelNames{ ptr: null, len: 0, cap: 0 }
    }

    fn count(): usize {
        return _.len;
    }

    fn spanAt(index: usize): NameSpan {
        if (index >= _.len) {
            return NameSpan{ start: 0, len: 0 }
        }
        if (p := _.ptr) {
            return unsafe { p[index] }
        }
        return NameSpan{ start: 0, len: 0 }
    }

    fn containsName(text: []const u8, candidate: []const u8): bool {
        let i: usize = 0;
        while (i < _.len) : (i += 1) {
            const span = _.spanAt(i);
            if (span.start + span.len <= text.len) {
                const existing = text[span.start .. span.start + span.len];
                if (std.mem.eql(u8, existing, candidate)) {
                    return true;
                }
            }
        }
        return false;
    }

    fn push(*_, span: NameSpan) {
        if (_.len == _.cap) {
            const new_cap = if (_.cap == 0) @as(usize, 16) else _.cap * 2;
            const new_ptr = unsafe { Bun__FuzzCmp__allocNameSpans(new_cap) }
            if (new_ptr == null) return;
            if (old_p := _.ptr) {
                if (new_ptr != null) {
                    let np = new_ptr.?;
                    let i: usize = 0;
                    while (i < _.len) : (i += 1) {
                        unsafe {
                            np[i] = old_p[i];
                        }
                    }
                }
                unsafe {
                    Bun__FuzzCmp__freeNameSpans(_.ptr, _.cap);
                }
            }
            _.ptr = new_ptr;
            _.cap = new_cap;
        }
        if (_.ptr != null) {
            let p = _.ptr.?;
            unsafe {
                p[_.len] = span;
            }
            _.len += 1;
        }
    }

    ~init() {
        if (_.ptr != null && _.cap > 0) {
            unsafe {
                Bun__FuzzCmp__freeNameSpans(_.ptr, _.cap);
            }
            _.ptr = null;
            _.len = 0;
            _.cap = 0;
        }
    }
}

pub struct End {
    kind: EndKind,
    code: i32,

    static fn exited(code: i32): End {
        return End{ kind: .Exited, code: code }
    }

    static fn signaled(sig: i32): End {
        return End{ kind: .Signaled, code: sig }
    }

    static fn hitALimit(): End {
        return End{ kind: .HitALimit, code: 0 }
    }

    fn eql(other: End): bool {
        if (_.kind != other.kind) return false;
        if (_.kind == .HitALimit) return true;
        return _.code == other.code;
    }

    fn writeDebug(out: *OwnedBytes) {
        let buf: [64]u8 = undefined;
        switch (_.kind) {
            .Exited => {
                const s = std.fmt.bufPrint(buf[0..], "Exited({d})", .{_.code}) catch "Exited(?)";
                out.appendSlice(s);
            },
            .Signaled => {
                const s = std.fmt.bufPrint(buf[0..], "Signaled({d})", .{_.code}) catch "Signaled(?)";
                out.appendSlice(s);
            },
            .HitALimit => {
                out.appendSlice("HitALimit");
            },
        }
    }
}

pub struct Run {
    end: End,
    stdout: OwnedBytes,
    stderr: OwnedBytes,

    fn agreesWith(other: Run): bool {
        return _.end.eql(other.end) && std.mem.eql(u8, _.stdout.asSlice(), other.stdout.asSlice());
    }

    ~init() {
        _.stdout.~init();
        _.stderr.~init();
    }
}

pub struct KeptFile {
    name: []const u8,
    data: []const u8,
}

pub struct LinePair {
    compiled: []const u8,
    plain: []const u8,
}

pub struct Program {
    path: []const u8,
    text: []const u8,
    graph: Fd,
    hides_function_source: bool,
    limits: Limits,

    /// Returns the exit code for the process that compiled this program.
    fn compareWithPlainBun(): u8 {
        const compiled = _.runCompiled();
        const plain = _.runPlain();
        if (compiled.agreesWith(plain)) {
            switch (plain.end.kind) {
                .Exited => {
                    if (plain.end.code == 0) {
                        return @intFromEnum(Verdict.Same);
                    }
                    return @intFromEnum(Verdict.SameFailure);
                },
                .HitALimit => return @intFromEnum(Verdict.NeitherFinished),
                .Signaled => {
                    _.report("bun-run-signal", compiled, plain);
                    return @intFromEnum(Verdict.PlainBunCrashed);
                },
            }
        }
        if (plain.end.kind == .Signaled) {
            _.report("bun-run-signal", compiled, plain);
            return @intFromEnum(Verdict.PlainBunCrashed);
        }
        if (plain.end.kind == .HitALimit) {
            return @intFromEnum(Verdict.NeitherFinished);
        }
        if (compiled.end.kind != .Signaled && _.differsAsDocumented(compiled, plain)) {
            return @intFromEnum(Verdict.DocumentedDifference);
        }
        if (plain.stdout.asSlice().len == 0) {
            let refused = false;
            const plain_err = plain.stderr.asSlice();
            for (msg of REFUSALS_OF_BUN_RUN) {
                if (containsBytes(plain_err, msg)) {
                    refused = true;
                    break;
                }
            }
            if (refused) {
                return @intFromEnum(Verdict.PlainBunRefusesTheFile);
            }
        }
        const plain_again = _.runPlain();
        if (!plain_again.agreesWith(plain)) {
            return @intFromEnum(Verdict.PlainBunIsUnsteady);
        }
        const compiled_again = _.runCompiled();
        if (compiled_again.agreesWith(plain)) {
            _.report("unsteady", compiled, plain);
            return @intFromEnum(Verdict.CompiledProgramIsUnsteady);
        }
        let kind: []const u8 = "stdout";
        let sig: i32 = SIGUSR1_NUM;
        switch (compiled.end.kind) {
            .Signaled => {
                kind = "signal";
                sig = compiled.end.code;
            },
            .HitALimit => {
                kind = "limit";
                sig = SIGALRM_NUM;
            },
            .Exited => {
                if (!compiled.end.eql(plain.end)) {
                    kind = "exit-code";
                    sig = SIGUSR2_NUM;
                } else {
                    kind = "stdout";
                    sig = SIGUSR1_NUM;
                }
            },
        }
        _.report(kind, compiled, plain);
        const sig_u8: u8 = if (sig >= 0 && sig <= 255) u8(sig) else 0;
        return FINDING +% sig_u8;
    }

    /// Prints how the two runs differ and keeps the program.
    fn report(kind: []const u8, compiled: Run, plain: Run) {
        const compiled_out = compiled.stdout.asSlice();
        const plain_out = plain.stdout.asSlice();
        const compiled_err = compiled.stderr.asSlice();
        const plain_err = plain.stderr.asSlice();
        const diff = firstDifference(compiled_out, plain_out);

        const c_len = if (diff.compiled.len > 400) @as(usize, 400) else diff.compiled.len;
        const p_len = if (diff.plain.len > 400) @as(usize, 400) else diff.plain.len;

        let summary = OwnedBytes.alloc(128 + c_len + p_len);
        summary.appendSlice("compiled: ");
        compiled.end.writeDebug(*summary);
        summary.appendSlice("\nbun run:  ");
        plain.end.writeDebug(*summary);
        summary.appendSlice("\ncompiled: ");
        summary.appendSlice(diff.compiled[0..c_len]);
        summary.appendSlice("\nbun run:  ");
        summary.appendSlice(diff.plain[0..p_len]);
        summary.appendSlice("\n");

        const tail_start = if (compiled_err.len > 1500) compiled_err.len - 1500 else @as(usize, 0);
        const stderr_tail = compiled_err[tail_start..];

        let num_buf: [64]u8 = undefined;
        let text = OwnedBytes.alloc(256 + kind.len + summary.asSlice().len + stderr_tail.len);
        text.appendSlice("fuzzilli: the compiled program and bun run differ: ");
        text.appendSlice(kind);
        text.appendSlice("\n");
        text.appendSlice(summary.asSlice());
        text.appendSlice("compiled: ");
        const c_bytes_str = std.fmt.bufPrint(num_buf[0..], "{d}", .{compiled_out.len}) catch "0";
        text.appendSlice(c_bytes_str);
        text.appendSlice(" bytes\nbun run:  ");
        const p_bytes_str = std.fmt.bufPrint(num_buf[0..], "{d}", .{plain_out.len}) catch "0";
        text.appendSlice(p_bytes_str);
        text.appendSlice(" bytes\nthe compiled program's stderr ends:\n");
        text.appendSlice(stderr_tail);
        text.appendSlice("\n");

        const text_slice = text.asSlice();
        const text_raw = toRawSlice(text_slice);
        unsafe {
            Bun__FuzzCmp__writeStderr(text_raw.ptr, text_raw.len);
        }

        const files: [6]KeptFile = [
            KeptFile{ name: "program.js", data: _.text },
            KeptFile{ name: "report.txt", data: text_slice },
            KeptFile{ name: "compiled.stdout", data: compiled_out },
            KeptFile{ name: "compiled.stderr", data: compiled_err },
            KeptFile{ name: "bun-run.stdout", data: plain_out },
            KeptFile{ name: "bun-run.stderr", data: plain_err },
        ];
        keepFind(kind, summary.asSlice(), files[0..]);
    }

    fn differsAsDocumented(compiled: Run, plain: Run): bool {
        if (runSays(compiled, REFUSAL_OF_A_CHANGE_TO_A_BUILT_IN)) return true;
        if (runSays(plain, END_OF_THE_STACK)) return true;

        let runs_from_str = false;
        for (name of RUNS_CODE_FROM_STRINGS) {
            if (containsBytes(_.text, name)) {
                runs_from_str = true;
                break;
            }
        }
        if (runs_from_str) {
            for (msg of DOCUMENTED_MESSAGES_OF_CODE_FROM_STRINGS) {
                if (runSays(compiled, msg)) return true;
            }
        }
        for (doc_name of DOCUMENTED_NAMES) {
            if (containsBytes(_.text, doc_name)) return true;
        }
        return false;
    }

    fn runCompiled(): Run {
        unsafe {
            * = Bun__FuzzCmp__lseekSet(_.graph, 0);
        }
        let flag_buf: [64]u8 = undefined;
        const graph_flag = std.fmt.bufPrint(flag_buf[0..], "--aot-graph-fd={d}", .{_.graph}) catch "--aot-graph-fd=0";
        const args: [3][]const u8 = [ "run", graph_flag, _.path ];
        const removed: [1][]const u8 = [ "BUN_JSC_useJIT=" ];
        const out_path = OwnedBytes.concat2(_.path, ".compiled");
        return runProcess(args[0..], removed[0..], null, _.graph, out_path.asSlice(), _.limits);
    }

    fn runPlain(): Run {
        const args: [2][]const u8 = [ "run", _.path ];
        const removed: [1][]const u8 = [ "SHM_ID=" ];
        const added: ([]const u8)? = if (_.hides_function_source) "BUN_FUZZILLI_HIDE_FUNCTION_SOURCE=1" else null;
        const out_path = OwnedBytes.concat2(_.path, ".plain");
        return runProcess(args[0..], removed[0..], added, null, out_path.asSlice(), _.limits);
    }
}

fn runSays(run_res: Run, message: []const u8): bool {
    return containsBytes(run_res.stderr.asSlice(), message) || containsBytes(run_res.stdout.asSlice(), message);
}

pub fn nameOfExitCode(code: u8): OwnedBytes {
    const idx = usize(code);
    if (idx < VERDICT_NAMES.len) {
        return OwnedBytes.fromSlice(VERDICT_NAMES[idx]);
    }
    let buf: [64]u8 = undefined;
    if (code > FINDING) {
        const s = std.fmt.bufPrint(buf[0..], "finding-{d}", .{code - FINDING}) catch "finding-0";
        return OwnedBytes.fromSlice(s);
    }
    const s = std.fmt.bufPrint(buf[0..], "exit-code-{d}", .{code}) catch "exit-code-0";
    return OwnedBytes.fromSlice(s);
}

pub fn firstDifference(a: []const u8, b: []const u8): LinePair {
    let a_pos: usize = 0;
    let b_pos: usize = 0;
    let a_done = false;
    let b_done = false;
    while (!a_done && !b_done) {
        const a_rem = a[a_pos..];
        const b_rem = b[b_pos..];
        let a_line: []const u8 = a_rem;
        if (nl := std.mem.indexOfScalar(u8, a_rem, '\n')) {
            a_line = a_rem[0..nl];
            a_pos += nl + 1;
        } else {
            a_done = true;
        }
        let b_line: []const u8 = b_rem;
        if (nl := std.mem.indexOfScalar(u8, b_rem, '\n')) {
            b_line = b_rem[0..nl];
            b_pos += nl + 1;
        } else {
            b_done = true;
        }
        if (!std.mem.eql(u8, a_line, b_line)) {
            return LinePair{ compiled: a_line, plain: b_line }
        }
    }
    return LinePair{ compiled: "", plain: "" }
}

/// Keeps a program under `BUN_FUZZILLI_FINDS`, whatever Fuzzilli does with it.
pub fn keepFind(kind: []const u8, summary: []const u8, files: []const KeptFile) {
    let raw_root = RawBytes{ ptr: null, len: 0 }
    const env_name = "BUN_FUZZILLI_FINDS";
    const env_raw = toRawSlice(env_name);
    const has_root = unsafe { Bun__FuzzCmp__getenv(env_raw.ptr, env_raw.len, &raw_root) }
    if (!has_root) return;
    const root_owned = OwnedBytes.fromRaw(raw_root);
    const root = root_owned.asSlice();

    let words = OwnedBytes.alloc(summary.len);
    for (byte of summary) {
        if (!isAsciiHexDigit(byte)) {
            words.appendByte(byte);
        }
    }
    const words_raw = toRawSlice(words.asSlice());
    const hash32 = u32(unsafe { Bun__FuzzCmp__wyhash(words_raw.ptr, words_raw.len) } & 0xffff_ffff);

    let group_buf: [128]u8 = undefined;
    const group = std.fmt.bufPrint(group_buf[0..], "{s}-{x:0>8}", .{ kind, hash32 }) catch kind;

    const first_size: usize = if (files.len > 0) files[0].data.len else 0;
    const bucket = floorLog2(if (first_size > 1) first_size else 1);
    let name_buf: [160]u8 = undefined;
    const name = std.fmt.bufPrint(name_buf[0..], "{s}/{d}", .{ group, bucket }) catch group;

    const folder = OwnedBytes.concat3(root, "/", name);
    const group_dir = OwnedBytes.concat3(root, "/", group);
    const index_path = OwnedBytes.concat2(root, "/index.txt");

    const group_raw = toRawSlice(group_dir.asSlice());
    unsafe {
        * = Bun__FuzzCmp__mkdirRecursive(group_raw.ptr, group_raw.len);
    }

    const index_raw = toRawSlice(index_path.asSlice());
    const index_fd = unsafe { Bun__FuzzCmp__openAppend(index_raw.ptr, index_raw.len, 0o644) }
    const is_full = unsafe { Bun__FuzzCmp__lseekEnd(index_fd) } > MAX_INDEX_BYTES;
    const folder_raw = toRawSlice(folder.asSlice());
    if (index_fd >= 0 && !is_full && unsafe { Bun__FuzzCmp__mkdir(folder_raw.ptr, folder_raw.len, 0o755) }) {
        let pos: usize = 0;
        while (pos < files.len) : (pos += 1) {
            const entry = files[pos];
            const file_path = OwnedBytes.concat3(folder.asSlice(), "/", entry.name);
            const limit = if (pos == 0) entry.data.len else MAX_KEPT_OUTPUT_BYTES;
            const write_len = if (entry.data.len < limit) entry.data.len else limit;
            const fp_raw = toRawSlice(file_path.asSlice());
            const data_raw = toRawSlice(entry.data[0..write_len]);
            unsafe {
                * = Bun__FuzzCmp__writeFile(fp_raw.ptr, fp_raw.len, data_raw.ptr, data_raw.len);
            }
        }
        const entry_line = OwnedBytes.concat2(name, "\n");
        const line_raw = toRawSlice(entry_line.asSlice());
        unsafe {
            * = Bun__FuzzCmp__writeFd(index_fd, line_raw.ptr, line_raw.len);
        }
    }
    if (index_fd >= 0) {
        unsafe {
            Bun__FuzzCmp__closeFd(index_fd);
        }
    }
}

fn openOutput(path: []const u8, suffix: []const u8): Fd {
    const full = OwnedBytes.concat2(path, suffix);
    const full_raw = toRawSlice(full.asSlice());
    return unsafe { Bun__FuzzCmp__openOutput(full_raw.ptr, full_raw.len, 0o600) }
}

fn readOutput(descriptor: Fd): OwnedBytes {
    let bytes = OwnedBytes.alloc(MAX_OUTPUT_BYTES);
    let length: usize = 0;
    if (p := bytes.ptr) {
        while (length < bytes.cap) {
            const rem = bytes.cap - length;
            const count = unsafe { Bun__FuzzCmp__pread(descriptor, p + length, rem, i64(length)) }
            if (count <= 0) break;
            length += usize(count);
        }
    }
    bytes.len = length;
    if (descriptor >= 0) {
        unsafe {
            Bun__FuzzCmp__closeFd(descriptor);
        }
    }
    return bytes;
}

fn residentBytesOf(process: Pid): u64 {
    let path_buf: [64]u8 = undefined;
    const path = std.fmt.bufPrint(path_buf[0..], "/proc/{d}/statm", .{process}) catch return 0;
    let raw = RawBytes{ ptr: null, len: 0 }
    const path_raw = toRawSlice(path);
    if (!unsafe { Bun__FuzzCmp__readFile(path_raw.ptr, path_raw.len, &raw) }) {
        return 0;
    }
    const text_owned = OwnedBytes.fromRaw(raw);
    const text = text_owned.asSlice();
    if (first_sp := std.mem.indexOfScalar(u8, text, ' ')) {
        const after = text[first_sp + 1 ..];
        const end = std.mem.indexOfScalar(u8, after, ' ') ?? after.len;
        const field = after[0..end];
        const pages = std.fmt.parseInt(u64, field, 10) catch 0;
        return pages * 4096;
    }
    return 0;
}

fn setLimit(resource: i32, cur: u64, max: u64) {
    unsafe {
        Bun__FuzzCmp__setLimit(resource, cur, max);
    }
}

fn runProcess(
    arguments: []const []const u8,
    removed: []const []const u8,
    added: ([]const u8)?,
    keeps_open: Fd?,
    output_path: []const u8,
    limits: Limits,
): Run {
    let arg_raws: [8]RawSlice = undefined;
    const arg_count = if (arguments.len < 8) arguments.len else @as(usize, 8);
    let ai: usize = 0;
    while (ai < arg_count) : (ai += 1) {
        arg_raws[ai] = toRawSlice(arguments[ai]);
    }
    let rem_raws: [8]RawSlice = undefined;
    const rem_count = if (removed.len < 8) removed.len else @as(usize, 8);
    let ri: usize = 0;
    while (ri < rem_count) : (ri += 1) {
        rem_raws[ri] = toRawSlice(removed[ri]);
    }

    let has_added = false;
    let added_raw = RawSlice{ ptr: null, len: 0 }
    if (a := added) {
        has_added = true;
        added_raw = toRawSlice(a);
    }
    let has_keeps = false;
    let keeps_fd: Fd = -1;
    if (k := keeps_open) {
        has_keeps = true;
        keeps_fd = k;
    }

    const stdout_fd = openOutput(output_path, ".stdout");
    const stderr_fd = openOutput(output_path, ".stderr");

    const proc_pid = unsafe {
        Bun__FuzzCmp__spawnAndExec(
            if (arg_count > 0) arg_raws[0..].ptr else null,
            arg_count,
            if (rem_count > 0) rem_raws[0..].ptr else null,
            rem_count,
            has_added,
            added_raw.ptr,
            added_raw.len,
            has_keeps,
            keeps_fd,
            stdout_fd,
            stderr_fd,
            limits.cpu_seconds,
            u64(MAX_OUTPUT_BYTES),
            FUZZILLI_FD_FIRST,
            FUZZILLI_FD_LAST,
        )
    }

    const start_ns = unsafe { Bun__FuzzCmp__nowNs() }
    const wall_ns = u64(limits.wall_seconds) * 1_000_000_000;
    const deadline_ns = start_ns +| wall_ns;
    let pause_us: u64 = 200;
    let hit_a_limit = proc_pid < 0;
    let status: i32 = 0;

    while (proc_pid > 0 && unsafe { Bun__FuzzCmp__waitpidNoHang(proc_pid, &status) } == 0) {
        unsafe {
            Bun__FuzzCmp__sleepUs(pause_us);
        }
        const grown = pause_us * 5 / 4;
        pause_us = if (grown < 10_000) grown else @as(u64, 10_000);
        if (!hit_a_limit) {
            const now_ns = unsafe { Bun__FuzzCmp__nowNs() }
            if (now_ns > deadline_ns || residentBytesOf(proc_pid) > limits.memory_bytes) {
                hit_a_limit = true;
                unsafe {
                    Bun__FuzzCmp__killGroup(proc_pid, SIGKILL_NUM);
                }
            }
        }
    }
    if (proc_pid > 0) {
        unsafe {
            Bun__FuzzCmp__killGroup(proc_pid, SIGKILL_NUM);
        }
    }

    let end = End.hitALimit();
    if (!hit_a_limit) {
        if (unsafe { Bun__FuzzCmp__wifSignaled(status) }) {
            const sig = unsafe { Bun__FuzzCmp__wtermSig(status) }
            if (sig == SIGXCPU_NUM || sig == SIGXFSZ_NUM) {
                end = End.hitALimit();
            } else {
                end = End.signaled(sig);
            }
        } else {
            end = End.exited(unsafe { Bun__FuzzCmp__wexitStatus(status) });
        }
    }

    const raw_stdout = readOutput(stdout_fd);
    const cleaned_stdout = removeDetailsOfErrors(raw_stdout.asSlice());
    const raw_stderr = readOutput(stderr_fd);
    return Run{
        end: end,
        stdout: move cleaned_stdout,
        stderr: move raw_stderr,
    }
}

/// `console.log(error)` prints lines of the source, which an executable doesn't have, a message, whose words can differ, and a stack.
pub fn removeDetailsOfErrors(output: []const u8): OwnedBytes {
    let kept = OwnedBytes.alloc(output.len + 1);
    let pos: usize = 0;
    let done = false;
    while (!done) {
        const rem = output[pos..];
        let line: []const u8 = rem;
        if (nl := std.mem.indexOfScalar(u8, rem, '\n')) {
            line = rem[0..nl];
            pos += nl + 1;
        } else {
            done = true;
        }
        const text = trimAsciiStart(line);
        let digits: usize = 0;
        while (digits < text.len && isAsciiDigit(text[digits])) : (digits += 1) {}
        const is_source_line = digits > 0 && startsWithBytes(text[digits..], " | ");
        let is_marker = text.len > 0;
        if (is_marker) {
            for (b of text) {
                if (b != '^' && b != '~' && b != ' ') {
                    is_marker = false;
                    break;
                }
            }
        }
        if (is_source_line || is_marker || startsWithBytes(text, "at ")) {
            continue;
        }
        let end = line.len;
        if (at := std.mem.indexOf(u8, line, "Error: ")) {
            end = at + 5;
        }
        let rest = line[0..end];
        while (true) {
            if (at := std.mem.indexOf(u8, rest, "[Function: ")) {
                kept.appendSlice(rest[0 .. at + 9]);
                const after_fn = rest[at..];
                if (close := std.mem.indexOfScalar(u8, after_fn, ']')) {
                    rest = after_fn[close..];
                } else {
                    rest = after_fn[after_fn.len..];
                }
            } else {
                break;
            }
        }
        kept.appendSlice(rest);
        kept.appendByte('\n');
    }
    return kept;
}

/// The names that a program from Fuzzilli declares outside every block. Fuzzilli indents what is inside one.
pub fn findTopLevelNames(text: []const u8): TopLevelNames {
    let names = TopLevelNames.empty();
    let pos: usize = 0;
    let done = false;
    while (!done) {
        const line_start = pos;
        const rem = text[pos..];
        let line: []const u8 = rem;
        if (nl := std.mem.indexOfScalar(u8, rem, '\n')) {
            line = rem[0..nl];
            pos += nl + 1;
        } else {
            done = true;
        }
        let kw_len: usize = 0;
        for (kw of TOP_LEVEL_KEYWORDS) {
            if (startsWithBytes(line, kw)) {
                kw_len = kw.len;
                break;
            }
        }
        if (kw_len == 0) continue;
        const rest = line[kw_len..];
        let length: usize = 0;
        while (length < rest.len && isAsciiIdentChar(rest[length])) : (length += 1) {}
        if (length > 0) {
            const candidate = rest[0..length];
            if (!names.containsName(text, candidate)) {
                names.push(NameSpan{ start: line_start + kw_len, len: length });
            }
        }
    }
    return names;
}
