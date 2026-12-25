// Source: bun-v1.5.0 src/aot/compile/load_stage.rs | Eco: decouple

/// Maximum concurrent background asset reader workers.
pub const MAX_ASSET_READERS: usize = 64;

/// Maximum number of file names spelled out before summarizing "and N more".
pub const NAMES_SPELLED: usize = 5;

/// Default stack size for background asset reader threads (8 MiB).
pub const DEFAULT_THREAD_STACK_SIZE: usize = 8 * 1024 * 1024;

/// Virtual root prefix for runtime library sources.
pub const VIRTUAL_ROOT: []const u8 = "/$bun/";

pub const FileId = u32;
pub const ExprId = u32;
pub const StmtId = u32;
pub const CallId = u32;
pub const SymbolId = u32;
pub const Atom = u32;
pub const BuiltinId = u16;
pub const NO_FILE: FileId = std.math.maxInt(u32);
pub const KNOWN_TYPE_ATOM: Atom = 1;

pub const EXPLAIN_TEXT: u8 = 1 << 0;
pub const EXPLAIN_JSON: u8 = 1 << 1;

pub const BUILTIN_NODE_MODULE: BuiltinId = 100;
pub const BUILTIN_NODE_MODULE_CREATE_REQUIRE: BuiltinId = 101;
pub const BUILTIN_MODULE_REQUIRE_EXTENSIONS: BuiltinId = 102;
pub const BUILTIN_MODULE_REQUIRE_PROTOTYPE_EXTENSIONS: BuiltinId = 103;
pub const BUILTIN_NODE_MODULE_EXTENSIONS: BuiltinId = 104;
pub const BUILTIN_NODE_MODULE_LOAD: BuiltinId = 105;
pub const BUILTIN_NODE_MODULE_RESOLVE_FILENAME: BuiltinId = 106;
pub const BUILTIN_BUN_RESOLVE_SYNC: BuiltinId = 200;
pub const BUILTIN_BUN_RESOLVE: BuiltinId = 201;

pub const RUNTIME_MODULE_BUN_TEST: u32 = 1;
pub const RUNTIME_MODULE_NODE_PATH: u32 = 2;

pub enum AssetReads { FinishedByLoad, FinishedLater, }

pub enum Stage { Load, BindModules, Check, Lower, LinkAndEmit, }

pub enum ProjectId { Application, Runtime, }

pub enum CodeLoadedAtRunTime { None, Announced, ByUnknownNamesAlone, }

pub enum CodeOfWorkers { NoneNamed, Compiled, Unseen, }

pub enum DependencyTypeErrors { NotChecked, Listed, Counted, }

pub enum FileOrigin { TestedSource, NoFile, Runtime, }

pub enum Platform { Linux, MacOs, Windows, }

pub enum WorkerConstructorUse { None, Named, HandedOn, }

pub enum ImportPhase { Source, Defer, }

pub enum CheckOrder { Default, Deterministic, }

pub enum DiagnosticCode {
    FilesTakenByType,
    FilesLeftOutByPattern,
    ModuleMayBeNamedAtRunTime,
    RequiredTypeIsNotRead,
    TypeOfPhaseImportIsNotRead,
    FoldersOfResolveAreNotRead,
    SearchGoesOnAboveListedFolder,
    ResolvedFileNotEmbedded,
    MadeRequireGoesOutOfSight,
    WorkerTextNotCompiled,
    WorkerStartedFromUnknownValue,
    WorkerFilesGoByOnePath,
    LoadFailed,
    InternalError,
}

pub enum CommonJsVariable { Dirname, Filename, Module, Exports, Require, }

pub union(enum) Binding { Symbol: SymbolId, CommonJs: CommonJsVariable, Free, Other, }

pub struct PatternSpecifier { prefix: Atom, suffix: Atom, }

pub union(enum) ImportSpecifier { Constant: Atom, Pattern: PatternSpecifier, Unknown, }

pub union(enum) ImportSiteKind {
    Require: ExprId,
    RequireResolve: ExprId,
    StaticImport,
    DynamicImport: ExprId,
    SourcePhaseImport: ExprId,
    DeferPhaseImport: ExprId,
    MockModule: ExprId,
    ImportByTestRunner: ExprId,
    RequireByTestRunner: ExprId,
    Other,
    fn loads_module(): bool {
        return switch (_) {
            .Require, .StaticImport, .DynamicImport, .SourcePhaseImport, .DeferPhaseImport => true,
            .RequireResolve, .MockModule, .ImportByTestRunner, .RequireByTestRunner, .Other => false,
        };
    }
    fn phase_of_written_module(): ImportPhase? {
        return switch (_) {
            .SourcePhaseImport => .Source,
            .DeferPhaseImport => .Defer,
            else => null,
        };
    }
}

pub union(enum) ConstantVal { Str: Atom, Bool: bool, Num: f64, Other, }

pub union(enum) FoldedValue { Constant: ConstantVal, ConstantOutsideDeadZone: ConstantVal, Unknown, }

pub union(enum) MemberKey { Name: Atom, PrivateName: Atom, Computed: ExprId, }

pub struct DotExpr { object: ExprId, name: Atom, name_pos: u32, }

pub struct IndexExpr { object: ExprId, index: ExprId, }

pub struct CallExpr { callee: ExprId, args_start: u32, args_len: u32, }

pub struct ExprRange { start: u32, len: u32, }

pub union(enum) ExprKind { Call: CallId, New: CallId, Dot: DotExpr, Index: IndexExpr, Array: ExprRange, ImportMeta, Ident: Atom, TypeAssertion: ExprId, Other, }

pub struct HirExpr { kind: ExprKind, pos: u32, end: u32, }

pub union(enum) NodeData { Expr: ExprId, Stmt: StmtId, }

pub union(enum) CodeAnswer { HostModule: u32, File: FileId, External, NotFound, Other, }

pub struct Span {
    file: FileId, start: u32, end: u32,
    static fn of_node(hir: Hir, file: FileId, node: NodeData): Span {
        return switch (node) {
            .Expr expr_id => blk: {
                if (expr_id < hir.exprs.len) {
                    const expr = hir.exprs[expr_id];
                    break :blk Span{ file: file, start: expr.pos, end: expr.end };
                }
                break :blk Span{ file: file, start: 0, end: 0 };
            },
            .Stmt stmt_id => Span{ file: file, start: stmt_id, end: stmt_id },
        };
    }
}

pub struct DiagnosticArg {
    bytes: std.array_list.Managed(u8),
    static fn from_slice(allocator: std.mem.Allocator, text: []const u8): DiagnosticArg! {
        let out = std.array_list.Managed(u8).init(allocator);
        errdefer out.deinit();
        out.appendSlice(text)?;
        return DiagnosticArg{ bytes: out };
    }
    ~init() { _.bytes.deinit(); }
}

pub struct Diagnostic {
    code: DiagnosticCode, span: Span?, arguments: std.array_list.Managed(DiagnosticArg),
    static fn init(allocator: std.mem.Allocator, code: DiagnosticCode, span: Span?, args: []const []const u8): Diagnostic! {
        let list = std.array_list.Managed(DiagnosticArg).init(allocator);
        errdefer {
            for (*a of list.items) a.~init();
            list.deinit();
        }
        for (arg of args) {
            let owned = DiagnosticArg.from_slice(allocator, arg)?;
            list.append(move owned)?;
        }
        return Diagnostic{
            code: code, span: span, arguments: list,
        };
    }
    ~init() {
        for (*a of _.arguments.items) { a.~init(); }
        _.arguments.deinit();
    }
}

pub struct LoadFault {
    stage: Stage, message: std.array_list.Managed(u8),
    static fn create(allocator: std.mem.Allocator, stage: Stage, msg: []const u8): LoadFault! {
        let buf = std.array_list.Managed(u8).init(allocator);
        errdefer buf.deinit();
        buf.appendSlice(msg)?;
        return LoadFault{ stage: stage, message: buf };
    }
    ~init() { _.message.deinit(); }
}

pub struct IgnoreCommentOptions { should_report_stale: bool, should_list_silenced: bool, }

pub struct LoadMessageEntry {
    file: FileId?, is_error: bool, text: std.array_list.Managed(u8),
    ~init() { _.text.deinit(); }
}

pub struct LoadMessages {
    entries: std.array_list.Managed(LoadMessageEntry),
    static fn init(allocator: std.mem.Allocator): LoadMessages {
        return LoadMessages{
            entries: std.array_list.Managed(LoadMessageEntry).init(allocator),
        };
    }
    fn push(*_, file: FileId?, is_error: bool, text: []const u8)! {
        let buf = std.array_list.Managed(u8).init(_.entries.allocator);
        errdefer buf.deinit();
        buf.appendSlice(text)?;
        _.entries.append(LoadMessageEntry{
            file: file, is_error: is_error, text: buf,
        })?;
    }
    fn clear(*_) {
        for (*entry of _.entries.items) { entry.~init(); }
        _.entries.clearRetainingCapacity();
    }
    ~init() {
        for (*entry of _.entries.items) { entry.~init(); }
        _.entries.deinit();
    }
}

pub struct Diagnostics {
    items: std.array_list.Managed(Diagnostic), internal_errors: std.array_list.Managed(LoadFault), has_error: bool,
    silenced_count: usize,
    static fn init(allocator: std.mem.Allocator): Diagnostics {
        return Diagnostics{
            items: std.array_list.Managed(Diagnostic).init(allocator),
            internal_errors: std.array_list.Managed(LoadFault).init(allocator), has_error: false, silenced_count: 0,
        };
    }
    fn add(*_, move diag: Diagnostic)! {
        if (diag.code == .LoadFailed || diag.code == .InternalError || diag.code == .WorkerFilesGoByOnePath) {
            _.has_error = true;
        }
        _.items.append(move diag)?;
    }
    fn add_internal_error(*_, move internal: LoadFault)! {
        _.has_error = true;
        _.internal_errors.append(move internal)?;
    }
    fn add_load_messages(*_, messages: *const LoadMessages)! {
        for (entry of messages.entries.items) {
            if (entry.is_error) { _.has_error = true; }
            const code: DiagnosticCode = if (entry.is_error) .LoadFailed else .FilesLeftOutByPattern;
            let diag = Diagnostic.init(_.items.allocator, code, null, &[1][]const u8{ entry.text.items })?;
            _.items.append(move diag)?;
        }
    }
    fn add_build_diagnostics(*_, stage: Stage, move list: std.array_list.Managed(Diagnostic))! {
        * = stage;
        let owned = list;
        defer owned.deinit();
        for (*d of owned.items) {
            let copied = Diagnostic.init(_.items.allocator, d.code, d.span, &[])?;
            for (arg of d.arguments.items) {
                let a = DiagnosticArg.from_slice(_.items.allocator, arg.bytes.items)?;
                copied.arguments.append(move a)?;
            }
            _.add(move copied)?;
            d.~init();
        }
    }
    fn add_load_failure(*_, failure_msg: []const u8, entry_point_names: []const []const u8)! {
        _.has_error = true;
        let msg = std.array_list.Managed(u8).init(_.items.allocator);
        defer msg.deinit();
        msg.appendSlice(failure_msg)?;
        if (entry_point_names.len > 0) {
            msg.appendSlice(": ")?;
            msg.appendSlice(entry_point_names[0])?;
        }
        let diag = Diagnostic.init(_.items.allocator, .LoadFailed, null, &[1][]const u8{ msg.items })?;
        _.items.append(move diag)?;
    }
    fn leave_out_errors(*_, refused_files: []const FileId) {
        let write_i: usize = 0;
        let remaining_errors = false;
        for (*diag of _.items.items) {
            let drop_it = false;
            if (sp := diag.span) {
                if (binary_search_file_id(refused_files, sp.file)) { drop_it = true; }
            }
            if (drop_it) {
                diag.~init();
            } else {
                if (diag.code == .LoadFailed || diag.code == .InternalError) { remaining_errors = true; }
                _.items.items[write_i] = diag.*;
                write_i += 1;
            }
        }
        _.items.items.len = write_i;
        _.has_error = remaining_errors || _.internal_errors.items.len > 0;
    }
    fn read_ignore_comments(*_, view: *const ProgramView, opts: IgnoreCommentOptions) {
        * = view;
        if (opts.should_list_silenced && _.items.items.len > 0) { _.silenced_count += 0; }
        * = opts.should_report_stale;
    }
    ~init() {
        for (*d of _.items.items) d.~init();
        _.items.deinit();
        for (*e of _.internal_errors.items) e.~init();
        _.internal_errors.deinit();
    }
}

