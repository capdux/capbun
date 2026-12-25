// Source: bun-v1.5.0 src/runtime/cli/compile_command/reports.rs | Eco: standalone

//! Build report collection, obfuscation map output, and metafile writing for `bun build --compile`.

pub type AotBuildHandle = *!?;
pub type AotOptionsHandle = *!?;
pub type UsedFeaturesHandle = *!?;
pub type StatisticsHandle = *!?;
pub type DecisionHandle = *!?;
pub type TrimmingHandle = *!?;
pub type ReportEntriesHandle = *!?;
pub type ReportMessagesHandle = *!?;
pub type ModulesHandle = *!?;
pub type OutputFilesHandle = *!?;
pub type NamesListHandle = *!?;
pub type ImportersHandle = *!?;
pub type RawFd = i32;

/// Explain flags matching `bun_options_types::aot_options::ExplainSet`.
pub const EXPLAIN_RUNTIME_USE: u32 = 1 << 0;

/// File open flags matching POSIX / `bun_sys::O`.
pub const O_WRONLY: u32 = 0x0001;
pub const O_CREAT: u32 = 0x0040;
pub const O_TRUNC: u32 = 0x0200;
pub const DEFAULT_FILE_MODE: u32 = 0o664;

pub const UNREAD_EDGES_LINE: string =
    "trim: couldn't read the feature dependency table, so dependencies between features are ignored";

/// Compilation pipeline stages matching `bun_aot::statistics::Stage`.
pub enum Stage: u8 {
    Load = 0,
    BindModules = 1,
    Check = 2,
    Lower = 3,
    Codegen = 4,
    Link = 5,

    fn isCheckStage(): bool {
        const raw = @intFromEnum(_);
        return raw >= @intFromEnum(Stage.BindModules) && raw <= @intFromEnum(Stage.Lower);
    }

    fn timeStatId(): u32 {
        return unsafe { Bun__Reports__stageTimeStatId(@intFromEnum(_)) };
    }
}

pub const ALL_STAGES: [6]Stage = [
    Stage.Load,
    Stage.BindModules,
    Stage.Check,
    Stage.Lower,
    Stage.Codegen,
    Stage.Link,
];

/// Module statistics identifiers matching `bun_aot::statistics::StatisticId`.
pub enum StatisticId: u32 {
    SourceFilesChecked = 0,
    SourceFilesInferred = 1,
    SourceFilesData = 2,
    SourceLines = 3,
    SourceFilesDemoted = 4,
    DependencyFilesNotVerified = 5,
}

pub const MODULE_STATISTICS: [3]StatisticId = [
    StatisticId.SourceFilesChecked,
    StatisticId.SourceFilesInferred,
    StatisticId.SourceFilesData,
];

pub err ReportError {
    SourceChanged,
    FileNotWritten,
    OutOfMemory,
}

@c pub struct RawBytes {
    ptr: ([*]u8!)?,
    len: usize,
}

@c pub struct RawSlice {
    ptr: ([*]const u8!)?,
    len: usize,
}

@c pub struct RawBuf {
    ptr: ([*]u8!)?,
    len: usize,
    cap: usize,
}

@c pub struct ReportInputRaw {
    build: AotBuildHandle,
    options: AotOptionsHandle,
    used_features: UsedFeaturesHandle,
    decision: DecisionHandle,
}

@c pub struct MetafileOutputRaw {
    file_name_ptr: ([*]const u8!)?,
    file_name_len: usize,
    byte_count: u64,
}

@c pub struct FailureDetail {
    kind: u8,
    path: RawBytes,
    sys_errno: i32,
}

