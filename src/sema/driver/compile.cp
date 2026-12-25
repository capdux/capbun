// Source: bun-v1.5.0 src/sema/driver/compile.rs | Eco: standalone
//! Driver compile request, loaded program lifecycle, role decisions, and per-file work descriptors.

pub type FileId = u32;
pub type Sym = u32;
pub const IN_CONFIGURATION: FileId = 0xFFFF_FFFF;

pub struct VecBuf<T> {
    ptr: ([*]T)? = null,
    len: usize = 0,
    cap: usize = 0,

    fn slice(): []const T { if (p := _.ptr) return unsafe { p[0.._.len] }; let e: [0]T = undefined; return e[0..0]; }
    fn sliceMut(*_): []T { if (p := _.ptr) return unsafe { p[0.._.len] }; let e: [0]T = undefined; return e[0..0]; }

    fn push(*_, item: T) {
        if (_.len == _.cap) {
            const new_cap: usize = if (_.cap == 0) 8 else _.cap * 2;
            const mem = unsafe { std.heap.page_allocator.alloc(T, new_cap) } catch return;
            if (old := _.ptr) {
                if (_.len > 0) unsafe { std.mem.copyForwards(T, mem[0.._.len], old[0.._.len]); }
                unsafe { std.heap.page_allocator.free(old[0.._.cap]); }
            }
            _.ptr = mem.ptr; _.cap = new_cap;
        }
        if (_.ptr != null) { unsafe { _.ptr.?[_.len] = item; } _.len += 1; }
    }

    fn assignSlice(*_, src: []const T) {
        if (src.len == 0) { _.len = 0; return; }
        const mem = unsafe { std.heap.page_allocator.alloc(T, src.len) } catch return;
        if (old := _.ptr) { unsafe { std.heap.page_allocator.free(old[0.._.cap]); } }
        unsafe { std.mem.copyForwards(T, mem, src); }
        _.ptr = mem.ptr; _.len = src.len; _.cap = src.len;
    }

    ~init() {
        if (p := _.ptr) { unsafe { std.heap.page_allocator.free(p[0.._.cap]); } _.ptr = null; _.len = 0; _.cap = 0; }
    }
}

pub enum FileOrigin: u8 { ProgramSource, TestedSource, EvaluatedText, Library, External }
pub enum FileRole: u8 { Checked, Unchecked, Declaration, External }
pub enum Effect: u8 { None, StopsBuild, Warning }
pub enum CodeFailure: u8 { NotFound, Unreadable, InvalidUtf8 }
pub enum Requested: u8 { Types, Check, Lower }

pub struct Diagnostic { code: u32 = 0, file: FileId = IN_CONFIGURATION, start: u32 = 0, end: u32 = 0 }
pub struct Incomplete { file: FileId = IN_CONFIGURATION, reason: u8 = 0 }
pub struct RelatedLoc { file: FileId = IN_CONFIGURATION, start: u32 = 0, end: u32 = 0 }
pub struct CyclesEntered { count: u32 = 0, hash: u64 = 0 }
pub struct ErrorWithLine { path: []const u8 = [], line: u32 = 0 }

pub struct WithoutBunTypes {
    incomplete_containers: [4]Sym? = [ null, null, null, null ],
    errors_with_bun_types: ([]const ErrorWithLine)? = null,
}

pub union(enum) BunTypes { Installed, InstalledAndNotNamed, Brought, Missing: WithoutBunTypes }
pub union(enum) EntryPointFailure { NotFound: CodeFailure, BuiltinModule, External }
pub struct BuildDiagnostic { diagnostic: Diagnostic = Diagnostic{}, effect: Effect = .None }
pub struct UnresolvedEntryPoint { index: usize = 0, failure: EntryPointFailure = .External }

pub struct LoadFailure {
    unresolved_entry_points: VecBuf<UnresolvedEntryPoint> = VecBuf<UnresolvedEntryPoint>{},
    diagnostics: VecBuf<BuildDiagnostic> = VecBuf<BuildDiagnostic>{},

    ~init() {
        _.unresolved_entry_points.~init();
        _.diagnostics.~init();
    }
}

pub enum DemotionCause: u8 { UnverifiedTypes, EarlyError }
pub struct Demotion { file: FileId = 0, cause: DemotionCause = .UnverifiedTypes }

