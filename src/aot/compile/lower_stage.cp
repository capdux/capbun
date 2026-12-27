// Source: bun-v1.5.0 src/aot/compile/lower_stage.rs | Eco: decouple

/// Above this, the checker's types are freed once, halfway through the files.
/// Nine in ten of them are read by no later file.
pub const TEXT_BYTES_OF_ONE_PASS: u64 = 256 << 20;

/// The errors that a name repeats another. TypeScript's types keep the halves of a
/// surrogate pair apart where constants join them, so `bun check` may see two names.
pub const REPEATED_NAME_CODES: [4]u32 = [1117, 1118, 2300, 2717];

pub const BYTES_OF_LARGE_FILE: usize = 256 << 10;
pub const SOURCE_BYTES_PER_THREAD: usize = 256 << 10;

import stage_types from "./stage_types.cp";

pub const NO_FILE: FileId = stage_types.NO_FILE;
pub const NO_SYMBOL: SymbolId = stage_types.NO_SYMBOL;

pub const FileId = stage_types.FileId;
pub const SymbolId = stage_types.SymbolId;
pub const ExprId = stage_types.ExprId;
pub const FnId = stage_types.FnId;
pub const Atom = stage_types.Atom;
pub const BuiltinId = stage_types.BuiltinId;
pub const VarDeclId = stage_types.VarDeclId;

pub const KNOWN_MISSING: Atom = @as(Atom, 1);
pub const BUILTIN_NODE_MODULE_RESOLVE_FILENAME: BuiltinId = @as(BuiltinId, 42);

pub const ProjectId = stage_types.ProjectId;

pub const Stage = stage_types.Stage;

pub enum StatisticId {
    DependencyFilesNotVerified, FunctionsLowered, ValuesLowered, KnownHelperFunctions, KnownHelperCalls,
    FunctionSourcesReparsed,
}

pub enum FileOrigin { ProgramSource, DependencySource, DependencyJavaScript, EvaluatedText, RuntimeSource, }

pub enum FileRole { Checked, Inferred, Ignored, }

pub enum DiagnosticClass { EarlyError, Semantic, MissingDeclaration, Style, TypeScriptGrammar, Other, }

pub enum DiagnosticCategory { Error, Warning, Suggestion, }

pub enum Effect { StopsBuild, Warns, WithdrawsTrust, None, }

pub const DependencyTypeErrors = stage_types.DependencyTypeErrors;

pub enum ReactCompilerMode { Disabled, Enabled, }

pub const ModuleKind = stage_types.ModuleKind;

pub enum ModuleOrigin { Program, Dependency, Runtime, }

pub enum FunctionRole { Normal, Signature, Entry, }

pub const CodeLoadedAtRunTime = stage_types.CodeLoadedAtRunTime;

pub enum HirDiagnosticKind { Syntax, Js, Other, }

pub enum SourceLoweringKind { Program, Module, Data, }

pub enum ScriptKind { Js, Ts, Jsx, Tsx, }

pub const CommonJsVariable = stage_types.CommonJsVariable;

pub union(enum) Binding { Symbol: SymbolId, CommonJs: CommonJsVariable, Free, Arguments, }

pub union(enum) ImportSiteKind { Require: ExprId, RequireResolve: ExprId, ImportMetaRequire: ExprId, StaticImport, Other, }

pub union(enum) IncompleteBecause { NestedTooDeeply: u32?, OutOfStack: u32, InternalFault, }

pub struct Incomplete { path: []const u8, because: IncompleteBecause, }

pub const FunctionRef = stage_types.FunctionRef;

pub const ProgramFile = stage_types.ProgramFile;

pub struct KnownHelpersLowered { functions: u64, calls: u64, }

pub struct QueryStatistics { closed_cycles: u64, }

pub struct LoweredFunctionInfo { role: FunctionRole, value_count: u32, }

pub struct LoweredFragment {
    file: FileId,
    functions: std.array_list.Managed(LoweredFunctionInfo),

    static fn init(allocator: std.mem.Allocator, file: FileId): LoweredFragment {
        return LoweredFragment{ .file = file, .functions = std.array_list.Managed(LoweredFunctionInfo).init(allocator) };
    }

    ~init() { _.functions.deinit(); }
}

pub struct LinkUnit {
    file: FileId,
    project: ProjectId,
    function_count: u64,
    value_count: u64,
    committed: bool,

    static fn init(project: ProjectId, file: FileId, fn_count: u64, val_count: u64): LinkUnit {
        return LinkUnit{
            .file = file,
            .project = project,
            .function_count = fn_count,
            .value_count = val_count,
            .committed = false,
        };
    }

    fn note_commit(*_) { _.committed = true; }
}

pub struct DiagnosticEntry {
    file: FileId?, path: []const u8, code: u32, class: DiagnosticClass, category: DiagnosticCategory,
    start: u32, end: u32, line: u32, column: u32, text: []const u8,
}

pub struct BuildDiagnostic { diagnostic: DiagnosticEntry, effect: Effect, }

pub struct DiagnosticBuffer {
    entries: std.array_list.Managed(DiagnosticEntry),
    load_error_sentence: ([]const u8)?,

    static fn init(allocator: std.mem.Allocator): DiagnosticBuffer {
        return DiagnosticBuffer{
            .entries = std.array_list.Managed(DiagnosticEntry).init(allocator),
            .load_error_sentence = null,
        };
    }

    ~init() { _.entries.deinit(); }

    fn take_errors_found_at_load(*_): ([]const u8)? {
        const s = _.load_error_sentence;
        _.load_error_sentence = null;
        return s;
    }
}

pub struct LoweredFile {
    fragment: LoweredFragment,
    diagnostics: DiagnosticBuffer,
    queries: QueryStatistics,
    known_helpers: KnownHelpersLowered,
    function_sources_reparsed: u64,
    written_function_names: std.array_list.Managed(u8),

    static fn init(allocator: std.mem.Allocator, file: FileId): LoweredFile {
        return LoweredFile{
            .fragment = LoweredFragment.init(allocator, file),
            .diagnostics = DiagnosticBuffer.init(allocator),
            .queries = QueryStatistics{ .closed_cycles = 0 },
            .known_helpers = KnownHelpersLowered{ .functions = 0, .calls = 0 },
            .function_sources_reparsed = 0,
            .written_function_names = std.array_list.Managed(u8).init(allocator),
        };
    }

    ~init() {
        _.fragment.~init();
        _.diagnostics.~init();
        _.written_function_names.deinit();
    }
}

pub struct LoweredUnit {
    unit: LinkUnit,
    diagnostics: DiagnosticBuffer,
    queries: QueryStatistics,
    functions_lowered: u64,
    values_lowered: u64,
    known_helpers: KnownHelpersLowered,
    function_sources_reparsed: u64,
    written_function_names: std.array_list.Managed(u8),
    thrown_at_load: (std.array_list.Managed(u8))?,

    ~init() {
        _.diagnostics.~init();
        _.written_function_names.deinit();
        if (_.thrown_at_load != null) {
            _.thrown_at_load.?.deinit();
            _.thrown_at_load = null;
        }
    }
}

pub struct LoweredFileEntry {
    file: FileId,
    unit: LoweredUnit?,

    ~init() {
        if (_.unit != null) {
            _.unit.?.~init();
            _.unit = null;
        }
    }
}

pub struct CheckedProgram {
    lowered: std.array_list.Managed(LoweredFileEntry),
    diagnostics: std.array_list.Managed(BuildDiagnostic),
    incomplete: std.array_list.Managed(Incomplete),

    static fn init(allocator: std.mem.Allocator): CheckedProgram {
        return CheckedProgram{
            .lowered = std.array_list.Managed(LoweredFileEntry).init(allocator),
            .diagnostics = std.array_list.Managed(BuildDiagnostic).init(allocator),
            .incomplete = std.array_list.Managed(Incomplete).init(allocator),
        };
    }