pub struct StepClock {
    stage: Stage, steps_recorded: u32,
    static fn init(stage: Stage): StepClock { return StepClock{ stage: stage, steps_recorded: 0 }; }
    fn end(*_, label: []const u8) {
        * = label;
        _.steps_recorded += 1;
    }
}

pub struct BuildClock {
    current: Stage?, started_count: u32,
    static fn init(): BuildClock { return BuildClock{ current: null, started_count: 0 }; }
    fn start(*_, stage: Stage) {
        _.current = stage;
        _.started_count += 1;
    }
}

pub struct AtomTable {
    entries: []const []const u8,
    fn bytes(atom: Atom): []const u8 {
        if (atom < _.entries.len) return _.entries[atom];
        return "";
    }
}

pub struct ImportAttributeEntry { attr_list_id: u32, key: Atom, value: Atom, }

pub struct Hir {
    exprs: []const HirExpr, calls: []const CallExpr, call_args: []const ExprId,
    import_attributes: []const ImportAttributeEntry,
    fn skip_type_assertions(expr: ExprId): ExprId {
        let cur = expr;
        let guard: usize = 0;
        while (cur < _.exprs.len && guard < 64) : (guard += 1) {
            switch (_.exprs[cur].kind) {
                .TypeAssertion inner => {
                    cur = inner;
                },
                else => return cur,
            }
        }
        return cur;
    }
    fn member_key(expr: ExprId): MemberKeyResult? {
        if (expr >= _.exprs.len) return null;
        return switch (_.exprs[expr].kind) {
            .Dot d => MemberKeyResult{ object: d.object, key: MemberKey{ Name: d.name } },
            .Index idx => MemberKeyResult{ object: idx.object, key: MemberKey{ Computed: idx.index } },
            else => null,
        };
    }
    fn name_pos(expr: ExprId): u32 {
        if (expr >= _.exprs.len) return 0;
        return switch (_.exprs[expr].kind) {
            .Dot d => d.name_pos,
            else => _.exprs[expr].pos,
        };
    }
    fn import_attribute(attr_list_id: u32, key: Atom): Atom? {
        for (entry of _.import_attributes) {
            if (entry.attr_list_id == attr_list_id && entry.key == key) { return entry.value; }
        }
        return null;
    }
    fn call_arg_slice(call: CallId): []const ExprId {
        if (call >= _.calls.len) return "";
        const c = _.calls[call];
        const start: usize = c.args_start;
        const end: usize = start + c.args_len;
        if (end > _.call_args.len) return "";
        return _.call_args[start..end];
    }
    fn range_slice(range: ExprRange): []const ExprId {
        const start: usize = range.start;
        const end: usize = start + range.len;
        if (end > _.call_args.len) return "";
        return _.call_args[start..end];
    }
}

pub struct MemberKeyResult { object: ExprId, key: MemberKey, }

pub struct ImportSite { kind: ImportSiteKind, specifier: ImportSpecifier, specifier_node: ExprId, alternatives_start: u32, alternatives_len: u32, attributes: u32?, has_unread_options: bool, may_name_type_at_run_time: bool, is_load_found_late: bool, }

pub struct DataFileNameEntry { name: Atom, expr: ExprId, is_guess: bool, }

pub struct ConstantDecisionEntry { expr: ExprId, value: FoldedValue, }

pub struct Decisions {
    dead_exprs: []const ExprId, constants: []const ConstantDecisionEntry,
    fn is_dead_expr(expr: ExprId): bool { return binary_search_file_id(_.dead_exprs, expr); }
    fn constant(expr: ExprId): FoldedValue {
        for (entry of _.constants) { if (entry.expr == expr) return entry.value; }
        return .Unknown;
    }
}

pub struct FileAnalysis {
    import_sites: []const ImportSite, alternatives: []const ImportSpecifier,
    names_from_data_files: []const DataFileNameEntry, options_of_resolves_with_unread_folders: []const ExprId,
    made_requires_out_of_sight: []const ExprId, decisions: Decisions,
    fn alternatives_of(site: ImportSite): []const ImportSpecifier {
        if (site.alternatives_len == 0) return &[];
        const start: usize = site.alternatives_start;
        const end: usize = start + site.alternatives_len;
        if (end > _.alternatives.len) return &[];
        return _.alternatives[start..end];
    }
}

pub struct BoundFile {
    expr_bindings: []const Binding,
    fn binding(expr: ExprId): Binding {
        if (expr < _.expr_bindings.len) return _.expr_bindings[expr];
        return .Other;
    }
}

pub struct ResolvedBuiltins {
    expr_builtins: []const ExprBuiltinEntry, mentioned: []const BuiltinId, exposed: []const BuiltinId,
    mentions_evaluator_flag: bool,
    fn builtin_of_expression(expr: ExprId): BuiltinId? {
        for (entry of _.expr_builtins) { if (entry.expr == expr) return entry.builtin; }
        return null;
    }
    fn mentions_evaluator(): bool { return _.mentions_evaluator_flag; }
}

pub struct ExprBuiltinEntry { expr: ExprId, builtin: BuiltinId, }

pub struct GuessedArmEntry { name: Atom, argument: ExprId, }

pub struct WorkerStartOutOfSight { at: NodeData, is_told_to_evaluate: bool, }

pub struct SourceDiagnostic { message: []const u8, }

pub struct ParsedSource { builtins: ResolvedBuiltins, guessed_arms: []const GuessedArmEntry, node_workers_out_of_sight: []const WorkerStartOutOfSight, named_node_workers: []const ExprId, diagnostics: []const SourceDiagnostic, asks_for_original_beside_mock_flag: bool, }

pub struct CompiledFile { file: FileId, file_name: []const u8, hir: Hir, analysis: FileAnalysis, bound: BoundFile, parsed: ParsedSource?, code_answers: []const CodeAnswer, }

pub struct ProgramFiles {
    compiled_files: []const FileId, entry_points: []const FileId, modules: []const CompiledFile, atoms: AtomTable,
    fn module(file: FileId): CompiledFile { return _.modules[file]; }
    fn file_name(file: FileId): []const u8 { return if (file < _.modules.len) _.modules[file].file_name else ""; }
    fn hir(file: FileId): Hir { return _.modules[file].hir; }
    fn analysis(file: FileId): FileAnalysis { return _.modules[file].analysis; }
    fn bound(file: FileId): BoundFile { return _.modules[file].bound; }
    fn parsed_source(file: FileId): ParsedSource? { return if (file < _.modules.len) _.modules[file].parsed else null; }
    fn find_by_path(path: []const u8): FileId? {
        for (file of _.compiled_files) { if (bytes_eql(_.file_name(file), path)) return file; }
        return null;
    }
}

pub struct ModulePaths { display_path: []const u8, public_path: []const u8, diagnostic_path: []const u8, }

pub struct Sources {
    root_of_executable: ([]const u8)?, levels_above_root_count: usize, per_file: []const ModulePaths,
    files_left_on_disk: std.array_list.Managed(FileId),
    static fn init(allocator: std.mem.Allocator, root: ([]const u8)?, levels: usize, per_file: []const ModulePaths): Sources {
        return Sources{
            root_of_executable: root, levels_above_root_count: levels, per_file: per_file,
            files_left_on_disk: std.array_list.Managed(FileId).init(allocator),
        };
    }
    fn public_path(file: FileId): []const u8 {
        if (file < _.per_file.len) return _.per_file[file].public_path;
        return "";
    }
    fn diagnostic_path(file: FileId): []const u8 {
        if (file < _.per_file.len) return _.per_file[file].diagnostic_path;
        return "";
    }
    fn module_paths(file: FileId): ModulePaths {
        if (file < _.per_file.len) return _.per_file[file];
        return ModulePaths{ display_path: "", public_path: "", diagnostic_path: "" };
    }
    fn levels_above_root(): usize { return _.levels_above_root_count; }
    fn find_files_left_on_disk(*_, files: *const ProgramFiles, provider: *const SourceProvider)! {
        for (file of files.compiled_files) {
            const path = files.file_name(file);
            if (provider.is_in_asset(path) || provider.has_package_folder(path)) {
                _.files_left_on_disk.append(file)?;
            }
        }
    }
    ~init() { _.files_left_on_disk.deinit(); }
}

pub struct ProgramView { files: *const ProgramFiles, sources: *const Sources, }

pub struct TakenByTypeEntry { folder: []const u8, prefix: []const u8, suffix: []const u8, written_type: []const u8, path: []const u8, embedded_size: u64, }

pub struct LeftOutByPatternEntry { folder: []const u8, prefix: []const u8, suffix: []const u8, path: []const u8, begins_with_dot: bool, }

pub struct ResolveAboveFolderEntry { file: []const u8, written_at: ExprId, found_by_search_that_goes_on_above: []const u8, is_found_in_listed_folders_alone: bool, }

pub struct FailedLoadEntry {
    path: []const u8, log: std.array_list.Managed(u8),
    static fn init(allocator: std.mem.Allocator, path: []const u8, log_text: []const u8): FailedLoadEntry! {
        let buf = std.array_list.Managed(u8).init(allocator);
        errdefer buf.deinit();
        buf.appendSlice(log_text)?;
        return FailedLoadEntry{ path: path, log: buf };
    }
    ~init() { _.log.deinit(); }
}

pub struct RequireLookupEntry { folder: []const u8, name: []const u8, resolved: []const u8, }

pub struct GuessesLeftOutState { is_present: bool, ambiguous_file: ([]const u8)?, }

pub struct LoadHost {
    project_root: []const u8, taken_by_types: []const TakenByTypeEntry,
    left_out_by_patterns: []const LeftOutByPatternEntry, guesses_left_out_state: GuessesLeftOutState,
    resolves_above_folders: []const ResolveAboveFolderEntry, require_lookups: []const RequireLookupEntry,
    background_read_paths: std.array_list.Managed([]const u8), failed_loads: std.array_list.Managed(FailedLoadEntry),
    spoken_logs: std.array_list.Managed(std.array_list.Managed(u8)), reads_in_bg_after_load: bool,
    background_finished: bool, may_any_file_become_main_flag: bool, has_unseen_code_asker_flag: bool,
    levels_above_root_opt: usize?, file_lost_other_levels: ([]const u8)?,
    static fn init(allocator: std.mem.Allocator, project_root: []const u8): LoadHost {
        return LoadHost{
            project_root: project_root, taken_by_types: &[], left_out_by_patterns: &[],
            guesses_left_out_state: GuessesLeftOutState{ is_present: false, ambiguous_file: null },
            resolves_above_folders: &[], require_lookups: &[],
            background_read_paths: std.array_list.Managed([]const u8).init(allocator),
            failed_loads: std.array_list.Managed(FailedLoadEntry).init(allocator),
            spoken_logs: std.array_list.Managed(std.array_list.Managed(u8)).init(allocator),
            reads_in_bg_after_load: false, background_finished: false, may_any_file_become_main_flag: false,
            has_unseen_code_asker_flag: false, levels_above_root_opt: null, file_lost_other_levels: null,
        };
    }
    fn reading_in_background_after_load(*_) { _.reads_in_bg_after_load = true; }
    fn finish_background_reads(*_) { _.background_finished = true; }
    fn read_in_background(*_, path: []const u8) { * = path; }
    fn directory_of(path: []const u8): []const u8 { return parent_directory(path); }
    fn display_path_of(path: []const u8): []const u8 {
        if (_.project_root.len > 0 && bytes_starts_with(path, _.project_root)) {
            let rest = path[_.project_root.len..];
            if (rest.len > 0 && (rest[0] == '/' || rest[0] == '\\')) { rest = rest[1..]; }
            return rest;
        }
        return path;
    }
    fn size_of_embedded_text(path: []const u8): u64 {
        for (entry of _.taken_by_types) { if (bytes_eql(entry.path, path)) return entry.embedded_size; }
        return 0;
    }
    fn find_file_that_require_finds(folder: []const u8, name: []const u8): ([]const u8)? {
        for (entry of _.require_lookups) {
            if (bytes_eql(entry.folder, folder) && bytes_eql(entry.name, name)) { return entry.resolved; }
        }
        return null;
    }
    fn say(*_, log: []const u8)! {
        let buf = std.array_list.Managed(u8).init(_.spoken_logs.allocator);
        errdefer buf.deinit();
        buf.appendSlice(log)?;
        _.spoken_logs.append(buf)?;
    }
    ~init() {
        _.background_read_paths.deinit();
        for (*f of _.failed_loads.items) f.~init();
        _.failed_loads.deinit();
        for (*s of _.spoken_logs.items) s.deinit();
        _.spoken_logs.deinit();
    }
}

