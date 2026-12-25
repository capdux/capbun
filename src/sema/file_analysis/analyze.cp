// Source: bun-v1.5.0 src/sema/file_analysis/analyze.rs | Eco: standalone
//! File analysis orchestration: bind, fold, import scan, module format decision, and re-analysis.

pub type InternerPtr = *!?;
pub type ArenaPtr = *!?;
pub type FoldError = u32;
pub type SpanSlice = []const u32;

pub enum FileKind: u8 { Js, Ts, Json, Declaration }
pub enum Strictness: u8 { Sloppy, BySyntax, Strict }
pub enum ModuleFormat: u8 { CommonJs, Esm }
pub enum DeclaredModuleType: u8 { Unknown, CommonJs, Module }
pub enum EsmSyntax: u8 { None, ImportExport, TopLevelAwait }
pub enum AnalyzedAgainFrom: u8 { Folding, ImportScan }
pub enum FileStep: u8 { Bind, Fold, FindImportSites }

pub struct StepGuard {
    ctx: *!? = null, on_end: (*const fn (*!?, FileStep) void)? = null, step: FileStep = .Bind,
    static fn count(ctx: *!?, on_start: (*const fn (*!?, FileStep) void)?, on_end: (*const fn (*!?, FileStep) void)?, step: FileStep): StepGuard {
        if (cb := on_start) cb(ctx, step);
        return StepGuard{ ctx: ctx, on_end: on_end, step: step };
    }
    ~init() { if (cb := _.on_end) cb(_.ctx, _.step); }
}

pub struct FormatMap {
    unknown_fmt: ModuleFormat = .CommonJs, cjs_fmt: ModuleFormat = .CommonJs, esm_fmt: ModuleFormat = .Esm,
    fn get(declared: DeclaredModuleType): ModuleFormat {
        return switch (declared) { .Unknown => _.unknown_fmt, .CommonJs => _.cjs_fmt, .Module => _.esm_fmt };
    }
}

pub struct FormatDecision { formats: FormatMap = FormatMap{}, format_err: FoldError? = null }
pub struct FoldDecisions {
    hash: u64 = 0, minify_hash: u64 = 0, specifier_hash: u64 = 0,
    fn as_folded_under_minify_syntax(): FoldDecisions { return FoldDecisions{ hash: _.minify_hash, minify_hash: _.minify_hash, specifier_hash: _.specifier_hash }; }
    fn has_same_code_and_specifiers(other: FoldDecisions): bool { return _.hash == other.hash && _.specifier_hash == other.specifier_hash; }
}

pub struct BindOptions { has_runtime: bool = true, flags: u32 = 0 }
pub struct FileInputs { declared_module_type: DeclaredModuleType = .Unknown, ctx: *!? = null }
pub struct FoldInputs {
    names_in_place_flag: bool = false, ctx: *!? = null,
    fn names_in_place(): bool { return _.names_in_place_flag; }
}

pub struct HirFile {
    kind: FileKind = .Js, strictness: Strictness = .Sloppy, sloppy_functions: bool = false,
    esm_syntax: EsmSyntax = .None, syntax_format: ModuleFormat? = null, ctx: *!? = null,
    fn reset_strict(*_) { _.strictness = .Sloppy; }
    fn set_strict(*_) { _.strictness = .Strict; }
    fn makes_sloppy_functions(): bool { return _.sloppy_functions; }
}

pub struct BoundRuntime {
    goal: ModuleFormat? = null, goal_sloppy: bool = false, sloppy_dependent: bool = false,
    fn set_module_goal(*_, fmt: ModuleFormat, sloppy: bool) { _.goal = fmt; _.goal_sloppy = sloppy; }
    fn reset_module_goal(*_) { _.goal = null; _.goal_sloppy = false; }
    fn depends_on_sloppy_mode(): bool { return _.sloppy_dependent; }
}

pub struct Bound {
    ran_out_of_stack: bool = false, runtime: BoundRuntime = BoundRuntime{},
    macro_symbol_count: u32 = 0, ctx: *!? = null, drop_fn: (*const fn (*!?) void)? = null,
    ~init() { if (cb := _.drop_fn) cb(_.ctx); }
}

pub struct FoldResult {
    decisions: FoldDecisions = FoldDecisions{}, errors: []const FoldError = [],
    strings_over_limit: u32 = 0, asks_for_main_module: bool = false, imported_names: SpanSlice = [],
}

