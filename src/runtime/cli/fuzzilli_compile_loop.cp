// Source: bun-v1.5.0 src/runtime/cli/fuzzilli_compile_loop.rs | Eco: standalone

//! `bun build --compile --aot <file>` REPRL loop driven by Fuzzilli: forks per input, compiles, runs, and compares with `bun run`.

pub type ContextHandle = *!?;
pub type Fd = i32;

pub const CONTROL_READ: Fd = 100;
pub const CONTROL_WRITE: Fd = 101;
pub const DATA_READ: Fd = 102;
pub const STDERR_FD: Fd = 2;

pub const DEFAULT_CPU_SECONDS: u32 = 30;
pub const DEFAULT_MEMORY_MEGABYTES: u32 = 4096;
pub const DEFAULT_RUN_CPU_SECONDS: u32 = 5;
pub const DEFAULT_RUN_WALL_SECONDS: u32 = 20;
pub const DEFAULT_RUN_MEMORY_MEGABYTES: u32 = 2048;
pub const PRINT_VALUES: string = "const printValue = console.log;\n";
pub const MAX_COLLECTED_PROGRAMS: u64 = 4096;
pub const INTERNAL_ERROR_PREFIX: string = "internal compiler error";
pub const CRASH_REQUEST: string = "fuzzilli('FUZZILLI_CRASH', 0)";
pub const FINDING_EXIT_CODE: u32 = 200;
pub const VERDICT_SAME: u8 = 0;
pub const VERDICT_REFUSED: u8 = 1;

@c pub struct RawBytes {
    ptr: ([*]u8!)?,
    len: usize,
}

@c pub struct RunLimits {
    cpu_seconds: u32,
    wall_seconds: u32,
    memory_bytes: u64,
}

