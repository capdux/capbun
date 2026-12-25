// Source: bun-v1.5.0 src/runtime/cli/check_command/compile_check.rs | Eco: standalone

//! `bun check --aot` driver, argument validation, context setup, and plain/pretty reporting.

pub type ContextDataHandle = *!?;
pub type LogHandle = *!?;
pub type OptionsHandle = *!?;
pub type CommandLineHandle = *!?;
pub type OptionErrorHandle = *!?;
pub type CompileFailureHandle = *!?;
pub type CompileOutcomeHandle = *!?;
pub type ReportMessagesHandle = *!?;

pub const EXPLAIN_RUNTIME_USE: u32 = 1 << 0;

pub enum Mode: u8 {
    Development = 0,
    Production = 1,
}

pub enum Layout: u8 {
    Plain = 0,
    Pretty = 1,
    Agent = 2,
}

pub enum LogKind: u8 {
    Err = 0,
    Warn = 1,
    Note = 2,
    Debug = 3,
    Verbose = 4,
}

pub enum RequestedNodeEnv: u8 {
    Development = 0,
    ProductionByDefault = 1,
}

pub enum DependencyTypeErrors: u8 {
    Listed = 0,
    Counted = 1,
}

pub enum LineFormat: u8 {
    Text = 0,
    Json = 1,
}

pub enum CompileStatus: u8 {
    TransportError = 0,
    Ok = 1,
    BuildFailed = 2,
    OtherFailure = 3,
}

@c pub struct RawBuf {
    ptr: ([*]u8!)?,
    len: usize,
    cap: usize,
}

@c pub struct RawBytes {
    ptr: ([*]u8!)?,
    len: usize,
}

@c pub struct RawSlice {
    ptr: ([*]const u8!)?,
    len: usize,
}

@c pub struct CheckOptionsView {
    explain_len: usize,
    has_code_generation_flag: bool,
    code_generation_flag: u8,
    defines_len: usize,
    trim: bool,
    mode: u8,
    threads: usize,
    all: bool,
    pretty: i8,
    command_line: CommandLineHandle,
}

@c pub struct CompileCallResult {
    status: u8,
    error_name: RawSlice,
    files_checked: u32,
    outcome: CompileOutcomeHandle,
    failure: CompileFailureHandle,
}

@c pub struct CompileOutcomeView {
    module_count: u32,
    line_count: u64,
    untyped_file_count: u64,
    unverified_dependency_file_count: u64,
    report_messages: ReportMessagesHandle,
    summary: RawSlice,
}

@c pub struct LogLocationView {
    file: RawSlice,
    line: i32,
    column: i32,
}

@c pub struct LogDataView {
    has_location: bool,
    location: LogLocationView,
    text: RawSlice,
}

