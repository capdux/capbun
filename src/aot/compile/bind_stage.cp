// Source: bun-v1.5.0 src/aot/compile/bind_stage.rs | Eco: decouple
pub const FileId = u32;
pub const ExprId = u32;
pub const StmtId = u32;
pub const FnId = u32;
pub const SymbolId = u32;
pub const Atom = u32;
pub const CallId = u32;
pub const VarDeclId = u32;
pub const CaseId = u32;
pub const PropId = u32;
pub const ParamId = u32;
pub const SyntheticId = u32;
pub const BuiltinId = u16;
pub const NO_FILE: FileId = std.math.maxInt(u32);
pub const EXPLAIN_TEXT: u8 = 1 << 0;
pub const EXPLAIN_JSON: u8 = 1 << 1;
pub const FN_FLAG_USES_ARGUMENTS: u32 = 1 << 0;
pub const PARAM_FLAG_REST: u32 = 1 << 0;
pub const BUILTIN_RESETS_MODULES: BuiltinId = 300;
pub const JSON_PARSE_ERROR_FOR_BLANK_TEXT: []const u8 = "JSON Parse error: Unexpected EOF";
pub enum Stage { BindModules }
pub enum ProjectId { Application, Runtime }
pub enum Platform { Linux, MacOs, Windows }
pub enum CompiledOutput { WithRuntime, ProgramFile }
pub enum Loader { Js, Ts, Json, Html, Text, File, Wasm, Napi, Other }
pub enum ModuleKind { EsModule, CommonJs, SourceText, Data, Other }
pub enum Shape { EsModule, Names, Value, AsToday }
pub enum ModuleRequestKind { Import, Require, DynamicImport, Other }
pub enum CodeImportKind { Import, Require, Other }
pub enum PathAccess { Query, Contents }
pub enum DiskUse { Program, WorkingFolder, Other }
pub enum FoundBecause { MayStartWorker, SureWorker, Other }
pub enum RuntimeModule { BunTest, NodePath, NodeFs, Other }
pub enum CommonJsVariable { Dirname, Filename, Module, Exports, Require }
pub enum ReferentCertainty { Proven, Possible, Unknown }
pub enum DiagnosticCode {
    ModulesLoadAgainUncompiled,
    DataFilesFoundByPattern,
    NamedFilesEmbedded,
    TextOfCodeEmbedded,
    FileEmbeddedImplicitly,
    EmbeddedFileUnreachable,
    FileBehindAssetSymlink,
    UnembeddedFileRead,
    NamedPathNotEmbedded,
    PathNeededOnDisk,
    FolderListedInPart,
    SearchMissesPackageJson,
    LoaderFunctionNotAsked,
    DeletionFromModuleCacheDoesNothing,
    EntryStoredInModuleCacheIsNotAsked,
    ModuleCacheIsHandedOn,
    ModuleFailure,
    FoldError,
    LoadMessage,
}
pub struct Sym { file: FileId, id: SymbolId }
pub struct FunctionRef { file: FileId, function: FnId }
pub struct FileExprPair { file: FileId, expr: ExprId }
pub struct ImporterTargetPair { importer: FileId, target: FileId }
pub struct FileAtomPair { operand: ExprId, atom: Atom }
pub struct ExprPatternTriple { operand: ExprId, prefix: Atom, suffix: Atom }
pub struct WorkerStartTriple { file: FileId, at: ExprId, entry_point: FileId }
pub struct SpanRange { start: u32, end: u32 }
pub union(enum) ModuleRef {
    File: FileId,
    Facade: FileId,
    Builtin: u32,
    Other,
    fn eql(other: ModuleRef): bool {
        return switch (_) {
            .File a => switch (other) { .File b => a == b, else => false },
            .Facade a => switch (other) { .Facade b => a == b, else => false },
            .Builtin a => switch (other) { .Builtin b => a == b, else => false },
            .Other => switch (other) { .Other => true, else => false },
        };
    }
}
pub struct ModuleRequest { target: ModuleRef, kind: ModuleRequestKind }
pub union(enum) CodeAnswer { File: FileId, External, NotFound, ComputedModules: []const FileId, Other, }
pub union(enum) ImportSiteKind {
    Require: ExprId,
    RequireResolve: ExprId,
    StaticImport,
    DynamicImport,
    Other,
    fn loads_module(): bool {
        return switch (_) {
            .Require, .StaticImport, .DynamicImport => true,
            .RequireResolve, .Other => false,
        };
    }
}
pub union(enum) Binding { Symbol: SymbolId, CommonJs: CommonJsVariable, Free, Other, }
pub union(enum) ImportBinding {
    Local,
    Variable: Sym,
    Builtin: BuiltinId,
    CapturedBuiltin: BuiltinId,
    BuiltinMember: BuiltinId,
    Namespace: ModuleRef,
    NamespaceRead: ModuleRef,
    Exports: ModuleRef,
    Synthetic: SyntheticId,
    Other,
}
pub union(enum) BindingInitializer { Expression: ExprId, PatternProperty: ExprId, None, }
pub union(enum) StaticReferent { Function: FunctionRef, Builtin: BuiltinId, Unknown, }
pub struct ResolvedReferent { referent: StaticReferent, certainty: ReferentCertainty }
pub union(enum) Parent { Expr: ExprId, Stmt: StmtId, VarInit: VarDeclId, Case: CaseId, Prop: PropId, FnBody: FnId, None, }
pub union(enum) FnOwner { Expr: ExprId, Stmt: StmtId, Other }
pub union(enum) PatKind { Ident: Atom, Other }
pub union(enum) MemberKey { Name: Atom, PrivateName: Atom, Computed: ExprId }
pub union(enum) ConstantVal { Str: Atom, Bool: bool, Other }
pub union(enum) FoldedValue { Constant: ConstantVal, ConstantOutsideDeadZone: ConstantVal, Unknown }
pub union(enum) NodeData { Expr: ExprId, Stmt: StmtId }
pub union(enum) SiteAnswer { Module: ModuleRef, Other }
pub struct DotExpr { obj: ExprId, name: Atom }
pub struct IndexExpr { obj: ExprId, index: ExprId }
pub struct AssignExpr { has_op: bool, target: ExprId, value: ExprId }
pub struct CallExpr { callee: ExprId, args_start: u32, args_len: u32 }
pub union(enum) ExprKind {
    Call: CallId,
    New: CallId,
    Fn: FnId,
    Dot: DotExpr,
    Index: IndexExpr,
    Assign: AssignExpr,
    Ident: Atom,
    Spread: ExprId,
    TypeAssertion: ExprId,
    Other,
}
pub union(enum) StmtKind { Fn: FnId, Other }
pub struct HirExpr { kind: ExprKind, pos: u32, end: u32 }
pub struct HirStmt { kind: StmtKind, pos: u32, end: u32 }
pub struct HirPat { kind: PatKind }
pub struct HirParam { pat: ParamId, has_default: bool, flags: u32 }
pub struct HirFn { params_start: u32, params_len: u32 }
pub struct MemberKeyResult { obj: ExprId, key: MemberKey }
pub struct Span {
    file: FileId, start: u32, end: u32,
    static fn of_node(hir: Hir, file: FileId, node: NodeData): Span {
        const r = range_of_node(hir, node);
        return Span{ file: file, start: r.start, end: r.end };
    }
}
pub fn range_of_node(hir: Hir, node: NodeData): SpanRange {
    return switch (node) {
        .Expr id => if (id < hir.exprs.len) SpanRange{ start: hir.exprs[id].pos, end: hir.exprs[id].end } else SpanRange{ start: 0, end: 0 },
        .Stmt id => if (id < hir.stmts.len) SpanRange{ start: hir.stmts[id].pos, end: hir.stmts[id].end } else SpanRange{ start: 0, end: 0 },
    };
}
pub struct DiagnosticArg {
    bytes: std.array_list.Managed(u8),
    static fn from_slice(allocator: std.mem.Allocator, text: []const u8): DiagnosticArg! {
        let out = std.array_list.Managed(u8).init(allocator); errdefer out.deinit();
        out.appendSlice(text)?;
        return DiagnosticArg{ bytes: out };
    }
    ~init() { _.bytes.deinit(); }
}
pub struct Diagnostic {
    code: DiagnosticCode, span: Span?, arguments: std.array_list.Managed(DiagnosticArg),
    static fn init(allocator: std.mem.Allocator, code: DiagnosticCode, span: Span?, args: []const []const u8): Diagnostic! {
        let list = std.array_list.Managed(DiagnosticArg).init(allocator);
        errdefer { for (*a of list.items) a.~init(); list.deinit(); }
        for (arg of args) { let owned = DiagnosticArg.from_slice(allocator, arg)?; list.append(move owned)?; }
        return Diagnostic{ code: code, span: span, arguments: list };
    }
    fn clone(allocator: std.mem.Allocator): Diagnostic! {
        let out = Diagnostic.init(allocator, _.code, _.span, &[])?; errdefer out.~init();
        for (arg of _.arguments.items) { let a = DiagnosticArg.from_slice(allocator, arg.bytes.items)?; out.arguments.append(move a)?; }
        return out;
    }
    ~init() { for (*a of _.arguments.items) a.~init(); _.arguments.deinit(); }
}
pub struct Diagnostics {
    items: std.array_list.Managed(Diagnostic), silenced_forgiven: usize,
    static fn init(allocator: std.mem.Allocator): Diagnostics {
        return Diagnostics{ items: std.array_list.Managed(Diagnostic).init(allocator), silenced_forgiven: 0 };
    }
    fn add(*_, move diag: Diagnostic)! { _.items.append(move diag)?; }
    static fn render(allocator: std.mem.Allocator, diag: *const Diagnostic): (std.array_list.Managed(u8))! {
        let out = std.array_list.Managed(u8).init(allocator); errdefer out.deinit();
        if (diag.arguments.items.len > 0) { out.appendSlice(diag.arguments.items[0].bytes.items)?; }
        return out;
    }
    fn forgive_unasked_comments(*_, count: usize) { _.silenced_forgiven += count; }
    ~init() { for (*d of _.items.items) d.~init(); _.items.deinit(); }
}
pub struct StepClock {
    stage: Stage, steps_recorded: u32,
    static fn init(stage: Stage): StepClock { return StepClock{ stage: stage, steps_recorded: 0 }; }
    fn end(*_, label: []const u8) { * = label; _.steps_recorded += 1; }
}
pub struct AtomTable {
    entries: []const []const u8,
    fn bytes(atom: Atom): []const u8 { return if (atom < _.entries.len) _.entries[atom] else ""; }
}
pub struct Hir {
    exprs: []const HirExpr, stmts: []const HirStmt, calls: []const CallExpr, call_args: []const ExprId,
    pats: []const HirPat, params: []const HirParam, fns: []const HirFn, text: []const u8,
    fn skip_type_assertions(expr: ExprId): ExprId {
        let cur = expr;
        let guard: usize = 0;
        while (cur < _.exprs.len && guard < 64) : (guard += 1) {
            switch (_.exprs[cur].kind) {
                .TypeAssertion inner => { cur = inner; },
                else => return cur,
            }
        }
        return cur;
    }
    fn type_assertion_operand(expr: ExprId): ExprId? {
        if (expr >= _.exprs.len) return null;
        return switch (_.exprs[expr].kind) { .TypeAssertion inner => inner, else => null };
    }
    fn member_key(expr: ExprId): MemberKeyResult? {
        if (expr >= _.exprs.len) return null;
        return switch (_.exprs[expr].kind) {
            .Dot d => MemberKeyResult{ obj: d.obj, key: MemberKey{ Name: d.name } },
            .Index idx => MemberKeyResult{ obj: idx.obj, key: MemberKey{ Computed: idx.index } },
            else => null,
        };
    }
    fn index_member_key(expr: ExprId): MemberKey { return MemberKey{ Computed: expr }; }
    fn call_arg_slice(call: CallId): []const ExprId {
        if (call >= _.calls.len) return &[];
        const c = _.calls[call];
        const s: usize = c.args_start;
        const e: usize = s + c.args_len;
        if (e > _.call_args.len) return &[];
        return _.call_args[s..e];
    }
    fn fn_param_slice(func: FnId): []const HirParam {
        if (func >= _.fns.len) return &[];
        const f = _.fns[func];
        const s: usize = f.params_start;
        const e: usize = s + f.params_len;
        if (e > _.params.len) return &[];
        return _.params[s..e];
    }
}
pub struct ConstantEntry { expr: ExprId, value: FoldedValue }
pub struct Decisions {
    dead_stmts: []const StmtId, dead_exprs: []const ExprId, constants: []const ConstantEntry,
    fn constant(expr: ExprId): FoldedValue {
        for (c of _.constants) { if (c.expr == expr) return c.value; }
        return .Unknown;
    }
}
pub struct NamedPath { operand: ExprId, path: Atom, callee: ExprId?, needed_on_disk: DiskUse?, is_passed_to_package: bool }
pub struct OwnUrlArgument { function: SymbolId, place: u32, property: Atom?, argument: ExprId }
pub struct CallerRelativeRead { function: SymbolId, place: u32, property: Atom?, path: Atom, access: PathAccess }
pub struct OwnFolderArg { operand: ExprId, callee: ExprId? }
pub struct ImportSite { kind: ImportSiteKind, specifier_node: ExprId }
pub struct FileAnalysis {
    import_sites: []const ImportSite, decisions: Decisions, unknown_path_reads: []const ExprId,
    own_folder_arguments: []const OwnFolderArg, own_url_arguments: []const OwnUrlArgument,
    caller_relative_reads: []const CallerRelativeRead, module_relative_reads: []const FileAtomPair,
    module_relative_patterns: []const ExprPatternTriple, reads_ruled_out: []const FileAtomPair,
    patterns_ruled_out: []const ExprPatternTriple, reads_below_working_folder: []const FileAtomPair,
    named_paths: []const NamedPath, kept_paths: []const FileAtomPair, folders_entered: []const FileAtomPair,
    path_listings: []const ExprId, path_queries: []const ExprId, reading_functions: []const SymbolId,
    paths_created: []const Atom, web_assembly_names: []const FileAtomPair, error_count: usize,
    fn import_site_of_call(call_expr: ExprId): usize? {
        let i: usize = 0;
        while (i < _.import_sites.len) : (i += 1) {
            switch (_.import_sites[i].kind) {
                .Require e => { if (e == call_expr) return i; },
                .RequireResolve e => { if (e == call_expr) return i; },
                else => {},
            }
        }
        return null;
    }
}
pub struct BoundFnInfo { owner: FnOwner, flags: u32 }
pub struct IdentBindingEntry { expr: ExprId, binding: Binding }
pub struct BoundFile {
    expr_bindings: []const Binding, ident_bindings: []const IdentBindingEntry, parent_exprs: []const Parent,
    parent_stmts: []const Parent, var_stmt: []const StmtId, case_stmt: []const StmtId, prop_owner: []const ExprId,
    fns: []const BoundFnInfo, param_symbols: []const SymbolId, stable_symbols: []const bool,
    symbol_initializers: []const BindingInitializer, has_eval_scopes: bool,
    fn binding(expr: ExprId): Binding { return if (expr < _.expr_bindings.len) _.expr_bindings[expr] else .Other; }
    fn parent_of_expr(expr: ExprId): Parent { return if (expr < _.parent_exprs.len) _.parent_exprs[expr] else .None; }
    fn parent_of_stmt(stmt: StmtId): Parent { return if (stmt < _.parent_stmts.len) _.parent_stmts[stmt] else .None; }
    fn function_flags(func: FnId): u32 { return if (func < _.fns.len) _.fns[func].flags else 0; }
    fn declared_param_symbol(pat: ParamId): SymbolId { return if (pat < _.param_symbols.len) _.param_symbols[pat] else 0; }
    fn is_stable_binding(sym: SymbolId): bool { return sym < _.stable_symbols.len && _.stable_symbols[sym]; }
    fn binding_initializer(sym: SymbolId): BindingInitializer { return if (sym < _.symbol_initializers.len) _.symbol_initializers[sym] else .None; }
}
pub struct ExprBuiltinEntry { expr: ExprId, builtin: BuiltinId }
pub struct ResolvedBuiltins {
    expr_builtins: []const ExprBuiltinEntry, passes_cache_exprs: []const ExprId, loses_sight_of_cache: bool,
    fn builtin_of_expression(expr: ExprId): BuiltinId? {
        for (e of _.expr_builtins) { if (e.expr == expr) return e.builtin; }
        return null;
    }
    fn passes_module_cache(expr: ExprId): bool { return binary_search_u32(_.passes_cache_exprs, expr); }
}
pub struct RefusedPlace { loader: Loader, line: u32, column: u32, offset: u32, length: u32 }
pub struct ParsedSource {
    builtins: ResolvedBuiltins, refused_at: RefusedPlace?, parse_failure: ([]const u8)?,
    said_where_type_is_written: ([]const u8)?, plugin_module_path: ([]const u8)?,
}
pub struct CompiledFile {
    file: FileId, file_name: []const u8, hir: Hir, analysis: FileAnalysis, bound: BoundFile,
    parsed: ParsedSource?, code_answers: []const CodeAnswer, has_answers: bool,
}
pub struct ProgramFiles {
    compiled_files: []const FileId, entry_points: []const FileId, modules: []const CompiledFile, atoms: AtomTable,
    fn file_name(file: FileId): []const u8 { return if (file < _.modules.len) _.modules[file].file_name else ""; }
    fn hir(file: FileId): Hir { return _.modules[file].hir; }
    fn analysis(file: FileId): FileAnalysis { return _.modules[file].analysis; }
    fn bound(file: FileId): BoundFile { return _.modules[file].bound; }
    fn parsed_source(file: FileId): ParsedSource? { return if (file < _.modules.len) _.modules[file].parsed else null; }
    fn compiled(file: FileId): CompiledFile? { return if (file < _.modules.len) _.modules[file] else null; }
    fn find_by_path(path: []const u8): FileId? {
        for (file of _.compiled_files) { if (bytes_eql(_.file_name(file), path)) return file; }
        return null;
    }
}
pub struct ModulePaths { display_path: []const u8, public_path: []const u8, diagnostic_path: []const u8 }
pub struct FileMetaSource { paths: ModulePaths, loader: Loader, is_data: bool, has_source_path: bool, byte_count: usize }
pub struct Sources {
    per_file: []const FileMetaSource, entry_point_files: []const FileId,
    fn loader(file: FileId): Loader { return if (file < _.per_file.len) _.per_file[file].loader else .Other; }
    fn is_data(file: FileId): bool { return file < _.per_file.len && _.per_file[file].is_data; }
    fn has_source_path(file: FileId): bool { return file < _.per_file.len && _.per_file[file].has_source_path; }
    fn byte_count(file: FileId): usize { return if (file < _.per_file.len) _.per_file[file].byte_count else 0; }
    fn module_paths(file: FileId): ModulePaths {
        if (file < _.per_file.len) return _.per_file[file].paths;
        return ModulePaths{ display_path: "", public_path: "", diagnostic_path: "" };
    }
    fn diagnostic_path(file: FileId): []const u8 { return _.module_paths(file).diagnostic_path; }
}
pub struct ProgramView { files: *const ProgramFiles, sources: *const Sources }
pub struct RefusedTextRecord {
    path: std.array_list.Managed(u8), is_syntax_error: bool, message: std.array_list.Managed(u8),
    line: u32, column: u32, offset: u32, length: u32,
    ~init() { _.path.deinit(); _.message.deinit(); }
}
pub struct FolderListing { folder: []const u8, entries: []const []const u8 }
pub struct WasmFileEntry { path: []const u8, bytes: []const u8 }
pub struct SymlinkEntry { path: []const u8, target: []const u8 }
pub struct SourceProvider {
    allocator: std.mem.Allocator, own_project_prefixes: []const []const u8, asset_prefixes: []const []const u8,
    package_folders: []const []const u8, excluded_folders: []const FolderListing, embeddable_folders: []const FolderListing,
    addon_libraries: []const FolderListing, wasm_files: []const WasmFileEntry, symlinks: []const SymlinkEntry,
    undecided_paths: []const []const u8, unreachable_asset_paths: []const []const u8, on_disk_paths: []const []const u8,
    manifest_miss_paths: []const []const u8, embeds_assets_flag: bool, implicitly_embedded: std.AutoHashMap(u64, void),
    kept_data_paths: std.array_list.Managed(std.array_list.Managed(u8)),
    kept_code_paths: std.array_list.Managed(std.array_list.Managed(u8)),
    refused_texts: std.array_list.Managed(RefusedTextRecord),
    deferred_warnings: std.array_list.Managed(std.array_list.Managed(u8)),
    static fn init(allocator: std.mem.Allocator): SourceProvider {
        return SourceProvider{
            allocator: allocator, own_project_prefixes: &[], asset_prefixes: &[], package_folders: &[],
            excluded_folders: &[], embeddable_folders: &[], addon_libraries: &[], wasm_files: &[],
            symlinks: &[], undecided_paths: &[], unreachable_asset_paths: &[], on_disk_paths: &[],
            manifest_miss_paths: &[], embeds_assets_flag: false, implicitly_embedded: std.AutoHashMap(u64, void).init(allocator),
            kept_data_paths: std.array_list.Managed(std.array_list.Managed(u8)).init(allocator),
            kept_code_paths: std.array_list.Managed(std.array_list.Managed(u8)).init(allocator),
            refused_texts: std.array_list.Managed(RefusedTextRecord).init(allocator),
            deferred_warnings: std.array_list.Managed(std.array_list.Managed(u8)).init(allocator),
        };
    }
    fn is_own_module_of_project(path: []const u8): bool {
        for (p of _.own_project_prefixes) { if (bytes_starts_with(path, p)) return true; }
        return false;
    }
    fn is_in_asset(path: []const u8): bool {
        for (p of _.asset_prefixes) { if (bytes_starts_with(path, p)) return true; }
        return false;
    }
    fn find_package_folder(path: []const u8): ([]const u8)? {
        for (p of _.package_folders) { if (bytes_starts_with(path, p)) return p; }
        return null;
    }
    fn is_embedded_implicitly(path: []const u8): bool { return _.implicitly_embedded.contains(hash_bytes(path)); }
    fn embed_file_implicitly(*_, entry: []const u8, module: []const u8, path: []const u8): bool! {
        * = entry; * = module;
        const h = hash_bytes(path);
        const existed = _.implicitly_embedded.contains(h);
        _.implicitly_embedded.put(h, {})?;
        return !existed;
    }
    fn embed_named_file(*_, module: []const u8, path: []const u8): bool! {
        * = module;
        const h = hash_bytes(path);
        const existed = _.implicitly_embedded.contains(h);
        _.implicitly_embedded.put(h, {})?;
        return !existed;
    }
    fn is_embeddable_only_by_asset(module: []const u8, path: []const u8): bool { * = module; return !_.is_embedded_implicitly(path) && !_.is_in_asset(path) && _.is_on_disk_path(path); }
    fn is_embedding_undecided(module: []const u8, path: []const u8): bool {
        * = module;
        for (p of _.undecided_paths) { if (bytes_eql(p, path)) return true; }
        return false;
    }
    fn is_asset_unreachable(module: []const u8, path: []const u8): bool {
        * = module;
        for (p of _.unreachable_asset_paths) { if (bytes_eql(p, path)) return true; }
        return false;
    }
    fn is_on_disk_path(path: []const u8): bool {
        for (p of _.on_disk_paths) { if (bytes_eql(p, path)) return true; }
        return false;
    }
    fn search_misses_manifest(module: []const u8, path: []const u8): bool {
        * = module;
        for (p of _.manifest_miss_paths) { if (bytes_eql(p, path)) return true; }
        return false;
    }
    fn list_excluded_folder(folder: []const u8): ([]const []const u8)? {
        for (e of _.excluded_folders) { if (bytes_eql(e.folder, folder)) return e.entries; }
        return null;
    }
    fn list_files_to_embed(folder: []const u8, recursive: bool): []const []const u8 {
        * = recursive;
        for (e of _.embeddable_folders) { if (bytes_eql(e.folder, folder)) return e.entries; }
        return &[];
    }
    fn list_libraries_beside_addon(module: []const u8): []const []const u8 {
        for (e of _.addon_libraries) { if (bytes_eql(e.folder, module)) return e.entries; }
        return &[];
    }
    fn read_web_assembly(path: []const u8): ([]const u8)? {
        for (w of _.wasm_files) { if (bytes_eql(w.path, path)) return w.bytes; }
        return null;
    }
    fn find_symlink_in_asset(path: []const u8): ([]const u8)? {
        for (s of _.symlinks) { if (bytes_eql(s.path, path)) return s.target; }
        return null;
    }
    fn keep_bytes_of_data_file(*_, path: []const u8)! {
        let buf = std.array_list.Managed(u8).init(_.allocator); errdefer buf.deinit();
        buf.appendSlice(path)?;
        _.kept_data_paths.append(buf)?;
    }
    fn keep_path_of_code_that_file_system_sees(*_, path: []const u8)! {
        let buf = std.array_list.Managed(u8).init(_.allocator); errdefer buf.deinit();
        buf.appendSlice(path)?;
        _.kept_code_paths.append(buf)?;
    }
    fn keep_where_text_is_refused(*_, path: []const u8, is_syntax: bool, msg: []const u8, line: u32, col: u32, offset: u32, length: u32)! {
        let p = std.array_list.Managed(u8).init(_.allocator); errdefer p.deinit();
        p.appendSlice(path)?;
        let m = std.array_list.Managed(u8).init(_.allocator); errdefer m.deinit();
        m.appendSlice(msg)?;
        _.refused_texts.append(RefusedTextRecord{ path: p, is_syntax_error: is_syntax, message: m, line: line, column: col, offset: offset, length: length })?;
    }
    fn warn_if_not_embedded(*_, path: []const u8, move warning: std.array_list.Managed(u8))! { * = path; _.deferred_warnings.append(warning)?; }
    ~init() {
        _.implicitly_embedded.deinit();
        for (*p of _.kept_data_paths.items) p.deinit();
        _.kept_data_paths.deinit();
        for (*p of _.kept_code_paths.items) p.deinit();
        _.kept_code_paths.deinit();
        for (*r of _.refused_texts.items) r.~init();
        _.refused_texts.deinit();
        for (*w of _.deferred_warnings.items) w.deinit();
        _.deferred_warnings.deinit();
    }
}
pub struct ReplacedLoaderHook { file: FileId, assignment: ExprId, hook_name: []const u8 }
pub struct LeftOutStmt { file: FileId, stmt: StmtId }
pub struct LeftOutDecl { file: FileId, decl: VarDeclId }
pub struct LeftOutCode {
    files: std.array_list.Managed(FileId), functions: std.array_list.Managed(FunctionRef),
    statements: std.array_list.Managed(LeftOutStmt), declarators: std.array_list.Managed(LeftOutDecl),
    files_alive_through_last_seeds_alone: std.array_list.Managed(FileId),
    static fn init(allocator: std.mem.Allocator): LeftOutCode {
        return LeftOutCode{
            files: std.array_list.Managed(FileId).init(allocator),
            functions: std.array_list.Managed(FunctionRef).init(allocator),
            statements: std.array_list.Managed(LeftOutStmt).init(allocator),
            declarators: std.array_list.Managed(LeftOutDecl).init(allocator),
            files_alive_through_last_seeds_alone: std.array_list.Managed(FileId).init(allocator),
        };
    }
    fn contains_function(file: FileId, func: FnId): bool {
        for (f of _.functions.items) { if (f.file == file && f.function == func) return true; }
        return false;
    }
    fn is_statement_left_out(file: FileId, stmt: StmtId): bool {
        for (s of _.statements.items) { if (s.file == file && s.stmt == stmt) return true; }
        return false;
    }
    fn is_declarator_left_out(file: FileId, decl: VarDeclId): bool {
        for (d of _.declarators.items) { if (d.file == file && d.decl == decl) return true; }
        return false;
    }
    ~init() { _.files.deinit(); _.functions.deinit(); _.statements.deinit(); _.declarators.deinit(); _.files_alive_through_last_seeds_alone.deinit(); }
}
pub struct ReachedModules {
    looked_at: []const ModuleRef, with_module_objects: []const ModuleRef, naming_ways: []const ModuleRef,
    exposing_global_object: []const ModuleRef, found_by_name: []const ModuleRef, data_found_by_name: []const ModuleRef,
    left_out_inner_modules: []const ModuleRef, readers_of_built_in_modules: []const ModuleRef,
    replaced_loader_hooks: []const ReplacedLoaderHook, deletions_from_module_cache: []const FileExprPair,
    stores_into_module_cache: []const FileExprPair, places_that_hand_module_cache_on: []const FileExprPair,
    functions_given_namespaces: ([]const FunctionRef)?, stores_loader_function: bool, drops_imports_flag: bool,
    fn keeps_request(referrer: ModuleRef, req: ModuleRequest): bool {
        * = referrer;
        if (!_.drops_imports_flag) return true;
        for (m of _.looked_at) { if (m.eql(req.target)) return true; }
        for (m of _.found_by_name) { if (m.eql(req.target)) return true; }
        for (m of _.data_found_by_name) { if (m.eql(req.target)) return true; }
        return false;
    }
}
pub struct GraphImportBindingEntry { file: FileId, sym: SymbolId, binding: ImportBinding }
pub struct GraphMemberBindingEntry { file: FileId, expr: ExprId, binding: ImportBinding }
pub struct GraphSiteAnswerEntry { file: FileId, expr: ExprId, answer: SiteAnswer }
pub struct GraphFileRequests { file: FileId, requests: std.array_list.Managed(ModuleRequest), ~init() { _.requests.deinit(); } }
pub struct ModuleFailureInfo { importer: FileId, reason: []const u8 }
pub struct ModuleGraph {
    allocator: std.mem.Allocator, shapes: []const Shape, kinds: []const ModuleKind,
    import_bindings: []const GraphImportBindingEntry, member_bindings: []const GraphMemberBindingEntry,
    site_answers: []const GraphSiteAnswerEntry, synthetic_modules: []const ModuleRef,
    file_requests: std.array_list.Managed(GraphFileRequests), namespace_seen: std.array_list.Managed(ModuleRef),
    looked_at_list: std.array_list.Managed(ModuleRef), keeps_module_object: std.array_list.Managed(ModuleRef),
    reaches_module_objects: std.array_list.Managed(ModuleRef), exposes_global_object: std.array_list.Managed(ModuleRef),
    found_by_name: std.array_list.Managed(ModuleRef), left_out_inner: std.array_list.Managed(ModuleRef),
    added_imports: std.array_list.Managed(ModuleRef), left_out_files: std.array_list.Managed(FileId),
    failures: []const ModuleFailureInfo, error_count: usize, lists_names_of_statements: bool, asks_loader_functions: bool,
    closed_world: bool, answers_for_names_itself: bool, computed_names_ask_loader: bool,
    static fn init(allocator: std.mem.Allocator): ModuleGraph {
        return ModuleGraph{
            allocator: allocator, shapes: &[], kinds: &[], import_bindings: &[], member_bindings: &[],
            site_answers: &[], synthetic_modules: &[], file_requests: std.array_list.Managed(GraphFileRequests).init(allocator),
            namespace_seen: std.array_list.Managed(ModuleRef).init(allocator),
            looked_at_list: std.array_list.Managed(ModuleRef).init(allocator),
            keeps_module_object: std.array_list.Managed(ModuleRef).init(allocator),
            reaches_module_objects: std.array_list.Managed(ModuleRef).init(allocator),
            exposes_global_object: std.array_list.Managed(ModuleRef).init(allocator),
            found_by_name: std.array_list.Managed(ModuleRef).init(allocator),
            left_out_inner: std.array_list.Managed(ModuleRef).init(allocator),
            added_imports: std.array_list.Managed(ModuleRef).init(allocator),
            left_out_files: std.array_list.Managed(FileId).init(allocator), failures: &[], error_count: 0,
            lists_names_of_statements: false, asks_loader_functions: false,
            closed_world: false, answers_for_names_itself: false, computed_names_ask_loader: false,
        };
    }
    fn shape(module: ModuleRef): Shape {
        return switch (module) {
            .File f => if (f < _.shapes.len) _.shapes[f] else .AsToday,
            else => .AsToday,
        };
    }
    fn kind(file: FileId): ModuleKind { return if (file < _.kinds.len) _.kinds[file] else .Other; }
    fn import_binding(file: FileId, sym: SymbolId): ImportBinding {
        for (e of _.import_bindings) { if (e.file == file && e.sym == sym) return e.binding; }
        return .Local;
    }
    fn member_binding(file: FileId, expr: ExprId): ImportBinding? {
        for (e of _.member_bindings) { if (e.file == file && e.expr == expr) return e.binding; }
        return null;
    }
    fn synthetic_export(id: SyntheticId): ModuleRef { return if (id < _.synthetic_modules.len) _.synthetic_modules[id] else .Other; }
    fn find_site_answer(file: FileId, expr: ExprId): SiteAnswer? {
        for (e of _.site_answers) { if (e.file == file && e.expr == expr) return e.answer; }
        return null;
    }
    fn requests(file: FileId): []const ModuleRequest {
        for (fr of _.file_requests.items) { if (fr.file == file) return fr.requests.items; }
        return &[];
    }
    fn is_left_out(module: ModuleRef): bool {
        return switch (module) {
            .File f => binary_search_u32(_.left_out_files.items, f),
            else => false,
        };
    }
    fn set_namespace_is_seen(*_, m: ModuleRef)! { _.namespace_seen.append(m)?; }
    fn look_at(*_, m: ModuleRef)! { _.looked_at_list.append(m)?; }
    fn set_keeps_module_object(*_, m: ModuleRef)! { _.keeps_module_object.append(m)?; }
    fn set_reaches_module_objects(*_, m: ModuleRef)! { _.reaches_module_objects.append(m)?; }
    fn set_exposes_global_object(*_, m: ModuleRef)! { _.exposes_global_object.append(m)?; }
    fn set_is_found_by_name(*_, m: ModuleRef)! { _.found_by_name.append(m)?; }
    fn leave_out_inner_modules(*_, mods: []const ModuleRef)! { _.left_out_inner.appendSlice(mods)?; }
    fn add_imports(*_, mods: []const ModuleRef)! { _.added_imports.appendSlice(mods)?; }
    fn leave_out_files(*_, files: []const FileId)! { _.left_out_files.clearRetainingCapacity(); _.left_out_files.appendSlice(files)?; sort_u32(_.left_out_files.items); }
    ~init() {
        for (*fr of _.file_requests.items) fr.~init();
        _.file_requests.deinit();
        _.namespace_seen.deinit();
        _.looked_at_list.deinit();
        _.keeps_module_object.deinit();
        _.reaches_module_objects.deinit();
        _.exposes_global_object.deinit();
        _.found_by_name.deinit();
        _.left_out_inner.deinit();
        _.added_imports.deinit();
        _.left_out_files.deinit();
    }
}
pub struct LinkedProject { files: *const ProgramFiles, graph: *const ModuleGraph, platform: Platform, may_replace_evaluators: bool, }
pub struct KnownHelpers {
    private_states_kept: bool, replaceable_left: bool,
    static fn init(): KnownHelpers { return KnownHelpers{ private_states_kept: false, replaceable_left: false }; }
    fn keep_private_states_in_collections(*_) { _.private_states_kept = true; }
    fn leave_replaceable_variables(*_) { _.replaceable_left = true; }
}
pub struct AdjacentWasmEntry {
    file: FileId, bytes: std.array_list.Managed(u8),
    static fn init(allocator: std.mem.Allocator, file: FileId, data: []const u8): AdjacentWasmEntry! {
        let buf = std.array_list.Managed(u8).init(allocator); errdefer buf.deinit();
        buf.appendSlice(data)?;
        return AdjacentWasmEntry{ file: file, bytes: buf };
    }
    ~init() { _.bytes.deinit(); }
}
pub struct PageManifestEntry {
    file: FileId, bytes: std.array_list.Managed(u8),
    ~init() { _.bytes.deinit(); }
}