pub @c {
    fn Bun__REPRL__resetCoverage();
    fn Bun__Fuzzilli__suspendAsanScavenger();

    fn Bun__Fuzzilli__allocBytes(len: usize): ([*]u8!)?;
    fn Bun__Fuzzilli__freeBytes(ptr: ([*]u8!)?, len: usize);

    fn Bun__Fuzzilli__fstatOk(fd: Fd): bool;
    fn Bun__Fuzzilli__readAll(fd: Fd, buf: [*]u8!, len: usize, out_read: *usize!): bool;
    fn Bun__Fuzzilli__preadAll(fd: Fd, buf: [*]u8!, len: usize, offset: i64, out_read: *usize!): bool;
    fn Bun__Fuzzilli__writeAll(fd: Fd, buf: ([*]const u8!)?, len: usize): bool;
    fn Bun__Fuzzilli__writeFile(path_ptr: ([*]const u8!)?, path_len: usize, data_ptr: ([*]const u8!)?, data_len: usize): bool;
    fn Bun__Fuzzilli__readFile(path_ptr: ([*]const u8!)?, path_len: usize, out: *RawBytes!): bool;
    fn Bun__Fuzzilli__rename(old_ptr: ([*]const u8!)?, old_len: usize, new_ptr: ([*]const u8!)?, new_len: usize): bool;
    fn Bun__Fuzzilli__exists(path_ptr: ([*]const u8!)?, path_len: usize): bool;
    fn Bun__Fuzzilli__memfdCreate(name_ptr: ([*]const u8!)?, name_len: usize): Fd;
    fn Bun__Fuzzilli__stderrOffset(): i64;

    fn Bun__Fuzzilli__getenv(name_ptr: ([*]const u8!)?, name_len: usize, out: *RawBytes!): bool;
    fn Bun__Fuzzilli__getpid(): u32;
    fn Bun__Fuzzilli__sleepMs(ms: u64);
    fn Bun__Fuzzilli__fork(): i32;
    fn Bun__Fuzzilli__waitpid(pid: i32, out_status: *i32!): i32;
    fn Bun__Fuzzilli__setParentDeathSigkill();
    fn Bun__Fuzzilli__growStackTo(bytes: u64);
    fn Bun__Fuzzilli__limitCpuTime(seconds: u32);
    fn Bun__Fuzzilli__residentBytes(): u64;
    fn Bun__Fuzzilli__startMemoryWatcher(limit_bytes: u64): bool;
    fn Bun__Fuzzilli__setResidentBytesAtStart(bytes: u64);

    fn Bun__Fuzzilli__outputFlush();
    fn Bun__Fuzzilli__abort();
    fn Bun__Fuzzilli__exit(code: i32);
    fn Bun__Fuzzilli__rawExit(code: i32);

    fn Bun__Fuzzilli__printValuesDetail(out: *RawBytes!);
    fn Bun__Fuzzilli__appendTopLevelPrints(
        prefix_ptr: ([*]const u8!)?,
        prefix_len: usize,
        program_ptr: ([*]const u8!)?,
        program_len: usize,
        out: *RawBytes!,
    ): bool;
    fn Bun__Fuzzilli__keepFind(
        kind_ptr: ([*]const u8!)?,
        kind_len: usize,
        first_lines_ptr: ([*]const u8!)?,
        first_lines_len: usize,
        program_ptr: ([*]const u8!)?,
        program_len: usize,
        stderr_ptr: ([*]const u8!)?,
        stderr_len: usize,
    );
    fn Bun__Fuzzilli__nameOfExitCode(code: u8, out: *RawBytes!);
    fn Bun__Fuzzilli__runRegionsInline();
    fn Bun__Fuzzilli__loweringStackSize(): u32;

    fn Bun__Fuzzilli__ctxEntryPointCount(ctx: ContextHandle): usize;
    fn Bun__Fuzzilli__ctxGetEntryPoint(ctx: ContextHandle, out: *RawBytes!);
    fn Bun__Fuzzilli__ctxSetEntryPoint(ctx: ContextHandle, ptr: ([*]const u8!)?, len: usize);
    fn Bun__Fuzzilli__ctxSetRunsInPlace(ctx: ContextHandle, runs_in_place: bool);
    fn Bun__Fuzzilli__ctxReportsInternalError(ctx: ContextHandle): bool;
    fn Bun__Fuzzilli__ctxSetOmitsBuiltinModules(ctx: ContextHandle, omits: bool): bool;
    fn Bun__Fuzzilli__ctxPrintLog(ctx: ContextHandle);
    fn Bun__Fuzzilli__ctxCompileGraph(ctx: ContextHandle, out_graph: *RawBytes!): bool;
    fn Bun__Fuzzilli__ctxSetPreload(
        ctx: ContextHandle,
        placeholder_ptr: ([*]const u8!)?,
        placeholder_len: usize,
        chan_ctx: *!?,
        callback: *!?,
    );
    fn Bun__Fuzzilli__compareWithPlainBun(
        path_ptr: ([*]const u8!)?,
        path_len: usize,
        text_ptr: ([*]const u8!)?,
        text_len: usize,
        graph_fd: Fd,
        limits: *const RunLimits!,
    ): u8;
}

fn rawSlice(raw: RawBytes): []const u8 {
    if (raw.len == 0) return "";
    if (p := raw.ptr) {
        return unsafe { p[0..raw.len] };
    }
    return "";
}

/// Owned byte buffer with deterministic RAII deallocation.
pub struct OwnedBytes {
    raw: RawBytes = RawBytes{ ptr: null, len: 0 },

    static fn alloc(len: usize): OwnedBytes? {
        if (len == 0) return OwnedBytes{ raw: RawBytes{ ptr: null, len: 0 } };
        const ptr = unsafe { Bun__Fuzzilli__allocBytes(len) };
        if (p := ptr) {
            return OwnedBytes{ raw: RawBytes{ ptr: p, len: len } };
        }
        return null;
    }

    static fn copyFrom(bytes: []const u8): OwnedBytes? {
        if (bytes.len == 0) return OwnedBytes{ raw: RawBytes{ ptr: null, len: 0 } };
        const ptr = unsafe { Bun__Fuzzilli__allocBytes(bytes.len) };
        if (p := ptr) {
            unsafe { @memcpy(p[0..bytes.len], bytes); }
            return OwnedBytes{ raw: RawBytes{ ptr: p, len: bytes.len } };
        }
        return null;
    }

