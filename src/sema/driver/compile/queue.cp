// Source: bun-v1.5.0 src/sema/driver/compile/queue.rs | Eco: standalone
//! Work-queue dispatch bridging `CompileRequest` into `check_loaded_files`.

pub type FileId = u32;

/// Round counter bit constants for compile queue passes.
pub const ROLE_ROUNDS: u32 = 0;
pub const LOWERING_ROUNDS: u32 = @as(u32, 1) << 31;

/// Task granularity strategy for parallel file checking.
pub enum TaskSize: u8 {
    Default,
    ByCostAndThreads,
}

/// Planning options forwarded to the checker queue.
pub struct PlanOptions {
    task_size: TaskSize = .Default,
    discards_first_visits: bool = false,
}

/// Subset of `CompileRequest` fields consumed by `runQueue` and `queueRequest`.
pub struct CompileRequest {
    threads: usize = 1,
    libs: *!? = null,
    progress: *!? = null,
    order: u8 = 0,
    discards_first_visits: bool = false,
}

/// Request configuration forwarded into `check_loaded_files`.
pub struct DriverRequest {
    cwd: []const u8 = "",
    project: ([]const u8)? = null,
    listed_projects: *!? = null,
    build: bool = false,
    errors: *!? = null,
    paths: *!? = null,
    are_entry_points: bool = true,
    script_kinds: *!? = null,
    script_kinds_by_extension: *!? = null,
    conditions: *!? = null,
    compiler_options: *!? = null,
    threads: usize = 1,
    libs: *!? = null,
    progress: *!? = null,
    order: u8 = 0,
    plan_options: PlanOptions = PlanOptions{},
    stops_like_tsc: bool = false,
    uses_typescript_wording: bool = false,
    after_file: *!? = null,
}

/// Builds the driver `Request` used when running the compile queue.
pub fn queueRequest(request: CompileRequest): DriverRequest {
    return DriverRequest{
        cwd: "",
        project: null,
        listed_projects: null,
        build: false,
        errors: null,
        paths: null,
        are_entry_points: true,
        script_kinds: null,
        script_kinds_by_extension: null,
        conditions: null,
        compiler_options: null,
        threads: request.threads,
        libs: request.libs,
        progress: request.progress,
        order: request.order,
        plan_options: PlanOptions{
            task_size: .ByCostAndThreads,
            discards_first_visits: request.discards_first_visits,
        },
        stops_like_tsc: false,
        uses_typescript_wording: false,
        after_file: null,
    };
}

/// Report summary returned by `check_loaded_files`.
pub struct QueueReport {
    diagnostics_count: usize = 0,
    files_checked: usize = 0,
    elapsed_ns: i128 = 0,
}

/// Snapshot of loaded program metadata required by `runQueue`.
pub struct LoadedProgramView {
    program: *!? = null,
    config_path: ([]const u8)? = null,
    files_left_to_loader: usize = 0,
    rank_ctx: *!? = null,
    rank_of_file_fn: RankOfFileFn,
}

/// Input bundle passed to `check_loaded_files`.
pub struct LoadedFilesInput {
    reparser: *!? = null,
    to_infer: *!? = null,
    found_by_pass: *!? = null,
    host: *!? = null,
    request: *const DriverRequest!,
    program: *!? = null,
    config_path: ([]const u8)? = null,
    to_check: []const FileId,
    threads: usize = 1,
    in_room: *!? = null,
    is_reached: *!? = null,
    explains_files: bool = false,
    lists_files_only: bool = false,
    always_reported: usize = 0,
    checking_started_ns: i128 = 0,
    file_work: *!? = null,
    files_left_to_loader: usize = 0,
}

pub const RankOfFileFn = *const fn (*!?, FileId) u32;
pub const CheckLoadedFilesFn = *const fn (*const LoadedFilesInput!) QueueReport;

/// Returns true iff `to_check` is sorted in non-decreasing order of `files.rank_of_file(file)`.
pub fn isSortedByRank(to_check: []const FileId, rank_ctx: *!?, rank_fn: RankOfFileFn): bool {
    if (to_check.len <= 1) return true;
    let prev = rank_fn(rank_ctx, to_check[0]);
    let i: usize = 1;
    while (i < to_check.len) : (i += 1) {
        const cur = rank_fn(rank_ctx, to_check[i]);
        if (cur < prev) return false;
        prev = cur;
    }
    return true;
}

/// Dispatches `to_check` through `check_fn` using a normalized `DriverRequest`.
pub fn runQueue(
    loaded: LoadedProgramView,
    host: *!?,
    request: CompileRequest,
    to_check: []const FileId,
    work: *!?,
    check_fn: CheckLoadedFilesFn,
): QueueReport {
    std.debug.assert(isSortedByRank(to_check, loaded.rank_ctx, loaded.rank_of_file_fn));
    const driver_req = queueRequest(request);
    const input = LoadedFilesInput{
        reparser: null,
        to_infer: null,
        found_by_pass: null,
        host: host,
        request: &driver_req,
        program: loaded.program,
        config_path: loaded.config_path,
        to_check: to_check,
        threads: request.threads,
        in_room: null,
        is_reached: null,
        explains_files: false,
        lists_files_only: false,
        always_reported: 0,
        checking_started_ns: std.time.nanoTimestamp(),
        file_work: work,
        files_left_to_loader: loaded.files_left_to_loader,
    };
    return check_fn(&input);
}