pub struct RoleDecision {
    roles: VecBuf<FileRole> = VecBuf<FileRole>{},
    demoted: VecBuf<Demotion> = VecBuf<Demotion>{},
    checked: VecBuf<FileId> = VecBuf<FileId>{},
    diagnostics: VecBuf<BuildDiagnostic> = VecBuf<BuildDiagnostic>{},
    incomplete: VecBuf<Incomplete> = VecBuf<Incomplete>{},

    ~init() {
        _.roles.~init();
        _.demoted.~init();
        _.checked.~init();
        _.diagnostics.~init();
        _.incomplete.~init();
    }

    fn role(file: FileId): FileRole { return _.roles.slice()[file]; }
    fn isChecked(file: FileId): bool { return binarySearchFileId(_.checked.slice(), file); }

    fn hasEarlyError(file: FileId): bool {
        const items = _.demoted.slice();
        let lo: usize = 0;
        let hi: usize = items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (items[mid].file < file) { lo = mid + 1; } else { hi = mid; }
        }
        let i = lo;
        while (i < items.len && items[i].file == file) : (i += 1) {
            if (items[i].cause == .EarlyError) return true;
        }
        return false;
    }
}

pub struct LoweredItem { file: FileId = 0, artifact: *!? = null }

pub struct CheckedProgram {
    lowered: VecBuf<LoweredItem> = VecBuf<LoweredItem>{},
    diagnostics: VecBuf<BuildDiagnostic> = VecBuf<BuildDiagnostic>{},
    incomplete: VecBuf<Incomplete> = VecBuf<Incomplete>{},

    ~init() {
        _.lowered.~init();
        _.diagnostics.~init();
        _.incomplete.~init();
    }
}

pub union(enum) EntryPoints {
    Written: []const []const u8,
    WrittenAndFound: []const []const u8,
    Resolved: []const []const u8,
}

pub struct CompileRequest {
    entry_points: EntryPoints,
    code: *const void!,
    fold: *const void!,
    atoms: *!? = null,
    libs: *const void!,
    run: *const void!? = null,
    project_origin: FileOrigin = .ProgramSource,
    threads: usize = 1,
    progress: *const void!? = null,
    left_out_bodies: *const void!? = null,
    discards_first_visits: bool = false,
    order: u32 = 0,
}

pub struct ProgramOrigins {
    files: *const void!? = null,
    origins: []const FileOrigin = [],
    project_origin: FileOrigin = .ProgramSource,
    bun_types: *const BunTypes!,
    has_configuration_file: bool = false,
}

pub struct CycleNote {
    first_round: u32 = 0,
    rank: u32 = 0,
    noted_before: usize = 0,
    cycles: CyclesEntered = CyclesEntered{},
}

pub const TaskFn = *const fn (*const void!, usize) void;
pub const InParallelFn = *const fn (*const void!, usize, *const void!, TaskFn) void;
pub const FreeLongListsFn = *const fn (*const void!, usize) void;
pub const ProgramReleaseFn = *const fn (*!?) void;
pub const SessionEmptyFn = *const fn (*!?, *const void!, InParallelFn) void;
pub const ProgramRenewFn = *const fn (*!?, *!?, *const void!, *const void!) void;
pub const RankOfFileFn = *const fn (*const void!, FileId) u32;
pub const FileNameFn = *const fn (*const void!, FileId) []const u8;
pub const IsFileFn = *const fn (*const void!, []const u8) bool;
pub const IsRootListedFn = *const fn (*const void!, []const u8, *const void!, IsFileFn) bool;
pub const IsNamedFn = *const fn (*const void!, FileId) bool;
pub const ReachByImportsFn = *const fn (*const void!, []const FileId, *VecBuf<bool>) void;
pub const HasOrderTypesFn = *const fn (*const void!, FileId) bool;

struct FreeTreeCtx { files_ctx: *const void!, free_long_lists_fn: FreeLongListsFn }

fn freeTreeWorker(raw_ctx: *const void!, index: usize) {
    const c = unsafe { @as(*const FreeTreeCtx, @ptrCast(raw_ctx)) };
    c.free_long_lists_fn(c.files_ctx, index);
}

fn cycleNoteLessThan(_ctx: void, a: CycleNote, b: CycleNote): bool {
    * = _ctx;
    if (a.first_round != b.first_round) return a.first_round < b.first_round;
    if (a.rank != b.rank) return a.rank < b.rank;
    return a.noted_before < b.noted_before;
}

