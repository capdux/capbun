// Source: bun-v1.5.0 src/runtime/cli/compile_command.rs | Eco: standalone

//! Top-level types and interfaces for `bun compile` / `bun build --compile` / `Bun.build({ compile })`.

pub const DEFAULT_LIBRARY_OUTDIR: string = "dist";

pub type TranspilerHandle = *!?;
pub type ArenaHandle = *!?;
pub type EventLoopHandle = *!?;
pub type ThreadPoolHandle = *!?;
pub type PluginSetupHandle = *!?;
pub type FileMapHandle = *!?;
pub type CompileTargetHandle = *!?;
pub type EnvLoaderHandle = *!?;
pub type WindowsOptionsHandle = *!?;
pub type AotOptionsHandle = *!?;
pub type LogHandle = *!?;
pub type ContextDataHandle = *!?;
pub type OutputFileHandle = *!?;
pub type WrittenProgramHandle = *!?;
pub type ReportMessageHandle = *!?;
pub type ExecutableDetailsHandle = *!?;
pub type FlagsHandle = *!?;
pub type RuntimeOptionsHandle = *!?;
pub type SysErrorHandle = *!?;
pub type TrimErrorHandle = *!?;
pub type CompileErrorHandle = *!?;
pub type GraphErrorHandle = *!?;

@c pub struct RawBytes {
    ptr: ([*]u8!)?,
    len: usize,
}

@c pub struct RawSlice {
    ptr: ([*]const u8!)?,
    len: usize,
}

@c pub struct RawBytesPair {
    first: RawBytes,
    second: RawBytes,
}

@c pub struct RawBuiltinName {
    id: u32,
    name: RawBytes,
}

pub @c {
    fn Bun__CompileCmd__freeBytes(ptr: ([*]u8!)?, len: usize);
    fn Bun__CompileCmd__freeBytesList(ptr: ([*]RawBytes!)?, len: usize);
    fn Bun__CompileCmd__freeOutputFiles(ptr: ([*]OutputFileHandle!)?, len: usize);
    fn Bun__CompileCmd__freeReportMessages(ptr: ([*]ReportMessageHandle!)?, len: usize);
    fn Bun__CompileCmd__freeBuiltinNames(ptr: ([*]RawBuiltinName!)?, len: usize);
    fn Bun__CompileCmd__freeImporters(ptr: ([*]RawBytesPair!)?, len: usize);
    fn Bun__CompileCmd__dropWrittenProgram(program: WrittenProgramHandle);
    fn Bun__CompileCmd__dropExecutableDetails(details: ExecutableDetailsHandle);

    fn Bun__CompileCmd__compileFromContext(
        ctx: ContextDataHandle,
        product_tag: u8,
        outfile_ptr: ([*]const u8!)?,
        outfile_len: usize,
    ): *!?;
    fn Bun__CompileCmd__compileToExecutable(req: *const CompileRequest!): *!?;
    fn Bun__CompileCmd__checkEntryPointsAreKept(ctx: ContextDataHandle): bool;
    fn Bun__CompileCmd__printStoredStringsAndExit(path_ptr: ([*]const u8!)?, path_len: usize): noreturn;
    fn Bun__CompileCmd__timeSinceStart(now_ns: i128): u64;
}

/// Owned byte buffer with deterministic RAII release.
pub struct OwnedBytes {
    ptr: ([*]u8!)? = null,
    len: usize = 0,

    fn slice(): []const u8 {
        if (_.len == 0) return "";
        if (p := _.ptr) {
            return unsafe { p[0.._.len] };
        }
        return "";
    }

    fn isEmpty(): bool {
        return _.len == 0;
    }

    ~init() {
        if (p := _.ptr) {
            const n = _.len;
            _.ptr = null;
            _.len = 0;
            unsafe { Bun__CompileCmd__freeBytes(p, n); }
        }
    }
}

/// Owned list of byte buffers with deterministic RAII release.
pub struct OwnedBytesList {
    ptr: ([*]RawBytes!)? = null,
    len: usize = 0,

    ~init() {
        if (p := _.ptr) {
            const n = _.len;
            _.ptr = null;
            _.len = 0;
            unsafe { Bun__CompileCmd__freeBytesList(p, n); }
        }
    }
}

/// Owned list of `OutputFile` handles.
pub struct OwnedOutputFileList {
    ptr: ([*]OutputFileHandle!)? = null,
    len: usize = 0,

    ~init() {
        if (p := _.ptr) {
            const n = _.len;
            _.ptr = null;
            _.len = 0;
            unsafe { Bun__CompileCmd__freeOutputFiles(p, n); }
        }
    }
}

/// Owned list of `ReportMessage` handles.
pub struct OwnedReportMessageList {
    ptr: ([*]ReportMessageHandle!)? = null,
    len: usize = 0,

    ~init() {
        if (p := _.ptr) {
            const n = _.len;
            _.ptr = null;
            _.len = 0;
            unsafe { Bun__CompileCmd__freeReportMessages(p, n); }
        }
    }
}

/// Owned list of `(u32, Vec<u8>)` entries for `Compilation::names_added_to_builtins`.
pub struct OwnedBuiltinNameList {
    ptr: ([*]RawBuiltinName!)? = null,
    len: usize = 0,

    ~init() {
        if (p := _.ptr) {
            const n = _.len;
            _.ptr = null;
            _.len = 0;
            unsafe { Bun__CompileCmd__freeBuiltinNames(p, n); }
        }
    }
}

/// Owned list of `(Vec<u8>, Vec<u8>)` entries for `Compilation::importers`.
pub struct OwnedImporterList {
    ptr: ([*]RawBytesPair!)? = null,
    len: usize = 0,

