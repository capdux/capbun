// Source: bun-v1.5.0 src/aot/modules/evicted.rs | Eco: decouple

import builtins_id from "../builtins/id.cp";
import load_proj from "../load/project.cp";
import load_sources from "../load/sources.cp";
import failures_mod from "./failures.cp";
import interop_mod from "./interop.cp";
import spelled_mod from "./spelled_files.cp";
pub const RuntimeModule = builtins_id.RuntimeModule;
pub const FileId = load_proj.FileId;
pub const SourceKind = load_sources.SourceKind;
pub const ImportSiteKind = failures_mod.ImportSiteKind;
pub const ModuleRef = failures_mod.ModuleRef;
pub const ModuleKind = interop_mod.ModuleKind;
pub const ImportPhase = interop_mod.ImportPhase;
pub const TextThatSpellsFile = spelled_mod.TextThatSpellsFile;
pub const Atom = u32;
pub const ExprId = u32;
pub const StmtId = u32;
pub const FnId = u32;
pub const PatId = u32;
pub const PropId = u32;
pub const VarDeclId = u32;
pub const CallId = u32;
pub const ScopeId = u32;
pub const NONE_ID: u32 = 0xFFFF_FFFF;
pub const NEVER: u32 = 0xFFFF_FFFF;
pub const NOBODY: u32 = 0xFFFF_FFFF;
const empty_ctx: void = undefined;
const EMPTY_FILE_SLICE: [0]FileId = [];
const EMPTY_LOAD_SLICE: [0]Load = [];

