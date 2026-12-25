// Source: bun-v1.5.0 src/runtime/api/compile_ahead_of_time.rs | Eco: bun-only

//! Ahead-of-time compilation orchestration for `Bun.build({ compile: ... })`.

import builtin from "builtin";

pub type LogHandle = *!?;
pub type CompileOptionsHandle = *!?;
pub type JSBundlerConfigHandle = *!?;
pub type AotOptionsHandle = *!?;
pub type BundlerInputsHandle = *!?;
pub type OutputFileSliceHandle = *!?;
pub type EnvLoaderHandle = *!?;
pub type TrimPlanHandle = *!?;
pub type CompileOutcomeHandle = *!?;
pub type BuildResultHandle = *!?;
pub type ReportMessagesHandle = *!?;
pub type TrimLogLinesHandle = *!?;
pub type CompileFailureHandle = *!?;
pub type MetafileHandle = *!?;
pub type OutputEntryHandle = *!?;
pub type TargetHandle = *!?;
pub type AssetsHandle = *!?;
pub type DirFd = i32;

pub const STANDALONE_FLAG_DISABLE_DEFAULT_ENV_FILES: u32 = 1 << 0;
pub const STANDALONE_FLAG_DISABLE_AUTOLOAD_BUNFIG: u32 = 1 << 1;
pub const STANDALONE_FLAG_DISABLE_AUTOLOAD_TSCONFIG: u32 = 1 << 2;
pub const STANDALONE_FLAG_DISABLE_AUTOLOAD_PACKAGE_JSON: u32 = 1 << 3;

pub const REQUEST_ORIGIN_BUILD_API: u8 = 1;

pub err AotCompileError {
    CompileFailed,
    TrimPlanFailed,
    BuildFailed,
}

@c pub struct RawSlice {
    ptr: ([*]const u8!)?,
    len: usize,
}

@c pub struct RawOwnedBytes {
    ptr: ([*]u8!)?,
    len: usize,
}

@c pub struct WindowsOptionsC {
    hide_console: bool,
    has_icon: bool,
    icon: RawSlice,
    has_title: bool,
    title: RawSlice,
    has_publisher: bool,
    publisher: RawSlice,
    has_version: bool,
    version: RawSlice,
    has_description: bool,
    description: RawSlice,
    has_copyright: bool,
    copyright: RawSlice,
}

@c pub struct CompileRequestC {
    origin: u8,
    outfile: RawSlice,
    options: AotOptionsHandle,
    entry_points_ptr: ([*]const RawSlice!)?,
    entry_points_len: usize,
    bundler: BundlerInputsHandle,
    target: TargetHandle,
    has_executable_path: bool,
    executable_path: RawSlice,
    root_dir: DirFd,
    env: EnvLoaderHandle,
    windows: *const WindowsOptionsC!,
    exec_argv: RawSlice,
    flags: u32,
    jit_policy: u8,
    assets: AssetsHandle,
    metafile_json: RawSlice,
    metafile_markdown: RawSlice,
    embeds_source_maps: bool,
    log: LogHandle,
}