pub struct ImportScan {
    sites: SpanSlice = [], alternatives: SpanSlice = [], paths_from_own_directory: SpanSlice = [],
    answers_of_resolvers: SpanSlice = [], names_of_workers: SpanSlice = [], paths_of_changed_files: SpanSlice = [],
    module_relative_reads: SpanSlice = [], module_relative_patterns: SpanSlice = [], reads_ruled_out: SpanSlice = [],
    patterns_ruled_out: SpanSlice = [], caller_relative_reads: SpanSlice = [], unknown_path_reads: SpanSlice = [],
    path_queries: SpanSlice = [], path_listings: SpanSlice = [], folders_entered: SpanSlice = [],
    reads_below_working_folder: SpanSlice = [], named_paths: SpanSlice = [], kept_paths: SpanSlice = [],
    paths_created: SpanSlice = [], web_assembly_names: SpanSlice = [], reading_functions: SpanSlice = [],
    own_folder_arguments: SpanSlice = [], known_load_names: SpanSlice = [], own_url_arguments: SpanSlice = [],
    exported_file_changers: SpanSlice = [], other_file_queries: SpanSlice = [], data_file_queries: SpanSlice = [],
    own_path_queries: SpanSlice = [], own_export_queries: SpanSlice = [], names_from_data_files: SpanSlice = [],
    names_resolved_from_listed_folders: SpanSlice = [], options_of_resolves_with_unread_folders: SpanSlice = [],
    keys_stored_in_caches: SpanSlice = [], jsx_imports: SpanSlice = [], unused_import_symbols: SpanSlice = [],
    imports_used_only_in_dead_code: SpanSlice = [], imports_used_without_a_read: SpanSlice = [],
    pending_macro_calls: SpanSlice = [], errors: []const FoldError = [], requires_of_other_files: SpanSlice = [],
    paths_given_to_create_require: SpanSlice = [], sites_by_kind: SpanSlice = [], first_call_site: u32? = null,
}

pub struct FileAnalysis {
    decisions: FoldDecisions = FoldDecisions{}, module_format: ModuleFormat = .CommonJs,
    module_formats: FormatMap = FormatMap{}, has_esm_syntax: bool = false,
    import_sites: SpanSlice = [], alternatives: SpanSlice = [], paths_from_own_directory: SpanSlice = [],
    answers_of_resolvers: SpanSlice = [], names_of_workers: SpanSlice = [], paths_of_changed_files: SpanSlice = [],
    module_relative_reads: SpanSlice = [], module_relative_patterns: SpanSlice = [], reads_ruled_out: SpanSlice = [],
    patterns_ruled_out: SpanSlice = [], caller_relative_reads: SpanSlice = [], unknown_path_reads: SpanSlice = [],
    path_queries: SpanSlice = [], path_listings: SpanSlice = [], folders_entered: SpanSlice = [],
    reads_below_working_folder: SpanSlice = [], named_paths: SpanSlice = [], kept_paths: SpanSlice = [],
    paths_created: SpanSlice = [], web_assembly_names: SpanSlice = [], reading_functions: SpanSlice = [],
    own_folder_arguments: SpanSlice = [], known_load_names: SpanSlice = [], own_url_arguments: SpanSlice = [],
    exported_file_changers: SpanSlice = [], other_file_queries: SpanSlice = [], data_file_queries: SpanSlice = [],
    own_path_queries: SpanSlice = [], own_export_queries: SpanSlice = [], names_from_data_files: SpanSlice = [],
    names_resolved_from_listed_folders: SpanSlice = [], options_of_resolves_with_unread_folders: SpanSlice = [],
    keys_stored_in_caches: SpanSlice = [], jsx_imports: SpanSlice = [], unused_import_symbols: SpanSlice = [],
    imports_used_only_in_dead_code: SpanSlice = [], imports_used_without_a_read: SpanSlice = [],
    pending_macro_calls: SpanSlice = [], has_live_top_level_await: bool = false,
    errors: []const FoldError = [], fold_error_count: u32 = 0, strings_over_limit: u32 = 0,
    asks_for_main_module: bool = false, imported_names: SpanSlice = [], requires_of_other_files: SpanSlice = [],
    paths_given_to_create_require: SpanSlice = [], sites_by_kind: SpanSlice = [], first_call_site: u32? = null,
    constant_file_names: bool = true,