    ~init() {
        for (*entry of _.lowered.items) { entry.~init(); }
        _.lowered.deinit();
        _.diagnostics.deinit();
        _.incomplete.deinit();
    }
}

pub struct Demotion { file: FileId, }

pub struct RoleDecision {
    roles: std.array_list.Managed(FileRole),
    diagnostics: std.array_list.Managed(BuildDiagnostic),
    incomplete: std.array_list.Managed(Incomplete),
    demoted: std.array_list.Managed(Demotion),
    early_error_files: std.AutoHashMap(FileId, void),

    static fn init(allocator: std.mem.Allocator): RoleDecision {
        return RoleDecision{
            .roles = std.array_list.Managed(FileRole).init(allocator),
            .diagnostics = std.array_list.Managed(BuildDiagnostic).init(allocator),
            .incomplete = std.array_list.Managed(Incomplete).init(allocator),
            .demoted = std.array_list.Managed(Demotion).init(allocator),
            .early_error_files = std.AutoHashMap(FileId, void).init(allocator),
        };
    }

    ~init() {
        _.roles.deinit();
        _.diagnostics.deinit();
        _.incomplete.deinit();
        _.demoted.deinit();
        _.early_error_files.deinit();
    }

    fn role(file: FileId): FileRole {
        if (file < _.roles.items.len) return _.roles.items[file];
        return .Ignored;
    }

    fn has_early_error(file: FileId): bool { return _.early_error_files.contains(file); }
}

pub struct UncheckedRange { file: FileId, start: u32, end: u32, }

pub struct FileEarlyError { file: FileId, diag_index: u32, }

pub struct RefusedFile {
    file: FileId,
    sentence: std.array_list.Managed(u8),

    ~init() { _.sentence.deinit(); }
}

pub struct LeftOutBodies {
    functions: std.AutoHashMap(FunctionRef, void),
    files: std.AutoHashMap(FileId, void),

    static fn init(allocator: std.mem.Allocator): LeftOutBodies {
        return LeftOutBodies{
            .functions = std.AutoHashMap(FunctionRef, void).init(allocator),
            .files = std.AutoHashMap(FileId, void).init(allocator),
        };
    }

    ~init() {
        _.functions.deinit();
        _.files.deinit();
    }

    fn contains_file(file: FileId): bool { return _.files.contains(file); }
}

pub struct DecidedProject {
    roles: RoleDecision,
    files_to_lower: std.array_list.Managed(FileId),
    left_out_bodies: LeftOutBodies,
    /// `Checker::never_checked_ranges` of the program's own files, where the build brings Bun's declarations.
    unchecked_ranges: (std.array_list.Managed(UncheckedRange))?,
    first_reported_early_errors: std.array_list.Managed(FileEarlyError),
    files_nested_too_deeply: std.array_list.Managed(FileId),
    /// The files that failed to load and that only a Worker may start, with what failed.
    refused_files: std.array_list.Managed(RefusedFile),

    ~init() {
        _.roles.~init();
        _.files_to_lower.deinit();
        _.left_out_bodies.~init();
        if (_.unchecked_ranges != null) {
            _.unchecked_ranges.?.deinit();
            _.unchecked_ranges = null;
        }
        _.first_reported_early_errors.deinit();
        _.files_nested_too_deeply.deinit();
        for (*r of _.refused_files.items) { r.~init(); }
        _.refused_files.deinit();
    }

    fn first_reported_early_error(file: FileId): DiagnosticEntry? {
        const items = _.first_reported_early_errors.items;
        let low: usize = 0;
        let high: usize = items.len;
        while (low < high) {
            const mid = low + (high - low) / 2;
            const cur = items[mid].file;
            if (cur == file) {
                const idx: usize = items[mid].diag_index;
                if (idx < _.roles.diagnostics.items.len) { return _.roles.diagnostics.items[idx].diagnostic; }
                return null;
            }
            if (cur < file) {
                low = mid + 1;
            } else { high = mid; }
        }
        return null;
    }

    fn refusal_of(file: FileId): ([]const u8)? {
        const items = _.refused_files.items;
        let low: usize = 0;
        let high: usize = items.len;
        while (low < high) {
            const mid = low + (high - low) / 2;
            const cur = items[mid].file;
            if (cur == file) return items[mid].sentence.items;
            if (cur < file) {
                low = mid + 1;
            } else { high = mid; }
        }
        return null;
    }
}

pub struct LoweredApplication {
    application_decided: DecidedProject,
    runtime_decided: DecidedProject,
    application_checked: CheckedProgram,
    runtime_checked: CheckedProgram,

    ~init() {
        _.application_decided.~init();
        _.runtime_decided.~init();
        _.application_checked.~init();
        _.runtime_checked.~init();
    }
}

pub struct HirDiagEntry { kind: HirDiagnosticKind, code: u32, start: u32, message: []const u8, }

pub struct IdentBindingEntry { expr: ExprId, binding: Binding, }

pub struct ImportSiteEntry { kind: ImportSiteKind, }

pub struct FileMeta {
    file: FileId,
    file_name: []const u8,
    public_path: []const u8,
    text: []const u8,
    origin: FileOrigin,
    kind: ModuleKind,
    lowering_kind: SourceLoweringKind?,
    is_data: bool,
    has_source_path: bool,
    is_plugin_module: bool,
    is_plugin_source: bool,
    is_found_by_computed_names_alone: bool,
    is_module_form: bool,
    is_placeholder: bool,
    is_unloadable: bool,
    matches_own_project_checks: bool,
    script_for_project: bool,
    ran_out_of_stack: bool,
    deepest_nesting: u32,
    has_missing_class_symbol: bool,
    has_fold_errors: bool,
    first_fold_error: ([]const u8)?,
    mentions_resolve_filename: bool,
    makes_registries: bool,
    mentions_evaluator: bool,
    loads_unknown_modules: bool,
    hir_diagnostics: []const HirDiagEntry,
    ident_bindings: []const IdentBindingEntry,
    import_sites: []const ImportSiteEntry,
    dead_exprs: []const ExprId,

    fn is_dead_expr(expr: ExprId): bool {
        for (d of _.dead_exprs) { if (d == expr) return true; }
        return false;
    }
}

pub struct Outline { file: FileId, is_data: bool, is_in_program: bool, export_count: usize, }

pub struct OutlineSlot { file: FileId, computed: bool, outline: Outline?, }

pub struct OutlinesOfFiles {
    slots: std.array_list.Managed(OutlineSlot),

    static fn init(allocator: std.mem.Allocator, files: []const FileId): OutlinesOfFiles! {
        let slots = std.array_list.Managed(OutlineSlot).init(allocator);
        errdefer slots.deinit();
        for (f of files) {
            slots.append(OutlineSlot{ .file = f, .computed = false, .outline = null })?;
        }
        return OutlinesOfFiles{ .slots = slots };
    }

    ~init() { _.slots.deinit(); }

    fn find_slot_mut(*_, file: FileId): (*OutlineSlot)? {
        for (*slot of _.slots.items) { if (slot.file == file) return slot; }
        return null;
    }
}

pub struct CheckerState {
    ran_out_of_stack: bool,
    early_error_files: []const FileId,
    first_early_error_text: ([]const u8)?,
    first_early_error_start: u32,
    never_checked_ranges: []const UncheckedRange,

    fn found_early_error(file: FileId): bool {
        for (f of _.early_error_files) { if (f == file) return true; }
        return false;
    }
}

pub struct LoweringOptions {
    embeds_function_source: bool, reparses_function_sources: bool, minifies_identifiers: bool,
    minifies_whitespace: bool, obfuscates: bool, lists_names_in_map: bool, counts_executions: bool,
    runs_tests: bool, divides_small_files: bool,
}

pub struct FileInputs {
    file: FileId, source: SourceLoweringKind, makes_registries: bool, mentions_evaluator: bool,
    loads_unknown_modules: bool,
}