pub @c {
    fn Bun__AOT__freeBytes(ptr: ([*]u8!)?, len: usize);
    fn Bun__AOT__allocJoinPath(dir: RawSlice, rel: RawSlice, out: *RawOwnedBytes!);
    fn Bun__AOT__copyBytes(src: RawSlice, out: *RawOwnedBytes!);
    fn Bun__AOT__addNote(log: LogHandle, text: RawSlice);
    fn Bun__AOT__addError(log: LogHandle, text: RawSlice);
    fn Bun__AOT__addReportMessagesVerbose(log: LogHandle, msgs: ReportMessagesHandle);
    fn Bun__AOT__trimLogLinesLen(lines: TrimLogLinesHandle): usize;
    fn Bun__AOT__trimLogLinesGet(lines: TrimLogLinesHandle, idx: usize, out: *RawSlice!);

    fn Bun__AOT__planBundleTrimming(
        compile_options: CompileOptionsHandle,
        output_files: OutputFileSliceHandle,
        env: EnvLoaderHandle,
        flags: u32,
        out_plan: *TrimPlanHandle!,
        out_err_msg: *RawOwnedBytes!,
    ): bool;

    fn Bun__AOT__executablePath(
        config: JSBundlerConfigHandle,
        compile_options: CompileOptionsHandle,
        out: *RawOwnedBytes!,
    );
    fn Bun__AOT__dirname(path: RawSlice, out: *RawSlice!): bool;
    fn Bun__AOT__dirCwd(): DirFd;
    fn Bun__AOT__dirMakeOpenPath(
        root_dir: DirFd,
        dirname: RawSlice,
        out_dir: *DirFd!,
        out_err_name: *RawSlice!,
    ): bool;
    fn Bun__AOT__dirMakePathWindows(
        root_dir: DirFd,
        dirname: RawSlice,
        out_err_name: *RawSlice!,
    ): bool;
    fn Bun__AOT__dirClose(dir: DirFd);

    fn Bun__AOT__compileOptionsFlags(
        compile_options: CompileOptionsHandle,
        out_autoload_dotenv: *bool!,
        out_autoload_bunfig: *bool!,
        out_autoload_tsconfig: *bool!,
        out_autoload_package_json: *bool!,
    );
    fn Bun__AOT__compileOptionsWindows(compile_options: CompileOptionsHandle, out: *WindowsOptionsC!);
    fn Bun__AOT__compileOptionsTarget(compile_options: CompileOptionsHandle): TargetHandle;
    fn Bun__AOT__compileOptionsExecutablePath(compile_options: CompileOptionsHandle, out: *RawSlice!);
    fn Bun__AOT__compileOptionsExecArgv(compile_options: CompileOptionsHandle, out: *RawSlice!);
    fn Bun__AOT__compileOptionsJitPolicy(compile_options: CompileOptionsHandle): u8;
    fn Bun__AOT__compileOptionsAssets(compile_options: CompileOptionsHandle): AssetsHandle;

    fn Bun__AOT__configOutdir(config: JSBundlerConfigHandle, out: *RawSlice!);
    fn Bun__AOT__configMetafileJsonPath(config: JSBundlerConfigHandle, out: *RawSlice!);
    fn Bun__AOT__configMetafileMarkdownPath(config: JSBundlerConfigHandle, out: *RawSlice!);
    fn Bun__AOT__configEmbedsSourceMaps(config: JSBundlerConfigHandle): bool;

    fn Bun__AOT__bundlerLog(bundler: BundlerInputsHandle): LogHandle;
    fn Bun__AOT__bundlerEnv(bundler: BundlerInputsHandle): EnvLoaderHandle;

    fn Bun__AOT__isAotCompilerEnabled(): bool;
    fn Bun__AOT__compileToExecutable(
        req: *CompileRequestC!,
        out_outcome: *CompileOutcomeHandle!,
        out_failure: *CompileFailureHandle!,
    ): bool;
    fn Bun__AOT__writeFailureMessage(
        failure: CompileFailureHandle,
        origin: u8,
        target: TargetHandle,
        out_msg: *RawOwnedBytes!,
    );
    fn Bun__AOT__writeNoCompilerMessage(
        origin: u8,
        target: TargetHandle,
        out_msg: *RawOwnedBytes!,
    );
    fn Bun__AOT__dropFailure(failure: CompileFailureHandle);

    fn Bun__AOT__outcomeDrop(outcome: CompileOutcomeHandle);
    fn Bun__AOT__outcomeReportMessages(outcome: CompileOutcomeHandle): ReportMessagesHandle;
    fn Bun__AOT__outcomeTrimLogLines(outcome: CompileOutcomeHandle): TrimLogLinesHandle;
    fn Bun__AOT__outcomeDeveloperOptions(outcome: CompileOutcomeHandle, out: *RawSlice!);
    fn Bun__AOT__outcomeTakeFirstEntry(outcome: CompileOutcomeHandle): OutputEntryHandle;
    fn Bun__AOT__outcomeTakeMetafile(outcome: CompileOutcomeHandle): MetafileHandle;
    fn Bun__AOT__noEntryPointMessage(out: *RawSlice!);

    fn Bun__AOT__entrySetDestExecutable(entry: OutputEntryHandle, full_path: RawOwnedBytes);
    fn Bun__AOT__writeMetafileFiles(
        metafile: MetafileHandle,
        outdir: RawSlice,
        json_path: RawSlice,
        markdown_path: RawSlice,
    ): MetafileHandle;
    fn Bun__AOT__buildResultCreate(
        entry: OutputEntryHandle,
        metafile: MetafileHandle,
        metafile_markdown: MetafileHandle,
    ): BuildResultHandle;

    fn Bun__AOT__formatDirError(
        prefix: RawSlice,
        dirname: RawSlice,
        err_name: RawSlice,
        out: *RawOwnedBytes!,
    );
}