    fn names_every_file_by_a_constant(): bool { return _.constant_file_names; }
}

pub struct AnalyzedAgain { analysis: FileAnalysis, has_same_import_sites: bool }
pub struct RunResult { bound: Bound, analysis: FileAnalysis }

pub struct TreeChanges {
    ctx: *!? = null,
    change_bound_fn: *const fn (*!?, *HirFile!, *const Bound!) bool,
    change_folded_fn: *const fn (*!?, *HirFile!, *const Bound!, FoldDecisions) bool,

    fn change_bound_tree(*_, hir: *HirFile, bound: Bound): bool {
        return unsafe { _.change_bound_fn(_.ctx, &hir, &bound) };
    }
    fn change_folded_tree(*_, hir: *HirFile, bound: Bound, decisions: FoldDecisions): bool {
        return unsafe { _.change_folded_fn(_.ctx, &hir, &bound, decisions) };
    }
}

pub struct AnalyzeHost {
    ctx: *!? = null,
    step_start_fn: (*const fn (*!?, FileStep) void)? = null,
    step_end_fn: (*const fn (*!?, FileStep) void)? = null,
    bind_fn: *const fn (*!?, *HirFile!, BindOptions, bool, InternerPtr, ArenaPtr) Bound,
    fold_fn: *const fn (*!?, *const HirFile!, *const Bound!, FoldInputs, FileInputs, InternerPtr, ArenaPtr) FoldResult,
    scan_fn: *const fn (*!?, *const HirFile!, *const Bound!, FoldDecisions, FoldInputs, FileInputs, InternerPtr, ArenaPtr) ImportScan,
    decide_fn: *const fn (*!?, *const HirFile!, *const Bound!, FoldDecisions, ImportScan) FormatDecision,
    live_tla_fn: *const fn (*!?, *const HirFile!, FoldDecisions) bool,
    alloc_errors_fn: *const fn (ArenaPtr, []const FoldError, []const FoldError, FoldError?) []const FoldError,
}

pub fn bind(host: AnalyzeHost, hir: *HirFile, options: BindOptions, inputs: FoldInputs, atoms: InternerPtr, mem_arena: ArenaPtr): Bound {
    std.debug.assert(options.has_runtime);
    std.debug.assert(hir.kind != .Json && hir.kind != .Declaration);
    hir.reset_strict();
    const step = StepGuard.count(host.ctx, host.step_start_fn, host.step_end_fn, .Bind);
    * = step;
    return unsafe { host.bind_fn(host.ctx, &hir, options, inputs.names_in_place(), atoms, mem_arena) };
}