pub struct ProjectContext {
    project: ProjectId,
    files: []const FileMeta,
    compiled_files: []const FileId,
    brings_declarations: bool,
    left_out_files: []const FileId,
    left_out_functions: []const FunctionRef,
    holds_every_load_by_unknown_name: bool,
    trees_freed: bool,
    checker_freed: bool,
    noted_source_paths: bool,

    fn file_meta(file: FileId): FileMeta { return _.files[file]; }

    fn free_trees(*_) { _.trees_freed = true; }

    fn free_checker(*_) { _.checker_freed = true; }

    fn note_source_paths_at_run_time(*_) { _.noted_source_paths = true; }
}

pub struct ReachedRuntimeCode {
    is_file_reached: std.array_list.Managed(bool),
    left_out_functions: std.array_list.Managed(FunctionRef),

    static fn init(allocator: std.mem.Allocator): ReachedRuntimeCode {
        return ReachedRuntimeCode{
            .is_file_reached = std.array_list.Managed(bool).init(allocator),
            .left_out_functions = std.array_list.Managed(FunctionRef).init(allocator),
        };
    }

    ~init() {
        _.is_file_reached.deinit();
        _.left_out_functions.deinit();
    }

    fn file_is_reached(file: FileId): bool {
        if (file < _.is_file_reached.items.len) { return _.is_file_reached.items[file]; }
        return false;
    }
}

pub struct InternalError { stage: Stage, message: []const u8, }

pub struct DiagnosticsSink {
    build_diags: std.array_list.Managed(BuildDiagnostic),
    incomplete: std.array_list.Managed(Incomplete),
    internal_errors: std.array_list.Managed(InternalError),
    buffer_entries: std.array_list.Managed(DiagnosticEntry),
    warnings: std.array_list.Managed([]const u8),

    static fn init(allocator: std.mem.Allocator): DiagnosticsSink {
        return DiagnosticsSink{
            .build_diags = std.array_list.Managed(BuildDiagnostic).init(allocator),
            .incomplete = std.array_list.Managed(Incomplete).init(allocator),
            .internal_errors = std.array_list.Managed(InternalError).init(allocator),
            .buffer_entries = std.array_list.Managed(DiagnosticEntry).init(allocator),
            .warnings = std.array_list.Managed([]const u8).init(allocator),
        };
    }

    ~init() {
        _.build_diags.deinit();
        _.incomplete.deinit();
        _.internal_errors.deinit();
        _.buffer_entries.deinit();
        _.warnings.deinit();
    }

    fn has_errors(): bool {
        if (_.internal_errors.items.len > 0) return true;
        for (d of _.build_diags.items) { if (d.effect == .StopsBuild) return true; }
        return false;
    }

    fn add_internal_error(*_, err_entry: InternalError)! { _.internal_errors.append(err_entry)?; }

    fn add_build_diagnostics(*_, diags: []const BuildDiagnostic)! { _.build_diags.appendSlice(diags)?; }

    fn add_incomplete_files(*_, items: []const Incomplete)! {
        for (item of items) {
            _.incomplete.append(item)?;
            switch (item.because) {
                .InternalFault => {
                    _.internal_errors.append(InternalError{
                        .stage = .Check,
                        .message = "incomplete file due to compiler fault",
                    })?;
                },
                .NestedTooDeeply, .OutOfStack => {},
            }
        }
    }

    fn add_buffer(*_, buf: *const DiagnosticBuffer)! { _.buffer_entries.appendSlice(buf.entries.items)?; }

    fn add_dependency_type_errors(*_, diags: []const BuildDiagnostic): usize! {
        let unique_files = std.AutoHashMap(FileId, void).init(_.build_diags.allocator);
        defer unique_files.deinit();
        for (d of diags) {
            if (f := d.diagnostic.file) {
                unique_files.put(f, {})?;
            }
        }
        return unique_files.count();
    }
}

pub struct Statistics {
    dependency_files_not_verified: u64,
    functions_lowered: u64,
    values_lowered: u64,
    known_helper_functions: u64,
    known_helper_calls: u64,
    function_sources_reparsed: u64,

    static fn init(): Statistics {
        return Statistics{
            .dependency_files_not_verified = 0,
            .functions_lowered = 0,
            .values_lowered = 0,
            .known_helper_functions = 0,
            .known_helper_calls = 0,
            .function_sources_reparsed = 0,
        };
    }

    fn count(*_, id: StatisticId, amount: u64) {
        switch (id) {
            .DependencyFilesNotVerified => _.dependency_files_not_verified += amount,
            .FunctionsLowered => _.functions_lowered += amount,
            .ValuesLowered => _.values_lowered += amount,
            .KnownHelperFunctions => _.known_helper_functions += amount,
            .KnownHelperCalls => _.known_helper_calls += amount,
            .FunctionSourcesReparsed => _.function_sources_reparsed += amount,
        }
    }
}

pub struct BuildOptions {
    runs_tests: bool, react_compiler: ReactCompilerMode, dependency_type_errors: DependencyTypeErrors,
    type_errors_warn: bool, erases_types: bool, embeds_function_source: bool,
    reads_back_what_it_writes: bool, minifies_identifiers: bool, minifies_whitespace: bool,
    hides_names: bool, obfuscates: bool, counts_executions: bool, lowers_small_files_in_parts: bool,
    explains_causes: bool, has_explicit_thread_count: bool, threads: usize, logs_stages: bool,
}

pub struct CircularRuntimeFile { file: FileId, closed_cycles: u64, }

pub struct PlaceKey { path_hash: u64, start: u32, is_about_name: bool, is_style: bool, }

pub struct SpanEnd { start: u32, end: u32, }

pub struct PathSpanList {
    path_hash: u64,
    spans: std.array_list.Managed(SpanEnd),

    ~init() { _.spans.deinit(); }
}

pub struct ProjectToLower {
    allocator: std.mem.Allocator,
    project: ProjectId,
    ctx: *const ProjectContext,
    decided: *DecidedProject,
    options: LoweringOptions,
    threads: usize,
    counts_instructions: bool,
    instructions_of_lowering: u64,
    outlines: (*OutlinesOfFiles)?,

    static fn init(
        allocator: std.mem.Allocator,
        project: ProjectId,
        ctx: *const ProjectContext,
        decided: *DecidedProject,
        options: LoweringOptions,
        threads: usize,
        counts_instructions: bool,
    ): ProjectToLower {
        return ProjectToLower{
            .allocator = allocator,
            .project = project,
            .ctx = ctx,
            .decided = decided,
            .options = options,
            .threads = threads,
            .counts_instructions = counts_instructions,
            .instructions_of_lowering = 0,
            .outlines = null,
        };
    }

    fn lower(*_, checker: *const CheckerState): CheckedProgram! {
        let result = CheckedProgram.init(_.allocator);
        errdefer result.~init();

        let bytes_in_pass: u64 = 0;
        for (file of _.decided.files_to_lower.items) {
            bytes_in_pass += _.ctx.file_meta(file).text.len;
            if (bytes_in_pass > TEXT_BYTES_OF_ONE_PASS) { bytes_in_pass = 0; }
            let unit_opt = _.lower_checked_file(checker, file)?;
            if (unit_opt != null) { unit_opt.?.unit.note_commit(); }
            result.lowered.append(LoweredFileEntry{ .file = file, .unit = unit_opt })?;
        }
        return result;
    }

    fn lower_checked_file(*_, checker: *const CheckerState, file: FileId): (LoweredUnit?)! {
        if (_.decided.unchecked_ranges != null && _.ctx.file_meta(file).origin == .ProgramSource) {
            for (r of checker.never_checked_ranges) {
                if (r.file == file) { _.decided.unchecked_ranges.?.append(r)?; }
            }
        }
        const lowered = _.lower_or_refuse(checker, file)?;
        _.make_outline_unless_made(file);
        return lowered;
    }