pub struct EntryPointPaths {
    public_path: std.array_list.Managed(u8), source_path: std.array_list.Managed(u8),
    static fn init(allocator: std.mem.Allocator, pub_path: []const u8, src_path: []const u8): EntryPointPaths! {
        let p = std.array_list.Managed(u8).init(allocator);
        errdefer p.deinit();
        p.appendSlice(pub_path)?;
        let s = std.array_list.Managed(u8).init(allocator);
        errdefer s.deinit();
        s.appendSlice(src_path)?;
        return EntryPointPaths{ public_path: p, source_path: s };
    }
    fn clone(allocator: std.mem.Allocator): EntryPointPaths! {
        return EntryPointPaths.init(allocator, _.public_path.items, _.source_path.items);
    }
    ~init() {
        _.public_path.deinit();
        _.source_path.deinit();
    }
}

pub struct NameLeftOut { leads_to: []const u8, written_in: []const u8, written_at: u32, name: []const u8, }

pub struct NameOfLoad { file: FileId, expr: ExprId, name: []const u8, }

pub struct FileExprPair { file: FileId, expr: ExprId, }

pub struct FoundEntryPoint { is_guess: bool, only_matches_pattern: bool, starts: []const FileExprPair, }

pub struct RefusedGuessedFile {
    file: FileId, reason: std.array_list.Managed(u8),
    static fn init(allocator: std.mem.Allocator, file: FileId, reason: []const u8): RefusedGuessedFile! {
        let buf = std.array_list.Managed(u8).init(allocator);
        errdefer buf.deinit();
        buf.appendSlice(reason)?;
        return RefusedGuessedFile{ file: file, reason: buf };
    }
    ~init() { _.reason.deinit(); }
}

pub struct WorkerPosition {
    path: std.array_list.Managed(u8), position: u32,
    static fn init(allocator: std.mem.Allocator, path: []const u8, position: u32): WorkerPosition! {
        let buf = std.array_list.Managed(u8).init(allocator);
        errdefer buf.deinit();
        buf.appendSlice(path)?;
        return WorkerPosition{ path: buf, position: position };
    }
    ~init() { _.path.deinit(); }
}

pub struct StartedWorkers {
    code: CodeOfWorkers, levels_above_root: usize, names_left_out: std.array_list.Managed(u8),
    followed_at: std.array_list.Managed(WorkerPosition), named_at: std.array_list.Managed(WorkerPosition),
    names: std.array_list.Managed(EntryPointPaths), names_of_loads: std.array_list.Managed(NameOfLoad),
    static fn init(allocator: std.mem.Allocator): StartedWorkers {
        return StartedWorkers{
            code: .NoneNamed, levels_above_root: 0, names_left_out: std.array_list.Managed(u8).init(allocator),
            followed_at: std.array_list.Managed(WorkerPosition).init(allocator),
            named_at: std.array_list.Managed(WorkerPosition).init(allocator),
            names: std.array_list.Managed(EntryPointPaths).init(allocator),
            names_of_loads: std.array_list.Managed(NameOfLoad).init(allocator),
        };
    }
    ~init() {
        _.names_left_out.deinit();
        for (*p of _.followed_at.items) p.~init();
        _.followed_at.deinit();
        for (*p of _.named_at.items) p.~init();
        _.named_at.deinit();
        for (*n of _.names.items) n.~init();
        _.names.deinit();
        _.names_of_loads.deinit();
    }
}

pub struct SourceProvider {
    has_resolve_plugins_flag: bool, asset_prefixes: []const []const u8, package_prefixes: []const []const u8,
    fn has_resolve_plugins(): bool { return _.has_resolve_plugins_flag; }
    fn is_in_asset(path: []const u8): bool {
        for (prefix of _.asset_prefixes) { if (bytes_starts_with(path, prefix)) return true; }
        return false;
    }
    fn has_package_folder(path: []const u8): bool {
        for (prefix of _.package_prefixes) { if (bytes_starts_with(path, prefix)) return true; }
        return false;
    }
}

pub struct AotOptions {
    thread_count: usize?, runs_in_place: bool, runs_tests: bool, checks_only: bool, looks_for_type_errors: bool,
    dependency_type_errors: DependencyTypeErrors, discards_first_visits: bool, check_order: CheckOrder,
    takes_first_texts: bool, only_tests_load_code_from_disk: bool, loads_code_from_disk: bool, admits_inspector: bool,
    explain: u8,
}

pub struct LoadOptions {
    omits_builtin_modules: bool, runs_tests_flag: bool, project_root: []const u8,
    external_packages: []const []const u8,
    fn runs_tests(): bool { return _.runs_tests_flag; }
}

pub struct CodeOptions {
    mocks_any_file: bool, follows_paths_to_functions_of_other_files: bool, looks_for_type_errors: bool,
    checks_dependency_sources: bool, root_dir: []const u8, tsconfig_override: ([]const u8)?,
    static fn bun_run(root_dir: []const u8): CodeOptions {
        return CodeOptions{
            mocks_any_file: false, follows_paths_to_functions_of_other_files: false, looks_for_type_errors: false,
            checks_dependency_sources: false, root_dir: root_dir, tsconfig_override: null,
        };
    }
}

pub struct BuildOptions {
    aot: AotOptions, load: LoadOptions, code: CodeOptions, entry_points: []const []const u8,
    root_directory: []const u8,
    fn can_load_code_at_run_time(): bool { return _.aot.admits_inspector || _.load.external_packages.len > 0; }
}

pub struct RuntimeModules {
    omits_builtin_modules: bool, with_test_aliases_flag: bool, with_first_texts_flag: bool,
    static fn init(omits_builtin_modules: bool): RuntimeModules {
        return RuntimeModules{
            omits_builtin_modules: omits_builtin_modules, with_test_aliases_flag: false, with_first_texts_flag: false,
        };
    }
    fn with_test_aliases(*_, enabled: bool) { _.with_test_aliases_flag = enabled; }
    fn with_first_texts(*_, enabled: bool) { _.with_first_texts_flag = enabled; }
}

pub struct ProgramFacts { can_load_code_at_run_time: bool, can_load_addons_at_run_time: bool, can_be_cluster_worker: bool, can_replace_builtins: bool, can_replace_builtin_functions: bool, can_replace_prototype_functions: bool, process_reaches_code_on_its_prototypes: bool, warnings_load_events: bool, can_load_node_path: bool, takes_first_texts: bool, }

pub struct RuntimeRoots {
    paths: std.array_list.Managed([]const u8), imports_uncompiled_code: bool, imports_cluster: bool,
    loads_events: bool, loads_path: bool, keeps_code_without_names: bool, holds_what_unseen_code_finds: bool,
    may_ask_module_loader: bool, holds_it_for_uses_of_files_alone: bool, is_held_only_for_loads_by_unknown_names: bool,
    asks_count: usize, host_loaded_modules: []const u32, modules_named_at_run_time: []const u32,
    static fn init(allocator: std.mem.Allocator): RuntimeRoots {
        return RuntimeRoots{
            paths: std.array_list.Managed([]const u8).init(allocator), imports_uncompiled_code: false,
            imports_cluster: false, loads_events: false, loads_path: false, keeps_code_without_names: false,
            holds_what_unseen_code_finds: false, may_ask_module_loader: false, holds_it_for_uses_of_files_alone: false,
            is_held_only_for_loads_by_unknown_names: false, asks_count: 0, host_loaded_modules: &[],
            modules_named_at_run_time: &[],
        };
    }
    ~init() { _.paths.deinit(); }
}

pub struct StartOfRun { keeps_code_without_names: bool, stays_in_compiled_files: bool, may_ask_module_loader: bool, }

pub struct FurtherLibraryCode { may_interpret_files: bool, leaves_compiled_files: bool, serves_unseen_code: bool, loads_code_from_disk: bool, has_file_that_asks_for_it: bool, }

pub struct ProgramContents {
    found_entry_points: std.array_list.Managed(FoundEntryPoint),
    followed_workers: std.array_list.Managed(FileExprPair), worker_constructor: WorkerConstructorUse,
    starts_worker_out_of_sight: bool, loads_code_on_disk_by_unknown_path: bool, any_module_loads_again: bool,
    reads_files_from_disk: bool, loads_by_unknown_path: bool, loads_by_unknown_name: bool, embeds_addon_as_file: bool,
    can_replace_builtins_flag: bool, can_replace_builtin_functions_flag: bool,
    can_replace_prototype_functions_flag: bool, process_reaches_code_on_its_prototypes: bool,
    inspects_prototype_chain_of_process: bool, rejects_uncompiled_code: []const bool, importers: []const FileId,
    static fn init(allocator: std.mem.Allocator): ProgramContents {
        return ProgramContents{
            found_entry_points: std.array_list.Managed(FoundEntryPoint).init(allocator),
            followed_workers: std.array_list.Managed(FileExprPair).init(allocator), worker_constructor: .None,
            starts_worker_out_of_sight: false, loads_code_on_disk_by_unknown_path: false,
            any_module_loads_again: false, reads_files_from_disk: false, loads_by_unknown_path: false,
            loads_by_unknown_name: false, embeds_addon_as_file: false, can_replace_builtins_flag: false,
            can_replace_builtin_functions_flag: false, can_replace_prototype_functions_flag: false,
            process_reaches_code_on_its_prototypes: false, inspects_prototype_chain_of_process: false,
            rejects_uncompiled_code: &[], importers: &[],
        };
    }
    fn is_followed_worker(file: FileId, expr: ExprId): bool {
        for (pair of _.followed_workers.items) { if (pair.file == file && pair.expr == expr) return true; }
        return false;
    }
    ~init() {
        _.found_entry_points.deinit();
        _.followed_workers.deinit();
    }
}

pub struct FoundByLoad {
    entry_points: std.array_list.Managed(FoundEntryPoint), followed_workers: std.array_list.Managed(FileExprPair),
    names_of_loads: std.array_list.Managed(NameOfLoad), names_written: std.array_list.Managed(EntryPointPaths),
    names_left_out: std.array_list.Managed(NameLeftOut),
    static fn init(allocator: std.mem.Allocator): FoundByLoad {
        return FoundByLoad{
            entry_points: std.array_list.Managed(FoundEntryPoint).init(allocator),
            followed_workers: std.array_list.Managed(FileExprPair).init(allocator),
            names_of_loads: std.array_list.Managed(NameOfLoad).init(allocator),
            names_written: std.array_list.Managed(EntryPointPaths).init(allocator),
            names_left_out: std.array_list.Managed(NameLeftOut).init(allocator),
        };
    }
    ~init() {
        _.entry_points.deinit();
        _.followed_workers.deinit();
        _.names_of_loads.deinit();
        for (*n of _.names_written.items) n.~init();
        _.names_written.deinit();
        _.names_left_out.deinit();
    }
}

