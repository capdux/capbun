// Source: bun-v1.5.0 src/aot/compile.rs | Eco: decouple

import paths_mod from "./compile/paths.cp";
import stage_types from "./compile/stage_types.cp";
import load_stage from "./compile/load_stage.cp";
import bind_stage from "./compile/bind_stage.cp";
import lower_stage from "./compile/lower_stage.cp";
import link_stage from "./compile/link_stage.cp";
import diag_codes from "./diagnostic_codes.cp";
import diagnostics_mod from "./diagnostics.cp";
import diag_sink from "./diagnostics/sink.cp";
import emit_layout from "./emit/layout.cp";
import emit_tables from "./emit/tables.cp";
import wire_records from "./emit/wire_records.cp";
import ast_lower from "./emit/ast_lower.cp";
import engine_mod from "./engine.cp";
import module_keys_mod from "./module_keys.cp";
import module_list_mod from "./module_list.cp";
import options_mod from "./options.cp";
import stats_mod from "./statistics.cp";
import aot_opts from "../options_types/aot_options.cp";
import database_log from "../bundler/aot/database_log.cp";

pub const EntryPointPaths = paths_mod.EntryPointPaths;
pub const FolderPaths = paths_mod.FolderPaths;
pub const FollowedName = paths_mod.FollowedName;
pub const Code = diag_codes.Code;
pub const Diagnostic = diagnostics_mod.Diagnostic;
pub const Diagnostics = diagnostics_mod.Diagnostics;
pub const InternalError = diagnostics_mod.InternalError;
pub const LoadMessages = diagnostics_mod.LoadMessages;
pub const Log = diagnostics_mod.Log;
pub const EngineOptions = engine_mod.EngineOptions;
pub const EngineRequest = engine_mod.EngineRequest;
pub const EngineResult = engine_mod.EngineResult;
pub const ModuleList = module_list_mod.ModuleList;
pub const Options = options_mod.Options;
pub const PathOptions = options_mod.PathOptions;
pub const LimitValues = stats_mod.LimitValues;
pub const Stage = stats_mod.Stage;
pub const StageClock = stats_mod.StageClock;
pub const StepClock = stats_mod.StepClock;
pub const Statistics = stats_mod.Statistics;
pub const ExplainSet = aot_opts.ExplainSet;
pub const TargetPlatform = aot_opts.TargetPlatform;

pub enum PlatformMask: u8 {
    Darwin = 1,
    Linux = 2,
    Windows = 4,

    static fn host(): PlatformMask {
        return switch (@import("builtin").os.tag) {
            .macos => .Darwin,
            .windows => .Windows,
            else => .Linux,
        };
    }
}

pub enum CodeOfWorkers: u8 {
    NoneNamed,
    Compiled,
    Unseen,
}

pub enum CodeLoadedAtRunTime: u8 {
    None,
    /// An option or an import of uncompiled code tells of it.
    Announced,
    ByUnknownNamesAlone,
}

pub struct PathOffset {
    path: std.array_list.Managed(u8),
    offset: u32,

    ~init() { _.path.deinit(); }
}

pub struct ImporterRecord {
    file: std.array_list.Managed(u8),
    importer: std.array_list.Managed(u8),

    ~init() {
        _.file.deinit();
        _.importer.deinit();
    }
}

pub struct AddedBuiltinName {
    id: u32,
    name: std.array_list.Managed(u8),

    ~init() { _.name.deinit(); }
}

pub struct ModulePathEntry {
    index: usize,
    path: std.array_list.Managed(u8),

    ~init() { _.path.deinit(); }
}

pub struct FileMessageEntry {
    file_id: u32,
    message: std.array_list.Managed(u8),

    ~init() { _.message.deinit(); }
}

pub struct CircularRuntimeEntry {
    file_id: u32,
    cycle_id: u32,
}

pub struct NameOfLoad {
    module_index: u32,
    specifier: std.array_list.Managed(u8),

    ~init() { _.specifier.deinit(); }
}

pub struct SourceTextEntry {
    path: std.array_list.Managed(u8),
    function_source: std.array_list.Managed(u8),
    is_runtime: bool,

    ~init() {
        _.path.deinit();
        _.function_source.deinit();
    }
}

pub struct SourceTexts {
    allocator: std.mem.Allocator,
    modules: std.array_list.Managed(SourceTextEntry),

    static fn init(allocator: std.mem.Allocator): SourceTexts {
        return SourceTexts{
            allocator: allocator,
            modules: std.array_list.Managed(SourceTextEntry).init(allocator),
        };
    }

    ~init() {
        for (*m of _.modules.items) m.~init();
        _.modules.deinit();
    }

    fn path(module_idx: usize): []const u8 {
        if (module_idx >= _.modules.items.len) return "";
        return _.modules.items[module_idx].path.items;
    }

    fn isRuntime(module_idx: usize): bool {
        if (module_idx >= _.modules.items.len) return false;
        return _.modules.items[module_idx].is_runtime;
    }

    fn functionSourceLen(module_idx: usize): usize {
        if (module_idx >= _.modules.items.len) return 0;
        return _.modules.items[module_idx].function_source.items.len;
    }

    fn copyFunctionSourceTo(module_idx: usize, dst: []u8) {
        if (module_idx >= _.modules.items.len) return;
        const src = _.modules.items[module_idx].function_source.items;
        const n = @min(src.len, dst.len);
        @memcpy(dst[0..n], src[0..n]);
    }
}

pub struct StartedWorkers {
    root_folders_spelled: std.array_list.Managed(u8),
    levels_above_root: usize,
    program_files: std.array_list.Managed(EntryPointPaths),
    /// What `encodePrefixedForm` makes of each.
    prefixed_forms: std.array_list.Managed(u8),
    code: CodeOfWorkers,
    names: std.array_list.Managed(EntryPointPaths),
    followed_at: std.array_list.Managed(PathOffset),
    named_at: std.array_list.Managed(PathOffset),
    names_of_loads: std.array_list.Managed(NameOfLoad),
    names_followed: std.array_list.Managed(FollowedName),
    names_plugin: bool,
    /// What a warning says of names that lead out of the root directory.
    names_left_out: std.array_list.Managed(u8),

    static fn init(allocator: std.mem.Allocator): StartedWorkers {
        return StartedWorkers{
            root_folders_spelled: std.array_list.Managed(u8).init(allocator),
            levels_above_root: 0,
            program_files: std.array_list.Managed(EntryPointPaths).init(allocator),
            prefixed_forms: std.array_list.Managed(u8).init(allocator),
            code: .NoneNamed,
            names: std.array_list.Managed(EntryPointPaths).init(allocator),
            followed_at: std.array_list.Managed(PathOffset).init(allocator),
            named_at: std.array_list.Managed(PathOffset).init(allocator),
            names_of_loads: std.array_list.Managed(NameOfLoad).init(allocator),
            names_followed: std.array_list.Managed(FollowedName).init(allocator),
            names_plugin: false,
            names_left_out: std.array_list.Managed(u8).init(allocator),
        };
    }

    ~init() {
        _.root_folders_spelled.deinit();
        for (*pf of _.program_files.items) pf.~init();
        _.program_files.deinit();
        _.prefixed_forms.deinit();
        for (*n of _.names.items) n.~init();
        _.names.deinit();
        for (*f of _.followed_at.items) f.~init();
        _.followed_at.deinit();
        for (*na of _.named_at.items) na.~init();
        _.named_at.deinit();
        for (*nl of _.names_of_loads.items) nl.~init();
        _.names_of_loads.deinit();
        for (*nf of _.names_followed.items) nf.~init();
        _.names_followed.deinit();
        _.names_left_out.deinit();
    }
}

pub struct ProgramSummary {
    entry_points: std.array_list.Managed(EntryPointPaths),
    folders: std.array_list.Managed(FolderPaths),
    texts: SourceTexts,
    statistics: Statistics,
    modules: ModuleList?,

    static fn init(allocator: std.mem.Allocator): ProgramSummary {
        return ProgramSummary{
            entry_points: std.array_list.Managed(EntryPointPaths).init(allocator),
            folders: std.array_list.Managed(FolderPaths).init(allocator),
            texts: SourceTexts.init(allocator),
            statistics: Statistics.init(),
            modules: null,
        };
    }

    ~init() {
        for (*ep of _.entry_points.items) ep.~init();
        _.entry_points.deinit();
        for (*f of _.folders.items) f.~init();
        _.folders.deinit();
        _.texts.~init();
        if (*m := _.modules) m.~init();
    }
}

pub struct ProgramModule {
    path: std.array_list.Managed(u8),
    body_fn: u32?,
    function_source: std.array_list.Managed(u8),
    lowered: ast_lower.LoweredModule?,

    ~init() {
        _.path.deinit();
        _.function_source.deinit();
        if (*lm := _.lowered) lm.~init();
    }
}

pub struct RuntimeFunctionEntry {
    runtime_id: u32,
    function_index: u32,
}

pub struct OpenedNameEntry {
    holder_wire: u32,
    name: std.array_list.Managed(u8),

    ~init() { _.name.deinit(); }
}

pub struct Program {
    modules: std.array_list.Managed(ProgramModule),
    runtime_functions: std.array_list.Managed(RuntimeFunctionEntry),
    opened_names: std.array_list.Managed(OpenedNameEntry),
    function_count: usize,

    static fn init(allocator: std.mem.Allocator): Program {
        return Program{
            modules: std.array_list.Managed(ProgramModule).init(allocator),
            runtime_functions: std.array_list.Managed(RuntimeFunctionEntry).init(allocator),
            opened_names: std.array_list.Managed(OpenedNameEntry).init(allocator),
            function_count: 0,
        };
    }

    ~init() {
        for (*m of _.modules.items) m.~init();
        _.modules.deinit();
        _.runtime_functions.deinit();
        for (*o of _.opened_names.items) o.~init();
        _.opened_names.deinit();
    }
}

pub struct LinkedProgram {
    program: Program,
    summary: ProgramSummary,

    ~init() {
        _.program.~init();
        _.summary.~init();
    }
}

pub struct Compilation {
    engine: EngineResult,
    summary: ProgramSummary,
    started_workers: StartedWorkers,
    holds_source_paths: bool,
    names_added_to_builtins: std.array_list.Managed(AddedBuiltinName),
    importers: std.array_list.Managed(ImporterRecord),

    ~init() {
        _.engine.~init();
        _.summary.~init();
        _.started_workers.~init();
        for (*nb of _.names_added_to_builtins.items) nb.~init();
        _.names_added_to_builtins.deinit();
        for (*imp of _.importers.items) imp.~init();
        _.importers.deinit();
    }
}

pub struct BuildFailed {
    stage: Stage,
    is_internal_error: bool,
    statistics: Statistics,
    has_compilation: bool,
}

pub union(enum) CompileOutcome {
    Ok: Compilation,
    Failed: BuildFailed,
}

pub union(enum) LinkOutcome {
    Ok: LinkedProgram,
    Failed: BuildFailed,
}

pub struct ProgramBytes {
    bytes: std.array_list.Managed(u8),
    external_bodies_size: usize,

    static fn init(allocator: std.mem.Allocator): ProgramBytes {
        return ProgramBytes{
            bytes: std.array_list.Managed(u8).init(allocator),
            external_bodies_size: 0,
        };
    }

    ~init() { _.bytes.deinit(); }

    fn asSlice(): []const u8 { return _.bytes.items; }

    fn sizeWithExternalBodies(): usize {
        return _.bytes.items.len + _.external_bodies_size;
    }

    fn freeBytes(*_) {
        _.bytes.clearAndFree();
    }
}

pub struct FrontEndOutput {
    program: Program,
    texts: SourceTexts,
    entry_points: std.array_list.Managed(EntryPointPaths),
    folders: std.array_list.Managed(FolderPaths),
    holds_source_paths: bool,
    hides_names: bool,
    modules: ModuleList?,

    static fn init(allocator: std.mem.Allocator): FrontEndOutput {
        return FrontEndOutput{
            program: Program.init(allocator),
            texts: SourceTexts.init(allocator),
            entry_points: std.array_list.Managed(EntryPointPaths).init(allocator),
            folders: std.array_list.Managed(FolderPaths).init(allocator),
            holds_source_paths: false,
            hides_names: false,
            modules: null,
        };
    }

    ~init() {
        _.program.~init();
        _.texts.~init();
        for (*ep of _.entry_points.items) ep.~init();
        _.entry_points.deinit();
        for (*f of _.folders.items) f.~init();
        _.folders.deinit();
        if (*m := _.modules) m.~init();
    }
}

pub struct WitnessRef {
    module_index: u32,
    offset: u32,
    has_location: bool,
}

pub fn fillFunctionSources(allocator: std.mem.Allocator, program: *Program, texts: *const SourceTexts)! {
    for (index of 0..program.modules.items.len) {
        const len = texts.functionSourceLen(index);
        if (len > 0) {
            program.modules.items[index].function_source.clearRetainingCapacity();
            program.modules.items[index].function_source.resize(len)?;
            texts.copyFunctionSourceTo(index, program.modules.items[index].function_source.items);
        }
    }
    * = allocator;
}

pub fn collectNamesAddedToBuiltins(
    allocator: std.mem.Allocator,
    program: *const Program,
): std.array_list.Managed(AddedBuiltinName)! {
    let out = std.array_list.Managed(AddedBuiltinName).init(allocator);
    for (opened of program.opened_names.items) {
        let name_copy = std.array_list.Managed(u8).init(allocator);
        name_copy.appendSlice(opened.name.items)?;
        out.append(AddedBuiltinName{ id: opened.holder_wire, name: move name_copy })?;
    }
    return move out;
}

pub fn isWitnessAmong(witness: WitnessRef, places: []const PathOffset, texts: *const SourceTexts): bool {
    if (!witness.has_location) return false;
    const p = texts.path(usize(witness.module_index));
    for (place of places) {
        if (place.offset == witness.offset && std.mem.eql(u8, place.path.items, p)) {
            return true;
        }
    }
    return false;
}

pub fn collectPathsOfModulesWithoutBodies(
    allocator: std.mem.Allocator,
    program: *const Program,
): std.array_list.Managed(ModulePathEntry)! {
    let out = std.array_list.Managed(ModulePathEntry).init(allocator);
    for (index of 0..program.modules.items.len) {
        if (program.modules.items[index].body_fn == null) {
            let p = std.array_list.Managed(u8).init(allocator);
            p.appendSlice(program.modules.items[index].path.items)?;
            out.append(ModulePathEntry{ index: index, path: move p })?;
        }
    }
    return move out;
}

pub fn describeMissingLibraryModules(
    allocator: std.mem.Allocator,
    missing_module_indices: []const u32,
    paths_without_bodies: []const ModulePathEntry,
): (std.array_list.Managed(u8))?! {
    if (missing_module_indices.len == 0) return null;
    let out = std.array_list.Managed(u8).init(allocator);
    out.appendSlice("the program evaluates built-in modules that the load stage removed: ")?;
    for (i of 0..missing_module_indices.len) {
        if (i > 0) out.appendSlice(", ")?;
        const target = usize(missing_module_indices[i]);
        let lo: usize = 0;
        let hi: usize = paths_without_bodies.len;
        let found: ([]const u8)? = null;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const cur = paths_without_bodies[mid].index;
            if (cur == target) {
                found = paths_without_bodies[mid].path.items;
                break;
            }
            if (cur < target) lo = mid + 1 else hi = mid;
        }
        if (name := found) {
            out.appendSlice(name)?;
        } else {
            let num_buf: [32]u8 = undefined;
            const formatted = std.fmt.bufPrint(&num_buf, "number {d}", .{missing_module_indices[i]}) catch "";
            out.appendSlice(formatted)?;
        }
    }
    return move out;
}

fn isRelativePath(path: []const u8): bool {
    return std.mem.startsWith(u8, path, "./")
        || std.mem.startsWith(u8, path, "../")
        || std.mem.eql(u8, path, ".")
        || std.mem.eql(u8, path, "..");
}

pub fn namesOneOf(
    name: []const u8,
    entry_points: []const EntryPointPaths,
    worker_names: []const EntryPointPaths,
    paths: *const PathOptions,
    levels_above_root: usize,
): bool {
    * = paths;
    * = levels_above_root;
    for (file of entry_points) {
        if (std.mem.eql(u8, file.public_path.items, name)
            || std.mem.eql(u8, file.source_path.items, name))
        {
            return true;
        }
    }
    for (file of worker_names) {
        if (std.mem.eql(u8, file.public_path.items, name)
            || std.mem.eql(u8, file.source_path.items, name))
        {
            return true;
        }
    }
    if (isRelativePath(name)) {
        for (file of entry_points) {
            if (std.mem.endsWith(u8, file.public_path.items, name)) return true;
        }
    }
    return false;
}

pub type ResolvedPathOpt = ([]u8)?;
pub const ResolveModuleFn = *const fn (*!?, std.mem.Allocator, []const u8, []const u8) ResolvedPathOpt;

pub struct ModuleResolver {
    ctx: *!?,
    resolve_fn: ResolveModuleFn,
}