    /// The trees of a file can go once its visit has ended, so the visit waits for the thread making the outline.
    fn make_outline_unless_made(*_, file: FileId) {
        if (outlines := _.outlines) {
            if (slot := outlines.find_slot_mut(file)) {
                if (!slot.computed) {
                    slot.computed = true;
                    const meta = _.ctx.file_meta(file);
                    if (meta.is_data || is_well_formed(meta)) { slot.outline = _.outline_of(file); }
                }
            }
        }
    }

    /// Such a file keeps one thread busy while the others have nothing to do.
    fn large_files_to_outline(): (std.array_list.Managed(FileId))! {
        let large = std.array_list.Managed(FileId).init(_.allocator);
        errdefer large.deinit();
        if (_.outlines == null) return large;
        for (file of _.decided.files_to_lower.items) {
            if (_.ctx.file_meta(file).text.len >= BYTES_OF_LARGE_FILE) { large.append(file)?; }
        }
        // Sort descending by source text length.
        let i: usize = 1;
        while (i < large.items.len) : (i += 1) {
            const key_file = large.items[i];
            const key_len = _.ctx.file_meta(key_file).text.len;
            let j: usize = i;
            while (j > 0 && _.ctx.file_meta(large.items[j - 1]).text.len < key_len) {
                large.items[j] = large.items[j - 1];
                j -= 1;
            }
            large.items[j] = key_file;
        }
        return large;
    }

    fn outline_of(file: FileId): Outline {
        const meta = _.ctx.file_meta(file);
        if (meta.is_data) {
            return Outline{ .file = file, .is_data = true, .is_in_program = false, .export_count = 0 };
        }
        return Outline{
            .file = file,
            .is_data = false,
            .is_in_program = meta.origin == .ProgramSource,
            .export_count = meta.import_sites.len,
        };
    }

    fn lower_or_refuse(*_, checker: *const CheckerState, file: FileId): (LoweredUnit?)! {
        const may_fail = _.file_may_fail_where_loaded(file);
        if (sentence := _.decided.refusal_of(file)) { return _.lower_module_that_throws(file, sentence); }
        const is_refused = _.cannot_be_lowered(checker, file)
            || (may_fail
                && (_.is_nested_too_deeply_to_check(checker, file)
                    || _.is_commonjs_file_that_folding_refuses(file)));
        if (is_refused) {
            if (!may_fail) return null;
            const sentence_opt = _.describe_first_error(checker, file)?;
            if (sentence := sentence_opt) {
                let owned_sentence = sentence;
                defer owned_sentence.deinit();
                return _.lower_module_that_throws(file, owned_sentence.items);
            }
            return null;
        }
        let lowered = LoweredFile.init(_.allocator, file);
        errdefer lowered.~init();
        if (may_fail) {
            if (sentence := lowered.diagnostics.take_errors_found_at_load()) {
                lowered.~init();
                return _.lower_module_that_throws(file, sentence);
            }
        }
        return finish_lowered_file(_.project, &lowered);
    }

    fn lower_module_that_throws(*_, file: FileId, sentence: []const u8): (LoweredUnit?)! {
        let lowered = LoweredFile.init(_.allocator, file);
        defer lowered.~init();
        let unit = finish_lowered_file(_.project, &lowered);
        errdefer unit.~init();

        let thrown = std.array_list.Managed(u8).init(_.allocator);
        errdefer thrown.deinit();
        thrown.appendSlice(sentence)?;
        unit.thrown_at_load = thrown;
        return unit;
    }

    fn file_may_fail_where_loaded(file: FileId): bool {
        const meta = _.ctx.file_meta(file);
        return may_fail_where_loaded(_.project, _.options.runs_tests, meta)
            || meta.origin == .EvaluatedText;
    }

    fn cannot_be_lowered(checker: *const CheckerState, file: FileId): bool {
        const meta = _.ctx.file_meta(file);
        return !is_well_formed(meta)
            || checker.found_early_error(file)
            || _.decided.first_reported_early_error(file) != null
            || _.decided.roles.has_early_error(file);
    }

    fn is_nested_too_deeply_to_check(checker: *const CheckerState, file: FileId): bool {
        if (binary_search_file_id(_.decided.files_nested_too_deeply.items, file)) { return true; }
        if (checker.ran_out_of_stack) {
            const rec = incomplete_record_of(_.ctx.file_meta(file));
            return !is_fault_of_compiler(rec);
        }
        return false;
    }

    fn is_commonjs_file_that_folding_refuses(file: FileId): bool {
        const meta = _.ctx.file_meta(file);
        return meta.kind == .CommonJs && meta.has_fold_errors;
    }

    fn describe_first_error(checker: *const CheckerState, file: FileId): ((std.array_list.Managed(u8))?)! {
        const meta = _.ctx.file_meta(file);
        if (meta.ran_out_of_stack || _.is_nested_too_deeply_to_check(checker, file)) {
            let msg = std.array_list.Managed(u8).init(_.allocator);
            errdefer msg.deinit();
            msg.appendSlice("File nested too deeply: ")?;
            msg.appendSlice(meta.public_path)?;
            return msg;
        }
        // Check parser syntax errors first, then JS diagnostics.
        for (diag of meta.hir_diagnostics) {
            if (diag.kind == .Syntax) { return format_with_line_col(_.allocator, diag.message, meta.text, diag.start)?; }
        }
        for (diag of meta.hir_diagnostics) {
            if (diag.kind == .Js) { return format_with_line_col(_.allocator, diag.message, meta.text, diag.start)?; }
        }
        if (checker.found_early_error(file)) {
            if (early_text := checker.first_early_error_text) {
                return format_with_line_col(_.allocator, early_text, meta.text, checker.first_early_error_start)?;
            }
        }
        if (first := _.decided.first_reported_early_error(file)) {
            const first_line = split_first_line(first.text);
            let msg = std.array_list.Managed(u8).init(_.allocator);
            errdefer msg.deinit();
            msg.appendSlice(first_line)?;
            with_position(&msg, first.line, first.column)?;
            return msg;
        }
        if (fold_err := meta.first_fold_error) {
            let msg = std.array_list.Managed(u8).init(_.allocator);
            errdefer msg.deinit();
            msg.appendSlice(fold_err)?;
            return msg;
        }
        return null;
    }
}

pub struct BuildStage {
    allocator: std.mem.Allocator,
    options: BuildOptions,
    diagnostics: DiagnosticsSink,
    statistics: Statistics,
    unreached_runtime_files: std.array_list.Managed(FileId),
    files_of_guesses: std.array_list.Managed(FileId),
    refused_guessed_files: std.array_list.Managed(RefusedFile),
    outlines: std.array_list.Managed(Outline),
    circular_runtime_files: std.array_list.Managed(CircularRuntimeFile),
    written_function_names: std.array_list.Managed(u8),

    static fn init(allocator: std.mem.Allocator, options: BuildOptions): BuildStage {
        return BuildStage{
            .allocator = allocator,
            .options = options,
            .diagnostics = DiagnosticsSink.init(allocator),
            .statistics = Statistics.init(),
            .unreached_runtime_files = std.array_list.Managed(FileId).init(allocator),
            .files_of_guesses = std.array_list.Managed(FileId).init(allocator),
            .refused_guessed_files = std.array_list.Managed(RefusedFile).init(allocator),
            .outlines = std.array_list.Managed(Outline).init(allocator),
            .circular_runtime_files = std.array_list.Managed(CircularRuntimeFile).init(allocator),
            .written_function_names = std.array_list.Managed(u8).init(allocator),
        };
    }

    ~init() {
        _.diagnostics.~init();
        _.unreached_runtime_files.deinit();
        _.files_of_guesses.deinit();
        for (*r of _.refused_guessed_files.items) { r.~init(); }
        _.refused_guessed_files.deinit();
        _.outlines.deinit();
        _.circular_runtime_files.deinit();
        _.written_function_names.deinit();
    }