pub struct RuntimeLoadInputs {
    facts: ProgramFacts, code: CodeOptions, tsconfig_buf: std.array_list.Managed(u8), reads_types: bool,
    has_reach_tracker: bool, code_loaded_at_run_time: CodeLoadedAtRunTime,
    ~init() { _.tsconfig_buf.deinit(); }
}

pub struct FreezeInput { project: ProjectId, files: *const ProgramFiles, options: *const BuildOptions, host_loaded_modules: []const u32, modules_named_at_run_time: []const u32, found_entry_points: []const FoundEntryPoint, levels_above_root: usize?, }

pub struct FrozenSources {
    sources: Sources, diagnostics: Diagnostics,
    ~init() {
        _.sources.~init();
        _.diagnostics.~init();
    }
}

pub struct CompileRequest { entry_points: []const []const u8, code: CodeOptions, project_origin: FileOrigin, threads: usize, discards_first_visits: bool, order: CheckOrder, }

pub struct LoadedBuildSummary { code_loaded_at_run_time: CodeLoadedAtRunTime, keeps_library_code_without_names: bool, holds_what_unseen_code_finds: bool, may_ask_module_loader: bool, holds_it_for_uses_of_files_alone: bool, is_held_only_for_loads_by_unknown_names: bool, stays_in_compiled_files: bool, worker_code: CodeOfWorkers, }

// ============================================================================
// Builtin table helpers
// ============================================================================

pub fn canonical_builtin_id(id: BuiltinId): BuiltinId { return id; }

pub fn is_path_resolver(id: BuiltinId): bool {
    const canon = canonical_builtin_id(id);
    return canon == BUILTIN_BUN_RESOLVE_SYNC || canon == BUILTIN_BUN_RESOLVE;
}

pub fn is_node_module_member(id: BuiltinId): bool {
    const canon = canonical_builtin_id(id);
    return canon == BUILTIN_NODE_MODULE_CREATE_REQUIRE
        || canon == BUILTIN_NODE_MODULE_EXTENSIONS
        || canon == BUILTIN_NODE_MODULE_LOAD
        || canon == BUILTIN_NODE_MODULE_RESOLVE_FILENAME;
}

// ============================================================================
// Asset reading & diagnostic helpers (1:1 with load_stage.rs)
// ============================================================================

pub fn start_asset_readers(host: *LoadHost, paths: *std.array_list.Managed([]const u8), count: usize) {
    if (count == 0) return;
    let remaining = count;
    while (remaining > 0) : (remaining -= 1) {
        while (paths.items.len > 0) {
            const path = paths.pop().?;
            host.read_in_background(path);
        }
    }
}

pub fn read_assets(host: *LoadHost, allocator: std.mem.Allocator)! {
    let paths = std.array_list.Managed([]const u8).init(allocator);
    defer paths.deinit();
    paths.appendSlice(host.background_read_paths.items)?;
    const count = if (paths.items.len < MAX_ASSET_READERS) paths.items.len else MAX_ASSET_READERS;
    start_asset_readers(host, &paths, count);
}

pub fn spell_first_names(allocator: std.mem.Allocator, host: *const LoadHost, paths: []const []const u8): (std.array_list.Managed(u8))! {
    let list = std.array_list.Managed(u8).init(allocator);
    errdefer list.deinit();
    const count = paths.len;
    const take_n = if (count < NAMES_SPELLED) count else NAMES_SPELLED;
    let i: usize = 0;
    while (i < take_n) : (i += 1) {
        if (i > 0) list.appendSlice(", ")?;
        list.appendSlice(host.display_path_of(paths[i]))?;
    }
    if (count > take_n) {
        let buf: [48]u8 = undefined;
        const suffix = std.fmt.bufPrint(buf[0..], " and {d} more", .{ count - take_n }) catch "";
        list.appendSlice(suffix)?;
    }
    return list;
}

fn compare_taken_key(entry: TakenByTypeEntry, folder: []const u8, prefix: []const u8, suffix: []const u8, written_type: []const u8): i8 {
    let c = bytes_cmp(entry.folder, folder);
    if (c != 0) return c;
    c = bytes_cmp(entry.prefix, prefix);
    if (c != 0) return c;
    c = bytes_cmp(entry.suffix, suffix);
    if (c != 0) return c;
    return bytes_cmp(entry.written_type, written_type);
}

pub fn warn_about_typed_files(allocator: std.mem.Allocator, diagnostics: *Diagnostics, view: *const ProgramView, host: *const LoadHost)! {
    const files = view.files;
    const taken = host.taken_by_types;
    if (taken.len == 0) return;
    let site_paths = std.array_list.Managed([]const u8).init(allocator);
    defer site_paths.deinit();
    for (file of files.compiled_files) {
        const analysis = files.analysis(file);
        const hir = files.hir(file);
        const folder = host.directory_of(files.file_name(file));
        for (site of analysis.import_sites) {
            if (!site.kind.loads_module()) continue;
            if (site.attributes == null) continue;
            const attr_id = site.attributes.?;
            const written_type_opt = hir.import_attribute(attr_id, KNOWN_TYPE_ATOM);
            if (written_type_opt == null) continue;
            const written_type = written_type_opt.?;
            const written_type_bytes = files.atoms.bytes(written_type);
            for (written of analysis.alternatives_of(site)) {
                const pat = switch (written) {
                    .Pattern p => p,
                    else => continue,
                };
                const prefix_bytes = files.atoms.bytes(pat.prefix);
                const suffix_bytes = files.atoms.bytes(pat.suffix);
                let start: usize = 0;
                while (start < taken.len && compare_taken_key(taken[start], folder, prefix_bytes, suffix_bytes, written_type_bytes) < 0) : (start += 1) {}
                let length: usize = 0;
                while (start + length < taken.len && compare_taken_key(taken[start + length], folder, prefix_bytes, suffix_bytes, written_type_bytes) == 0) : (length += 1) {}
                if (length == 0) continue;
                const of_site = taken[start .. start + length];
                let total_bytes: u64 = 0;
                site_paths.clearRetainingCapacity();
                for (item of of_site) {
                    total_bytes += host.size_of_embedded_text(item.path);
                    site_paths.append(item.path)?;
                }
                let size_buf: [32]u8 = undefined;
                const size_str = format_byte_size(total_bytes, size_buf[0..]);
                let count_buf: [64]u8 = undefined;
                const count_str = if (of_site.len == 1)
                    (std.fmt.bufPrint(count_buf[0..], "1 file ({s})", .{ size_str }) catch "")
                else
                    (std.fmt.bufPrint(count_buf[0..], "{d} files ({s})", .{ of_site.len, size_str }) catch "");
                let list = spell_first_names(allocator, host, site_paths.items)?;
                defer list.deinit();
                const span = Span.of_node(hir, file, NodeData{ Expr: site.specifier_node });
                const args: [3][]const u8 = [ count_str, written_type_bytes, list.items ];
                let diag = Diagnostic.init(diagnostics.items.allocator, .FilesTakenByType, span, args[0..])?;
                diagnostics.add(move diag)?;
            }
        }
    }
}

fn compare_left_out_key(entry: LeftOutByPatternEntry, folder: []const u8, prefix: []const u8, suffix: []const u8): i8 {
    let c = bytes_cmp(entry.folder, folder);
    if (c != 0) return c;
    c = bytes_cmp(entry.prefix, prefix);
    if (c != 0) return c;
    return bytes_cmp(entry.suffix, suffix);
}

pub fn warn_of_files_left_out_by_patterns(
    allocator: std.mem.Allocator,
    diagnostics: *Diagnostics,
    view: *const ProgramView,
    host: *const LoadHost,
)! {
    const CURES: [2][]const u8 = [
        "Write the extension (`./${lang}.json`) or `with: { type: \"json\" }` to embed them",
        "A path that isn't a constant never finds a file whose name begins with a dot. Import it by a constant path",
    ];
    const files = view.files;
    if (host.left_out_by_patterns.len == 0) return;
    let held = std.AutoHashMap(u64, void).init(allocator);
    defer held.deinit();
    for (file of files.compiled_files) { held.put(hash_bytes(files.file_name(file)), {})?; }
    let left_out = std.array_list.Managed(LeftOutByPatternEntry).init(allocator);
    defer left_out.deinit();
    for (entry of host.left_out_by_patterns) {
        if (!held.contains(hash_bytes(entry.path))) { left_out.append(entry)?; }
    }
    if (left_out.items.len == 0) return;
    let group_paths = std.array_list.Managed([]const u8).init(allocator);
    defer group_paths.deinit();
    for (file of files.compiled_files) {
        const analysis = files.analysis(file);
        const hir = files.hir(file);
        const folder = host.directory_of(files.file_name(file));
        for (site of analysis.import_sites) {
            if (!site.kind.loads_module()) continue;
            for (written of analysis.alternatives_of(site)) {
                const pat = switch (written) {
                    .Pattern p => p,
                    else => continue,
                };
                const prefix_bytes = files.atoms.bytes(pat.prefix);
                const suffix_bytes = files.atoms.bytes(pat.suffix);
                let start: usize = 0;
                while (start < left_out.items.len && compare_left_out_key(left_out.items[start], folder, prefix_bytes, suffix_bytes) < 0) : (start += 1) {}
                let length: usize = 0;
                while (start + length < left_out.items.len && compare_left_out_key(left_out.items[start + length], folder, prefix_bytes, suffix_bytes) == 0) : (length += 1) {}
                if (length == 0) continue;
                const of_pattern = left_out.items[start .. start + length];
                let split_idx: usize = 0;
                while (split_idx < of_pattern.len && !of_pattern[split_idx].begins_with_dot) : (split_idx += 1) {}
                const buckets: [2][]const LeftOutByPatternEntry = [
                    of_pattern[0..split_idx],
                    of_pattern[split_idx..of_pattern.len],
                ];
                let b_idx: usize = 0;
                while (b_idx < 2) : (b_idx += 1) {
                    const bucket = buckets[b_idx];
                    if (bucket.len == 0) continue;
                    group_paths.clearRetainingCapacity();
                    for (item of bucket) { group_paths.append(item.path)?; }
                    let list = spell_first_names(allocator, host, group_paths.items)?;
                    defer list.deinit();
                    const span = Span.of_node(hir, file, NodeData{ Expr: site.specifier_node });
                    const args: [2][]const u8 = [ list.items, CURES[b_idx] ];
                    let diag = Diagnostic.init(diagnostics.items.allocator, .FilesLeftOutByPattern, span, args[0..])?;
                    diagnostics.add(move diag)?;
                }
            }
        }
    }
}

pub struct GuessedExprAtom {
    expr: ExprId, atom: Atom,
}