pub @c {
    fn Bun__Check__allocBytes(cap: usize): ([*]u8!)?;
    fn Bun__Check__reallocBytes(ptr: ([*]u8!)?, old_cap: usize, new_cap: usize): ([*]u8!)?;
    fn Bun__Check__freeBytes(ptr: ([*]u8!)?, cap: usize);

    fn Bun__Check__usageError(ptr: ([*]const u8!)?, len: usize): noreturn;
    fn Bun__Check__workingDirectory(out: *RawBytes!);
    fn Bun__Check__cmdBuildFlag(cmd: CommandLineHandle): bool;
    fn Bun__Check__cmdCompilerOptionCount(cmd: CommandLineHandle): usize;
    fn Bun__Check__cmdCompilerOptionNameAt(cmd: CommandLineHandle, idx: usize, out: *RawSlice!);
    fn Bun__Check__cmdPathCount(cmd: CommandLineHandle): usize;

    fn Bun__Check__writeOptionError(err_handle: OptionErrorHandle, out: *RawBuf!);
    fn Bun__Check__applyCompileContext(
        ctx: ContextDataHandle,
        options: OptionsHandle,
        cwd_ptr: ([*]const u8!)?,
        cwd_len: usize,
        out_err: *OptionErrorHandle!,
        out_define_err: *RawSlice!,
    ): u8;

    fn Bun__Check__compileReportsOnly(ctx: ContextDataHandle): CompileCallResult;
    fn Bun__Check__printLog(ctx: ContextDataHandle);
    fn Bun__Check__printFailureAndExit(ctx: ContextDataHandle, failure: CompileFailureHandle): noreturn;
    fn Bun__Check__dropOutcome(outcome: CompileOutcomeHandle);
    fn Bun__Check__readOutcome(outcome: CompileOutcomeHandle, out: *CompileOutcomeView!);

    fn Bun__Check__styleLayoutForStdout(cwd_ptr: ([*]const u8!)?, cwd_len: usize, pretty: i8): u8;
    fn Bun__Check__ctxLog(ctx: ContextDataHandle): LogHandle;
    fn Bun__Check__logPrintStdout(log: LogHandle);
    fn Bun__Check__logHasErrors(log: LogHandle): bool;
    fn Bun__Check__logErrorCount(log: LogHandle): usize;
    fn Bun__Check__logDistinctErrorFileCount(log: LogHandle): usize;
    fn Bun__Check__logMsgCount(log: LogHandle): usize;
    fn Bun__Check__logMsgKindAt(log: LogHandle, idx: usize): u8;
    fn Bun__Check__logMsgDataAt(log: LogHandle, idx: usize, out: *LogDataView!);
    fn Bun__Check__logMsgNoteCountAt(log: LogHandle, idx: usize): usize;
    fn Bun__Check__logMsgNoteDataAt(log: LogHandle, msg_idx: usize, note_idx: usize, out: *LogDataView!);

    fn Bun__Check__reportWriteLines(messages: ReportMessagesHandle, format: u8, out: *RawBuf!);
    fn Bun__Check__printReportMessages(messages: ReportMessagesHandle);
    fn Bun__Check__timeSinceStart(now_ns: i128): u64;
    fn Bun__Check__nanoTimestamp(): i128;
    fn Bun__Check__formatLineCount(line_count: u64, out: *RawBuf!);
    fn Bun__Check__formatRate(line_count: u64, elapsed_ns: u64, out: *RawBuf!): bool;
    fn Bun__Check__formatUntypedFiles(untyped_count: u64, out: *RawBuf!): bool;
    fn Bun__Check__formatPlural(
        count: usize,
        singular_ptr: ([*]const u8!)?,
        singular_len: usize,
        plural_ptr: ([*]const u8!)?,
        plural_len: usize,
        out: *RawBuf!,
    );
    fn Bun__Check__isAbsolutePath(ptr: ([*]const u8!)?, len: usize): bool;
    fn Bun__Check__relativePath(
        cwd_ptr: ([*]const u8!)?,
        cwd_len: usize,
        file_ptr: ([*]const u8!)?,
        file_len: usize,
        out: *RawBytes!,
    );
    fn Bun__Check__writeEscapedControlChars(ptr: ([*]const u8!)?, len: usize, out: *RawBuf!);
    fn Bun__Check__writeEscapedControlCharsMultiline(ptr: ([*]const u8!)?, len: usize, out: *RawBuf!);
    fn Bun__Check__writeI32(val: i32, out: *RawBuf!);

    fn Bun__Check__outputWriteStdout(ptr: ([*]const u8!)?, len: usize);
    fn Bun__Check__outputWriteStderr(ptr: ([*]const u8!)?, len: usize);
    fn Bun__Check__outputErrGeneric(ptr: ([*]const u8!)?, len: usize);
    fn Bun__Check__outputPrettyErrorln(ptr: ([*]const u8!)?, len: usize);
    fn Bun__Check__outputFlush();
    fn Bun__Check__globalExit(code: u32): noreturn;
}

fn sliceFromRaw(raw: RawSlice): []const u8 {
    if (raw.len == 0) return "";
    if (p := raw.ptr) {
        return unsafe { p[0..raw.len] };
    }
    return "";
}

fn ptrOrNull(s: []const u8): ([*]const u8!)? {
    return if (s.len == 0) null else s.ptr;
}

fn eqBytes(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (a[i] != b[i]) return false;
    }
    return true;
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
                unsafe { Bun__Check__allocBytes(new_cap) }
            else
                unsafe { Bun__Check__reallocBytes(_.raw.ptr, _.raw.cap, new_cap) };
            if (next_ptr == null) return;
            _.raw.ptr = next_ptr;
            _.raw.cap = new_cap;
        }
        if (p := _.raw.ptr) {
            unsafe { @memcpy(p[_.raw.len..needed], bytes); }
            _.raw.len = needed;
        }
    }

    ~init() {
        if (p := _.raw.ptr) {
            const c = _.raw.cap;
            _.raw.ptr = null;
            _.raw.len = 0;
            _.raw.cap = 0;
            unsafe { Bun__Check__freeBytes(p, c); }
        }
    }
}

/// Owned byte slice with deterministic RAII cleanup.
pub struct OwnedBytes {
    ptr: ([*]u8!)? = null,
    len: usize = 0,