pub fn run(host: AnalyzeHost, hir: *HirFile, options: BindOptions, inputs: FoldInputs, file: FileInputs, atoms: InternerPtr, mem_arena: ArenaPtr, changes_opt: TreeChanges?): RunResult {
    const names_in_place = inputs.names_in_place();
    let bound = bind(host, hir, options, inputs, atoms, mem_arena);
    let analysis = FileAnalysis{};
    if (!bound.ran_out_of_stack) {
        let known_format: ModuleFormat? = null;
        if (fmt := hir.syntax_format) {
            if (fmt == .CommonJs || hir.strictness == .BySyntax) known_format = fmt;
        }
        let active_changes: TreeChanges? = if (bound.macro_symbol_count == 0) changes_opt else null;
        if (known_format != null && active_changes != null) {
            let chg = active_changes.?;
            const fmt = known_format.?;
            while (true) {
                bound.runtime.set_module_goal(fmt, hir.makes_sloppy_functions());
                if (!chg.change_bound_tree(hir, bound)) break;
                bound.~init();
                bound = bind(host, hir, options, inputs, atoms, mem_arena);
                if (bound.ran_out_of_stack) break;
            }
            if (!bound.ran_out_of_stack) bound.runtime.reset_module_goal();
            active_changes = chg;
        }
        if (!bound.ran_out_of_stack) {
            let folded = fold_bound_file(host, hir, bound, inputs, file, atoms, mem_arena);
            if (known_format != null && active_changes != null) {
                let chg = active_changes.?;
                const fmt = known_format.?;
                while (true) {
                    bound.runtime.set_module_goal(fmt, hir.makes_sloppy_functions());
                    if (!chg.change_folded_tree(hir, bound, folded.decisions)) break;
                    bound.~init();
                    bound = bind(host, hir, options, inputs, atoms, mem_arena);
                    if (bound.ran_out_of_stack) break;
                    folded = fold_bound_file(host, hir, bound, inputs, file, atoms, mem_arena);
                }
                if (!bound.ran_out_of_stack) bound.runtime.reset_module_goal();
            }
            if (!bound.ran_out_of_stack) {
                let scan = scan_folded_file(host, hir, bound, inputs, file, folded, atoms, mem_arena);
                const decision = decide_format(host, hir, bound, folded, scan);
                const fmt = decision.formats.get(file.declared_module_type);
                const has_sloppy_functions = hir.makes_sloppy_functions();
                if (fmt == .Esm && hir.strictness != .BySyntax) {
                    hir.set_strict();
                    if (has_sloppy_functions || bound.runtime.depends_on_sloppy_mode()) {
                        bound.~init();
                        const step = StepGuard.count(host.ctx, host.step_start_fn, host.step_end_fn, .Bind);
                        bound = unsafe { host.bind_fn(host.ctx, &hir, options, names_in_place, atoms, mem_arena) };
                        drop(step);
                        if (!bound.ran_out_of_stack) {
                            folded = fold_bound_file(host, hir, bound, inputs, file, atoms, mem_arena);
                            scan = scan_folded_file(host, hir, bound, inputs, file, folded, atoms, mem_arena);
                        }
                    }
                }
                if (!bound.ran_out_of_stack) {
                    bound.runtime.set_module_goal(fmt, has_sloppy_functions);
                    analysis = create_analysis(host, hir, folded, scan, decision, file, mem_arena);
                }
            }
        }
    }
    return RunResult{ bound: move bound, analysis: analysis };
}

pub fn run_again(host: AnalyzeHost, hir: HirFile, bound: Bound, inputs: FoldInputs, file: FileInputs, previous: FileAnalysis, stage: AnalyzedAgainFrom, atoms: InternerPtr, mem_arena: ArenaPtr): AnalyzedAgain? {
    const prev_fold_len: usize = @min(@as(usize, previous.fold_error_count), previous.errors.len);
    const folded = switch (stage) {
        .Folding => fold_bound_file(host, hir, bound, inputs, file, atoms, mem_arena),
        .ImportScan => FoldResult{
            decisions: previous.decisions,
            errors: previous.errors[0..prev_fold_len],
            strings_over_limit: previous.strings_over_limit,
            asks_for_main_module: previous.asks_for_main_module,
            imported_names: previous.imported_names,
        },
    };
    const has_same_import_sites = stage == .Folding
        && previous.errors.len == 0
        && folded.errors.len == 0
        && previous.pending_macro_calls.len == 0
        && previous.names_every_file_by_a_constant()
        && folded.decisions.has_same_code_and_specifiers(previous.decisions);
    if (has_same_import_sites) {
        let analysis = previous;
        analysis.decisions = folded.decisions;
        analysis.strings_over_limit = folded.strings_over_limit;
        analysis.imported_names = folded.imported_names;
        return AnalyzedAgain{ analysis: analysis, has_same_import_sites: true };
    }
    const scan = scan_folded_file(host, hir, bound, inputs, file, folded, atoms, mem_arena);
    const decision = decide_format(host, hir, bound, folded, scan);
    const is_same_tree = decision.formats.get(file.declared_module_type) == previous.module_format
        && scan.pending_macro_calls.len == 0;
    if (!is_same_tree) return null;
    return AnalyzedAgain{
        analysis: create_analysis(host, hir, folded, scan, decision, file, mem_arena),
        has_same_import_sites: false,
    };
}

fn decide_format(host: AnalyzeHost, hir: HirFile, bound: Bound, folded: FoldResult, scan: ImportScan): FormatDecision {
    const decisions_of_bun_run = folded.decisions.as_folded_under_minify_syntax();
    const decision = unsafe { host.decide_fn(host.ctx, &hir, &bound, decisions_of_bun_run, scan) };
    if (decision.format_err != null) {
        return unsafe { host.decide_fn(host.ctx, &hir, &bound, folded.decisions, scan) };
    }
    return decision;
}