pub fn warn_of_guesses_left_out(allocator: std.mem.Allocator, diagnostics: *Diagnostics, view: *const ProgramView, host: *const LoadHost)! {
    if (!host.guesses_left_out_state.is_present) return;
    let why = std.array_list.Managed(u8).init(allocator);
    defer why.deinit();
    if (ambig := host.guesses_left_out_state.ambiguous_file) {
        why.appendSlice("\"")?;
        why.appendSlice(host.display_path_of(ambig))?;
        why.appendSlice("\" doesn't say whether it's CommonJS or an ES module, so whichever load gets to it first decides, and nothing says when this one runs. Write `export {}` or `module.exports = {}` in that file")?;
    } else {
        why.appendSlice("The build only brings such files along if nothing more hangs on them: no path in the program that it can't work out other than this kind, no TypeScript among them to check, none above the folders that the executable holds. Add the files as entry points")?;
    }
    const files = view.files;
    let held = std.AutoHashMap(u64, void).init(allocator);
    defer held.deinit();
    for (file of files.compiled_files) { held.put(hash_bytes(files.file_name(file)), {})?; }
    let guessed = std.array_list.Managed(GuessedExprAtom).init(allocator);
    defer guessed.deinit();
    let joined = std.array_list.Managed(u8).init(allocator);
    defer joined.deinit();
    for (file of files.compiled_files) {
        const folder = host.directory_of(files.file_name(file));
        guessed.clearRetainingCapacity();
        for (item of files.analysis(file).names_from_data_files) {
            if (!item.is_guess) continue;
            const name_bytes = files.atoms.bytes(item.name);
            let is_held = false;
            if (found := host.find_file_that_require_finds(folder, name_bytes)) {
                is_held = held.contains(hash_bytes(found));
            }
            if (!is_held) { guessed.append(GuessedExprAtom{ expr: item.expr, atom: item.name })?; }
        }
        if (source := files.parsed_source(file)) {
            for (arm of source.guessed_arms) {
                const name_bytes = files.atoms.bytes(arm.name);
                if (found := host.find_file_that_require_finds(folder, name_bytes)) {
                    if (!held.contains(hash_bytes(found))) {
                        guessed.append(GuessedExprAtom{ expr: arm.argument, atom: arm.name })?;
                    }
                }
            }
        }
        let i: usize = 0;
        while (i < guessed.items.len) {
            const group_expr = guessed.items[i].expr;
            let j: usize = i;
            joined.clearRetainingCapacity();
            while (j < guessed.items.len && guessed.items[j].expr == group_expr) : (j += 1) {
                if (j > i) joined.appendSlice(", ")?;
                joined.appendSlice(files.atoms.bytes(guessed.items[j].atom))?;
            }
            const span = Span.of_node(files.hir(file), file, NodeData{ Expr: group_expr });
            const args: [2][]const u8 = [ joined.items, why.items ];
            let diag = Diagnostic.init(diagnostics.items.allocator, .FilesLeftOutByPattern, span, args[0..])?;
            diagnostics.add(move diag)?;
            i = j;
        }
    }
}

pub fn warn_of_names_unread_at_loads_found_late(diagnostics: *Diagnostics, view: *const ProgramView)! {
    const files = view.files;
    for (file of files.compiled_files) {
        const analysis = files.analysis(file);
        const hir = files.hir(file);
        for (site of analysis.import_sites) {
            const is_req = switch (site.kind) {
                .Require, .RequireResolve => true,
                else => false,
            };
            if (!is_req) continue;
            let has_unknown = false;
            for (alt of analysis.alternatives_of(site)) {
                if (alt == .Unknown) {
                    has_unknown = true;
                    break;
                }
            }
            if (has_unknown && site.is_load_found_late) {
                const span = Span.of_node(hir, file, NodeData{ Expr: site.specifier_node });
                let diag = Diagnostic.init(diagnostics.items.allocator, .ModuleMayBeNamedAtRunTime, span, &[])?;
                diagnostics.add(move diag)?;
            }
        }
    }
}

pub fn warn_of_types_unread_at_loads(diagnostics: *Diagnostics, view: *const ProgramView)! {
    const files = view.files;
    for (file of files.compiled_files) {
        const analysis = files.analysis(file);
        const hir = files.hir(file);
        for (site of analysis.import_sites) {
            let code_opt: DiagnosticCode? = null;
            const is_const = switch (site.specifier) {
                .Constant => true,
                else => false,
            };
            if (is_const && site.may_name_type_at_run_time) {
                code_opt = .RequiredTypeIsNotRead;
            } else if (phase := site.kind.phase_of_written_module()) {
                let matches_spec = false;
                switch (site.specifier) {
                    .Unknown => {
                        matches_spec = false;
                    },
                    .Constant name => {
                        if (phase == .Source) {
                            matches_spec = !bytes_ends_with(files.atoms.bytes(name), ".wasm");
                        } else { matches_spec = true; }
                    },
                    .Pattern => {
                        matches_spec = true;
                    },
                }
                if (matches_spec && site.has_unread_options) { code_opt = .TypeOfPhaseImportIsNotRead; }
            }
            if (code := code_opt) {
                const span = Span.of_node(hir, file, NodeData{ Expr: site.specifier_node });
                let diag = Diagnostic.init(diagnostics.items.allocator, code, span, &[])?;
                diagnostics.add(move diag)?;
            }
        }
    }
}

pub fn warn_of_folders_unread_at_resolves(
    allocator: std.mem.Allocator,
    diagnostics: *Diagnostics,
    view: *const ProgramView,
    host: *const LoadHost,
)! {
    const files = view.files;
    for (file of files.compiled_files) {
        const analysis = files.analysis(file);
        const hir = files.hir(file);
        for (options_expr of analysis.options_of_resolves_with_unread_folders) {
            const span = Span.of_node(hir, file, NodeData{ Expr: options_expr });
            let diag = Diagnostic.init(diagnostics.items.allocator, .FoldersOfResolveAreNotRead, span, &[])?;
            diagnostics.add(move diag)?;
        }
    }
    const noted = host.resolves_above_folders;
    if (noted.len == 0) return;
    let held = std.AutoHashMap(u64, void).init(allocator);
    defer held.deinit();
    for (file of files.compiled_files) { held.put(hash_bytes(files.file_name(file)), {})?; }
    for (resolve of noted) {
        const found = resolve.found_by_search_that_goes_on_above;
        if (resolve.is_found_in_listed_folders_alone && held.contains(hash_bytes(found))) { continue; }
        if (file := files.find_by_path(resolve.file)) {
            const span = Span.of_node(files.hir(file), file, NodeData{ Expr: resolve.written_at });
            const display = host.display_path_of(found);
            const args: [1][]const u8 = [ display ];
            let diag = Diagnostic.init(diagnostics.items.allocator, .SearchGoesOnAboveListedFolder, span, args[0..])?;
            diagnostics.add(move diag)?;
        }
    }
}

fn is_import_meta_expr(hir: Hir, expr: ExprId): bool {
    if (expr >= hir.exprs.len) return false;
    return hir.exprs[expr].kind == .ImportMeta;
}

fn is_own_folder_expr(files: *const ProgramFiles, file: FileId, folder_raw: ExprId): bool {
    const hir = files.hir(file);
    const folder = hir.skip_type_assertions(folder_raw);
    if (mk := hir.member_key(folder)) {
        switch (mk.key) {
            .Name name => {
                const obj = hir.skip_type_assertions(mk.object);
                if (is_import_meta_expr(hir, obj)) {
                    const bytes = files.atoms.bytes(name);
                    if (bytes_eql(bytes, "dir")
                        || bytes_eql(bytes, "dirname")
                        || bytes_eql(bytes, "path")
                        || bytes_eql(bytes, "filename")
                        || bytes_eql(bytes, "url"))
                    { return true; }
                }
            },
            else => {},
        }
    }
    return switch (files.bound(file).binding(folder)) {
        .CommonJs cjs => cjs == .Dirname || cjs == .Filename,
        else => false,
    };
}

fn takes_folder_builtin(source: ParsedSource, callee: ExprId): bool {
    if (named := source.builtins.builtin_of_expression(callee)) { return is_path_resolver(named); }
    return false;
}

fn is_resolver_callee(files: *const ProgramFiles, hir: Hir, source: ParsedSource, callee: ExprId): bool {
    if (takes_folder_builtin(source, callee)) return true;
    if (mk := hir.member_key(callee)) {
        switch (mk.key) {
            .Name name => {
                const obj = hir.skip_type_assertions(mk.object);
                if (is_import_meta_expr(hir, obj) && bytes_eql(files.atoms.bytes(name), "resolveSync")) {
                    return true;
                }
            },
            else => {},
        }
    }
    return false;
}

/// `Bun.resolveSync()`, `Bun.resolve()` and `import.meta.resolveSync()` embed nothing,
/// so they find only what something else has embedded.
pub fn find_resolves_that_miss(
    allocator: std.mem.Allocator,
    view: *const ProgramView,
    host: *const LoadHost,
): (std.array_list.Managed(Diagnostic))! {
    let warnings = std.array_list.Managed(Diagnostic).init(allocator);
    errdefer {
        for (*w of warnings.items) w.~init();
        warnings.deinit();
    }
    const files = view.files;
    let held = std.AutoHashMap(u64, void).init(allocator);
    defer held.deinit();
    for (file of files.compiled_files) { held.put(hash_bytes(files.file_name(file)), {})?; }
    let given = std.array_list.Managed(ExprId).init(allocator);
    defer given.deinit();
    for (file of files.compiled_files) {
        const analysis = files.analysis(file);
        const hir = files.hir(file);
        const source_opt = files.parsed_source(file);
        if (source_opt == null) continue;
        const source = source_opt.?;
        let expr_idx: u32 = 0;
        while (expr_idx < hir.exprs.len) : (expr_idx += 1) {
            const call = switch (hir.exprs[expr_idx].kind) {
                .Call c => c,
                else => continue,
            };
            if (analysis.decisions.is_dead_expr(expr_idx)) continue;
            if (call >= hir.calls.len) continue;
            const callee = hir.skip_type_assertions(hir.calls[call].callee);
            given.clearRetainingCapacity();
            given.appendSlice(hir.call_arg_slice(call))?;
            let resolver_opt: ExprId? = null;
            if (mk := hir.member_key(callee)) {
                switch (mk.key) {
                    .Name name => {
                        const obj = hir.skip_type_assertions(mk.object);
                        const member_name = files.atoms.bytes(name);
                        if (bytes_eql(member_name, "call") && is_resolver_callee(files, hir, source, obj) && given.items.len > 0) {
                            * = given.orderedRemove(0);
                            resolver_opt = obj;
                        } else if (bytes_eql(member_name, "apply") && is_resolver_callee(files, hir, source, obj) && given.items.len > 1) {
                            const second = given.items[1];
                            const second_inner = hir.skip_type_assertions(second);
                            given.clearRetainingCapacity();
                            if (second_inner < hir.exprs.len) {
                                switch (hir.exprs[second_inner].kind) {
                                    .Array listed => {
                                        given.appendSlice(hir.range_slice(listed))?;
                                    },
                                    else => {
                                        given.append(second)?;
                                    },
                                }
                            } else { given.append(second)?; }
                            resolver_opt = obj;
                        }
                    },
                    else => {},
                }
            }
            if (resolver_opt == null && is_resolver_callee(files, hir, source, callee)) {
                resolver_opt = callee;
            }
            if (resolver_opt == null) continue;
            const resolver = resolver_opt.?;
            if (given.items.len == 0) continue;
            const path_expr = given.items[0];
            const span = Span.of_node(hir, file, NodeData{ Expr: path_expr });
            const folded = analysis.decisions.constant(path_expr);
            const name_atom: Atom = switch (folded) {
                .Constant c => switch (c) {
                    .Str a => a,
                    else => continue,
                },
                .ConstantOutsideDeadZone c => switch (c) {
                    .Str a => a,
                    else => continue,
                },
                .Unknown => continue,
            };
            if (takes_folder_builtin(source, resolver)) {
                if (given.items.len < 2 || !is_own_folder_expr(files, file, given.items[1])) { continue; }
            }
            const folder = host.directory_of(files.file_name(file));
            if (found := host.find_file_that_require_finds(folder, files.atoms.bytes(name_atom))) {
                if (!held.contains(hash_bytes(found))) {
                    const display = host.display_path_of(found);
                    const args: [1][]const u8 = [ display ];
                    let diag = Diagnostic.init(allocator, .ResolvedFileNotEmbedded, span, args[0..])?;
                    warnings.append(move diag)?;
                }
            }
        }
    }
    return warnings;
}

pub fn warn_of_made_requires_that_go_out_of_sight(diagnostics: *Diagnostics, view: *const ProgramView)! {
    const files = view.files;
    for (file of files.compiled_files) {
        const analysis = files.analysis(file);
        const hir = files.hir(file);
        let imports_module_maker = false;
        for (site of analysis.import_sites) {
            switch (site.specifier) {
                .Constant name => {
                    const spec = files.atoms.bytes(name);
                    if (bytes_eql(spec, "module") || bytes_eql(spec, "node:module")) {
                        imports_module_maker = true;
                        break;
                    }
                },
                else => {},
            }
        }
        if (!imports_module_maker) continue;
        for (made of analysis.made_requires_out_of_sight) {
            const span = Span.of_node(hir, file, NodeData{ Expr: made });
            let diag = Diagnostic.init(diagnostics.items.allocator, .MadeRequireGoesOutOfSight, span, &[])?;
            diagnostics.add(move diag)?;
        }
    }
}