pub struct Build {
    allocator: std.mem.Allocator,
    options: *const Options!,
    module_resolver: ModuleResolver?,
    threads: usize,
    platform: PlatformMask,
    limits: LimitValues,
    diagnostics: Diagnostics,
    clock: StageClock,
    statistics: Statistics,
    paths_of_modules_without_bodies: std.array_list.Managed(ModulePathEntry),
    unreached_runtime_files: std.array_list.Managed(u32),
    circular_runtime_files: std.array_list.Managed(CircularRuntimeEntry),
    written_function_names: std.array_list.Managed(u8),
    resolves_that_miss: std.array_list.Managed(Diagnostic),
    missing_node_workers: std.array_list.Managed(Diagnostic),
    adjacent_web_assembly: std.array_list.Managed(FileMessageEntry),
    files_of_guesses: std.array_list.Managed(u32),
    refused_guessed_files: std.array_list.Managed(FileMessageEntry),
    started_workers: StartedWorkers,
    importers: std.array_list.Managed(ImporterRecord),
    stays_in_compiled_files: bool,
    keeps_library_code_without_names: bool,
    hands_code_over_beside_program: bool,

    static fn init(
        allocator: std.mem.Allocator,
        options: *const Options!,
        limits: LimitValues,
    ): Build {
        unsafe { options.debugAssertValid(); }
        const aot_ptr = unsafe { options.aot };
        const plat: PlatformMask = if (p := unsafe { aot_ptr.platform })
            switch (p) {
                .Darwin => .Darwin,
                .Linux => .Linux,
                .Windows => .Windows,
            }
        else
            PlatformMask.host();
        return Build{
            allocator: allocator,
            options: options,
            module_resolver: null,
            threads: unsafe { options.threadCount() },
            platform: plat,
            limits: limits,
            diagnostics: Diagnostics.init(allocator),
            clock: StageClock.init(),
            statistics: Statistics.init(),
            paths_of_modules_without_bodies: std.array_list.Managed(ModulePathEntry).init(allocator),
            unreached_runtime_files: std.array_list.Managed(u32).init(allocator),
            circular_runtime_files: std.array_list.Managed(CircularRuntimeEntry).init(allocator),
            written_function_names: std.array_list.Managed(u8).init(allocator),
            resolves_that_miss: std.array_list.Managed(Diagnostic).init(allocator),
            missing_node_workers: std.array_list.Managed(Diagnostic).init(allocator),
            adjacent_web_assembly: std.array_list.Managed(FileMessageEntry).init(allocator),
            files_of_guesses: std.array_list.Managed(u32).init(allocator),
            refused_guessed_files: std.array_list.Managed(FileMessageEntry).init(allocator),
            started_workers: StartedWorkers.init(allocator),
            importers: std.array_list.Managed(ImporterRecord).init(allocator),
            stays_in_compiled_files: false,
            keeps_library_code_without_names: false,
            hands_code_over_beside_program: false,
        };
    }

    ~init() {
        _.diagnostics.~init();
        for (*mp of _.paths_of_modules_without_bodies.items) mp.~init();
        _.paths_of_modules_without_bodies.deinit();
        _.unreached_runtime_files.deinit();
        _.circular_runtime_files.deinit();
        _.written_function_names.deinit();
        for (*d of _.resolves_that_miss.items) d.~init();
        _.resolves_that_miss.deinit();
        for (*d of _.missing_node_workers.items) d.~init();
        _.missing_node_workers.deinit();
        for (*a of _.adjacent_web_assembly.items) a.~init();
        _.adjacent_web_assembly.deinit();
        _.files_of_guesses.deinit();
        for (*r of _.refused_guessed_files.items) r.~init();
        _.refused_guessed_files.deinit();
        _.started_workers.~init();
        for (*imp of _.importers.items) imp.~init();
        _.importers.deinit();
    }

    fn threadsOfEngine(bytes: *const ProgramBytes): usize {
        const PROGRAM_BYTES_PER_THREAD: usize = 256 << 10;
        const total = bytes.sizeWithExternalBodies();
        const useful = @max((total + PROGRAM_BYTES_PER_THREAD - 1) / PROGRAM_BYTES_PER_THREAD, 1);
        const aot_ptr = unsafe { _.options.aot };
        if ((unsafe { aot_ptr.thread_count } ?? 0) > 0) return _.threads;
        return @min(_.threads, useful);
    }

    fn stopIfErrors(stage: Stage): Stage? {
        return if (_.diagnostics.hasErrors()) stage else null;
    }

    fn emitProgram(*_, output: *FrontEndOutput): ProgramBytes! {
        let missing = collectPathsOfModulesWithoutBodies(_.allocator, &output.program)?;
        for (*old of _.paths_of_modules_without_bodies.items) old.~init();
        _.paths_of_modules_without_bodies.deinit();
        _.paths_of_modules_without_bodies = move missing;

        const fn_count = output.program.function_count;
        for (m of output.program.modules.items) {
            if (body := m.body_fn) {
                if (usize(body) >= fn_count) {
                    let msg = std.array_list.Managed(u8).init(_.allocator);
                    msg.appendSlice("the program refers to a function that the link stage did not pass on")?;
                    _.diagnostics.addInternalError(InternalError{ stage: @intFromEnum(Stage.LinkAndEmit), message: move msg })?;
                    return error.EmitFunctionOutOfRange;
                }
            }
        }
        for (rf of output.program.runtime_functions.items) {
            if (usize(rf.function_index) >= fn_count) {
                let msg = std.array_list.Managed(u8).init(_.allocator);
                msg.appendSlice("the program refers to a function that the link stage did not pass on")?;
                _.diagnostics.addInternalError(InternalError{ stage: @intFromEnum(Stage.LinkAndEmit), message: move msg })?;
                return error.EmitFunctionOutOfRange;
            }
        }
        const aot_ptr = unsafe { _.options.aot };
        let writes_ir = false;
        unsafe { if (p := aot_ptr.ir_output_path) { writes_ir = p.len_val > 0; } }
        if (writes_ir) {
            fillFunctionSources(_.allocator, &output.program, &output.texts)?;
        }
        return emitWireProgram(_.allocator, output);
    }

    /// Writes the emitted program bytes followed by the engine option record bytes.
    fn writeProgramFile(*_, bytes: *const ProgramBytes, engine_options: *const EngineOptions): bool {
        const aot_ptr = unsafe { _.options.aot };
        let path: []const u8 = "";
        unsafe { if (p := aot_ptr.ir_output_path) { path = p.asSlice(); } }
        if (path.len == 0) return true;
        let record_bytes = engine_options.recordBytes(_.allocator) catch return false;
        defer record_bytes.deinit();
        const file = std.fs.cwd().createFile(path, .{ .truncate = true }) catch return false;
        defer file.close();
        file.writeAll(bytes.asSlice()) catch return false;
        file.writeAll(record_bytes.items) catch return false;
        return true;
    }

    fn isStartFollowedByLoad(witness: WitnessRef, texts: *const SourceTexts): bool {
        if (!witness.has_location) return false;
        if (texts.isRuntime(usize(witness.module_index))) return true;
        return isWitnessAmong(witness, _.started_workers.followed_at.items, texts);
    }

    /// A URL that the build doesn't know may name a file on disk.
    fn mayStartFromDisk(witness: WitnessRef, texts: *const SourceTexts): bool {
        const aot_ptr = unsafe { _.options.aot };
        return unsafe { aot_ptr.loads_code_from_disk }
            && !isWitnessAmong(witness, _.started_workers.named_at.items, texts);
    }

    fn reportMissingLibraryModules(*_, missing_indices: []const u32)! {
        if (unsafe { _.options.load.omits_builtin_modules }) return;
        const msg_opt = describeMissingLibraryModules(
            _.allocator,
            missing_indices,
            _.paths_of_modules_without_bodies.items,
        )?;
        const msg = msg_opt ?? return;
        _.diagnostics.addInternalError(InternalError{
            stage: @intFromEnum(Stage.Load),
            message: move msg,
        })?;
    }

    fn failAt(*_, stage: Stage): BuildFailed {
        _.clock.addTo(&_.statistics);
        return BuildFailed{
            stage: stage,
            is_internal_error: _.diagnostics.hasInternalErrors(),
            statistics: _.statistics,
            has_compilation: false,
        };
    }