    fn check_and_lower(
        *_,
        app_ctx: *ProjectContext,
        rt_ctx: *ProjectContext,
        app_checker: *const CheckerState,
        rt_checker: *const CheckerState,
        reached: *const ReachedRuntimeCode,
    ): (std.array_list.Managed(LinkUnit))! {
        let lowered = _.lower_application(app_ctx, rt_ctx, app_checker, rt_checker, reached)?;
        defer lowered.~init();

        app_ctx.free_trees();
        app_ctx.free_checker();
        rt_ctx.free_trees();
        rt_ctx.free_checker();

        drop_reports_on_unloadable_modules(app_ctx, &lowered.application_checked)?;
        drop_errors_of_modules_that_throw(app_ctx, &lowered.application_decided.roles, &lowered.application_checked)?;

        for (entry of lowered.application_checked.lowered.items) {
            if (sentence := thrown_at_load(&entry.unit)) {
                if (binary_search_file_id(_.files_of_guesses.items, entry.file)) {
                    _.diagnostics.warnings.append(sentence)?;
                }
            }
        }

        const unit_count = lowered.application_checked.lowered.items.len
            + lowered.runtime_checked.lowered.items.len;
        let units = std.array_list.Managed(LinkUnit).init(_.allocator);
        errdefer units.deinit();
        units.ensureTotalCapacity(unit_count)?;

        _.report_project(app_ctx, .Application, &lowered.application_decided, &lowered.application_checked, &units)?;
        _.report_project(rt_ctx, .Runtime, &lowered.runtime_decided, &lowered.runtime_checked, &units)?;
        return units;
    }

    fn lower_application(
        *_,
        app_ctx: *const ProjectContext,
        rt_ctx: *const ProjectContext,
        app_checker: *const CheckerState,
        rt_checker: *const CheckerState,
        reached: *const ReachedRuntimeCode,
    ): LoweredApplication! {
        let app_decided = _.decide_project(app_ctx, .Application)?;
        errdefer app_decided.~init();
        let rt_decided = _.decide_project(rt_ctx, .Runtime)?;
        errdefer rt_decided.~init();

        // Filter unreached runtime files.
        _.unreached_runtime_files.clearRetainingCapacity();
        let write_i: usize = 0;
        for (file of rt_decided.files_to_lower.items) {
            if (!reached.file_is_reached(file)) {
                _.unreached_runtime_files.append(file)?;
            } else {
                rt_decided.files_to_lower.items[write_i] = file;
                write_i += 1;
            }
        }
        rt_decided.files_to_lower.items.len = write_i;
        sort_file_ids(_.unreached_runtime_files.items);

        let outlines_opt: OutlinesOfFiles? = null;
        if (_.options.explains_causes) {
            outlines_opt = OutlinesOfFiles.init(_.allocator, app_decided.files_to_lower.items)?;
        }
        defer {
            if (outlines_opt != null) { outlines_opt.?.~init(); }
        }

        const app_threads = _.threads_to_lower(app_ctx, app_decided.files_to_lower.items);
        const rt_threads = _.threads_to_lower(rt_ctx, rt_decided.files_to_lower.items);
        const has_one_thread = _.options.threads <= 1;
        const counts_instructions = has_one_thread && _.options.logs_stages;

        let of_application = ProjectToLower.init(
            _.allocator,
            .Application,
            app_ctx,
            &app_decided,
            _.lowering_options(),
            app_threads,
            counts_instructions,
        );
        if (outlines_opt != null) { of_application.outlines = &outlines_opt.?; }
        let of_runtime = ProjectToLower.init(
            _.allocator,
            .Runtime,
            rt_ctx,
            &rt_decided,
            _.lowering_options(),
            rt_threads,
            counts_instructions,
        );

        let large_files = of_application.large_files_to_outline()?;
        defer large_files.deinit();
        for (lf of large_files.items) { of_application.make_outline_unless_made(lf); }

        let app_checked = of_application.lower(app_checker)?;
        errdefer app_checked.~init();
        let rt_checked = of_runtime.lower(rt_checker)?;
        errdefer rt_checked.~init();

        if (outlines_opt != null) {
            for (slot of outlines_opt.?.slots.items) {
                if (outline := slot.outline) { _.outlines.append(outline)?; }
            }
        }

        return LoweredApplication{
            .application_decided = app_decided,
            .runtime_decided = rt_decided,
            .application_checked = app_checked,
            .runtime_checked = rt_checked,
        };
    }

    fn decide_project(*_, ctx: *const ProjectContext, project: ProjectId): DecidedProject! {
        let left_out_bodies = LeftOutBodies.init(_.allocator);
        errdefer left_out_bodies.~init();
        for (f of ctx.left_out_functions) {
            left_out_bodies.functions.put(f, {})?;
        }
        for (file of ctx.left_out_files) {
            left_out_bodies.files.put(file, {})?;
        }

        let roles = RoleDecision.init(_.allocator);
        errdefer roles.~init();
        roles.roles.appendNTimes(.Checked, ctx.files.len)?;

        let files_to_lower = find_files_to_lower(_.allocator, ctx, project, _.options.runs_tests, &roles)?;
        errdefer files_to_lower.deinit();

        // Retain files not in left_out_files or that are placeholders.
        let write_i: usize = 0;
        for (file of files_to_lower.items) {
            const is_left_out = binary_search_file_id(ctx.left_out_files, file);
            if (!is_left_out || ctx.file_meta(file).is_placeholder) {
                files_to_lower.items[write_i] = file;
                write_i += 1;
            }
        }
        files_to_lower.items.len = write_i;

        let unchecked: (std.array_list.Managed(UncheckedRange))? = null;
        if (project == .Application) { unchecked = std.array_list.Managed(UncheckedRange).init(_.allocator); }
        errdefer { if (unchecked != null) unchecked.?.deinit(); }

        let first_early = find_first_reported_early_errors(_.allocator, &roles)?;
        errdefer first_early.deinit();

        let nested = find_files_nested_too_deeply(_.allocator, ctx, &roles)?;
        errdefer nested.deinit();

        let refused = std.array_list.Managed(RefusedFile).init(_.allocator);
        errdefer {
            for (*r of refused.items) r.~init();
            refused.deinit();
        }
        if (project == .Application) {
            for (rf of _.refused_guessed_files.items) {
                let copy = std.array_list.Managed(u8).init(_.allocator);
                errdefer copy.deinit();
                copy.appendSlice(rf.sentence.items)?;
                refused.append(RefusedFile{ .file = rf.file, .sentence = copy })?;
            }
        }

        return DecidedProject{
            .roles = roles,
            .files_to_lower = files_to_lower,
            .left_out_bodies = left_out_bodies,
            .unchecked_ranges = unchecked,
            .first_reported_early_errors = first_early,
            .files_nested_too_deeply = nested,
            .refused_files = refused,
        };
    }