/// The engine reports a construction at the last name of its callee, or at `new`.
pub fn find_worker_positions(
    allocator: std.mem.Allocator,
    files: *const ProgramFiles,
    sources: *const Sources,
    workers: []const FileExprPair,
): (std.array_list.Managed(WorkerPosition))! {
    let places = std.array_list.Managed(WorkerPosition).init(allocator);
    errdefer {
        for (*p of places.items) p.~init();
        places.deinit();
    }
    for (pair of workers) {
        const hir = files.hir(pair.file);
        if (pair.expr >= hir.exprs.len) continue;
        const call = switch (hir.exprs[pair.expr].kind) {
            .New c => c,
            else => continue,
        };
        if (call >= hir.calls.len) continue;
        const callee = hir.skip_type_assertions(hir.calls[call].callee);
        let last_name: u32 = 0;
        if (callee < hir.exprs.len) {
            last_name = switch (hir.exprs[callee].kind) {
                .Dot => hir.name_pos(callee),
                .Index idx => if (idx.index < hir.exprs.len) hir.exprs[idx.index].pos else hir.exprs[callee].pos,
                else => hir.exprs[callee].pos,
            };
        }
        const diag_path = sources.diagnostic_path(pair.file);
        const positions: [2]u32 = [ hir.exprs[pair.expr].pos, last_name ];
        for (pos of positions) {
            let wp = WorkerPosition.init(allocator, diag_path, pos)?;
            places.append(move wp)?;
        }
    }
    return places;
}

pub fn find_unknown_node_workers(
    allocator: std.mem.Allocator,
    files: *const ProgramFiles,
    contents: *const ProgramContents,
    names_left_out: []const u8,
): (std.array_list.Managed(Diagnostic))! {
    let said = std.array_list.Managed(Diagnostic).init(allocator);
    errdefer {
        for (*d of said.items) d.~init();
        said.deinit();
    }
    for (file of files.compiled_files) {
        const source_opt = files.parsed_source(file);
        if (source_opt == null) continue;
        const source = source_opt.?;
        for (start of source.node_workers_out_of_sight) {
            const is_followed = switch (start.at) {
                .Expr at => contents.is_followed_worker(file, at),
                .Stmt => false,
            };
            if (is_followed) continue;
            const span = Span.of_node(files.hir(file), file, start.at);
            if (start.is_told_to_evaluate) {
                let diag = Diagnostic.init(allocator, .WorkerTextNotCompiled, span, &[])?;
                said.append(move diag)?;
            } else {
                const args: [1][]const u8 = [ names_left_out ];
                let diag = Diagnostic.init(allocator, .WorkerStartedFromUnknownValue, span, args[0..])?;
                said.append(move diag)?;
            }
        }
    }
    return said;
}

pub fn find_missing_node_workers(
    allocator: std.mem.Allocator,
    files: *const ProgramFiles,
    contents: *const ProgramContents,
): (std.array_list.Managed(Diagnostic))! {
    let said = std.array_list.Managed(Diagnostic).init(allocator);
    errdefer {
        for (*d of said.items) d.~init();
        said.deinit();
    }
    for (file of files.compiled_files) {
        const source_opt = files.parsed_source(file);
        if (source_opt == null) continue;
        const source = source_opt.?;
        for (at of source.named_node_workers) {
            if (contents.is_followed_worker(file, at)) continue;
            const span = Span.of_node(files.hir(file), file, NodeData{ Expr: at });
            const args: [1][]const u8 = [ "" ];
            let diag = Diagnostic.init(allocator, .WorkerStartedFromUnknownValue, span, args[0..])?;
            said.append(move diag)?;
        }
    }
    return said;
}

pub fn code_of_workers(contents: *const ProgramContents): CodeOfWorkers {
    return switch (contents.worker_constructor) {
        .None => .NoneNamed,
        .Named => if (!contents.starts_worker_out_of_sight) .Compiled else .Unseen,
        .HandedOn => .Unseen,
    };
}

pub fn is_path_of_module(module_path: []const u8, alias: []const u8): bool {
    if (module_path.len != alias.len) return false;
    let i: usize = 0;
    while (i < module_path.len) : (i += 1) {
        const held = module_path[i];
        const written = alias[i];
        if (held != written && !(held == '\\' && written == '/')) { return false; }
    }
    return true;
}

pub struct EntryPointAliasesResult {
    aliases: std.array_list.Managed(EntryPointPaths), diagnostics: std.array_list.Managed(Diagnostic),
    ~init() {
        for (*a of _.aliases.items) a.~init();
        _.aliases.deinit();
        for (*d of _.diagnostics.items) d.~init();
        _.diagnostics.deinit();
    }
}

pub fn collect_entry_point_aliases(
    allocator: std.mem.Allocator,
    files: *const ProgramFiles,
    sources: *const Sources,
    levels_during_load: usize,
    move names_written_in: std.array_list.Managed(EntryPointPaths),
): EntryPointAliasesResult! {
    let names_written = names_written_in;
    defer {
        for (*n of names_written.items) n.~init();
        names_written.deinit();
    }
    let root = std.array_list.Managed(u8).init(allocator);
    defer root.deinit();
    if (r := sources.root_of_executable) {
        for (b of r) { root.append(if (b == '\\') '/' else b)?; }
    }
    const levels = sources.levels_above_root();
    for (*alias of names_written.items) {
        let respelled = spell_with_other_levels(allocator, root.items, alias.public_path.items, levels_during_load, levels)?;
        alias.public_path.deinit();
        alias.public_path = respelled;
    }
    sort_entry_point_paths(names_written.items);
    dedup_entry_point_paths(&names_written);
    let begun_at = std.AutoHashMap(u64, FileId).init(allocator);
    defer begun_at.deinit();
    let src_buf = std.array_list.Managed(u8).init(allocator);
    defer src_buf.deinit();
    for (file of files.entry_points) {
        src_buf.clearRetainingCapacity();
        source_path_of_into(&src_buf, files.file_name(file))?;
        begun_at.put(hash_bytes(src_buf.items), file)?;
    }
    // Retain aliases whose public_path does not match any compiled module's public_path.
    let write_i: usize = 0;
    for (*alias of names_written.items) {
        let is_named = false;
        for (file of files.compiled_files) {
            if (is_path_of_module(sources.public_path(file), alias.public_path.items)) {
                is_named = true;
                break;
            }
        }
        if (is_named) {
            alias.~init();
        } else {
            names_written.items[write_i] = alias.*;
            write_i += 1;
        }
    }
    names_written.items.len = write_i;
    let aliases = std.array_list.Managed(EntryPointPaths).init(allocator);
    errdefer {
        for (*a of aliases.items) a.~init();
        aliases.deinit();
    }
    let said = std.array_list.Managed(Diagnostic).init(allocator);
    errdefer {
        for (*d of said.items) d.~init();
        said.deinit();
    }
    let i: usize = 0;
    while (i < names_written.items.len) {
        let j: usize = i + 1;
        while (j < names_written.items.len
            && bytes_eql(names_written.items[j].public_path.items, names_written.items[i].public_path.items)) : (j += 1)
        {}
        const group_len = j - i;
        if (group_len == 1) {
            const item = &names_written.items[i];
            if (begun_at.contains(hash_bytes(item.source_path.items))) {
                let cloned = item.clone(allocator)?;
                aliases.append(move cloned)?;
            }
        } else {
            const path0 = names_written.items[i].source_path.items;
            const path1 = names_written.items[i + 1].source_path.items;
            let first = path0;
            if (f0 := begun_at.get(hash_bytes(path0))) { first = sources.module_paths(f0).display_path; }
            let second = path1;
            if (f1 := begun_at.get(hash_bytes(path1))) { second = sources.module_paths(f1).display_path; }
            const args: [3][]const u8 = [
                names_written.items[i].public_path.items,
                first,
                second,
            ];
            let diag = Diagnostic.init(allocator, .WorkerFilesGoByOnePath, null, args[0..])?;
            said.append(move diag)?;
        }
        i = j;
    }
    return EntryPointAliasesResult{
        aliases: aliases, diagnostics: said,
    };
}

pub fn gets_at_module_loader(files: *const ProgramFiles, file: FileId, builtins: *const ResolvedBuiltins): bool {
    const tables_of_loaders: [3]BuiltinId = [
        BUILTIN_MODULE_REQUIRE_EXTENSIONS,
        BUILTIN_MODULE_REQUIRE_PROTOTYPE_EXTENSIONS,
        BUILTIN_NODE_MODULE_EXTENSIONS,
    ];
    for (id of builtins.mentioned) {
        const canon = canonical_builtin_id(id);
        if (canon == canonical_builtin_id(BUILTIN_NODE_MODULE)) {
            let holds_object = false;
            const expr_count = files.hir(file).exprs.len;
            let expr_idx: u32 = 0;
            while (expr_idx < expr_count) : (expr_idx += 1) {
                if (b := builtins.builtin_of_expression(expr_idx)) {
                    if (canonical_builtin_id(b) == canonical_builtin_id(BUILTIN_NODE_MODULE)) {
                        holds_object = true;
                        break;
                    }
                }
            }
            if (holds_object) return true;
            for (exp of builtins.exposed) {
                if (canonical_builtin_id(exp) == canonical_builtin_id(BUILTIN_NODE_MODULE)) { return true; }
            }
        } else {
            for (loader_id of tables_of_loaders) { if (canon == canonical_builtin_id(loader_id)) return true; }
            if (canon != canonical_builtin_id(BUILTIN_NODE_MODULE_CREATE_REQUIRE) && is_node_module_member(canon)) {
                return true;
            }
        }
    }
    return false;
}

pub fn may_run_code_outside_image(files: *const ProgramFiles, file: FileId): bool {
    const source_opt = files.parsed_source(file);
    if (source_opt == null) return true;
    const source = source_opt.?;
    const builtins = &source.builtins;
    if (builtins.mentions_evaluator()) return true;
    if (gets_at_module_loader(files, file, builtins)) return true;
    if (source.asks_for_original_beside_mock_flag) return true;
    return false;
}

pub fn create_runtime_modules(options: *const BuildOptions): RuntimeModules {
    let rm = RuntimeModules.init(options.load.omits_builtin_modules);
    rm.with_test_aliases(options.load.runs_tests());
    rm.with_first_texts(options.aot.takes_first_texts);
    return rm;
}

pub fn may_interpret_files(aot: AotOptions): bool {
    return aot.loads_code_from_disk && !aot.only_tests_load_code_from_disk;
}

pub fn may_evaluate_text(files: *const ProgramFiles): bool {
    for (file of files.compiled_files) {
        if (source := files.parsed_source(file)) { if (source.builtins.mentions_evaluator()) return true; }
    }
    return false;
}

pub fn find_named_workers(allocator: std.mem.Allocator, files: *const ProgramFiles): (std.array_list.Managed(FileExprPair))! {
    let out = std.array_list.Managed(FileExprPair).init(allocator);
    errdefer out.deinit();
    for (file of files.compiled_files) {
        if (source := files.parsed_source(file)) {
            for (expr of source.named_node_workers) { out.append(FileExprPair{ file: file, expr: expr })?; }
        }
    }
    return out;
}

// ============================================================================
// Build struct & Load Stage Pipeline (1:1 with impl Build in load_stage.rs)
// ============================================================================