    fn runFrontEnd(*_): FrontEndOutput {
        const aot_ptr = unsafe { _.options.aot };
        const stage_platform: stage_types.Platform = switch (_.platform) {
            .Darwin => .MacOs,
            .Windows => .Windows,
            .Linux => .Linux,
        };
        const proj_root = unsafe { _.options.load.project_root.items };
        const root_dir = unsafe { _.options.paths.root_directory.items };
        const runs_tests = unsafe { _.options.load.runsTests() };
        const runs_in_place = unsafe { aot_ptr.runs_in_place };
        const checks_only = unsafe { aot_ptr.checks_only };
        const explains = @as(u8, @truncate(unsafe { aot_ptr.explain.bits_val }));

        let entry_paths = std.array_list.Managed([]const u8).init(_.allocator);
        defer entry_paths.deinit();
        let ext_pkgs = std.array_list.Managed([]const u8).init(_.allocator);
        defer ext_pkgs.deinit();
        let ep_i: usize = 0;
        const raw_entries = unsafe { _.options.entry_points.items };
        while (ep_i < raw_entries.len) : (ep_i += 1) {
            entry_paths.append(raw_entries[ep_i].items) catch {};
        }
        let all_paths = std.array_list.Managed([]const u8).init(_.allocator);
        defer all_paths.deinit();
        let all_sources = std.array_list.Managed([]const u8).init(_.allocator);
        defer {
            for (src of all_sources.items) {
                if (src.len > 0) _.allocator.free(src);
            }
            all_sources.deinit();
        }
        let owned_paths = std.array_list.Managed([]u8).init(_.allocator);
        defer {
            for (p of owned_paths.items) {
                _.allocator.free(p);
            }
            owned_paths.deinit();
        }
        let resolved_deps = ast_lower.ResolvedDeps.init(_.allocator);
        defer resolved_deps.~init();
        const dynamic_test_loads = runs_tests && unsafe { aot_ptr.loads_code_from_disk };
        if (dynamic_test_loads) {
            for (ep of entry_paths.items) {
                all_paths.append(ep) catch {};
                all_sources.append(if (ep.len > 0) ast_lower.readEntrySource(_.allocator, ep) else "") catch {};
            }
        } else {
            discoverModulesDFS(_.allocator, entry_paths.items, _.module_resolver, *all_paths, *all_sources, *owned_paths, *resolved_deps, unsafe { &_.options.load.externals }, *_.diagnostics);
        }
        if (_.diagnostics.hasErrors()) {
            return FrontEndOutput.init(_.allocator);
        }
        const raw_exts = unsafe { _.options.load.externals.packages.items };
        let ex_i: usize = 0;
        while (ex_i < raw_exts.len) : (ex_i += 1) {
            ext_pkgs.append(raw_exts[ex_i].items) catch {};
        }

        // Build real per-file inputs for Stages 1-3 when entry sources are available
        let stage_file_ids = std.array_list.Managed(stage_types.FileId).init(_.allocator);
        defer stage_file_ids.deinit();
        let load_mod_paths = std.array_list.Managed(stage_types.ModulePaths).init(_.allocator);
        defer load_mod_paths.deinit();
        let load_compiled = std.array_list.Managed(load_stage.CompiledFile).init(_.allocator);
        defer load_compiled.deinit();
        let bind_meta_sources = std.array_list.Managed(bind_stage.FileMetaSource).init(_.allocator);
        defer bind_meta_sources.deinit();
        let bind_compiled = std.array_list.Managed(bind_stage.CompiledFile).init(_.allocator);
        defer bind_compiled.deinit();
        let lower_metas = std.array_list.Managed(lower_stage.FileMeta).init(_.allocator);
        defer lower_metas.deinit();

        const empty_load_hir = load_stage.Hir{
            exprs: &[],
            calls: &[],
            call_args: &[],
            import_attributes: &[],
        };
        const empty_load_analysis = load_stage.FileAnalysis{
            import_sites: &[],
            alternatives: &[],
            names_from_data_files: &[],
            options_of_resolves_with_unread_folders: &[],
            made_requires_out_of_sight: &[],
            decisions: load_stage.Decisions{ dead_exprs: &[], constants: &[] },
        };
        const empty_load_bound = load_stage.BoundFile{ expr_bindings: &[] };
        const empty_bind_analysis = bind_stage.FileAnalysis{
            import_sites: &[],
            decisions: bind_stage.Decisions{ dead_stmts: &[], dead_exprs: &[], constants: &[] },
            unknown_path_reads: &[],
            own_folder_arguments: &[],
            own_url_arguments: &[],
            caller_relative_reads: &[],
            module_relative_reads: &[],
            module_relative_patterns: &[],
            reads_ruled_out: &[],
            patterns_ruled_out: &[],
            reads_below_working_folder: &[],
            named_paths: &[],
            kept_paths: &[],
            folders_entered: &[],
            path_listings: &[],
            path_queries: &[],
            reading_functions: &[],
            paths_created: &[],
            web_assembly_names: &[],
            error_count: 0,
        };
        const empty_bind_bound = bind_stage.BoundFile{
            expr_bindings: &[],
            ident_bindings: &[],
            parent_exprs: &[],
            parent_stmts: &[],
            var_stmt: &[],
            case_stmt: &[],
            prop_owner: &[],
            fns: &[],
            param_symbols: &[],
            stable_symbols: &[],
            symbol_initializers: &[],
            has_eval_scopes: false,
        };

        let real_entry_count: usize = 0;
        let fi: usize = 0;
        while (fi < all_paths.items.len && fi < all_sources.items.len) : (fi += 1) {
            const ep_path = all_paths.items[fi];
            const ep_src = all_sources.items[fi];
            const fid = @as(stage_types.FileId, @intCast(fi));
            const is_entry = isInEntryPaths(entry_paths.items, ep_path);
            const is_json_or_db = isJsonOrDbExtension(ep_path);
            const is_asset = isAssetFile(ep_path, ep_src, is_entry);
            const is_file_asset = is_asset && !is_json_or_db;
            const mod_paths = stage_types.ModulePaths{
                display_path: ep_path,
                public_path: ep_path,
                diagnostic_path: ep_path,
            };
            if (ep_src.len > 0 && !is_file_asset) {
                stage_file_ids.append(fid) catch {};
                real_entry_count += 1;
            }
            load_mod_paths.append(mod_paths) catch {};
            load_compiled.append(load_stage.CompiledFile{
                file: fid,
                file_name: ep_path,
                hir: empty_load_hir,
                analysis: empty_load_analysis,
                bound: empty_load_bound,
                parsed: null,
                code_answers: &[],
            }) catch {};
            const meta_loader: bind_stage.Loader = if (is_file_asset)
                .File
            else if (is_json_or_db)
                bind_stage.loader_by_path(ep_path)
            else
                .Other;
            bind_meta_sources.append(bind_stage.FileMetaSource{
                paths: mod_paths,
                loader: meta_loader,
                is_data: is_asset,
                has_source_path: true,
                byte_count: ep_src.len,
            }) catch {};
            bind_compiled.append(bind_stage.CompiledFile{
                file: fid,
                file_name: ep_path,
                hir: bind_stage.Hir{
                    exprs: &[],
                    stmts: &[],
                    calls: &[],
                    call_args: &[],
                    pats: &[],
                    params: &[],
                    fns: &[],
                    text: ep_src,
                },
                analysis: empty_bind_analysis,
                bound: empty_bind_bound,
                parsed: null,
                code_answers: &[],
                has_answers: false,
            }) catch {};
            lower_metas.append(lower_stage.FileMeta{
                file: fid,
                file_name: ep_path,
                public_path: ep_path,
                text: ep_src,
                origin: .ProgramSource,
                kind: .EsModule,
                lowering_kind: if (ep_src.len > 0 && !is_file_asset) .Module else null,
                is_data: is_asset,
                has_source_path: true,
                is_plugin_module: false,
                is_plugin_source: false,
                is_found_by_computed_names_alone: false,
                is_module_form: true,
                is_placeholder: false,
                is_unloadable: false,
                matches_own_project_checks: true,
                script_for_project: false,
                ran_out_of_stack: false,
                deepest_nesting: 0,
                has_missing_class_symbol: false,
                has_fold_errors: false,
                first_fold_error: null,
                mentions_resolve_filename: false,
                makes_registries: false,
                mentions_evaluator: false,
                loads_unknown_modules: false,
                hir_diagnostics: &[],
                ident_bindings: &[],
                import_sites: &[],
                dead_exprs: &[],
            }) catch {};
        }

        // Stage 1: Load
        _.clock.start(.Load);
        const load_aot = load_stage.AotOptions{
            thread_count: if (tc_val := unsafe { aot_ptr.thread_count }) (if (tc_val > 0) usize(tc_val) else null) else null,
            runs_in_place: runs_in_place,
            runs_tests: runs_tests,
            checks_only: checks_only,
            looks_for_type_errors: false,
            dependency_type_errors: .NotChecked,
            discards_first_visits: false,
            check_order: .Default,
            takes_first_texts: false,
            only_tests_load_code_from_disk: unsafe { aot_ptr.only_tests_load_code_from_disk },
            loads_code_from_disk: unsafe { aot_ptr.loads_code_from_disk },
            admits_inspector: unsafe { aot_ptr.admits_inspector },
            explain: explains,
        };
        const load_opts = load_stage.LoadOptions{
            omits_builtin_modules: unsafe { _.options.load.omits_builtin_modules },
            runs_tests_flag: runs_tests,
            project_root: proj_root,
            external_packages: ext_pkgs.items,
        };
        const load_build_opts = load_stage.BuildOptions{
            aot: load_aot,
            load: load_opts,
            code: load_stage.CodeOptions.bun_run(root_dir),
            entry_points: all_paths.items,
            root_directory: root_dir,
        };
        const load_provider = load_stage.SourceProvider{
            has_resolve_plugins_flag: false,
            asset_prefixes: &[],
            package_prefixes: &[],
        };
        let load_build = load_stage.Build.init(_.allocator, &load_build_opts, &load_provider, stage_platform, _.threads);
        const empty_atoms = stage_types.AtomTable{ entries: &[] };
        const load_files = load_stage.ProgramFiles{
            compiled_files: stage_file_ids.items,
            entry_points: stage_file_ids.items,
            modules: if (real_entry_count > 0) load_compiled.items else &[],
            atoms: empty_atoms,
        };
        let app_sources = load_stage.Sources.init(_.allocator, root_dir, 0, if (real_entry_count > 0) load_mod_paths.items else &[]);
        let rt_sources = load_stage.Sources.init(_.allocator, null, 0, &[]);
        const load_contents = load_stage.ProgramContents.init(_.allocator);
        const load_roots = load_stage.RuntimeRoots.init(_.allocator);
        let load_host = load_stage.LoadHost.init(_.allocator, proj_root);
        let load_found = load_stage.FoundByLoad.init(_.allocator);
        const load_summary = load_build.load_in_new_sessions(
            .FinishedLater,
            &load_files,
            &app_sources,
            &rt_sources,
            &load_contents,
            &load_roots,
            &load_host,
            move load_found,
        ) catch e => {
            let msg = std.array_list.Managed(u8).init(_.allocator);
            msg.appendSlice("load stage failed: ") catch {};
            msg.appendSlice(@errorName(e)) catch {};
            _.diagnostics.addInternalError(InternalError{
                stage: @intFromEnum(Stage.Load),
                message: move msg,
            }) catch {};
            _.clock.stop();
            return FrontEndOutput.init(_.allocator);
        };
        _.stays_in_compiled_files = load_summary.stays_in_compiled_files;
        _.keeps_library_code_without_names = load_summary.keeps_library_code_without_names;
        _.started_workers.code = switch (load_summary.worker_code) {
            .NoneNamed => .NoneNamed,
            .Compiled => .Compiled,
            .Unseen => .Unseen,
        };
        _.started_workers.levels_above_root = load_build.started_workers.levels_above_root;
        if (_.diagnostics.hasErrors()) {
            _.clock.stop();
            return FrontEndOutput.init(_.allocator);
        }

        // Stage 2: Bind
        _.clock.start(.BindModules);
        const bind_output: bind_stage.CompiledOutput = if (_.hands_code_over_beside_program) .WithRuntime else .ProgramFile;
        const bind_opts = bind_stage.BuildOptions{
            runs_tests_flag: runs_tests,
            runs_in_place: runs_in_place,
            admits_inspector: unsafe { aot_ptr.admits_inspector },
            isolates_code_from_disk: unsafe { aot_ptr.isolates_code_from_disk },
            counts_executions: unsafe { aot_ptr.counts_executions },
            output: bind_output,
            explain: explains,
            project_root: proj_root,
            root_directory: root_dir,
            entry_point_count: all_paths.items.len,
        };
        let bind_provider = bind_stage.SourceProvider.init(_.allocator);
        let bind_build = bind_stage.Build.init(_.allocator, &bind_opts, &bind_provider, stage_platform);
        const bind_files = bind_stage.ProgramFiles{
            compiled_files: stage_file_ids.items,
            entry_points: stage_file_ids.items,
            modules: if (real_entry_count > 0) bind_compiled.items else &[],
            atoms: empty_atoms,
        };
        const bind_sources = bind_stage.Sources{
            per_file: if (real_entry_count > 0) bind_meta_sources.items else &[],
            entry_point_files: stage_file_ids.items,
        };
        const bind_view = bind_stage.ProgramView{
            files: &bind_files,
            sources: &bind_sources,
        };
        let bind_graph = bind_stage.ModuleGraph.init(_.allocator);
        const bind_reached = bind_stage.ReachedModules{
            looked_at: &[],
            with_module_objects: &[],
            naming_ways: &[],
            exposing_global_object: &[],
            found_by_name: &[],
            data_found_by_name: &[],
            left_out_inner_modules: &[],
            readers_of_built_in_modules: &[],
            replaced_loader_hooks: &[],
            deletions_from_module_cache: &[],
            stores_into_module_cache: &[],
            places_that_hand_module_cache_on: &[],
            functions_given_namespaces: null,
            stores_loader_function: false,
            drops_imports_flag: false,
        };
        const bind_left_out = bind_stage.LeftOutCode.init(_.allocator);
        const empty_found_eps: [0]bind_stage.FoundEntryPointInfo = undefined;
        * = bind_build.bind_project(
            .Application,
            &bind_view,
            &bind_graph,
            &bind_reached,
            &bind_left_out,
            empty_found_eps[0..0],
            load_build_opts.can_load_code_at_run_time(),
        ) catch e => {
            let msg = std.array_list.Managed(u8).init(_.allocator);
            msg.appendSlice("bind stage failed: ") catch {};
            msg.appendSlice(@errorName(e)) catch {};
            _.diagnostics.addInternalError(InternalError{
                stage: @intFromEnum(Stage.BindModules),
                message: move msg,
            }) catch {};
            _.clock.stop();
            return FrontEndOutput.init(_.allocator);
        };
        if (bind_build.started_workers.names_plugin) {
            _.started_workers.names_plugin = true;
        }
        if (_.diagnostics.hasErrors()) {
            _.clock.stop();
            return FrontEndOutput.init(_.allocator);
        }

        // Stage 3: Check & Lower
        _.clock.start(.Lower);
        const embeds_fn_src = unsafe { aot_ptr.embeds_function_source };
        const obfuscates = unsafe { aot_ptr.obfuscates };
        const keeps_names = unsafe { aot_ptr.keeps_names };
        const hides_names = obfuscates && !keeps_names;
        const emit_fn_source = embeds_fn_src && !hides_names;
        const lower_opts = lower_stage.BuildOptions{
            runs_tests: runs_tests,
            react_compiler: .Disabled,
            dependency_type_errors: .NotChecked,
            type_errors_warn: false,
            erases_types: true,
            embeds_function_source: embeds_fn_src,
            reads_back_what_it_writes: unsafe { _.options.readsBackWhatItWrites() },
            minifies_identifiers: unsafe { _.options.minifies_identifiers },
            minifies_whitespace: unsafe { _.options.minifies_whitespace },
            hides_names: hides_names,
            obfuscates: obfuscates,
            counts_executions: unsafe { aot_ptr.counts_executions },
            lowers_small_files_in_parts: false,
            explains_causes: explains != 0,
            has_explicit_thread_count: (unsafe { aot_ptr.thread_count } ?? 0) > 0,
            threads: _.threads,
            logs_stages: false,
        };
        let lower_build = lower_stage.BuildStage.init(_.allocator, lower_opts);
        let app_ctx = lower_stage.ProjectContext{
            project: .Application,
            files: if (real_entry_count > 0) lower_metas.items else &[],
            compiled_files: stage_file_ids.items,
            brings_declarations: false,
            left_out_files: &[],
            left_out_functions: &[],
            holds_every_load_by_unknown_name: false,
            trees_freed: false,
            checker_freed: false,
            noted_source_paths: false,
        };
        let rt_ctx = lower_stage.ProjectContext{
            project: .Runtime,
            files: &[],
            compiled_files: &[],
            brings_declarations: false,
            left_out_files: &[],
            left_out_functions: &[],
            holds_every_load_by_unknown_name: false,
            trees_freed: false,
            checker_freed: false,
            noted_source_paths: false,
        };
        const checker = lower_stage.CheckerState{
            ran_out_of_stack: false,
            early_error_files: &[],
            first_early_error_text: null,
            first_early_error_start: 0,
            never_checked_ranges: &[],
        };
        const reached_rt = lower_stage.ReachedRuntimeCode.init(_.allocator);
        let lowered_units = lower_build.check_and_lower(&app_ctx, &rt_ctx, &checker, &checker, &reached_rt) catch e => {
            let msg = std.array_list.Managed(u8).init(_.allocator);
            msg.appendSlice("lower stage failed: ") catch {};
            msg.appendSlice(@errorName(e)) catch {};
            _.diagnostics.addInternalError(InternalError{
                stage: @intFromEnum(Stage.Lower),
                message: move msg,
            }) catch {};
            _.clock.stop();
            return FrontEndOutput.init(_.allocator);
        };
        defer lowered_units.deinit();
        for (urf of lower_build.unreached_runtime_files.items) {
            _.unreached_runtime_files.append(urf) catch {};
        }

        // Stage 4: Link
        _.clock.start(.LinkAndEmit);
        const link_opts = link_stage.LinkBuildOptions{
            explain_mask: explains,
            runs_tests: runs_tests,
            runs_in_place: runs_in_place,
            lists_modules: unsafe { _.options.lists_modules },
            hands_code_over_beside_program: _.hands_code_over_beside_program,
            stays_in_compiled_files: _.stays_in_compiled_files,
        };
        let link_state = link_stage.LinkStageState.init(_.allocator, link_opts);
        let link_program = link_stage.LinkProgramState.init(_.allocator);
        let link_metas = std.array_list.Managed(link_stage.LinkModuleMeta).init(_.allocator);
        defer link_metas.deinit();
        for (unit of lowered_units.items) {
            link_metas.append(link_stage.LinkModuleMeta{
                file: stage_types.ProgramFile{ project: unit.project, file: unit.file },
                is_facade: false,
                shape: .EsModule,
            }) catch {};
            const path_slice: []const u8 = if (usize(unit.file) < all_paths.items.len) all_paths.items[usize(unit.file)] else "";
            if (sid := link_program.intern_string(path_slice) catch null) {
                link_program.modules.append(link_stage.ModuleRecord{
                    path: sid,
                    flags: 0,
                    kind: .EsModule,
                }) catch {};
            }
        }
        link_state.count_module_shapes(link_metas.items);
        const empty_added: [0]link_stage.AddedNameEntry = undefined;
        const empty_used: [0]link_stage.BuiltinId = undefined;
        const empty_fixed: [0]link_stage.BuiltinId = undefined;
        const link_contents = link_stage.LinkLoadedContents{
            replaced_builtins: unsafe { _.options.load.replaced_builtins.items },
            fixed_builtins: empty_fixed[0..0],
            any_file_may_become_main_module: load_host.may_any_file_become_main_flag,
            method_that_hands_out_global_object_may_come_out: false,
            gives_node_module_loader: false,
            names_added_to_builtins: empty_added[0..0],
            base_used_at_start: empty_used[0..0],
        };
        link_state.populate_program_metadata(&link_program, &link_contents) catch e => {
            let msg = std.array_list.Managed(u8).init(_.allocator);
            msg.appendSlice("link populate_program_metadata failed: ") catch {};
            msg.appendSlice(@errorName(e)) catch {};
            _.diagnostics.addInternalError(InternalError{
                stage: @intFromEnum(Stage.LinkAndEmit),
                message: move msg,
            }) catch {};
        };
        link_state.attach_adjacent_wasm(&link_program, link_metas.items) catch e => {
            let msg = std.array_list.Managed(u8).init(_.allocator);
            msg.appendSlice("link attach_adjacent_wasm failed: ") catch {};
            msg.appendSlice(@errorName(e)) catch {};
            _.diagnostics.addInternalError(InternalError{
                stage: @intFromEnum(Stage.LinkAndEmit),
                message: move msg,
            }) catch {};
        };
        link_state.collect_source_stamps(&link_program) catch e => {
            let msg = std.array_list.Managed(u8).init(_.allocator);
            msg.appendSlice("link collect_source_stamps failed: ") catch {};
            msg.appendSlice(@errorName(e)) catch {};
            _.diagnostics.addInternalError(InternalError{
                stage: @intFromEnum(Stage.LinkAndEmit),
                message: move msg,
            }) catch {};
        };

        // Feed linked program metadata into FrontEndOutput
        let output = FrontEndOutput.init(_.allocator);
        output.hides_names = hides_names;
        let mod_i: usize = 0;
        for (mod_rec of link_program.modules.items) {
            let mod_path = std.array_list.Managed(u8).init(_.allocator);
            const path_slice: []const u8 = if (usize(mod_rec.path) < link_program.strings.items.len)
                link_program.strings.items[usize(mod_rec.path)]
            else
                "";
            if (path_slice.len > 0) {
                mod_path.appendSlice(path_slice) catch {};
            }
            const unit_file_idx: usize = if (mod_i < lowered_units.items.len) usize(lowered_units.items[mod_i].file) else mod_i;
            let body_fn_val: u32? = null;
            let lowered_mod: ast_lower.LoweredModule? = null;
            let fn_src_buf = std.array_list.Managed(u8).init(_.allocator);
            if (unit_file_idx < all_sources.items.len && (path_slice.len > 0 || all_sources.items[unit_file_idx].len > 0)) {
                const resolved_path = if (path_slice.len > 0) path_slice else "main.js";
                const raw_src = all_sources.items[unit_file_idx];
                const is_entry_mod = isInEntryPaths(entry_paths.items, resolved_path);
                const is_json_or_db = isJsonOrDbExtension(resolved_path);
                const is_file_asset = !is_json_or_db && isAssetFile(resolved_path, raw_src, is_entry_mod);
                if (!is_file_asset) {
                    let json_wrapped = std.array_list.Managed(u8).init(_.allocator);
                    defer json_wrapped.deinit();
                    let lower_src: []const u8 = raw_src;
                    if (std.mem.endsWith(u8, resolved_path, ".json")) {
                        json_wrapped.appendSlice("export default (") catch {};
                        json_wrapped.appendSlice(raw_src) catch {};
                        json_wrapped.appendSlice(");") catch {};
                        lower_src = json_wrapped.items;
                    } else if (std.mem.endsWith(u8, resolved_path, ".sqlite") || std.mem.endsWith(u8, resolved_path, ".db")) {
                        let merged = database_log.readDatabaseWithLog(resolved_path, raw_src);
                        defer if (*m := merged) m.~init();
                        const db_bytes: []const u8 = if (m := merged) m.slice() else raw_src;
                        const b64_len = std.base64.standard.Encoder.calcSize(db_bytes.len);
                        let empty_b64: [0]u8 = undefined;
                        const b64_buf = _.allocator.alloc(u8, b64_len) catch empty_b64[0..0];
                        defer if (b64_buf.len > 0) _.allocator.free(b64_buf);
                        if (b64_buf.len == b64_len) {
                            const b64 = std.base64.standard.Encoder.encode(b64_buf, db_bytes);
                            json_wrapped.appendSlice("import { Database } from \"bun:sqlite\"; export default Database.deserialize(Buffer.from(\"") catch {};
                            json_wrapped.appendSlice(b64) catch {};
                            json_wrapped.appendSlice("\", \"base64\"));") catch {};
                            lower_src = json_wrapped.items;
                        }
                    }
                    const rd_ptr: (*const ast_lower.ResolvedDeps)? = if (dynamic_test_loads) null else &resolved_deps;
                    let lm = ast_lower.lowerSourceWithOptions(_.allocator, resolved_path, lower_src, dynamic_test_loads, rd_ptr) catch e => {
                        let msg = std.array_list.Managed(u8).init(_.allocator);
                        msg.appendSlice("ast_lower failed for ") catch {};
                        msg.appendSlice(resolved_path) catch {};
                        msg.appendSlice(": ") catch {};
                        msg.appendSlice(@errorName(e)) catch {};
                        _.diagnostics.addInternalError(InternalError{
                            stage: @intFromEnum(Stage.Lower),
                            message: move msg,
                        }) catch {};
                        fn_src_buf.deinit();
                        mod_path.deinit();
                        mod_i += 1;
                        continue;
                    };
                    if (emit_fn_source) {
                        fn_src_buf.appendSlice(lower_src) catch {};
                    }
                    const extra_fns = lm.functions.items.len;
                    const fn_base = @as(u32, @intCast(output.program.function_count));
                    output.program.function_count += 1 + extra_fns;
                    body_fn_val = fn_base;
                    lowered_mod = move lm;
                }
            }
            output.program.modules.ensureUnusedCapacity(1) catch {
                if (*lm := lowered_mod) lm.~init();
                fn_src_buf.deinit();
                mod_path.deinit();
                mod_i += 1;
                continue;
            };
            output.program.modules.appendAssumeCapacity(ProgramModule{
                path: move mod_path,
                body_fn: body_fn_val,
                function_source: move fn_src_buf,
                lowered: move lowered_mod,
            });
            const is_runtime_mod = if (mod_i < lowered_units.items.len) lowered_units.items[mod_i].project == .Runtime else false;
            let texts_ok = true;
            output.texts.modules.ensureUnusedCapacity(1) catch {
                texts_ok = false;
            };
            if (texts_ok) {
                let txt_path = std.array_list.Managed(u8).init(_.allocator);
                if (path_slice.len > 0) {
                    txt_path.appendSlice(path_slice) catch {};
                }
                let txt_src = std.array_list.Managed(u8).init(_.allocator);
                if (unit_file_idx < all_sources.items.len) {
                    txt_src.appendSlice(all_sources.items[unit_file_idx]) catch {};
                }
                output.texts.modules.appendAssumeCapacity(SourceTextEntry{
                    path: move txt_path,
                    function_source: move txt_src,
                    is_runtime: is_runtime_mod,
                });
            }
            mod_i += 1;
        }
        for (on of link_program.opened_names.items) {
            let on_name = std.array_list.Managed(u8).init(_.allocator);
            if (usize(on.name) < link_program.strings.items.len) {
                on_name.appendSlice(link_program.strings.items[usize(on.name)]) catch {};
            }
            output.program.opened_names.append(OpenedNameEntry{
                holder_wire: on.holder.to_wire(),
                name: move on_name,
            }) catch {};
        }
        const ep_names = unsafe { _.options.paths.entry_point_names.items };
        let idx: usize = 0;
        while (idx < entry_paths.items.len) : (idx += 1) {
            let pub_p = std.array_list.Managed(u8).init(_.allocator);
            let src_p = std.array_list.Managed(u8).init(_.allocator);
            if (idx < ep_names.len) pub_p.appendSlice(ep_names[idx].items) catch {};
            src_p.appendSlice(entry_paths.items[idx]) catch {};
            output.entry_points.append(EntryPointPaths{
                public_path: move pub_p,
                source_path: move src_p,
            }) catch {};
        }
        output.holds_source_paths = app_ctx.noted_source_paths;
        _.clock.stop();
        return move output;
    }
}