    fn report_project(
        *_,
        ctx: *const ProjectContext,
        project: ProjectId,
        decided: *const DecidedProject,
        checked: *CheckedProgram,
        units: *std.array_list.Managed(LinkUnit),
    )! {
        let role_diags = std.array_list.Managed(BuildDiagnostic).init(_.allocator);
        defer role_diags.deinit();
        role_diags.appendSlice(decided.roles.diagnostics.items)?;
        _.report_check_diagnostics(&role_diags, decided.roles.incomplete.items)?;

        if (_.options.dependency_type_errors != .NotChecked) {
            let unchecked_count: u64 = 0;
            for (file of ctx.compiled_files) {
                const meta = ctx.file_meta(file);
                if (meta.origin == .DependencySource
                    && decided.roles.role(file) == .Checked
                    && !meta.matches_own_project_checks)
                { unchecked_count += 1; }
            }
            _.statistics.count(.DependencyFilesNotVerified, unchecked_count);
        }

        warn_of_type_errors_where(checked.diagnostics.items, ctx);
        _.report_check_diagnostics(&checked.diagnostics, checked.incomplete.items)?;

        for (*entry of checked.lowered.items) {
            if (entry.unit == null) {
                if (!_.diagnostics.has_errors()) {
                    _.diagnostics.add_internal_error(InternalError{
                        .stage = .Lower,
                        .message = "a file was not lowered and has no error",
                    })?;
                }
                continue;
            }
            const lowered = &entry.unit.?;
            _.diagnostics.add_buffer(&lowered.diagnostics)?;
            if (project == .Runtime && lowered.queries.closed_cycles != 0) {
                _.circular_runtime_files.append(CircularRuntimeFile{
                    .file = entry.file,
                    .closed_cycles = lowered.queries.closed_cycles,
                })?;
            }
            _.statistics.count(.FunctionsLowered, lowered.functions_lowered);
            _.statistics.count(.ValuesLowered, lowered.values_lowered);
            _.statistics.count(.KnownHelperFunctions, lowered.known_helpers.functions);
            _.statistics.count(.KnownHelperCalls, lowered.known_helpers.calls);
            _.statistics.count(.FunctionSourcesReparsed, lowered.function_sources_reparsed);
            _.written_function_names.appendSlice(lowered.written_function_names.items)?;
            units.append(lowered.unit)?;
        }
    }

    fn threads_to_lower(ctx: *const ProjectContext, files_to_lower: []const FileId): usize {
        let source_bytes: usize = 0;
        for (file of files_to_lower) { source_bytes += ctx.file_meta(file).text.len; }
        let useful = (source_bytes + SOURCE_BYTES_PER_THREAD - 1) / SOURCE_BYTES_PER_THREAD;
        if (useful == 0) useful = 1;
        if (_.options.has_explicit_thread_count) { return _.options.threads; }
        return if (_.options.threads < useful) _.options.threads else useful;
    }

    /// Filter build diagnostics against what the project itself reports under `bun check`.
    fn keep_what_project_itself_reports(
        ctx: *const ProjectContext,
        diagnostics: *std.array_list.Managed(BuildDiagnostic),
        project_reported: []const DiagnosticEntry,
        unchecked_ranges: []const UncheckedRange,
        brings_declarations: bool,
        type_errors_warn: bool,
    )! {
        let reported_places = std.AutoHashMap(PlaceKey, void).init(_.allocator);
        defer reported_places.deinit();
        let unasked_paths = std.AutoHashMap(u64, void).init(_.allocator);
        defer unasked_paths.deinit();
        let span_lists = std.array_list.Managed(PathSpanList).init(_.allocator);
        defer {
            for (*sl of span_lists.items) sl.~init();
            span_lists.deinit();
        }

        for (d of project_reported) {
            if (d.category != .Error) continue;
            const pk = place_of(d);
            reported_places.put(pk, {})?;
            if (d.code == 2834 || d.code == 2835) {
                unasked_paths.put(pk.path_hash, {})?;
            }
            if (!pk.is_about_name && !pk.is_style) {
                let found_list: (*PathSpanList)? = null;
                for (*sl of span_lists.items) {
                    if (sl.path_hash == pk.path_hash) {
                        found_list = sl;
                        break;
                    }
                }
                if (sl := found_list) {
                    sl.spans.append(SpanEnd{ .start = d.start, .end = d.end })?;
                } else {
                    let new_spans = std.array_list.Managed(SpanEnd).init(_.allocator);
                    errdefer new_spans.deinit();
                    new_spans.append(SpanEnd{ .start = d.start, .end = d.end })?;
                    span_lists.append(PathSpanList{ .path_hash = pk.path_hash, .spans = new_spans })?;
                }
            }
        }

        // Prefix-max span ends per file.
        for (*sl of span_lists.items) {
            sort_span_ends(sl.spans.items);
            let furthest: u32 = 0;
            for (*sp of sl.spans.items) {
                if (sp.end > furthest) furthest = sp.end;
                sp.end = furthest;
            }
        }

        let has_dropped_error = false;
        let write_i: usize = 0;
        for (it of diagnostics.items) {
            const asked = is_diagnostic_asked(it, ctx, brings_declarations, type_errors_warn);
            const pk = place_of(it.diagnostic);
            const is_held = pk.is_about_name && is_diagnostic_held(span_lists.items, pk.path_hash, it.diagnostic.start, it.diagnostic.end);
            const is_kept = !asked
                || unasked_paths.contains(pk.path_hash)
                || reported_places.contains(pk)
                || is_held;
            if (!is_kept && it.effect == .StopsBuild && !pk.is_about_name) {
                if (f := it.diagnostic.file) {
                    if (ctx.file_meta(f).origin == .ProgramSource) { has_dropped_error = true; }
                }
            }
            if (is_kept) {
                diagnostics.items[write_i] = it;
                write_i += 1;
            }
        }
        diagnostics.items.len = write_i;

        if (!has_dropped_error) return;

        // Re-add semantic mistakes reported by the project that are checked by the build.
        let kept_places = std.AutoHashMap(PlaceKey, void).init(_.allocator);
        defer kept_places.deinit();
        for (it of diagnostics.items) {
            kept_places.put(place_of(it.diagnostic), {})?;
        }
        for (d of project_reported) {
            if (d.category != .Error || d.class != .Semantic) continue;
            const pk = place_of(d);
            if (pk.is_about_name || pk.is_style) continue;
            if (kept_places.contains(pk) || unasked_paths.contains(pk.path_hash)) continue;
            if (f := d.file) {
                if (!is_position_unchecked(unchecked_ranges, f, d.start)) {
                    diagnostics.append(BuildDiagnostic{ .diagnostic = d, .effect = .StopsBuild })?;
                }
            }
        }
    }

    fn report_check_diagnostics(
        *_,
        diagnostics: *std.array_list.Managed(BuildDiagnostic),
        incomplete: []const Incomplete,
    )! {
        if (_.options.type_errors_warn) {
            for (*reported of diagnostics.items) {
                if (reported.effect == .StopsBuild
                    && reported.diagnostic.class != .EarlyError)
                { reported.effect = .Warns; }
            }
        }
        switch (_.options.dependency_type_errors) {
            .NotChecked => {},
            .Listed => {
                for (*reported of diagnostics.items) {
                    if (reported.effect == .WithdrawsTrust) { reported.effect = .StopsBuild; }
                }
            },
            .Counted => {
                let of_deps = std.array_list.Managed(BuildDiagnostic).init(_.allocator);
                defer of_deps.deinit();
                let write_i: usize = 0;
                for (reported of diagnostics.items) {
                    if (reported.effect == .WithdrawsTrust) {
                        of_deps.append(reported)?;
                    } else {
                        diagnostics.items[write_i] = reported;
                        write_i += 1;
                    }
                }
                diagnostics.items.len = write_i;
                const file_count = _.diagnostics.add_dependency_type_errors(of_deps.items)?;
                _.statistics.count(.DependencyFilesNotVerified, @intCast(file_count));
            },
        }
        _.diagnostics.add_build_diagnostics(diagnostics.items)?;
        _.diagnostics.add_incomplete_files(incomplete)?;
    }

    fn lowering_options(): LoweringOptions {
        return LoweringOptions{
            .embeds_function_source = _.options.embeds_function_source,
            .reparses_function_sources = _.options.reads_back_what_it_writes,
            .minifies_identifiers = _.options.minifies_identifiers,
            .minifies_whitespace = _.options.minifies_whitespace,
            .obfuscates = _.options.hides_names,
            .lists_names_in_map = _.options.obfuscates,
            .counts_executions = _.options.counts_executions,
            .runs_tests = _.options.runs_tests,
            .divides_small_files = _.options.lowers_small_files_in_parts,
        };
    }