fn binarySearchFileId(slice: []const FileId, target: FileId): bool {
    let lo: usize = 0;
    let hi: usize = slice.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (slice[mid] == target) return true;
        if (slice[mid] < target) { lo = mid + 1; } else { hi = mid; }
    }
    return false;
}

pub struct LoadedProgram {
    program_ptr: *!? = null,
    files_ctx: *const void!,
    module_count: usize = 0,
    checker_session: *!? = null,
    program_inputs: *const void!,
    is_checker_freed: std.atomic.Value(bool) = std.atomic.Value(bool).init(false),
    cycles_mutex: std.Thread.Mutex = .{},
    cycles_entered_list: VecBuf<CycleNote> = VecBuf<CycleNote>{},
    origins_buf: VecBuf<FileOrigin> = VecBuf<FileOrigin>{},
    origins_behind_reach: VecBuf<FileOrigin> = VecBuf<FileOrigin>{},
    has_origins_behind_reach: bool = false,
    project_origin: FileOrigin = .ProgramSource,
    diagnostics: VecBuf<BuildDiagnostic> = VecBuf<BuildDiagnostic>{},
    bun_types: BunTypes = .Installed,
    has_configuration_file: bool = false,
    files_that_project_excludes: VecBuf<FileId> = VecBuf<FileId>{},
    roots_ctx: *const void!? = null,
    files_left_to_loader_buf: VecBuf<FileId> = VecBuf<FileId>{},
    has_files_left_to_loader: bool = false,
    free_long_lists_fn: FreeLongListsFn,
    program_release_fn: ProgramReleaseFn,
    session_empty_fn: SessionEmptyFn,
    program_renew_fn: ProgramRenewFn,
    rank_of_file_fn: RankOfFileFn,
    file_name_fn: FileNameFn,
    is_root_listed_fn: IsRootListedFn,
    reach_by_imports_fn: ReachByImportsFn,

    ~init() {
        if (!_.is_checker_freed.load(.monotonic)) {
            _.program_release_fn(_.program_ptr);
        }
        _.cycles_entered_list.~init();
        _.origins_buf.~init();
        _.origins_behind_reach.~init();
        _.diagnostics.~init();
        _.files_that_project_excludes.~init();
        _.files_left_to_loader_buf.~init();
    }

    fn program(): *!? {
        std.debug.assert(!_.is_checker_freed.load(.monotonic));
        return _.program_ptr;
    }

    fn files(): *const void! { return _.files_ctx; }

    fn origins(): []const FileOrigin {
        if (_.has_origins_behind_reach) return _.origins_behind_reach.slice();
        return _.origins_buf.slice();
    }

    fn origin(file: FileId): FileOrigin { return _.origins()[file]; }

    fn settleOrigins(*_, texts: []const FileId, guessed: []const FileId) {
        let filtered_guessed = VecBuf<FileId>{};
        const base = _.origins_buf.slice();
        for (file of guessed) {
            if (base[file] == .ProgramSource) filtered_guessed.push(file);
        }
        if ((texts.len == 0 && filtered_guessed.len == 0) || _.has_origins_behind_reach) return;
        _.origins_behind_reach.assignSlice(base);
        let dest = _.origins_behind_reach.sliceMut();
        for (file of filtered_guessed.slice()) { dest[file] = .TestedSource; }
        for (file of texts) { dest[file] = .EvaluatedText; }
        _.has_origins_behind_reach = true;
    }

    fn leaveFilesToLoader(*_, files_in: []const FileId) {
        if (_.has_files_left_to_loader) return;
        _.files_left_to_loader_buf.assignSlice(files_in);
        const sort_ctx: void = undefined;
        std.mem.sortUnstable(FileId, _.files_left_to_loader_buf.sliceMut(), sort_ctx, std.sort.asc(FileId));
        _.has_files_left_to_loader = true;
    }

    fn filesLeftToLoader(): []const FileId {
        if (!_.has_files_left_to_loader) return [];
        return _.files_left_to_loader_buf.slice();
    }

    fn freeTrees(in_parallel_ctx: *const void!, in_parallel: InParallelFn) {
        const wctx = FreeTreeCtx{ files_ctx: _.files_ctx, free_long_lists_fn: _.free_long_lists_fn };
        const raw: *const void! = unsafe { @ptrCast(&wctx) };
        in_parallel(in_parallel_ctx, _.module_count, raw, freeTreeWorker);
    }

    fn freeChecker(*_, in_parallel_ctx: *const void!, in_parallel: InParallelFn) {
        if (_.is_checker_freed.swap(true, .monotonic)) return;
        _.program_release_fn(_.program_ptr);
        _.session_empty_fn(_.checker_session, in_parallel_ctx, in_parallel);
    }