    static fn concat2(a: []const u8, b: []const u8): OwnedBytes? {
        const total = a.len + b.len;
        if (total == 0) return OwnedBytes{ raw: RawBytes{ ptr: null, len: 0 } };
        const ptr = unsafe { Bun__Fuzzilli__allocBytes(total) };
        if (p := ptr) {
            if (a.len > 0) unsafe { @memcpy(p[0..a.len], a); }
            if (b.len > 0) unsafe { @memcpy(p[a.len..total], b); }
            return OwnedBytes{ raw: RawBytes{ ptr: p, len: total } };
        }
        return null;
    }

    fn slice(): []const u8 {
        if (_.raw.len == 0) return "";
        if (p := _.raw.ptr) {
            return unsafe { p[0.._.raw.len] };
        }
        return "";
    }

    ~init() {
        if (p := _.raw.ptr) {
            const n = _.raw.len;
            _.raw.ptr = null;
            _.raw.len = 0;
            unsafe { Bun__Fuzzilli__freeBytes(p, n); }
        }
    }
}

pub fn isStartedByFuzzilli(): bool {
    return unsafe { Bun__Fuzzilli__fstatOk(CONTROL_READ) }
        && unsafe { Bun__Fuzzilli__fstatOk(CONTROL_WRITE) }
        && unsafe { Bun__Fuzzilli__fstatOk(DATA_READ) };
}

/// Terminates the process by abort signal so Fuzzilli captures and minimizes the finding.
pub fn stop(reason: string) {
    unsafe { Bun__Fuzzilli__outputFlush(); }
    const prefix = "fuzzilli: ";
    * = unsafe { Bun__Fuzzilli__writeAll(STDERR_FD, prefix.ptr, prefix.len) };
    * = unsafe { Bun__Fuzzilli__writeAll(STDERR_FD, reason.ptr, reason.len) };
    const nl = "\n";
    * = unsafe { Bun__Fuzzilli__writeAll(STDERR_FD, nl.ptr, 1) };
    unsafe { Bun__Fuzzilli__abort(); }
}

fn parseU32Decimal(bytes: []const u8): u32? {
    if (bytes.len == 0) return null;
    let acc: u32 = 0;
    for (b of bytes) {
        if (b < '0' || b > '9') return null;
        const mul = @mulWithOverflow(acc, 10);
        if (mul[1] != 0) return null;
        const add = @addWithOverflow(mul[0], u32(b - '0'));
        if (add[1] != 0) return null;
        acc = add[0];
    }
    return acc;
}

fn formatU64Decimal(buf: *[24]u8, value: u64): usize {
    if (value == 0) {
        buf[0] = '0';
        return 1;
    }
    let tmp: [24]u8 = undefined;
    let n: usize = 0;
    let v = value;
    while (v > 0) {
        tmp[n] = u8(v % 10) + '0';
        v /= 10;
        n += 1;
    }
    let i: usize = 0;
    while (i < n) : (i += 1) {
        buf[i] = tmp[n - 1 - i];
    }
    return n;
}

fn readLimit(name: string, default_val: u32): u32 {
    let raw = RawBytes{ ptr: null, len: 0 };
    if (!unsafe { Bun__Fuzzilli__getenv(name.ptr, name.len, &raw) }) {
        return default_val;
    }
    const s = rawSlice(raw);
    return parseU32Decimal(s) ?? default_val;
}

fn containsBytes(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0) return true;
    if (haystack.len < needle.len) return false;
    let i: usize = 0;
    const limit = haystack.len - needle.len;
    while (i <= limit) : (i += 1) {
        if (std.mem.eql(u8, haystack[i..i + needle.len], needle)) return true;
    }
    return false;
}

fn lastSlashIndex(path: []const u8): usize? {
    let i = path.len;
    while (i > 0) {
        i -= 1;
        if (path[i] == '/') return i;
    }
    return null;
}

fn extensionOf(path: []const u8): []const u8 {
    let start: usize = 0;
    if (slash := lastSlashIndex(path)) start = slash + 1;
    let i = path.len;
    while (i > start) {
        i -= 1;
        if (path[i] == '.') return path[i..];
    }
    return "";
}