    static fn fromRaw(raw: RawBytes): OwnedBytes {
        return OwnedBytes{ ptr: raw.ptr, len: raw.len };
    }

    fn slice(): []const u8 {
        if (_.len == 0) return "";
        if (p := _.ptr) {
            return unsafe { p[0.._.len] };
        }
        return "";
    }

    ~init() {
        if (p := _.ptr) {
            const n = _.len;
            _.ptr = null;
            _.len = 0;
            unsafe { Bun__Check__freeBytes(p, n); }
        }
    }
}

struct OutcomeGuard {
    handle: CompileOutcomeHandle = null,

    ~init() {
        if (h := _.handle) {
            _.handle = null;
            unsafe { Bun__Check__dropOutcome(h); }
        }
    }
}

pub fn rejectFlagsRequiringAot(options: CheckOptionsView) {
    let offending: ([]const u8)? = null;
    if (options.explain_len > 0) {
        offending = "--explain";
    } else if (options.has_code_generation_flag) {
        offending = "--disallow-code-generation-from-strings";
    } else if (options.defines_len > 0) {
        offending = "--define";
    } else if (options.trim) {
        offending = "--trim";
    } else if (options.mode == @intFromEnum(Mode.Development)) {
        offending = "--development";
    }

    if (flag := offending) {
        let msg = ByteBuffer{};
        msg.appendSlice(flag);
        msg.appendSlice(" requires --aot");
        const s = msg.slice();
        unsafe { Bun__Check__usageError(ptrOrNull(s), s.len); }
    }
}

pub fn checkArguments(command_line: CommandLineHandle) {
    if (unsafe { Bun__Check__cmdBuildFlag(command_line) }) {
        const msg = "--aot does not support --build";
        unsafe { Bun__Check__usageError(msg.ptr, msg.len); }
    }
    const opt_count = unsafe { Bun__Check__cmdCompilerOptionCount(command_line) };
    let i: usize = 0;
    while (i < opt_count) : (i += 1) {
        let name_raw = RawSlice{ ptr: null, len: 0 };
        unsafe { Bun__Check__cmdCompilerOptionNameAt(command_line, i, &name_raw); }
        const name = sliceFromRaw(name_raw);
        if (!eqBytes(name, "pretty")) {
            let msg = ByteBuffer{};
            msg.appendSlice("--aot does not take compiler options (--");
            msg.appendSlice(name);
            msg.appendSlice("). It checks with the tsconfig.json that bun compile would use");
            const s = msg.slice();
            unsafe { Bun__Check__usageError(ptrOrNull(s), s.len); }
        }
    }
    if (unsafe { Bun__Check__cmdPathCount(command_line) } == 0) {
        const msg = "--aot needs an entry point: bun check --aot src/index.ts";
        unsafe { Bun__Check__usageError(msg.ptr, msg.len); }
    }
}

fn optionUsageError(err_handle: OptionErrorHandle): noreturn {
    let message = ByteBuffer{};
    unsafe { Bun__Check__writeOptionError(err_handle, &message.raw); }
    const s = message.slice();
    unsafe { Bun__Check__usageError(ptrOrNull(s), s.len); }
}

fn setCompileContext(ctx: ContextDataHandle, options: OptionsHandle, cwd: []const u8) {
    let opt_err: OptionErrorHandle = null;
    let define_err = RawSlice{ ptr: null, len: 0 };
    const status = unsafe {
        Bun__Check__applyCompileContext(
            ctx,
            options,
            ptrOrNull(cwd),
            cwd.len,
            &opt_err,
            &define_err,
        )
    };
    if (status == 1) {
        optionUsageError(opt_err);
    } else if (status == 2) {
        const err_s = sliceFromRaw(define_err);
        unsafe { Bun__Check__usageError(ptrOrNull(err_s), err_s.len); }
    }
}

pub fn exec(ctx: ContextDataHandle, options: OptionsHandle, view: CheckOptionsView): noreturn {
    let cwd_raw = RawBytes{ ptr: null, len: 0 };
    unsafe { Bun__Check__workingDirectory(&cwd_raw); }
    const cwd = OwnedBytes.fromRaw(cwd_raw);
    setCompileContext(ctx, options, cwd.slice());

    const res = unsafe { Bun__Check__compileReportsOnly(ctx) };
    if (res.status == @intFromEnum(CompileStatus.TransportError)) {
        unsafe { Bun__Check__printLog(ctx); }
        const err_s = sliceFromRaw(res.error_name);
        unsafe { Bun__Check__outputErrGeneric(ptrOrNull(err_s), err_s.len); }
        unsafe { Bun__Check__globalExit(1); }
    } else if (res.status == @intFromEnum(CompileStatus.Ok)) {
        const guard = OutcomeGuard{ handle: res.outcome };
        reportCompileCheck(ctx, view, cwd.slice(), guard.handle, 0);
    } else if (res.status == @intFromEnum(CompileStatus.BuildFailed)) {
        reportCompileCheck(ctx, view, cwd.slice(), null, res.files_checked);
    } else {
        unsafe { Bun__Check__printFailureAndExit(ctx, res.failure); }
    }
}

