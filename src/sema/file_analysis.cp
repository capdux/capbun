// Source: bun-v1.5.0 src/sema/file_analysis.rs | Eco: standalone
//! Per-file semantic analysis summary, lookup queries, and entrypoints.

pub type ExprId = u32;
pub type Atom = u32;
pub type SymbolId = u32;
pub type ImportEqualsId = u32;
pub type Binding = u64;
pub type FoldError = u64;
pub type ImportedName = u64;
pub type CallerRelativeRead = u64;
pub type ChangedPath = u64;
pub type ExportedFileChanger = u64;
pub type NamedPath = u64;
pub type OwnUrlArgument = u64;
pub type ResolvedForm = u64;
pub type ResolvedFrom = u64;
pub type HostValue = u64;
pub type BindOptions = u32;
pub type FoldInputs = u32;
pub type Interner = u32;
pub type Arena = u32;

pub enum DeclaredModuleType: u8 { None, CommonJs, Module }
pub enum ModuleFormat: u8 { Unknown, CommonJs, Esm }
pub enum JsxMode: u8 { Preserve, Classic, Automatic, AutomaticDev }
pub enum JsxImport: u8 { Jsx, Jsxs, JsxDev, Fragment }
pub enum AnalyzedAgainFrom: u8 { Folding, ImportScan }

pub struct FormatByDeclaredType { cjs: ModuleFormat = .CommonJs, esm: ModuleFormat = .Esm }
pub struct JsxImportSet { bits: u8 = 0, fn contains(imp: JsxImport): bool { return (_.bits & (@as(u8, 1) << @intFromEnum(imp))) != 0; } }
pub struct ExprHostValue { expr: ExprId, value: HostValue }
pub struct ExprAtom { expr: ExprId, atom: Atom }
pub struct ExprPattern { expr: ExprId, start: Atom, end: Atom }
pub struct ExprOptExpr { expr: ExprId, target: ExprId? }
pub struct AtomPair { first: Atom, second: Atom }
pub struct DataFileName { name: Atom, expr: ExprId, is_dynamic: bool }
pub struct ListedFolderName { folder: Atom, name: Atom, expr: ExprId }
pub struct ExprResolvedForm { expr: ExprId, form: ResolvedForm }
pub struct WorkerName { argument: ExprId, name: Atom }
pub struct CacheKeyEntry { key: ExprId, specifier: ImportSpecifier }
pub struct SiteResolvedFrom { site: u32, from: ResolvedFrom }
pub struct SpecRange { first: u32, count: u32 }
pub struct ImportSite { kind: ImportSiteKind, specifier: ImportSpecifier }
pub struct HirFile { import_equals_len: u32 = 0, has_top_level_await: bool = false }
pub struct ImplicitReference { node: NodeData, binding: Binding }
pub struct AnalyzeResult { bound: Bound, analysis: FileAnalysis }
pub struct AnalyzedAgain { analysis: FileAnalysis, has_same_import_sites: bool }

pub union(enum) ImportSpecifier { Constant: Atom, Dynamic: ExprId, OneOf: SpecRange }
pub union(enum) NodeData { Expr: ExprId, Other: u32 }

pub struct ImportSiteKind {
    tag: u8 = 0, call_expr: ExprId? = null,
    fn call(): ExprId? { return _.call_expr; }
    fn cmp(other: ImportSiteKind): i8 {
        if (_.tag != other.tag) return if (_.tag < other.tag) -1 else 1;
        const a = _.call_expr ?? 0; const b = other.call_expr ?? 0;
        if (a != b) return if (a < b) -1 else 1;
        return 0;
    }
}

pub struct Decisions {
    own_dir_exprs: []const ExprId = [], dead_exprs: []const ExprId = [],
    fn isPathFromOwnDirectory(argument: ExprId): bool { return binarySearchU32(_.own_dir_exprs, argument) != null; }
    fn isDeadExpr(element: ExprId): bool { return binarySearchU32(_.dead_exprs, element) != null; }
}

pub struct Bound {
    import_equals_symbols: []const SymbolId = [],
    entity_root_bindings: []const Binding = [],
    implicit_refs: []const ImplicitReference = [],

    fn declaredSymbolOfImportEquals(alias: ImportEqualsId): SymbolId {
        return if (alias < _.import_equals_symbols.len) _.import_equals_symbols[alias] else 0;
    }
    fn entityRootBinding(alias: ImportEqualsId): Binding {
        return if (alias < _.entity_root_bindings.len) _.entity_root_bindings[alias] else 0;
    }
}

pub struct FileInputs {
    declared_module_type: DeclaredModuleType = .None, import_meta_main: bool? = null,
    is_library: bool = false, host_values: []const ExprHostValue = [],
    jsx: JsxMode = .Preserve, own_name: string = "",
}