fn toRawSlice(s: string): RawSlice {
    return RawSlice{
        ptr: if (s.len == 0) null else s.ptr,
        len: s.len,
    };
}

fn fromRawSlice(r: RawSlice): string {
    if (r.len == 0) return "";
    if (p := r.ptr) {
        return unsafe { p[0..r.len] };
    }
    return "";
}

/// RAII wrapper for heap-allocated byte slices owned across FFI.
pub struct OwnedBytes {
    raw: RawOwnedBytes = RawOwnedBytes{ ptr: null, len: 0 },

    fn asSlice(): string {
        if (_.raw.len == 0) return "";
        if (p := _.raw.ptr) {
            return unsafe { p[0.._.raw.len] };
        }
        return "";
    }

    fn asRawSlice(): RawSlice {
        return toRawSlice(_.asSlice());
    }

    fn takeRaw(*_): RawOwnedBytes {
        const out = _.raw;
        _.raw = RawOwnedBytes{ ptr: null, len: 0 };
        return out;
    }

    ~init() {
        if (p := _.raw.ptr) {
            const n = _.raw.len;
            _.raw.ptr = null;
            _.raw.len = 0;
            unsafe { Bun__AOT__freeBytes(p, n); }
        }
    }
}

struct FailureGuard {
    handle: CompileFailureHandle = null,

    ~init() {
        if (_.handle != null) {
            const h = _.handle;
            _.handle = null;
            unsafe { Bun__AOT__dropFailure(h); }
        }
    }
}

struct ExecutableDestination {
    full_path: OwnedBytes,
    root_dir: DirFd,
    owns_root_dir: bool,
    outfile: OwnedBytes,
    flags: u32,
    windows: WindowsOptionsC,

    ~init() {
        if (_.owns_root_dir) {
            _.owns_root_dir = false;
            unsafe { Bun__AOT__dirClose(_.root_dir); }
        }
    }
}

pub struct CompiledExecutable {
    outcome: CompileOutcomeHandle = null,
    full_path: OwnedBytes = OwnedBytes{},

    fn takeOutcome(*_): CompileOutcomeHandle {
        const h = _.outcome;
        _.outcome = null;
        return h;
    }

    ~init() {
        if (_.outcome != null) {
            const h = _.outcome;
            _.outcome = null;
            unsafe { Bun__AOT__outcomeDrop(h); }
        }
    }
}

pub struct TrimPlanResult {
    plan: TrimPlanHandle = null,
    err_msg: OwnedBytes = OwnedBytes{},
    ok: bool = true,
}

pub struct CompileCallResult {
    executable: CompiledExecutable = CompiledExecutable{},
    err_msg: OwnedBytes = OwnedBytes{},
    ok: bool = true,
}

pub fn add_notes(log: LogHandle, lines: []const string) {
    for (line of lines) {
        unsafe { Bun__AOT__addNote(log, toRawSlice(line)); }
    }
}

pub fn plan_bundle_trimming(
    compile_options: CompileOptionsHandle,
    output_files: OutputFileSliceHandle,
    env: EnvLoaderHandle,
    flags: u32,
): TrimPlanResult {
    let plan: TrimPlanHandle = null;
    let err_raw = RawOwnedBytes{ ptr: null, len: 0 };
    const ok = unsafe {
        Bun__AOT__planBundleTrimming(
            compile_options,
            output_files,
            env,
            flags,
            &plan,
            &err_raw,
        )
    };
    return TrimPlanResult{
        plan: plan,
        err_msg: OwnedBytes{ raw: err_raw },
        ok: ok,
    };
}