/// Inserts `<pid>.<prefix>` before the file basename: `a/program.js` -> `a/123.program.js`.
pub fn addPrefix(path: []const u8, prefix: []const u8): OwnedBytes? {
    let name_start: usize = 0;
    if (slash := lastSlashIndex(path)) name_start = slash + 1;
    const folder = path[0..name_start];
    const name = path[name_start..];
    let pid_buf: [24]u8 = undefined;
    const pid_len = formatU64Decimal(&pid_buf, u64(unsafe { Bun__Fuzzilli__getpid() }));
    const total = folder.len + pid_len + 1 + prefix.len + name.len;
    const ptr = unsafe { Bun__Fuzzilli__allocBytes(total) };
    if (p := ptr) {
        let mp = p;
        let pos: usize = 0;
        if (folder.len > 0) {
            unsafe { @memcpy(mp[pos..pos + folder.len], folder); }
            pos += folder.len;
        }
        unsafe { @memcpy(mp[pos..pos + pid_len], pid_buf[0..pid_len]); }
        pos += pid_len;
        unsafe { mp[pos] = '.'; }
        pos += 1;
        if (prefix.len > 0) {
            unsafe { @memcpy(mp[pos..pos + prefix.len], prefix); }
            pos += prefix.len;
        }
        if (name.len > 0) {
            unsafe { @memcpy(mp[pos..pos + name.len], name); }
        }
        return OwnedBytes{ raw: RawBytes{ ptr: p, len: total } };
    }
    return null;
}

fn writeToUnnamedFile(bytes: []const u8): Fd {
    const name = "bun-compiled-program";
    const fd = unsafe { Bun__Fuzzilli__memfdCreate(name.ptr, name.len) };
    if (fd < 0) {
        stop("The file for the compiled program could not be created");
    }
    const ptr: ([*]const u8!)? = if (bytes.len == 0) null else bytes.ptr;
    if (!unsafe { Bun__Fuzzilli__writeAll(fd, ptr, bytes.len) }) {
        stop("The compiled program could not be written");
    }
    return fd;
}

fn readStderrOfThisProgram(): OwnedBytes {
    const offset = unsafe { Bun__Fuzzilli__stderrOffset() };
    if (offset <= 0) return OwnedBytes{ raw: RawBytes{ ptr: null, len: 0 } };
    const len = usize(offset);
    if (buf := OwnedBytes.alloc(len)) {
        if (p := buf.raw.ptr) {
            let nread: usize = 0;
            if (unsafe { Bun__Fuzzilli__preadAll(STDERR_FD, p, len, 0, &nread) }) {
                let mut_buf = move buf;
                mut_buf.raw.len = nread;
                return mut_buf;
            }
        }
    }
    return OwnedBytes{ raw: RawBytes{ ptr: null, len: 0 } };
}

fn decodeU64LE(b: [8]u8): u64 {
    return u64(b[0])
        | (u64(b[1]) << 8)
        | (u64(b[2]) << 16)
        | (u64(b[3]) << 24)
        | (u64(b[4]) << 32)
        | (u64(b[5]) << 40)
        | (u64(b[6]) << 48)
        | (u64(b[7]) << 56);
}

fn encodeU32LE(val: u32): [4]u8 {
    return [
        u8(val & 0xFF),
        u8((val >> 8) & 0xFF),
        u8((val >> 16) & 0xFF),
        u8((val >> 24) & 0xFF),
    ];
}

pub struct FuzzChannel {
    entry_point: OwnedBytes,
    cpu_seconds: u32,
    memory_bytes: u64,
    outcomes_path: OwnedBytes,
    print_values_mode: u8,

    fn greet() {
        const helo = "HELO";
        let greeting: [4]u8 = [ 0, 0, 0, 0 ];
        let nread: usize = 0;
        const wrote = unsafe { Bun__Fuzzilli__writeAll(CONTROL_WRITE, helo.ptr, 4) };
        const read_ok = unsafe { Bun__Fuzzilli__readAll(CONTROL_READ, &greeting[0], 4, &nread) };
        if (!wrote || !read_ok || nread != 4 || !std.mem.eql(u8, greeting[0..4], "HELO")) {
            stop("The handshake with Fuzzilli failed");
        }
    }

