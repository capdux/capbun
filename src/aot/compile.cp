// Source: bun-v1.5.0 src/aot/compile.rs | Eco: decouple

import paths_mod from "./compile/paths.cp";
import diag_codes from "./diagnostic_codes.cp";
import diagnostics_mod from "./diagnostics.cp";
import emit_layout from "./emit/layout.cp";
import engine_mod from "./engine.cp";
import module_keys_mod from "./module_keys.cp";
import module_list_mod from "./module_list.cp";
import options_mod from "./options.cp";
import stats_mod from "./statistics.cp";
import aot_opts from "../options_types/aot_options.cp";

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

    ~init() {
        _.path.deinit();
        _.function_source.deinit();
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
    modules: ModuleList?,

    static fn init(allocator: std.mem.Allocator): FrontEndOutput {
        return FrontEndOutput{
            program: Program.init(allocator),
            texts: SourceTexts.init(allocator),
            entry_points: std.array_list.Managed(EntryPointPaths).init(allocator),
            folders: std.array_list.Managed(FolderPaths).init(allocator),
            holds_source_paths: false,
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

pub struct Build {
    allocator: std.mem.Allocator,
    options: *const Options!,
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
        if (unsafe { aot_ptr.thread_count } > 0) return _.threads;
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
        const writes_ir = unsafe { aot_ptr.ir_output_path.items.len > 0 };
        if (writes_ir) {
            fillFunctionSources(_.allocator, &output.program, &output.texts)?;
        }
        const empty_totals: emit_layout.ListCounts = @splat(@as(u64, 0));
        const plan = emit_layout.planSections(empty_totals)?;
        let header_words = std.array_list.Managed(u32).init(_.allocator);
        defer header_words.deinit();
        header_words.ensureTotalCapacity(emit_layout.HEADER_WORDS)?;
        const hdr = emit_layout.Header.init(plan);
        hdr.appendTo(*header_words)?;
        let out = ProgramBytes.init(_.allocator);
        out.bytes.appendSlice(std.mem.sliceAsBytes(header_words.items))?;
        return move out;
    }

    /// Writes the emitted program bytes followed by the engine option record bytes.
    fn writeProgramFile(*_, bytes: *const ProgramBytes, engine_options: *const EngineOptions): bool {
        const aot_ptr = unsafe { _.options.aot };
        const path = unsafe { aot_ptr.ir_output_path.items };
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
}

pub fn linkProgram(
    allocator: std.mem.Allocator,
    options: *const Options!,
    log: *Log,
): LinkOutcome {
    * = log;
    let build = Build.init(allocator, options, LimitValues.forHost());
    defer build.~init();
    build.clock.start(.Load);
    let output = FrontEndOutput.init(allocator);
    build.clock.stop();
    if (stage := build.stopIfErrors(.Load)) {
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
    build.hands_code_over_beside_program = unsafe { aot_ptr.ir_output_path.items.len == 0 };

    build.clock.start(.Load);
    let output = FrontEndOutput.init(allocator);
    build.clock.stop();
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