fn add_compile_logs(
    log: LogHandle,
    report_messages: ReportMessagesHandle,
    trim_log_lines: TrimLogLinesHandle,
    developer_options: string,
) {
    unsafe { Bun__AOT__addReportMessagesVerbose(log, report_messages); }

    const trim_len = unsafe { Bun__AOT__trimLogLinesLen(trim_log_lines) };
    let i: usize = 0;
    while (i < trim_len) : (i += 1) {
        let line_raw = RawSlice{ ptr: null, len: 0 };
        unsafe { Bun__AOT__trimLogLinesGet(trim_log_lines, i, &line_raw); }
        unsafe { Bun__AOT__addNote(log, line_raw); }
    }

    // Tokenize developer_options by '\n' skipping empty tokens (matching bun_core::strings::tokenize).
    let start: usize = 0;
    const total = developer_options.len;
    while (start < total) {
        while (start < total && developer_options[start] == '\n') : (start += 1) {}
        if (start >= total) break;
        let end = start;
        while (end < total && developer_options[end] != '\n') : (end += 1) {}
        const token = developer_options[start..end];
        unsafe { Bun__AOT__addNote(log, toRawSlice(token)); }
        start = end;
    }
}

struct DestinationResult {
    dest: ExecutableDestination,
    err_msg: OwnedBytes,
    ok: bool,
}

fn executable_destination(
    config: JSBundlerConfigHandle,
    compile_options: CompileOptionsHandle,
): DestinationResult {
    let full_raw = RawOwnedBytes{ ptr: null, len: 0 };
    unsafe { Bun__AOT__executablePath(config, compile_options, &full_raw); }
    let full_path = OwnedBytes{ raw: full_raw };

    let dir_raw = RawSlice{ ptr: null, len: 0 };
    const has_dir = unsafe { Bun__AOT__dirname(full_path.asRawSlice(), &dir_raw) };
    const dirname = if (has_dir) fromRawSlice(dir_raw) else ".";

    let root_dir = unsafe { Bun__AOT__dirCwd() };
    let owns_root_dir = false;

    let outfile_raw = RawOwnedBytes{ ptr: null, len: 0 };
    unsafe { Bun__AOT__copyBytes(full_path.asRawSlice(), &outfile_raw); }
    let outfile = OwnedBytes{ raw: outfile_raw };

    const is_dot = dirname.len == 1 && dirname[0] == '.';
    if (dirname.len > 0 && !is_dot) {
        let err_name_raw = RawSlice{ ptr: null, len: 0 };
        if (builtin.os.tag == .windows) {
            const ok = unsafe {
                Bun__AOT__dirMakePathWindows(root_dir, toRawSlice(dirname), &err_name_raw)
            };
            if (!ok) {
                let err_raw = RawOwnedBytes{ ptr: null, len: 0 };
                unsafe {
                    Bun__AOT__formatDirError(
                        toRawSlice("Failed to create output directory "),
                        toRawSlice(dirname),
                        err_name_raw,
                        &err_raw,
                    );
                }
                return DestinationResult{
                    dest: ExecutableDestination{
                        full_path: OwnedBytes{},
                        root_dir: root_dir,
                        owns_root_dir: false,
                        outfile: OwnedBytes{},
                        flags: 0,
                        windows: std.mem.zeroes(WindowsOptionsC),
                    },
                    err_msg: OwnedBytes{ raw: err_raw },
                    ok: false,
                };
            }
        } else {
            let opened: DirFd = root_dir;
            const ok = unsafe {
                Bun__AOT__dirMakeOpenPath(root_dir, toRawSlice(dirname), &opened, &err_name_raw)
            };
            if (!ok) {
                let err_raw = RawOwnedBytes{ ptr: null, len: 0 };
                unsafe {
                    Bun__AOT__formatDirError(
                        toRawSlice("Failed to open output directory "),
                        toRawSlice(dirname),
                        err_name_raw,
                        &err_raw,
                    );
                }
                return DestinationResult{
                    dest: ExecutableDestination{
                        full_path: OwnedBytes{},
                        root_dir: root_dir,
                        owns_root_dir: false,
                        outfile: OwnedBytes{},
                        flags: 0,
                        windows: std.mem.zeroes(WindowsOptionsC),
                    },
                    err_msg: OwnedBytes{ raw: err_raw },
                    ok: false,
                };
            }
            root_dir = opened;
            owns_root_dir = true;
        }
    }

    let autoload_dotenv = true;
    let autoload_bunfig = true;
    let autoload_tsconfig = true;
    let autoload_package_json = true;
    unsafe {
        Bun__AOT__compileOptionsFlags(
            compile_options,
            &autoload_dotenv,
            &autoload_bunfig,
            &autoload_tsconfig,
            &autoload_package_json,
        );
    }

    let flags: u32 = 0;
    if (!autoload_dotenv) flags |= STANDALONE_FLAG_DISABLE_DEFAULT_ENV_FILES;
    if (!autoload_bunfig) flags |= STANDALONE_FLAG_DISABLE_AUTOLOAD_BUNFIG;
    if (!autoload_tsconfig) flags |= STANDALONE_FLAG_DISABLE_AUTOLOAD_TSCONFIG;
    if (!autoload_package_json) flags |= STANDALONE_FLAG_DISABLE_AUTOLOAD_PACKAGE_JSON;

    let windows = std.mem.zeroes(WindowsOptionsC);
    unsafe { Bun__AOT__compileOptionsWindows(compile_options, &windows); }

    return DestinationResult{
        dest: ExecutableDestination{
            full_path: move full_path,
            root_dir: root_dir,
            owns_root_dir: owns_root_dir,
            outfile: move outfile,
            flags: flags,
            windows: windows,
        },
        err_msg: OwnedBytes{},
        ok: true,
    };
}