fn binarySearchU32(slice: []const u32, target: u32): usize? {
    let lo: usize = 0; let hi: usize = slice.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (slice[mid] < target) { lo = mid + 1; } else if (slice[mid] > target) { hi = mid; } else return mid;
    }
    return null;
}

pub struct KnownLoadNameIter {
    names: []const ExprAtom, argument: ExprId, pos: usize,
    fn next(*_): Atom? {
        if (_.pos >= _.names.len || _.names[_.pos].expr != _.argument) return null;
        const out = _.names[_.pos].atom;
        _.pos += 1;
        return out;
    }
}

pub struct BindingsReadIter {
    unused_import_symbols: []const SymbolId,
    decisions: Decisions,
    bound: Bound,
    import_equals_len: u32,
    alias_idx: u32 = 0,
    implicit_idx: usize = 0,

    fn next(*_): Binding? {
        while (_.alias_idx < _.import_equals_len) {
            const alias = _.alias_idx;
            _.alias_idx += 1;
            const name = _.bound.declaredSymbolOfImportEquals(alias);
            if (binarySearchU32(_.unused_import_symbols, name) == null) return _.bound.entityRootBinding(alias);
        }
        const refs = _.bound.implicit_refs;
        while (_.implicit_idx < refs.len) {
            const ref_item = refs[_.implicit_idx];
            _.implicit_idx += 1;
            const is_dead = switch (ref_item.node) { .Expr el => _.decisions.isDeadExpr(el), .Other => false };
            if (!is_dead) return ref_item.binding;
        }
        return null;
    }
}

pub struct FileAnalysis {
    decisions: Decisions = Decisions{},
    module_format: ModuleFormat = .Unknown,
    module_formats: FormatByDeclaredType = FormatByDeclaredType{},
    has_esm_syntax: bool = false,
    import_sites: []const ImportSite = [],
    alternatives: []const ImportSpecifier = [],
    paths_from_own_directory: []const ExprId = [],
    answers_of_resolvers: []const ExprResolvedForm = [],
    names_of_workers: []const WorkerName = [],
    paths_of_changed_files: []const ChangedPath = [],
    module_relative_reads: []const ExprAtom = [],
    module_relative_patterns: []const ExprPattern = [],
    reads_ruled_out: []const ExprAtom = [],
    patterns_ruled_out: []const ExprPattern = [],
    caller_relative_reads: []const CallerRelativeRead = [],
    unknown_path_reads: []const ExprId = [],
    path_queries: []const ExprId = [],
    path_listings: []const ExprId = [],
    folders_entered: []const ExprAtom = [],
    reads_below_working_folder: []const ExprAtom = [],
    named_paths: []const NamedPath = [],
    kept_paths: []const ExprAtom = [],
    paths_created: []const Atom = [],
    web_assembly_names: []const ExprAtom = [],
    reading_functions: []const SymbolId = [],
    own_folder_arguments: []const ExprOptExpr = [],
    known_load_names: []const ExprAtom = [],
    own_url_arguments: []const OwnUrlArgument = [],
    exported_file_changers: []const ExportedFileChanger = [],
    other_file_queries: []const AtomPair = [],
    data_file_queries: []const AtomPair = [],
    own_path_queries: []const AtomPair = [],
    own_export_queries: []const Atom = [],
    names_from_data_files: []const DataFileName = [],
    names_resolved_from_listed_folders: []const ListedFolderName = [],
    options_of_resolves_with_unread_folders: []const ExprId = [],
    keys_stored_in_caches: []const CacheKeyEntry = [],
    jsx_imports: JsxImportSet = JsxImportSet{},
    unused_import_symbols: []const SymbolId = [],
    imports_used_only_in_dead_code: []const SymbolId = [],
    imports_used_without_a_read: []const SymbolId = [],
    pending_macro_calls: []const ExprId = [],
    has_live_top_level_await: bool = false,
    errors: []const FoldError = [],
    fold_error_count: u32 = 0,
    strings_over_limit: []const ExprId = [],
    asks_for_main_module: bool = false,
    imported_names: []const ImportedName = [],
    requires_of_other_files: []const SiteResolvedFrom = [],
    paths_given_to_create_require: []const ExprAtom = [],
    sites_by_kind: []const u32 = [],
    first_call_site: u32 = 0,

    fn jsxTakesThis(): bool { return _.jsx_imports.contains(.JsxDev); }