pub fn emitWireProgram(allocator: std.mem.Allocator, output: *const FrontEndOutput): ProgramBytes! {
    const mod_count = output.program.modules.items.len;
    if (mod_count == 1) {
        const m0 = &output.program.modules.items[0];
        if (m0.lowered != null) {
            const mod_src: []const u8 = if (output.texts.modules.items.len > 0 && output.texts.modules.items[0].function_source.items.len > 0)
                output.texts.modules.items[0].function_source.items
            else
                m0.function_source.items;
            return encodeLoweredModuleWithSource(allocator, &m0.lowered.?, mod_src, output.hides_names);
        }
    }
    if (mod_count == 0) {
        const empty_totals: emit_layout.ListCounts = @splat(@as(u64, 0));
        const plan = emit_layout.planSections(empty_totals)?;
        let header_words = std.array_list.Managed(u32).init(allocator);
        defer header_words.deinit();
        header_words.ensureTotalCapacity(emit_layout.HEADER_WORDS)?;
        const hdr = emit_layout.Header.init(plan);
        hdr.appendTo(*header_words)?;
        let out = ProgramBytes.init(allocator);
        out.bytes.appendSlice(std.mem.sliceAsBytes(header_words.items))?;
        return move out;
    }
    if (mod_count >= 2) {
        let all_lowered = true;
        for (m of output.program.modules.items) {
            if (m.lowered == null) {
                all_lowered = false;
                break;
            }
        }
        if (all_lowered) {
            return encodeLoweredModules(allocator, output);
        }
    }

    let path_bytes_total: u64 = 0;
    for (m of output.program.modules.items) {
        path_bytes_total += @as(u64, @intCast(m.path.items.len));
    }
    const entry_count: u64 = @as(u64, @intCast(if (output.entry_points.items.len > 0) @min(output.entry_points.items.len, mod_count) else 1));
    const body_code_words = @as(u64, @intCast(wire_records.MINIMAL_BODY_CODE_WORDS));

    let totals: emit_layout.ListCounts = @splat(@as(u64, 0));
    totals[@intFromEnum(emit_layout.ProgramList.Bytes)] = path_bytes_total;
    totals[@intFromEnum(emit_layout.ProgramList.Words)] = 2;
    totals[@intFromEnum(emit_layout.ProgramList.Strings)] = @as(u64, @intCast(mod_count));
    totals[@intFromEnum(emit_layout.ProgramList.Types)] = @as(u64, @intCast(wire_records.WELL_KNOWN_TYPE_COUNT));
    totals[@intFromEnum(emit_layout.ProgramList.ClassParts)] = 1;
    totals[@intFromEnum(emit_layout.ProgramList.DeclaredTypes)] = 1;
    totals[@intFromEnum(emit_layout.ProgramList.Modules)] = @as(u64, @intCast(mod_count));
    totals[@intFromEnum(emit_layout.ProgramList.Functions)] = @as(u64, @intCast(mod_count));
    totals[@intFromEnum(emit_layout.ProgramList.Code)] = @as(u64, @intCast(mod_count)) * body_code_words;
    totals[@intFromEnum(emit_layout.ProgramList.Entries)] = entry_count;

    const plan = emit_layout.planSections(totals)?;
    const first_indices: emit_layout.ListCounts = @splat(@as(u64, 0));
    let sections = emit_tables.SectionWriter.init(allocator, first_indices);
    defer sections.~init();

    // Populate Words[0..2]: line_starts[0] = 0, ClassParts[0].contents[0] = TYPE_ANYTHING
    const base_words: [2]u32 = [ 0, wire_records.TYPE_ANYTHING ];
    sections.pushRecords(.Words, base_words[0..2], 2)?;

    // Populate Types[0..17] (72B each) and ClassParts[0] (12B, Array=8)
    wire_records.writeWellKnownTypes(*sections)?;

    // Populate DeclaredTypes[0] (12B, Anything / untyped)
    const untyped_dt = wire_records.DeclaredTypeRecord.untyped();
    sections.pushRecords(.DeclaredTypes, untyped_dt.words[0..wire_records.DECLARED_TYPE_WORDS], 1)?;

    // Populate Modules (148B), Functions (120B), Code (12w each), Strings (16B), Bytes
    let byte_off: u32 = 0;
    let mi: usize = 0;
    while (mi < mod_count) : (mi += 1) {
        const m_path = output.program.modules.items[mi].path.items;
        const path_len = @as(u32, @intCast(m_path.len));
        const str_words: [4]u32 = [ byte_off, path_len, 0, ast_lower.lookupBuiltinName(m_path) ];
        sections.pushRecords(.Strings, str_words[0..4], 1)?;
        byte_off += path_len;

        const mod_idx = @as(u32, @intCast(mi));
        const mod_rec = wire_records.ModuleRecord.sourceText(mod_idx, mod_idx, mod_idx, 0, 1, false);
        sections.pushRecords(.Modules, mod_rec.words[0..wire_records.MODULE_WORDS], 1)?;

        const code_start = mod_idx * @as(u32, @intCast(wire_records.MINIMAL_BODY_CODE_WORDS));
        const fn_rec = wire_records.FunctionWireRecord.moduleBody(
            mod_idx,
            0,
            1,
            code_start,
            @as(u32, @intCast(wire_records.MINIMAL_BODY_CODE_WORDS)),
            1,
            1,
            false,
        );
        sections.pushRecords(.Functions, fn_rec.words[0..wire_records.FUNCTION_WORDS], 1)?;
        wire_records.writeMinimalUndefinedBody(*sections)?;
    }

    // Populate Entries (12B each)
    let ei: usize = 0;
    const entry_count_usize = @as(usize, @intCast(entry_count));
    while (ei < entry_count_usize) : (ei += 1) {
        const entry_rec = wire_records.EntryRecord.init(@as(u32, @intCast(ei)), 0, 0);
        sections.pushRecords(.Entries, entry_rec.words[0..wire_records.ENTRY_WORDS], 1)?;
    }

    let out = ProgramBytes.init(allocator);
    out.bytes.resize(@as(usize, plan.size_in_bytes))?;
    @memset(out.bytes.items, 0);

    // Header (344 bytes)
    let header_words = std.array_list.Managed(u32).init(allocator);
    defer header_words.deinit();
    header_words.ensureTotalCapacity(emit_layout.HEADER_WORDS)?;
    const hdr = emit_layout.Header.init(plan);
    hdr.appendTo(*header_words)?;
    wire_records.writeWordsLE(out.bytes.items, 0, header_words.items);

    // Bytes section
    let write_byte_off = @as(usize, plan.sections[@intFromEnum(emit_layout.ProgramList.Bytes)].offset_in_bytes);
    for (m of output.program.modules.items) {
        const mp = m.path.items;
        if (mp.len > 0) {
            @memcpy(out.bytes.items[write_byte_off .. write_byte_off + mp.len], mp);
            write_byte_off += mp.len;
        }
    }

    // Structured word sections
    for (list of emit_layout.ALL_PROGRAM_LISTS) {
        if (list == .Bytes) continue;
        const w = sections.wordsOf(list);
        if (w.len > 0) {
            const sec_off = @as(usize, plan.sections[@intFromEnum(list)].offset_in_bytes);
            wire_records.writeWordsLE(out.bytes.items, sec_off, w);
        }
    }
    return move out;
}

fn relocateModuleCode(code: []u32, str_remap: []const u32, pk_remap: []const u32, fn_base: u32, mod_id: u32, dep_fn_remap: []const u32, dep_mod_remap: []const u32, var_base: u32) {
    const none = wire_records.NONE;
    let pos: usize = 0;
    while (pos < code.len) {
        // BlockHead (6w): param_count, inst_count, role, subject, has_handler, frequency
        if (pos + 6 > code.len) return;
        const param_count = @as(usize, code[pos]);
        const inst_count = code[pos + 1];
        const has_handler = code[pos + 4];
        pos += 6;
        if (pos + param_count > code.len) return;
        pos += param_count;
        if (has_handler != 0) {
            if (pos + 3 > code.len) return;
            const h_argc = @as(usize, code[pos + 1]);
            if (pos + 3 + h_argc > code.len) return;
            pos += 3 + h_argc;
        }
        let ii: u32 = 0;
        while (ii < inst_count) : (ii += 1) {
            if (pos + 2 > code.len) return;
            const op = code[pos];
            switch (op) {
                wire_records.OPCODE_UNDEFINED,
                wire_records.OPCODE_NULL,
                wire_records.OPCODE_ABSENT,
                wire_records.OPCODE_NEW_DICTIONARY,
                wire_records.OPCODE_CATCH_VALUE,
                wire_records.OPCODE_LOOP_HINT,
                => {
                    pos += 2;
                },
                wire_records.OPCODE_BOOLEAN,
                wire_records.OPCODE_FINISH_OBJECT,
                wire_records.OPCODE_APPEND_HOLE,
                wire_records.OPCODE_NEGATE,
                wire_records.OPCODE_BIT_NOT,
                wire_records.OPCODE_LOGICAL_NOT,
                wire_records.OPCODE_TYPE_OF,
                wire_records.OPCODE_TO_STRING,
                wire_records.OPCODE_TO_THIS,
                wire_records.OPCODE_CATCH_EXCEPTION,
                => {
                    pos += 3;
                },
                wire_records.OPCODE_GET_MODULE_VARIABLE => {
                    if (pos + 3 > code.len) return;
                    if (code[pos + 2] != none) code[pos + 2] += var_base;
                    pos += 3;
                },
                wire_records.OPCODE_PUT_MODULE_VARIABLE => {
                    if (pos + 4 > code.len) return;
                    if (code[pos + 2] != none) code[pos + 2] += var_base;
                    pos += 4;
                },
                wire_records.OPCODE_STRING => {
                    if (pos + 3 > code.len) return;
                    const sid = code[pos + 2];
                    if (sid != none && @as(usize, sid) < str_remap.len) code[pos + 2] = str_remap[@as(usize, sid)];
                    pos += 3;
                },
                wire_records.OPCODE_MODULE_BUILTIN => {
                    if (pos + 4 > code.len) return;
                    code[pos + 3] = mod_id;
                    pos += 4;
                },
                wire_records.OPCODE_INTEGER,
                wire_records.OPCODE_DOUBLE,
                wire_records.OPCODE_BUILTIN,
                wire_records.OPCODE_APPEND_ELEMENT,
                wire_records.OPCODE_APPEND_SPREAD,
                wire_records.OPCODE_ELEM_GET,
                wire_records.OPCODE_ELEM_HAS,
                wire_records.OPCODE_ADD,
                wire_records.OPCODE_SUB,
                wire_records.OPCODE_MUL,
                wire_records.OPCODE_DIV,
                wire_records.OPCODE_MOD,
                wire_records.OPCODE_POW,
                wire_records.OPCODE_BIT_AND,
                wire_records.OPCODE_BIT_OR,
                wire_records.OPCODE_BIT_XOR,
                wire_records.OPCODE_L_SHIFT,
                wire_records.OPCODE_R_SHIFT,
                wire_records.OPCODE_UR_SHIFT,
                wire_records.OPCODE_LESS,
                wire_records.OPCODE_LESS_EQ,
                wire_records.OPCODE_GREATER,
                wire_records.OPCODE_GREATER_EQ,
                wire_records.OPCODE_EQ,
                wire_records.OPCODE_STRICT_EQ,
                wire_records.OPCODE_INSTANCE_OF,
                => {
                    pos += 4;
                },
                wire_records.OPCODE_NEW_CLOSURE => {
                    if (pos + 4 > code.len) return;
                    if (code[pos + 2] != none) code[pos + 2] += fn_base;
                    const cap_count = @as(usize, code[pos + 3]);
                    if (pos + 4 + cap_count > code.len) return;
                    pos += 4 + cap_count;
                },
                wire_records.OPCODE_NEW_REG_EXP => {
                    if (pos + 4 > code.len) return;
                    const sid = code[pos + 2];
                    if (sid != none && @as(usize, sid) < str_remap.len) code[pos + 2] = str_remap[@as(usize, sid)];
                    pos += 4;
                },
                wire_records.OPCODE_ELEM_DELETE => {
                    pos += 5;
                },
                wire_records.OPCODE_PROP_HAS => {
                    if (pos + 5 > code.len) return;
                    const pk = code[pos + 4];
                    if (pk != none && @as(usize, pk) < pk_remap.len) code[pos + 4] = pk_remap[@as(usize, pk)];
                    pos += 5;
                },
                wire_records.OPCODE_RESOLVE_DYNAMIC => {
                    if (pos + 5 > code.len) return;
                    code[pos + 4] = mod_id;
                    pos += 5;
                },
                wire_records.OPCODE_REQUIRE_DYNAMIC => {
                    if (pos + 6 > code.len) return;
                    code[pos + 4] = mod_id;
                    pos += 6;
                },
                wire_records.OPCODE_MODULE_NAMESPACE => {
                    if (pos + 5 > code.len) return;
                    const raw_mod = code[pos + 3];
                    if (raw_mod != none && (raw_mod & 0x8000_0000) != 0) {
                        const dep_idx = @as(usize, raw_mod & 0x7fff_ffff);
                        code[pos + 3] = if (dep_idx < dep_mod_remap.len) dep_mod_remap[dep_idx] else none;
                    }
                    pos += 5;
                },
                wire_records.OPCODE_IMPORT_MODULE => {
                    if (pos + 5 > code.len) return;
                    const raw_mod = code[pos + 2];
                    if (raw_mod != none && (raw_mod & 0x8000_0000) != 0) {
                        const dep_idx = @as(usize, raw_mod & 0x7fff_ffff);
                        code[pos + 2] = if (dep_idx < dep_mod_remap.len) dep_mod_remap[dep_idx] else none;
                    }
                    code[pos + 4] = mod_id;
                    pos += 5;
                },
                wire_records.OPCODE_IMPORT_DYNAMIC => {
                    if (pos + 6 > code.len) return;
                    code[pos + 5] = mod_id;
                    pos += 6;
                },
                wire_records.OPCODE_AWAIT => {
                    if (pos + 4 > code.len) return;
                    const hc = @as(usize, code[pos + 3]);
                    if (pos + 4 + hc > code.len) return;
                    pos += 4 + hc;
                },
                wire_records.OPCODE_PROP_GET => {
                    if (pos + 5 > code.len) return;
                    const pk = code[pos + 4];
                    if (pk != none && @as(usize, pk) < pk_remap.len) code[pos + 4] = pk_remap[@as(usize, pk)];
                    pos += 5;
                },
                wire_records.OPCODE_PROP_DEFINE => {
                    if (pos + 5 > code.len) return;
                    const pk = code[pos + 3];
                    if (pk != none && @as(usize, pk) < pk_remap.len) code[pos + 3] = pk_remap[@as(usize, pk)];
                    pos += 5;
                },
                wire_records.OPCODE_ELEM_SET, wire_records.OPCODE_ELEM_DEFINE => {
                    pos += 6;
                },
                wire_records.OPCODE_PROP_DELETE => {
                    if (pos + 6 > code.len) return;
                    const pk = code[pos + 4];
                    if (pk != none && @as(usize, pk) < pk_remap.len) code[pos + 4] = pk_remap[@as(usize, pk)];
                    pos += 6;
                },
                wire_records.OPCODE_PROP_SET => {
                    if (pos + 8 > code.len) return;
                    const pk = code[pos + 4];
                    if (pk != none && @as(usize, pk) < pk_remap.len) code[pos + 4] = pk_remap[@as(usize, pk)];
                    pos += 8;
                },
                wire_records.OPCODE_NEW_ARRAY => {
                    if (pos + 5 > code.len) return;
                    const elem_count = @as(usize, code[pos + 4]);
                    if (pos + 5 + elem_count > code.len) return;
                    pos += 5 + elem_count;
                },
                wire_records.OPCODE_COPY_DATA_PROPERTIES, wire_records.OPCODE_COPY_OBJECT => {
                    if (pos + 5 > code.len) return;
                    const ex_key_count = @as(usize, code[pos + 4]);
                    const ex_val_pos = pos + 5 + ex_key_count;
                    if (ex_val_pos + 1 > code.len) return;
                    let ki: usize = 0;
                    while (ki < ex_key_count) : (ki += 1) {
                        const pk = code[pos + 5 + ki];
                        if (pk != none && @as(usize, pk) < pk_remap.len) code[pos + 5 + ki] = pk_remap[@as(usize, pk)];
                    }
                    const ex_val_count = @as(usize, code[ex_val_pos]);
                    if (ex_val_pos + 1 + ex_val_count > code.len) return;
                    pos = ex_val_pos + 1 + ex_val_count;
                },
                wire_records.OPCODE_CALL => {
                    if (pos + 6 > code.len) return;
                    const argc = @as(usize, code[pos + 5]);
                    const callee_key_pos = pos + 6 + argc;
                    if (callee_key_pos + 5 > code.len) return;
                    const pk = code[callee_key_pos];
                    if (pk != none && @as(usize, pk) < pk_remap.len) code[callee_key_pos] = pk_remap[@as(usize, pk)];
                    pos = callee_key_pos + 5;
                },
                wire_records.OPCODE_CONSTRUCT => {
                    if (pos + 5 > code.len) return;
                    const argc = @as(usize, code[pos + 4]);
                    if (pos + 6 + argc > code.len) return;
                    pos += 6 + argc;
                },
                wire_records.OPCODE_CALL_DIRECT => {
                    if (pos + 4 > code.len) return;
                    const raw_fn = code[pos + 2];
                    if (raw_fn != none) {
                        if ((raw_fn & 0x8000_0000) != 0) {
                            const dep_idx = @as(usize, raw_fn & 0x7fff_ffff);
                            code[pos + 2] = if (dep_idx < dep_fn_remap.len) dep_fn_remap[dep_idx] else none;
                        } else {
                            code[pos + 2] = raw_fn + fn_base;
                        }
                    }
                    const argc = @as(usize, code[pos + 3]);
                    if (pos + 4 + argc > code.len) return;
                    pos += 4 + argc;
                },
                else => {
                    return;
                },
            }
        }
        // Terminator
        if (pos + 4 > code.len) return;
        const term_kind = code[pos];
        if (term_kind == wire_records.TERMINATOR_JUMP) {
            if (pos + 6 > code.len) return;
            const argc = @as(usize, code[pos + 4]);
            if (pos + 6 + argc > code.len) return;
            pos += 6 + argc;
        } else if (term_kind == wire_records.TERMINATOR_BRANCH) {
            pos += 4;
            if (pos + 3 > code.len) return;
            const a0 = @as(usize, code[pos + 1]);
            if (pos + 3 + a0 > code.len) return;
            pos += 3 + a0;
            if (pos + 3 > code.len) return;
            const a1 = @as(usize, code[pos + 1]);
            if (pos + 3 + a1 > code.len) return;
            pos += 3 + a1;
        } else if (term_kind == wire_records.TERMINATOR_THROW || term_kind == wire_records.TERMINATOR_RETURN) {
            pos += 4;
        } else {
            return;
        }
    }
}