fn inOutputDirectory(outdir: RawSlice, path: RawSlice): OwnedBytes {
    if (path.len == 0 || outdir.len == 0) {
        return OwnedBytes{};
    }
    let joined = RawOwnedBytes{ ptr: null, len: 0 };
    unsafe { Bun__AOT__allocJoinPath(outdir, path, &joined); }
    return OwnedBytes{ raw: joined };
}

/// Runs on the bundle thread and writes the executable there, not in `on_complete`.
pub fn compile(
    config: JSBundlerConfigHandle,
    compile_options: CompileOptionsHandle,
    aot: AotOptionsHandle,
    entry_points: []const RawSlice,
    bundler: BundlerInputsHandle,
): CompileCallResult {
    let dest_res = executable_destination(config, compile_options);
    if (!dest_res.ok) {
        return CompileCallResult{
            executable: CompiledExecutable{},
            err_msg: move dest_res.err_msg,
            ok: false,
        };
    }

    const log = unsafe { Bun__AOT__bundlerLog(bundler) };
    const env = unsafe { Bun__AOT__bundlerEnv(bundler) };

    let outdir = RawSlice{ ptr: null, len: 0 };
    let json_path = RawSlice{ ptr: null, len: 0 };
    let md_path = RawSlice{ ptr: null, len: 0 };
    unsafe {
        Bun__AOT__configOutdir(config, &outdir);
        Bun__AOT__configMetafileJsonPath(config, &json_path);
        Bun__AOT__configMetafileMarkdownPath(config, &md_path);
    }

    const metafile_json = inOutputDirectory(outdir, json_path);
    const metafile_md = inOutputDirectory(outdir, md_path);

    const target = unsafe { Bun__AOT__compileOptionsTarget(compile_options) };
    let exec_path = RawSlice{ ptr: null, len: 0 };
    let exec_argv = RawSlice{ ptr: null, len: 0 };
    unsafe {
        Bun__AOT__compileOptionsExecutablePath(compile_options, &exec_path);
        Bun__AOT__compileOptionsExecArgv(compile_options, &exec_argv);
    }
    const jit_policy = unsafe { Bun__AOT__compileOptionsJitPolicy(compile_options) };
    const assets = unsafe { Bun__AOT__compileOptionsAssets(compile_options) };
    const embeds_source_maps = unsafe { Bun__AOT__configEmbedsSourceMaps(config) };

    let req = CompileRequestC{
        origin: REQUEST_ORIGIN_BUILD_API,
        outfile: dest_res.dest.outfile.asRawSlice(),
        options: aot,
        entry_points_ptr: if (entry_points.len == 0) null else entry_points.ptr,
        entry_points_len: entry_points.len,
        bundler: bundler,
        target: target,
        has_executable_path: exec_path.len > 0,
        executable_path: exec_path,
        root_dir: dest_res.dest.root_dir,
        env: env,
        windows: &dest_res.dest.windows,
        exec_argv: exec_argv,
        flags: dest_res.dest.flags,
        jit_policy: jit_policy,
        assets: assets,
        metafile_json: metafile_json.asRawSlice(),
        metafile_markdown: metafile_md.asRawSlice(),
        embeds_source_maps: embeds_source_maps,
        log: log,
    };

    if (!unsafe { Bun__AOT__isAotCompilerEnabled() }) {
        let err_raw = RawOwnedBytes{ ptr: null, len: 0 };
        unsafe { Bun__AOT__writeNoCompilerMessage(REQUEST_ORIGIN_BUILD_API, target, &err_raw); }
        return CompileCallResult{
            executable: CompiledExecutable{},
            err_msg: OwnedBytes{ raw: err_raw },
            ok: false,
        };
    }

    let outcome: CompileOutcomeHandle = null;
    let failure_raw: CompileFailureHandle = null;
    const compiled_ok = unsafe {
        Bun__AOT__compileToExecutable(&req, &outcome, &failure_raw)
    };
    const failure_guard = FailureGuard{ handle: failure_raw };
    if (compiled_ok) {
        return CompileCallResult{
            executable: CompiledExecutable{
                outcome: outcome,
                full_path: move dest_res.dest.full_path,
            },
            err_msg: OwnedBytes{},
            ok: true,
        };
    }

    let err_raw = RawOwnedBytes{ ptr: null, len: 0 };
    unsafe {
        Bun__AOT__writeFailureMessage(failure_guard.handle, REQUEST_ORIGIN_BUILD_API, target, &err_raw);
    }
    return CompileCallResult{
        executable: CompiledExecutable{},
        err_msg: OwnedBytes{ raw: err_raw },
        ok: false,
    };
}