// ============================================================================
// Core bind_stage functions (1:1 with bind_stage.rs)
// ============================================================================
pub fn finish_modules(allocator: std.mem.Allocator, graph: *ModuleGraph, reached: *const ReachedModules, left_out_files: []const FileId)! {
    for (module of reached.looked_at) {
        switch (graph.shape(module)) {
            .EsModule => { graph.set_namespace_is_seen(module)?; },
            .Names, .Value => { graph.look_at(module)?; },
            .AsToday => {},
        }
    }
    for (module of reached.with_module_objects) { graph.set_keeps_module_object(module)?; }
    for (module of reached.naming_ways) { graph.set_reaches_module_objects(module)?; }
    for (module of reached.exposing_global_object) { graph.set_exposes_global_object(module)?; }
    for (module of reached.found_by_name) { graph.set_is_found_by_name(module)?; }
    for (module of reached.data_found_by_name) { graph.set_is_found_by_name(module)?; }
    graph.leave_out_inner_modules(reached.left_out_inner_modules)?;
    let needed = std.AutoHashMap(u64, void).init(allocator); defer needed.deinit();
    if (reached.drops_imports_flag) {
        for (fr of graph.file_requests.items) {
            if (binary_search_u32(left_out_files, fr.file)) continue;
            for (req of fr.requests.items) {
                if (req.kind == .Import) {
                    switch (req.target) {
                        .File target => {
                            if (reached.keeps_request(ModuleRef{ File: fr.file }, req)) {
                                needed.put(pack_pair(fr.file, target), {})?;
                            }
                        },
                        else => {},
                    }
                }
            }
        }
    }
    let unreachable_builtins = std.array_list.Managed(ModuleRef).init(allocator); defer unreachable_builtins.deinit();
    if (reached.drops_imports_flag) {
        for (fr of graph.file_requests.items) {
            if (binary_search_u32(left_out_files, fr.file)) continue;
            for (req of fr.requests.items) {
                switch (req.target) {
                    .Builtin => {
                        if (!reached.keeps_request(ModuleRef{ File: fr.file }, req)) { unreachable_builtins.append(req.target)?; }
                    },
                    else => {},
                }
            }
        }
    }
    // Filter each file's requests using keeps || needed
    for (*fr of graph.file_requests.items) {
        let write_i: usize = 0;
        for (req of fr.requests.items) {
            let is_needed = false;
            if (req.kind == .Import) {
                switch (req.target) {
                    .File target => { is_needed = needed.contains(pack_pair(fr.file, target)); },
                    else => {},
                }
            }
            if (is_needed || reached.keeps_request(ModuleRef{ File: fr.file }, req)) { fr.requests.items[write_i] = req; write_i += 1; }
        }
        fr.requests.items.len = write_i;
    }
    graph.add_imports(reached.readers_of_built_in_modules)?;
    graph.add_imports(unreachable_builtins.items)?;
}
pub fn key_names_no_file_of_program(allocator: std.mem.Allocator, files: *const ProgramFiles, file: FileId, entry: ExprId): bool! {
    const hir = files.hir(file);
    const analysis = files.analysis(file);
    if (entry >= hir.exprs.len) return false;
    let key_of_deletion: ExprId? = null;
    switch (hir.exprs[entry].kind) {
        .Call call => { const args = hir.call_arg_slice(call); if (args.len > 1) key_of_deletion = args[1]; },
        else => {},
    }
    let key_opt: MemberKey? = null;
    if (kod := key_of_deletion) {
        key_opt = hir.index_member_key(hir.skip_type_assertions(kod));
    } else if (mk := hir.member_key(entry)) { key_opt = mk.key; }
    if (key_opt == null) return false;
    let path_atom: Atom = 0;
    switch (key_opt.?) {
        .Name text => { path_atom = text; },
        .PrivateName text => { path_atom = text; },
        .Computed raw_key => {
            const key = hir.skip_type_assertions(raw_key);
            if (site := analysis.import_site_of_call(key)) {
                const is_req_resolve = switch (analysis.import_sites[site].kind) {
                    .RequireResolve e => e == key,
                    else => false,
                };
                if (is_req_resolve) {
                    if (comp := files.compiled(file)) {
                        if (site < comp.code_answers.len) {
                            return switch (comp.code_answers[site]) {
                                .External, .NotFound => true,
                                else => false,
                            };
                        }
                    }
                    return false;
                }
            }
            const folded = analysis.decisions.constant(key);
            path_atom = switch (folded) {
                .Constant c => switch (c) { .Str a => a, else => return false },
                .ConstantOutsideDeadZone c => switch (c) { .Str a => a, else => return false },
                .Unknown => return false,
            };
        },
    }
    const path = files.atoms.bytes(path_atom);
    if (!is_absolute_path(path)) return true;
    let normalized = from_native(allocator, path)?; defer normalized.deinit();
    return files.find_by_path(normalized.items) == null;
}
pub fn static_referent(project: *const LinkedProject, file: FileId, callee: ExprId): ResolvedReferent {
    const bound = project.files.bound(file);
    switch (bound.binding(callee)) {
        .Symbol sym => {
            switch (project.graph.import_binding(file, sym)) {
                .Builtin b => return ResolvedReferent{ referent: StaticReferent{ Builtin: b }, certainty: .Proven },
                .CapturedBuiltin b => return ResolvedReferent{ referent: StaticReferent{ Builtin: b }, certainty: .Proven },
                .BuiltinMember b => return ResolvedReferent{ referent: StaticReferent{ Builtin: b }, certainty: .Proven },
                .Variable v => return ResolvedReferent{ referent: StaticReferent{ Function: FunctionRef{ file: v.file, function: v.id } }, certainty: .Proven },
                else => return ResolvedReferent{ referent: .Unknown, certainty: .Unknown },
            }
        },
        else => return ResolvedReferent{ referent: .Unknown, certainty: .Unknown },
    }
}
/// `clear(require.cache)`, `held.table = require.cache`: whoever gets the table may delete from it.
pub fn hands_module_cache_to_code_out_of_sight(project: *const LinkedProject, file: FileId, handed: ExprId): bool {
    const hir = project.files.hir(file);
    const bound = project.files.bound(file);
    if (source := project.files.parsed_source(file)) { if (source.builtins.passes_module_cache(handed)) return true; }
    let operand = handed;
    let guard: usize = 0;
    while (guard < 64) : (guard += 1) {
        switch (bound.parent_of_expr(operand)) {
            .Expr parent => {
                if (inner := hir.type_assertion_operand(parent)) {
                    if (inner == operand) { operand = parent; continue; }
                }
                break;
            },
            else => break,
        }
    }
    const user: ExprId = switch (bound.parent_of_expr(operand)) {
        .Expr p => p,
        else => return false,
    };
    if (user >= hir.exprs.len) return false;
    const call: CallId = switch (hir.exprs[user].kind) {
        .Call c => c,
        .New c => c,
        else => return false,
    };
    const args = hir.call_arg_slice(call);
    let found_idx: usize? = null;
    let idx: usize = 0;
    while (idx < args.len) : (idx += 1) {
        if (args[idx] == operand) { found_idx = idx; break; }
    }
    if (found_idx == null) return false;
    const arg_index = found_idx.?;
    let i: usize = 0;
    while (i < arg_index) : (i += 1) {
        const a = args[i];
        if (a < hir.exprs.len) { switch (hir.exprs[a].kind) { .Spread => return true, else => {} } }
    }
    if (call >= hir.calls.len) return true;
    const callee = hir.skip_type_assertions(hir.calls[call].callee);
    if (callee >= hir.exprs.len) return true;
    let called: FunctionRef = FunctionRef{ file: file, function: 0 };
    switch (hir.exprs[callee].kind) {
        .Fn func => { called = FunctionRef{ file: file, function: func }; },
        else => {
            const resolved = static_referent(project, file, callee);
            if (resolved.certainty != .Proven) return true;
            switch (resolved.referent) {
                .Function f => { called = f; },
                .Builtin => return false,
                .Unknown => return true,
            }
        },
    }
    const called_hir = project.files.hir(called.file);
    const called_bound = project.files.bound(called.file);
    const flags = called_bound.function_flags(called.function);
    if ((flags & FN_FLAG_USES_ARGUMENTS) != 0 || called_bound.has_eval_scopes) return true;
    const params = called_hir.fn_param_slice(called.function);
    let param_opt: HirParam? = null;
    if (arg_index < params.len) {
        param_opt = params[arg_index];
    } else if (params.len > 0 && (params[params.len - 1].flags & PARAM_FLAG_REST) != 0) { param_opt = params[params.len - 1]; }
    if (param_opt == null) return false;
    const param = param_opt.?;
    const symbol = called_bound.declared_param_symbol(param.pat);
    const is_ident_pat = param.pat < called_hir.pats.len && switch (called_hir.pats[param.pat].kind) { .Ident => true, .Other => false };
    if (!is_ident_pat || param.has_default || (param.flags & PARAM_FLAG_REST) != 0 || !called_bound.is_stable_binding(symbol)) { return true; }
    let expr_i: u32 = 0;
    while (expr_i < called_hir.exprs.len) : (expr_i += 1) {
        const is_ident = switch (called_hir.exprs[expr_i].kind) { .Ident => true, else => false };
        if (!is_ident) continue;
        const binds_sym = switch (called_bound.binding(expr_i)) { .Symbol s => s == symbol, else => false };
        if (!binds_sym) continue;
        const is_direct_callee = switch (called_bound.parent_of_expr(expr_i)) {
            .Expr parent => if (parent < called_hir.exprs.len) switch (called_hir.exprs[parent].kind) {
                .Call c => c < called_hir.calls.len && called_hir.calls[c].callee == expr_i,
                else => false,
            } else false,
            else => false,
        };
        if (!is_direct_callee) return true;
    }
    return false;
}
pub fn lies_in_left_out_code(files: *const ProgramFiles, left_out: *const LeftOutCode, span: Span): bool {
    if (binary_search_u32(left_out.files.items, span.file)) return true;
    const hir = files.hir(span.file);
    let ei: u32 = 0;
    while (ei < hir.exprs.len) : (ei += 1) {
        switch (hir.exprs[ei].kind) {
            .Fn func => {
                if (left_out.contains_function(span.file, func)) {
                    const r = range_of_node(hir, NodeData{ Expr: ei });
                    if (span.start >= r.start && span.start < r.end) return true;
                }
            },
            else => {},
        }
    }
    let si: u32 = 0;
    while (si < hir.stmts.len) : (si += 1) {
        switch (hir.stmts[si].kind) {
            .Fn func => {
                if (left_out.contains_function(span.file, func)) {
                    const r = range_of_node(hir, NodeData{ Stmt: si });
                    if (span.start >= r.start && span.start < r.end) return true;
                }
            },
            else => {},
        }
    }
    return false;
}
pub fn lies_in_dead_code(files: *const ProgramFiles, span: Span): bool {
    const hir = files.hir(span.file);
    const decisions = files.analysis(span.file).decisions;
    for (stmt of decisions.dead_stmts) {
        const r = range_of_node(hir, NodeData{ Stmt: stmt });
        if (span.start >= r.start && span.start < r.end) return true;
    }
    for (expr of decisions.dead_exprs) {
        const r = range_of_node(hir, NodeData{ Expr: expr });
        if (span.start >= r.start && span.start < r.end) return true;
    }
    return false;
}
pub fn warn_where_modules_are_reset(diagnostics: *Diagnostics, view: *const ProgramView, left_out: *const LeftOutCode)! {
    const files = view.files;
    for (file of files.compiled_files) {
        const source_opt = files.parsed_source(file);
        if (source_opt == null) continue;
        const source = source_opt.?;
        if (!source.builtins.loses_sight_of_cache || binary_search_u32(left_out.files.items, file)) { continue; }
        const hir = files.hir(file);
        let ei: u32 = 0;
        while (ei < hir.exprs.len) : (ei += 1) {
            if (named := source.builtins.builtin_of_expression(ei)) {
                if (named == BUILTIN_RESETS_MODULES) {
                    const span = Span.of_node(hir, file, NodeData{ Expr: ei });
                    let diag = Diagnostic.init(diagnostics.items.allocator, .ModulesLoadAgainUncompiled, span, &[])?;
                    diagnostics.add(move diag)?;
                }
            }
        }
    }
}
pub fn gives_data(loader: Loader): bool {
    return switch (loader) {
        .Json, .Text, .File, .Html, .Wasm => true,
        .Js, .Ts, .Napi, .Other => false,
    };
}
pub fn loader_by_path(path: []const u8): Loader {
    if (bytes_ends_with(path, ".json")) return .Json;
    if (bytes_ends_with(path, ".html") || bytes_ends_with(path, ".htm")) return .Html;
    if (bytes_ends_with(path, ".txt")) return .Text;
    if (bytes_ends_with(path, ".wasm")) return .Wasm;
    if (bytes_ends_with(path, ".node")) return .Napi;
    if (bytes_ends_with(path, ".ts") || bytes_ends_with(path, ".tsx")) return .Ts;
    if (bytes_ends_with(path, ".js") || bytes_ends_with(path, ".mjs") || bytes_ends_with(path, ".cjs")) return .Js;
    return .File;
}
pub fn name_data_files_found_by_patterns(
    allocator: std.mem.Allocator,
    diagnostics: *Diagnostics,
    view: *const ProgramView,
    left_out: *const LeftOutCode,
    provider: *SourceProvider,
    lists_files: bool,
): bool! {
    const files = view.files;
    const sources = view.sources;
    let has_found_data = false;
    let names = std.array_list.Managed([]const u8).init(allocator); defer names.deinit();
    let joined = std.array_list.Managed(u8).init(allocator); defer joined.deinit();
    for (file of files.compiled_files) {
        if (binary_search_u32(left_out.files.items, file)) continue;
        const comp_opt = files.compiled(file);
        if (comp_opt == null) continue;
        const comp = comp_opt.?;
        if (!comp.has_answers) continue;
        const sites = comp.analysis.import_sites;
        const n = if (sites.len < comp.code_answers.len) sites.len else comp.code_answers.len;
        let idx: usize = 0;
        while (idx < n) : (idx += 1) {
            const site = sites[idx];
            if (!site.kind.loads_module()) continue;
            const found_files = switch (comp.code_answers[idx]) {
                .ComputedModules list => list,
                else => continue,
            };
            names.clearRetainingCapacity();
            for (found of found_files) {
                if (binary_search_u32(left_out.files.items, found)) continue;
                const by_name = loader_by_path(files.file_name(found));
                if (!gives_data(by_name) || !gives_data(sources.loader(found))) continue;
                names.append(sources.module_paths(found).display_path)?;
                provider.keep_bytes_of_data_file(files.file_name(found))?;
            }
            if (names.items.len == 0) continue;
            has_found_data = true;
            if (!lists_files) continue;
            sort_byte_slices(names.items);
            joined.clearRetainingCapacity();
            let ni: usize = 0;
            while (ni < names.items.len) : (ni += 1) { if (ni > 0) joined.appendSlice(", ")?; joined.appendSlice(names.items[ni])?; }
            const span = Span.of_node(files.hir(file), file, NodeData{ Expr: site.specifier_node });
            const args: [1][]const u8 = [ joined.items ];
            let note = Diagnostic.init(diagnostics.items.allocator, .DataFilesFoundByPattern, span, args[0..])?;
            diagnostics.add(move note)?;
        }
    }
    return has_found_data;
}
/// Returns true if `e` is in a function, declarator or statement that the executable leaves out.
pub fn is_in_left_out_code(files: *const ProgramFiles, left_out: *const LeftOutCode, file: FileId, e: ExprId): bool {
    const bound = files.bound(file);
    let node = bound.parent_of_expr(e);
    let guard: usize = 0;
    while (guard < 256) : (guard += 1) {
        switch (node) {
            .Expr above => { node = bound.parent_of_expr(above); },
            .Stmt statement => { if (left_out.is_statement_left_out(file, statement)) return true; node = bound.parent_of_stmt(statement); },
            .VarInit declarator => {
                if (left_out.is_declarator_left_out(file, declarator)) return true;
                if (declarator >= bound.var_stmt.len) return false;
                node = Parent{ Stmt: bound.var_stmt[declarator] };
            },
            .Case c => {
                if (c >= bound.case_stmt.len) return false;
                node = Parent{ Stmt: bound.case_stmt[c] };
            },
            .FnBody func => {
                if (left_out.contains_function(file, func)) return true;
                if (func >= bound.fns.len) return false;
                switch (bound.fns[func].owner) {
                    .Expr written => { node = bound.parent_of_expr(written); },
                    .Stmt statement => { node = bound.parent_of_stmt(statement); },
                    .Other => return false,
                }
            },
            .Prop, .None => return false,
        }
    }
    return false;
}
pub fn may_name_build_machine_paths(files: *const ProgramFiles, sources: *const Sources, graph: *const ModuleGraph, file: FileId): bool {
    if (!sources.has_source_path(file)) return false;
    if (graph.kind(file) != .SourceText) return true;
    for (entry of files.bound(file).ident_bindings) {
        switch (entry.binding) {
            .CommonJs cjs => { if (cjs == .Filename || cjs == .Dirname) return true; },
            else => {},
        }
    }
    return false;
}
pub fn is_builtin_function(files: *const ProgramFiles, graph: *const ModuleGraph, file: FileId, callee: ExprId): bool {
    let binding_opt: ImportBinding? = null;
    switch (files.bound(file).binding(callee)) {
        .Symbol id => { binding_opt = graph.import_binding(file, id); },
        else => { binding_opt = graph.member_binding(file, callee); },
    }
    if (b := binding_opt) {
        return switch (b) {
            .Builtin, .CapturedBuiltin, .BuiltinMember => true,
            else => false,
        };
    }
    return false;
}
pub struct NamedFileEntry {
    file: FileId, operand: ExprId, path: std.array_list.Managed(u8),
    static fn init(allocator: std.mem.Allocator, file: FileId, operand: ExprId, path: []const u8): NamedFileEntry! {
        let p = std.array_list.Managed(u8).init(allocator); errdefer p.deinit();
        p.appendSlice(path)?;
        return NamedFileEntry{ file: file, operand: operand, path: p };
    }
    ~init() { _.path.deinit(); }
}
pub struct NamedFiles {
    found: std.array_list.Managed(NamedFileEntry),
    static fn init(allocator: std.mem.Allocator): NamedFiles {
        return NamedFiles{ found: std.array_list.Managed(NamedFileEntry).init(allocator) };
    }
    fn add(*_, file: FileId, operand: ExprId, path: []const u8)! { let entry = NamedFileEntry.init(_.found.allocator, file, operand, path)?; _.found.append(move entry)?; }
    fn describe(
        *_,
    allocator: std.mem.Allocator, diagnostics: *Diagnostics, view: *const ProgramView, project_root: []const u8,
    provider: *const SourceProvider, noted: *std.AutoHashMap(u64, void),
    )! {
        sort_named_file_entries(_.found.items);
        let joined = std.array_list.Managed(u8).init(allocator); defer joined.deinit();
        let i: usize = 0;
        while (i < _.found.items.len) {
            const file = _.found.items[i].file;
            const operand = _.found.items[i].operand;
            let j: usize = i;
            joined.clearRetainingCapacity();
            let count: usize = 0;
            while (j < _.found.items.len && _.found.items[j].file == file && _.found.items[j].operand == operand) : (j += 1) {
                const path = _.found.items[j].path.items;
                const h = hash_bytes(path);
                if (provider.is_embedded_implicitly(path) && !noted.contains(h)) {
                    noted.put(h, {})?;
                    if (count > 0) joined.appendSlice(", ")?;
                    joined.appendSlice(compute_display_path(project_root, path))?;
                    count += 1;
                }
            }
            if (count > 0) {
                const span = Span.of_node(view.files.hir(file), file, NodeData{ Expr: operand });
                const args: [1][]const u8 = [ joined.items ];
                let note = Diagnostic.init(diagnostics.items.allocator, .NamedFilesEmbedded, span, args[0..])?;
                diagnostics.add(move note)?;
            }
            i = j;
        }
    }
    ~init() { for (*f of _.found.items) f.~init(); _.found.deinit(); }
}
pub struct FileRead {
    operand: ExprId, path: std.array_list.Managed(u8), access: PathAccess, is_listing: bool, is_ruled_out: bool,
    ~init() { _.path.deinit(); }
}
pub struct OwnedPath {
    bytes: std.array_list.Managed(u8),
    static fn from_slice(allocator: std.mem.Allocator, text: []const u8): OwnedPath! {
        let b = std.array_list.Managed(u8).init(allocator); errdefer b.deinit();
        b.appendSlice(text)?;
        return OwnedPath{ bytes: b };
    }
    ~init() { _.bytes.deinit(); }
}
pub fn find_folders_entered(allocator: std.mem.Allocator, files: *const ProgramFiles, left_out: *const LeftOutCode): (std.array_list.Managed(OwnedPath))! {
    let entered = std.array_list.Managed(OwnedPath).init(allocator);
    errdefer { for (*e of entered.items) e.~init(); entered.deinit(); }
    for (file of files.compiled_files) {
        const analysis = files.analysis(file);
        if (analysis.folders_entered.len == 0) continue;
        const folder = parent_directory(files.file_name(file));
        for (pair of analysis.folders_entered) {
            if (!is_in_left_out_code(files, left_out, file, pair.operand)) {
                let p = from_argument(allocator, folder, files.atoms.bytes(pair.atom))?;
                entered.append(OwnedPath{ bytes: p })?;
            }
        }
    }
    sort_owned_paths(entered.items);
    dedup_owned_paths(&entered);
    return entered;
}
pub fn may_read_where_called(files: *const ProgramFiles, graph: *const ModuleGraph, file: FileId, callee: ExprId): bool {
    let func_sym = Sym{ file: file, id: 0 };
    switch (files.bound(file).binding(callee)) {
        .Symbol id => {
            switch (graph.import_binding(file, id)) {
                .Variable v => { func_sym = v; },
                else => { func_sym = Sym{ file: file, id: id }; },
            }
        },
        else => {
            if (mb := graph.member_binding(file, callee)) {
                switch (mb) {
                    .Variable v => { func_sym = v; },
                    else => return false,
                }
            } else { return false; }
        },
    }
    if (comp := files.compiled(func_sym.file)) { return binary_search_u32(comp.analysis.reading_functions, func_sym.id); }
    return false;
}
pub fn list_file_reads(
    allocator: std.mem.Allocator,
    files: *const ProgramFiles,
    graph: *const ModuleGraph,
    folders_entered: []const OwnedPath,
    file: FileId,
): (std.array_list.Managed(FileRead))! {
    let reads = std.array_list.Managed(FileRead).init(allocator);
    errdefer { for (*r of reads.items) r.~init(); reads.deinit(); }
    const analysis = files.analysis(file);
    const folder = parent_directory(files.file_name(file));
    for (pair of analysis.module_relative_reads) {
        const access: PathAccess = if (binary_search_u32(analysis.path_queries, pair.operand)) .Query else .Contents;
        let path = from_argument(allocator, folder, files.atoms.bytes(pair.atom))?;
        reads.append(FileRead{ operand: pair.operand, path: path, access: access, is_listing: binary_search_u32(analysis.path_listings, pair.operand), is_ruled_out: false, })?;
    }
    for (named of analysis.named_paths) {
        if (callee := named.callee) {
            if (may_read_where_called(files, graph, file, callee)) {
                let path = from_argument(allocator, folder, files.atoms.bytes(named.path))?;
                reads.append(FileRead{
                    operand: named.operand, path: path, access: .Contents,
                    is_listing: binary_search_u32(analysis.path_listings, named.operand), is_ruled_out: false,
                })?;
            }
        }
    }
    for (handed of analysis.own_url_arguments) {
        let func_sym = Sym{ file: file, id: handed.function };
        switch (graph.import_binding(file, handed.function)) {
            .Variable v => { func_sym = v; },
            else => {},
        }
        if (comp := files.compiled(func_sym.file)) {
            for (cr of comp.analysis.caller_relative_reads) {
                const same_prop = (cr.property == null && handed.property == null)
                    || (cr.property != null && handed.property != null && cr.property.? == handed.property.?);
                if (cr.function == func_sym.id && cr.place == handed.place && same_prop) {
                    let path = from_argument(allocator, folder, files.atoms.bytes(cr.path))?;
                    reads.append(FileRead{
                        operand: handed.argument, path: path, access: cr.access,
                        is_listing: binary_search_u32(analysis.path_listings, handed.argument), is_ruled_out: false,
                    })?;
                }
            }
        }
    }
    for (pair of analysis.reads_ruled_out) {
        const access: PathAccess = if (binary_search_u32(analysis.path_queries, pair.operand)) .Query else .Contents;
        let path = from_argument(allocator, folder, files.atoms.bytes(pair.atom))?;
        reads.append(FileRead{ operand: pair.operand, path: path, access: access, is_listing: binary_search_u32(analysis.path_listings, pair.operand), is_ruled_out: true, })?;
    }
    for (entered of folders_entered) {
        for (pair of analysis.reads_below_working_folder) {
            const access: PathAccess = if (binary_search_u32(analysis.path_queries, pair.operand)) .Query else .Contents;
            let path = from_argument(allocator, entered.bytes.items, files.atoms.bytes(pair.atom))?;
            reads.append(FileRead{ operand: pair.operand, path: path, access: access, is_listing: binary_search_u32(analysis.path_listings, pair.operand), is_ruled_out: false, })?;
        }
    }
    return reads;
}
pub fn is_within_other_read(files: *const ProgramFiles, file: FileId, read_by: *const std.AutoHashMap(u64, void), read: *const FileRead): bool {
    const bound = files.bound(file);
    let inner = read.operand;
    let guard: usize = 0;
    while (guard < 128) : (guard += 1) {
        switch (bound.parent_of_expr(inner)) {
            .Expr outer => { const key = hash_expr_and_path(outer, read.path.items); if (read_by.contains(key)) return true; inner = outer; },
            else => return false,
        }
    }
    return false;
}
pub struct PathPattern {
    folder: std.array_list.Managed(u8), start: std.array_list.Managed(u8), end: []const u8, names_folder: bool,
    static fn create(allocator: std.mem.Allocator, module_folder: []const u8, prefix: []const u8, end: []const u8): (PathPattern?)! {
        let cut_opt: usize? = null;
        let i = prefix.len;
        while (i > 0) {
            i -= 1;
            if (prefix[i] == '/') { cut_opt = i; break; }
        }
        if (cut_opt == null) return null;
        const cut = cut_opt.?;
        const written = prefix[0..cut];
        const name = prefix[cut + 1 .. prefix.len];
        let names_folder = false;
        let seg_start: usize = 0;
        let idx: usize = 0;
        while (idx <= written.len) : (idx += 1) {
            if (idx == written.len || written[idx] == '/') {
                const seg = written[seg_start..idx];
                if (seg.len > 0 && !bytes_eql(seg, ".") && !bytes_eql(seg, "..")) { names_folder = true; break; }
                seg_start = idx + 1;
            }
        }
        let folder = from_argument(allocator, module_folder, written)?; errdefer folder.deinit();
        let start = std.array_list.Managed(u8).init(allocator); errdefer start.deinit();
        start.appendSlice(folder.items)?;
        start.append('/')?;
        start.appendSlice(name)?;
        return PathPattern{ folder: folder, start: start, end: end, names_folder: names_folder };
    }
    fn matches_every_file(): bool { return _.end.len == 0 && _.start.items.len == _.folder.items.len + 1; }
    fn matches(allocator: std.mem.Allocator, raw_path: []const u8): bool! {
        let path = from_native(allocator, raw_path)?; defer path.deinit();
        return path.items.len >= _.start.items.len + _.end.len && bytes_starts_with(path.items, _.start.items) && bytes_ends_with(path.items, _.end);
    }
    ~init() { _.folder.deinit(); _.start.deinit(); }
}
pub fn is_excluded_folder(
    allocator: std.mem.Allocator,
    files: *const ProgramFiles,
    sources: *const Sources,
    provider: *const SourceProvider,
    folder: []const u8,
    pattern: (*const PathPattern)?,
): bool! {
    const listed_opt = provider.list_excluded_folder(folder);
    if (listed_opt == null) return false;
    const listed = listed_opt.?;
    let matched_any = false;
    for (path of listed) {
        if (pat := pattern) { if (!(pat.matches(allocator, path)?)) continue; }
        matched_any = true;
        let norm = from_native(allocator, path)?; defer norm.deinit();
        if (found := files.find_by_path(norm.items)) { if (!sources.is_data(found)) return false; }
        if (provider.is_embedded_implicitly(path)) return false;
    }
    if (pattern != null && !matched_any) return false;
    return true;
}
pub fn lists_own_folder(files: *const ProgramFiles, file: FileId, reads: []const FileRead): bool {
    const folder = parent_directory(files.file_name(file));
    const entered = files.analysis(file).folders_entered;
    for (read of reads) {
        if (!read.is_listing || !bytes_eql(read.path.items, folder)) continue;
        let is_entered = false;
        for (e of entered) { if (e.operand == read.operand) { is_entered = true; break; } }
        if (!is_entered) return true;
    }
    return false;
}
pub fn list_excluded_own_files(
    allocator: std.mem.Allocator,
    files: *const ProgramFiles,
    sources: *const Sources,
    provider: *const SourceProvider,
    module: []const u8,
    pattern: *const PathPattern,
): (std.array_list.Managed(OwnedPath))! {
    let out = std.array_list.Managed(OwnedPath).init(allocator);
    errdefer { for (*p of out.items) p.~init(); out.deinit(); }
    const listed_opt = provider.list_excluded_folder(pattern.folder.items);
    if (listed_opt == null) return out;
    const listed = listed_opt.?;
    if (!pattern.matches_every_file()) {
        for (path of listed) {
            if (!(pattern.matches(allocator, path)?)) continue;
            let norm = from_native(allocator, path)?; defer norm.deinit();
            if (found := files.find_by_path(norm.items)) { if (!sources.is_data(found)) return out; }
        }
    }
    for (path of listed) {
        if (!(pattern.matches(allocator, path)?)) continue;
        if (bytes_starts_with(basename(path), ".")) continue;
        let norm = from_native(allocator, path)?; errdefer norm.deinit();
        let is_code = false;
        if (found := files.find_by_path(norm.items)) { is_code = !sources.is_data(found); }
        if (!is_code && provider.is_embeddable_only_by_asset(module, path)) {
            out.append(OwnedPath{ bytes: norm })?;
        } else { norm.deinit(); }
    }
    return out;
}
pub fn find_adjacent_web_assembly(
    allocator: std.mem.Allocator,
    files: *const ProgramFiles,
    left_out: *const LeftOutCode,
    provider: *const SourceProvider,
): (std.array_list.Managed(AdjacentWasmEntry))! {
    let seen = std.AutoHashMap(u64, void).init(allocator); defer seen.deinit();
    let found = std.array_list.Managed(AdjacentWasmEntry).init(allocator);
    errdefer { for (*w of found.items) w.~init(); found.deinit(); }
    for (file of files.compiled_files) {
        if (binary_search_u32(left_out.files.items, file)) continue;
        const analysis = files.analysis(file);
        const folder = parent_directory(files.file_name(file));
        let candidates = std.array_list.Managed(FileAtomPair).init(allocator); defer candidates.deinit();
        for (p of analysis.module_relative_reads) { if (bytes_ends_with(files.atoms.bytes(p.atom), ".wasm")) candidates.append(p)?; }
        for (p of analysis.reads_ruled_out) { if (bytes_ends_with(files.atoms.bytes(p.atom), ".wasm")) candidates.append(p)?; }
        for (n of analysis.named_paths) {
            if (bytes_ends_with(files.atoms.bytes(n.path), ".wasm")) {
                candidates.append(FileAtomPair{ operand: n.operand, atom: n.path })?;
            }
        }
        for (w of analysis.web_assembly_names) { candidates.append(w)?; }
        for (cand of candidates.items) {
            let path = from_argument(allocator, folder, files.atoms.bytes(cand.atom))?; defer path.deinit();
            const h = hash_bytes(path.items);
            if (files.find_by_path(path.items) != null || is_in_left_out_code(files, left_out, file, cand.operand) || seen.contains(h))
            { continue; }
            seen.put(h, {})?;
            if (bytes := provider.read_web_assembly(path.items)) { let entry = AdjacentWasmEntry.init(allocator, file, bytes)?; found.append(move entry)?; }
        }
    }
    return found;
}
pub fn embed_files_for_addons(allocator: std.mem.Allocator, files: *const ProgramFiles, provider: *SourceProvider)! {
    if (files.entry_points.len == 0) return;
    const entry = files.file_name(files.entry_points[0]);
    for (addon of files.compiled_files) {
        const module = files.file_name(addon);
        if (!bytes_ends_with(module, ".node")) continue;
        for (library of provider.list_libraries_beside_addon(module)) { * = provider.embed_file_implicitly(entry, module, library)?; }
        let is_entry = false;
        for (ep of files.entry_points) { if (ep == addon) { is_entry = true; break; } }
        if (is_entry) {
            if (pkg := provider.find_package_folder(module)) {
                let manifest = std.array_list.Managed(u8).init(allocator); defer manifest.deinit();
                manifest.appendSlice(pkg)?;
                if (!bytes_ends_with(pkg, "/")) manifest.append('/')?;
                manifest.appendSlice("package.json")?;
                * = provider.embed_file_implicitly(entry, module, manifest.items)?;
            }
        }
    }
}
pub fn embed_files_resolved(allocator: std.mem.Allocator, view: *const ProgramView, left_out: *const LeftOutCode, provider: *SourceProvider)! {
    const files = view.files;
    const sources = view.sources;
    if (files.entry_points.len == 0) return;
    const entry = files.file_name(files.entry_points[0]);
    for (file of files.compiled_files) {
        const comp_opt = files.compiled(file);
        if (comp_opt == null) continue;
        const comp = comp_opt.?;
        const sites = comp.analysis.import_sites;
        const n = if (sites.len < comp.code_answers.len) sites.len else comp.code_answers.len;
        let i: usize = 0;
        while (i < n) : (i += 1) {
            switch (sites[i].kind) {
                .RequireResolve call => {
                    switch (comp.code_answers[i]) {
                        .File resolved => {
                            if (!is_in_left_out_code(files, left_out, file, call)) {
                                * = embed_unless_code(allocator, files, sources, provider, entry, files.file_name(file), files.file_name(resolved))?;
                            }
                        },
                        else => {},
                    }
                },
                else => {},
            }
        }
    }
}
pub fn names_paths(analysis: FileAnalysis): bool {
    return analysis.unknown_path_reads.len > 0 || analysis.own_folder_arguments.len > 0 || analysis.own_url_arguments.len > 0
        || analysis.module_relative_reads.len > 0 || analysis.module_relative_patterns.len > 0 || analysis.reads_ruled_out.len > 0
        || analysis.patterns_ruled_out.len > 0 || analysis.reads_below_working_folder.len > 0 || analysis.named_paths.len > 0
        || analysis.kept_paths.len > 0;
}
pub fn way_to_ship_file(output: CompiledOutput): []const u8 {
    return switch (output) {
        .WithRuntime => "next to the executable and find it through process.execPath",
        .ProgramFile => "with the program file and pass its path in an argument or an environment variable",
    };
}
pub struct ExcludedPathDiagnostic {
    operand: ExprId, path: std.array_list.Managed(u8), code: DiagnosticCode,
    ~init() { _.path.deinit(); }
}
pub fn collect_paths_created(allocator: std.mem.Allocator, files: *const ProgramFiles): (std.array_list.Managed(OwnedPath))! {
    let created = std.array_list.Managed(OwnedPath).init(allocator);
    errdefer { for (*c of created.items) c.~init(); created.deinit(); }
    for (file of files.compiled_files) {
        const folder = parent_directory(files.file_name(file));
        for (atom of files.analysis(file).paths_created) {
            let p = from_argument(allocator, folder, files.atoms.bytes(atom))?;
            created.append(OwnedPath{ bytes: p })?;
        }
    }
    return created;
}
pub fn is_at_or_below(descendant: []const u8, ancestor: []const u8): bool {
    if (!bytes_starts_with(descendant, ancestor)) return false;
    const below = descendant[ancestor.len..];
    return below.len == 0 || below[0] == '/' || bytes_ends_with(ancestor, "/");
}
pub fn find_listers(allocator: std.mem.Allocator, files: *const ProgramFiles, left_out: *const LeftOutCode, provider: *const SourceProvider): (std.AutoHashMap(u64, void))! {
    let listers = std.AutoHashMap(u64, void).init(allocator); errdefer listers.deinit();
    for (file of files.compiled_files) {
        if (binary_search_u32(left_out.files.items, file)) continue;
        const analysis = files.analysis(file);
        let lists = false;
        for (operand of analysis.unknown_path_reads) {
            if (binary_search_u32(analysis.path_listings, operand) && !is_in_left_out_code(files, left_out, file, operand)) { lists = true; break; }
        }
        if (lists) {
            if (pkg := provider.find_package_folder(files.file_name(file))) { listers.put(hash_bytes(pkg), {})?; }
        }
    }
    return listers;
}
pub fn find_folders_listed_in_part(
    allocator: std.mem.Allocator,
    view: *const ProgramView,
    graph: *const ModuleGraph,
    left_out: *const LeftOutCode,
    file: FileId,
    listers: *const std.AutoHashMap(u64, void),
    provider: *const SourceProvider,
): (std.array_list.Managed(ExcludedPathDiagnostic))! {
    let found = std.array_list.Managed(ExcludedPathDiagnostic).init(allocator);
    errdefer { for (*f of found.items) f.~init(); found.deinit(); }
    const files = view.files;
    const sources = view.sources;
    const analysis = files.analysis(file);
    const hands_on = analysis.own_folder_arguments.len > 0 || analysis.named_paths.len > 0;
    const pkg_opt = provider.find_package_folder(files.file_name(file));
    if (!hands_on || pkg_opt == null) return found;
    let self_or_dep_lists = listers.contains(hash_bytes(pkg_opt.?));
    if (!self_or_dep_lists) {
        for (req of graph.requests(file)) {
            switch (req.target) {
                .File target => {
                    if (tpkg := provider.find_package_folder(files.file_name(target))) {
                        if (listers.contains(hash_bytes(tpkg))) { self_or_dep_lists = true; break; }
                    }
                },
                else => {},
            }
        }
    }
    if (!self_or_dep_lists) return found;
    const folder = parent_directory(files.file_name(file));
    let seen = std.AutoHashMap(u64, void).init(allocator); defer seen.deinit();
    // Own folder arguments not already in named_paths
    for (arg of analysis.own_folder_arguments) {
        let is_named = false;
        for (np of analysis.named_paths) { if (np.operand == arg.operand) { is_named = true; break; } }
        if (is_named) continue;
        if (arg.callee == null || is_builtin_function(files, graph, file, arg.callee.?)) continue;
        if (is_in_left_out_code(files, left_out, file, arg.operand)) continue;
        if (folder_is_listed_in_part(allocator, files, sources, provider, folder)?) {
            const h = hash_bytes(folder);
            if (!seen.contains(h)) {
                seen.put(h, {})?;
                let p = std.array_list.Managed(u8).init(allocator); errdefer p.deinit();
                p.appendSlice(folder)?;
                found.append(ExcludedPathDiagnostic{ operand: arg.operand, path: p, code: .FolderListedInPart })?;
            }
        }
    }
    for (np of analysis.named_paths) {
        if (np.needed_on_disk != null) continue;
        if (np.callee == null || is_builtin_function(files, graph, file, np.callee.?)) continue;
        if (is_in_left_out_code(files, left_out, file, np.operand)) continue;
        let path = from_argument(allocator, folder, files.atoms.bytes(np.path))?; errdefer path.deinit();
        const h = hash_bytes(path.items);
        if (!seen.contains(h) && (folder_is_listed_in_part(allocator, files, sources, provider, path.items)?)) {
            seen.put(h, {})?;
            found.append(ExcludedPathDiagnostic{ operand: np.operand, path: path, code: .FolderListedInPart })?;
        } else { path.deinit(); }
    }
    return found;
}
fn folder_is_listed_in_part(allocator: std.mem.Allocator, files: *const ProgramFiles, sources: *const Sources, provider: *const SourceProvider, path: []const u8): bool! {
    const listed_opt = provider.list_excluded_folder(path);
    if (listed_opt == null) return false;
    const listed = listed_opt.?;
    if (listed.len == 0) return false;
    let any_there = false;
    let all_there = true;
    for (entry of listed) {
        let norm = from_native(allocator, entry)?; defer norm.deinit();
        let is_there = provider.is_embedded_implicitly(entry);
        if (!is_there) {
            if (f := files.find_by_path(norm.items)) { is_there = !sources.is_data(f); }
        }
        if (is_there) { any_there = true; } else { all_there = false; }
    }
    return any_there && !all_there;
}
pub fn is_assigned_to_variable(files: *const ProgramFiles, file: FileId, operand: ExprId): bool {
    const hir = files.hir(file);
    const above: ExprId = switch (files.bound(file).parent_of_expr(operand)) {
        .Expr a => a,
        else => return false,
    };
    if (above >= hir.exprs.len) return false;
    return switch (hir.exprs[above].kind) {
        .Assign asgn => !asgn.has_op && asgn.value == operand && asgn.target < hir.exprs.len
            && switch (hir.exprs[asgn.target].kind) { .Ident => true, else => false },
        else => false,
    };
}
pub fn may_search_from(files: *const ProgramFiles, graph: *const ModuleGraph, file: FileId, start: ExprId): bool {
    const hir = files.hir(file);
    const bound = files.bound(file);
    const parent = bound.parent_of_expr(start);
    const around_parent = switch (parent) {
        .Prop prop => if (prop < bound.prop_owner.len) bound.parent_of_expr(bound.prop_owner[prop]) else Parent.None,
        else => parent,
    };
    const around: ExprId = switch (around_parent) { .Expr a => a, else => return false };
    if (around >= hir.exprs.len) return false;
    const call: CallId = switch (hir.exprs[around].kind) { .Call c => c, .New c => c, else => return false };
    if (call >= hir.calls.len) return false;
    let name = hir.calls[call].callee;
    let guard: usize = 0;
    while (name < hir.exprs.len && guard < 64) : (guard += 1) {
        switch (hir.exprs[name].kind) { .Dot d => { name = d.obj; }, else => break }
    }
    let called: ModuleRef? = null;
    let val_expr = name;
    switch (bound.binding(name)) {
        .Symbol sym => {
            switch (graph.import_binding(file, sym)) {
                .Variable func => { called = ModuleRef{ File: func.file }; },
                .Namespace m => { called = m; },
                .NamespaceRead m => { called = m; },
                .Exports m => { called = m; },
                .Synthetic id => { called = graph.synthetic_export(id); },
                .Local => { if (name == hir.calls[call].callee) called = ModuleRef{ File: file }; },
                else => {},
            }
            switch (bound.binding_initializer(sym)) {
                .Expression src => { val_expr = src; },
                .PatternProperty src => { val_expr = src; },
                .None => {},
            }
        },
        else => {},
    }
    if (req := graph.find_site_answer(file, val_expr)) { switch (req) { .Module m => { called = m; }, .Other => {} } }
    if (called == null) return false;
    const called_file: FileId = switch (called.?) {
        .File f => f,
        .Facade f => f,
        else => return false,
    };
    const a_start: usize = if (hir.exprs[around].pos <= hir.text.len) hir.exprs[around].pos else hir.text.len;
    const a_end: usize = if (hir.exprs[around].end <= hir.text.len && hir.exprs[around].end >= a_start) hir.exprs[around].end else a_start;
    const written = hir.text[a_start..a_end];
    const called_text = files.hir(called_file).text;
    const texts: [2][]const u8 = [ written, called_text ];
    for (text of texts) {
        if (bytes_contains(text, "package.json") && !bytes_contains(text, ".node\"") && !bytes_contains(text, ".node'") && !bytes_contains(text, ".node`")
            && !bytes_contains(text, ".node$"))
        { return true; }
    }
    return false;
}
pub fn find_searches_missing_manifests(
    allocator: std.mem.Allocator,
    files: *const ProgramFiles,
    graph: *const ModuleGraph,
    left_out: *const LeftOutCode,
    file: FileId,
    provider: *const SourceProvider,
    manifests: *std.AutoHashMap(u64, void),
): (std.array_list.Managed(ExcludedPathDiagnostic))! {
    let found = std.array_list.Managed(ExcludedPathDiagnostic).init(allocator);
    errdefer { for (*f of found.items) f.~init(); found.deinit(); }
    const module = files.file_name(file);
    const folder = parent_directory(module);
    let seen = std.AutoHashMap(Atom, void).init(allocator); defer seen.deinit();
    const analysis = files.analysis(file);
    for (named of analysis.named_paths) {
        let may_search = named.is_passed_to_package;
        if (!may_search) {
            if (callee := named.callee) {
                const is_sym = switch (files.bound(file).binding(callee)) { .Symbol => true, else => false };
                may_search = is_sym && !is_builtin_function(files, graph, file, callee);
            } else { may_search = true; }
        }
        const is_next_step = named.callee == null && is_assigned_to_variable(files, file, named.operand);
        if (named.needed_on_disk != null || !may_search || is_next_step) continue;
        let path = from_argument(allocator, folder, files.atoms.bytes(named.path))?; errdefer path.deinit();
        if (provider.search_misses_manifest(module, path.items) && !is_in_left_out_code(files, left_out, file, named.operand)
            && !seen.contains(named.path))
        {
            seen.put(named.path, {})?;
            found.append(ExcludedPathDiagnostic{ operand: named.operand, path: path, code: .SearchMissesPackageJson })?;
        } else { path.deinit(); }
    }
    let start_opt: ExprId? = null;
    for (pair of analysis.module_relative_reads) {
        if (binary_search_u32(analysis.unknown_path_reads, pair.operand) && bytes_ends_with(files.atoms.bytes(pair.atom), "package.json")
            && !is_in_left_out_code(files, left_out, file, pair.operand))
        { start_opt = pair.operand; break; }
    }
    if (start_opt == null) {
        for (arg of analysis.own_folder_arguments) {
            let is_named_other = false;
            for (np of analysis.named_paths) {
                if (np.operand == arg.operand) {
                    let p = from_argument(allocator, folder, files.atoms.bytes(np.path))?; defer p.deinit();
                    if (!bytes_eql(p.items, module)) { is_named_other = true; break; }
                }
            }
            if (!is_named_other && may_search_from(files, graph, file, arg.operand) && !is_in_left_out_code(files, left_out, file, arg.operand))
            { start_opt = arg.operand; break; }
        }
    }
    if (start := start_opt) {
        if (pkg := provider.find_package_folder(module)) {
            let manifest = from_native(allocator, pkg)?; defer manifest.deinit();
            manifest.appendSlice("/package.json")?;
            const mh = hash_bytes(manifest.items);
            if (provider.is_embeddable_only_by_asset(module, manifest.items) && !provider.is_embedded_implicitly(manifest.items)
                && !manifests.contains(mh))
            {
                manifests.put(mh, {})?;
                let fp = std.array_list.Managed(u8).init(allocator); errdefer fp.deinit();
                fp.appendSlice(folder)?;
                found.append(ExcludedPathDiagnostic{ operand: start, path: fp, code: .SearchMissesPackageJson })?;
            }
        }
    }
    return found;
}
pub fn find_excluded_named_paths(
    allocator: std.mem.Allocator,
    view: *const ProgramView,
    graph: *const ModuleGraph,
    left_out: *const LeftOutCode,
    file: FileId,
    reads: []const FileRead,
    provider: *const SourceProvider,
): (std.array_list.Managed(ExcludedPathDiagnostic))! {
    let found = std.array_list.Managed(ExcludedPathDiagnostic).init(allocator);
    errdefer { for (*f of found.items) f.~init(); found.deinit(); }
    const files = view.files;
    const sources = view.sources;
    const module = files.file_name(file);
    const is_of_project = provider.is_own_module_of_project(module);
    const folder = parent_directory(module);
    let seen = std.AutoHashMap(u64, void).init(allocator); defer seen.deinit();
    let listed_paths = std.AutoHashMap(u64, void).init(allocator); defer listed_paths.deinit();
    let run_paths = std.AutoHashMap(u64, void).init(allocator); defer run_paths.deinit();
    for (r of reads) {
        const h = hash_bytes(r.path.items);
        if (r.is_listing) listed_paths.put(h, {})?;
        if (!r.is_ruled_out) run_paths.put(h, {})?;
    }
    const all_named = files.analysis(file).named_paths;
    for (named of all_named) {
        let path_buf = from_argument(allocator, folder, files.atoms.bytes(named.path))?; errdefer path_buf.deinit();
        const path = path_buf.items;
        const ph = hash_bytes(path);
        if (seen.contains(ph)) { path_buf.deinit(); continue; }
        let names_folder_alone = true;
        if (callee := named.callee) {
            let prefix_below = std.array_list.Managed(u8).init(allocator); defer prefix_below.deinit();
            prefix_below.appendSlice(path)?;
            if (!bytes_ends_with(path, "/")) prefix_below.append('/')?;
            for (other of all_named) {
                if (other.callee != null && other.callee.? == callee) {
                    let op = from_argument(allocator, folder, files.atoms.bytes(other.path))?; defer op.deinit();
                    if (!bytes_eql(op.items, path) && bytes_starts_with(op.items, prefix_below.items)) { names_folder_alone = false; break; }
                }
            }
        }
        const is_read_below = named.needed_on_disk == null && !named.is_passed_to_package && is_of_project && named.callee != null
            && may_read_where_called(files, graph, file, named.callee.?) && names_folder_alone;
        let code_opt: DiagnosticCode? = null;
        if (du := named.needed_on_disk) {
            code_opt = if (du == .Program) .NamedPathNotEmbedded else .PathNeededOnDisk;
        } else if (named.is_passed_to_package && is_of_project) {
            code_opt = .NamedPathNotEmbedded;
        } else if (is_read_below) { code_opt = .NamedPathNotEmbedded; }
        if (code_opt == null) { path_buf.deinit(); continue; }
        const code = code_opt.?;
        let is_code = false;
        if (f := files.find_by_path(path)) { is_code = !sources.is_data(f); }
        const is_around_module = is_at_or_below(module, path) && (named.needed_on_disk == null || named.needed_on_disk.? != .WorkingFolder);
        const is_embedded = code == .NamedPathNotEmbedded && provider.is_embedded_implicitly(path);
        if (is_around_module || is_code || is_embedded) { path_buf.deinit(); continue; }
        seen.put(ph, {})?;
        let is_left_out = false;
        if (code == .PathNeededOnDisk) {
            is_left_out = provider.is_on_disk_path(path);
        } else {
            let holds_files = false;
            if (listed := provider.list_excluded_folder(path)) {
                if (listed.len > 0 && (is_excluded_folder(allocator, files, sources, provider, path, null)?)) { holds_files = true; }
            }
            if (is_read_below) {
                let any_asset = false;
                if (listed := provider.list_excluded_folder(path)) {
                    for (item of listed) { if (provider.is_in_asset(item)) { any_asset = true; break; } }
                }
                is_left_out = !listed_paths.contains(ph) && !any_asset && holds_files;
            } else { is_left_out = !run_paths.contains(ph) && (provider.is_embeddable_only_by_asset(module, path) || holds_files); }
        }
        if (is_left_out && !is_in_left_out_code(files, left_out, file, named.operand)) {
            found.append(ExcludedPathDiagnostic{ operand: named.operand, path: path_buf, code: code })?;
        } else { path_buf.deinit(); }
    }
    return found;
}
pub fn embed_unless_code(
    allocator: std.mem.Allocator,
    files: *const ProgramFiles,
    sources: *const Sources,
    provider: *SourceProvider,
    entry: []const u8,
    module: []const u8,
    path: []const u8,
): bool! {
    let norm = from_native(allocator, path)?; defer norm.deinit();
    if (found := files.find_by_path(norm.items)) { if (!sources.is_data(found)) return false; }
    return provider.embed_file_implicitly(entry, module, path);
}
pub fn keep_paths_of_code_that_file_system_sees(view: *const ProgramView, left_out: *const LeftOutCode, provider: *SourceProvider)! {
    const files = view.files;
    const sources = view.sources;
    for (file of files.compiled_files) {
        if (!sources.is_data(file) && !binary_search_u32(left_out.files.items, file)) { provider.keep_path_of_code_that_file_system_sees(files.file_name(file))?; }
    }
}
pub fn keep_where_parsers_refused_data(allocator: std.mem.Allocator, view: *const ProgramView, left_out: *const LeftOutCode, provider: *SourceProvider)! {
    const files = view.files;
    const sources = view.sources;
    let msg_buf = std.array_list.Managed(u8).init(allocator); defer msg_buf.deinit();
    for (file of files.compiled_files) {
        if (binary_search_u32(left_out.files.items, file)) continue;
        const source_opt = files.parsed_source(file);
        if (source_opt == null) continue;
        const source = source_opt.?;
        if (source.refused_at == null) continue;
        const place = source.refused_at.?;
        const paths = sources.module_paths(file);
        let msg: []const u8 = "";
        if (pf := source.parse_failure) { if (bytes_eql(pf, JSON_PARSE_ERROR_FOR_BLANK_TEXT)) msg = pf; }
        if (msg.len == 0) {
            msg_buf.clearRetainingCapacity();
            msg_buf.appendSlice("\"")?;
            msg_buf.appendSlice(paths.display_path)?;
            msg_buf.appendSlice("\" could not be parsed as ")?;
            msg_buf.appendSlice(type_attribute_of(place.loader))?;
            msg = msg_buf.items;
        }
        provider.keep_where_text_is_refused(paths.public_path, place.loader == .Json, msg, place.line, place.column, place.offset, place.length)?;
    }
}
pub fn warn_about_kept_paths(
    allocator: std.mem.Allocator,
    diagnostics: *Diagnostics,
    view: *const ProgramView,
    graph: *const ModuleGraph,
    left_out: *const LeftOutCode,
    project_root: []const u8,
    provider: *const SourceProvider,
    files_that_name_paths: []const FileId,
    folders_entered: []const OwnedPath,
    way_to_ship: []const u8,
)! {
    const files = view.files;
    let kept = std.array_list.Managed(NamedFileEntry).init(allocator);
    defer { for (*k of kept.items) k.~init(); kept.deinit(); }
    for (file of files_that_name_paths) {
        const analysis = files.analysis(file);
        const module = files.file_name(file);
        const folder = parent_directory(module);
        for (pair of analysis.kept_paths) {
            let path = from_argument(allocator, folder, files.atoms.bytes(pair.atom))?; errdefer path.deinit();
            if (files.find_by_path(path.items) == null && provider.is_own_module_of_project(module)
                && provider.is_embeddable_only_by_asset(module, path.items) && !is_in_left_out_code(files, left_out, file, pair.operand))
            {
                kept.append(NamedFileEntry{ file: file, operand: pair.operand, path: path })?;
            } else { path.deinit(); }
        }
    }
    if (kept.items.len == 0) return;
    let any_unknown = false;
    for (file of files.compiled_files) {
        const a = files.analysis(file);
        if (a.unknown_path_reads.len > 0 || a.reading_functions.len > 0) { any_unknown = true; break; }
    }
    if (!any_unknown) return;
    let known = std.AutoHashMap(u64, void).init(allocator); defer known.deinit();
    let created = collect_paths_created(allocator, files)?;
    defer { for (*c of created.items) c.~init(); created.deinit(); }
    for (c of created.items) { known.put(hash_bytes(c.bytes.items), {})?; }
    for (file of files_that_name_paths) {
        let reads = list_file_reads(allocator, files, graph, folders_entered, file)?;
        defer { for (*r of reads.items) r.~init(); reads.deinit(); }
        for (r of reads.items) { known.put(hash_bytes(r.path.items), {})?; }
        const folder = parent_directory(files.file_name(file));
        for (np of files.analysis(file).named_paths) {
            if (np.needed_on_disk != null || np.is_passed_to_package) {
                let p = from_argument(allocator, folder, files.atoms.bytes(np.path))?; defer p.deinit();
                known.put(hash_bytes(p.items), {})?;
            }
        }
    }
    for (item of kept.items) {
        const h = hash_bytes(item.path.items);
        if (known.contains(h)) continue;
        known.put(h, {})?;
        const span = Span.of_node(files.hir(item.file), item.file, NodeData{ Expr: item.operand });
        const name = compute_display_path(project_root, item.path.items);
        const args: [2][]const u8 = [ name, way_to_ship ];
        let warning = Diagnostic.init(diagnostics.items.allocator, .NamedPathNotEmbedded, span, args[0..])?;
        diagnostics.add(move warning)?;
    }
}
pub fn warn_about_unembedded_reads(
    allocator: std.mem.Allocator,
    diagnostics: *Diagnostics,
    view: *const ProgramView,
    graph: *const ModuleGraph,
    left_out: *const LeftOutCode,
    project_root: []const u8,
    provider: *SourceProvider,
    output: CompiledOutput,
    explain: u8,
)! {
    const lists_files = (explain & EXPLAIN_TEXT) != 0;
    const way_to_ship = way_to_ship_file(output);
    const files = view.files;
    const sources = view.sources;
    const entry_opt: ([]const u8)? = if (files.entry_points.len > 0) files.file_name(files.entry_points[0]) else null;
    let files_that_name_paths = std.array_list.Managed(FileId).init(allocator); defer files_that_name_paths.deinit();
    for (file of files.compiled_files) {
        if (!binary_search_u32(left_out.files.items, file) && names_paths(files.analysis(file))) { files_that_name_paths.append(file)?; }
    }
    let named_files = NamedFiles.init(allocator); defer named_files.~init();
    let folders_entered = find_folders_entered(allocator, files, left_out)?;
    defer { for (*f of folders_entered.items) f.~init(); folders_entered.deinit(); }
    let folders_embedded = std.AutoHashMap(u64, void).init(allocator); defer folders_embedded.deinit();
    let patterns_embedded = std.AutoHashMap(u64, void).init(allocator); defer patterns_embedded.deinit();
    // Pass 1: implicit embedding of reads, named paths, and patterns
    for (file of files_that_name_paths.items) {
        const module = files.file_name(file);
        const folder = parent_directory(module);
        let asked_about = std.AutoHashMap(u64, void).init(allocator); defer asked_about.deinit();
        let reads = list_file_reads(allocator, files, graph, folders_entered.items, file)?;
        defer { for (*r of reads.items) r.~init(); reads.deinit(); }
        for (read of reads.items) {
            if (read.access == .Query) {
                asked_about.put(hash_bytes(read.path.items), {})?;
                continue;
            }
            if (entry := entry_opt) {
                if (!is_in_left_out_code(files, left_out, file, read.operand)) {
                    * = provider.embed_file_implicitly(entry, module, read.path.items)?;
                    const fk = hash_two(folder, read.path.items);
                    if (read.is_listing && !folders_embedded.contains(fk)) {
                        folders_embedded.put(fk, {})?;
                        for (listed of provider.list_files_to_embed(read.path.items, true)) {
                            if (embed_unless_code(allocator, files, sources, provider, entry, module, listed)?) { named_files.add(file, read.operand, listed)?; }
                        }
                    }
                }
            }
        }
        const analysis = files.analysis(file);
        let needed_atoms = std.AutoHashMap(Atom, void).init(allocator); defer needed_atoms.deinit();
        for (np of analysis.named_paths) {
            if (du := np.needed_on_disk) { if (du != .Program) needed_atoms.put(np.path, {})?; }
        }
        for (named of analysis.named_paths) {
            let path = from_argument(allocator, folder, files.atoms.bytes(named.path))?; defer path.deinit();
            const may_be_program = named.callee == null && asked_about.contains(hash_bytes(path.items));
            if (!needed_atoms.contains(named.path) && !may_be_program && files.find_by_path(path.items) == null
                && !is_in_left_out_code(files, left_out, file, named.operand))
            {
                let embedded = false;
                if (named.needed_on_disk != null && named.needed_on_disk.? == .Program && entry_opt != null) {
                    embedded = provider.embed_file_implicitly(entry_opt.?, module, path.items)?;
                } else { embedded = provider.embed_named_file(module, path.items)?; }
                if (embedded) named_files.add(file, named.operand, path.items)?;
            }
        }
        const pat_slices: [2][]const ExprPatternTriple = [ analysis.module_relative_patterns, analysis.patterns_ruled_out ];
        for (pat_slice of pat_slices) {
            for (pat_item of pat_slice) {
                if (entry_opt == null) continue;
                const prefix = files.atoms.bytes(pat_item.prefix);
                const suffix = files.atoms.bytes(pat_item.suffix);
                let pat_opt = PathPattern.create(allocator, folder, prefix, suffix)?;
                if (pat_opt == null) continue;
                let pattern = pat_opt.?; defer pattern.~init();
                const is_any_own = !pattern.names_folder && pattern.matches_every_file();
                if (is_any_own || is_in_left_out_code(files, left_out, file, pat_item.operand)) continue;
                if (binary_search_u32(analysis.path_queries, pat_item.operand)) continue;
                const pk = hash_three(folder, pattern.start.items, suffix);
                if (patterns_embedded.contains(pk)) continue;
                patterns_embedded.put(pk, {})?;
                for (found_path of provider.list_files_to_embed(pattern.folder.items, pattern.names_folder)) {
                    if ((pattern.matches(allocator, found_path)?)
                        && (embed_unless_code(allocator, files, sources, provider, entry_opt.?, module, found_path)?))
                    { named_files.add(file, pat_item.operand, found_path)?; }
                }
            }
        }
    }
    // Pass 2: emit diagnostics for unembedded reads, excluded paths, and patterns
    let noted = std.AutoHashMap(u64, void).init(allocator); defer noted.deinit();
    let manifests = std.AutoHashMap(u64, void).init(allocator); defer manifests.deinit();
    let created = collect_paths_created(allocator, files)?;
    defer { for (*c of created.items) c.~init(); created.deinit(); }
    let listers = find_listers(allocator, files, left_out, provider)?; defer listers.deinit();
    for (file of files_that_name_paths.items) {
        const module = files.file_name(file);
        const folder = parent_directory(module);
        const is_of_package = !provider.is_own_module_of_project(module);
        const names_build_paths = may_name_build_machine_paths(files, sources, graph, file);
        let reads = list_file_reads(allocator, files, graph, folders_entered.items, file)?;
        defer { for (*r of reads.items) r.~init(); reads.deinit(); }
        let read_by = std.AutoHashMap(u64, void).init(allocator); defer read_by.deinit();
        for (r of reads.items) { if (!r.is_ruled_out) read_by.put(hash_expr_and_path(r.operand, r.path.items), {})?; }
        for (read of reads.items) {
            const path = read.path.items;
            const is_query = read.access == .Query;
            let code_file: FileId? = null;
            if (f := files.find_by_path(path)) { if (!sources.is_data(f)) code_file = f; }
            const is_code = code_file != null;
            const is_text = !(is_code && (is_query || read.is_listing));
            if (is_query && is_of_package) continue;
            if (is_text && provider.is_embedded_implicitly(path)) {
                if (is_query || !lists_files || is_in_left_out_code(files, left_out, file, read.operand)) continue;
                const span = Span.of_node(files.hir(file), file, NodeData{ Expr: read.operand });
                const name = compute_display_path(project_root, path);
                if (cf := code_file) {
                    let sbuf: [32]u8 = undefined;
                    const sstr = std.fmt.bufPrint(sbuf[0..], "{d}", .{ sources.byte_count(cf) }) catch "";
                    const args: [2][]const u8 = [ name, sstr ];
                    let note = Diagnostic.init(diagnostics.items.allocator, .TextOfCodeEmbedded, span, args[0..])?;
                    diagnostics.add(move note)?;
                } else {
                    const args: [1][]const u8 = [ name ];
                    let note = Diagnostic.init(diagnostics.items.allocator, .FileEmbeddedImplicitly, span, args[0..])?;
                    diagnostics.add(move note)?;
                }
                noted.put(hash_bytes(path), {})?;
                continue;
            }
            if (read.is_ruled_out) continue;
            const is_not_embedded = !is_code && (provider.is_embeddable_only_by_asset(module, path)
                    || (read.is_listing && (is_excluded_folder(allocator, files, sources, provider, path, null)?)));
            const may_not_be_embedded = !is_code && !is_not_embedded && provider.is_embedding_undecided(module, path);
            if (!is_not_embedded && !may_not_be_embedded) {
                if (!is_code && provider.is_asset_unreachable(module, path)
                    && !names_build_paths && !is_in_left_out_code(files, left_out, file, read.operand))
                {
                    const span = Span.of_node(files.hir(file), file, NodeData{ Expr: read.operand });
                    const name = compute_display_path(project_root, path);
                    const args: [1][]const u8 = [ name ];
                    let diag = Diagnostic.init(diagnostics.items.allocator, .EmbeddedFileUnreachable, span, args[0..])?;
                    diagnostics.add(move diag)?;
                }
                continue;
            }
            if (is_in_left_out_code(files, left_out, file, read.operand)) continue;
            if (is_within_other_read(files, file, &read_by, &read)) continue;
            const span = Span.of_node(files.hir(file), file, NodeData{ Expr: read.operand });
            const name = compute_display_path(project_root, path);
            if (link := provider.find_symlink_in_asset(path)) {
                const link_disp = compute_display_path(project_root, link);
                const args: [2][]const u8 = [ name, link_disp ];
                let warning = Diagnostic.init(diagnostics.items.allocator, .FileBehindAssetSymlink, span, args[0..])?;
                if (is_not_embedded) {
                    diagnostics.add(move warning)?;
                } else { let rendered = Diagnostics.render(allocator, &warning)?; provider.warn_if_not_embedded(path, move rendered)?; }
            } else {
                const args: [1][]const u8 = [ name ];
                let warning = Diagnostic.init(diagnostics.items.allocator, .UnembeddedFileRead, span, args[0..])?;
                if (is_not_embedded) {
                    diagnostics.add(move warning)?;
                } else { let rendered = Diagnostics.render(allocator, &warning)?; provider.warn_if_not_embedded(path, move rendered)?; }
            }
        }
        let excluded = find_excluded_named_paths(allocator, view, graph, left_out, file, reads.items, provider)?;
        defer { for (*e of excluded.items) e.~init(); excluded.deinit(); }
        let missing_man = find_searches_missing_manifests(allocator, files, graph, left_out, file, provider, &manifests)?;
        defer { for (*m of missing_man.items) m.~init(); missing_man.deinit(); }
        let part_listed = find_folders_listed_in_part(allocator, view, graph, left_out, file, &listers, provider)?;
        defer { for (*p of part_listed.items) p.~init(); part_listed.deinit(); }
        const diag_lists: [3][]const ExcludedPathDiagnostic = [ excluded.items, missing_man.items, part_listed.items ];
        for (dlist of diag_lists) {
            for (item of dlist) {
                const holds_module = is_at_or_below(module, item.path.items);
                let is_created = false;
                for (c of created.items) {
                    if (is_at_or_below(c.bytes.items, item.path.items) || is_at_or_below(item.path.items, c.bytes.items)) { is_created = true; break; }
                }
                if (is_created && !holds_module) continue;
                const span = Span.of_node(files.hir(file), file, NodeData{ Expr: item.operand });
                let disp = compute_display_path(project_root, item.path.items);
                if (disp.len == 0) disp = ".";
                const args: [2][]const u8 = [ disp, way_to_ship ];
                let warning = Diagnostic.init(diagnostics.items.allocator, item.code, span, args[0..])?;
                diagnostics.add(move warning)?;
            }
        }
        const analysis = files.analysis(file);
        for (pat_item of analysis.module_relative_patterns) {
            const prefix = files.atoms.bytes(pat_item.prefix);
            const suffix = files.atoms.bytes(pat_item.suffix);
            let pat_opt = PathPattern.create(allocator, folder, prefix, suffix)?;
            if (pat_opt == null) continue;
            let pattern = pat_opt.?; defer pattern.~init();
            if (binary_search_u32(analysis.path_queries, pat_item.operand) || is_in_left_out_code(files, left_out, file, pat_item.operand))
            { continue; }
            if (pattern.names_folder) {
                if (is_excluded_folder(allocator, files, sources, provider, pattern.folder.items, &pattern)?) {
                    const span = Span.of_node(files.hir(file), file, NodeData{ Expr: pat_item.operand });
                    const name = compute_display_path(project_root, pattern.folder.items);
                    const args: [1][]const u8 = [ name ];
                    let warning = Diagnostic.init(diagnostics.items.allocator, .UnembeddedFileRead, span, args[0..])?;
                    diagnostics.add(move warning)?;
                }
            } else if (!pattern.matches_every_file() || lists_own_folder(files, file, reads.items)) {
                let own_files = list_excluded_own_files(allocator, files, sources, provider, module, &pattern)?;
                defer { for (*p of own_files.items) p.~init(); own_files.deinit(); }
                for (own_p of own_files.items) {
                    const span = Span.of_node(files.hir(file), file, NodeData{ Expr: pat_item.operand });
                    const name = compute_display_path(project_root, own_p.bytes.items);
                    const args: [1][]const u8 = [ name ];
                    let warning = Diagnostic.init(diagnostics.items.allocator, .UnembeddedFileRead, span, args[0..])?;
                    diagnostics.add(move warning)?;
                }
            }
        }
    }
    warn_about_kept_paths(allocator, diagnostics, view, graph, left_out, project_root, provider, files_that_name_paths.items, folders_entered.items, way_to_ship)?;
    if (lists_files) { named_files.describe(allocator, diagnostics, view, project_root, provider, &noted)?; }
}

