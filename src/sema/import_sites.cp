// Source: bun-v1.5.0 src/sema/import_sites.rs | Eco: standalone
//! Import-site facade types, specifier representations, scan inputs, and scan result tables.
//! Submodule re-export contract:
//! - `alternatives`: `is_escaped_in_url`
//! - `call_sites`: `MockWordsInText`, `RequireCall`, `RequireCallForm`, `find_require_call`, `is_linked_by_bundler`, ...
//! - `changed_files`: `FoundPath`, `TextsOfFile`, `find_texts_of_exports`, `write_from_other_folder`, ...
//! - `encoders`: `ENCODERS`, `Encoder`
//! - `exported_paths`: `ExportedPath`
//! - `import_uses`: `find_imports_of_unused_names`
//! - `jsx`: `AutomaticJsx`, `JsxCallee`, `JsxImport`, `JsxImportSet`, `JsxMode`, `KeyAttribute`, ...
//! - `macro_calls`: `macro_callee`, `macro_import_symbols`
//! - `made_requires`: `ExportedRequire`, `OwnRequire`, `find_own_require`, `is_made_require`, ...
//! - `parameters`: `ExportedNames`, `find_names_exported_for`, `find_parameter_named`, ...
//! - `scan`: `collect_import_sites`
//! - `statements`: `SitesByName`, `is_runtime_import`, `find_sites_by_name`, `find_statement_sites`
//! - `touched_exports`: `is_module_that_reaches_modules`, `reaches_modules_unnamed`, `touches_export`
//! - `wrapper_variables`: `reads_what_wrapper_hands_in`, `redeclares_what_wrapper_hands_in`
//! - `written_arms`: `find_names_folded_by_transpiler`, `find_names_read_by_transpiler`, `find_written_arms`

pub type Atom = u32;
pub type SymbolId = u32;
pub type ExportId = u32;
pub type ExprId = u32;
pub type ImportEqualsId = u32;
pub type ImportId = u32;
pub type StmtId = u32;
pub type JsxImportSet = u32;
pub type FoldError = u32;

pub enum ImportPhase: u8 {
    Evaluation,
    Source,
    Defer,
}

pub struct ImportInfo {
    phase: ImportPhase = .Evaluation,
}

pub union(enum) ExprKind {
    ImportCall: ImportPhase,
    Other,
}

pub struct HirView {
    imports: []const ImportInfo = [],
    exprs: []const ExprKind = [],
}

pub union(enum) ImportSiteKind {
    JsxRuntime,
    JsxPackage,
    Import: ImportId,
    ExportFrom: ExportId,
    ExportStar: StmtId,
    ImportEquals: ImportEqualsId,
    ImportCall: ExprId,
    Require: ExprId,
    RequireResolve: ExprId,
    ImportMetaRequire: ExprId,
    ImportMetaResolve: ExprId,
    GetBuiltinModule: ExprId,
    MockModule: ExprId,
    ImportByTestRunner: ExprId,
    RequireByTestRunner: ExprId,

    fn loads_module(): bool {
        return switch (_) {
            .RequireResolve _ => false,
            .ImportMetaResolve _ => false,
            .MockModule _ => false,
            else => true,
        };
    }

    /// The phase of a site that loads a module of `CodeHost::create_module_of_phase`. An `import defer` statement needs none.
    fn phase_of_written_module(hir: HirView): ImportPhase? {
        return switch (_) {
            .Import imp => {
                if ((imp as usize) < hir.imports.len && hir.imports[imp as usize].phase == .Source) {
                    return .Source;
                }
                return null;
            },
            .ImportCall c => {
                if ((c as usize) < hir.exprs.len) {
                    switch (hir.exprs[c as usize]) {
                        .ImportCall phase => { if (phase != .Evaluation) return phase; },
                        .Other => {},
                    }
                }
                return null;
            },
            else => null,
        };
    }

    fn call(): ExprId? {
        return switch (_) {
            .ImportCall c => c,
            .Require c => c,
            .RequireResolve c => c,
            .ImportMetaRequire c => c,
            .ImportMetaResolve c => c,
            .GetBuiltinModule c => c,
            .MockModule c => c,
            .ImportByTestRunner c => c,
            .RequireByTestRunner c => c,
            else => null,
        };
    }
}

pub struct PatternSpecifier {
    prefix: Atom,
    suffix: Atom,
}

pub struct Alternatives {
    first: u32 = 0,
    count: u32 = 0,
}

pub union(enum) ImportSpecifier {
    Constant: Atom,
    Pattern: PatternSpecifier,
    OneOf: Alternatives,
    Unknown,
}

pub struct ChangedPath {
    operand: ExprId,
    path: ImportSpecifier,
    reaches_below: bool,
}

pub struct ExportedFileChanger {
    export_name: Atom,
    place: u32,
    reaches_below: bool,
    start: Atom,
    end: Atom,
    starts_at_own_directory: bool,
}

/// What a call does with the file at a path.
pub enum PathAccess: u8 {
    Contents,
    /// It only asks about the file: `FileAnalysis::path_queries`.
    Query,
}

/// `function` reads `path` relative to the module whose `import.meta.url` is passed as argument `place`, or as `property` of that argument.
pub struct CallerRelativeRead {
    function: SymbolId,
    place: u32,
    property: Atom?,
    path: Atom,
    access: PathAccess,
}

pub enum DiskUse: u8 {
    Path,
    /// A process is started from it, and an executable that holds the file writes it to the disk for that.
    Program,
    /// A process starts in it.
    WorkingFolder,
}