    fn renewChecker(*_, in_parallel_ctx: *const void!, in_parallel: InParallelFn) {
        if (_.is_checker_freed.load(.monotonic)) return;
        _.program_release_fn(_.program_ptr);
        _.session_empty_fn(_.checker_session, in_parallel_ctx, in_parallel);
        _.program_renew_fn(_.program_ptr, _.checker_session, _.files_ctx, _.program_inputs);
    }

    fn noteCyclesEntered(*_, first_round: u32, file: FileId, cycles: CyclesEntered) {
        if (cycles.count == 0) return;
        _.cycles_mutex.lock();
        defer _.cycles_mutex.unlock();
        const noted_before = _.cycles_entered_list.len;
        _.cycles_entered_list.push(CycleNote{
            first_round: first_round,
            rank: _.rank_of_file_fn(_.files_ctx, file),
            noted_before: noted_before,
            cycles: cycles,
        });
    }

    fn cyclesEntered(*_): CyclesEntered {
        _.cycles_mutex.lock();
        defer _.cycles_mutex.unlock();
        const sort_ctx: void = undefined;
        std.mem.sort(CycleNote, _.cycles_entered_list.sliceMut(), sort_ctx, cycleNoteLessThan);
        let all = CyclesEntered{};
        for (note of _.cycles_entered_list.slice()) {
            all.count += note.cycles.count;
            all.hash ^= note.cycles.hash;
        }
        return all;
    }

    fn isExcludedByProject(file: FileId): bool {
        return binarySearchFileId(_.files_that_project_excludes.slice(), file);
    }

    fn findFilesCheckedByProject(host_ctx: *const void!, is_file_fn: IsFileFn, named_ctx: *const void!, is_named_by_program: IsNamedFn, out: *VecBuf<bool>) {
        let roots = VecBuf<FileId>{};
        let index: usize = 0;
        while (index < _.module_count) : (index += 1) {
            const file: FileId = @intCast(index);
            let include = is_named_by_program(named_ctx, file);
            if (!include) {
                if (rctx := _.roots_ctx) {
                    const name = _.file_name_fn(_.files_ctx, file);
                    include = _.is_root_listed_fn(rctx, name, host_ctx, is_file_fn);
                }
            }
            if (include) roots.push(file);
        }
        _.reach_by_imports_fn(_.files_ctx, roots.slice(), out);
    }

    fn programOrigins(): ProgramOrigins {
        return ProgramOrigins{
            files: _.files_ctx,
            origins: _.origins(),
            project_origin: _.project_origin,
            bun_types: unsafe { &_.bun_types },
            has_configuration_file: _.has_configuration_file,
        };
    }
}

pub const AfterFileFn = *const fn (*const void!, *!?, FileId, *const void!) void;
pub const NoteCyclesFn = *const fn (*const void!, FileId, CyclesEntered) void;
pub const RequestedFn = *const fn (*const void!, FileId) Requested;
pub const AfterCommitFn = *const fn (*const void!, FileId) void;
pub const FreesTreeFn = *const fn (*const void!, FileId) bool;
pub const IsLastPassFn = *const fn (*const void!) bool;
pub const CyclesBeforeFn = *const fn (*const void!) CyclesEntered;

pub struct Questions {
    ctx: *const void!,
    after_file: AfterFileFn,
    note_cycles_entered: NoteCyclesFn? = null,
}

pub struct FileWork {
    ctx: *const void!,
    requested: RequestedFn,
    questions: Questions? = null,
    after_commit: AfterCommitFn,
    frees_tree: FreesTreeFn,
    is_last_pass: IsLastPassFn,
    cycles_entered_before: CyclesBeforeFn,
    first_round: u32 = 0,
    left_out_bodies: *const void!? = null,

    fn requestedWhileAsked(files_ctx: *const void!, has_order_types: HasOrderTypesFn, file: FileId): Requested {
        return if (has_order_types(files_ctx, file)) _.requested(_.ctx, file) else .Types;
    }
}

pub fn fileOfRelated(at: RelatedLoc?): FileId? {
    if (loc := at) {
        return if (loc.file != IN_CONFIGURATION) loc.file else null;
    }
    return null;
}

pub struct CompilerOption {
    raw_name: []const u8 = [],
    fn name(): []const u8 { return _.raw_name; }
}
