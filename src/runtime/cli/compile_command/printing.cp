// Source: bun-v1.5.0 src/runtime/cli/compile_command/printing.rs | Eco: standalone

//! Terminal output, error formatting, and summary reporting for `compile_command`.

pub type LogHandle = *!?;
pub type CompileTargetHandle = *!?;
pub type CompileFailureHandle = *!?;
pub type ReportMessagesHandle = *!?;
pub type PathBufferHandle = *!?;
pub type CompileOutcomeHandle = *!?;

pub enum RequestOrigin: u8 {
    CompileCommand = 0,
    BuildFlag = 1,
    BuildApi = 2,
}

pub enum CompiledOutput: u8 {
    Executable = 0,
    ProgramFile = 1,
}

pub enum LineFormat: u8 {
    Text = 0,
    Json = 1,
}

@c pub struct RawBuf {
    ptr: ([*]u8!)?,
    len: usize,
    cap: usize,
}

@c pub struct RawSlice {
    ptr: ([*]const u8!)?,
    len: usize,
}

@c pub struct ExecutableDetails {
    size: u64,
    has_trim_summary: bool,
    has_requested_cut_bytes: bool,
    requested_cut_bytes: u64,
    has_build_id: bool,
    build_id: RawSlice,
}

@c pub struct ExecutableSize {
    bytes: u64,
    has_trimmed_bytes: bool,
    trimmed_bytes: u64,
}

@c pub struct BuildRowsInput {
    bundle_time_ns: u64,
    check_time_ns: u64,
    compile_time_ns: u64,
    module_count: u64,
    line_count: u64,
    untyped_file_count: u64,
    outfile: RawSlice,
    has_executable: bool,
    executable: ExecutableSize,
    has_build_id: bool,
    build_id_hex: RawSlice,
}

@c pub struct OutcomeFields {
    compiler_called_at: i128,
    load_time_ns: u64,
    check_time_ns: u64,
    module_count: u32,
    line_count: u64,
    untyped_file_count: u64,
    has_executable: bool,
    executable: ExecutableDetails,
    report_messages: ReportMessagesHandle,
    trim_log_count: usize,
    summary: RawSlice,
}

pub @c {
    fn Bun__Printing__alloc(cap: usize): ([*]u8!)?;
    fn Bun__Printing__realloc(ptr: ([*]u8!)?, old_cap: usize, new_cap: usize): ([*]u8!)?;
    fn Bun__Printing__free(ptr: ([*]u8!)?, cap: usize);

    fn Bun__Ast__Log__print(log: LogHandle, out: *RawBuf!);
    fn Bun__Core__Output__writeAll(ptr: ([*]const u8!)?, len: usize);
    fn Bun__Core__Output__writeErrorAll(ptr: ([*]const u8!)?, len: usize);
    fn Bun__Core__Output__errGeneric(ptr: ([*]const u8!)?, len: usize);
    fn Bun__Core__Output__prettyErrorln(ptr: ([*]const u8!)?, len: usize);
    fn Bun__Core__Output__flush();
    fn Bun__Core__Output__enableAnsiColorsStdout(): bool;
    fn Bun__Core__Output__enableAnsiColorsStderr(): bool;
    fn Bun__Core__Global__exit(code: u32): noreturn;
    fn Bun__Cli__startTime(): i128;

    fn Bun__Paths__Pool__get(): PathBufferHandle;
    fn Bun__Paths__Pool__put(buf: PathBufferHandle);
    fn Bun__Core__getcwd(buf: PathBufferHandle, out: *RawSlice!): bool;
    fn Bun__Aot__report__shortenMessagePaths(
        messages: ReportMessagesHandle,
        dir_ptr: ([*]const u8!)?,
        dir_len: usize,
    );
    fn Bun__Aot__report__writeMessages(
        messages: ReportMessagesHandle,
        ansi_colors: bool,
        out: *RawBuf!,
    );
    fn Bun__Aot__report__writeLines(
        messages: ReportMessagesHandle,
        format: u8,
        out: *RawBuf!,
    );
    fn Bun__Aot__report__dropMessages(messages: ReportMessagesHandle);

    fn Bun__CompileFailure__writeMessage(
        failure: CompileFailureHandle,
        origin: u8,
        target: CompileTargetHandle,
        out: *RawBuf!,
    );
    fn Bun__Aot__report__formatExecutableSize(size: *const ExecutableSize!, out: *RawBuf!);
    fn Bun__Aot__report__writeBuildRows(
        rows: *const BuildRowsInput!,
        ansi_colors: bool,
        out: *RawBuf!,
    );
    fn Bun__Aot__report__writeNoteRow(
        label_ptr: ([*]const u8!)?,
        label_len: usize,
        cmd_ptr: ([*]const u8!)?,
        cmd_len: usize,
        ansi_colors: bool,
        out: *RawBuf!,
    );
    fn Bun__CrashHandler__writeBuildIdHex(
        id_ptr: ([*]const u8!)?,
        id_len: usize,
        out: *RawBuf!,
    );
    fn Bun__Cli__RunCompiled__commandThatRunsProgramFile(
        outfile_ptr: ([*]const u8!)?,
        outfile_len: usize,
        out: *RawBuf!,
    );

    fn Bun__CompileOutcome__inspect(outcome: CompileOutcomeHandle, out: *OutcomeFields!);
    fn Bun__CompileOutcome__trimLogLine(
        outcome: CompileOutcomeHandle,
        index: usize,
        out: *RawSlice!,
    );
    fn Bun__CompileOutcome__takeReportMessages(outcome: CompileOutcomeHandle): ReportMessagesHandle;
    fn Bun__CompileOutcome__drop(outcome: CompileOutcomeHandle);
}