pub @c {
    fn Bun__Reports__alloc(cap: usize): ([*]u8!)?;
    fn Bun__Reports__realloc(ptr: ([*]u8!)?, old_cap: usize, new_cap: usize): ([*]u8!)?;
    fn Bun__Reports__free(ptr: ([*]u8!)?, cap: usize);
    fn Bun__Reports__freeBytes(ptr: ([*]u8!)?, len: usize);

    fn Bun__Reports__stageTimeStatId(stage: u8): u32;
    fn Bun__Reports__statisticsGet(stats: StatisticsHandle, stat_id: u32): u64;
    fn Bun__Reports__buildStatistics(build: AotBuildHandle): StatisticsHandle;
    fn Bun__Reports__buildModules(build: AotBuildHandle): ModulesHandle;
    fn Bun__Reports__buildImageLen(build: AotBuildHandle): u64;
    fn Bun__Reports__buildCloneNamesAddedToBuiltins(build: AotBuildHandle): NamesListHandle;
    fn Bun__Reports__buildCloneImporters(build: AotBuildHandle): ImportersHandle;
    fn Bun__Reports__dropNamesList(handle: NamesListHandle);
    fn Bun__Reports__dropImporters(handle: ImportersHandle);

    fn Bun__Reports__optionsExplainBits(options: AotOptionsHandle): u32;
    fn Bun__Reports__trimmingDecision(trimming: TrimmingHandle): DecisionHandle;
    fn Bun__Reports__trimmingHasEdges(trimming: TrimmingHandle): bool;

    fn Bun__Reports__enableAnsiColorsStderr(): bool;
    fn Bun__Reports__writeSummary(input: *const ReportInputRaw!, enable_ansi: bool, out: *RawBuf!);
    fn Bun__Reports__writeDeveloperOptions(options: AotOptionsHandle, out: *RawBuf!);
    fn Bun__Reports__collectEntries(input: *const ReportInputRaw!, explain_bits: u32): ReportEntriesHandle;
    fn Bun__Reports__entriesPushLine(entries: ReportEntriesHandle, explain_bits: u32, line_ptr: ([*]const u8!)?, line_len: usize);
    fn Bun__Reports__entriesToMessages(build: AotBuildHandle, entries: ReportEntriesHandle): ReportMessagesHandle;
    fn Bun__Reports__dropEntries(entries: ReportEntriesHandle);
    fn Bun__Reports__dropMessages(messages: ReportMessagesHandle);

    fn Bun__Reports__writeUuid(build_id: *const [16]u8!, out_uuid: *[36]u8!): usize;
    fn Bun__Reports__writeObfuscationMap(
        build: AotBuildHandle,
        basename_ptr: ([*]const u8!)?,
        basename_len: usize,
        debug_id_ptr: ([*]const u8!)?,
        debug_id_len: usize,
        out_bytes: *RawBytes!,
        out_changed_path: *RawBytes!,
    ): bool;

    fn Bun__Reports__writeMetafile(modules: ModulesHandle, output: *const MetafileOutputRaw!, out_bytes: *RawBytes!): bool;
    fn Bun__Reports__generateMarkdown(json_ptr: ([*]const u8!)?, json_len: usize, out_md: *RawBytes!, out_err_name: *RawSlice!): bool;
    fn Bun__Reports__warnMarkdownFailed(err_ptr: ([*]const u8!)?, err_len: usize);

    fn Bun__Reports__makeOpenAndWriteAll(
        path_ptr: ([*]const u8!)?,
        path_len: usize,
        flags: u32,
        mode: u32,
        bytes_ptr: ([*]const u8!)?,
        bytes_len: usize,
        out_errno: *i32!,
    ): bool;
    fn Bun__Reports__writeFileInDir(
        dir_fd: RawFd,
        path_ptr: ([*]const u8!)?,
        path_len: usize,
        bytes_ptr: ([*]const u8!)?,
        bytes_len: usize,
        out_errno: *i32!,
    ): bool;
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

    fn appendSlice(*_, bytes: []const u8): void!ReportError {
        if (bytes.len == 0) return;
        const needed = _.raw.len + bytes.len;
        if (needed > _.raw.cap) {
            let new_cap: usize = if (_.raw.cap == 0) 128 else _.raw.cap * 2;
            while (new_cap < needed) {
                new_cap = new_cap * 2;
            }
            const next_ptr = if (_.raw.ptr == null)
                unsafe { Bun__Reports__alloc(new_cap) }
            else
                unsafe { Bun__Reports__realloc(_.raw.ptr, _.raw.cap, new_cap) };
            if (next_ptr == null) return error.OutOfMemory;
            _.raw.ptr = next_ptr;
            _.raw.cap = new_cap;
        }
        if (p := _.raw.ptr) {
            unsafe { @memcpy(p[_.raw.len..needed], bytes); }
            _.raw.len = needed;
        }
    }

    ~init() {
        if (_.raw.ptr != null && _.raw.cap > 0) {
            unsafe { Bun__Reports__free(_.raw.ptr, _.raw.cap); }
        }
        _.raw.ptr = null;
        _.raw.len = 0;
        _.raw.cap = 0;
    }
}