/// What the run may do with `require.cache`. Each level includes those before it.
pub enum CacheUse: u8 {
    Unreached = 0,
    TableReached = 1,
    AnyModuleLoadsAgain = 2,
    AnyModuleTakenOut = 3,
    fn rank(): u8 { return @intFromEnum(_); }
    fn atLeast(other: CacheUse): bool { return @intFromEnum(_) >= @intFromEnum(other); }
}
pub enum EntryPointKind: u8 {
    Main = 0,
    Additional = 1,
    LoadedByTestRunner = 2,
    HostLoadedModule = 3,
    ImportedModule = 4,
    Library = 5,
}
pub struct EntryPointEntry { file: FileId, kind: EntryPointKind, }
pub struct RangeU32 {
    start: u32,
    end: u32,
    fn len(): usize { if (_.end <= _.start) return 0; return usize(_.end - _.start); }
    fn next(*_): u32? {
        if (_.start >= _.end) return null;
        const cur = _.start;
        _.start += 1;
        return cur;
    }
}
pub union(enum) ScannedSiteAnswer { Module: ModuleRef, Candidates: RangeU32, AllModules: void, Unresolved: void, Erased: void, }
pub struct ImportSiteRecord {
    kind: ImportSiteKind,
    fn call(): ExprId? {
        return switch (_.kind) {
            .Require c => c,
            .ImportMetaRequire c => c,
            .RequireByTestRunner c => c,
            .ImportCall c => c,
            .ImportByTestRunner c => c,
            .RequireResolve c => c,
            .ImportMetaResolve c => c,
            .GetBuiltinModule c => c,
            .MockModule c => c, else => null,
        };
    }
}
pub struct ExprPos { pos: u32, end: u32, }
pub struct StmtSpan { start: u32, end: u32, }
pub enum CodeUnitKind: u8 { File = 0, Function = 1, FieldInitializer = 2, }
pub union(enum) ParentNode {
    None: void,
    File: void,
    Expr: ExprId,
    Prop: PropId,
    PropKey: PropId,
    VarInit: VarDeclId,
    Stmt: StmtId,
    FnBody: FnId,
    Other: void,
}
pub union(enum) FnOwnerNode { None: void, Expr: ExprId, Other: void, }
pub struct TryStmtParts { block: StmtId, handler: StmtId, finalizer: StmtId, }
pub union(enum) StmtKindView {
    Empty: void,
    Directive: void,
    Fn: void,
    Interface: void,
    TypeAlias: void,
    Import: void,
    ImportEquals: void,
    ExportNamed: void,
    ExportStar: void,
    ExportDefault: void,
    ExportAssign: void,
    Block: void,
    Return: void,
    Throw: void,
    Expr: ExprId,
    Var: []const VarDeclId,
    IfTest: ExprId,
    SwitchExpr: ExprId,
    Try: TryStmtParts,
    Other: void,
}
pub struct VarDeclInfo { pat: PatId, init_expr: ExprId, }
pub union(enum) ExprKindView {
    String: void,
    Number: void,
    True: void,
    False: void,
    Null: void,
    Await: void,
    TypeWrapper: void,
    DotObj: ExprId,
    Call: CallId,
    Other: void,
}
pub struct CallView { callee: ExprId, args: []const ExprId, }
pub struct ObjPatPropInfo { has_default: bool, is_computed: bool, value: PatId, }
pub struct ArrPatElemInfo { has_default: bool, pat: PatId, }
pub union(enum) PatKindView { Missing: void, Ident: void, Object: []const ObjPatPropInfo, Array: []const ArrPatElemInfo, }
pub struct BuiltinFacts {
    reaches_module_cache: bool,
    loads_unknown_modules: bool,
    mentions_evaluator: bool,
    runs_unseen_code: bool,
    runs_unseen_code_without_require: bool,
}
pub struct FileScanView {
    sites: []const ScannedSiteAnswer,
    kind: ModuleKind,
    spelled_modules: []const ModuleRef,
    fn modulesSpelledIn(range: RangeU32): []const ModuleRef {
        const s = usize(range.start);
        const e = usize(range.end);
        if (s >= e || e > _.spelled_modules.len) return _.spelled_modules[0..0];
        return _.spelled_modules[s..e];
    }
}
pub struct BodyTextHost {
    ctx: *!?,
    body_stmts: []const StmtId,
    stmt_count: u32,
    stmt_span_fn: *const fn (*!?, StmtId): StmtSpan,
    stmt_kind_fn: *const fn (*!?, StmtId): StmtKindView,
    expr_pos_fn: *const fn (*!?, ExprId): ExprPos,
    expr_kind_fn: *const fn (*!?, ExprId): ExprKindView,
    call_view_fn: *const fn (*!?, CallId): CallView,
    var_decl_fn: *const fn (*!?, VarDeclId): VarDeclInfo,
    pat_kind_fn: *const fn (*!?, PatId): PatKindView,
    import_equals_stmt_fn: *const fn (*!?, u32): StmtId,
    import_phase_fn: *const fn (*!?, u32): ImportPhase,
    parent_of_expr_fn: *const fn (*!?, ExprId): ParentNode,
    parent_of_stmt_fn: *const fn (*!?, StmtId): ParentNode,
    prop_owner_fn: *const fn (*!?, PropId): ExprId,
    var_stmt_fn: *const fn (*!?, VarDeclId): StmtId,
    fn_owner_fn: *const fn (*!?, FnId): FnOwnerNode,
    scope_of_stmt_fn: *const fn (*!?, StmtId): ScopeId,
    code_unit_fn: *const fn (*!?, ScopeId): CodeUnitKind,
    is_dead_expr_fn: *const fn (*!?, ExprId): bool,
    is_dead_stmt_fn: *const fn (*!?, StmtId): bool,
    always_evaluates_fn: *const fn (*!?, ExprId, ExprId): bool,
    is_called_where_written_fn: *const fn (*!?, FnId): bool,
}
pub struct EvictedInput {
    ctx: *!?,
    module_count: usize,
    compiled_files: []const FileId,
    entry_point_files: []const FileId,
    written_entry_point_count: usize,
    entry_points: []const EntryPointEntry,
    runs_tests: bool,
    runner_starts_entry_points: bool,
    entry_points_run_again: bool,
    any_module_loads_again: bool,
    any_file_taken_out: bool,
    runs_in_place: bool,
    files_are_named_out_of_sight: bool,
    unspelled_library_modules: []const RuntimeModule,
    source_kind_fn: *const fn (*!?, FileId): SourceKind,
    module_kind_fn: *const fn (*!?, FileId): ModuleKind,
    file_name_fn: *const fn (*!?, FileId): []const u8,
    is_in_node_modules_fn: *const fn ([]const u8): bool,
    builtin_facts_fn: *const fn (*!?, FileId): BuiltinFacts?,
    library_modules_in_cache_fn: *const fn (*!?, FileId, *std.array_list.Managed(RuntimeModule)): void!std.mem.Allocator.Error,
    find_files_that_leave_fn: *const fn (*!?, *std.array_list.Managed(FileId)): void!std.mem.Allocator.Error,
    is_closed_bundle_fn: *const fn (*!?, FileId): bool,
    list_texts_that_spell_files_fn: *const fn (*!?, std.mem.Allocator): (std.array_list.Managed(TextThatSpellsFile))?!std.mem.Allocator.Error,
    import_sites_fn: *const fn (*!?, FileId): []const ImportSiteRecord,
    scan_of_fn: *const fn (*!?, FileId): FileScanView,
    body_text_host_fn: *const fn (*!?, FileId): BodyTextHost,
    has_live_tla_fn: *const fn (*!?, FileId): bool,
    is_imported_as_esm_fn: *const fn (*!?, FileId): bool,
    say_files_that_may_run_again_fn: (*const fn (*!?, usize))?,
}
pub fn isAmongFiles(modules: []const FileId, module: ModuleRef): bool {
    const file = switch (module) { .File f => f, else => return false, };
    return binarySearchFileId(modules, file) != null;
}
pub fn binarySearchFileId(slice: []const FileId, target: FileId): usize? {
    let lo: usize = 0;
    let hi: usize = slice.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (slice[mid].raw == target.raw) return mid;
        if (slice[mid].raw < target.raw) { lo = mid + 1; } else { hi = mid; }
    }
    return null;
}
fn containsFileId(slice: []const FileId, target: FileId): bool {
    for (item of slice) { if (item.raw == target.raw) return true; }
    return false;
}
fn containsRuntimeModule(slice: []const RuntimeModule, target: RuntimeModule): bool {
    for (item of slice) { if (item == target) return true; }
    return false;
}
fn lessThanFileId(ctx: void, a: FileId, b: FileId): bool { * = ctx; return a.raw < b.raw; }
fn lessThanU32(ctx: void, a: u32, b: u32): bool { * = ctx; return a < b; }
fn binarySearchU32(slice: []const u32, target: u32): usize? {
    let lo: usize = 0;
    let hi: usize = slice.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (slice[mid] == target) return mid;
        if (slice[mid] < target) { lo = mid + 1; } else { hi = mid; }
    }
    return null;
}
pub struct EvictedModules {
    cache_use: CacheUse,
    modules: std.array_list.Managed(FileId),
    library_modules_stored_in_cache: std.array_list.Managed(RuntimeModule),
    static fn init(allocator: std.mem.Allocator): EvictedModules {
        return EvictedModules{
            cache_use: .Unreached,
            modules: std.array_list.Managed(FileId).init(allocator),
            library_modules_stored_in_cache: std.array_list.Managed(RuntimeModule).init(allocator),
        };
    }
    ~init() { _.modules.deinit(); _.library_modules_stored_in_cache.deinit(); }
    fn contains(module: ModuleRef): bool { return _.isEveryModule() || isAmongFiles(_.modules.items, module); }
    fn leaves(module: ModuleRef): bool { return _.isAnyModuleTakenOut() || isAmongFiles(_.modules.items, module); }
    fn modulesSlice(): []const FileId { return _.modules.items; }
    fn isStoredInCache(module: ModuleRef): bool {
        return switch (module) { .Runtime r => containsRuntimeModule(_.library_modules_stored_in_cache.items, r), else => false, };
    }
    fn libraryModulesStoredInCache(): []const RuntimeModule { return _.library_modules_stored_in_cache.items; }
    fn isEveryModule(): bool { return _.cache_use.atLeast(.AnyModuleLoadsAgain); }
    fn isAnyModuleTakenOut(): bool { return _.cache_use == .AnyModuleTakenOut; }
    fn isTableReached(): bool { return _.cache_use.atLeast(.TableReached); }
}
pub struct RunAgainResult {
    run_again: std.array_list.Managed(ModuleRef),
    has_spelled_texts: bool,
    texts_that_spell_files: (std.array_list.Managed(TextThatSpellsFile))?,
    static fn init(allocator: std.mem.Allocator): RunAgainResult {
        return RunAgainResult{
            run_again: std.array_list.Managed(ModuleRef).init(allocator),
            has_spelled_texts: false,
            texts_that_spell_files: null,
        };
    }
    ~init() {
        _.run_again.deinit();
        if (_.texts_that_spell_files != null) { _.texts_that_spell_files.?.deinit(); }
    }
}
pub fn findEvictedModules(allocator: std.mem.Allocator, input: *const EvictedInput): EvictedModules! {
    let result = EvictedModules.init(allocator);
    for (file of input.compiled_files) {
        if (input.source_kind_fn(input.ctx, file) == .Program) {
            input.library_modules_in_cache_fn(input.ctx, file, &result.library_modules_stored_in_cache)?;
        }
    }
    if (!input.runs_tests) { return result; }
    if (input.runner_starts_entry_points) { result.library_modules_stored_in_cache.appendSlice(input.unspelled_library_modules)?; }
    let any_reaches_cache = false;
    for (file of input.compiled_files) {
        if (input.source_kind_fn(input.ctx, file) == .Program) {
            if (facts := input.builtin_facts_fn(input.ctx, file)) {
                if (facts.reaches_module_cache) { any_reaches_cache = true; break; }
            }
        }
    }
    if (input.any_module_loads_again) {
        if (input.any_file_taken_out) { result.cache_use = .AnyModuleTakenOut; } else { result.cache_use = .AnyModuleLoadsAgain; }
    } else if (any_reaches_cache) {
        result.cache_use = .TableReached;
    } else { result.cache_use = .Unreached; }
    input.find_files_that_leave_fn(input.ctx, &result.modules)?;
    return result;
}
fn mayLoadAgainFile(input: *const EvictedInput, evicted: *const EvictedModules, file: FileId): bool {
    if (!evicted.leaves(ModuleRef{ File: file })) return false;
    const sk = input.source_kind_fn(input.ctx, file);
    return switch (sk) {
        .Program => { const mk = input.module_kind_fn(input.ctx, file); return mk == .SourceText || mk == .CommonJs; },
        .Data => true, else => false,
    };
}
pub fn findFilesThatRunAgain(
    allocator: std.mem.Allocator,
    input: *const EvictedInput,
    evicted: *const EvictedModules,
): RunAgainResult! {
    let result = RunAgainResult.init(allocator);
    let has_commonjs = false;
    for (file of input.compiled_files) {
        if (input.module_kind_fn(input.ctx, file) == .CommonJs) { has_commonjs = true; break; }
    }
    if (evicted.isAnyModuleTakenOut() || !has_commonjs) {
        if (cb := input.say_files_that_may_run_again_fn) { cb(input.ctx, 0); }
        for (file of input.compiled_files) {
            if (mayLoadAgainFile(input, evicted, file)) {
                result.run_again.append(ModuleRef{ File: file })?;
            }
        }
        return result;
    }
    let closed_bundles = findClosedBundles(allocator, input)?;
    let loads = collectLoads(allocator, input, closed_bundles.items)?;
    let is_found_by_load = std.array_list.Managed(bool).init(allocator); defer is_found_by_load.deinit();
    is_found_by_load.appendNTimes(false, input.module_count)?;
    if (input.written_entry_point_count < input.entry_point_files.len) {
        let i = input.written_entry_point_count;
        while (i < input.entry_point_files.len) : (i += 1) {
            const f = input.entry_point_files[i];
            if (usize(f.raw) < is_found_by_load.items.len) { is_found_by_load.items[usize(f.raw)] = true; }
        }
    }
    let loads_out_of_sight = false;
    let may_ask_for_any_file = false;
    for (file of input.compiled_files) {
        const facts_opt = input.builtin_facts_fn(input.ctx, file);
        const _facts_opt = facts_opt; if (_facts_opt == null) continue; const facts = _facts_opt.?;
        if (input.source_kind_fn(input.ctx, file) != .Program) continue;
        const lets_loader_out = (facts.loads_unknown_modules || facts.mentions_evaluator || facts.runs_unseen_code)
            && !containsFileId(closed_bundles.items, file);
        if (lets_loader_out) {
            loads_out_of_sight = true;
            const fname = input.file_name_fn(input.ctx, file);
            if (!input.is_in_node_modules_fn(fname)) { may_ask_for_any_file = true; }
        }
    }
    let started = std.array_list.Managed(FileId).init(allocator); defer started.deinit();
    let possible_loads = std.array_list.Managed(PossibleLoad).init(allocator); defer possible_loads.deinit();
    if (input.runs_tests && may_ask_for_any_file) {
        possible_loads.append(PossibleLoad{
            earliest_time: 0,
            target: LoadTarget{ AnyFile: {} },
            may_be_caught: true,
        })?;
    }
    for (ep of input.entry_points) {
        let is_started = switch (ep.kind) {
            .Main => true,
            .Additional => {
                const idx = usize(ep.file.raw);
                const found_flag = if (idx < is_found_by_load.items.len) is_found_by_load.items[idx] else false;
                return input.runner_starts_entry_points && !found_flag;
            },
            .LoadedByTestRunner, .HostLoadedModule, .ImportedModule, .Library => false,
        };
        is_started = is_started && !input.entry_points_run_again;
        if (!is_started) {
            possible_loads.append(PossibleLoad{
                earliest_time: 0,
                target: LoadTarget{ File: ep.file },
                may_be_caught: input.entry_points_run_again || loads_out_of_sight,
            })?;
        }
        if (is_started) { started.append(ep.file)?; }
    }
    let times = walkStartup(allocator, &loads, started.items, input, &possible_loads)?;
    addCyclicImportLoads(allocator, &loads, input.compiled_files, times.start_times.items, input, &possible_loads)?;
    let may_be_loaded_behind_throw = findFilesThatMayBeLoadedBehindThrow(
        allocator,
        &loads,
        input.compiled_files,
        times.settled_times.items,
        &possible_loads,
    )?;
    defer may_be_loaded_behind_throw.deinit();
    let is_reached_by_several = findFilesThatSeveralStartedFilesReach(allocator, &loads, input.compiled_files, started.items)?;
    defer is_reached_by_several.deinit();
    let after_throw_alone: usize = 0;
    for (file of input.compiled_files) {
        const leaves = mayLoadAgainFile(input, evicted, file);
        const idx = usize(file.raw);
        const is_cjs = input.module_kind_fn(input.ctx, file) == .CommonJs;
        let handed_to_pkg = false;
        if (input.runs_tests && loads_out_of_sight && input.source_kind_fn(input.ctx, file) == .Program) {
            const fname = input.file_name_fn(input.ctx, file);
            handed_to_pkg = !input.is_in_node_modules_fn(fname);
        }
        const behind_throw = if (idx < may_be_loaded_behind_throw.items.len) may_be_loaded_behind_throw.items[idx] else false;
        const multi_start = if (idx < is_reached_by_several.items.len) is_reached_by_several.items[idx] else false;
        const runs_after_throw = is_cjs && (behind_throw || multi_start || handed_to_pkg);
        if (runs_after_throw && !leaves) { after_throw_alone += 1; }
        if (leaves || runs_after_throw) {
            result.run_again.append(ModuleRef{ File: file })?;
        }
    }
    if (cb := input.say_files_that_may_run_again_fn) { cb(input.ctx, after_throw_alone); }
    result.has_spelled_texts = true;
    result.texts_that_spell_files = loads.takeTextsThatSpellFiles();
    return result;
}
pub enum LoadTiming: u8 {
    Unconditional = 0,
    Conditional = 1,
    Guarded = 2,
    Deferred = 3,
    fn maxWith(other: LoadTiming): LoadTiming { return if (@intFromEnum(_) >= @intFromEnum(other)) _ else other; }
}
pub union(enum) LoadTarget { File: FileId, FileFoundByName: void, AnyFile: void, }
pub enum RequestedBy: u8 { StatementOrRequire = 0, AwaitedImportCall = 1, Job = 2, }
pub struct FileRequestData { file: FileId, requested_by: RequestedBy, }
pub union(enum) Request {
    File: FileRequestData,
    FileFoundByName: void,
    AnyFile: void,
    fn target(): LoadTarget {
        return switch (_) {
            .File f => LoadTarget{ File: f.file },
            .FileFoundByName => LoadTarget{ FileFoundByName: {} },
            .AnyFile => LoadTarget{ AnyFile: {} },
        };
    }
    fn file(): FileId? {
        return switch (_) { .File f => f.file, .FileFoundByName, .AnyFile => null, };
    }
}
pub union(enum) Place {
    Hoisted: void,
    At: u32,
    fn isHoisted(): bool {
        return switch (_) { .Hoisted => true, .At => false, };
    }
}
pub struct Load {
    request: Request,
    timing: LoadTiming,
    place: Place,
    fn isHoisted(): bool { return _.place.isHoisted(); }
}
fn lessThanLoadByPlace(ctx: void, a: Load, b: Load): bool {
    * = ctx;
    const a_at: u32 = switch (a.place) { .Hoisted => 0, .At p => p, };
    const b_at: u32 = switch (b.place) { .Hoisted => 0, .At p => p, };
    const a_hoisted = a.place.isHoisted();
    const b_hoisted = b.place.isHoisted();
    if (a_hoisted != b_hoisted) return a_hoisted;
    return a_at < b_at;
}
pub struct FileLoads { first: u32 = 0, end: u32 = 0, first_effect_position: u32 = 0, }
pub struct Loads {
    all: std.array_list.Managed(Load),
    by_file: std.array_list.Managed(FileLoads),
    some_body_awaits: bool,
    texts_that_spell_files: (std.array_list.Managed(TextThatSpellsFile))?,
    files_found_by_name: std.array_list.Managed(FileId),
    static fn init(allocator: std.mem.Allocator, module_count: usize): Loads! {
        let by_file = std.array_list.Managed(FileLoads).init(allocator); errdefer by_file.deinit();
        by_file.appendNTimes(FileLoads{ first: 0, end: 0, first_effect_position: 0 }, module_count)?;
        return Loads{
            all: std.array_list.Managed(Load).init(allocator),
            by_file: by_file,
            some_body_awaits: false,
            texts_that_spell_files: null,
            files_found_by_name: std.array_list.Managed(FileId).init(allocator),
        };
    }
    ~init() {
        _.all.deinit();
        _.by_file.deinit();
        if (_.texts_that_spell_files != null) { _.texts_that_spell_files.?.deinit(); }
        _.files_found_by_name.deinit();
    }
    fn takeTextsThatSpellFiles(*_): (std.array_list.Managed(TextThatSpellsFile))? {
        const out = _.texts_that_spell_files;
        _.texts_that_spell_files = null;
        return out;
    }
    fn of(file: FileId): []const Load {
        const idx = usize(file.raw);
        if (idx >= _.by_file.items.len) return EMPTY_LOAD_SLICE[0..0];
        const range = _.by_file.items[idx];
        const first = usize(range.first);
        const end = usize(range.end);
        if (first >= end || end > _.all.items.len) return EMPTY_LOAD_SLICE[0..0];
        return _.all.items[first..end];
    }
    fn filesBehind(target: LoadTarget, single_buf: *[1]FileId, all_files: []const FileId): []const FileId {
        return switch (target) {
            .File f => { single_buf[0] = f; return single_buf[0..1]; },
            .FileFoundByName => _.files_found_by_name.items,
            .AnyFile => all_files,
        };
    }
}
fn findClosedBundles(allocator: std.mem.Allocator, input: *const EvictedInput): std.array_list.Managed(FileId)! {
    let closed = std.array_list.Managed(FileId).init(allocator); errdefer closed.deinit();
    for (file of input.compiled_files) {
        if (input.source_kind_fn(input.ctx, file) != .Program) continue;
        if (input.module_kind_fn(input.ctx, file) != .CommonJs) continue;
        const facts_opt = input.builtin_facts_fn(input.ctx, file);
        const _facts_opt = facts_opt; if (_facts_opt == null) continue; const facts = _facts_opt.?;
        const loads_unseen = facts.loads_unknown_modules && !facts.mentions_evaluator && !facts.runs_unseen_code_without_require;
        if (!loads_unseen) continue;
        if (input.is_closed_bundle_fn(input.ctx, file)) { closed.append(file)?; }
    }
    return closed;
}
fn partitionTextsBefore(texts: []const TextThatSpellsFile, file: FileId): usize {
    let lo: usize = 0;
    let hi: usize = texts.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (texts[mid].written_in.raw < file.raw) { lo = mid + 1; } else { hi = mid; }
    }
    return lo;
}
fn partitionTextsEqual(texts: []const TextThatSpellsFile, file: FileId): usize {
    let lo: usize = 0;
    let hi: usize = texts.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (texts[mid].written_in.raw == file.raw) { lo = mid + 1; } else { hi = mid; }
    }
    return lo;
}
fn makeLoadForRequest(
    input: *const EvictedInput,
    request: Request,
    timing: LoadTiming,
    place: Place,
    is_linked_with_importer: bool,
): Load {
    let final_timing = timing;
    if (target := request.file()) {
        if (is_linked_with_importer && input.is_imported_as_esm_fn(input.ctx, target)) { final_timing = final_timing.maxWith(.Conditional); }
    }
    return Load{ request: request, timing: final_timing, place: place, };
}
fn collectLoads(allocator: std.mem.Allocator, input: *const EvictedInput, closed_bundles: []const FileId): Loads! {
    let loads = Loads.init(allocator, input.module_count)?;
    errdefer loads.~init();
    let listed = input.list_texts_that_spell_files_fn(input.ctx, allocator)?;
    const empty_texts: [0]TextThatSpellsFile = [];
    const texts_slice: []const TextThatSpellsFile = if (listed != null) listed.?.items else empty_texts[0..0];
    const finds_by_name_alone = listed != null && !input.runs_tests && !input.runs_in_place && !input.files_are_named_out_of_sight;
    if (finds_by_name_alone) { findFilesFoundByName(texts_slice, input, &loads.files_found_by_name)?; }
    let of_file = std.array_list.Managed(Load).init(allocator); defer of_file.deinit();
    let calls = std.array_list.Managed(ExprId).init(allocator); defer calls.deinit();
    for (file of input.compiled_files) {
        if (input.has_live_tla_fn(input.ctx, file)) { loads.some_body_awaits = true; }
        const sites = input.import_sites_fn(input.ctx, file);
        const scan = input.scan_of_fn(input.ctx, file);
        const first_text = partitionTextsBefore(texts_slice, file);
        const tail_texts = texts_slice[first_text..];
        const text_count = partitionTextsEqual(tail_texts, file);
        const texts_of_file = tail_texts[0..text_count];
        const is_closed = containsFileId(closed_bundles, file);
        let loads_by_unseen_name = false;
        if (finds_by_name_alone && !is_closed && input.source_kind_fn(input.ctx, file) == .Program) {
            const facts_opt = input.builtin_facts_fn(input.ctx, file);
            if (facts := facts_opt) { loads_by_unseen_name = facts.loads_unknown_modules; } else { loads_by_unseen_name = true; }
        }
        if ((sites.len == 0 || is_closed) && texts_of_file.len == 0 && !loads_by_unseen_name) { continue; }
        const host = input.body_text_host_fn(input.ctx, file);
        let body_text = BodyText.init(allocator, host)?;
        of_file.clearRetainingCapacity();
        calls.clearRetainingCapacity();
        let first_return: u32? = null;
        if (!is_closed) {
            const pair_len = if (sites.len < scan.sites.len) sites.len else scan.sites.len;
            let idx: usize = 0;
            while (idx < pair_len) : (idx += 1) {
                const site = sites[idx];
                const answer = scan.sites[idx];
                if (call := site.call()) {
                    if (body_text.host.is_dead_expr_fn(body_text.host.ctx, call)) { continue; }
                    calls.append(call)?;
                }
                let requested_by = RequestedBy.StatementOrRequire;
                let timing = LoadTiming.Unconditional;
                let place = Place{ Hoisted: {} };
                let skip_site = false;
                switch (site.kind) {
                    .Require c, .ImportMetaRequire c, .RequireByTestRunner c => {
                        timing = body_text.findTimingOfCall(c);
                        place = Place{ At: body_text.placeOf(body_text.host.expr_pos_fn(body_text.host.ctx, c).pos) };
                    },
                    .ImportCall c, .ImportByTestRunner c => {
                        timing = body_text.findTimingOfCall(c);
                        if (body_text.isAwaitedAtOnce(c)) {
                            requested_by = .AwaitedImportCall;
                        } else { requested_by = .Job; timing = timing.maxWith(.Guarded); }
                        place = Place{ At: body_text.placeOf(body_text.host.expr_pos_fn(body_text.host.ctx, c).pos) };
                    },
                    .ImportEquals imp => {
                        const st = body_text.host.import_equals_stmt_fn(body_text.host.ctx, imp);
                        const pos = body_text.placeOf(body_text.host.stmt_span_fn(body_text.host.ctx, st).start);
                        timing = .Unconditional;
                        place = Place{ At: pos };
                    },
                    .Import imp => {
                        const phase = body_text.host.import_phase_fn(body_text.host.ctx, imp);
                        timing = if (phase == .Defer) LoadTiming.Deferred else LoadTiming.Unconditional;
                        place = Place{ Hoisted: {} };
                    },
                    .JsxRuntime, .JsxPackage, .ExportFrom, .ExportStar => {
                        timing = .Unconditional;
                        place = Place{ Hoisted: {} };
                    },
                    .RequireResolve, .ImportMetaResolve, .GetBuiltinModule, .MockModule => { skip_site = true; },
                }
                if (skip_site) continue;
                const is_one_of_several = switch (answer) {
                    .Candidates r => r.end > r.start && (r.end - r.start) > 1, else => false,
                };
                if (timing == .Unconditional) {
                    switch (place) {
                        .At position => {
                            if (is_one_of_several) {
                                timing = .Conditional;
                            } else {
                                const _fr_opt = first_return; const fr = if (_fr_opt != null) _fr_opt.? else body_text.findFirstReturnOfBody();
                                first_return = fr;
                                if (position > fr) { timing = .Conditional; }
                            }
                        },
                        .Hoisted => {},
                    }
                }
                const is_linked_with_importer = place.isHoisted() && scan.kind != .CommonJs;
                switch (answer) {
                    .Module m => {
                        switch (m) {
                            .File target => {
                                const req = Request{ File: FileRequestData{ file: target, requested_by: requested_by } };
                                of_file.append(makeLoadForRequest(input, req, timing, place, is_linked_with_importer))?;
                            }, else => {},
                        }
                    },
                    .Candidates range => {
                        const spelled_mods = scan.modulesSpelledIn(range);
                        for (m of spelled_mods) {
                            switch (m) {
                                .File target => {
                                    const req = Request{ File: FileRequestData{ file: target, requested_by: requested_by } };
                                    of_file.append(makeLoadForRequest(input, req, timing, place, is_linked_with_importer))?;
                                }, else => {},
                            }
                        }
                    },
                    .AllModules => {
                        const req = if (finds_by_name_alone)
                            Request{ FileFoundByName: {} }
                        else
                            Request{ AnyFile: {} };
                        of_file.append(makeLoadForRequest(input, req, timing, place, is_linked_with_importer))?;
                    },
                    .Unresolved, .Erased => {},
                }
            }
        }
        if (loads_by_unseen_name) {
            of_file.append(Load{
                request: Request{ FileFoundByName: {} },
                timing: .Deferred,
                place: Place{ At: 0 },
            })?;
        }
        for (spelling of texts_of_file) {
            const t_timing = body_text.findTimingOfCall(spelling.text).maxWith(.Guarded);
            const t_pos = body_text.placeOf(body_text.host.expr_pos_fn(body_text.host.ctx, spelling.text).pos);
            of_file.append(Load{
                request: Request{ File: FileRequestData{ file: spelling.spelled, requested_by: .Job } },
                timing: t_timing,
                place: Place{ At: t_pos },
            })?;
        }
        std.mem.sort(Load, of_file.items, empty_ctx, lessThanLoadByPlace);
        let has_deferred_load = false;
        for (ld of of_file.items) {
            if (ld.timing == .Deferred) { has_deferred_load = true; break; }
        }
        let first_effect_position: u32 = 0;
        if (has_deferred_load) {
            std.mem.sort(u32, calls.items, empty_ctx, lessThanU32);
            first_effect_position = body_text.findFirstEffectOfBody(allocator, calls.items)?;
        }
        const first_idx = u32(loads.all.items.len);
        loads.all.appendSlice(of_file.items)?;
        const f_idx = usize(file.raw);
        if (f_idx < loads.by_file.items.len) {
            loads.by_file.items[f_idx] = FileLoads{
                first: first_idx,
                end: u32(loads.all.items.len),
                first_effect_position: first_effect_position,
            };
        }
    }
    loads.texts_that_spell_files = listed;
    return loads;
}
fn findFilesFoundByName(
    texts_that_spell_files: []const TextThatSpellsFile,
    input: *const EvictedInput,
    out: *std.array_list.Managed(FileId),
)! {
    for (text of texts_that_spell_files) { out.append(text.spelled)?; }
    for (file of input.compiled_files) {
        const scan = input.scan_of_fn(input.ctx, file);
        for (site of scan.sites) {
            switch (site) {
                .Candidates range => {
                    const mods = scan.modulesSpelledIn(range);
                    for (m of mods) {
                        switch (m) { .File target => out.append(target)?, else => {}, }
                    }
                }, else => {},
            }
        }
    }
    std.mem.sort(FileId, out.items, empty_ctx, lessThanFileId);
    let write_idx: usize = 0;
    let read_idx: usize = 0;
    while (read_idx < out.items.len) : (read_idx += 1) {
        if (write_idx == 0 || out.items[write_idx - 1].raw != out.items[read_idx].raw) { out.items[write_idx] = out.items[read_idx]; write_idx += 1; }
    }
    out.shrinkRetainingCapacity(write_idx);
}
pub struct MovedStmt { start: u32, place: u32, }
fn lessThanMovedStmt(ctx: void, a: MovedStmt, b: MovedStmt): bool { * = ctx; return a.start < b.start; }
pub struct BodyText {
    host: BodyTextHost,
    moved_statements: std.array_list.Managed(MovedStmt),
    static fn init(allocator: std.mem.Allocator, host: BodyTextHost): BodyText! {
        let moved = findMovedStatements(allocator, host)?;
        return BodyText{ host: host, moved_statements: moved, };
    }
    ~init() { _.moved_statements.deinit(); }
    fn placeOf(position: u32): u32 {
        let lo: usize = 0;
        let hi: usize = _.moved_statements.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (_.moved_statements.items[mid].start <= position) { lo = mid + 1; } else { hi = mid; }
        }
        if (lo == 0) return position;
        const entry = _.moved_statements.items[lo - 1];
        return entry.place + (position - entry.start);
    }
    fn findTimingOfCall(call: ExprId): LoadTiming {
        let timing = LoadTiming.Unconditional;
        let expression = call;
        while (true) {
            let statement: StmtId = NONE_ID;
            while (true) {
                const parent = _.host.parent_of_expr_fn(_.host.ctx, expression);
                switch (parent) {
                    .Expr p => {
                        if (p == NONE_ID) return .Deferred;
                        if (!_.host.always_evaluates_fn(_.host.ctx, p, expression)) { timing = timing.maxWith(.Conditional); }
                        expression = p;
                    },
                    .Prop prop, .PropKey prop => { expression = _.host.prop_owner_fn(_.host.ctx, prop); },
                    .VarInit decl => { statement = _.host.var_stmt_fn(_.host.ctx, decl); break; },
                    .Stmt st => {
                        if (st == NONE_ID) return .Deferred;
                        if (!alwaysEvaluatesOperand(_.host, st, expression)) { timing = timing.maxWith(.Conditional); }
                        statement = st;
                        break;
                    },
                    .FnBody func => {
                        if (written := _.findFunctionCalledInPlace(func)) {
                            timing = timing.maxWith(.Conditional);
                            expression = written;
                        } else { return .Deferred; }
                    },
                    .File => return timing,
                    .None, .Other => return .Deferred,
                }
            }
            while (true) {
                if (statement == NONE_ID) return .Deferred;
                const sp = _.host.parent_of_stmt_fn(_.host.ctx, statement);
                switch (sp) {
                    .File => return timing,
                    .Stmt p => {
                        if (p == NONE_ID) return .Deferred;
                        const sk = _.host.stmt_kind_fn(_.host.ctx, p);
                        const step_timing = switch (sk) {
                            .Block => LoadTiming.Unconditional,
                            .Try t => {
                                if (t.block == statement) {
                                    return LoadTiming.Guarded;
                                } else if (t.finalizer == statement) {
                                    return LoadTiming.Unconditional;
                                } else if (t.handler == statement && t.finalizer != NONE_ID) { return LoadTiming.Guarded; }
                                return LoadTiming.Conditional;
                            }, else => LoadTiming.Conditional,
                        };
                        timing = timing.maxWith(step_timing);
                        statement = p;
                    },
                    .FnBody func => {
                        if (written := _.findFunctionCalledInPlace(func)) {
                            timing = timing.maxWith(.Conditional);
                            expression = written;
                            break;
                        } else { return .Deferred; }
                    }, else => return .Deferred,
                }
            }
        }
    }
    fn findFunctionCalledInPlace(func: FnId): ExprId? {
        const owner = _.host.fn_owner_fn(_.host.ctx, func);
        return switch (owner) {
            .Expr written => if (_.host.is_called_where_written_fn(_.host.ctx, func)) written else null,
            .None, .Other => null,
        };
    }
    fn isAwaitedAtOnce(call: ExprId): bool {
        let inner = call;
        while (true) {
            const p = _.host.parent_of_expr_fn(_.host.ctx, inner);
            switch (p) {
                .Expr outer => {
                    if (outer == NONE_ID) return false;
                    const ek = _.host.expr_kind_fn(_.host.ctx, outer);
                    switch (ek) { .Await => return true, .TypeWrapper => inner = outer, else => return false, }
                }, else => return false,
            }
        }
    }
    fn findFirstReturnOfBody(): u32 {
        let first: u32 = NEVER;
        let st_id: u32 = 0;
        while (st_id < _.host.stmt_count) : (st_id += 1) {
            const sk = _.host.stmt_kind_fn(_.host.ctx, st_id);
            const is_ret = switch (sk) { .Return => true, else => false, };
            if (!is_ret || _.host.is_dead_stmt_fn(_.host.ctx, st_id)) continue;
            const scope = _.host.scope_of_stmt_fn(_.host.ctx, st_id);
            if (scope != NONE_ID && _.host.code_unit_fn(_.host.ctx, scope) == .File) {
                const p = _.placeOf(_.host.stmt_span_fn(_.host.ctx, st_id).start);
                if (p < first) first = p;
            }
        }
        return first;
    }
    fn findFirstEffectOfBody(allocator: std.mem.Allocator, loading_calls: []const ExprId): u32! {
        for (st of _.host.body_stmts) {
            if (_.host.is_dead_stmt_fn(_.host.ctx, st)) continue;
            const sk = _.host.stmt_kind_fn(_.host.ctx, st);
            let has_effect = false;
            switch (sk) {
                .Empty, .Directive, .Fn, .Interface, .TypeAlias, .Import, .ImportEquals, .ExportNamed, .ExportStar => { has_effect = false; },
                .Expr val => { has_effect = !_.onlyLoads(loading_calls, val); },
                .Var decls => {
                    for (decl_id of decls) {
                        const info = _.host.var_decl_fn(_.host.ctx, decl_id);
                        const plain_pat = _.onlyDestructures(allocator, info.pat)?;
                        if (!plain_pat) { has_effect = true; break; }
                        if (info.init_expr != NONE_ID && !_.onlyLoads(loading_calls, info.init_expr)) { has_effect = true; break; }
                    }
                }, else => { has_effect = true; },
            }
            if (has_effect) { return _.placeOf(_.host.stmt_span_fn(_.host.ctx, st).start); }
        }
        return NEVER;
    }
    fn onlyLoads(loading_calls: []const ExprId, value: ExprId): bool {
        let cur = value;
        while (true) {
            const ek = _.host.expr_kind_fn(_.host.ctx, cur);
            switch (ek) {
                .DotObj obj => cur = obj,
                .Call site => {
                    const cv = _.host.call_view_fn(_.host.ctx, site);
                    let all_const = true;
                    for (arg of cv.args) {
                        const ak = _.host.expr_kind_fn(_.host.ctx, arg);
                        const is_c = switch (ak) { .String, .Number, .True, .False, .Null => true, else => false, };
                        if (!is_c) { all_const = false; break; }
                    }
                    if (!all_const) return false;
                    if (binarySearchU32(loading_calls, cur) != null) return true;
                    cur = cv.callee;
                }, else => return false,
            }
        }
    }
    fn onlyDestructures(allocator: std.mem.Allocator, pattern: PatId): bool! {
        let to_visit = std.array_list.Managed(PatId).init(allocator); defer to_visit.deinit();
        to_visit.append(pattern)?;
        while (to_visit.items.len > 0) {
            const cur = to_visit.pop().?;
            const pk = _.host.pat_kind_fn(_.host.ctx, cur);
            switch (pk) {
                .Missing, .Ident => {},
                .Object props => {
                    for (prop of props) { if (prop.has_default || prop.is_computed) return false; to_visit.append(prop.value)?; }
                },
                .Array elems => {
                    for (elem of elems) { if (elem.has_default) return false; to_visit.append(elem.pat)?; }
                },
            }
        }
        return true;
    }
}
fn findMovedStatements(allocator: std.mem.Allocator, host: BodyTextHost): std.array_list.Managed(MovedStmt)! {
    let moved = std.array_list.Managed(MovedStmt).init(allocator); errdefer moved.deinit();
    let is_sorted = true;
    let prev_start: u32 = 0;
    let first = true;
    for (st of host.body_stmts) {
        const s = host.stmt_span_fn(host.ctx, st).start;
        if (!first && s < prev_start) { is_sorted = false; break; }
        prev_start = s;
        first = false;
    }
    if (is_sorted) return moved;
    let place: u32 = 0;
    for (st of host.body_stmts) {
        const span = host.stmt_span_fn(host.ctx, st);
        moved.append(MovedStmt{ start: span.start, place: place })?;
        const delta: u32 = if (span.end >= span.start) (span.end - span.start) else 0;
        place += delta + 1;
    }
    std.mem.sort(MovedStmt, moved.items, empty_ctx, lessThanMovedStmt);
    return moved;
}
fn alwaysEvaluatesOperand(host: BodyTextHost, statement: StmtId, operand: ExprId): bool {
    const sk = host.stmt_kind_fn(host.ctx, statement);
    return switch (sk) {
        .Expr, .Return, .Throw, .ExportDefault, .ExportAssign => true,
        .IfTest test_expr => test_expr == operand,
        .SwitchExpr expr => expr == operand, else => false,
    };
}
pub struct PossibleLoad { earliest_time: u32, target: LoadTarget, may_be_caught: bool, }
fn lessThanPossibleLoad(ctx: void, a: PossibleLoad, b: PossibleLoad): bool { * = ctx; return a.earliest_time < b.earliest_time; }
pub union(enum) Stage {
    BeforeBody: void,
    BeforeFirstEffect: void,
    FunctionsAreCallable: u32,
    fn isBeforeBody(): bool {
        return switch (_) { .BeforeBody => true, else => false, };
    }
    fn isBeforeFirstEffect(): bool {
        return switch (_) { .BeforeFirstEffect => true, else => false, };
    }
}
pub struct AmongLoadsState { next_load: usize, stage: Stage, }
pub union(enum) Progress {
    InSynchronousWindow: void,
    AmongLoads: AmongLoadsState,
    static fn atFirstLoad(): Progress {
        return Progress{
            AmongLoads: AmongLoadsState{
                next_load: 0,
                stage: Stage{ BeforeBody: {} },
            },
        };
    }
}
pub struct StartingFile { file: FileId, files_run_at_link: RangeU32, progress: Progress, }
pub struct SynchronousWindow { opening_time: u32, start_time_of_last_file: u32, }
pub enum StartedBy: u8 { LoaderAsRootOfGraph = 0, LoaderAsRootOfSynchronousGraph = 1, Loader = 2, Require = 3, }
pub struct StartupTimes {
    start_times: std.array_list.Managed(u32),
    settled_times: std.array_list.Managed(u32),
    ~init() { _.start_times.deinit(); _.settled_times.deinit(); }
}
struct StartupWalk {
    allocator: std.mem.Allocator,
    loads: *const Loads,
    input: *const EvictedInput,
    possible_loads: *std.array_list.Managed(PossibleLoad),
    time: u32,
    start_times: std.array_list.Managed(u32),
    settled_times: std.array_list.Managed(u32),
    depth_of_starting_file: std.array_list.Managed(u32),
    stack: std.array_list.Managed(StartingFile),
    files_run_at_link: std.array_list.Managed(FileId),
    files_yet_to_run_at_link: u32,
    windows: std.array_list.Managed(SynchronousWindow),
    files_started_in_windows: std.array_list.Managed(FileId),
    importers: std.array_list.Managed(FileId),
    last_graph_of_file: std.array_list.Managed(u32),
    graph_count: u32,
    static fn init(
        allocator: std.mem.Allocator,
        loads: *const Loads,
        input: *const EvictedInput,
        possible_loads: *std.array_list.Managed(PossibleLoad),
    ): StartupWalk! {
        const file_count = loads.by_file.items.len;
        let start_times = std.array_list.Managed(u32).init(allocator); errdefer start_times.deinit();
        start_times.appendNTimes(NEVER, file_count)?;
        let settled_times = std.array_list.Managed(u32).init(allocator); errdefer settled_times.deinit();
        settled_times.appendNTimes(NEVER, file_count)?;
        let depth = std.array_list.Managed(u32).init(allocator); errdefer depth.deinit();
        depth.appendNTimes(NEVER, file_count)?;
        let last_graph = std.array_list.Managed(u32).init(allocator); errdefer last_graph.deinit();
        last_graph.appendNTimes(0, file_count)?;
        return StartupWalk{
            allocator: allocator,
            loads: loads,
            input: input,
            possible_loads: possible_loads,
            time: 0,
            start_times: start_times,
            settled_times: settled_times,
            depth_of_starting_file: depth,
            stack: std.array_list.Managed(StartingFile).init(allocator),
            files_run_at_link: std.array_list.Managed(FileId).init(allocator),
            files_yet_to_run_at_link: 0,
            windows: std.array_list.Managed(SynchronousWindow).init(allocator),
            files_started_in_windows: std.array_list.Managed(FileId).init(allocator),
            importers: std.array_list.Managed(FileId).init(allocator),
            last_graph_of_file: last_graph,
            graph_count: 0,
        };
    }
    ~init() {
        _.start_times.deinit();
        _.settled_times.deinit();
        _.depth_of_starting_file.deinit();
        _.stack.deinit();
        _.files_run_at_link.deinit();
        _.windows.deinit();
        _.files_started_in_windows.deinit();
        _.importers.deinit();
        _.last_graph_of_file.deinit();
    }
    fn isCommonJs(file: FileId): bool { return _.input.module_kind_fn(_.input.ctx, file) == .CommonJs; }
    fn start(*_, file: FileId, depth: u32, started_by: StartedBy)! {
        _.time += 1;
        const idx = usize(file.raw);
        _.start_times.items[idx] = _.time;
        if (_.windows.items.len > 0 && _.isCommonJs(file)) {
            _.files_started_in_windows.append(file)?;
        } else if (started_by != .Require) { _.settled_times.items[idx] = _.time; }
        _.depth_of_starting_file.items[idx] = depth;
        const link_range = switch (started_by) {
            .LoaderAsRootOfGraph, .LoaderAsRootOfSynchronousGraph => _.collectFilesRunAtLink(file)?,
            .Loader, .Require => RangeU32{ start: 0, end: 0 },
        };
        _.files_yet_to_run_at_link += u32(link_range.len());
        let progress = Progress.atFirstLoad();
        if (started_by == .LoaderAsRootOfSynchronousGraph && link_range.len() > 1) {
            progress = Progress{ InSynchronousWindow: {} };
            _.windows.append(SynchronousWindow{ opening_time: _.time, start_time_of_last_file: _.time, })?;
        }
        _.stack.append(StartingFile{ file: file, files_run_at_link: link_range, progress: progress, })?;
    }
    fn closeWindow(*_) {
        * = _.windows.pop();
        if (_.windows.items.len > 0) return;
        _.time += 1;
        for (file of _.files_started_in_windows.items) { _.settled_times.items[usize(file.raw)] = _.time; }
        _.files_started_in_windows.clearRetainingCapacity();
    }
    fn mayHaveThrownInWindow(file: FileId): bool {
        const time = _.start_times.items[usize(file.raw)];
        if (time == NEVER || !_.isCommonJs(file)) return false;
        for (win of _.windows.items) {
            if (win.opening_time < time && time < win.start_time_of_last_file) { return true; }
        }
        return false;
    }
    fn addPossibleLoad(*_, target: LoadTarget, may_be_caught: bool)! {
        _.possible_loads.append(PossibleLoad{ earliest_time: _.time, target: target, may_be_caught: may_be_caught, })?;
    }
    fn collectFilesRunAtLink(*_, root: FileId): RangeU32! {
        const first = u32(_.files_run_at_link.items.len);
        const is_outer_graph_being_loaded = _.files_yet_to_run_at_link != 0;
        _.graph_count += 1;
        const graph = _.graph_count;
        _.last_graph_of_file.items[usize(root.raw)] = graph;
        _.importers.clearRetainingCapacity();
        _.importers.append(root)?;
        let next_idx: usize = 0;
        while (next_idx < _.importers.items.len) {
            const importer = _.importers.items[next_idx];
            next_idx += 1;
            const file_loads = _.loads.of(importer);
            for (ld of file_loads) {
                if (!ld.isHoisted()) break;
                const target_opt = ld.request.file();
                const _target_opt = target_opt; if (_target_opt == null) continue; const target = _target_opt.?;
                switch (ld.timing) {
                    .Unconditional => {},
                    .Conditional => {
                        const caught = _.mayHaveThrownInWindow(target);
                        _.addPossibleLoad(LoadTarget{ File: target }, caught)?;
                        continue;
                    },
                    .Guarded, .Deferred => continue,
                }
                const tidx = usize(target.raw);
                const prev_g = _.last_graph_of_file.items[tidx];
                _.last_graph_of_file.items[tidx] = graph;
                if (prev_g == graph) continue;
                const has_started = _.start_times.items[tidx] != NEVER;
                const is_starting = _.depth_of_starting_file.items[tidx] != NEVER;
                if (_.isCommonJs(target)) {
                    if (!has_started) {
                        _.files_run_at_link.append(target)?;
                    } else if (_.mayHaveThrownInWindow(target)) {
                        _.addPossibleLoad(LoadTarget{ File: target }, true)?;
                    }
                } else if (!has_started || is_starting || is_outer_graph_being_loaded) { _.importers.append(target)?; }
            }
        }
        return RangeU32{ start: first, end: u32(_.files_run_at_link.items.len) };
    }
    fn startEntryPoint(*_, entry_point: FileId)! {
        if (_.start_times.items[usize(entry_point.raw)] != NEVER) return;
        let cycle_depth: u32 = NEVER;
        let cycle_time: u32 = NEVER;
        const started_by: StartedBy = if (_.isCommonJs(entry_point)) .Loader else .LoaderAsRootOfGraph;
        _.start(entry_point, 0, started_by)?;
        let threw_buf = std.array_list.Managed(FileId).init(_.allocator); defer threw_buf.deinit();
        while (_.stack.items.len > 0) {
            const top_idx = _.stack.items.len - 1;
            const file = _.stack.items[top_idx].file;
            const depth = _.depth_of_starting_file.items[usize(file.raw)];
            if (link_idx := _.stack.items[top_idx].files_run_at_link.next()) {
                _.files_yet_to_run_at_link -= 1;
                const imported = _.files_run_at_link.items[usize(link_idx)];
                switch (_.stack.items[top_idx].progress) {
                    .InSynchronousWindow => {
                        if (_.windows.items.len > 0) { _.windows.items[_.windows.items.len - 1].start_time_of_last_file = _.time + 1; }
                    },
                    .AmongLoads => {},
                }
                if (_.start_times.items[usize(imported.raw)] == NEVER) {
                    _.start(imported, depth + 1, .Loader)?;
                } else if (_.mayHaveThrownInWindow(imported)) {
                    _.addPossibleLoad(LoadTarget{ File: imported }, true)?;
                }
                continue;
            }
            let cur_next_load: usize = 0;
            let cur_stage = Stage{ BeforeBody: {} };
            switch (_.stack.items[top_idx].progress) {
                .InSynchronousWindow => { _.stack.items[top_idx].progress = Progress.atFirstLoad(); _.closeWindow(); continue; },
                .AmongLoads st => { cur_next_load = st.next_load; cur_stage = st.stage; },
            }
            const file_loads = _.loads.of(file);
            let load_opt: Load? = null;
            if (cur_next_load < file_loads.len) { load_opt = file_loads[cur_next_load]; }
            cur_next_load += 1;
            let is_load_hoisted = false;
            if (ld := load_opt) { is_load_hoisted = ld.isHoisted(); }
            if (cur_stage.isBeforeBody() && !is_load_hoisted) {
                _.time += 1;
                cur_stage = Stage{ BeforeFirstEffect: {} };
            }
            const first_effect_pos = _.loads.by_file.items[usize(file.raw)].first_effect_position;
            if (cur_stage.isBeforeFirstEffect()) {
                if (ld := load_opt) {
                    const before_effect = switch (ld.place) { .At at => at < first_effect_pos, .Hoisted => false, };
                    if (!before_effect) {
                        cur_stage = Stage{ FunctionsAreCallable: _.time };
                    }
                }
            }
            _.stack.items[top_idx].progress = Progress{
                AmongLoads: AmongLoadsState{ next_load: cur_next_load, stage: cur_stage, },
            };
            const is_importer_cjs = _.isCommonJs(file);
            if (load_opt == null) {
                const is_callable_ahead = depth >= cycle_depth && !is_importer_cjs;
                let earliest_time = _.time;
                if (is_callable_ahead) {
                    const st_t = _.start_times.items[usize(file.raw)];
                    earliest_time = if (st_t < cycle_time) st_t else cycle_time;
                } else {
                    switch (cur_stage) { .FunctionsAreCallable f => earliest_time = f, else => earliest_time = _.time, }
                }
                if (depth <= cycle_depth) { cycle_depth = NEVER; cycle_time = NEVER; }
                for (ld of file_loads) {
                    if (ld.timing == .Deferred) {
                        const et: u32 = if (ld.place.isHoisted()) 0 else earliest_time;
                        _.possible_loads.append(PossibleLoad{ earliest_time: et, target: ld.request.target(), may_be_caught: true, })?;
                    }
                }
                _.depth_of_starting_file.items[usize(file.raw)] = NEVER;
                _.time += 1;
                const is_in_window = _.windows.items.len > 0 && is_importer_cjs;
                if (_.settled_times.items[usize(file.raw)] == NEVER && !is_in_window) { _.settled_times.items[usize(file.raw)] = _.time; }
                * = _.stack.pop();
                continue;
            }
            const ld = load_opt.?;
            if (ld.timing == .Deferred) continue;
            const is_in_order = ld.timing == .Unconditional && (ld.isHoisted() || depth == 0 || !_.loads.some_body_awaits || is_importer_cjs);
            switch (ld.request) {
                .File freq => {
                    const target = freq.file;
                    const tidx = usize(target.raw);
                    if (_.depth_of_starting_file.items[tidx] != NEVER) {
                        const td = _.depth_of_starting_file.items[tidx];
                        if (td < cycle_depth) cycle_depth = td;
                        if (_.time < cycle_time) cycle_time = _.time;
                        if (freq.requested_by == .Job) {
                            _.addPossibleLoad(LoadTarget{ File: target }, true)?;
                        }
                    } else if (is_in_order) {
                        if (_.start_times.items[tidx] == NEVER) {
                            const is_linked = ld.isHoisted() && !is_importer_cjs;
                            const target_cjs = _.isCommonJs(target);
                            const is_imp_call = freq.requested_by == .AwaitedImportCall;
                            let next_started_by = StartedBy.Require;
                            if (is_linked) {
                                next_started_by = .Loader;
                            } else if (!target_cjs) {
                                next_started_by = if (is_imp_call) .LoaderAsRootOfGraph else .LoaderAsRootOfSynchronousGraph;
                            } else { next_started_by = .Require; }
                            _.start(target, depth + 1, next_started_by)?;
                        } else if (_.mayHaveThrownInWindow(target)) {
                            _.addPossibleLoad(LoadTarget{ File: target }, true)?;
                        }
                    } else {
                        const caught = ld.timing == .Guarded || _.mayHaveThrownInWindow(target);
                        _.addPossibleLoad(LoadTarget{ File: target }, caught)?;
                    }
                },
                .FileFoundByName, .AnyFile => {
                    const caught = ld.timing == .Guarded;
                    _.addPossibleLoad(ld.request.target(), caught)?;
                    const is_by_name = switch (ld.request) { .FileFoundByName => true, else => false, };
                    threw_buf.clearRetainingCapacity();
                    for (wf of _.files_started_in_windows.items) {
                        if (!_.mayHaveThrownInWindow(wf)) continue;
                        if (is_by_name && binarySearchFileId(_.loads.files_found_by_name.items, wf) == null) continue;
                        threw_buf.append(wf)?;
                    }
                    for (wf of threw_buf.items) {
                        _.addPossibleLoad(LoadTarget{ File: wf }, true)?;
                    }
                },
            }
        }
    }
}
fn walkStartup(
    allocator: std.mem.Allocator,
    loads: *const Loads,
    started: []const FileId,
    input: *const EvictedInput,
    possible_loads: *std.array_list.Managed(PossibleLoad),
): StartupTimes! {
    let walk = StartupWalk.init(allocator, loads, input, possible_loads)?;
    for (ep of started) { walk.startEntryPoint(ep)?; }
    let out_start = std.array_list.Managed(u32).init(allocator); errdefer out_start.deinit();
    out_start.appendSlice(walk.start_times.items)?;
    let out_settled = std.array_list.Managed(u32).init(allocator); errdefer out_settled.deinit();
    out_settled.appendSlice(walk.settled_times.items)?;
    return StartupTimes{ start_times: out_start, settled_times: out_settled, };
}
struct TarjanFrame { node: u32, edge_idx: usize, }
fn computeStronglyConnectedComponents(
    allocator: std.mem.Allocator,
    adj_offsets: []const u32,
    adj_targets: []const u32,
    node_count: usize,
): std.array_list.Managed(u32)! {
    let index_of = std.array_list.Managed(u32).init(allocator); defer index_of.deinit();
    index_of.appendNTimes(NEVER, node_count)?;
    let lowlink = std.array_list.Managed(u32).init(allocator); defer lowlink.deinit();
    lowlink.appendNTimes(0, node_count)?;
    let on_stack = std.array_list.Managed(bool).init(allocator); defer on_stack.deinit();
    on_stack.appendNTimes(false, node_count)?;
    let comp_of = std.array_list.Managed(u32).init(allocator); errdefer comp_of.deinit();
    comp_of.appendNTimes(0, node_count)?;
    let tarjan_stack = std.array_list.Managed(u32).init(allocator); defer tarjan_stack.deinit();
    let call_stack = std.array_list.Managed(TarjanFrame).init(allocator); defer call_stack.deinit();
    let next_index: u32 = 0;
    let comp_count: u32 = 0;
    let root: usize = 0;
    while (root < node_count) : (root += 1) {
        if (index_of.items[root] != NEVER) continue;
        index_of.items[root] = next_index;
        lowlink.items[root] = next_index;
        next_index += 1;
        tarjan_stack.append(u32(root))?;
        on_stack.items[root] = true;
        call_stack.append(TarjanFrame{ node: u32(root), edge_idx: usize(adj_offsets[root]) })?;
        while (call_stack.items.len > 0) {
            const f_idx = call_stack.items.len - 1;
            const v = call_stack.items[f_idx].node;
            const v_end = usize(adj_offsets[usize(v) + 1]);
            const e_idx = call_stack.items[f_idx].edge_idx;
            if (e_idx < v_end) {
                call_stack.items[f_idx].edge_idx = e_idx + 1;
                const w = adj_targets[e_idx];
                const wu = usize(w);
                if (wu >= node_count) continue;
                if (index_of.items[wu] == NEVER) {
                    index_of.items[wu] = next_index;
                    lowlink.items[wu] = next_index;
                    next_index += 1;
                    tarjan_stack.append(w)?;
                    on_stack.items[wu] = true;
                    call_stack.append(TarjanFrame{ node: w, edge_idx: usize(adj_offsets[wu]) })?;
                } else if (on_stack.items[wu]) {
                    if (index_of.items[wu] < lowlink.items[usize(v)]) { lowlink.items[usize(v)] = index_of.items[wu]; }
                }
            } else {
                * = call_stack.pop();
                if (lowlink.items[usize(v)] == index_of.items[usize(v)]) {
                    while (tarjan_stack.items.len > 0) {
                        const w = tarjan_stack.pop().?;
                        on_stack.items[usize(w)] = false;
                        comp_of.items[usize(w)] = comp_count;
                        if (w == v) break;
                    }
                    comp_count += 1;
                }
                if (call_stack.items.len > 0) {
                    const p = call_stack.items[call_stack.items.len - 1].node;
                    if (lowlink.items[usize(v)] < lowlink.items[usize(p)]) { lowlink.items[usize(p)] = lowlink.items[usize(v)]; }
                }
            }
        }
    }
    return comp_of;
}