/// Owned growable byte buffer with deterministic RAII cleanup.
pub struct ByteBuffer {
    raw: RawBuf = RawBuf{ ptr: null, len: 0, cap: 0 },

    fn slice(): []const u8 {
        if (_.raw.len == 0) return "";
        if (p := _.raw.ptr) {
            return unsafe { p[0.._.raw.len] };
        }
        return "";
    }

    fn appendSlice(*_, bytes: []const u8) {
        if (bytes.len == 0) return;
        const needed = _.raw.len + bytes.len;
        if (needed > _.raw.cap) {
            let new_cap: usize = if (_.raw.cap == 0) 128 else _.raw.cap * 2;
            while (new_cap < needed) {
                new_cap = new_cap * 2;
            }
            const next_ptr = if (_.raw.ptr == null)
                unsafe { Bun__Printing__alloc(new_cap) }
            else
                unsafe { Bun__Printing__realloc(_.raw.ptr, _.raw.cap, new_cap) };
            if (next_ptr == null) return;
            _.raw.ptr = next_ptr;
            _.raw.cap = new_cap;
        }
        if (p := _.raw.ptr) {
            unsafe { @memcpy(p[_.raw.len..needed], bytes); }
            _.raw.len = needed;
        }
    }

    fn appendByte(*_, b: u8) {
        const arr: [1]u8 = [b];
        _.appendSlice(arr[0..]);
    }

    ~init() {
        if (p := _.raw.ptr) {
            const c = _.raw.cap;
            _.raw.ptr = null;
            _.raw.len = 0;
            _.raw.cap = 0;
            unsafe { Bun__Printing__free(p, c); }
        }
    }
}

/// RAII guard for a pooled path buffer.
struct PathBufferGuard {
    handle: PathBufferHandle = null,

    ~init() {
        if (_.handle != null) {
            const h = _.handle;
            _.handle = null;
            unsafe { Bun__Paths__Pool__put(h); }
        }
    }
}

/// RAII guard for owned `Vec<ReportMessage>`.
pub struct ReportMessagesGuard {
    handle: ReportMessagesHandle = null,

    ~init() {
        if (_.handle != null) {
            const h = _.handle;
            _.handle = null;
            unsafe { Bun__Aot__report__dropMessages(h); }
        }
    }
}

/// RAII guard for owned `CompileOutcome`.
pub struct CompileOutcomeGuard {
    handle: CompileOutcomeHandle = null,

    ~init() {
        if (_.handle != null) {
            const h = _.handle;
            _.handle = null;
            unsafe { Bun__CompileOutcome__drop(h); }
        }
    }
}

pub fn printLog(log: LogHandle) {
    let text = ByteBuffer{};
    unsafe { Bun__Ast__Log__print(log, &text.raw); }
    const s = text.slice();
    unsafe { Bun__Core__Output__writeErrorAll(if (s.len == 0) null else s.ptr, s.len); }
}