/// Owned fixed-length byte allocation with deterministic RAII cleanup.
pub struct OwnedBytes {
    raw: RawBytes = RawBytes{ ptr: null, len: 0 },

    fn slice(): []const u8 {
        if (_.raw.len == 0) return "";
        if (p := _.raw.ptr) {
            return unsafe { p[0.._.raw.len] };
        }
        return "";
    }

    fn isEmpty(): bool {
        return _.raw.len == 0;
    }

    ~init() {
        if (_.raw.ptr != null && _.raw.len > 0) {
            unsafe { Bun__Reports__freeBytes(_.raw.ptr, _.raw.len); }
        }
        _.raw.ptr = null;
        _.raw.len = 0;
    }
}

/// RAII guard for temporary report entries list.
pub struct ReportEntriesGuard {
    handle: ReportEntriesHandle = null,

    ~init() {
        if (_.handle != null) {
            unsafe { Bun__Reports__dropEntries(_.handle); }
            _.handle = null;
        }
    }
}

/// Result of compiling and collecting reports, owning its buffers and opaque handles.
pub struct CompileOutcome {
    summary: ByteBuffer = ByteBuffer{},
    developer_options: ByteBuffer = ByteBuffer{},
    metafile: OwnedBytes = OwnedBytes{},
    has_metafile: bool = false,
    report_messages: ReportMessagesHandle = null,
    module_count: u32 = 0,
    line_count: u64 = 0,
    untyped_file_count: u64 = 0,
    unverified_dependency_file_count: u64 = 0,
    names_added_to_builtins: NamesListHandle = null,
    importers: ImportersHandle = null,
    compiler_called_at: i128 = 0,
    load_time_ns: u64 = 0,
    check_time_ns: u64 = 0,

    fn metafileSlice(): ([]const u8)? {
        if (!_.has_metafile) return null;
        return _.metafile.slice();
    }

    ~init() {
        if (_.report_messages != null) {
            unsafe { Bun__Reports__dropMessages(_.report_messages); }
            _.report_messages = null;
        }
        if (_.names_added_to_builtins != null) {
            unsafe { Bun__Reports__dropNamesList(_.names_added_to_builtins); }
            _.names_added_to_builtins = null;
        }
        if (_.importers != null) {
            unsafe { Bun__Reports__dropImporters(_.importers); }
            _.importers = null;
        }
    }
}

/// Extract the final path component (POSIX `/` or Windows `\`).
pub fn basenameOf(path: []const u8): []const u8 {
    let i = path.len;
    while (i > 0) {
        i -= 1;
        if (path[i] == '/' || path[i] == '\\') {
            return path[i + 1..path.len];
        }
    }
    return path;
}

/// Build the shared `ReportInputRaw` descriptor from build, options, features, and trimming.
pub fn makeReportInput(
    build: AotBuildHandle,
    options: AotOptionsHandle,
    used: UsedFeaturesHandle,
    trimming: TrimmingHandle,
): ReportInputRaw {
    return ReportInputRaw{
        build: build,
        options: options,
        used_features: used,
        decision: unsafe { Bun__Reports__trimmingDecision(trimming) },
    };
}