    fn prepare_lowering_inputs(
        ctx: *ProjectContext,
        project: ProjectId,
        roles: *const RoleDecision,
        can_load_code_at_run_time: bool,
    ): bool! {
        let file_inputs = collect_file_inputs(_.allocator, ctx)?;
        defer file_inputs.deinit();

        for (demotion of roles.demoted.items) {
            const file = demotion.file;
            const meta = ctx.file_meta(file);
            if (roles.has_early_error(file)
                && !may_fail_where_loaded(project, _.options.runs_tests, meta)
                && meta.origin != .EvaluatedText)
            {
                if (file < file_inputs.items.len) { file_inputs.items[file] = null; }
            }
        }

        let makes_registries = project == .Application && can_load_code_at_run_time;
        if (project == .Application && !makes_registries) {
            for (fi_opt of file_inputs.items) {
                if (fi := fi_opt) {
                    if (fi.makes_registries || fi.mentions_evaluator || fi.loads_unknown_modules) {
                        makes_registries = true;
                        break;
                    }
                }
            }
        }

        if (project == .Application && reads_source_paths(ctx)) { ctx.note_source_paths_at_run_time(); }
        return makes_registries;
    }
}

pub fn reads_source_paths(ctx: *const ProjectContext): bool {
    for (file of ctx.compiled_files) {
        const meta = ctx.file_meta(file);
        if (!meta.has_source_path) continue;
        if (meta.mentions_resolve_filename) return true;
        for (ib of meta.ident_bindings) {
            switch (ib.binding) {
                .CommonJs => |v| {
                    if ((v == .Filename || v == .Dirname) && !meta.is_dead_expr(ib.expr)) { return true; }
                },
                else => {},
            }
        }
        for (site of meta.import_sites) {
            switch (site.kind) {
                .RequireResolve => |call| { if (!meta.is_dead_expr(call)) return true; },
                else => {},
            }
        }
    }
    return false;
}

pub fn may_fail_where_loaded(project: ProjectId, runs_tests: bool, meta: FileMeta): bool {
    return project == .Application
        && (runs_tests || meta.is_found_by_computed_names_alone || meta.is_module_form);
}

pub fn find_files_to_lower(
    allocator: std.mem.Allocator,
    ctx: *const ProjectContext,
    project: ProjectId,
    runs_tests: bool,
    roles: *const RoleDecision,
): (std.array_list.Managed(FileId))! {
    let result = std.array_list.Managed(FileId).init(allocator);
    errdefer result.deinit();
    for (file of ctx.compiled_files) {
        const meta = ctx.file_meta(file);
        const may_fail = may_fail_where_loaded(project, runs_tests, meta)
            || meta.origin == .EvaluatedText;
        if (!roles.has_early_error(file) || may_fail) { result.append(file)?; }
    }
    return result;
}

pub fn find_first_reported_early_errors(
    allocator: std.mem.Allocator,
    roles: *const RoleDecision,
): (std.array_list.Managed(FileEarlyError))! {
    let first = std.array_list.Managed(FileEarlyError).init(allocator);
    errdefer first.deinit();
    let at: u32 = 0;
    for (it of roles.diagnostics.items) {
        if (it.diagnostic.class == .EarlyError) {
            if (file := it.diagnostic.file) {
                first.append(FileEarlyError{ .file = file, .diag_index = at })?;
            }
        }
        at += 1;
    }
    // Sort by (file, diag_index) and dedup by file.
    let i: usize = 1;
    while (i < first.items.len) : (i += 1) {
        const key = first.items[i];
        let j: usize = i;
        while (j > 0
            && (first.items[j - 1].file > key.file
                || (first.items[j - 1].file == key.file && first.items[j - 1].diag_index > key.diag_index)))
        {
            first.items[j] = first.items[j - 1];
            j -= 1;
        }
        first.items[j] = key;
    }
    let write_i: usize = 0;
    for (entry of first.items) {
        if (write_i == 0 || first.items[write_i - 1].file != entry.file) {
            first.items[write_i] = entry;
            write_i += 1;
        }
    }
    first.items.len = write_i;
    return first;
}

pub fn find_files_nested_too_deeply(
    allocator: std.mem.Allocator,
    ctx: *const ProjectContext,
    roles: *const RoleDecision,
): (std.array_list.Managed(FileId))! {
    let paths = std.AutoHashMap(u64, void).init(allocator);
    defer paths.deinit();
    for (inc of roles.incomplete.items) {
        if (!is_fault_of_compiler(inc)) {
            paths.put(hash_bytes(inc.path), {})?;
        }
    }
    let found = std.array_list.Managed(FileId).init(allocator);
    errdefer found.deinit();
    if (paths.count() == 0) return found;
    for (file of ctx.compiled_files) {
        if (paths.contains(hash_bytes(ctx.file_meta(file).file_name))) { found.append(file)?; }
    }
    sort_file_ids(found.items);
    return found;
}

pub fn collect_file_inputs(
    allocator: std.mem.Allocator,
    ctx: *const ProjectContext,
): (std.array_list.Managed(FileInputs?))! {
    let inputs = std.array_list.Managed(FileInputs?).init(allocator);
    errdefer inputs.deinit();
    inputs.appendNTimes(null, ctx.files.len)?;
    for (file of ctx.compiled_files) {
        const meta = ctx.file_meta(file);
        if (lk := meta.lowering_kind) {
            inputs.items[file] = FileInputs{
                .file = file,
                .source = lk,
                .makes_registries = meta.makes_registries,
                .mentions_evaluator = meta.mentions_evaluator,
                .loads_unknown_modules = meta.loads_unknown_modules,
            };
        }
    }
    return inputs;
}

pub fn roles_for_lowering(
    allocator: std.mem.Allocator,
    roles: []const FileRole,
    compiled_files: []const FileId,
    erases_types: bool,
): (std.array_list.Managed(FileRole))! {
    let erased = std.array_list.Managed(FileRole).init(allocator);
    errdefer erased.deinit();
    erased.appendSlice(roles)?;
    if (!erases_types) return erased;
    for (file of compiled_files) {
        if (file < erased.items.len && erased.items[file] == .Checked) { erased.items[file] = .Inferred; }
    }
    return erased;
}

pub fn drop_reports_on_unloadable_modules(ctx: *const ProjectContext, checked: *CheckedProgram)! {
    let lowered_unloadable = std.AutoHashMap(FileId, void).init(checked.diagnostics.allocator);
    defer lowered_unloadable.deinit();
    let paths = std.AutoHashMap(u64, void).init(checked.diagnostics.allocator);
    defer paths.deinit();

    for (entry of checked.lowered.items) {
        if (entry.unit != null && ctx.file_meta(entry.file).is_unloadable) {
            lowered_unloadable.put(entry.file, {})?;
            paths.put(hash_bytes(ctx.file_meta(entry.file).file_name), {})?;
        }
    }
    if (paths.count() == 0) return;

    let write_i: usize = 0;
    for (reported of checked.diagnostics.items) {
        let keep = true;
        if (f := reported.diagnostic.file) {
            keep = !lowered_unloadable.contains(f);
        } else { keep = !paths.contains(hash_bytes(reported.diagnostic.path)); }
        if (keep) {
            checked.diagnostics.items[write_i] = reported;
            write_i += 1;
        }
    }
    checked.diagnostics.items.len = write_i;
}

pub fn warn_of_type_errors_where(diagnostics: []BuildDiagnostic, ctx: *const ProjectContext) {
    for (*reported of diagnostics) {
        if (reported.effect == .StopsBuild && reported.diagnostic.class != .EarlyError) {
            if (file := reported.diagnostic.file) {
                if (ctx.file_meta(file).is_found_by_computed_names_alone) { reported.effect = .Warns; }
            }
        }
    }
}

pub fn thrown_at_load(unit: *const (LoweredUnit?)): ([]const u8)? {
    if (unit.* == null) return null;
    if (unit.*.?.thrown_at_load == null) return null;
    return unit.*.?.thrown_at_load.?.items;
}