// ============================================================================
// BoundGraph & Build (1:1 with impl BoundGraph & impl Build in bind_stage.rs)
// ============================================================================
pub struct BoundGraph {
    graph: ModuleGraph, left_out: LeftOutCode, known_helpers: KnownHelpers,
    fn with_builtin_types(move _, allocator: std.mem.Allocator, builtin_type_count: usize): BoundProject {
        return BoundProject{
            graph: _.graph, left_out: _.left_out, known_helpers: _.known_helpers, builtin_type_count: builtin_type_count,
            page_manifests: std.array_list.Managed(PageManifestEntry).init(allocator),
        };
    }
    ~init() { _.graph.~init(); _.left_out.~init(); }
}
pub struct BoundProject {
    graph: ModuleGraph, left_out: LeftOutCode, known_helpers: KnownHelpers, builtin_type_count: usize,
    page_manifests: std.array_list.Managed(PageManifestEntry),
    ~init() { _.graph.~init(); _.left_out.~init(); for (*pm of _.page_manifests.items) pm.~init(); _.page_manifests.deinit(); }
}
pub struct BoundBuild {
    application: BoundProject, runtime: BoundProject,
    ~init() { _.application.~init(); _.runtime.~init(); }
}
pub struct FoundEntryPointInfo { is_guess: bool, only_matches_pattern: bool, because: FoundBecause, starts: []const FileExprPair, }
pub struct BuildOptions {
    runs_tests_flag: bool, runs_in_place: bool, admits_inspector: bool, isolates_code_from_disk: bool, counts_executions: bool,
    output: CompiledOutput, explain: u8, project_root: []const u8, root_directory: []const u8, entry_point_count: usize,
    fn runs_tests(): bool { return _.runs_tests_flag; }
}
pub struct WorkerNameEntry {
    source_path: std.array_list.Managed(u8),
    ~init() { _.source_path.deinit(); }
}
pub struct StartedWorkers {
    names_plugin: bool, levels_above_root: usize, names: std.array_list.Managed(WorkerNameEntry),
    static fn init(allocator: std.mem.Allocator): StartedWorkers {
        return StartedWorkers{
            names_plugin: false, levels_above_root: 0, names: std.array_list.Managed(WorkerNameEntry).init(allocator),
        };
    }
    ~init() { for (*n of _.names.items) n.~init(); _.names.deinit(); }
}
pub struct Build {
    allocator: std.mem.Allocator, options: *const BuildOptions, provider: *SourceProvider, platform: Platform,
    diagnostics: Diagnostics, files_of_guesses: std.array_list.Managed(FileId),
    missing_node_workers: std.array_list.Managed(Diagnostic), resolves_that_miss: std.array_list.Managed(Diagnostic),
    adjacent_web_assembly: std.array_list.Managed(AdjacentWasmEntry), started_workers: StartedWorkers,
    stays_in_compiled_files: bool,
    static fn init(allocator: std.mem.Allocator, options: *const BuildOptions, provider: *SourceProvider, platform: Platform): Build {
        return Build{
            allocator: allocator, options: options, provider: provider, platform: platform,
            diagnostics: Diagnostics.init(allocator), files_of_guesses: std.array_list.Managed(FileId).init(allocator),
            missing_node_workers: std.array_list.Managed(Diagnostic).init(allocator),
            resolves_that_miss: std.array_list.Managed(Diagnostic).init(allocator),
            adjacent_web_assembly: std.array_list.Managed(AdjacentWasmEntry).init(allocator),
            started_workers: StartedWorkers.init(allocator), stays_in_compiled_files: false,
        };
    }
    fn runner_starts_entry_points(): bool { return _.options.runs_tests(); }
    fn say_why_forms_under_written_types_are_refused(*_, files: *const ProgramFiles, named_by_load_sites: []const FileId)! {
        for (file of files.compiled_files) {
            if (source := files.parsed_source(file)) {
                if (said := source.said_where_type_is_written) {
                    if (binary_search_u32(named_by_load_sites, file)) {
                        const args: [1][]const u8 = [ said ];
                        let diag = Diagnostic.init(_.allocator, .LoadMessage, null, args[0..])?;
                        _.diagnostics.add(move diag)?;
                    }
                }
            }
        }
    }
    fn describe_guesses(*_, view: *const ProgramView, graph: *const ModuleGraph, left_out: *const LeftOutCode)! {
        for (file of _.files_of_guesses.items) {
            if (binary_search_u32(left_out.files.items, file)) continue;
            for (failure of graph.failures) {
                if (failure.importer == file && failure.reason.len > 0) {
                    const disp = view.sources.module_paths(file).display_path;
                    const args: [2][]const u8 = [ disp, failure.reason ];
                    let warning = Diagnostic.init(_.allocator, .ModuleFailure, null, args[0..])?;
                    _.diagnostics.add(move warning)?;
                    break;
                }
            }
        }
    }
    fn find_files_without_type_references(files: *const ProgramFiles, found_entry_points: []const FoundEntryPointInfo): (std.array_list.Managed(FileId))! {
        let guessed = std.array_list.Managed(FileId).init(_.allocator); errdefer guessed.deinit();
        if (_.files_of_guesses.items.len == 0) return guessed;
        let sure = std.AutoHashMap(FileId, void).init(_.allocator); defer sure.deinit();
        const written_count = _.options.entry_point_count;
        let idx: usize = 0;
        while (idx < files.entry_points.len) : (idx += 1) {
            let is_guess = false;
            if (idx >= written_count) {
                const fi = idx - written_count;
                if (fi < found_entry_points.len) { is_guess = found_entry_points[fi].is_guess || found_entry_points[fi].only_matches_pattern; }
            }
            if (!is_guess) sure.put(files.entry_points[idx], {})?;
        }
        for (file of _.files_of_guesses.items) { if (!sure.contains(file)) guessed.append(file)?; }
        return guessed;
    }
    fn bundle_pages(*_, view: *const ProgramView, graph: *const ModuleGraph): (std.array_list.Managed(PageManifestEntry))! {
        let out = std.array_list.Managed(PageManifestEntry).init(_.allocator);
        errdefer { for (*e of out.items) e.~init(); out.deinit(); }
        if (_.options.runs_tests() || _.options.runs_in_place || graph.error_count > 0) return out;
        const files = view.files;
        const sources = view.sources;
        let pages = std.array_list.Managed(FileId).init(_.allocator); defer pages.deinit();
        for (file of files.compiled_files) {
            if (sources.is_data(file) && sources.loader(file) == .Html && !graph.is_left_out(ModuleRef{ File: file })) { pages.append(file)?; }
        }
        if (pages.items.len == 0) return out;
        sort_u32(pages.items);
        for (page of pages.items) {
            let manifest = std.array_list.Managed(u8).init(_.allocator); errdefer manifest.deinit();
            const source_opt = files.parsed_source(page);
            if (source_opt != null && source_opt.?.plugin_module_path != null) {
                manifest.appendSlice(source_opt.?.plugin_module_path.?)?;
            } else { manifest.appendSlice(sources.diagnostic_path(page))?; }
            out.append(PageManifestEntry{ file: page, bytes: manifest })?;
        }
        return out;
    }
    fn bind_project(
        *_,
    project: ProjectId, view: *const ProgramView, graph: *ModuleGraph, reached: *const ReachedModules,
    left_out: *const LeftOutCode, found_entry_points: []const FoundEntryPointInfo, can_load_code_at_run_time: bool,
    ): KnownHelpers! {
        let steps = StepClock.init(.BindModules);
        let known_helpers = KnownHelpers.init();
        known_helpers.keep_private_states_in_collections();
        steps.end("known helpers");
        if (_.stays_in_compiled_files) graph.closed_world = true;
        steps.end("bind modules");
        const runs_tests = _.options.runs_tests();
        if (runs_tests) known_helpers.leave_replaceable_variables();
        for (file of view.files.compiled_files) {
            if (view.files.analysis(file).error_count > 0) {
                const args: [1][]const u8 = [ view.sources.module_paths(file).display_path ];
                let diag = Diagnostic.init(_.allocator, .FoldError, null, args[0..])?;
                _.diagnostics.add(move diag)?;
            }
        }
        steps.end("failures of modules, errors of folding");
        if (project == .Application && graph.error_count == 0) {
            let wasm = find_adjacent_web_assembly(_.allocator, view.files, left_out, _.provider)?;
            for (*old of _.adjacent_web_assembly.items) old.~init();
            _.adjacent_web_assembly.deinit();
            _.adjacent_web_assembly = wasm;
            finish_modules(_.allocator, graph, reached, left_out.files.items)?;
            if (reached.stores_loader_function) graph.computed_names_ask_loader = true;
            steps.end("finish modules");
            if (!runs_tests) {
                for (replaced of reached.replaced_loader_hooks) {
                    const span = Span.of_node(view.files.hir(replaced.file), replaced.file, NodeData{ Expr: replaced.assignment });
                    const args: [1][]const u8 = [ replaced.hook_name ];
                    let warning = Diagnostic.init(_.allocator, .LoaderFunctionNotAsked, span, args[0..])?;
                    _.diagnostics.add(move warning)?;
                }
            }
            if (!runs_tests && !_.options.runs_in_place) {
                for (pair of reached.deletions_from_module_cache) {
                    if (key_names_no_file_of_program(_.allocator, view.files, pair.file, pair.expr)?) continue;
                    const span = Span.of_node(view.files.hir(pair.file), pair.file, NodeData{ Expr: pair.expr });
                    let warning = Diagnostic.init(_.allocator, .DeletionFromModuleCacheDoesNothing, span, &[])?;
                    _.diagnostics.add(move warning)?;
                }
                for (pair of reached.stores_into_module_cache) {
                    if (key_names_no_file_of_program(_.allocator, view.files, pair.file, pair.expr)?) continue;
                    const span = Span.of_node(view.files.hir(pair.file), pair.file, NodeData{ Expr: pair.expr });
                    let warning = Diagnostic.init(_.allocator, .EntryStoredInModuleCacheIsNotAsked, span, &[])?;
                    _.diagnostics.add(move warning)?;
                }
                const linked = LinkedProject{
                    files: view.files, graph: graph, platform: _.platform, may_replace_evaluators: can_load_code_at_run_time,
                };
                for (pair of reached.places_that_hand_module_cache_on) {
                    if (!hands_module_cache_to_code_out_of_sight(&linked, pair.file, pair.expr)) continue;
                    const span = Span.of_node(view.files.hir(pair.file), pair.file, NodeData{ Expr: pair.expr });
                    let warning = Diagnostic.init(_.allocator, .ModuleCacheIsHandedOn, span, &[])?;
                    _.diagnostics.add(move warning)?;
                }
            }
            warn_where_modules_are_reset(&_.diagnostics, view, left_out)?;
            for (*w of _.missing_node_workers.items) {
                const unreached = if (sp := w.span) lies_in_left_out_code(view.files, left_out, sp) else false;
                if (!unreached) { let c = w.clone(_.allocator)?; _.diagnostics.add(move c)?; }
                w.~init();
            }
            _.missing_node_workers.clearRetainingCapacity();
            for (*w of _.resolves_that_miss.items) {
                const unreached = if (sp := w.span) lies_in_left_out_code(view.files, left_out, sp) else false;
                if (!unreached) { let c = w.clone(_.allocator)?; _.diagnostics.add(move c)?; }
                w.~init();
            }
            _.resolves_that_miss.clearRetainingCapacity();
            if (!_.options.runs_in_place) {
                const has_found_data = name_data_files_found_by_patterns(_.allocator, &_.diagnostics, view, left_out, _.provider, (_.options.explain & EXPLAIN_TEXT) != 0)?;
                if (has_found_data) { keep_paths_of_code_that_file_system_sees(view, left_out, _.provider)?; }
                keep_where_parsers_refused_data(_.allocator, view, left_out, _.provider)?;
                if (!runs_tests) {
                    _.describe_guesses(view, graph, left_out)?;
                    embed_files_for_addons(_.allocator, view.files, _.provider)?;
                    embed_files_resolved(_.allocator, view, left_out, _.provider)?;
                    warn_about_unembedded_reads(_.allocator, &_.diagnostics, view, graph, left_out, _.options.project_root, _.provider, _.options.output, _.options.explain)?;
                }
            }
            steps.end("warnings");
            graph.leave_out_files(left_out.files.items)?;
            const written_count = _.options.entry_point_count;
            let fi: usize = 0;
            while (fi < found_entry_points.len && written_count + fi < view.files.entry_points.len) : (fi += 1) {
                const ep = view.files.entry_points[written_count + fi];
                if (binary_search_u32(left_out.files.items, ep)) {
                    const ep_path = view.files.file_name(ep);
                    let wi: usize = 0;
                    for (*wn of _.started_workers.names.items) {
                        if (bytes_eql(wn.source_path.items, ep_path)) {
                            wn.~init();
                        } else { _.started_workers.names.items[wi] = wn.*; wi += 1; }
                    }
                    _.started_workers.names.items.len = wi;
                }
            }
            steps.end("leave out files");
        }
        steps.end("finish the plan");
        return known_helpers;
    }
    ~init() {
        _.diagnostics.~init();
        _.files_of_guesses.deinit();
        for (*m of _.missing_node_workers.items) m.~init();
        _.missing_node_workers.deinit();
        for (*r of _.resolves_that_miss.items) r.~init();
        _.resolves_that_miss.deinit();
        for (*w of _.adjacent_web_assembly.items) w.~init();
        _.adjacent_web_assembly.deinit();
        _.started_workers.~init();
    }
}