fn reportCompileCheck(
    ctx: ContextDataHandle,
    options: CheckOptionsView,
    cwd: []const u8,
    outcome_handle: CompileOutcomeHandle,
    files_checked_err: u32,
): noreturn {
    let has_outcome = outcome_handle != null;
    let outcome = CompileOutcomeView{
        module_count: 0,
        line_count: 0,
        untyped_file_count: 0,
        unverified_dependency_file_count: 0,
        report_messages: null,
        summary: RawSlice{ ptr: null, len: 0 },
    };
    if (has_outcome) {
        unsafe { Bun__Check__readOutcome(outcome_handle, &outcome); }
    }
    const files_checked: u32 = if (has_outcome) outcome.module_count else files_checked_err;
    const log = unsafe { Bun__Check__ctxLog(ctx) };

    let out = ByteBuffer{};
    const layout = unsafe {
        Bun__Check__styleLayoutForStdout(ptrOrNull(cwd), cwd.len, options.pretty)
    };
    if (layout == @intFromEnum(Layout.Plain)) {
        const msg_count = unsafe { Bun__Check__logMsgCount(log) };
        let i: usize = 0;
        while (i < msg_count) : (i += 1) {
            const kind_raw = unsafe { Bun__Check__logMsgKindAt(log, i) };
            let data = LogDataView{
                has_location: false,
                location: LogLocationView{ file: RawSlice{ ptr: null, len: 0 }, line: 0, column: 0 },
                text: RawSlice{ ptr: null, len: 0 },
            };
            unsafe { Bun__Check__logMsgDataAt(log, i, &data); }
            writePlainMessage(&out, kind_raw, data, cwd, "");

            const note_count = unsafe { Bun__Check__logMsgNoteCountAt(log, i) };
            let j: usize = 0;
            while (j < note_count) : (j += 1) {
                let note = LogDataView{
                    has_location: false,
                    location: LogLocationView{ file: RawSlice{ ptr: null, len: 0 }, line: 0, column: 0 },
                    text: RawSlice{ ptr: null, len: 0 },
                };
                unsafe { Bun__Check__logMsgNoteDataAt(log, i, j, &note); }
                writePlainMessage(&out, @intFromEnum(LogKind.Note), note, cwd, "  ");
            }
        }
    } else {
        unsafe { Bun__Check__logPrintStdout(log); }
    }

    if (has_outcome) {
        unsafe {
            Bun__Check__reportWriteLines(
                outcome.report_messages,
                @intFromEnum(LineFormat.Json),
                &out.raw,
            );
        }
    }
    const out_s = out.slice();
    unsafe { Bun__Check__outputWriteStdout(ptrOrNull(out_s), out_s.len); }

    if (unsafe { Bun__Check__logHasErrors(log) }) {
        const line = errorsLine(log, files_checked);
        const line_s = line.slice();
        unsafe { Bun__Check__outputPrettyErrorln(ptrOrNull(line_s), line_s.len); }
    } else if (has_outcome) {
        const clean_files = @as(u64, outcome.module_count) - outcome.unverified_dependency_file_count;
        const whole_check = unsafe {
            Bun__Check__timeSinceStart(Bun__Check__nanoTimestamp())
        };
        let summary_line = ByteBuffer{};
        summary_line.appendSlice("<green>✓<r> No type errors in ");
        const f_sing = "file";
        const f_plur = "files";
        unsafe {
            Bun__Check__formatPlural(
                @as(usize, clean_files),
                f_sing.ptr,
                f_sing.len,
                f_plur.ptr,
                f_plur.len,
                &summary_line.raw,
            );
        }
        summary_line.appendSlice(", ");
        unsafe { Bun__Check__formatLineCount(outcome.line_count, &summary_line.raw); }

        let rate_buf = ByteBuffer{};
        if (unsafe { Bun__Check__formatRate(outcome.line_count, whole_check, &rate_buf.raw) }) {
            summary_line.appendSlice(", ");
            summary_line.appendSlice(rate_buf.slice());
        }
        let untyped_buf = ByteBuffer{};
        if (unsafe { Bun__Check__formatUntypedFiles(outcome.untyped_file_count, &untyped_buf.raw) }) {
            summary_line.appendSlice(", ");
            summary_line.appendSlice(untyped_buf.slice());
        }
        const sum_s = summary_line.slice();
        unsafe { Bun__Check__outputPrettyErrorln(ptrOrNull(sum_s), sum_s.len); }
    } else {
        const failed_msg = "the build failed";
        unsafe { Bun__Check__outputErrGeneric(failed_msg.ptr, failed_msg.len); }
    }

    if (has_outcome) {
        let lines = ByteBuffer{};
        unsafe {
            Bun__Check__reportWriteLines(
                outcome.report_messages,
                @intFromEnum(LineFormat.Text),
                &lines.raw,
            );
            Bun__Check__printReportMessages(outcome.report_messages);
        }
        lines.appendSlice(sliceFromRaw(outcome.summary));
        const lines_s = lines.slice();
        unsafe { Bun__Check__outputWriteStderr(ptrOrNull(lines_s), lines_s.len); }
    }
    unsafe {
        Bun__Check__outputFlush();
        Bun__Check__globalExit(if (has_outcome) 0 else 1);
    }
}