/// Collect summary, developer options, explain entries, and timing/module statistics.
pub fn collectReports(
    build: AotBuildHandle,
    options: AotOptionsHandle,
    used: UsedFeaturesHandle,
    trimming: TrimmingHandle,
    compiler_called_at: i128,
): CompileOutcome {
    const input = makeReportInput(build, options, used, trimming);
    let outcome = CompileOutcome{ compiler_called_at: compiler_called_at };

    const ansi = unsafe { Bun__Reports__enableAnsiColorsStderr() };
    unsafe {
        Bun__Reports__writeSummary(&input, ansi, &outcome.summary.raw);
        Bun__Reports__writeDeveloperOptions(options, &outcome.developer_options.raw);
    }

    const explain_bits = unsafe { Bun__Reports__optionsExplainBits(options) };
    const entries = ReportEntriesGuard{
        handle: unsafe { Bun__Reports__collectEntries(&input, explain_bits) },
    };
    const has_edges = unsafe { Bun__Reports__trimmingHasEdges(trimming) };
    if (!has_edges && (explain_bits & EXPLAIN_RUNTIME_USE) != 0) {
        unsafe {
            Bun__Reports__entriesPushLine(
                entries.handle,
                EXPLAIN_RUNTIME_USE,
                UNREAD_EDGES_LINE.ptr,
                UNREAD_EDGES_LINE.len,
            );
        }
    }
    outcome.report_messages = unsafe { Bun__Reports__entriesToMessages(build, entries.handle) };

    const stats = unsafe { Bun__Reports__buildStatistics(build) };
    outcome.module_count = countModules(stats);
    outcome.line_count = unsafe {
        Bun__Reports__statisticsGet(stats, @intFromEnum(StatisticId.SourceLines))
    };
    outcome.untyped_file_count = unsafe {
        Bun__Reports__statisticsGet(stats, @intFromEnum(StatisticId.SourceFilesDemoted))
    };
    outcome.unverified_dependency_file_count = unsafe {
        Bun__Reports__statisticsGet(stats, @intFromEnum(StatisticId.DependencyFilesNotVerified))
    };
    outcome.names_added_to_builtins = unsafe { Bun__Reports__buildCloneNamesAddedToBuiltins(build) };
    outcome.importers = unsafe { Bun__Reports__buildCloneImporters(build) };
    outcome.load_time_ns = unsafe {
        Bun__Reports__statisticsGet(stats, Stage.Load.timeStatId())
    };
    outcome.check_time_ns = computeCheckTimeNs(stats);

    return outcome;
}

/// Tools that upload source maps expect a JavaScript file beside each map.
/// The executable has no JavaScript text, so this stub only names the map.
pub fn sourceMapStub(map_file_name: []const u8, debug_id: ([]const u8)?): ByteBuffer!ReportError {
    let stub = ByteBuffer{};
    stub.appendSlice("//# sourceMappingURL=")?;
    stub.appendSlice(map_file_name)?;
    stub.appendSlice("\n")?;
    if (id := debug_id) {
        stub.appendSlice("//# debugId=")?;
        stub.appendSlice(id)?;
        stub.appendSlice("\n")?;
    }
    return stub;
}

/// Write `<outfile>.map` and `<outfile>.map.js` for an obfuscated standalone build.
pub fn writeObfuscationMap(
    build: AotBuildHandle,
    root_dir: RawFd,
    outfile: []const u8,
    build_id: (*const [16]u8!)?,
    out_failure: *FailureDetail,
): void!ReportError {
    let uuid_buf: [36]u8 = [0; 36];
    let debug_id_slice: ([]const u8)? = null;
    if (bid := build_id) {
        const uuid_len = unsafe { Bun__Reports__writeUuid(bid, &uuid_buf) };
        debug_id_slice = uuid_buf[0..uuid_len];
    }

    const base = basenameOf(outfile);
    let map_bytes = OwnedBytes{};
    let changed_path = OwnedBytes{};
    const dbg_ptr: ([*]const u8!)? = if (d := debug_id_slice) d.ptr else null;
    const dbg_len: usize = if (d := debug_id_slice) d.len else 0;

    const ok = unsafe {
        Bun__Reports__writeObfuscationMap(
            build,
            base.ptr,
            base.len,
            dbg_ptr,
            dbg_len,
            &map_bytes.raw,
            &changed_path.raw,
        )
    };
    if (!ok) {
        out_failure.kind = 1;
        out_failure.path = changed_path.raw;
        changed_path.raw = RawBytes{ ptr: null, len: 0 };
        return error.SourceChanged;
    }

    let map_path = ByteBuffer{};
    map_path.appendSlice(outfile)?;
    map_path.appendSlice(".map")?;
    writeFile(root_dir, map_path.slice(), map_bytes.slice(), out_failure)?;

    let stub = sourceMapStub(basenameOf(map_path.slice()), debug_id_slice)?;
    let js_path = ByteBuffer{};
    js_path.appendSlice(map_path.slice())?;
    js_path.appendSlice(".js")?;
    writeFile(root_dir, js_path.slice(), stub.slice(), out_failure)?;
}