fn isIdentChar(ch: u8): bool {
    return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '_' || ch == '$';
}

fn isWs(ch: u8): bool {
    return ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n';
}

fn isRelativeSpec(spec: []const u8): bool {
    return std.mem.startsWith(u8, spec, "./") || std.mem.startsWith(u8, spec, "../");
}

fn skipWsAndComments(source: []const u8, start: usize): usize {
    let i = start;
    while (i < source.len) {
        const ch = source[i];
        if (isWs(ch)) {
            i += 1;
            continue;
        }
        if (ch == '/' && i + 1 < source.len) {
            if (source[i + 1] == '/') {
                i += 2;
                while (i < source.len && source[i] != '\n') : (i += 1) {}
                continue;
            }
            if (source[i + 1] == '*') {
                i += 2;
                while (i + 1 < source.len && !(source[i] == '*' && source[i + 1] == '/')) : (i += 1) {}
                if (i + 1 < source.len) {
                    i += 2;
                } else {
                    i = source.len;
                }
                continue;
            }
        }
        break;
    }
    return i;
}

fn scanQuotedString(source: []const u8, quote_pos: usize): usize? {
    if (quote_pos >= source.len) return null;
    const q = source[quote_pos];
    if (q != '"' && q != '\'') return null;
    let i = quote_pos + 1;
    while (i < source.len) : (i += 1) {
        const ch = source[i];
        if (ch == '\\' && i + 1 < source.len) {
            i += 1;
            continue;
        }
        if (ch == q) return i;
        if (ch == '\n' || ch == '\r') return null;
    }
    return null;
}

fn scanModuleImports(allocator: std.mem.Allocator, source: []const u8): std.array_list.Managed([]const u8)! {
    let specs = std.array_list.Managed([]const u8).init(allocator);
    errdefer specs.deinit();

    let i: usize = 0;
    let prev_was_dot = false;
    let prev_word: []const u8 = "";
    while (i < source.len) {
        const ch = source[i];
        if (isWs(ch)) {
            i += 1;
            continue;
        }
        if (ch == '/' && i + 1 < source.len) {
            if (source[i + 1] == '/') {
                i += 2;
                while (i < source.len && source[i] != '\n') : (i += 1) {}
                continue;
            }
            if (source[i + 1] == '*') {
                i += 2;
                while (i + 1 < source.len && !(source[i] == '*' && source[i + 1] == '/')) : (i += 1) {}
                i = if (i + 1 < source.len) i + 2 else source.len;
                continue;
            }
        }
        if (ch == '"' || ch == '\'') {
            prev_was_dot = false;
            prev_word = "";
            if (end_q := scanQuotedString(source, i)) {
                i = end_q + 1;
            } else {
                i += 1;
            }
            continue;
        }
        if (ch == '`') {
            prev_was_dot = false;
            prev_word = "";
            i += 1;
            while (i < source.len) : (i += 1) {
                if (source[i] == '\\' && i + 1 < source.len) {
                    i += 1;
                    continue;
                }
                if (source[i] == '`') {
                    i += 1;
                    break;
                }
            }
            continue;
        }
        if (ch == '.') {
            if (i + 2 < source.len && source[i + 1] == '.' && source[i + 2] == '.') {
                prev_was_dot = false;
                prev_word = "";
                i += 3;
            } else {
                prev_was_dot = true;
                i += 1;
            }
            continue;
        }
        if (isIdentChar(ch)) {
            const word_start = i;
            const prev_is_dot = prev_was_dot;
            const last_word = prev_word;
            prev_was_dot = false;
            while (i < source.len && isIdentChar(source[i])) : (i += 1) {}
            const word = source[word_start..i];
            prev_word = word;
            if ((!prev_is_dot || std.mem.eql(u8, last_word, "meta")) && std.mem.eql(u8, word, "require")) {
                const j = skipWsAndComments(source, i);
                if (j < source.len && source[j] == '(') {
                    const q_pos = skipWsAndComments(source, j + 1);
                    if (end_q := scanQuotedString(source, q_pos)) {
                        const spec = source[q_pos + 1 .. end_q];
                        if (spec.len > 0) specs.append(spec)?;
                        i = end_q + 1;
                        prev_word = "";
                        continue;
                    }
                }
            }
            if (!prev_is_dot && std.mem.eql(u8, word, "Worker")) {
                const j = skipWsAndComments(source, i);
                if (j < source.len && source[j] == '(') {
                    const arg_pos = skipWsAndComments(source, j + 1);
                    if (end_q := scanQuotedString(source, arg_pos)) {
                        const spec = source[arg_pos + 1 .. end_q];
                        if (spec.len > 0) specs.append(spec)?;
                        i = end_q + 1;
                        prev_word = "";
                        continue;
                    }
                    if (arg_pos < source.len && isIdentChar(source[arg_pos])) {
                        let k = arg_pos;
                        while (k < source.len && isIdentChar(source[k])) : (k += 1) {}
                        if (std.mem.eql(u8, source[arg_pos..k], "new")) {
                            const url_start = skipWsAndComments(source, k);
                            let k2 = url_start;
                            while (k2 < source.len && isIdentChar(source[k2])) : (k2 += 1) {}
                            if (std.mem.eql(u8, source[url_start..k2], "URL")) {
                                const lp = skipWsAndComments(source, k2);
                                if (lp < source.len && source[lp] == '(') {
                                    const q_pos = skipWsAndComments(source, lp + 1);
                                    if (end_q := scanQuotedString(source, q_pos)) {
                                        const spec = source[q_pos + 1 .. end_q];
                                        if (spec.len > 0) specs.append(spec)?;
                                        i = end_q + 1;
                                        prev_word = "";
                                        continue;
                                    }
                                }
                            }
                        }
                    }
                }
            }
            if (!prev_is_dot && (std.mem.eql(u8, word, "import") || std.mem.eql(u8, word, "export"))) {
                let j = skipWsAndComments(source, i);
                if (std.mem.eql(u8, word, "import") && j < source.len && source[j] == '.') {
                    continue;
                }
                if (std.mem.eql(u8, word, "import") && j < source.len && source[j] == '(') {
                    const q_pos = skipWsAndComments(source, j + 1);
                    if (end_q := scanQuotedString(source, q_pos)) {
                        const spec = source[q_pos + 1 .. end_q];
                        if (spec.len > 0) specs.append(spec)?;
                        i = end_q + 1;
                        prev_word = "";
                        continue;
                    }
                }
                if (std.mem.eql(u8, word, "import") && j < source.len && (source[j] == '"' || source[j] == '\'')) {
                    if (end_q := scanQuotedString(source, j)) {
                        const spec = source[j + 1 .. end_q];
                        if (spec.len > 0) specs.append(spec)?;
                        i = end_q + 1;
                        prev_word = "";
                        continue;
                    }
                }
                let brace_depth: usize = 0;
                while (j < source.len) {
                    const cj = source[j];
                    if (isWs(cj) || cj == '/') {
                        const next_j = skipWsAndComments(source, j);
                        if (next_j > j) {
                            j = next_j;
                            continue;
                        }
                    }
                    if (cj == '{') {
                        brace_depth += 1;
                        j += 1;
                        continue;
                    }
                    if (cj == '}') {
                        if (brace_depth > 0) brace_depth -= 1;
                        j += 1;
                        continue;
                    }
                    if (cj == '"' || cj == '\'') {
                        if (end_q := scanQuotedString(source, j)) {
                            j = end_q + 1;
                        } else {
                            j += 1;
                        }
                        continue;
                    }
                    if (brace_depth == 0 && (cj == ';' || cj == '(' || cj == '=')) {
                        i = j + 1;
                        break;
                    }
                    if (isIdentChar(cj)) {
                        const kw_start = j;
                        while (j < source.len && isIdentChar(source[j])) : (j += 1) {}
                        const kw = source[kw_start..j];
                        if (brace_depth == 0 && std.mem.eql(u8, kw, "from")) {
                            const q_pos = skipWsAndComments(source, j);
                            if (end_q := scanQuotedString(source, q_pos)) {
                                const spec = source[q_pos + 1 .. end_q];
                                if (spec.len > 0) specs.append(spec)?;
                                i = end_q + 1;
                                break;
                            }
                            i = q_pos;
                            break;
                        }
                        if (brace_depth == 0 && (std.mem.eql(u8, kw, "const") || std.mem.eql(u8, kw, "let") || std.mem.eql(u8, kw, "function") || std.mem.eql(u8, kw, "class") || std.mem.eql(u8, kw, "default") || std.mem.eql(u8, kw, "async"))) {
                            i = j;
                            break;
                        }
                        continue;
                    }
                    j += 1;
                }
                if (j >= source.len) i = j;
                prev_word = "";
            }
            continue;
        }
        prev_was_dot = false;
        prev_word = "";
        i += 1;
    }

    return move specs;
}

fn resolveRelativePath(allocator: std.mem.Allocator, base_file: []const u8, spec: []const u8): ([]u8)? {
    return ast_lower.resolveRelativePath(allocator, base_file, spec);
}

fn resolveModulePath(
    allocator: std.mem.Allocator,
    base_file: []const u8,
    spec: []const u8,
    module_resolver: ModuleResolver?,
): ([]u8)? {
    if (mr := module_resolver) {
        return mr.resolve_fn(mr.ctx, allocator, base_file, spec);
    }
    if (isRelativeSpec(spec)) {
        return resolveRelativePath(allocator, base_file, spec);
    }
    return null;
}

fn isExternalSpec(externals: *const options_mod.Externals!, spec: []const u8): bool {
    const ext = unsafe { externals };
    if (ext.are_all_packages) {
        if (!isRelativeSpec(spec) && !std.mem.startsWith(u8, spec, "/")) {
            return true;
        }
    }
    for (pkg of ext.packages.items) {
        const p = pkg.items;
        if (std.mem.eql(u8, spec, p)) return true;
        if (spec.len > p.len && std.mem.startsWith(u8, spec, p) && spec[p.len] == '/') return true;
    }
    for (ep of ext.paths.items) {
        if (std.mem.eql(u8, spec, ep.items)) return true;
    }
    for (pat of ext.patterns.items) {
        const pre = pat.first.items;
        const suf = pat.second.items;
        if (spec.len >= pre.len + suf.len && std.mem.startsWith(u8, spec, pre) && std.mem.endsWith(u8, spec, suf)) {
            return true;
        }
    }
    return false;
}

fn isKnownCodeExtension(file_path: []const u8): bool {
    const ext = std.fs.path.extension(file_path);
    return std.mem.eql(u8, ext, ".js")
        || std.mem.eql(u8, ext, ".mjs")
        || std.mem.eql(u8, ext, ".cjs")
        || std.mem.eql(u8, ext, ".jsx")
        || std.mem.eql(u8, ext, ".ts")
        || std.mem.eql(u8, ext, ".mts")
        || std.mem.eql(u8, ext, ".cts")
        || std.mem.eql(u8, ext, ".tsx");
}

fn isJsonOrDbExtension(file_path: []const u8): bool {
    return std.mem.endsWith(u8, file_path, ".json")
        || std.mem.endsWith(u8, file_path, ".sqlite")
        || std.mem.endsWith(u8, file_path, ".db");
}

fn isKnownDataExtension(file_path: []const u8): bool {
    const ext = std.fs.path.extension(file_path);
    return std.mem.eql(u8, ext, ".json")
        || std.mem.eql(u8, ext, ".sqlite")
        || std.mem.eql(u8, ext, ".db")
        || std.mem.eql(u8, ext, ".wasm")
        || std.mem.eql(u8, ext, ".node")
        || std.mem.eql(u8, ext, ".txt")
        || std.mem.eql(u8, ext, ".html")
        || std.mem.eql(u8, ext, ".htm");
}

fn isBinaryNonText(bytes: []const u8): bool {
    if (bytes.len == 0) return false;
    let has_ascii_code = false;
    for (b of bytes) {
        if (b == 0) return true;
        if (b >= 0x20 && b <= 0x7E) {
            has_ascii_code = true;
        }
    }
    return !has_ascii_code;
}

fn isAssetFile(file_path: []const u8, src: []const u8, is_entry_point: bool): bool {
    if (isKnownDataExtension(file_path)) return true;
    if (isKnownCodeExtension(file_path)) return false;
    // Unknown extension (e.g. tool.unknown): runs as TS/JS only as an entry point;
    // when imported/required by another module, treat it as a `file` asset.
    if (!is_entry_point) return true;
    // Entry point with unknown or no extension: carry unparsed as an asset if binary/non-text.
    return isBinaryNonText(src);
}

fn isInEntryPaths(entry_paths: []const []const u8, file_path: []const u8): bool {
    for (ep of entry_paths) {
        if (std.mem.eql(u8, ep, file_path)) return true;
    }
    return false;
}

fn discoverModulesDFS(
    allocator: std.mem.Allocator,
    entry_paths: []const []const u8,
    module_resolver: ModuleResolver?,
    all_paths: *std.array_list.Managed([]const u8),
    all_sources: *std.array_list.Managed([]const u8),
    owned_paths: *std.array_list.Managed([]u8),
    resolved_deps: *ast_lower.ResolvedDeps,
    externals: *const options_mod.Externals!,
    diagnostics: *Diagnostics,
) {
    let visited = std.StringHashMap([]const u8).init(allocator);
    defer visited.deinit();

    let ei: usize = entry_paths.len;
    while (ei > 0) {
        ei -= 1;
        const ep = entry_paths[ei];
        if (ep.len == 0) {
            all_paths.append(ep) catch {};
            all_sources.append("") catch {};
            continue;
        }
        discoverVisitDFS(allocator, ep, true, module_resolver, *visited, all_paths, all_sources, owned_paths, resolved_deps, externals, diagnostics);
    }
}