/// An import cycle swallows the error of a CommonJS file that an ES module on the cycle imports.
fn addCyclicImportLoads(
    allocator: std.mem.Allocator,
    loads: *const Loads,
    all_files: []const FileId,
    start_times: []const u32,
    input: *const EvictedInput,
    possible_loads: *std.array_list.Managed(PossibleLoad),
)! {
    const n = loads.by_file.items.len;
    let adj_offsets = std.array_list.Managed(u32).init(allocator); defer adj_offsets.deinit();
    let adj_targets = std.array_list.Managed(u32).init(allocator); defer adj_targets.deinit();
    let per_node_counts = std.array_list.Managed(u32).init(allocator); defer per_node_counts.deinit();
    per_node_counts.appendNTimes(0, n)?;
    for (file of all_files) {
        const idx = usize(file.raw);
        if (idx >= n) continue;
        let cnt: u32 = 0;
        for (ld of loads.of(file)) {
            if (ld.timing != .Deferred) { if (ld.request.file() != null) cnt += 1; }
        }
        per_node_counts.items[idx] = cnt;
    }
    adj_offsets.append(0)?;
    let total_edges: u32 = 0;
    for (c of per_node_counts.items) { total_edges += c; adj_offsets.append(total_edges)?; }
    adj_targets.appendNTimes(0, usize(total_edges))?;
    let write_pos = std.array_list.Managed(u32).init(allocator); defer write_pos.deinit();
    write_pos.appendSlice(adj_offsets.items[0..n])?;
    for (file of all_files) {
        const idx = usize(file.raw);
        if (idx >= n) continue;
        for (ld of loads.of(file)) {
            if (ld.timing != .Deferred) {
                if (target := ld.request.file()) {
                    const pos = usize(write_pos.items[idx]);
                    adj_targets.items[pos] = target.raw;
                    write_pos.items[idx] += 1;
                }
            }
        }
    }
    let component_of = computeStronglyConnectedComponents(allocator, adj_offsets.items, adj_targets.items, n)?;
    defer component_of.deinit();
    let is_added = std.array_list.Managed(bool).init(allocator); defer is_added.deinit();
    is_added.appendNTimes(false, n)?;
    for (importer of all_files) {
        if (input.module_kind_fn(input.ctx, importer) == .CommonJs) continue;
        for (ld of loads.of(importer)) {
            if (!ld.isHoisted()) break;
            const target_opt = ld.request.file();
            const _target_opt = target_opt; if (_target_opt == null) continue; const target = _target_opt.?;
            if (input.module_kind_fn(input.ctx, target) != .CommonJs) continue;
            const tidx = usize(target.raw);
            const iidx = usize(importer.raw);
            if (tidx >= n || iidx >= n) continue;
            if (component_of.items[tidx] != component_of.items[iidx]) continue;
            if (is_added.items[tidx]) continue;
            is_added.items[tidx] = true;
            const st = start_times[tidx];
            const earliest_time: u32 = if (st == NEVER) 0 else st;
            for (tload of loads.of(target)) {
                possible_loads.append(PossibleLoad{
                    earliest_time: earliest_time,
                    target: tload.request.target(),
                    may_be_caught: true,
                })?;
            }
        }
    }
}
fn findFilesThatSeveralStartedFilesReach(
    allocator: std.mem.Allocator,
    loads: *const Loads,
    all_files: []const FileId,
    started: []const FileId,
): std.array_list.Managed(bool)! {
    const n = loads.by_file.items.len;
    let first_to_reach = std.array_list.Managed(u32).init(allocator); defer first_to_reach.deinit();
    first_to_reach.appendNTimes(NOBODY, n)?;
    let is_reached_by_several = std.array_list.Managed(bool).init(allocator); errdefer is_reached_by_several.deinit();
    is_reached_by_several.appendNTimes(false, n)?;
    let to_follow = std.array_list.Managed(FileId).init(allocator); defer to_follow.deinit();
    let reached_again = std.array_list.Managed(FileId).init(allocator); defer reached_again.deinit();
    let single_buf: [1]FileId = [ FileId{ raw: 0 } ];
    let number: u32 = 0;
    for (entry_point of started) {
        to_follow.append(entry_point)?;
        while (to_follow.items.len > 0) {
            const file = to_follow.pop().?;
            const idx = usize(file.raw);
            if (idx >= n) continue;
            const first = first_to_reach.items[idx];
            if (first == number) continue;
            if (first != NOBODY) { reached_again.append(file)?; continue; }
            first_to_reach.items[idx] = number;
            for (ld of loads.of(file)) { const behind = loads.filesBehind(ld.request.target(), &single_buf, all_files); to_follow.appendSlice(behind)?; }
        }
        while (reached_again.items.len > 0) {
            const file = reached_again.pop().?;
            const idx = usize(file.raw);
            if (idx >= n) continue;
            if (is_reached_by_several.items[idx]) continue;
            is_reached_by_several.items[idx] = true;
            for (ld of loads.of(file)) {
                const behind = loads.filesBehind(ld.request.target(), &single_buf, all_files);
                reached_again.appendSlice(behind)?;
            }
        }
        number += 1;
    }
    return is_reached_by_several;
}
struct FollowItem { target: LoadTarget, may_be_caught: bool, }
fn findFilesThatMayBeLoadedBehindThrow(
    allocator: std.mem.Allocator,
    loads: *const Loads,
    all_files: []const FileId,
    settled_times: []const u32,
    possible_loads: *std.array_list.Managed(PossibleLoad),
): std.array_list.Managed(bool)! {
    std.mem.sort(PossibleLoad, possible_loads.items, empty_ctx, lessThanPossibleLoad);
    const n = settled_times.len;
    let is_followed_uncaught = std.array_list.Managed(bool).init(allocator); defer is_followed_uncaught.deinit();
    is_followed_uncaught.appendNTimes(false, n)?;
    let is_followed_caught = std.array_list.Managed(bool).init(allocator); errdefer is_followed_caught.deinit();
    is_followed_caught.appendNTimes(false, n)?;
    let any_uncaught = false;
    let any_caught = false;
    let by_name_uncaught = false;
    let by_name_caught = false;
    let to_follow = std.array_list.Managed(FollowItem).init(allocator); defer to_follow.deinit();
    let single_buf: [1]FileId = [ FileId{ raw: 0 } ];
    for (possible of possible_loads.items) {
        to_follow.append(FollowItem{ target: possible.target, may_be_caught: possible.may_be_caught })?;
        while (to_follow.items.len > 0) {
            const item = to_follow.pop().?;
            let already_seen = false;
            switch (item.target) {
                .File f => {
                    const idx = usize(f.raw);
                    if (idx >= n || settled_times[idx] <= possible.earliest_time) continue;
                    if (is_followed_caught.items[idx]) {
                        already_seen = true;
                    } else if (item.may_be_caught) {
                        is_followed_caught.items[idx] = true;
                    } else if (is_followed_uncaught.items[idx]) {
                        already_seen = true;
                    } else { is_followed_uncaught.items[idx] = true; }
                },
                .FileFoundByName => {
                    if (by_name_caught) {
                        already_seen = true;
                    } else if (item.may_be_caught) {
                        by_name_caught = true;
                    } else if (by_name_uncaught) {
                        already_seen = true;
                    } else { by_name_uncaught = true; }
                },
                .AnyFile => {
                    if (any_caught) {
                        already_seen = true;
                    } else if (item.may_be_caught) {
                        any_caught = true;
                    } else if (any_uncaught) {
                        already_seen = true;
                    } else { any_uncaught = true; }
                },
            }
            if (already_seen) continue;
            switch (item.target) {
                .File f => {
                    for (ld of loads.of(f)) {
                        const catches = ld.timing == .Guarded || ld.timing == .Deferred;
                        to_follow.append(FollowItem{ target: ld.request.target(), may_be_caught: item.may_be_caught || catches, })?;
                    }
                },
                .FileFoundByName, .AnyFile => {
                    const behind = loads.filesBehind(item.target, &single_buf, all_files);
                    for (bf of behind) {
                        to_follow.append(FollowItem{
                            target: LoadTarget{ File: bf },
                            may_be_caught: item.may_be_caught,
                        })?;
                    }
                },
            }
        }
    }
    return is_followed_caught;
}