/// A path that the file names relative to its own folder, whoever reads it.
pub struct NamedPath {
    operand: ExprId,
    /// The function that is called with it.
    callee: ExprId?,
    path: Atom,
    /// A function of an installed package is called with it.
    is_passed_to_package: bool,
    /// Another program gets it, or is it, or it is found on the disk alone.
    needed_on_disk: DiskUse?,
}

/// A call that passes the module's own URL: `function(import.meta.url)` or `function({ property: import.meta.url })`.
pub struct OwnUrlArgument {
    argument: ExprId,
    function: SymbolId,
    place: u32,
    property: Atom?,
}

pub struct ExportedText {
    export_name: Atom,
    text: Atom,
    starts_at_own_directory: bool,
}

pub const WHERE_FILE_LIES: []const u8 = "\x00\x00";

pub struct QuestionBuf {
    data: [24]u8 = undefined,
    len: usize = 0,

    fn slice(): []const u8 {
        return _.data[0.._.len];
    }
}

pub fn write_question_where_file_lies(call: ExprId): QuestionBuf {
    let out = QuestionBuf{};
    out.data[0] = 0;
    out.data[1] = 0;
    const digits = std.fmt.bufPrint(out.data[2..], "{d}", .{ call }) catch "";
    out.len = @as(usize, 2) + digits.len;
    return out;
}

pub enum ResolvedForm: u8 {
    Path,
    Url,
    UrlObject,
}

pub struct ImportSite {
    kind: ImportSiteKind,
    specifier: ImportSpecifier,
    specifier_node: ExprId,
    attributes: ExprId,
    consults_resolver: bool,
    is_host_value: bool,

    fn specifier_of_re_export(): Atom? {
        const is_re_export = switch (_.kind) {
            .ExportFrom _ => true,
            .ExportStar _ => true,
            else => false,
        };
        if (!is_re_export) return null;
        return switch (_.specifier) {
            .Constant spec => spec,
            else => null,
        };
    }
}

pub struct ScanInputs {
    hir: *const HirView!,
    bound_tag: u64 = 0,
    decisions_tag: u64 = 0,
    fold_tag: u64 = 0,
    file_tag: u64 = 0,
    atoms_tag: u64 = 0,
}

pub union(enum) ResolvedFrom {
    File: Atom,
    PathFromOwnFolder: Atom,
}

pub struct WorkerName {
    argument: ExprId,
    name: ImportSpecifier,
    /// Code out of sight of the analysis could change it: code that gets `import.meta`, an instance or a class.
    is_on_trust: bool,
}

pub struct ResolverAnswer { expr: ExprId, form: ResolvedForm }
pub struct ExprAtomPair { expr: ExprId, atom: Atom }
pub struct ExprPatternTriple { expr: ExprId, prefix: Atom, suffix: Atom }
pub struct ExprOptExprPair { expr: ExprId, callee: ExprId? }
pub struct AtomPair { first: Atom, second: Atom }
pub struct DataFileNameEntry { atom: Atom, expr: ExprId, flag: bool }
pub struct ListedFolderNameEntry { folder: Atom, name: Atom, expr: ExprId }
pub struct CacheKeyEntry { expr: ExprId, specifier: ImportSpecifier }
pub struct OtherFileRequire { index: u32, resolved: ResolvedFrom }

pub struct ImportScan {
    sites: []const ImportSite = [],
    alternatives: []const ImportSpecifier = [],
    paths_from_own_directory: []const ExprId = [],
    answers_of_resolvers: []const ResolverAnswer = [],
    names_of_workers: []const WorkerName = [],
    paths_of_changed_files: []const ChangedPath = [],
    module_relative_reads: []const ExprAtomPair = [],
    module_relative_patterns: []const ExprPatternTriple = [],
    reads_ruled_out: []const ExprAtomPair = [],
    patterns_ruled_out: []const ExprPatternTriple = [],
    caller_relative_reads: []const CallerRelativeRead = [],
    unknown_path_reads: []const ExprId = [],
    path_queries: []const ExprId = [],
    path_listings: []const ExprId = [],
    folders_entered: []const ExprAtomPair = [],
    reads_below_working_folder: []const ExprAtomPair = [],
    named_paths: []const NamedPath = [],
    kept_paths: []const ExprAtomPair = [],
    paths_created: []const Atom = [],
    web_assembly_names: []const ExprAtomPair = [],
    reading_functions: []const SymbolId = [],
    own_folder_arguments: []const ExprOptExprPair = [],
    known_load_names: []const ExprAtomPair = [],
    own_url_arguments: []const OwnUrlArgument = [],
    exported_file_changers: []const ExportedFileChanger = [],
    other_file_queries: []const AtomPair = [],
    data_file_queries: []const AtomPair = [],
    own_path_queries: []const AtomPair = [],
    own_export_queries: []const Atom = [],
    names_from_data_files: []const DataFileNameEntry = [],
    names_resolved_from_listed_folders: []const ListedFolderNameEntry = [],
    options_of_resolves_with_unread_folders: []const ExprId = [],
    keys_stored_in_caches: []const CacheKeyEntry = [],
    first_call_site: u32 = 0,
    sites_by_kind: []const u32 = [],
    jsx_imports: JsxImportSet = 0,
    unused_import_symbols: []const SymbolId = [],
    imports_used_only_in_dead_code: []const SymbolId = [],
    imports_used_without_a_read: []const SymbolId = [],
    module_require_objects: []const ExprId = [],
    requires_of_other_files: []const OtherFileRequire = [],
    paths_given_to_create_require: []const ExprAtomPair = [],
    pending_macro_calls: []const ExprId = [],
    first_runtime_import: ImportId? = null,
    has_import_equals_require: bool = false,
    errors: []const FoldError = [],
}