    fn receiveProgram() {
        let cmd: [4]u8 = [ 0, 0, 0, 0 ];
        let nread: usize = 0;
        if (!unsafe { Bun__Fuzzilli__readAll(CONTROL_READ, &cmd[0], 4, &nread) }) {
            stop("Expected the command \"exec\"");
        }
        if (nread == 0) {
            unsafe { Bun__Fuzzilli__exit(0); }
            return;
        }
        if (nread != 4 || !std.mem.eql(u8, cmd[0..4], "exec")) {
            stop("Expected the command \"exec\"");
        }
        let size_bytes: [8]u8 = [ 0, 0, 0, 0, 0, 0, 0, 0 ];
        let size_read: usize = 0;
        if (!unsafe { Bun__Fuzzilli__readAll(CONTROL_READ, &size_bytes[0], 8, &size_read) } || size_read != 8) {
            stop("Expected the size of a program");
        }
        const size_u64 = decodeU64LE(size_bytes);
        const size = usize(size_u64);
        let text = OwnedBytes{ raw: RawBytes{ ptr: null, len: 0 } };
        if (buf := OwnedBytes.alloc(size)) {
            text = move buf;
        } else {
            stop("The program is too large");
        }
        let data_read: usize = 0;
        if (size > 0) {
            if (p := text.raw.ptr) {
                if (!unsafe { Bun__Fuzzilli__preadAll(DATA_READ, p, size, 0, &data_read) } || data_read != size) {
                    stop("The program could not be copied to the entry point");
                }
            }
        }
        const ep = _.entry_point.slice();
        const ep_ptr: ([*]const u8!)? = if (ep.len == 0) null else ep.ptr;
        if (_.print_values_mode == 0) {
            const ts = text.slice();
            const tp: ([*]const u8!)? = if (ts.len == 0) null else ts.ptr;
            if (!unsafe { Bun__Fuzzilli__writeFile(ep_ptr, ep.len, tp, ts.len) }) {
                stop("The program could not be copied to the entry point");
            }
        } else {
            let prefix_s: []const u8 = PRINT_VALUES;
            if (_.print_values_mode > 1) {
                let det = RawBytes{ ptr: null, len: 0 };
                unsafe { Bun__Fuzzilli__printValuesDetail(&det); }
                if (det.len > 0) {
                    if (dp := det.ptr) prefix_s = unsafe { dp[0..det.len] };
                }
            }
            const ts = text.slice();
            const pp: ([*]const u8!)? = if (prefix_s.len == 0) null else prefix_s.ptr;
            const tp: ([*]const u8!)? = if (ts.len == 0) null else ts.ptr;
            let printed_raw = RawBytes{ ptr: null, len: 0 };
            if (!unsafe { Bun__Fuzzilli__appendTopLevelPrints(pp, prefix_s.len, tp, ts.len, &printed_raw) }) {
                stop("The program could not be copied to the entry point");
            }
            const printed = OwnedBytes{ raw: printed_raw };
            const ps = printed.slice();
            const psp: ([*]const u8!)? = if (ps.len == 0) null else ps.ptr;
            if (!unsafe { Bun__Fuzzilli__writeFile(ep_ptr, ep.len, psp, ps.len) }) {
                stop("The program could not be copied to the entry point");
            }
        }
        if (containsBytes(text.slice(), CRASH_REQUEST)) {
            stop("The program asked for a crash");
        }
    }