fn discoverVisitDFS(
    allocator: std.mem.Allocator,
    file_path: []const u8,
    is_entry_point: bool,
    module_resolver: ModuleResolver?,
    visited: *std.StringHashMap([]const u8),
    all_paths: *std.array_list.Managed([]const u8),
    all_sources: *std.array_list.Managed([]const u8),
    owned_paths: *std.array_list.Managed([]u8),
    resolved_deps: *ast_lower.ResolvedDeps,
    externals: *const options_mod.Externals!,
    diagnostics: *Diagnostics,
) {
    if (visited.contains(file_path)) return;
    visited.put(file_path, file_path) catch return;

    const src = ast_lower.readEntrySource(allocator, file_path);
    const is_asset = isAssetFile(file_path, src, is_entry_point);
    if (src.len > 0 && !is_asset) {
        if (specs_res := scanModuleImports(allocator, src) catch null) {
            let specs = move specs_res;
            defer specs.deinit();

            for (spec of specs.items) {
                if (resolved := resolveModulePath(allocator, file_path, spec, module_resolver)) {
                    const dep_is_file_asset = !isJsonOrDbExtension(resolved) && isAssetFile(resolved, "", false);
                    if (existing := visited.get(resolved)) {
                        if (!dep_is_file_asset) {
                            resolved_deps.put(file_path, spec, existing) catch {};
                        }
                        allocator.free(resolved);
                        continue;
                    }
                    owned_paths.append(resolved) catch {
                        allocator.free(resolved);
                        continue;
                    };
                    if (!dep_is_file_asset) {
                        resolved_deps.put(file_path, spec, resolved) catch {};
                    }
                    discoverVisitDFS(allocator, resolved, false, module_resolver, visited, all_paths, all_sources, owned_paths, resolved_deps, externals, diagnostics);
                } else if ((isRelativeSpec(spec) || std.mem.startsWith(u8, spec, "/")) && !isExternalSpec(externals, spec)) {
                    let msg_text = std.array_list.Managed(u8).init(allocator);
                    msg_text.appendSlice("Could not resolve: \"") catch {};
                    msg_text.appendSlice(spec) catch {};
                    msg_text.appendSlice("\" (") catch {};
                    msg_text.appendSlice(file_path) catch {};
                    msg_text.appendSlice(":1:1)") catch {};
                    diagnostics.addInternalError(InternalError{ stage: @intFromEnum(Stage.Load), message: move msg_text }) catch {};
                }
            }
        }
    }

    all_paths.append(file_path) catch {};
    all_sources.append(src) catch {
        if (src.len > 0) allocator.free(src);
    };
}

struct StrDedupKey {
    bytes: []const u8,
    name_class: u32,
    builtin_name: u32,
}

struct StrDedupCtx {
    fn hash(_: StrDedupCtx, k: StrDedupKey): u64 {
        let h = std.hash.Wyhash.init(0);
        h.update(k.bytes);
        h.update(std.mem.asBytes(&k.name_class));
        h.update(std.mem.asBytes(&k.builtin_name));
        return h.final();
    }

    fn eql(_: StrDedupCtx, a: StrDedupKey, b: StrDedupKey): bool {
        return a.name_class == b.name_class && a.builtin_name == b.builtin_name && std.mem.eql(u8, a.bytes, b.bytes);
    }
}

fn appendEcmaLineStarts(out: *std.array_list.Managed(u32), source: []const u8)! {
    out.append(0)?;
    let i: usize = 0;
    while (i < source.len) {
        const b = source[i];
        if (b == '\n') {
            out.append(@as(u32, @intCast(i + 1)))?;
            i += 1;
        } else if (b == '\r') {
            if (i + 1 < source.len && source[i + 1] == '\n') {
                out.append(@as(u32, @intCast(i + 2)))?;
                i += 2;
            } else {
                out.append(@as(u32, @intCast(i + 1)))?;
                i += 1;
            }
        } else if (b == 0xE2 && i + 2 < source.len && source[i + 1] == 0x80 && (source[i + 2] == 0xA8 || source[i + 2] == 0xA9)) {
            out.append(@as(u32, @intCast(i + 3)))?;
            i += 3;
        } else {
            i += 1;
        }
    }
}