fn fail_compilation(log: LogHandle, message: string): AotCompileError {
    if (message.len > 0) {
        unsafe { Bun__AOT__addError(log, toRawSlice(message)); }
    }
    return AotCompileError.BuildFailed;
}

pub fn finish_compilation(
    config: JSBundlerConfigHandle,
    move compiled: CompileCallResult,
    log: LogHandle,
): BuildResultHandle!AotCompileError {
    if (!compiled.ok) {
        return fail_compilation(log, compiled.err_msg.asSlice());
    }

    const outcome = compiled.executable.takeOutcome();
    let outcome_guard = CompiledExecutable{
        outcome: outcome,
        full_path: OwnedBytes{},
    };

    const report_messages = unsafe { Bun__AOT__outcomeReportMessages(outcome) };
    const trim_log_lines = unsafe { Bun__AOT__outcomeTrimLogLines(outcome) };
    let dev_opts_raw = RawSlice{ ptr: null, len: 0 };
    unsafe { Bun__AOT__outcomeDeveloperOptions(outcome, &dev_opts_raw); }
    add_compile_logs(log, report_messages, trim_log_lines, fromRawSlice(dev_opts_raw));

    const entry = unsafe { Bun__AOT__outcomeTakeFirstEntry(outcome) };
    if (entry == null) {
        let no_entry_raw = RawSlice{ ptr: null, len: 0 };
        unsafe { Bun__AOT__noEntryPointMessage(&no_entry_raw); }
        return fail_compilation(log, fromRawSlice(no_entry_raw));
    }

    const full_path_raw = compiled.executable.full_path.takeRaw();
    unsafe { Bun__AOT__entrySetDestExecutable(entry, full_path_raw); }

    const metafile = unsafe { Bun__AOT__outcomeTakeMetafile(outcome) };
    let metafile_markdown: MetafileHandle = null;
    if (metafile != null) {
        let outdir = RawSlice{ ptr: null, len: 0 };
        let json_path = RawSlice{ ptr: null, len: 0 };
        let md_path = RawSlice{ ptr: null, len: 0 };
        unsafe {
            Bun__AOT__configOutdir(config, &outdir);
            Bun__AOT__configMetafileJsonPath(config, &json_path);
            Bun__AOT__configMetafileMarkdownPath(config, &md_path);
            metafile_markdown = Bun__AOT__writeMetafileFiles(metafile, outdir, json_path, md_path);
        }
    }

    * = outcome_guard;
    return unsafe { Bun__AOT__buildResultCreate(entry, metafile, metafile_markdown) };
}