    fn collectPrograms(folder: []const u8) {
        const ext = extensionOf(_.entry_point.slice());
        const pid = u64(unsafe { Bun__Fuzzilli__getpid() });
        let number: u64 = 0;
        while (true) : (number += 1) {
            _.receiveProgram();
            let pid_buf: [24]u8 = undefined;
            let num_buf: [24]u8 = undefined;
            const pid_len = formatU64Decimal(&pid_buf, pid);
            const num_len = formatU64Decimal(&num_buf, number);
            if (p1 := OwnedBytes.concat2(folder, "/")) {
                if (p2 := OwnedBytes.concat2(p1.slice(), pid_buf[0..pid_len])) {
                    if (p3 := OwnedBytes.concat2(p2.slice(), "-")) {
                        if (p4 := OwnedBytes.concat2(p3.slice(), num_buf[0..num_len])) {
                            if (dst := OwnedBytes.concat2(p4.slice(), ext)) {
                                const ep = _.entry_point.slice();
                                const ds = dst.slice();
                                if (!unsafe { Bun__Fuzzilli__rename(ep.ptr, ep.len, ds.ptr, ds.len) }) {
                                    stop("The program could not be moved to BUN_FUZZILLI_COLLECTS_PROGRAMS");
                                }
                            }
                        }
                    }
                }
            }
            if (number >= MAX_COLLECTED_PROGRAMS) {
                const old_num = number - MAX_COLLECTED_PROGRAMS;
                let old_buf: [24]u8 = undefined;
                const old_len = formatU64Decimal(&old_buf, old_num);
                if (q1 := OwnedBytes.concat2(folder, "/")) {
                    if (q2 := OwnedBytes.concat2(q1.slice(), pid_buf[0..pid_len])) {
                        if (q3 := OwnedBytes.concat2(q2.slice(), "-")) {
                            if (q4 := OwnedBytes.concat2(q3.slice(), old_buf[0..old_len])) {
                                if (old_path := OwnedBytes.concat2(q4.slice(), ext)) {
                                    const os = old_path.slice();
                                    while (unsafe { Bun__Fuzzilli__exists(os.ptr, os.len) }) {
                                        unsafe { Bun__Fuzzilli__sleepMs(20); }
                                    }
                                }
                            }
                        }
                    }
                }
            }
            const zero = encodeU32LE(0);
            if (!unsafe { Bun__Fuzzilli__writeAll(CONTROL_WRITE, &zero[0], 4) }) {
                break;
            }
        }
        unsafe { Bun__Fuzzilli__exit(0); }
    }

    fn keepProgramThatStoppedTheCompiler(signal: u32) {
        const ep = _.entry_point.slice();
        let prog_raw = RawBytes{ ptr: null, len: 0 };
        const ep_ptr: ([*]const u8!)? = if (ep.len == 0) null else ep.ptr;
        * = unsafe { Bun__Fuzzilli__readFile(ep_ptr, ep.len, &prog_raw) };
        const program = OwnedBytes{ raw: prog_raw };
        const stderr = readStderrOfThisProgram();
        const err_s = stderr.slice();
        const first_len = if (err_s.len < 300) err_s.len else 300;
        let sig_buf: [24]u8 = undefined;
        const sig_len = formatU64Decimal(&sig_buf, u64(signal));
        if (kind := OwnedBytes.concat2("compiler-signal-", sig_buf[0..sig_len])) {
            const ks = kind.slice();
            const ps = program.slice();
            const p_ptr: ([*]const u8!)? = if (ps.len == 0) null else ps.ptr;
            const e_ptr: ([*]const u8!)? = if (err_s.len == 0) null else err_s.ptr;
            unsafe {
                Bun__Fuzzilli__keepFind(ks.ptr, ks.len, e_ptr, first_len, p_ptr, ps.len, e_ptr, err_s.len);
            }
        }
    }

    /// Forks once per program from Fuzzilli; child returns to compile/run, parent reports wait status.
    fn forkForEachProgram() {
        unsafe { Bun__REPRL__resetCoverage(); }
        unsafe { Bun__Fuzzilli__suspendAsanScavenger(); }
        let counts: [512]u64 = undefined;
        let ci: usize = 0;
        while (ci < 512) : (ci += 1) {
            counts[ci] = 0;
        }
        let program_count: u64 = 0;
        while (true) {
            _.receiveProgram();
            unsafe { Bun__Fuzzilli__outputFlush(); }
            const child_pid = unsafe { Bun__Fuzzilli__fork() };
            if (child_pid == 0) {
                unsafe { Bun__Fuzzilli__setParentDeathSigkill(); }
                unsafe { Bun__Fuzzilli__limitCpuTime(_.cpu_seconds); }
                const rss = unsafe { Bun__Fuzzilli__residentBytes() };
                unsafe { Bun__Fuzzilli__setResidentBytesAtStart(if (rss > 1) rss else 1); }
                if (!unsafe { Bun__Fuzzilli__startMemoryWatcher(_.memory_bytes) }) {
                    stop("The thread that watches memory could not be started");
                }
                return;
            }
            let ended: i32 = 0;
            if (child_pid < 0 || unsafe { Bun__Fuzzilli__waitpid(child_pid, &ended) } != child_pid) {
                stop("The process for a program could not be started");
            }
            const term_sig = u32(ended & 0x7F);
            const signaled = term_sig != 0 && term_sig != 0x7F;
            const exit_code = u32((ended >> 8) & 0xFF);
            const status: u32 = if (signaled)
                term_sig
            else if (exit_code > FINDING_EXIT_CODE)
                exit_code - FINDING_EXIT_CODE
            else
                exit_code << 8;
            const index: usize = if (signaled)
                256 + usize(status & 255)
            else
                usize(exit_code & 255);
            if (signaled) {
                _.keepProgramThatStoppedTheCompiler(status);
            }
            counts[index] += 1;
            program_count += 1;
            const status_bytes = encodeU32LE(status);
            if (!unsafe { Bun__Fuzzilli__writeAll(CONTROL_WRITE, &status_bytes[0], 4) }) {
                unsafe { Bun__Fuzzilli__exit(0); }
                return;
            }
        }
    }
}