/// The last line of plain `bun check`: sema/driver/format.rs.
fn errorsLine(log: LogHandle, files_checked: u32): ByteBuffer {
    const file_count = unsafe { Bun__Check__logDistinctErrorFileCount(log) };
    const err_count = unsafe { Bun__Check__logErrorCount(log) };
    let line = ByteBuffer{};
    line.appendSlice("Found ");
    const e_sing = "error";
    const e_plur = "errors";
    unsafe {
        Bun__Check__formatPlural(err_count, e_sing.ptr, e_sing.len, e_plur.ptr, e_plur.len, &line.raw);
    }
    const f_sing = "file";
    const f_plur = "files";
    if (file_count > 0) {
        line.appendSlice(" in ");
        unsafe {
            Bun__Check__formatPlural(file_count, f_sing.ptr, f_sing.len, f_plur.ptr, f_plur.len, &line.raw);
        }
    }
    if (files_checked > 0) {
        line.appendSlice(", checked ");
        unsafe {
            Bun__Check__formatPlural(
                @as(usize, files_checked),
                f_sing.ptr,
                f_sing.len,
                f_plur.ptr,
                f_plur.len,
                &line.raw,
            );
        }
    }
    return line;
}

fn writePlainMessage(
    out: *ByteBuffer,
    kind_raw: u8,
    data: LogDataView,
    cwd: []const u8,
    indent: []const u8,
) {
    let label: []const u8 = "";
    if (kind_raw == @intFromEnum(LogKind.Err)) {
        label = "error ";
    } else if (kind_raw == @intFromEnum(LogKind.Warn)) {
        label = "warning ";
    } else if (kind_raw == @intFromEnum(LogKind.Note)) {
        label = "";
    } else {
        return;
    }

    out.appendSlice(indent);
    if (data.has_location && data.location.line > 0) {
        const file = sliceFromRaw(data.location.file);
        if (unsafe { Bun__Check__isAbsolutePath(ptrOrNull(file), file.len) }) {
            let rel_raw = RawBytes{ ptr: null, len: 0 };
            unsafe {
                Bun__Check__relativePath(
                    ptrOrNull(cwd),
                    cwd.len,
                    ptrOrNull(file),
                    file.len,
                    &rel_raw,
                );
            }
            const rel = OwnedBytes.fromRaw(rel_raw);
            const rel_s = rel.slice();
            unsafe { Bun__Check__writeEscapedControlChars(ptrOrNull(rel_s), rel_s.len, &out.raw); }
        } else {
            unsafe { Bun__Check__writeEscapedControlChars(ptrOrNull(file), file.len, &out.raw); }
        }
        out.appendSlice("(");
        unsafe { Bun__Check__writeI32(data.location.line, &out.raw); }
        out.appendSlice(",");
        unsafe { Bun__Check__writeI32(data.location.column, &out.raw); }
        out.appendSlice("): ");
    }
    out.appendSlice(label);
    const text = sliceFromRaw(data.text);
    unsafe { Bun__Check__writeEscapedControlCharsMultiline(ptrOrNull(text), text.len, &out.raw); }
    out.appendSlice("\n");
}