/// A report names a file of the program as the lines around it do: from the working directory.
pub fn printReportMessages(move messages: ReportMessagesGuard) {
    let path_buf = PathBufferGuard{ handle: unsafe { Bun__Paths__Pool__get() } };
    let dir = RawSlice{ ptr: null, len: 0 };
    if (unsafe { Bun__Core__getcwd(path_buf.handle, &dir) }) {
        unsafe { Bun__Aot__report__shortenMessagePaths(messages.handle, dir.ptr, dir.len); }
    }
    let text = ByteBuffer{};
    const ansi = unsafe { Bun__Core__Output__enableAnsiColorsStderr() };
    unsafe { Bun__Aot__report__writeMessages(messages.handle, ansi, &text.raw); }
    const s = text.slice();
    unsafe { Bun__Core__Output__writeErrorAll(if (s.len == 0) null else s.ptr, s.len); }
}

pub fn printErrorAndNotes(message: []const u8) {
    let i: usize = 0;
    let first = true;
    while (i < message.len) {
        // Skip empty tokens (matching `strings::tokenize(message, b"\n")`).
        while (i < message.len && message[i] == '\n') {
            i += 1;
        }
        if (i >= message.len) break;
        const start = i;
        while (i < message.len && message[i] != '\n') {
            i += 1;
        }
        const line = message[start..i];
        if (first) {
            first = false;
            unsafe { Bun__Core__Output__errGeneric(line.ptr, line.len); }
        } else {
            unsafe { Bun__Core__Output__prettyErrorln(line.ptr, line.len); }
        }
    }
}

pub fn exitWithFailure(
    log: LogHandle,
    origin: RequestOrigin,
    target: CompileTargetHandle,
    failure: CompileFailureHandle,
): noreturn {
    printFailure(log, origin, target, failure);
    unsafe { Bun__Core__Global__exit(1); }
}

pub fn printFailure(
    log: LogHandle,
    origin: RequestOrigin,
    target: CompileTargetHandle,
    failure: CompileFailureHandle,
) {
    printLog(log);
    let message = ByteBuffer{};
    unsafe {
        Bun__CompileFailure__writeMessage(failure, @intFromEnum(origin), target, &message.raw);
    }
    printErrorAndNotes(message.slice());
    unsafe { Bun__Core__Output__flush(); }
}

fn sizeOf(executable: ExecutableDetails): ExecutableSize {
    return ExecutableSize{
        bytes: executable.size,
        has_trimmed_bytes: executable.has_trim_summary && executable.has_requested_cut_bytes,
        trimmed_bytes: executable.requested_cut_bytes,
    };
}

pub fn writeTrimmedSize(executable: ExecutableDetails, out: *ByteBuffer) {
    if (executable.has_trim_summary) {
        out.appendSlice("  ");
        const sz = sizeOf(executable);
        unsafe { Bun__Aot__report__formatExecutableSize(&sz, &out.raw); }
    }
}

pub fn timeSinceStart(timestamp: i128): u64 {
    const start = unsafe { Bun__Cli__startTime() };
    const nanoseconds = timestamp -| start;
    if (nanoseconds < 0) return 0;
    const max_u64: i128 = std.math.maxInt(u64);
    if (nanoseconds > max_u64) return 0;
    return @intCast(nanoseconds);
}