// ============================================================================
// Pure utility helpers
// ============================================================================
pub fn type_attribute_of(loader: Loader): []const u8 {
    return switch (loader) {
        .Json => "json",
        .Html => "html",
        .Text => "text",
        .File => "file",
        .Wasm => "wasm",
        .Napi => "napi",
        .Js, .Ts, .Other => "js",
    };
}
pub fn is_absolute_path(path: []const u8): bool {
    if (path.len == 0) return false;
    if (path[0] == '/' || path[0] == '\\') return true;
    return path.len >= 3 && path[1] == ':' && (path[2] == '/' || path[2] == '\\');
}
pub fn parent_directory(path: []const u8): []const u8 {
    let i = path.len;
    while (i > 0) {
        i -= 1;
        if (path[i] == '/' || path[i] == '\\') { if (i == 0) return path[0..1]; return path[0..i]; }
    }
    return "";
}
pub fn basename(path: []const u8): []const u8 {
    let i = path.len;
    while (i > 0) { i -= 1; if (path[i] == '/' || path[i] == '\\') return path[i + 1 .. path.len]; }
    return path;
}
pub fn from_native(allocator: std.mem.Allocator, path: []const u8): (std.array_list.Managed(u8))! {
    let out = std.array_list.Managed(u8).init(allocator); errdefer out.deinit();
    for (b of path) { out.append(if (b == '\\') '/' else b)?; }
    return out;
}
pub fn from_argument(allocator: std.mem.Allocator, folder: []const u8, arg: []const u8): (std.array_list.Managed(u8))! {
    if (is_absolute_path(arg)) return from_native(allocator, arg);
    let out = std.array_list.Managed(u8).init(allocator); errdefer out.deinit();
    out.appendSlice(folder)?;
    if (folder.len > 0 && !bytes_ends_with(folder, "/") && arg.len > 0) out.append('/')?;
    for (b of arg) { out.append(if (b == '\\') '/' else b)?; }
    return out;
}
pub fn compute_display_path(project_root: []const u8, path: []const u8): []const u8 {
    if (project_root.len > 0 && bytes_starts_with(path, project_root)) {
        let rest = path[project_root.len..];
        if (rest.len > 0 && (rest[0] == '/' || rest[0] == '\\')) rest = rest[1..];
        return rest;
    }
    return path;
}
fn pack_pair(a: u32, b: u32): u64 { return (@as(u64, a) << 32) | @as(u64, b); }
fn hash_bytes(bytes: []const u8): u64 {
    let h: u64 = 0xcbf29ce484222325;
    for (b of bytes) { h ^= b; h *%= 0x100000001b3; }
    return h;
}
fn hash_two(a: []const u8, b: []const u8): u64 {
    let h = hash_bytes(a);
    h ^= 0xff;
    h *%= 0x100000001b3;
    for (c of b) { h ^= c; h *%= 0x100000001b3; }
    return h;
}
fn hash_three(a: []const u8, b: []const u8, c: []const u8): u64 {
    let h = hash_two(a, b);
    h ^= 0xfe;
    h *%= 0x100000001b3;
    for (ch of c) { h ^= ch; h *%= 0x100000001b3; }
    return h;
}
fn hash_expr_and_path(expr: ExprId, path: []const u8): u64 { let h = hash_bytes(path); h ^= @as(u64, expr); h *%= 0x100000001b3; return h; }
fn bytes_eql(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) { if (a[i] != b[i]) return false; }
    return true;
}
fn bytes_cmp(a: []const u8, b: []const u8): i8 {
    const n = if (a.len < b.len) a.len else b.len;
    let i: usize = 0;
    while (i < n) : (i += 1) { if (a[i] < b[i]) return -1; if (a[i] > b[i]) return 1; }
    if (a.len < b.len) return -1;
    if (a.len > b.len) return 1;
    return 0;
}
fn bytes_starts_with(haystack: []const u8, prefix: []const u8): bool { return prefix.len <= haystack.len && bytes_eql(haystack[0..prefix.len], prefix); }
fn bytes_ends_with(haystack: []const u8, suffix: []const u8): bool { return suffix.len <= haystack.len && bytes_eql(haystack[haystack.len - suffix.len .. haystack.len], suffix); }
fn bytes_contains(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0) return true;
    if (needle.len > haystack.len) return false;
    let i: usize = 0;
    while (i + needle.len <= haystack.len) : (i += 1) { if (bytes_eql(haystack[i .. i + needle.len], needle)) return true; }
    return false;
}
fn binary_search_u32(slice: []const u32, target: u32): bool {
    let low: usize = 0;
    let high: usize = slice.len;
    while (low < high) {
        const mid = low + (high - low) / 2;
        const val = slice[mid];
        if (val == target) return true;
        if (val < target) { low = mid + 1; } else { high = mid; }
    }
    return false;
}
fn sort_u32(slice: []u32) {
    let i: usize = 1;
    while (i < slice.len) : (i += 1) {
        const key = slice[i];
        let j: usize = i;
        while (j > 0 && slice[j - 1] > key) { slice[j] = slice[j - 1]; j -= 1; }
        slice[j] = key;
    }
}
fn sort_byte_slices(slice: [][]const u8) {
    let i: usize = 1;
    while (i < slice.len) : (i += 1) {
        const key = slice[i];
        let j: usize = i;
        while (j > 0 && bytes_cmp(slice[j - 1], key) > 0) { slice[j] = slice[j - 1]; j -= 1; }
        slice[j] = key;
    }
}
fn sort_owned_paths(slice: []OwnedPath) {
    let i: usize = 1;
    while (i < slice.len) : (i += 1) {
        const key = slice[i];
        let j: usize = i;
        while (j > 0 && bytes_cmp(slice[j - 1].bytes.items, key.bytes.items) > 0) { slice[j] = slice[j - 1]; j -= 1; }
        slice[j] = key;
    }
}
fn dedup_owned_paths(list: *std.array_list.Managed(OwnedPath)) {
    if (list.items.len <= 1) return;
    let write_i: usize = 1;
    let read_i: usize = 1;
    while (read_i < list.items.len) : (read_i += 1) {
        if (bytes_eql(list.items[write_i - 1].bytes.items, list.items[read_i].bytes.items)) {
            list.items[read_i].~init();
        } else { list.items[write_i] = list.items[read_i]; write_i += 1; }
    }
    list.items.len = write_i;
}
fn named_file_entry_less(a: *const NamedFileEntry, b: *const NamedFileEntry): bool {
    if (a.file != b.file) return a.file < b.file;
    if (a.operand != b.operand) return a.operand < b.operand;
    return bytes_cmp(a.path.items, b.path.items) < 0;
}
fn sort_named_file_entries(slice: []NamedFileEntry) {
    let i: usize = 1;
    while (i < slice.len) : (i += 1) {
        const key = slice[i];
        let j: usize = i;
        while (j > 0 && named_file_entry_less(&key, &slice[j - 1])) { slice[j] = slice[j - 1]; j -= 1; }
        slice[j] = key;
    }
}