/// Collect JSON metafile bytes when the build retains module metadata.
pub fn collectMetafile(build: AotBuildHandle, outfile: []const u8): OwnedBytes? {
    const modules = unsafe { Bun__Reports__buildModules(build) };
    if (modules == null) return null;
    const base = basenameOf(outfile);
    const meta_out = MetafileOutputRaw{
        file_name_ptr: base.ptr,
        file_name_len: base.len,
        byte_count: unsafe { Bun__Reports__buildImageLen(build) },
    };
    let bytes = OwnedBytes{};
    const ok = unsafe { Bun__Reports__writeMetafile(modules, &meta_out, &bytes.raw) };
    if (!ok) return null;
    return bytes;
}

/// Write JSON and/or Markdown metafiles; empty paths skip their respective output.
pub fn writeMetafiles(
    outcome: *const CompileOutcome,
    json_path: []const u8,
    markdown_path: []const u8,
    out_failure: *FailureDetail,
): void!ReportError {
    const json_opt = outcome.metafileSlice();
    let json: []const u8 = "";
    if (j := json_opt) {
        json = j;
    } else {
        return;
    }

    if (json_path.len > 0) {
        writeFileInNewFolders(json_path, json, out_failure)?;
    }
    if (markdown_path.len == 0) return;

    let markdown = OwnedBytes{};
    let err_name = RawSlice{ ptr: null, len: 0 };
    const ok = unsafe {
        Bun__Reports__generateMarkdown(json.ptr, json.len, &markdown.raw, &err_name)
    };
    if (ok) {
        writeFileInNewFolders(markdown_path, markdown.slice(), out_failure)?;
    } else {
        unsafe { Bun__Reports__warnMarkdownFailed(err_name.ptr, err_name.len); }
    }
}

/// Create parent directories as needed and write `bytes` to `path`.
pub fn writeFileInNewFolders(
    path: []const u8,
    bytes: []const u8,
    out_failure: *FailureDetail,
): void!ReportError {
    const flags = O_WRONLY | O_CREAT | O_TRUNC;
    let sys_errno: i32 = 0;
    const ok = unsafe {
        Bun__Reports__makeOpenAndWriteAll(
            path.ptr,
            path.len,
            flags,
            DEFAULT_FILE_MODE,
            bytes.ptr,
            bytes.len,
            &sys_errno,
        )
    };
    if (!ok) {
        out_failure.kind = 2;
        out_failure.sys_errno = sys_errno;
        return error.FileNotWritten;
    }
}

/// Write `bytes` to `path` relative to `directory` fd.
pub fn writeFile(
    directory: RawFd,
    path: []const u8,
    bytes: []const u8,
    out_failure: *FailureDetail,
): void!ReportError {
    let sys_errno: i32 = 0;
    const ok = unsafe {
        Bun__Reports__writeFileInDir(
            directory,
            path.ptr,
            path.len,
            bytes.ptr,
            bytes.len,
            &sys_errno,
        )
    };
    if (!ok) {
        out_failure.kind = 2;
        out_failure.sys_errno = sys_errno;
        return error.FileNotWritten;
    }
}

/// Total compiled modules (checked + inferred + data), saturated to `u32`.
pub fn countModules(statistics: StatisticsHandle): u32 {
    let total: u64 = 0;
    for (stat_id of MODULE_STATISTICS) {
        const val = unsafe { Bun__Reports__statisticsGet(statistics, @intFromEnum(stat_id)) };
        total +|= val;
    }
    if (total > std.math.maxInt(u32)) return std.math.maxInt(u32);
    return u32(total);
}

/// Sum nanoseconds across `Stage.BindModules..=Stage.Lower` (saturated).
pub fn computeCheckTimeNs(statistics: StatisticsHandle): u64 {
    let total_ns: u64 = 0;
    for (stage of ALL_STAGES) {
        if (stage.isCheckStage()) {
            const ns = unsafe { Bun__Reports__statisticsGet(statistics, stage.timeStatId()) };
            total_ns +|= ns;
        }
    }
    return total_ns;
}