    ~init() {
        if (p := _.ptr) {
            const n = _.len;
            _.ptr = null;
            _.len = 0;
            unsafe { Bun__CompileCmd__freeImporters(p, n); }
        }
    }
}

pub struct CompileCommand {}

pub enum RequestOrigin: u8 {
    CompileCommand = 0,
    BuildFlag = 1,
    BuildApi = 2,

    fn subject(): string {
        return switch (_) {
            .CompileCommand => "bun compile",
            .BuildFlag => "--aot",
            .BuildApi => "compile.aot",
        };
    }
}

pub enum CompileProductKind: u8 {
    Executable = 0,
    GraphBytes = 1,
    UnnamedFile = 2,
    ReportsOnly = 3,
}

pub union(enum) CompileProduct {
    Executable: []const u8,
    GraphBytes: void,
    UnnamedFile: void,
    ReportsOnly: void,

    fn kind(): CompileProductKind {
        return switch (_) {
            .Executable => .Executable,
            .GraphBytes => .GraphBytes,
            .UnnamedFile => .UnnamedFile,
            .ReportsOnly => .ReportsOnly,
        };
    }
}

pub struct BundlerInputs {
    transpiler: TranspilerHandle = null,
    arena: ArenaHandle = null,
    event_loop: EventLoopHandle = null,
    worker_pool: ThreadPoolHandle = null,
    plugins: PluginSetupHandle = null,
    file_map: FileMapHandle = null,
}

pub struct ExecutableSettings {
    target: CompileTargetHandle = null,
    executable_path: ([]const u8)? = null,
    root_dir_fd: i32 = -1,
    /// Aliases `Transpiler::env`, which is read while the build runs.
    env: EnvLoaderHandle = null,
    windows: WindowsOptionsHandle = null,
    exec_argv: []const u8 = "",
    flags: FlagsHandle = null,
    runtime_options: RuntimeOptionsHandle = null,
    assets: []const RawSlice = [],
    /// Where the caller writes the metafiles behind the build, seen from the working directory.
    metafiles: [2][]const u8 = [ "", "" ],
    embeds_source_maps: bool = false,
}

pub struct CompileRequest {
    origin: RequestOrigin = .CompileCommand,
    product: CompileProduct = CompileProduct{ ReportsOnly: {} },
    options: AotOptionsHandle = null,
    entry_points: []const RawSlice = [],
    bundler: BundlerInputs? = null,
    executable: ExecutableSettings = ExecutableSettings{},
    log: LogHandle = null,
}

pub struct CompileOutcome {
    output_files: OwnedOutputFileList = OwnedOutputFileList{},
    graph_bytes: OwnedBytes? = null,
    unnamed_file: WrittenProgramHandle = null,
    metafile: OwnedBytes? = null,
    summary: OwnedBytes = OwnedBytes{},
    /// The line of `summary` that names them, or nothing.
    developer_options: OwnedBytes = OwnedBytes{},
    report_messages: OwnedReportMessageList = OwnedReportMessageList{},
    trim_log_lines: OwnedBytesList = OwnedBytesList{},
    executable: ExecutableDetailsHandle = null,
    module_count: u32 = 0,
    line_count: u64 = 0,
    untyped_file_count: u64 = 0,
    /// `bun check --aot`: dependency files with unlisted type errors, or that it can't check.
    unverified_dependency_file_count: u64 = 0,
    /// `Compilation::names_added_to_builtins`
    names_added_to_builtins: OwnedBuiltinNameList = OwnedBuiltinNameList{},
    /// `Compilation::importers`
    importers: OwnedImporterList = OwnedImporterList{},
    /// `nano_timestamp()` at the call of the compiler.
    compiler_called_at: i128 = 0,
    load_time_ns: u64 = 0,
    check_time_ns: u64 = 0,

    ~init() {
        if (prog := _.unnamed_file) {
            _.unnamed_file = null;
            unsafe { Bun__CompileCmd__dropWrittenProgram(prog); }
        }
        if (det := _.executable) {
            _.executable = null;
            unsafe { Bun__CompileCmd__dropExecutableDetails(det); }
        }
    }
}

pub enum IdentityError: u8 {
    NoBuildId = 0,
    UnrecognizedExecutable = 1,
    Malformed = 2,
}

pub struct AssetUnreadable {
    asset: OwnedBytes = OwnedBytes{},
    error_handle: SysErrorHandle = null,
}

pub struct AssetCollides {
    asset: OwnedBytes = OwnedBytes{},
    path: OwnedBytes = OwnedBytes{},
}

pub union(enum) AssetError {
    WorkingDirectoryUnreadable: SysErrorHandle,
    Unreadable: AssetUnreadable,
    EmbedsAtEntryPoint: OwnedBytes,
    Collides: AssetCollides,
    NotCollected: OwnedBytes,
}

pub struct TemplateDiffers {
    path: OwnedBytes = OwnedBytes{},
    difference: OwnedBytes = OwnedBytes{},
}

pub struct FileNotWritten {
    path: OwnedBytes = OwnedBytes{},
    error_handle: SysErrorHandle = null,
}

pub union(enum) CompileFailure {
    NoCompiler: void,
    CrossCompilation: void,
    NoIdentity: IdentityError,
    TemplateUnreadable: SysErrorHandle,
    TemplateIsNotBun: OwnedBytes,
    TemplateDiffers: TemplateDiffers,
    /// `files_checked`: 0 where the build ended before it had counted them.
    Build: u32,
    Assets: AssetError,
    Trim: TrimErrorHandle,
    Executable: CompileErrorHandle,
    Graph: GraphErrorHandle,
    OverwritesEntryPoint: OwnedBytes,
    OverwritesSource: OwnedBytes,
    FileNotWritten: FileNotWritten,
    SourceChanged: OwnedBytes,
}