pub fn encodeLoweredModules(allocator: std.mem.Allocator, output: *const FrontEndOutput): ProgramBytes! {
    const mod_count = output.program.modules.items.len;
    let string_map = std.HashMap(StrDedupKey, u32, StrDedupCtx, std.hash_map.default_max_load_percentage).init(allocator);
    defer string_map.deinit();
    let pk_map = std.AutoHashMap(u64, u32).init(allocator);
    defer pk_map.deinit();

    let dedup_bytes = std.array_list.Managed(u8).init(allocator);
    defer dedup_bytes.deinit();
    let dedup_strings = std.array_list.Managed([4]u32).init(allocator);
    defer dedup_strings.deinit();
    let dedup_pks = std.array_list.Managed(u32).init(allocator);
    defer dedup_pks.deinit();

    let str_remaps = allocator.alloc([]u32, mod_count)?;
    let pk_remaps = allocator.alloc([]u32, mod_count)?;
    let remaps_inited: usize = 0;
    defer {
        let ri: usize = 0;
        while (ri < remaps_inited) : (ri += 1) {
            allocator.free(str_remaps[ri]);
            allocator.free(pk_remaps[ri]);
        }
        allocator.free(str_remaps);
        allocator.free(pk_remaps);
    }

    let dt_count: usize = 0;
    let dc_count: usize = 0;
    let fn_count: usize = 0;
    let code_count: usize = 0;

    let mi_dedup: usize = 0;
    while (mi_dedup < mod_count) : (mi_dedup += 1) {
        const lowered = &output.program.modules.items[mi_dedup].lowered.?;
        const s_len = lowered.strings.items.len;
        const p_len = lowered.prop_keys.items.len;
        let s_remap = allocator.alloc(u32, s_len)?;
        errdefer allocator.free(s_remap);
        let p_remap = allocator.alloc(u32, p_len)?;
        errdefer allocator.free(p_remap);

        let si: usize = 0;
        while (si < s_len) : (si += 1) {
            const se = lowered.strings.items[si];
            const s_off = @as(usize, se.offset);
            const s_bytes_len = @as(usize, se.len);
            const s_slice = lowered.bytes.items[s_off .. s_off + s_bytes_len];
            const sk = StrDedupKey{ bytes: s_slice, name_class: se.name_class, builtin_name: se.builtin_name };
            if (existing := string_map.get(sk)) {
                s_remap[si] = existing;
            } else {
                const new_sid = @as(u32, @intCast(dedup_strings.items.len));
                const new_off = @as(u32, @intCast(dedup_bytes.items.len));
                dedup_bytes.appendSlice(s_slice)?;
                const srec: [4]u32 = [ new_off, se.len, se.name_class, se.builtin_name ];
                dedup_strings.append(srec)?;
                string_map.put(sk, new_sid)?;
                s_remap[si] = new_sid;
            }
        }

        let pi: usize = 0;
        while (pi < p_len) : (pi += 1) {
            const local_sid = lowered.prop_keys.items[pi];
            const g_sid = if (@as(usize, local_sid) < s_remap.len) s_remap[@as(usize, local_sid)] else local_sid;
            const name_class: u32 = if (@as(usize, local_sid) < s_len) lowered.strings.items[@as(usize, local_sid)].name_class else 0;
            const pk_key: u64 = (@as(u64, g_sid) << 32) | @as(u64, name_class);
            if (existing_pk := pk_map.get(pk_key)) {
                p_remap[pi] = existing_pk;
            } else {
                const new_pk = @as(u32, @intCast(dedup_pks.items.len));
                dedup_pks.append(g_sid)?;
                pk_map.put(pk_key, new_pk)?;
                p_remap[pi] = new_pk;
            }
        }

        str_remaps[mi_dedup] = s_remap;
        pk_remaps[mi_dedup] = p_remap;
        remaps_inited = mi_dedup + 1;

        dt_count += @as(usize, lowered.declared_type_count);
        dc_count += lowered.capture_names.items.len;
        fn_count += 1 + lowered.functions.items.len;
        code_count += lowered.code.items.len;
    }

    // Compute cwd-relative display paths for each module (for stack traces & symbols).
    let cwd_buf: [4096]u8 = undefined;
    const cwd_slice: []const u8 = std.process.getCwd(&cwd_buf) catch "";
    let disp_str_ids = allocator.alloc(u32, mod_count)?;
    defer allocator.free(disp_str_ids);
    {
        let di: usize = 0;
        while (di < mod_count) : (di += 1) {
            const mod_item = &output.program.modules.items[di];
            const lowered = &mod_item.lowered.?;
            const full_path = mod_item.path.items;
            let disp_path = full_path;
            if (cwd_slice.len > 0 && full_path.len > cwd_slice.len + 1 && std.mem.startsWith(u8, full_path, cwd_slice) && (full_path[cwd_slice.len] == '/' || full_path[cwd_slice.len] == '\\')) {
                disp_path = full_path[cwd_slice.len + 1 ..];
            }
            const path_nc: u32 = if (lowered.strings.items.len > 0) lowered.strings.items[0].name_class else 0;
            const path_bn: u32 = ast_lower.lookupBuiltinName(disp_path);
            const dsk = StrDedupKey{ bytes: disp_path, name_class: path_nc, builtin_name: path_bn };
            if (existing_d := string_map.get(dsk)) {
                disp_str_ids[di] = existing_d;
            } else {
                const new_sid = @as(u32, @intCast(dedup_strings.items.len));
                const new_off = @as(u32, @intCast(dedup_bytes.items.len));
                dedup_bytes.appendSlice(disp_path)?;
                const srec: [4]u32 = [ new_off, @as(u32, @intCast(disp_path.len)), path_nc, path_bn ];
                dedup_strings.append(srec)?;
                string_map.put(dsk, new_sid)?;
                disp_str_ids[di] = new_sid;
            }
        }
    }

    // Append per-module function_source bytes into Bytes section when enabled.
    const hides_names = output.hides_names;
    let fn_src_offsets = allocator.alloc(u32, mod_count)?;
    defer allocator.free(fn_src_offsets);
    let fn_src_lens = allocator.alloc(u32, mod_count)?;
    defer allocator.free(fn_src_lens);
    {
        let fsi: usize = 0;
        while (fsi < mod_count) : (fsi += 1) {
            const fsrc = output.program.modules.items[fsi].function_source.items;
            if (!hides_names && fsrc.len > 0) {
                fn_src_offsets[fsi] = @as(u32, @intCast(dedup_bytes.items.len));
                fn_src_lens[fsi] = @as(u32, @intCast(fsrc.len));
                dedup_bytes.appendSlice(fsrc)?;
            } else {
                fn_src_offsets[fsi] = 0;
                fn_src_lens[fsi] = 0;
            }
        }
    }

    const bytes_total = dedup_bytes.items.len;
    const str_count = dedup_strings.items.len;
    const pk_count = dedup_pks.items.len;
    let var_total: u64 = 0;
    let export_total: u64 = 0;
    let request_total: u64 = 0;
    {
        let vm_i: usize = 0;
        while (vm_i < mod_count) : (vm_i += 1) {
            const vl = &output.program.modules.items[vm_i].lowered.?;
            for (exp_ent of vl.exports.items) {
                if (exp_ent.var_id != wire_records.NONE) var_total += 1;
            }
            export_total += @as(u64, @intCast(vl.exports.items.len));
            let dpi_r: usize = 0;
            while (dpi_r < vl.dep_paths.items.len) : (dpi_r += 1) {
                if (dpi_r < vl.dep_is_static.items.len && !vl.dep_is_static.items[dpi_r]) continue;
                const dep_path = vl.dep_paths.items[dpi_r];
                let pmi_r: usize = 0;
                while (pmi_r < mod_count) : (pmi_r += 1) {
                    if (std.mem.eql(u8, output.program.modules.items[pmi_r].path.items, dep_path)) {
                        request_total += 1;
                        break;
                    }
                }
            }
        }
    }
    const entry_count: u64 = @as(u64, @intCast(if (output.entry_points.items.len > 0) output.entry_points.items.len else mod_count));

    // Build per-module line_starts table (appended to Words after base_words[0..2]).
    let all_line_starts = std.array_list.Managed(u32).init(allocator);
    defer all_line_starts.deinit();
    let ls_firsts = allocator.alloc(u32, mod_count)?;
    defer allocator.free(ls_firsts);
    let ls_counts = allocator.alloc(u32, mod_count)?;
    defer allocator.free(ls_counts);
    {
        let lsi: usize = 0;
        while (lsi < mod_count) : (lsi += 1) {
            const mod_src: []const u8 = if (lsi < output.texts.modules.items.len && output.texts.modules.items[lsi].function_source.items.len > 0)
                output.texts.modules.items[lsi].function_source.items
            else
                output.program.modules.items[lsi].function_source.items;
            if (mod_src.len > 0) {
                const start_idx = all_line_starts.items.len;
                ls_firsts[lsi] = @as(u32, @intCast(2 + start_idx));
                appendEcmaLineStarts(*all_line_starts, mod_src)?;
                ls_counts[lsi] = @as(u32, @intCast(all_line_starts.items.len - start_idx));
            } else {
                ls_firsts[lsi] = 0;
                ls_counts[lsi] = 1;
            }
        }
    }

    let totals: emit_layout.ListCounts = @splat(@as(u64, 0));
    totals[@intFromEnum(emit_layout.ProgramList.Bytes)] = @as(u64, @intCast(bytes_total));
    totals[@intFromEnum(emit_layout.ProgramList.Words)] = 2 + @as(u64, @intCast(all_line_starts.items.len));
    totals[@intFromEnum(emit_layout.ProgramList.Strings)] = @as(u64, @intCast(str_count));
    totals[@intFromEnum(emit_layout.ProgramList.PropertyKeys)] = @as(u64, @intCast(pk_count));
    totals[@intFromEnum(emit_layout.ProgramList.Types)] = @as(u64, @intCast(wire_records.WELL_KNOWN_TYPE_COUNT));
    totals[@intFromEnum(emit_layout.ProgramList.ClassParts)] = 1;
    totals[@intFromEnum(emit_layout.ProgramList.DeclaredTypes)] = @as(u64, @intCast(dt_count));
    totals[@intFromEnum(emit_layout.ProgramList.DeclaredCaptures)] = @as(u64, @intCast(dc_count));
    totals[@intFromEnum(emit_layout.ProgramList.Variables)] = var_total;
    totals[@intFromEnum(emit_layout.ProgramList.Modules)] = @as(u64, @intCast(mod_count));
    totals[@intFromEnum(emit_layout.ProgramList.ModuleRequests)] = request_total;
    totals[@intFromEnum(emit_layout.ProgramList.ModuleExports)] = export_total;
    totals[@intFromEnum(emit_layout.ProgramList.Functions)] = @as(u64, @intCast(fn_count));
    totals[@intFromEnum(emit_layout.ProgramList.Code)] = @as(u64, @intCast(code_count));
    totals[@intFromEnum(emit_layout.ProgramList.Entries)] = entry_count;

    const plan = emit_layout.planSections(totals)?;
    const first_indices: emit_layout.ListCounts = @splat(@as(u64, 0));
    let sections = emit_tables.SectionWriter.init(allocator, first_indices);
    defer sections.~init();

    const base_words: [2]u32 = [ 0, wire_records.TYPE_ANYTHING ];
    sections.pushRecords(.Words, base_words[0..2], 2)?;
    if (all_line_starts.items.len > 0) {
        sections.pushRecords(.Words, all_line_starts.items, all_line_starts.items.len)?;
    }
    wire_records.writeWellKnownTypes(*sections)?;

    for (srec of dedup_strings.items) {
        sections.pushRecords(.Strings, srec[0..4], 1)?;
    }

    for (g_sid of dedup_pks.items) {
        const pk = wire_records.PropertyKeyRecord.text(g_sid);
        sections.pushRecords(.PropertyKeys, pk.words[0..wire_records.PROPERTY_KEY_WORDS], 1)?;
    }

    let path_to_init_fn = std.StringHashMap(u32).init(allocator);
    defer path_to_init_fn.deinit();
    let path_to_mod_id = std.StringHashMap(u32).init(allocator);
    defer path_to_mod_id.deinit();
    let mod_var_bases = allocator.alloc(u32, mod_count)?;
    defer allocator.free(mod_var_bases);
    {
        let pre_fn_base: u32 = 0;
        let pre_var_base: u32 = 0;
        let pmi: usize = 0;
        while (pmi < mod_count) : (pmi += 1) {
            const pl = &output.program.modules.items[pmi].lowered.?;
            path_to_init_fn.put(output.program.modules.items[pmi].path.items, pre_fn_base + pl.init_fn_id)?;
            path_to_mod_id.put(output.program.modules.items[pmi].path.items, @as(u32, @intCast(pmi)))?;
            mod_var_bases[pmi] = pre_var_base;
            for (exp_ent of pl.exports.items) {
                if (exp_ent.var_id != wire_records.NONE) pre_var_base += 1;
            }
            pre_fn_base += @as(u32, @intCast(1 + pl.functions.items.len));
        }
    }

    const untyped_dt = wire_records.DeclaredTypeRecord.untyped();
    const untyped_dc = wire_records.DeclaredCaptureRecord.untyped();
    let fn_base: u32 = 0;
    let dc_base: u32 = 0;
    let dt_base: u32 = 0;
    let code_base: u32 = 0;
    let var_base: u32 = 0;
    let request_base: u32 = 0;
    let export_base: u32 = 0;

    let mi: usize = 0;
    while (mi < mod_count) : (mi += 1) {
        const lowered = &output.program.modules.items[mi].lowered.?;
        const mod_idx = @as(u32, @intCast(mi));
        const s_remap = str_remaps[mi];
        const p_remap = pk_remaps[mi];

        let dti: u32 = 0;
        while (dti < lowered.declared_type_count) : (dti += 1) {
            sections.pushRecords(.DeclaredTypes, untyped_dt.words[0..wire_records.DECLARED_TYPE_WORDS], 1)?;
        }
        let dci: usize = 0;
        while (dci < lowered.capture_names.items.len) : (dci += 1) {
            sections.pushRecords(.DeclaredCaptures, untyped_dc.words[0..wire_records.DECLARED_CAPTURE_WORDS], 1)?;
        }

        const mod_str_id: u32 = if (s_remap.len > 0) s_remap[0] else 0;
        const disp_str_id: u32 = disp_str_ids[mi];
        const has_req_cache = lowered.uses_require_cache;
        const per_mod_flags: u32 = (if (lowered.runs_tests) wire_records.MODULE_FLAGS_TEST_RUN else 0) | (if (has_req_cache) wire_records.MODULE_FLAGS_REQUIRE_CACHE else 0);
        let mod_rec = wire_records.ModuleRecord.sourceTextWithFlags(mod_str_id, disp_str_id, fn_base, ls_firsts[mi], ls_counts[mi], lowered.module_is_async, per_mod_flags);
        if (fn_src_lens[mi] > 0) {
            mod_rec.setFunctionSource(fn_src_offsets[mi], fn_src_lens[mi]);
        }
        let mod_req_count: u32 = 0;
        let dpi: usize = 0;
        while (dpi < lowered.dep_paths.items.len) : (dpi += 1) {
            if (dpi < lowered.dep_is_static.items.len && !lowered.dep_is_static.items[dpi]) continue;
            const dep_path = lowered.dep_paths.items[dpi];
            if (target_mod_u32 := path_to_mod_id.get(dep_path)) {
                const rrec = wire_records.ModuleRequestRecord.importEval(target_mod_u32);
                sections.pushRecords(.ModuleRequests, rrec.words[0..wire_records.MODULE_REQUEST_WORDS], 1)?;
                mod_req_count += 1;
            }
        }
        if (mod_req_count > 0) {
            mod_rec.words[15] = request_base;
            mod_rec.words[16] = mod_req_count;
            request_base += mod_req_count;
        }
        const mod_exp_count = @as(u32, @intCast(lowered.exports.items.len));
        let mod_own_var_count: u32 = 0;
        if (mod_exp_count > 0) {
            mod_rec.words[17] = export_base;
            mod_rec.words[18] = mod_exp_count;
            let ei: usize = 0;
            while (ei < lowered.exports.items.len) : (ei += 1) {
                const exp_ent = lowered.exports.items[ei];
                if (exp_ent.var_id == wire_records.NONE) continue;
                mod_own_var_count += 1;
                const exp_sid = if (exp_ent.name_str_id != wire_records.NONE && @as(usize, exp_ent.name_str_id) < s_remap.len)
                    s_remap[@as(usize, exp_ent.name_str_id)]
                else
                    wire_records.NONE;
                const vrec = wire_records.VariableRecord.init(exp_sid, mod_idx, wire_records.VAR_INIT_UNDEFINED);
                sections.pushRecords(.Variables, vrec.words[0..wire_records.VARIABLE_WORDS], 1)?;
            }
            let sorted_exps = allocator.alloc(usize, lowered.exports.items.len)?;
            defer allocator.free(sorted_exps);
            let si_i: usize = 0;
            while (si_i < sorted_exps.len) : (si_i += 1) {
                sorted_exps[si_i] = si_i;
            }
            // Insertion sort strictly by export name bytes (read from owned lowered.bytes to avoid dangling source slice).
            let a_i: usize = 1;
            while (a_i < sorted_exps.len) : (a_i += 1) {
                const key_idx = sorted_exps[a_i];
                const key_sid = lowered.exports.items[key_idx].name_str_id;
                const key_name: []const u8 = if (key_sid != wire_records.NONE && @as(usize, key_sid) < lowered.strings.items.len)
                    lowered.bytes.items[@as(usize, lowered.strings.items[@as(usize, key_sid)].offset) .. @as(usize, lowered.strings.items[@as(usize, key_sid)].offset) + @as(usize, lowered.strings.items[@as(usize, key_sid)].len)]
                else
                    "";
                let j: usize = a_i;
                while (j > 0) : (j -= 1) {
                    const prev_sid = lowered.exports.items[sorted_exps[j - 1]].name_str_id;
                    const prev_name: []const u8 = if (prev_sid != wire_records.NONE && @as(usize, prev_sid) < lowered.strings.items.len)
                        lowered.bytes.items[@as(usize, lowered.strings.items[@as(usize, prev_sid)].offset) .. @as(usize, lowered.strings.items[@as(usize, prev_sid)].offset) + @as(usize, lowered.strings.items[@as(usize, prev_sid)].len)]
                    else
                        "";
                    if (std.mem.order(u8, prev_name, key_name) != .gt) break;
                    sorted_exps[j] = sorted_exps[j - 1];
                }
                sorted_exps[j] = key_idx;
            }
            let se_i: usize = 0;
            while (se_i < sorted_exps.len) : (se_i += 1) {
                const exp_ent = lowered.exports.items[sorted_exps[se_i]];
                const exp_sid = if (exp_ent.name_str_id != wire_records.NONE && @as(usize, exp_ent.name_str_id) < s_remap.len)
                    s_remap[@as(usize, exp_ent.name_str_id)]
                else
                    wire_records.NONE;
                if (exp_ent.var_id != wire_records.NONE) {
                    const erec = wire_records.ModuleExportRecord.variable(exp_sid, var_base + exp_ent.var_id);
                    sections.pushRecords(.ModuleExports, erec.words[0..wire_records.MODULE_EXPORT_WORDS], 1)?;
                } else {
                    let target_mod_id: u32 = wire_records.NONE;
                    const dep_idx_usize = @as(usize, exp_ent.reexport_dep_idx);
                    if (exp_ent.reexport_dep_idx != wire_records.NONE && dep_idx_usize < lowered.dep_paths.items.len) {
                        const dep_path = lowered.dep_paths.items[dep_idx_usize];
                        if (next_mod_u32 := path_to_mod_id.get(dep_path)) {
                            target_mod_id = next_mod_u32;
                        }
                    }
                    const imp_sid = if (exp_ent.reexport_name_str_id != wire_records.NONE && @as(usize, exp_ent.reexport_name_str_id) < s_remap.len)
                        s_remap[@as(usize, exp_ent.reexport_name_str_id)]
                    else
                        exp_sid;
                    // Resolve SourceText re-export chains to the target module's VariableId.
                    // JSC AOT requires SourceText re-exports to reference the target Variable
                    // (ModuleExportKind::Indirect is only valid for non-SourceText targets).
                    let resolved_var_id: u32 = wire_records.NONE;
                    let cur_mod_id: u32 = target_mod_id;
                    let cur_name: []const u8 = if (exp_ent.reexport_name_str_id != wire_records.NONE && @as(usize, exp_ent.reexport_name_str_id) < lowered.strings.items.len)
                        lowered.stringSlice(exp_ent.reexport_name_str_id)
                    else if (exp_ent.name_str_id != wire_records.NONE && @as(usize, exp_ent.name_str_id) < lowered.strings.items.len)
                        lowered.stringSlice(exp_ent.name_str_id)
                    else
                        "";
                    let hop: usize = 0;
                    while (hop < mod_count && cur_mod_id != wire_records.NONE && @as(usize, cur_mod_id) < mod_count) : (hop += 1) {
                        const target_l = &output.program.modules.items[@as(usize, cur_mod_id)].lowered.?;
                        let matched = false;
                        for (t_exp of target_l.exports.items) {
                            const t_name: []const u8 = if (t_exp.name_str_id != wire_records.NONE && @as(usize, t_exp.name_str_id) < target_l.strings.items.len)
                                target_l.stringSlice(t_exp.name_str_id)
                            else
                                "";
                            if (!std.mem.eql(u8, t_name, cur_name)) continue;
                            matched = true;
                            if (t_exp.var_id != wire_records.NONE) {
                                resolved_var_id = mod_var_bases[@as(usize, cur_mod_id)] + t_exp.var_id;
                                cur_mod_id = wire_records.NONE;
                            } else if (t_exp.reexport_dep_idx != wire_records.NONE && @as(usize, t_exp.reexport_dep_idx) < target_l.dep_paths.items.len) {
                                const next_path = target_l.dep_paths.items[@as(usize, t_exp.reexport_dep_idx)];
                                cur_mod_id = path_to_mod_id.get(next_path) ?? wire_records.NONE;
                                cur_name = if (t_exp.reexport_name_str_id != wire_records.NONE && @as(usize, t_exp.reexport_name_str_id) < target_l.strings.items.len)
                                    target_l.stringSlice(t_exp.reexport_name_str_id)
                                else
                                    t_name;
                            } else {
                                cur_mod_id = wire_records.NONE;
                            }
                            break;
                        }
                        if (!matched) break;
                    }
                    const erec = if (resolved_var_id != wire_records.NONE)
                        wire_records.ModuleExportRecord.variable(exp_sid, resolved_var_id)
                    else
                        wire_records.ModuleExportRecord.indirect(exp_sid, target_mod_id, imp_sid);
                    sections.pushRecords(.ModuleExports, erec.words[0..wire_records.MODULE_EXPORT_WORDS], 1)?;
                }
            }
        }
        sections.pushRecords(.Modules, mod_rec.words[0..wire_records.MODULE_WORDS], 1)?;

        const fn_rec = wire_records.FunctionWireRecord.moduleBody(
            mod_idx,
            0,
            1,
            code_base + lowered.module_code_start,
            lowered.module_code_count,
            lowered.module_block_count,
            lowered.module_value_count,
            lowered.module_is_async,
        );
        sections.pushRecords(.Functions, fn_rec.words[0..wire_records.FUNCTION_WORDS], 1)?;

        for (fdef of lowered.functions.items) {
            const name_sid = if (hides_names)
                wire_records.NONE
            else if (fdef.name_str_id != wire_records.NONE && @as(usize, fdef.name_str_id) < s_remap.len)
                s_remap[@as(usize, fdef.name_str_id)]
            else
                wire_records.NONE;
            let user_fn = wire_records.FunctionWireRecord.plainWithRest(
                name_sid,
                mod_idx,
                if (fdef.captures_count > 0) dc_base + fdef.captures_first else 0,
                fdef.captures_count,
                if (fdef.param_count > 0) dt_base + fdef.params_first else 0,
                fdef.param_count,
                0,
                1,
                fdef.code_start + code_base,
                fdef.code_count,
                fdef.block_count,
                fdef.value_count,
                fdef.is_async,
                fdef.has_rest,
                fdef.may_import_own_original,
            );
            if (fdef.is_arrow) user_fn.words[5] = wire_records.FUNCTION_KIND_ARROW;
            if (fn_src_lens[mi] > 0 && fdef.source_end > fdef.source_start && fdef.source_end <= fn_src_lens[mi]) {
                user_fn.setSourceRange(fdef.source_start, fdef.source_end);
            }
            sections.pushRecords(.Functions, user_fn.words[0..wire_records.FUNCTION_WORDS], 1)?;
        }

        if (lowered.code.items.len > 0) {
            let dep_fn_remap = allocator.alloc(u32, lowered.dep_paths.items.len)?;
            defer allocator.free(dep_fn_remap);
            let dep_mod_remap = allocator.alloc(u32, lowered.dep_paths.items.len)?;
            defer allocator.free(dep_mod_remap);
            let di: usize = 0;
            while (di < lowered.dep_paths.items.len) : (di += 1) {
                dep_fn_remap[di] = path_to_init_fn.get(lowered.dep_paths.items[di]) ?? wire_records.NONE;
                dep_mod_remap[di] = path_to_mod_id.get(lowered.dep_paths.items[di]) ?? wire_records.NONE;
            }
            let needs_reloc = fn_base != 0 || mod_idx != 0 || var_base != 0 || lowered.dep_paths.items.len > 0;
            if (!needs_reloc) {
                let si: usize = 0;
                while (si < s_remap.len) : (si += 1) {
                    if (s_remap[si] != @as(u32, @intCast(si))) {
                        needs_reloc = true;
                        break;
                    }
                }
            }
            if (!needs_reloc) {
                let pi: usize = 0;
                while (pi < p_remap.len) : (pi += 1) {
                    if (p_remap[pi] != @as(u32, @intCast(pi))) {
                        needs_reloc = true;
                        break;
                    }
                }
            }
            if (!needs_reloc) {
                sections.pushRecords(.Code, lowered.code.items, lowered.code.items.len)?;
            } else {
                const mod_code = allocator.alloc(u32, lowered.code.items.len)?;
                defer allocator.free(mod_code);
                @memcpy(mod_code, lowered.code.items);
                relocateModuleCode(mod_code, s_remap, p_remap, fn_base, mod_idx, dep_fn_remap, dep_mod_remap, var_base);
                sections.pushRecords(.Code, mod_code, mod_code.len)?;
            }
        }

        fn_base += @as(u32, @intCast(1 + lowered.functions.items.len));
        dc_base += @as(u32, @intCast(lowered.capture_names.items.len));
        dt_base += lowered.declared_type_count;
        code_base += @as(u32, @intCast(lowered.code.items.len));
        var_base += mod_own_var_count;
        export_base += mod_exp_count;
    }

    if (output.entry_points.items.len > 0) {
        for (ep of output.entry_points.items) {
            let target_mi: u32 = 0;
            let emi: usize = 0;
            while (emi < mod_count) : (emi += 1) {
                if (std.mem.eql(u8, output.program.modules.items[emi].path.items, ep.source_path.items)) {
                    target_mi = @as(u32, @intCast(emi));
                    break;
                }
            }
            const entry_rec = wire_records.EntryRecord.init(target_mi, 0, 0);
            sections.pushRecords(.Entries, entry_rec.words[0..wire_records.ENTRY_WORDS], 1)?;
        }
    } else {
        let ei: usize = 0;
        while (ei < mod_count) : (ei += 1) {
            const entry_rec = wire_records.EntryRecord.init(@as(u32, @intCast(ei)), 0, 0);
            sections.pushRecords(.Entries, entry_rec.words[0..wire_records.ENTRY_WORDS], 1)?;
        }
    }

    let out = ProgramBytes.init(allocator);
    out.bytes.resize(@as(usize, plan.size_in_bytes))?;
    @memset(out.bytes.items, 0);

    let header_words = std.array_list.Managed(u32).init(allocator);
    defer header_words.deinit();
    header_words.ensureTotalCapacity(emit_layout.HEADER_WORDS)?;
    const hdr = emit_layout.Header.init(plan);
    hdr.appendTo(*header_words)?;
    wire_records.writeWordsLE(out.bytes.items, 0, header_words.items);

    const write_byte_off = @as(usize, plan.sections[@intFromEnum(emit_layout.ProgramList.Bytes)].offset_in_bytes);
    if (bytes_total > 0) {
        @memcpy(out.bytes.items[write_byte_off .. write_byte_off + bytes_total], dedup_bytes.items);
    }

    for (list of emit_layout.ALL_PROGRAM_LISTS) {
        if (list == .Bytes) continue;
        const w = sections.wordsOf(list);
        if (w.len > 0) {
            const sec_off = @as(usize, plan.sections[@intFromEnum(list)].offset_in_bytes);
            wire_records.writeWordsLE(out.bytes.items, sec_off, w);
        }
    }
    return move out;
}

pub fn encodeLoweredModule(allocator: std.mem.Allocator, lowered: *const ast_lower.LoweredModule): ProgramBytes! {
    return encodeLoweredModuleWithSource(allocator, lowered, "", false);
}