pub fn compilePrograms(ctx: ContextHandle) {
    if (unsafe { Bun__Fuzzilli__ctxEntryPointCount(ctx) } != 1) {
        stop("Expected one entry point: the file that each program is written to");
    }
    let ep_raw = RawBytes{ ptr: null, len: 0 };
    unsafe { Bun__Fuzzilli__ctxGetEntryPoint(ctx, &ep_raw); }
    const orig_ep = rawSlice(ep_raw);

    let placeholder = OwnedBytes{ raw: RawBytes{ ptr: null, len: 0 } };
    if (ph := addPrefix(orig_ep, "empty.")) {
        placeholder = move ph;
    } else {
        stop("The entry point could not be written");
    }
    let prefixed_ep = OwnedBytes{ raw: RawBytes{ ptr: null, len: 0 } };
    if (pe := addPrefix(orig_ep, "")) {
        prefixed_ep = move pe;
    } else {
        stop("The entry point could not be written");
    }
    const pep_s = prefixed_ep.slice();
    unsafe { Bun__Fuzzilli__ctxSetEntryPoint(ctx, pep_s.ptr, pep_s.len); }

    let outcomes_path = OwnedBytes{ raw: RawBytes{ ptr: null, len: 0 } };
    let out_env = RawBytes{ ptr: null, len: 0 };
    const out_key = "BUN_FUZZILLI_OUTCOMES";
    if (unsafe { Bun__Fuzzilli__getenv(out_key.ptr, out_key.len, &out_env) }) {
        const folder = rawSlice(out_env);
        let pid_buf: [24]u8 = undefined;
        const pid_len = formatU64Decimal(&pid_buf, u64(unsafe { Bun__Fuzzilli__getpid() }));
        if (p1 := OwnedBytes.concat2(folder, "/")) {
            if (p2 := OwnedBytes.concat2(p1.slice(), pid_buf[0..pid_len])) {
                if (p3 := OwnedBytes.concat2(p2.slice(), ".outcomes")) {
                    outcomes_path = move p3;
                }
            }
        }
    }

    const pv_limit = readLimit("BUN_FUZZILLI_PRINTS_VALUES", 1);
    const pv_mode: u8 = if (pv_limit == 0) 0 else if (pv_limit == 1) 1 else 2;
    const cpu_sec = readLimit("BUN_FUZZILLI_CPU_SECONDS", DEFAULT_CPU_SECONDS);
    const mem_mb = readLimit("BUN_FUZZILLI_MEMORY_MEGABYTES", DEFAULT_MEMORY_MEGABYTES);
    let fuzz_chan = FuzzChannel{
        entry_point: move prefixed_ep,
        cpu_seconds: cpu_sec,
        memory_bytes: u64(mem_mb) << 20,
        outcomes_path: move outcomes_path,
        print_values_mode: pv_mode,
    };

    let collect_env = RawBytes{ ptr: null, len: 0 };
    const collect_key = "BUN_FUZZILLI_COLLECTS_PROGRAMS";
    if (unsafe { Bun__Fuzzilli__getenv(collect_key.ptr, collect_key.len, &collect_env) }) {
        const folder = rawSlice(collect_env);
        fuzz_chan.greet();
        fuzz_chan.collectPrograms(folder);
        return;
    }

    const runs_programs = readLimit("BUN_FUZZILLI_RUNS_PROGRAMS", 1) != 0;
    const run_limits = RunLimits{
        cpu_seconds: readLimit("BUN_FUZZILLI_RUN_CPU_SECONDS", DEFAULT_RUN_CPU_SECONDS),
        wall_seconds: readLimit("BUN_FUZZILLI_RUN_WALL_SECONDS", DEFAULT_RUN_WALL_SECONDS),
        memory_bytes: u64(readLimit("BUN_FUZZILLI_RUN_MEMORY_MEGABYTES", DEFAULT_RUN_MEMORY_MEGABYTES)) << 20,
    };

    let jit_env = RawBytes{ ptr: null, len: 0 };
    const jit_key = "BUN_JSC_useJIT";
    const has_jit = unsafe { Bun__Fuzzilli__getenv(jit_key.ptr, jit_key.len, &jit_env) };
    const jit_val = rawSlice(jit_env);
    if (!has_jit || !std.mem.eql(u8, jit_val, "0")) {
        stop("Expected BUN_JSC_useJIT=0 in the environment");
    }

    fuzz_chan.greet();
    unsafe { Bun__Fuzzilli__runRegionsInline(); }
    unsafe { Bun__Fuzzilli__growStackTo(u64(Bun__Fuzzilli__loweringStackSize())); }

    const ph_s = placeholder.slice();
    const ep_s = fuzz_chan.entry_point.slice();
    if (!unsafe { Bun__Fuzzilli__writeFile(ph_s.ptr, ph_s.len, null, 0) }
        || !unsafe { Bun__Fuzzilli__writeFile(ep_s.ptr, ep_s.len, null, 0) })
    {
        stop("The entry point could not be written");
    }

    unsafe { Bun__Fuzzilli__ctxSetRunsInPlace(ctx, runs_programs); }

    let warm_raw = RawBytes{ ptr: null, len: 0 };
    if (!unsafe { Bun__Fuzzilli__ctxCompileGraph(ctx, &warm_raw) }) {
        unsafe { Bun__Fuzzilli__ctxPrintLog(ctx); }
        stop("An empty program could not be compiled");
    }
    const warm_graph = OwnedBytes{ raw: warm_raw };
    * = warm_graph.slice().len;

    unsafe { Bun__Fuzzilli__ctxSetPreload(ctx, ph_s.ptr, ph_s.len, &fuzz_chan, null); }

    let graph_raw = RawBytes{ ptr: null, len: 0 };
    let has_graph = unsafe { Bun__Fuzzilli__ctxCompileGraph(ctx, &graph_raw) };
    if (unsafe { Bun__Fuzzilli__ctxReportsInternalError(ctx) }
        && unsafe { Bun__Fuzzilli__ctxSetOmitsBuiltinModules(ctx, false) })
    {
        const drop_prev = OwnedBytes{ raw: graph_raw };
        * = drop_prev.slice().len;
        graph_raw = RawBytes{ ptr: null, len: 0 };
        has_graph = unsafe { Bun__Fuzzilli__ctxCompileGraph(ctx, &graph_raw) };
    }
    const graph = OwnedBytes{ raw: graph_raw };
    if (!has_graph) {
        unsafe { Bun__Fuzzilli__ctxPrintLog(ctx); }
    }
    if (unsafe { Bun__Fuzzilli__ctxReportsInternalError(ctx) }) {
        stop("The compiler reported an internal error");
    }
    unsafe { Bun__Fuzzilli__outputFlush(); }

    let exit_code: u8 = VERDICT_REFUSED;
    if (has_graph) {
        if (!runs_programs) {
            exit_code = VERDICT_SAME;
        } else {
            let prog_text_raw = RawBytes{ ptr: null, len: 0 };
            * = unsafe { Bun__Fuzzilli__readFile(ep_s.ptr, ep_s.len, &prog_text_raw) };
            const prog_text = OwnedBytes{ raw: prog_text_raw };
            const pt_s = prog_text.slice();
            const pt_ptr: ([*]const u8!)? = if (pt_s.len == 0) null else pt_s.ptr;
            const graph_fd = writeToUnnamedFile(graph.slice());
            exit_code = unsafe {
                Bun__Fuzzilli__compareWithPlainBun(ep_s.ptr, ep_s.len, pt_ptr, pt_s.len, graph_fd, &run_limits)
            };
        }
    }
    unsafe { Bun__Fuzzilli__rawExit(i32(exit_code)); }
}