fn create_analysis(host: AnalyzeHost, hir: HirFile, folded: FoldResult, scan: ImportScan, decision: FormatDecision, file: FileInputs, mem_arena: ArenaPtr): FileAnalysis {
    const minified = folded.decisions.as_folded_under_minify_syntax();
    return FileAnalysis{
        decisions: folded.decisions, module_format: decision.formats.get(file.declared_module_type),
        module_formats: decision.formats, has_esm_syntax: hir.esm_syntax != .None,
        import_sites: scan.sites, alternatives: scan.alternatives,
        paths_from_own_directory: scan.paths_from_own_directory, answers_of_resolvers: scan.answers_of_resolvers,
        names_of_workers: scan.names_of_workers, paths_of_changed_files: scan.paths_of_changed_files,
        module_relative_reads: scan.module_relative_reads, module_relative_patterns: scan.module_relative_patterns,
        reads_ruled_out: scan.reads_ruled_out, patterns_ruled_out: scan.patterns_ruled_out,
        caller_relative_reads: scan.caller_relative_reads, unknown_path_reads: scan.unknown_path_reads,
        path_queries: scan.path_queries, path_listings: scan.path_listings, folders_entered: scan.folders_entered,
        reads_below_working_folder: scan.reads_below_working_folder, named_paths: scan.named_paths,
        kept_paths: scan.kept_paths, paths_created: scan.paths_created, web_assembly_names: scan.web_assembly_names,
        reading_functions: scan.reading_functions, own_folder_arguments: scan.own_folder_arguments,
        known_load_names: scan.known_load_names, own_url_arguments: scan.own_url_arguments,
        exported_file_changers: scan.exported_file_changers, other_file_queries: scan.other_file_queries,
        data_file_queries: scan.data_file_queries, own_path_queries: scan.own_path_queries,
        own_export_queries: scan.own_export_queries, names_from_data_files: scan.names_from_data_files,
        names_resolved_from_listed_folders: scan.names_resolved_from_listed_folders,
        options_of_resolves_with_unread_folders: scan.options_of_resolves_with_unread_folders,
        keys_stored_in_caches: scan.keys_stored_in_caches, jsx_imports: scan.jsx_imports,
        unused_import_symbols: scan.unused_import_symbols,
        imports_used_only_in_dead_code: scan.imports_used_only_in_dead_code,
        imports_used_without_a_read: scan.imports_used_without_a_read,
        pending_macro_calls: scan.pending_macro_calls,
        has_live_top_level_await: unsafe { host.live_tla_fn(host.ctx, &hir, minified) },
        errors: join_errors(host, folded.errors, scan.errors, decision.format_err, mem_arena),
        fold_error_count: @intCast(folded.errors.len), strings_over_limit: folded.strings_over_limit,
        asks_for_main_module: folded.asks_for_main_module, imported_names: folded.imported_names,
        requires_of_other_files: scan.requires_of_other_files,
        paths_given_to_create_require: scan.paths_given_to_create_require,
        sites_by_kind: scan.sites_by_kind, first_call_site: scan.first_call_site,
    };
}

fn fold_bound_file(host: AnalyzeHost, hir: HirFile, bound: Bound, inputs: FoldInputs, file: FileInputs, atoms: InternerPtr, mem_arena: ArenaPtr): FoldResult {
    const step = StepGuard.count(host.ctx, host.step_start_fn, host.step_end_fn, .Fold);
    * = step;
    return unsafe { host.fold_fn(host.ctx, &hir, &bound, inputs, file, atoms, mem_arena) };
}

fn scan_folded_file(host: AnalyzeHost, hir: HirFile, bound: Bound, inputs: FoldInputs, file: FileInputs, folded: FoldResult, atoms: InternerPtr, mem_arena: ArenaPtr): ImportScan {
    const step = StepGuard.count(host.ctx, host.step_start_fn, host.step_end_fn, .FindImportSites);
    * = step;
    return unsafe { host.scan_fn(host.ctx, &hir, &bound, folded.decisions, inputs, file, atoms, mem_arena) };
}

fn join_errors(host: AnalyzeHost, fold_errors: []const FoldError, scan_errors: []const FoldError, format_err: FoldError?, mem_arena: ArenaPtr): []const FoldError {
    if (scan_errors.len == 0 && format_err == null) return fold_errors;
    return host.alloc_errors_fn(mem_arena, fold_errors, scan_errors, format_err);
}