pub fn encodeLoweredModuleWithSource(
    allocator: std.mem.Allocator,
    lowered: *const ast_lower.LoweredModule,
    function_source: []const u8,
    hides_names: bool,
): ProgramBytes! {
    const has_fn_src = !hides_names && function_source.len > 0;
    const fn_src_bytes: []const u8 = if (has_fn_src) function_source else "";
    const bytes_total = lowered.bytes.items.len + fn_src_bytes.len;
    const str_count = lowered.strings.items.len;
    const pk_count = lowered.prop_keys.items.len;
    const code_count = lowered.code.items.len;
    const dt_count = @as(usize, lowered.declared_type_count);
    const dc_count = lowered.capture_names.items.len;
    const fn_count = 1 + lowered.functions.items.len;
    let var_total: u64 = 0;
    for (exp_ent of lowered.exports.items) {
        if (exp_ent.var_id != wire_records.NONE) var_total += 1;
    }
    const export_total: u64 = @as(u64, @intCast(lowered.exports.items.len));

    let mod_line_starts = std.array_list.Managed(u32).init(allocator);
    defer mod_line_starts.deinit();
    let ls_first: u32 = 0;
    let ls_count: u32 = 1;
    if (function_source.len > 0) {
        ls_first = 2;
        appendEcmaLineStarts(*mod_line_starts, function_source)?;
        ls_count = @as(u32, @intCast(mod_line_starts.items.len));
    }

    let totals: emit_layout.ListCounts = @splat(@as(u64, 0));
    totals[@intFromEnum(emit_layout.ProgramList.Bytes)] = @as(u64, @intCast(bytes_total));
    totals[@intFromEnum(emit_layout.ProgramList.Words)] = 2 + @as(u64, @intCast(mod_line_starts.items.len));
    totals[@intFromEnum(emit_layout.ProgramList.Strings)] = @as(u64, @intCast(str_count));
    totals[@intFromEnum(emit_layout.ProgramList.PropertyKeys)] = @as(u64, @intCast(pk_count));
    totals[@intFromEnum(emit_layout.ProgramList.Types)] = @as(u64, @intCast(wire_records.WELL_KNOWN_TYPE_COUNT));
    totals[@intFromEnum(emit_layout.ProgramList.ClassParts)] = 1;
    totals[@intFromEnum(emit_layout.ProgramList.DeclaredTypes)] = @as(u64, @intCast(dt_count));
    totals[@intFromEnum(emit_layout.ProgramList.DeclaredCaptures)] = @as(u64, @intCast(dc_count));
    totals[@intFromEnum(emit_layout.ProgramList.Variables)] = var_total;
    totals[@intFromEnum(emit_layout.ProgramList.ModuleExports)] = export_total;
    totals[@intFromEnum(emit_layout.ProgramList.Modules)] = 1;
    totals[@intFromEnum(emit_layout.ProgramList.Functions)] = @as(u64, @intCast(fn_count));
    totals[@intFromEnum(emit_layout.ProgramList.Code)] = @as(u64, @intCast(code_count));
    totals[@intFromEnum(emit_layout.ProgramList.Entries)] = 1;

    const plan = emit_layout.planSections(totals)?;
    const first_indices: emit_layout.ListCounts = @splat(@as(u64, 0));
    let sections = emit_tables.SectionWriter.init(allocator, first_indices);
    defer sections.~init();

    const base_words: [2]u32 = [ 0, wire_records.TYPE_ANYTHING ];
    sections.pushRecords(.Words, base_words[0..2], 2)?;
    if (mod_line_starts.items.len > 0) {
        sections.pushRecords(.Words, mod_line_starts.items, mod_line_starts.items.len)?;
    }
    wire_records.writeWellKnownTypes(*sections)?;

    const untyped_dt = wire_records.DeclaredTypeRecord.untyped();
    let dti: usize = 0;
    while (dti < dt_count) : (dti += 1) {
        sections.pushRecords(.DeclaredTypes, untyped_dt.words[0..wire_records.DECLARED_TYPE_WORDS], 1)?;
    }
    const untyped_dc = wire_records.DeclaredCaptureRecord.untyped();
    let dci: usize = 0;
    while (dci < dc_count) : (dci += 1) {
        sections.pushRecords(.DeclaredCaptures, untyped_dc.words[0..wire_records.DECLARED_CAPTURE_WORDS], 1)?;
    }

    // Strings emitted by ast_lower (String[0] is always resolved_path)
    for (se of lowered.strings.items) {
        const srec: [4]u32 = [ se.offset, se.len, se.name_class, se.builtin_name ];
        sections.pushRecords(.Strings, srec[0..4], 1)?;
    }

    // PropertyKeys emitted by ast_lower
    for (sid of lowered.prop_keys.items) {
        const pk = wire_records.PropertyKeyRecord.text(sid);
        sections.pushRecords(.PropertyKeys, pk.words[0..wire_records.PROPERTY_KEY_WORDS], 1)?;
    }

    // Module[0], Function[0] (module body), Function[1..] (user functions), Code, Entry[0]
    const single_extra_flags: u32 = (if (lowered.runs_tests) wire_records.MODULE_FLAGS_TEST_RUN else 0) | (if (lowered.uses_require_cache) wire_records.MODULE_FLAGS_REQUIRE_CACHE else 0);
    let mod_rec = wire_records.ModuleRecord.sourceTextWithFlags(0, 0, 0, ls_first, ls_count, lowered.module_is_async, single_extra_flags);
    if (has_fn_src) {
        mod_rec.setFunctionSource(@as(u32, @intCast(lowered.bytes.items.len)), @as(u32, @intCast(fn_src_bytes.len)));
    }
    const mod_exp_count = @as(u32, @intCast(lowered.exports.items.len));
    if (mod_exp_count > 0) {
        mod_rec.words[17] = 0;
        mod_rec.words[18] = mod_exp_count;
        for (exp_ent of lowered.exports.items) {
            if (exp_ent.var_id == wire_records.NONE) continue;
            const vrec = wire_records.VariableRecord.init(exp_ent.name_str_id, 0, wire_records.VAR_INIT_UNDEFINED);
            sections.pushRecords(.Variables, vrec.words[0..wire_records.VARIABLE_WORDS], 1)?;
        }
        let sorted_exps = allocator.alloc(usize, lowered.exports.items.len)?;
        defer allocator.free(sorted_exps);
        let si_i: usize = 0;
        while (si_i < sorted_exps.len) : (si_i += 1) {
            sorted_exps[si_i] = si_i;
        }
        let a_i: usize = 1;
        while (a_i < sorted_exps.len) : (a_i += 1) {
            const key_idx = sorted_exps[a_i];
            const key_sid = lowered.exports.items[key_idx].name_str_id;
            const key_name: []const u8 = if (key_sid != wire_records.NONE && @as(usize, key_sid) < lowered.strings.items.len)
                lowered.bytes.items[@as(usize, lowered.strings.items[@as(usize, key_sid)].offset) .. @as(usize, lowered.strings.items[@as(usize, key_sid)].offset) + @as(usize, lowered.strings.items[@as(usize, key_sid)].len)]
            else
                "";
            let j: usize = a_i;
            while (j > 0) : (j -= 1) {
                const prev_sid = lowered.exports.items[sorted_exps[j - 1]].name_str_id;
                const prev_name: []const u8 = if (prev_sid != wire_records.NONE && @as(usize, prev_sid) < lowered.strings.items.len)
                    lowered.bytes.items[@as(usize, lowered.strings.items[@as(usize, prev_sid)].offset) .. @as(usize, lowered.strings.items[@as(usize, prev_sid)].offset) + @as(usize, lowered.strings.items[@as(usize, prev_sid)].len)]
                else
                    "";
                if (std.mem.order(u8, prev_name, key_name) != .gt) break;
                sorted_exps[j] = sorted_exps[j - 1];
            }
            sorted_exps[j] = key_idx;
        }
        for (idx of sorted_exps) {
            const exp_ent = lowered.exports.items[idx];
            const erec = if (exp_ent.var_id != wire_records.NONE)
                wire_records.ModuleExportRecord.variable(exp_ent.name_str_id, exp_ent.var_id)
            else
                wire_records.ModuleExportRecord.indirect(exp_ent.name_str_id, wire_records.NONE, exp_ent.name_str_id);
            sections.pushRecords(.ModuleExports, erec.words[0..wire_records.MODULE_EXPORT_WORDS], 1)?;
        }
    }
    sections.pushRecords(.Modules, mod_rec.words[0..wire_records.MODULE_WORDS], 1)?;
    const fn_rec = wire_records.FunctionWireRecord.moduleBody(
        0,
        0,
        1,
        lowered.module_code_start,
        lowered.module_code_count,
        lowered.module_block_count,
        lowered.module_value_count,
        lowered.module_is_async,
    );
    sections.pushRecords(.Functions, fn_rec.words[0..wire_records.FUNCTION_WORDS], 1)?;
    for (fdef of lowered.functions.items) {
        const fn_name_sid = if (hides_names) wire_records.NONE else fdef.name_str_id;
        let user_fn = wire_records.FunctionWireRecord.plainWithRest(
            fn_name_sid,
            0,
            fdef.captures_first,
            fdef.captures_count,
            fdef.params_first,
            fdef.param_count,
            0,
            1,
            fdef.code_start,
            fdef.code_count,
            fdef.block_count,
            fdef.value_count,
            fdef.is_async,
            fdef.has_rest,
            fdef.may_import_own_original,
        );
        if (fdef.is_arrow) user_fn.words[5] = wire_records.FUNCTION_KIND_ARROW;
        if (has_fn_src && fdef.source_end > fdef.source_start && @as(usize, fdef.source_end) <= fn_src_bytes.len) {
            user_fn.setSourceRange(fdef.source_start, fdef.source_end);
        }
        sections.pushRecords(.Functions, user_fn.words[0..wire_records.FUNCTION_WORDS], 1)?;
    }
    sections.pushRecords(.Code, lowered.code.items, code_count)?;
    const entry_rec = wire_records.EntryRecord.init(0, 0, 0);
    sections.pushRecords(.Entries, entry_rec.words[0..wire_records.ENTRY_WORDS], 1)?;

    let out = ProgramBytes.init(allocator);
    out.bytes.resize(@as(usize, plan.size_in_bytes))?;
    @memset(out.bytes.items, 0);

    let header_words = std.array_list.Managed(u32).init(allocator);
    defer header_words.deinit();
    header_words.ensureTotalCapacity(emit_layout.HEADER_WORDS)?;
    const hdr = emit_layout.Header.init(plan);
    hdr.appendTo(*header_words)?;
    wire_records.writeWordsLE(out.bytes.items, 0, header_words.items);

    const write_byte_off = @as(usize, plan.sections[@intFromEnum(emit_layout.ProgramList.Bytes)].offset_in_bytes);
    if (lowered.bytes.items.len > 0) {
        @memcpy(out.bytes.items[write_byte_off .. write_byte_off + lowered.bytes.items.len], lowered.bytes.items);
    }
    if (fn_src_bytes.len > 0) {
        const fn_off = write_byte_off + lowered.bytes.items.len;
        @memcpy(out.bytes.items[fn_off .. fn_off + fn_src_bytes.len], fn_src_bytes);
    }

    for (list of emit_layout.ALL_PROGRAM_LISTS) {
        if (list == .Bytes) continue;
        const w = sections.wordsOf(list);
        if (w.len > 0) {
            const sec_off = @as(usize, plan.sections[@intFromEnum(list)].offset_in_bytes);
            wire_records.writeWordsLE(out.bytes.items, sec_off, w);
        }
    }
    return move out;
}

pub fn emitProgramFromEntry(allocator: std.mem.Allocator, entry_path: []const u8): ProgramBytes! {
    const resolved_path = if (entry_path.len > 0) entry_path else "main.js";
    const source = ast_lower.readEntrySource(allocator, resolved_path);
    defer {
        if (source.len > 0) allocator.free(source);
    }
    let lowered = ast_lower.lowerSource(allocator, resolved_path, source)?;
    defer lowered.~init();
    return encodeLoweredModuleWithSource(allocator, &lowered, source, false);
}

pub fn linkProgram(
    allocator: std.mem.Allocator,
    options: *const Options!,
    log: *Log,
): LinkOutcome {
    return linkProgramWithResolver(allocator, options, log, null);
}

pub fn linkProgramWithResolver(
    allocator: std.mem.Allocator,
    options: *const Options!,
    log: *Log,
    module_resolver: ModuleResolver?,
): LinkOutcome {
    let build = Build.init(allocator, options, LimitValues.forHost());
    defer build.~init();
    build.module_resolver = module_resolver;
    let output = build.runFrontEnd();
    if (stage := build.stopIfErrors(.Load)) {
        for (ie of build.diagnostics.internal_errors.items) {
            let text_copy = std.array_list.Managed(u8).init(allocator);
            text_copy.appendSlice(ie.message.items) catch {};
            let msg_copy = diag_sink.Msg{
                kind: .Err,
                data: diag_sink.MsgData{
                    text: move text_copy,
                    location: null,
                },
                notes: std.array_list.Managed(diag_sink.MsgData).init(allocator),
            };
            log.errors += 1;
            log.addMsg(move msg_copy) catch {};
        }
        output.~init();
        return LinkOutcome{ Failed: build.failAt(stage) };
    }
    build.clock.addTo(&build.statistics);
    let summary = ProgramSummary{
        entry_points: output.entry_points,
        folders: output.folders,
        texts: output.texts,
        statistics: build.statistics,
        modules: output.modules,
    };
    output.entry_points = std.array_list.Managed(EntryPointPaths).init(allocator);
    output.folders = std.array_list.Managed(FolderPaths).init(allocator);
    output.texts = SourceTexts.init(allocator);
    output.modules = null;
    const prog = output.program;
    output.program = Program.init(allocator);
    output.~init();
    return LinkOutcome{ Ok: LinkedProgram{ program: prog, summary: move summary } };
}

pub fn compile(
    allocator: std.mem.Allocator,
    options: *const Options!,
    log: *Log,
): CompileOutcome {
    * = log;
    const request = EngineRequest{
        options: unsafe { options.aot },
        identity: unsafe { options.executable_identity },
        image_form: unsafe { options.image_form },
        thread_count: unsafe { options.threadCount() },
        lists_inlined_strings: unsafe { options.lists_modules },
    };
    let engine_options = EngineOptions.create(allocator, request) catch {
        return CompileOutcome{
            Failed: BuildFailed{
                stage: .Any,
                is_internal_error: true,
                statistics: Statistics.init(),
                has_compilation: false,
            },
        };
    };
    let build = Build.init(allocator, options, engine_options.limitValues());
    defer build.~init();
    const aot_ptr = unsafe { options.aot };
    let hands_beside = true;
    unsafe { if (p := aot_ptr.ir_output_path) { hands_beside = p.len_val == 0; } }
    build.hands_code_over_beside_program = hands_beside;

    let output = build.runFrontEnd();
    if (stage := build.stopIfErrors(.Load)) {
        output.~init();
        return CompileOutcome{ Failed: build.failAt(stage) };
    }
    let added_names = collectNamesAddedToBuiltins(allocator, &output.program) catch {
        output.~init();
        return CompileOutcome{ Failed: build.failAt(.LinkAndEmit) };
    };
    let bytes = build.emitProgram(&output) catch {
        for (*an of added_names.items) an.~init();
        added_names.deinit();
        output.~init();
        return CompileOutcome{ Failed: build.failAt(.LinkAndEmit) };
    };
    defer bytes.~init();

    if (unsafe { aot_ptr.checks_only }) engine_options.checkOnly();
    if (build.stays_in_compiled_files) engine_options.refuseCodeOutsideImage();
    if (output.program.runtime_functions.items.len == 0) engine_options.allowLibraryText();
    engine_options.limitThreads(build.threadsOfEngine(&bytes));
    if (!build.writeProgramFile(&bytes, &engine_options)) {
        for (*an of added_names.items) an.~init();
        added_names.deinit();
        output.~init();
        return CompileOutcome{ Failed: build.failAt(.LinkAndEmit) };
    }

    let eng = engine_mod.compileProgram(
        allocator,
        bytes.asSlice(),
        unsafe { &engine_options.record },
        "",
    ) catch {
        let msg = std.array_list.Managed(u8).init(allocator);
        msg.appendSlice("engine compilation failed") catch {};
        build.diagnostics.addInternalError(InternalError{
            stage: @intFromEnum(Stage.Any),
            message: move msg,
        }) catch {};
        for (*an of added_names.items) an.~init();
        added_names.deinit();
        output.~init();
        return CompileOutcome{ Failed: build.failAt(.Any) };
    };
    build.statistics.addValues(eng.statistics());
    if (engine_options.makesImage() && eng.image() == null && !build.diagnostics.hasErrors()) {
        let msg = std.array_list.Managed(u8).init(allocator);
        msg.appendSlice("the engine returned neither an image nor an error") catch {};
        build.diagnostics.addInternalError(InternalError{
            stage: @intFromEnum(Stage.Any),
            message: move msg,
        }) catch {};
    }

    const has_errors = build.diagnostics.hasErrors();
    const is_internal = build.diagnostics.hasInternalErrors();
    build.clock.addTo(&build.statistics);
    build.diagnostics.has_run_to_end = !has_errors;
    const stats_copy = build.statistics;
    const holds_paths = output.holds_source_paths;

    let summary = ProgramSummary{
        entry_points: output.entry_points,
        folders: output.folders,
        texts: output.texts,
        statistics: stats_copy,
        modules: output.modules,
    };
    output.entry_points = std.array_list.Managed(EntryPointPaths).init(allocator);
    output.folders = std.array_list.Managed(FolderPaths).init(allocator);
    output.texts = SourceTexts.init(allocator);
    output.modules = null;
    output.~init();

    let workers = StartedWorkers.init(allocator);
    workers.code = build.started_workers.code;
    workers.levels_above_root = build.started_workers.levels_above_root;
    workers.names_plugin = build.started_workers.names_plugin;
    let imps = std.array_list.Managed(ImporterRecord).init(allocator);
    for (imp of build.importers.items) imps.append(imp) catch {};
    build.importers.clearRetainingCapacity();

    let comp = Compilation{
        engine: move eng,
        summary: move summary,
        started_workers: move workers,
        holds_source_paths: holds_paths,
        names_added_to_builtins: move added_names,
        importers: move imps,
    };
    if (has_errors) {
        comp.~init();
        return CompileOutcome{
            Failed: BuildFailed{
                stage: .Any,
                is_internal_error: is_internal,
                statistics: stats_copy,
                has_compilation: true,
            },
        };
    }
    return CompileOutcome{ Ok: move comp };
}