pub fn printOutcome(
    log: LogHandle,
    move outcome: CompileOutcomeGuard,
    outfile: []const u8,
    output: CompiledOutput,
    finished: i128,
): noreturn {
    printLog(log);

    let info = OutcomeFields{
        compiler_called_at: 0,
        load_time_ns: 0,
        check_time_ns: 0,
        module_count: 0,
        line_count: 0,
        untyped_file_count: 0,
        has_executable: false,
        executable: ExecutableDetails{
            size: 0,
            has_trim_summary: false,
            has_requested_cut_bytes: false,
            requested_cut_bytes: 0,
            has_build_id: false,
            build_id: RawSlice{ ptr: null, len: 0 },
        },
        report_messages: null,
        trim_log_count: 0,
        summary: RawSlice{ ptr: null, len: 0 },
    };
    unsafe { Bun__CompileOutcome__inspect(outcome.handle, &info); }

    const whole_build = timeSinceStart(finished);
    const load_plus_call = timeSinceStart(info.compiler_called_at) +| info.load_time_ns;
    const bundle_time = if (load_plus_call < whole_build) load_plus_call else whole_build;
    const after_bundle = whole_build - bundle_time;
    const check_time = if (info.check_time_ns < after_bundle) info.check_time_ns else after_bundle;
    const compile_time = after_bundle - check_time;

    let build_id_hex = ByteBuffer{};
    const has_build_id = info.has_executable && info.executable.has_build_id;
    if (has_build_id) {
        unsafe {
            Bun__CrashHandler__writeBuildIdHex(
                info.executable.build_id.ptr,
                info.executable.build_id.len,
                &build_id_hex.raw,
            );
        }
    }

    const hex_slice = build_id_hex.slice();
    const rows_input = BuildRowsInput{
        bundle_time_ns: bundle_time,
        check_time_ns: check_time,
        compile_time_ns: compile_time,
        module_count: info.module_count,
        line_count: info.line_count,
        untyped_file_count: info.untyped_file_count,
        outfile: RawSlice{ ptr: if (outfile.len == 0) null else outfile.ptr, len: outfile.len },
        has_executable: info.has_executable,
        executable: sizeOf(info.executable),
        has_build_id: has_build_id,
        build_id_hex: RawSlice{
            ptr: if (hex_slice.len == 0) null else hex_slice.ptr,
            len: hex_slice.len,
        },
    };

    let rows = ByteBuffer{};
    const stdout_colors = unsafe { Bun__Core__Output__enableAnsiColorsStdout() };
    unsafe { Bun__Aot__report__writeBuildRows(&rows_input, stdout_colors, &rows.raw); }

    if (output == .ProgramFile && info.has_executable) {
        let cmd = ByteBuffer{};
        unsafe {
            Bun__Cli__RunCompiled__commandThatRunsProgramFile(
                if (outfile.len == 0) null else outfile.ptr,
                outfile.len,
                &cmd.raw,
            );
        }
        const cmd_s = cmd.slice();
        const label = "run with";
        unsafe {
            Bun__Aot__report__writeNoteRow(
                label.ptr,
                label.len,
                if (cmd_s.len == 0) null else cmd_s.ptr,
                cmd_s.len,
                stdout_colors,
                &rows.raw,
            );
        }
    }

    const rows_s = rows.slice();
    unsafe {
        Bun__Core__Output__writeAll(if (rows_s.len == 0) null else rows_s.ptr, rows_s.len);
        Bun__Core__Output__flush();
    }

    let json_reports = ByteBuffer{};
    unsafe {
        Bun__Aot__report__writeLines(
            info.report_messages,
            @intFromEnum(LineFormat.Json),
            &json_reports.raw,
        );
    }
    const json_s = json_reports.slice();
    unsafe {
        Bun__Core__Output__writeAll(if (json_s.len == 0) null else json_s.ptr, json_s.len);
        Bun__Core__Output__flush();
    }

    let lines = ByteBuffer{};
    unsafe {
        Bun__Aot__report__writeLines(
            info.report_messages,
            @intFromEnum(LineFormat.Text),
            &lines.raw,
        );
    }

    const owned_reports = ReportMessagesGuard{
        handle: unsafe { Bun__CompileOutcome__takeReportMessages(outcome.handle) },
    };
    printReportMessages(move owned_reports);

    let idx: usize = 0;
    while (idx < info.trim_log_count) : (idx += 1) {
        let trim_line = RawSlice{ ptr: null, len: 0 };
        unsafe { Bun__CompileOutcome__trimLogLine(outcome.handle, idx, &trim_line); }
        if (trim_line.len > 0) {
            if (p := trim_line.ptr) {
                lines.appendSlice(unsafe { p[0..trim_line.len] });
            }
        }
        lines.appendByte('\n');
    }

    if (info.summary.len > 0) {
        if (p := info.summary.ptr) {
            lines.appendSlice(unsafe { p[0..info.summary.len] });
        }
    }

    const lines_s = lines.slice();
    unsafe {
        Bun__Core__Output__writeErrorAll(if (lines_s.len == 0) null else lines_s.ptr, lines_s.len);
        Bun__Core__Output__flush();
        Bun__Core__Global__exit(0);
    }
}