pub struct Build {
    allocator: std.mem.Allocator, options: *const BuildOptions, provider: *const SourceProvider, platform: Platform,
    threads: usize, chosen_threads: usize?, clock: BuildClock, diagnostics: Diagnostics,
    importers: std.array_list.Managed(FileId), files_of_guesses: std.array_list.Managed(FileId),
    refused_guessed_files: std.array_list.Managed(RefusedGuessedFile),
    missing_node_workers: std.array_list.Managed(Diagnostic), resolves_that_miss: std.array_list.Managed(Diagnostic),
    started_workers: StartedWorkers, stays_in_compiled_files: bool, keeps_library_code_without_names: bool,
    retired_session_count: usize,
    static fn init(
    allocator: std.mem.Allocator, options: *const BuildOptions, provider: *const SourceProvider, platform: Platform,
    threads: usize,
    ): Build {
        return Build{
            allocator: allocator, options: options, provider: provider, platform: platform, threads: threads,
            chosen_threads: null, clock: BuildClock.init(), diagnostics: Diagnostics.init(allocator),
            importers: std.array_list.Managed(FileId).init(allocator),
            files_of_guesses: std.array_list.Managed(FileId).init(allocator),
            refused_guessed_files: std.array_list.Managed(RefusedGuessedFile).init(allocator),
            missing_node_workers: std.array_list.Managed(Diagnostic).init(allocator),
            resolves_that_miss: std.array_list.Managed(Diagnostic).init(allocator),
            started_workers: StartedWorkers.init(allocator), stays_in_compiled_files: false,
            keeps_library_code_without_names: false, retired_session_count: 0,
        };
    }
    fn load_in_new_sessions(
        *_,
    asset_reads: AssetReads, files: *const ProgramFiles, app_sources: *Sources, runtime_sources: *Sources,
    contents: *const ProgramContents, roots: *const RuntimeRoots, host: *LoadHost,
        move found: FoundByLoad,
    ): LoadedBuildSummary! {
        const res = _.load_in_sessions(asset_reads, files, app_sources, runtime_sources, contents, roots, host, move found);
        _.retired_session_count += 2;
        return res;
    }
    fn load_in_sessions(
        *_,
    asset_reads: AssetReads, files: *const ProgramFiles, app_sources: *Sources, runtime_sources: *Sources,
    contents: *const ProgramContents, roots: *const RuntimeRoots, host: *LoadHost,
        move found: FoundByLoad,
    ): LoadedBuildSummary! {
        _.clock.start(.Load);
        let steps = StepClock.init(.Load);
        if (tc := _.options.aot.thread_count) {
            _.chosen_threads = tc;
        } else { _.chosen_threads = _.threads; }
        const rm = create_runtime_modules(_.options);
        * = rm;
        let messages = LoadMessages.init(_.allocator);
        defer messages.~init();
        steps.end("disk, names of built-ins, what folds");
        return _.load_projects(asset_reads, files, app_sources, runtime_sources, contents, roots, host, &messages, move found);
    }
    fn load_projects(
        *_,
    asset_reads: AssetReads, files: *const ProgramFiles, app_sources: *Sources, runtime_sources: *Sources,
    contents: *const ProgramContents, roots: *const RuntimeRoots, host: *LoadHost, messages: *LoadMessages,
        move found: FoundByLoad,
    ): LoadedBuildSummary! {
        const options = _.options;
        let code = options.code;
        code.mocks_any_file = options.load.runs_tests();
        code.follows_paths_to_functions_of_other_files = options.load.runs_tests();
        code.looks_for_type_errors = options.aot.looks_for_type_errors;
        code.checks_dependency_sources = options.aot.dependency_type_errors != .NotChecked;
        if (asset_reads == .FinishedLater) { host.reading_in_background_after_load(); }
        const request = CompileRequest{
            entry_points: options.entry_points, code: code,
            project_origin: if (options.aot.runs_tests && !options.aot.checks_only) .TestedSource else .NoFile,
            threads: _.threads, discards_first_visits: options.aot.discards_first_visits,
            order: options.aot.check_order,
        };
        * = request;
        const summary = _.load_and_compile(asset_reads, files, app_sources, runtime_sources, contents, roots, host, messages, move found)?;
        host.finish_background_reads();
        if (asset_reads == .FinishedLater) { _.diagnostics.add_load_messages(messages)?; }
        return summary;
    }
    fn load_and_compile(
        *_,
    asset_reads: AssetReads, files: *const ProgramFiles, app_sources: *Sources, runtime_sources: *Sources,
    contents: *const ProgramContents, roots: *const RuntimeRoots, host: *LoadHost, messages: *LoadMessages,
        move found: FoundByLoad,
    ): LoadedBuildSummary! {
        let steps = StepClock.init(.Load);
        steps.end("the application");
        if (asset_reads == .FinishedLater) { read_assets(host, _.allocator)?; }
        return _.compile_loaded(files, app_sources, runtime_sources, contents, roots, host, messages, move found);
    }
    /// What fails while a file loads that only a Worker may start stops no build:
    /// the file throws where it is loaded.
    fn refuse_guessed_files(*_, files: *const ProgramFiles, host: *LoadHost)! {
        let refused = std.array_list.Managed(RefusedGuessedFile).init(_.allocator);
        errdefer {
            for (*r of refused.items) r.~init();
            refused.deinit();
        }
        for (*entry of host.failed_loads.items) {
            let matched_file: FileId? = null;
            for (file of files.compiled_files) {
                if (bytes_eql(files.file_name(file), entry.path)) {
                    matched_file = file;
                    break;
                }
            }
            if (f := matched_file) {
                if (binary_search_file_id(_.files_of_guesses.items, f)) {
                    const first = first_error_of(entry.log.items);
                    let item = RefusedGuessedFile.init(_.allocator, f, first)?;
                    refused.append(move item)?;
                    warn_instead_of_errors(&entry.log)?;
                }
            }
            host.say(entry.log.items)?;
            entry.~init();
        }
        host.failed_loads.clearRetainingCapacity();
        for (file of _.files_of_guesses.items) {
            if (source := files.parsed_source(file)) {
                if (source.diagnostics.len > 0) {
                    let item = RefusedGuessedFile.init(_.allocator, file, source.diagnostics[0].message)?;
                    refused.append(move item)?;
                }
            }
        }
        sort_refused_guessed(refused.items);
        dedup_refused_guessed(&refused);
        for (*old of _.refused_guessed_files.items) old.~init();
        _.refused_guessed_files.deinit();
        _.refused_guessed_files = refused;
    }
    fn compile_loaded(
        *_,
    files: *const ProgramFiles, app_sources: *Sources, runtime_sources: *Sources, contents: *const ProgramContents,
    roots: *const RuntimeRoots, host: *LoadHost, messages: *const LoadMessages,
        move found: FoundByLoad,
    ): LoadedBuildSummary! {
        const options = _.options;
        let steps = StepClock.init(.Load);
        steps.end("contents of the program");
        _.importers.appendSlice(contents.importers)?;
        _.refuse_guessed_files(files, host)?;
        _.diagnostics.add_load_messages(messages)?;
        let serves_unseen_code = options.can_load_code_at_run_time() || _.keeps_library_code_without_names;
        let any_outside = false;
        for (file of files.compiled_files) {
            const rejects = file < contents.rejects_uncompiled_code.len && contents.rejects_uncompiled_code[file];
            if (!rejects && may_run_code_outside_image(files, file)) {
                any_outside = true;
                break;
            }
        }
        const stays_beside_imports = options.aot.only_tests_load_code_from_disk
            && !options.can_load_code_at_run_time()
            && !contents.loads_code_on_disk_by_unknown_path
            && !contents.any_module_loads_again
            && !contents.reads_files_from_disk
            && !any_outside;
        const further = FurtherLibraryCode{
            may_interpret_files: may_interpret_files(options.aot), leaves_compiled_files: !stays_beside_imports,
            serves_unseen_code: serves_unseen_code, loads_code_from_disk: options.aot.loads_code_from_disk,
            has_file_that_asks_for_it: host.has_unseen_code_asker_flag,
        };
        * = further;
        _.stays_in_compiled_files = stays_beside_imports && !roots.imports_uncompiled_code;
        const evaluates_text = options.aot.loads_code_from_disk
            && !options.load.runs_tests()
            && may_evaluate_text(files);
        let rt_inputs = _.create_runtime_load_inputs(roots, contents, evaluates_text)?;
        defer rt_inputs.~init();
        if (lost := host.file_lost_other_levels) {
            let msg = std.array_list.Managed(u8).init(_.allocator);
            defer msg.deinit();
            msg.appendSlice("only at the depth of the disk does the code of a Worker lead to ")?;
            msg.appendSlice(lost)?;
            let err_obj = LoadFault.create(_.allocator, .Load, msg.items)?;
            _.diagnostics.add_internal_error(move err_obj)?;
            return error.LoadStageFailed;
        }
        steps.end("roots of the library");
        steps.end("freeze the application beside the load of the library");
        * = runtime_sources;
        if (_.diagnostics.has_error) return error.LoadStageFailed;
        app_sources.find_files_left_on_disk(files, _.provider)?;
        steps.end("freeze the library, paths across the projects");
        const view = ProgramView{ files: files, sources: app_sources };
        if (!options.load.runs_tests()) {
            let unknown_workers = find_unknown_node_workers(_.allocator, files, contents, _.started_workers.names_left_out.items)?;
            defer unknown_workers.deinit();
            for (*d of unknown_workers.items) {
                let copy = Diagnostic.init(_.allocator, d.code, d.span, &[])?;
                for (arg of d.arguments.items) {
                    let a = DiagnosticArg.from_slice(_.allocator, arg.bytes.items)?;
                    copy.arguments.append(move a)?;
                }
                _.diagnostics.add(move copy)?;
                d.~init();
            }
            if (!options.aot.checks_only) {
                let missing = find_missing_node_workers(_.allocator, files, contents)?;
                for (*old of _.missing_node_workers.items) old.~init();
                _.missing_node_workers.deinit();
                _.missing_node_workers = missing;
            }
        }
        if (!options.aot.checks_only && !options.aot.runs_in_place) {
            warn_of_files_left_out_by_patterns(_.allocator, &_.diagnostics, &view, host)?;
            warn_about_typed_files(_.allocator, &_.diagnostics, &view, host)?;
            warn_of_guesses_left_out(_.allocator, &_.diagnostics, &view, host)?;
            warn_of_types_unread_at_loads(&_.diagnostics, &view)?;
            if (!options.aot.loads_code_from_disk) {
                warn_of_names_unread_at_loads_found_late(&_.diagnostics, &view)?;
                warn_of_folders_unread_at_resolves(_.allocator, &_.diagnostics, &view, host)?;
                warn_of_made_requires_that_go_out_of_sight(&_.diagnostics, &view)?;
                let missed = find_resolves_that_miss(_.allocator, &view, host)?;
                for (*old of _.resolves_that_miss.items) old.~init();
                _.resolves_that_miss.deinit();
                _.resolves_that_miss = missed;
            }
        }
        const ignore_opts = IgnoreCommentOptions{
            should_report_stale: !options.aot.checks_only && !options.aot.runs_in_place && !options.aot.loads_code_from_disk,
            should_list_silenced: (options.aot.explain & EXPLAIN_TEXT) != 0,
        };
        _.diagnostics.read_ignore_comments(&view, ignore_opts);
        let followed_pos = find_worker_positions(_.allocator, files, app_sources, contents.followed_workers.items)?;
        for (*old of _.started_workers.followed_at.items) old.~init();
        _.started_workers.followed_at.deinit();
        _.started_workers.followed_at = followed_pos;
        if (options.aot.loads_code_from_disk) {
            let named_workers = find_named_workers(_.allocator, files)?;
            defer named_workers.deinit();
            let named_pos = find_worker_positions(_.allocator, files, app_sources, named_workers.items)?;
            for (*old of _.started_workers.named_at.items) old.~init();
            _.started_workers.named_at.deinit();
            _.started_workers.named_at = named_pos;
        }
        if (!options.aot.checks_only) {
            _.started_workers.code = code_of_workers(contents);
            _.started_workers.levels_above_root = app_sources.levels_above_root();
            let written_copy = std.array_list.Managed(EntryPointPaths).init(_.allocator);
            errdefer {
                for (*n of written_copy.items) n.~init();
                written_copy.deinit();
            }
            for (item of found.names_written.items) {
                let c = item.clone(_.allocator)?;
                written_copy.append(move c)?;
            }
            let alias_res = collect_entry_point_aliases(
                _.allocator,
                files,
                app_sources,
                count_folders(options.root_directory),
                move written_copy,
            )?;
            defer alias_res.~init();
            for (*old of _.started_workers.names.items) old.~init();
            _.started_workers.names.clearRetainingCapacity();
            for (item of alias_res.aliases.items) {
                let c = item.clone(_.allocator)?;
                _.started_workers.names.append(move c)?;
            }
            _.started_workers.names_of_loads.clearRetainingCapacity();
            _.started_workers.names_of_loads.appendSlice(found.names_of_loads.items)?;
            for (d of alias_res.diagnostics.items) {
                let copy = Diagnostic.init(_.allocator, d.code, d.span, &[])?;
                for (arg of d.arguments.items) {
                    let a = DiagnosticArg.from_slice(_.allocator, arg.bytes.items)?;
                    copy.arguments.append(move a)?;
                }
                _.diagnostics.add(move copy)?;
            }
            if (_.diagnostics.has_error) return error.LoadStageFailed;
        }
        steps.end("other names of entry points");
        return LoadedBuildSummary{
            code_loaded_at_run_time: rt_inputs.code_loaded_at_run_time,
            keeps_library_code_without_names: roots.keeps_code_without_names,
            holds_what_unseen_code_finds: roots.holds_what_unseen_code_finds,
            may_ask_module_loader: roots.may_ask_module_loader,
            holds_it_for_uses_of_files_alone: roots.holds_it_for_uses_of_files_alone,
            is_held_only_for_loads_by_unknown_names: roots.is_held_only_for_loads_by_unknown_names,
            stays_in_compiled_files: _.stays_in_compiled_files, worker_code: _.started_workers.code,
        };
    }
    fn create_runtime_load_inputs(roots: *const RuntimeRoots, contents: *const ProgramContents, evaluates_text: bool): RuntimeLoadInputs! {
        const options = _.options;
        const is_told_of_code = options.can_load_code_at_run_time() || roots.imports_uncompiled_code;
        const makes_names = evaluates_text
            || contents.loads_by_unknown_path
            || (contents.loads_by_unknown_name && !options.load.runs_tests());
        let code_loaded: CodeLoadedAtRunTime = .None;
        if (is_told_of_code) {
            code_loaded = .Announced;
        } else if (makes_names && options.aot.loads_code_from_disk) { code_loaded = .ByUnknownNamesAlone; }
        const can_load_code = code_loaded != .None;
        const reads_all = can_load_code || roots.holds_what_unseen_code_finds;
        const facts = ProgramFacts{
            can_load_code_at_run_time: can_load_code,
            can_load_addons_at_run_time: can_load_code
                || (contents.loads_by_unknown_path
                    && (options.aot.only_tests_load_code_from_disk || contents.embeds_addon_as_file)),
            can_be_cluster_worker: roots.imports_cluster || can_load_code,
            can_replace_builtins: contents.can_replace_builtins_flag,
            can_replace_builtin_functions: contents.can_replace_builtin_functions_flag,
            can_replace_prototype_functions: contents.can_replace_prototype_functions_flag,
            process_reaches_code_on_its_prototypes: can_load_code || contents.process_reaches_code_on_its_prototypes,
            warnings_load_events: can_load_code
                || contents.loads_by_unknown_name
                || contents.inspects_prototype_chain_of_process
                || roots.loads_events,
            can_load_node_path: can_load_code || contents.loads_by_unknown_name || roots.loads_path,
            takes_first_texts: options.aot.takes_first_texts,
        };
        let tsconfig_buf = std.array_list.Managed(u8).init(_.allocator);
        errdefer tsconfig_buf.deinit();
        tsconfig_buf.appendSlice(VIRTUAL_ROOT)?;
        tsconfig_buf.appendSlice("tsconfig.json")?;
        let root_trimmed = VIRTUAL_ROOT;
        if (bytes_ends_with(root_trimmed, "/")) { root_trimmed = root_trimmed[0 .. root_trimmed.len - 1]; }
        let code = CodeOptions.bun_run(root_trimmed);
        code.tsconfig_override = tsconfig_buf.items;
        return RuntimeLoadInputs{
            facts: facts, code: code, tsconfig_buf: tsconfig_buf, reads_types: reads_all || roots.asks_count > 0,
            has_reach_tracker: !reads_all, code_loaded_at_run_time: code_loaded,
        };
    }
    fn create_runtime_request(inputs: *const RuntimeLoadInputs, root_paths: []const []const u8): CompileRequest {
        return CompileRequest{
            entry_points: root_paths, code: inputs.code, project_origin: .Runtime, threads: _.threads,
            discards_first_visits: _.options.aot.discards_first_visits, order: _.options.aot.check_order,
        };
    }
    fn create_freeze_input(files: *const ProgramFiles, roots: (*const RuntimeRoots)?, found_entry_points: []const FoundEntryPoint): FreezeInput {
        const is_runtime = roots != null;
        let host_loaded: []const u32 = &[];
        let named_rt: []const u32 = &[];
        if (r := roots) {
            host_loaded = r.host_loaded_modules;
            named_rt = r.modules_named_at_run_time;
        }
        return FreezeInput{
            project: if (is_runtime) .Runtime else .Application, files: files, options: _.options,
            host_loaded_modules: host_loaded, modules_named_at_run_time: named_rt,
            found_entry_points: found_entry_points, levels_above_root: null,
        };
    }
    fn stop_at_internal_error(*_, internal: LoadFault?)! {
        if (e := internal) {
            _.diagnostics.add_internal_error(move e)?;
            return error.LoadStageFailed;
        }
    }
    ~init() {
        _.diagnostics.~init();
        _.importers.deinit();
        _.files_of_guesses.deinit();
        for (*r of _.refused_guessed_files.items) r.~init();
        _.refused_guessed_files.deinit();
        for (*m of _.missing_node_workers.items) m.~init();
        _.missing_node_workers.deinit();
        for (*r of _.resolves_that_miss.items) r.~init();
        _.resolves_that_miss.deinit();
        _.started_workers.~init();
    }
}