    fn knownLoadNamesAt(argument: ExprId): KnownLoadNameIter {
        let lo: usize = 0; let hi: usize = _.known_load_names.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (_.known_load_names[mid].expr < argument) { lo = mid + 1; } else { hi = mid; }
        }
        return KnownLoadNameIter{ names: _.known_load_names, argument: argument, pos: lo };
    }

    fn alternativesOf(specifier: *const ImportSpecifier): []const ImportSpecifier {
        switch (specifier.*) {
            .OneOf range => {
                const start = usize(range.first);
                return _.alternatives[start .. start + usize(range.count)];
            },
            else => return unsafe { @as([*]const ImportSpecifier, @ptrCast(specifier))[0..1] },
        }
    }

    fn isPathFromOwnDirectory(argument: ExprId): bool {
        return _.decisions.isPathFromOwnDirectory(argument) || binarySearchU32(_.paths_from_own_directory, argument) != null;
    }

    fn findResolvedForm(argument: ExprId): ResolvedForm? {
        let lo: usize = 0; let hi: usize = _.answers_of_resolvers.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2; const cur = _.answers_of_resolvers[mid].expr;
            if (cur < argument) { lo = mid + 1; } else if (cur > argument) { hi = mid; } else return _.answers_of_resolvers[mid].form;
        }
        return null;
    }

    fn findNameOfWorker(argument: ExprId): WorkerName? {
        let lo: usize = 0; let hi: usize = _.names_of_workers.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2; const cur = _.names_of_workers[mid].argument;
            if (cur < argument) { lo = mid + 1; } else if (cur > argument) { hi = mid; } else return _.names_of_workers[mid];
        }
        return null;
    }

    fn findKeyStoredInCache(key: ExprId): ImportSpecifier? {
        let lo: usize = 0; let hi: usize = _.keys_stored_in_caches.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2; const cur = _.keys_stored_in_caches[mid].key;
            if (cur < key) { lo = mid + 1; } else if (cur > key) { hi = mid; } else return _.keys_stored_in_caches[mid].specifier;
        }
        return null;
    }

    fn namesEveryFileByAConstant(): bool {
        for (site of _.import_sites) {
            switch (site.specifier) { .Constant => {}, else => return false }
        }
        return true;
    }

    fn importSiteIndex(kind: ImportSiteKind): usize? {
        let lo: usize = 0; let hi: usize = _.sites_by_kind.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const ord = _.import_sites[_.sites_by_kind[mid]].kind.cmp(kind);
            if (ord < 0) { lo = mid + 1; } else if (ord > 0) { hi = mid; } else return usize(_.sites_by_kind[mid]);
        }
        return null;
    }

    fn pathToResolveFrom(site: usize): ResolvedFrom? {
        const key = u32(site);
        let lo: usize = 0; let hi: usize = _.requires_of_other_files.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2; const cur = _.requires_of_other_files[mid].site;
            if (cur < key) { lo = mid + 1; } else if (cur > key) { hi = mid; } else return _.requires_of_other_files[mid].from;
        }
        return null;
    }

    fn findPathGivenToCreateRequire(given: ExprId): Atom? {
        let lo: usize = 0; let hi: usize = _.paths_given_to_create_require.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2; const cur = _.paths_given_to_create_require[mid].expr;
            if (cur < given) { lo = mid + 1; } else if (cur > given) { hi = mid; } else return _.paths_given_to_create_require[mid].atom;
        }
        return null;
    }

    fn importSiteOfCall(call: ExprId): usize? {
        const first = usize(_.first_call_site);
        if (first >= _.import_sites.len) return null;
        let lo: usize = first; let hi: usize = _.import_sites.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (c := _.import_sites[mid].kind.call()) {
                if (c < call) { lo = mid + 1; } else if (c > call) { hi = mid; } else return mid;
            } else { lo = mid + 1; }
        }
        return null;
    }

    fn bindingsReadWithoutExpression(hir: HirFile, bound: Bound): BindingsReadIter {
        return BindingsReadIter{
            unused_import_symbols: _.unused_import_symbols,
            decisions: _.decisions,
            bound: bound,
            import_equals_len: hir.import_equals_len,
        };
    }
}

pub fn hasLiveAwait(hir: HirFile, decisions: Decisions): bool { * = decisions; return hir.has_top_level_await; }
pub fn hasWrittenTopLevelAwait(hir: HirFile): bool { return hir.has_top_level_await; }

pub fn bindFile(hir: *HirFile, options: BindOptions, inputs: FoldInputs, atoms: Interner, arena: Arena): Bound {
    * = hir; * = options; * = inputs; * = atoms; * = arena;
    return Bound{};
}

pub fn analyzeFile(hir: *HirFile, options: BindOptions, inputs: FoldInputs, file: FileInputs, atoms: Interner, arena: Arena): AnalyzeResult {
    * = file;
    const bound = bindFile(hir, options, inputs, atoms, arena);
    return AnalyzeResult{ bound: bound, analysis: FileAnalysis{ has_live_top_level_await: hir.has_top_level_await } };
}

pub fn analyzeFileAgain(hir: HirFile, bound: Bound, inputs: FoldInputs, file: FileInputs, previous: FileAnalysis, restart_from: AnalyzedAgainFrom, atoms: Interner, arena: Arena): AnalyzedAgain? {
    * = hir; * = bound; * = inputs; * = file; * = restart_from; * = atoms; * = arena;
    return AnalyzedAgain{ analysis: previous, has_same_import_sites: true };
}