pub fn drop_errors_of_modules_that_throw(ctx: *const ProjectContext, roles: *RoleDecision, checked: *CheckedProgram)! {
    let throwing = std.array_list.Managed(FileId).init(checked.diagnostics.allocator);
    defer throwing.deinit();
    for (entry of checked.lowered.items) {
        if (thrown_at_load(&entry.unit) != null) { throwing.append(entry.file)?; }
    }
    if (throwing.items.len == 0) return;
    sort_file_ids(throwing.items);

    filter_diagnostics_not_throwing(&roles.diagnostics, throwing.items);
    filter_diagnostics_not_throwing(&checked.diagnostics, throwing.items);

    let paths = std.AutoHashMap(u64, void).init(checked.diagnostics.allocator);
    defer paths.deinit();
    for (file of throwing.items) {
        paths.put(hash_bytes(ctx.file_meta(file).file_name), {})?;
    }
    filter_incomplete_not_throwing(&roles.incomplete, &paths);
    filter_incomplete_not_throwing(&checked.incomplete, &paths);
}

fn filter_diagnostics_not_throwing(
    list: *std.array_list.Managed(BuildDiagnostic),
    throwing: []const FileId,
) {
    let write_i: usize = 0;
    for (reported of list.items) {
        let drop = false;
        if (reported.effect == .StopsBuild) {
            if (f := reported.diagnostic.file) { drop = binary_search_file_id(throwing, f); }
        }
        if (!drop) {
            list.items[write_i] = reported;
            write_i += 1;
        }
    }
    list.items.len = write_i;
}

fn filter_incomplete_not_throwing(
    list: *std.array_list.Managed(Incomplete),
    paths: *const std.AutoHashMap(u64, void),
) {
    let write_i: usize = 0;
    for (inc of list.items) {
        const keep = !paths.contains(hash_bytes(inc.path)) || is_fault_of_compiler(inc);
        if (keep) {
            list.items[write_i] = inc;
            write_i += 1;
        }
    }
    list.items.len = write_i;
}

pub fn is_fault_of_compiler(file: Incomplete): bool {
    return switch (file.because) {
        .InternalFault => true,
        .NestedTooDeeply, .OutOfStack => false,
    };
}

pub fn incomplete_record_of(meta: FileMeta): Incomplete {
    return Incomplete{
        .path = meta.file_name,
        .because = if (meta.ran_out_of_stack)
            IncompleteBecause{ .NestedTooDeeply = null }
        else
            IncompleteBecause{ .OutOfStack = meta.deepest_nesting },
    };
}

pub fn is_well_formed(meta: FileMeta): bool {
    for (diag of meta.hir_diagnostics) { if (diag.kind == .Syntax) return false; }
    return !meta.ran_out_of_stack && !meta.has_missing_class_symbol;
}

pub fn with_position(sentence: *std.array_list.Managed(u8), line: u32, column: u32)! {
    let buf: [48]u8 = undefined;
    const formatted = std.fmt.bufPrint(buf[0..], " ({d}:{d})", .{ line, column }) catch return;
    sentence.appendSlice(formatted)?;
}

pub fn finish_lowered_file(project: ProjectId, lowered: *LoweredFile): LoweredUnit {
    let functions_lowered: u64 = 0;
    let values_lowered: u64 = 0;
    for (func of lowered.fragment.functions.items) {
        if (func.role != .Signature) {
            functions_lowered += 1;
            values_lowered += func.value_count;
        }
    }
    const link_unit = LinkUnit.init(project, lowered.fragment.file, functions_lowered, values_lowered);
    const alloc = lowered.written_function_names.allocator;
    const diags = lowered.diagnostics;
    lowered.diagnostics = DiagnosticBuffer.init(alloc);
    const names = lowered.written_function_names;
    lowered.written_function_names = std.array_list.Managed(u8).init(alloc);
    return LoweredUnit{
        .unit = link_unit,
        .diagnostics = diags,
        .queries = lowered.queries,
        .functions_lowered = functions_lowered,
        .values_lowered = values_lowered,
        .known_helpers = lowered.known_helpers,
        .function_sources_reparsed = lowered.function_sources_reparsed,
        .written_function_names = names,
        .thrown_at_load = null,
    };
}

fn is_repeated_name_code(code: u32): bool {
    for (c of REPEATED_NAME_CODES) { if (c == code) return true; }
    return false;
}

fn is_diagnostic_asked(
    it: BuildDiagnostic,
    ctx: *const ProjectContext,
    brings_declarations: bool,
    type_errors_warn: bool,
): bool {
    const is_about_types = switch (it.diagnostic.class) {
        .Semantic, .MissingDeclaration, .Style => true,
        .TypeScriptGrammar => is_repeated_name_code(it.diagnostic.code),
        .EarlyError, .Other => false,
    };
    if (!is_about_types) return false;
    if (it.effect != .StopsBuild && it.effect != .Warns) return false;
    if (it.diagnostic.path.len == 0) return false;
    if (brings_declarations) return true;
    if (it.effect == .StopsBuild && !type_errors_warn) return true;
    if (is_repeated_name_code(it.diagnostic.code)) return true;
    if (f := it.diagnostic.file) { return ctx.file_meta(f).script_for_project; }
    return false;
}

fn says_that_name_is_not_found(code: u32): bool { return code == 2304 || code == 2552 || code == 2580 || code == 2584; }

fn place_of(d: DiagnosticEntry): PlaceKey {
    return PlaceKey{
        .path_hash = hash_bytes(d.path),
        .start = d.start,
        .is_about_name = says_that_name_is_not_found(d.code),
        .is_style = d.class == .Style,
    };
}

fn is_diagnostic_held(span_lists: []const PathSpanList, path_hash: u64, start: u32, end: u32): bool {
    for (sl of span_lists) {
        if (sl.path_hash != path_hash) continue;
        let until: usize = 0;
        while (until < sl.spans.items.len && sl.spans.items[until].start <= start) : (until += 1) {}
        return until > 0 && end <= sl.spans.items[until - 1].end;
    }
    return false;
}

fn is_position_unchecked(ranges: []const UncheckedRange, file: FileId, pos: u32): bool {
    for (r of ranges) { if (r.file == file && pos >= r.start && pos < r.end) return true; }
    return false;
}

fn format_with_line_col(
    allocator: std.mem.Allocator,
    message: []const u8,
    text: []const u8,
    offset: u32,
): (std.array_list.Managed(u8))! {
    let line: u32 = 1;
    let col: u32 = 1;
    const limit: usize = if (offset < text.len) offset else text.len;
    let i: usize = 0;
    while (i < limit) : (i += 1) {
        if (text[i] == '\n') {
            line += 1;
            col = 1;
        } else { col += 1; }
    }
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    out.appendSlice(message)?;
    with_position(&out, line, col)?;
    return out;
}

fn split_first_line(text: []const u8): []const u8 {
    let i: usize = 0;
    while (i < text.len) : (i += 1) { if (text[i] == '\n') return text[0..i]; }
    return text;
}

fn hash_bytes(bytes: []const u8): u64 {
    let h: u64 = 0xcbf29ce484222325;
    for (b of bytes) {
        h ^= b;
        h *%= 0x100000001b3;
    }
    return h;
}

fn sort_file_ids(slice: []FileId) {
    const empty_ctx: void = undefined;
    std.mem.sort(FileId, slice, empty_ctx, std.sort.asc(FileId));
}

fn sort_span_ends(slice: []SpanEnd) {
    let i: usize = 1;
    while (i < slice.len) : (i += 1) {
        const key = slice[i];
        let j: usize = i;
        while (j > 0 && slice[j - 1].start > key.start) {
            slice[j] = slice[j - 1];
            j -= 1;
        }
        slice[j] = key;
    }
}

fn binary_search_file_id(slice: []const FileId, target: FileId): bool {
    let low: usize = 0;
    let high: usize = slice.len;
    while (low < high) {
        const mid = low + (high - low) / 2;
        const val = slice[mid];
        if (val == target) return true;
        if (val < target) {
            low = mid + 1;
        } else { high = mid; }
    }
    return false;
}