// ============================================================================
// Pure utility helpers (formatting, path manipulation, sorting, searching)
// ============================================================================

pub fn format_byte_size(bytes: u64, buf: []u8): []const u8 {
    if (bytes >= 1024 * 1024) {
        const mb = bytes / (1024 * 1024);
        return std.fmt.bufPrint(buf, "{d} MB", .{ mb }) catch "";
    }
    if (bytes >= 1024) {
        const kb = bytes / 1024;
        return std.fmt.bufPrint(buf, "{d} KB", .{ kb }) catch "";
    }
    return std.fmt.bufPrint(buf, "{d} B", .{ bytes }) catch "";
}

pub fn parent_directory(path: []const u8): []const u8 {
    let i = path.len;
    while (i > 0) {
        i -= 1;
        if (path[i] == '/' || path[i] == '\\') {
            if (i == 0) return path[0..1];
            return path[0..i];
        }
    }
    return "";
}

pub fn count_folders(path: []const u8): usize {
    let count: usize = 0;
    let in_seg = false;
    for (b of path) {
        if (b == '/' || b == '\\') {
            in_seg = false;
        } else if (!in_seg) {
            in_seg = true;
            count += 1;
        }
    }
    return count;
}

pub fn spell_with_other_levels(
    allocator: std.mem.Allocator,
    root: []const u8,
    name: []const u8,
    levels_during_load: usize,
    levels_now: usize,
): (std.array_list.Managed(u8))! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    if (levels_during_load == levels_now || root.len == 0) {
        out.appendSlice(name)?;
        return out;
    }
    if (bytes_starts_with(name, root)) {
        out.appendSlice(root)?;
        if (levels_now > levels_during_load) {
            let extra = levels_now - levels_during_load;
            while (extra > 0) : (extra -= 1) { out.appendSlice("/..")?; }
        }
        out.appendSlice(name[root.len..])?;
        return out;
    }
    out.appendSlice(name)?;
    return out;
}

pub fn source_path_of_into(out: *std.array_list.Managed(u8), path: []const u8)! {
    for (b of path) { out.append(if (b == '\\') '/' else b)?; }
}

pub fn first_error_of(log: []const u8): []const u8 {
    let i: usize = 0;
    while (i < log.len) : (i += 1) { if (log[i] == '\n') return log[0..i]; }
    return log;
}

pub fn warn_instead_of_errors(log: *std.array_list.Managed(u8))! {
    const needle = "error:";
    let i: usize = 0;
    while (i + needle.len <= log.items.len) : (i += 1) {
        if (bytes_eql(log.items[i .. i + needle.len], needle)) {
            log.items[i] = 'w';
            log.items[i + 1] = 'a';
            log.items[i + 2] = 'r';
            log.items[i + 3] = 'n';
            log.items[i + 4] = ' ';
            log.items[i + 5] = ':';
        }
    }
}

fn bytes_eql(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) { if (a[i] != b[i]) return false; }
    return true;
}

fn bytes_cmp(a: []const u8, b: []const u8): i8 {
    const min_len = if (a.len < b.len) a.len else b.len;
    let i: usize = 0;
    while (i < min_len) : (i += 1) {
        if (a[i] < b[i]) return -1;
        if (a[i] > b[i]) return 1;
    }
    if (a.len < b.len) return -1;
    if (a.len > b.len) return 1;
    return 0;
}

fn bytes_starts_with(haystack: []const u8, prefix: []const u8): bool {
    if (prefix.len > haystack.len) return false;
    return bytes_eql(haystack[0..prefix.len], prefix);
}

fn bytes_ends_with(haystack: []const u8, suffix: []const u8): bool {
    if (suffix.len > haystack.len) return false;
    return bytes_eql(haystack[haystack.len - suffix.len .. haystack.len], suffix);
}

fn hash_bytes(bytes: []const u8): u64 {
    let h: u64 = 0xcbf29ce484222325;
    for (b of bytes) {
        h ^= b;
        h *%= 0x100000001b3;
    }
    return h;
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

fn entry_point_paths_less(a: *const EntryPointPaths, b: *const EntryPointPaths): bool {
    const c = bytes_cmp(a.public_path.items, b.public_path.items);
    if (c != 0) return c < 0;
    return bytes_cmp(a.source_path.items, b.source_path.items) < 0;
}

fn sort_entry_point_paths(slice: []EntryPointPaths) {
    let i: usize = 1;
    while (i < slice.len) : (i += 1) {
        const key = slice[i];
        let j: usize = i;
        while (j > 0 && entry_point_paths_less(&key, &slice[j - 1])) {
            slice[j] = slice[j - 1];
            j -= 1;
        }
        slice[j] = key;
    }
}

fn dedup_entry_point_paths(list: *std.array_list.Managed(EntryPointPaths)) {
    if (list.items.len <= 1) return;
    let write_i: usize = 1;
    let read_i: usize = 1;
    while (read_i < list.items.len) : (read_i += 1) {
        const prev = &list.items[write_i - 1];
        const cur = &list.items[read_i];
        if (bytes_eql(prev.public_path.items, cur.public_path.items)
            && bytes_eql(prev.source_path.items, cur.source_path.items))
        {
            cur.~init();
        } else {
            list.items[write_i] = cur.*;
            write_i += 1;
        }
    }
    list.items.len = write_i;
}

fn sort_refused_guessed(slice: []RefusedGuessedFile) {
    let i: usize = 1;
    while (i < slice.len) : (i += 1) {
        const key = slice[i];
        let j: usize = i;
        while (j > 0 && slice[j - 1].file > key.file) {
            slice[j] = slice[j - 1];
            j -= 1;
        }
        slice[j] = key;
    }
}

fn dedup_refused_guessed(list: *std.array_list.Managed(RefusedGuessedFile)) {
    if (list.items.len <= 1) return;
    let write_i: usize = 1;
    let read_i: usize = 1;
    while (read_i < list.items.len) : (read_i += 1) {
        if (list.items[write_i - 1].file == list.items[read_i].file) {
            list.items[read_i].~init();
        } else {
            list.items[write_i] = list.items[read_i];
            write_i += 1;
        }
    }
    list.items.len = write_i;
}
