// Source: bun-v1.5.0 src/aot/load/contents/entry_points.rs | Eco: decouple

pub type FileId = u32; pub type ExprId = u32; pub type StmtId = u32; pub type FnId = u32;
pub type Atom = u32; pub type BuiltinId = u32; pub type SymbolId = u32; pub type Loader = u8;

pub const LOADER_JS: Loader = 1; pub const LOADER_JSX: Loader = 2; pub const LOADER_TS: Loader = 3;
pub const LOADER_TSX: Loader = 4; pub const LOADER_JSON: Loader = 5; pub const LOADER_FILE: Loader = 6;
pub const LOADER_TEXT: Loader = 7; pub const LOADER_TOML: Loader = 8; pub const LOADER_YAML: Loader = 9;
pub const LOADER_NAPI: Loader = 12;

pub const KNOWN_EXPORTS: Atom = 6;
pub const FOLDER_ABOVE_ROOT: []const u8 = "_.._";
pub const HOST_ROOT: []const u8 = "/$bun/";

pub const BUILTIN_FLAG_EVALUATES_TEXT: u32 = 1 << 0;
pub const BUILTIN_FLAG_RUNS_UNSEEN_CODE: u32 = 1 << 1;
pub const BUILTIN_FLAG_LOADS_MODULE_BY_NAME: u32 = 1 << 2;
pub const BUILTIN_FLAG_IS_GLOBAL_OBJECT: u32 = 1 << 3;
pub const BUILTIN_PROMISE: BuiltinId = 10;
pub const BUILTIN_CONSOLE: BuiltinId = 11;
pub const BUILTIN_MODULE_REQUIRE: BuiltinId = 12;
pub const BUILTIN_MODULE_OBJECT: BuiltinId = 13;
pub const BUILTIN_MODULE_OBJECT_EXPORTS: BuiltinId = 14;
pub const FN_FLAG_ASYNC: u32 = 1 << 0;

pub enum BuiltinOrigin: u8 { Engine, Host }
pub enum CaseSensitivity: u8 { Sensitive, Insensitive }
pub enum CodeGenerationFromStrings: u8 { Allow, Strict }
pub enum ModuleRequestKind: u8 { Import, Require }
pub enum SourceKind: u8 { Code, Data, Virtual }
pub enum ResolvedForm: u8 { Path, Url, UrlObject }
pub enum ReadAs: u8 { EntryPoint, PathFromOwnFolder, PathWithoutExtension, Url, Import, Require }
pub enum NameSource: u8 { Written, Guessed, WrittenElsewhere, Computed }
pub enum CodeUnit: u8 { File, Function }
pub enum ImportSiteKind: u8 { StaticImport, Require, ImportMetaRequire, ImportCall, Other }
pub enum LeftOutBecause: u8 { LiesOutsideRoot, KeptOutByPlugin }

pub enum Naming: u8 {
    Sure, Guess, GuessThatMayBeLeftOut,
    fn may_be_left_out(): bool { return _ == .GuessThatMayBeLeftOut; }
}

pub enum FoundBecause: u8 {
    StartsWorker, StartsProcess, MayStartWorker, NamedByData,
    PassedForParameter, FollowedFurtherThanBundler, WrittenInArm, AddonOfPackage,

    fn rank(): u8 {
        return switch (_) {
            .StartsWorker => 0, .StartsProcess => 1, .MayStartWorker => 2, .NamedByData => 3,
            .PassedForParameter => 4, .FollowedFurtherThanBundler => 5, .WrittenInArm => 6, .AddonOfPackage => 7,
        };
    }

    fn is_for_worker(): bool {
        return switch (_) { .StartsWorker, .StartsProcess, .MayStartWorker => true, else => false };
    }

    fn is_sure_start(): bool {
        return switch (_) { .StartsWorker, .StartsProcess => true, else => false };
    }

    fn min_of(other: FoundBecause): FoundBecause {
        return if (_.rank() <= other.rank()) _ else other;
    }
}

pub union(enum) PlaceOfName {
    Constructor: bool, Preload: void, ForkedProcess: void, Elsewhere: void,
    fn is_forked_process(): bool { return switch (_) { .ForkedProcess => true, else => false }; }
    fn is_elsewhere(): bool { return switch (_) { .Elsewhere => true, else => false }; }
}

pub union(enum) WorkerNameForm { AsWritten: void, FromOwnFolder: void, WithoutExtension: void, OwnFile: void, Resolved: ResolvedForm, EmbeddedFile: u32 }
pub union(enum) Binding { Symbol: SymbolId, CommonJs: u32, Arguments: CodeUnit, Free: void }
pub union(enum) ImportSpecifier { Constant: Atom, Pattern: SpecifierPattern, OneOf: u32, Unknown: void }
pub union(enum) CodeAnswer { None: void, File: FileId, External: void }
pub union(enum) StmtKind { Try: void, ForOfAwait: void, ExportDefault: ExprId, Other: void }
pub union(enum) ExprKind { Await: ExprId, String: Atom, Other: void }

pub struct SpecifierPattern { prefix: Atom, suffix: Atom }
pub struct ImportSite { specifier_node: ExprId, kind: ImportSiteKind }
pub struct HirStmt { kind: StmtKind }
pub struct HirExpr { kind: ExprKind }
pub struct HirFn { flags: u32 }
pub struct HirFile { stmts: []const HirStmt, exprs: []const HirExpr, fns: []const HirFn, body_stmts: []const StmtId, text: []const u8 }
pub struct IdentBinding { expr: ExprId, binding: Binding }
pub struct BoundFile { ident_bindings: []const IdentBinding, import_meta_may_be_modified: bool }
pub struct BuiltinEntry { origin: BuiltinOrigin = .Engine, flags: u32 = 0, holder: BuiltinId? = null, canonical: BuiltinId = 0 }
pub struct ExprBuiltinPair { expr: ExprId, builtin: BuiltinId }
pub struct NameFromDataFile { name: Atom, argument: ExprId, is_guess: bool }
pub struct ListedFolderName { name: Atom, folder: Atom, site: u32 }
pub struct WorkerStart { at: ExprId, name: ImportSpecifier, form: WorkerNameForm, place: PlaceOfName }
pub struct AtomBoolPair { name: Atom, requires: bool }
pub struct GuessedArm { name: Atom, site: u32 }
pub struct LoadUnderParameter { property: Atom, place: u32, requires: bool }
pub struct TextPassedToProperty { property: Atom, place: u32, text: Atom, loaded_at: u32? }
pub struct CodeByLevelsItem { levels: usize, text: Atom, kind: Atom?, is_text: bool }
pub struct TextBehindObjectUrl { contents: Atom, mime: Atom? }
pub struct FileExprPair { file: FileId, expr: ExprId }
pub struct BorrowedNamePart { prefix: []const u8, suffix: ([]const u8)? }
pub struct PathOptions { module_prefix: []const u8 = "/$bunfs/root/", root_directory: []const u8 = "/project" }
pub struct AotOptions { runs_in_place: bool = false, code_generation_from_strings: CodeGenerationFromStrings = .Allow }
pub struct LoadOptions { runs_tests_flag: bool = false, fn runs_tests(): bool { return _.runs_tests_flag; } }
pub struct FinderOptions { aot: AotOptions = AotOptions{}, paths: PathOptions = PathOptions{}, load: LoadOptions = LoadOptions{} }

pub enum WorkerConstructorUse: u8 {
    None, Named, HandedOn,
    fn is_named(): bool { return _ != .None; }
    fn is_handed_on(): bool { return _ == .HandedOn; }
}

pub struct BuiltinTable {
    entries: []const BuiltinEntry,
    fn entry(id: BuiltinId): BuiltinEntry { const idx: usize = id; return if (idx < _.entries.len) _.entries[idx] else BuiltinEntry{ canonical: id }; }
    fn canonical_id(id: BuiltinId): BuiltinId { const e = _.entry(id); return if (e.canonical != 0) e.canonical else id; }
    fn is_held_by(id: BuiltinId, holder: BuiltinId): bool {
        let cur: BuiltinId? = id;
        let steps: u32 = 0;
        while (steps < 32) : (steps += 1) {
            if (cid := cur) {
                if (cid == holder) return true;
                cur = _.entry(cid).holder;
            } else break;
        }
        return false;
    }
}

pub struct ResolvedBuiltins {
    hands_on_loader_of_paths_flag: bool = false, loads_unknown_modules_flag: bool = false,
    loaded_modules_slice: []const Atom = "", mentioned_slice: []const BuiltinId = "",
    expr_builtins: []const ExprBuiltinPair = "",
    fn hands_on_loader_of_paths(): bool { return _.hands_on_loader_of_paths_flag; }
    fn loads_unknown_modules(): bool { return _.loads_unknown_modules_flag; }
    fn has_loaded_modules(): bool { return _.loaded_modules_slice.len > 0; }
    fn builtin_of_expression(expr: ExprId): BuiltinId? {
        for (pair of _.expr_builtins) { if (pair.expr == expr) return pair.builtin; }
        return null;
    }
}

pub struct AnalysisFile {
    import_sites: []const ImportSite = "", names_from_data_files: []const NameFromDataFile = "",
    names_resolved_from_listed_folders: []const ListedFolderName = "",
    own_folder_arguments: []const ExprId = "", specifier_alternatives: []const []const ImportSpecifier = "",
    fn alternatives_of(spec: ImportSpecifier): []const ImportSpecifier {
        switch (spec) {
            .OneOf idx => { const i: usize = idx; return if (i < _.specifier_alternatives.len) _.specifier_alternatives[i] else ""; }
            else => return "",
        }
    }
}

pub struct NamedLoadsData {
    sought_from_unknown_folders: []const AtomBoolPair = "",
    written_arms_of_unknown_names: []const AtomBoolPair = "",
    guessed_arms: []const GuessedArm = "", names_for_held_require: []const Atom = "",
    followed_names: []const AtomBoolPair = "", under_parameters: []const LoadUnderParameter = "",
    texts_passed_to_properties: []const TextPassedToProperty = "", whole_exports_at: u32? = null,
}

pub struct FileContentsData {
    names: NamedLoadsData = NamedLoadsData{}, worker_constructor: WorkerConstructorUse = .None,
    starts_worker_out_of_sight: bool = false, worker_starts: []const WorkerStart = "",
    urls_with_code: []const Atom = "", folders_of_templates: []const Atom = "",
    texts_behind_object_urls: []const TextBehindObjectUrl = "",
    code_by_levels_above_root: []const CodeByLevelsItem = "",
    known_code_workers: []const ExprId = "", stores_path_of_parameter: bool = false,
}

pub struct ParsedSourceData {
    kind: SourceKind = .Code, loader: Loader = LOADER_JS, has_plugin_module: bool = false,
    contents: FileContentsData = FileContentsData{}, builtins: ResolvedBuiltins = ResolvedBuiltins{},
}

pub struct NamingLoad {
    file: FileId, written_in: FileId, requires: bool, naming: Naming,
    fn may_be_left_out(): bool { return _.naming.may_be_left_out(); }
}

fn dup_bytes(allocator: std.mem.Allocator, s: []const u8): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    out.appendSlice(s)?;
    return out;
}

pub struct StartedAt {
    file_name: std.array_list.Managed(u8), at: u32,
    static fn init_copy(allocator: std.mem.Allocator, file_name: []const u8, at: u32): StartedAt! {
        return StartedAt{ file_name: dup_bytes(allocator, file_name)?, at: at };
    }
    static fn clone_from(allocator: std.mem.Allocator, src: StartedAt): StartedAt! {
        return StartedAt.init_copy(allocator, src.file_name.items, src.at);
    }
    ~init() { _.file_name.deinit(); }
}

pub struct FoundEntryPoint {
    source_path: std.array_list.Managed(u8), name: std.array_list.Managed(u8),
    because: FoundBecause, started_at: StartedAt?, starts: std.array_list.Managed(FileExprPair),
    is_guess: bool, only_matches_pattern: bool,

    static fn init_new(allocator: std.mem.Allocator, source_path: []const u8, name: []const u8, because: FoundBecause, started_at: StartedAt?): FoundEntryPoint! {
        let sp = dup_bytes(allocator, source_path)?;
        errdefer sp.deinit();
        let nm = dup_bytes(allocator, name)?;
        errdefer nm.deinit();
        let st_copy: StartedAt? = if (sa := started_at) StartedAt.clone_from(allocator, sa)? else null;
        return FoundEntryPoint{
            source_path: sp, name: nm, because: because, started_at: st_copy,
            starts: std.array_list.Managed(FileExprPair).init(allocator),
            is_guess: false, only_matches_pattern: false,
        };
    }

    static fn clone_from(allocator: std.mem.Allocator, src: FoundEntryPoint): FoundEntryPoint! {
        let out = FoundEntryPoint.init_new(allocator, src.source_path.items, src.name.items, src.because, src.started_at)?;
        errdefer out.~init();
        out.starts.appendSlice(src.starts.items)?;
        out.is_guess = src.is_guess;
        out.only_matches_pattern = src.only_matches_pattern;
        return out;
    }

    ~init() {
        _.source_path.deinit(); _.name.deinit();
        if (*sa := _.started_at) sa.~init();
        _.starts.deinit();
    }
}

pub struct NameLeftOut {
    because: LeftOutBecause, leads_to: std.array_list.Managed(u8),
    name: std.array_list.Managed(u8), written_in: std.array_list.Managed(u8), written_at: u32,

    static fn init_copy(allocator: std.mem.Allocator, because: LeftOutBecause, leads_to: []const u8, name: []const u8, written_in: []const u8, written_at: u32): NameLeftOut! {
        let lt = dup_bytes(allocator, leads_to)?; errdefer lt.deinit();
        let nm = dup_bytes(allocator, name)?; errdefer nm.deinit();
        let wi = dup_bytes(allocator, written_in)?; errdefer wi.deinit();
        return NameLeftOut{ because: because, leads_to: lt, name: nm, written_in: wi, written_at: written_at };
    }

    ~init() { _.leads_to.deinit(); _.name.deinit(); _.written_in.deinit(); }
}

pub struct NameKnownInPart {
    prefix: std.array_list.Managed(u8), suffix: std.array_list.Managed(u8)?,

    static fn init_exact(allocator: std.mem.Allocator, text: []const u8): NameKnownInPart! {
        return NameKnownInPart{ prefix: dup_bytes(allocator, text)?, suffix: null };
    }

    static fn init_pattern(allocator: std.mem.Allocator, prefix: []const u8, suffix: []const u8): NameKnownInPart! {
        let p = dup_bytes(allocator, prefix)?; errdefer p.deinit();
        let s = dup_bytes(allocator, suffix)?; errdefer s.deinit();
        return NameKnownInPart{ prefix: p, suffix: s };
    }

    fn eql(other: NameKnownInPart): bool {
        if (!std.mem.eql(u8, _.prefix.items, other.prefix.items)) return false;
        if (a := _.suffix) {
            if (b := other.suffix) return std.mem.eql(u8, a.items, b.items);
            return false;
        }
        return other.suffix == null;
    }

    ~init() { _.prefix.deinit(); if (*s := _.suffix) s.deinit(); }
}

pub fn borrow_name(name: NameKnownInPart): BorrowedNamePart {
    if (s := name.suffix) return BorrowedNamePart{ prefix: name.prefix.items, suffix: s.items };
    return BorrowedNamePart{ prefix: name.prefix.items, suffix: null };
}

pub struct Question {
    file_name: std.array_list.Managed(u8), read_as: ReadAs,
    names: std.array_list.Managed(NameKnownInPart), source: NameSource,

    static fn init_new(allocator: std.mem.Allocator, file_name: []const u8, read_as: ReadAs, source: NameSource): Question! {
        return Question{
            file_name: dup_bytes(allocator, file_name)?, read_as: read_as,
            names: std.array_list.Managed(NameKnownInPart).init(allocator), source: source,
        };
    }

    fn name_of_package(): ([]const u8)? {
        const is_mod = _.read_as == .Import || _.read_as == .Require;
        if (!is_mod || _.names.items.len != 1 || _.names.items[0].suffix != null) return null;
        const candidate = _.names.items[0].prefix.items;
        return if (is_package_path(candidate)) candidate else null;
    }

    fn eql(other: Question): bool {
        if (_.read_as != other.read_as || _.source != other.source) return false;
        if (!std.mem.eql(u8, _.file_name.items, other.file_name.items)) return false;
        if (_.names.items.len != other.names.items.len) return false;
        let i: usize = 0;
        while (i < _.names.items.len) : (i += 1) {
            if (!_.names.items[i].eql(other.names.items[i])) return false;
        }
        return true;
    }

    ~init() { _.file_name.deinit(); for (*item of _.names.items) item.~init(); _.names.deinit(); }
}

pub struct NameAsked {
    file_name: std.array_list.Managed(u8), name: std.array_list.Managed(u8),
    kind: ModuleRequestKind, keys_of_answer: std.array_list.Managed(std.array_list.Managed(u8)),

    static fn init_new(allocator: std.mem.Allocator, file_name: []const u8, name: []const u8, kind: ModuleRequestKind): NameAsked! {
        let f = dup_bytes(allocator, file_name)?; errdefer f.deinit();
        let n = dup_bytes(allocator, name)?; errdefer n.deinit();
        return NameAsked{ file_name: f, name: n, kind: kind, keys_of_answer: std.array_list.Managed(std.array_list.Managed(u8)).init(allocator) };
    }

    ~init() { _.file_name.deinit(); _.name.deinit(); for (*k of _.keys_of_answer.items) k.deinit(); _.keys_of_answer.deinit(); }
}

pub struct NameOfLoad {
    asked_in: FileId, name: std.array_list.Managed(u8), kind: ModuleRequestKind, leads_to: FileId,
    static fn init_copy(allocator: std.mem.Allocator, asked_in: FileId, name: []const u8, kind: ModuleRequestKind, leads_to: FileId): NameOfLoad! {
        return NameOfLoad{ asked_in: asked_in, name: dup_bytes(allocator, name)?, kind: kind, leads_to: leads_to };
    }
    ~init() { _.name.deinit(); }
}

pub struct EntryPointPaths {
    public_path: std.array_list.Managed(u8), source_path: std.array_list.Managed(u8),
    ~init() { _.public_path.deinit(); _.source_path.deinit(); }
}

pub struct EntryText {
    name: std.array_list.Managed(u8), text: std.array_list.Managed(u8), loader: Loader,
    static fn init_copy(allocator: std.mem.Allocator, name: []const u8, text: []const u8, loader: Loader): EntryText! {
        let nm = dup_bytes(allocator, name)?; errdefer nm.deinit();
        let tx = dup_bytes(allocator, text)?; errdefer tx.deinit();
        return EntryText{ name: nm, text: tx, loader: loader };
    }
    ~init() { _.name.deinit(); _.text.deinit(); }
}

pub struct NamedFileSpec {
    path: std.array_list.Managed(u8), path_of_copy: std.array_list.Managed(u8)?,
    ~init() { _.path.deinit(); if (*p := _.path_of_copy) p.deinit(); }
}

pub struct NamedUrlSpec {
    url: std.array_list.Managed(u8), levels: usize?,
    ~init() { _.url.deinit(); }
}

pub struct NamedTextSpec {
    text: EntryText, levels: usize?,
    ~init() { _.text.~init(); }
}

pub union(enum) Named {
    ByName: Question, File: NamedFileSpec, Url: NamedUrlSpec, Text: NamedTextSpec,
    ~init() {
        switch (_) {
            .ByName *q => q.~init(), .File *f => f.~init(),
            .Url *u => u.~init(), .Text *t => t.~init(),
        }
    }
}

pub struct CodeOfWorkers {
    urls: std.array_list.Managed(Atom), texts: std.array_list.Managed(TextBehindObjectUrl),
    static fn init(allocator: std.mem.Allocator): CodeOfWorkers {
        return CodeOfWorkers{ urls: std.array_list.Managed(Atom).init(allocator), texts: std.array_list.Managed(TextBehindObjectUrl).init(allocator) };
    }
    ~init() { _.urls.deinit(); _.texts.deinit(); }
}

pub struct Mention {
    named: Named, because: FoundBecause, started_at: StartedAt?, named_by: NamingLoad?,
    ~init() { _.named.~init(); if (*sa := _.started_at) sa.~init(); }
}

pub struct NamedFile {
    path: std.array_list.Managed(u8), written_down_as: std.array_list.Managed(u8)?,
    static fn at(allocator: std.mem.Allocator, path: []const u8): NamedFile! {
        return NamedFile{ path: dup_bytes(allocator, path)?, written_down_as: null };
    }
    ~init() { _.path.deinit(); if (*w := _.written_down_as) w.deinit(); }
}

pub struct AskedEntry {
    question: Question, answers: std.array_list.Managed(std.array_list.Managed(u8)),
    ~init() { _.question.~init(); for (*a of _.answers.items) a.deinit(); _.answers.deinit(); }
}

pub struct UrlReadKey {
    url: std.array_list.Managed(u8), levels: usize?,
    fn eql_parts(url: []const u8, levels: usize?): bool {
        if (!std.mem.eql(u8, _.url.items, url)) return false;
        if (a := _.levels) { if (b := levels) return a == b; return false; }
        return levels == null;
    }
    ~init() { _.url.deinit(); }
}

pub struct CodeOfLevelEntry {
    levels: usize, name: std.array_list.Managed(u8), path: std.array_list.Managed(u8),
    ~init() { _.name.deinit(); _.path.deinit(); }
}

pub struct KeyedEntryPoint {
    key: std.array_list.Managed(u8), entry_point: FoundEntryPoint,
    ~init() { _.key.deinit(); _.entry_point.~init(); }
}

pub struct FurtherEntryPoint {
    key: std.array_list.Managed(u8), path: std.array_list.Managed(u8), entry_point: FoundEntryPoint,
    ~init() { _.key.deinit(); _.path.deinit(); _.entry_point.~init(); }
}

pub struct NamedLoadPath {
    path: std.array_list.Managed(u8), load: NamingLoad?,
    ~init() { _.path.deinit(); }
}

pub struct EntryPointsFound {
    paths: std.array_list.Managed(std.array_list.Managed(u8)),
    dropped: std.array_list.Managed(std.array_list.Managed(u8)),
    named_by: std.array_list.Managed(NamedLoadPath),
    is_more_named: bool,

    static fn init(allocator: std.mem.Allocator): EntryPointsFound {
        return EntryPointsFound{
            paths: std.array_list.Managed(std.array_list.Managed(u8)).init(allocator),
            dropped: std.array_list.Managed(std.array_list.Managed(u8)).init(allocator),
            named_by: std.array_list.Managed(NamedLoadPath).init(allocator),
            is_more_named: false,
        };
    }

    ~init() {
        for (*p of _.paths.items) p.deinit(); _.paths.deinit();
        for (*d of _.dropped.items) d.deinit(); _.dropped.deinit();
        for (*nb of _.named_by.items) nb.~init(); _.named_by.deinit();
    }
}

pub struct ByteSet {
    allocator: std.mem.Allocator,
    items: std.array_list.Managed(std.array_list.Managed(u8)),

    static fn init(allocator: std.mem.Allocator): ByteSet {
        return ByteSet{ allocator: allocator, items: std.array_list.Managed(std.array_list.Managed(u8)).init(allocator) };
    }

    fn contains(val: []const u8): bool {
        for (it of _.items.items) { if (std.mem.eql(u8, it.items, val)) return true; }
        return false;
    }

    fn insert(*_, val: []const u8): bool! {
        if (_.contains(val)) return false;
        _.items.append(dup_bytes(_.allocator, val)?)?;
        return true;
    }

    fn remove(*_, val: []const u8): bool {
        let i: usize = 0;
        while (i < _.items.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.items.items[i].items, val)) {
                let removed = _.items.swapRemove(i);
                removed.deinit();
                return true;
            }
        }
        return false;
    }

    fn len(): usize { return _.items.items.len; }
    ~init() { for (*it of _.items.items) it.deinit(); _.items.deinit(); }
}

pub struct FoundSoFar {
    allocator: std.mem.Allocator,
    asked: std.array_list.Managed(AskedEntry),
    named_otherwise: ByteSet,
    urls_read: std.array_list.Managed(UrlReadKey),
    texts_in_program: ByteSet,
    code_of_levels: std.array_list.Managed(CodeOfLevelEntry),
    reach_in_front_of_drop: std.array_list.Managed(std.array_list.Managed(u8)),
    entry_points: std.array_list.Managed(KeyedEntryPoint),
    merely_guessed: ByteSet,
    named_for_more_than_a_worker_that_may_start: ByteSet,
    matched_by_pattern: ByteSet,
    named_by_more_than_workers: ByteSet,
    named_as_what_a_worker_may_start: ByteSet,
    names_written: std.array_list.Managed(EntryPointPaths),
    names_asked: std.array_list.Managed(NameAsked),
    names_left_out: std.array_list.Managed(NameLeftOut),

    static fn init(allocator: std.mem.Allocator): FoundSoFar {
        return FoundSoFar{
            allocator: allocator,
            asked: std.array_list.Managed(AskedEntry).init(allocator),
            named_otherwise: ByteSet.init(allocator),
            urls_read: std.array_list.Managed(UrlReadKey).init(allocator),
            texts_in_program: ByteSet.init(allocator),
            code_of_levels: std.array_list.Managed(CodeOfLevelEntry).init(allocator),
            reach_in_front_of_drop: std.array_list.Managed(std.array_list.Managed(u8)).init(allocator),
            entry_points: std.array_list.Managed(KeyedEntryPoint).init(allocator),
            merely_guessed: ByteSet.init(allocator),
            named_for_more_than_a_worker_that_may_start: ByteSet.init(allocator),
            matched_by_pattern: ByteSet.init(allocator),
            named_by_more_than_workers: ByteSet.init(allocator),
            named_as_what_a_worker_may_start: ByteSet.init(allocator),
            names_written: std.array_list.Managed(EntryPointPaths).init(allocator),
            names_asked: std.array_list.Managed(NameAsked).init(allocator),
            names_left_out: std.array_list.Managed(NameLeftOut).init(allocator),
        };
    }

    fn has_asked(q: Question): bool { return _.get_asked_index(q) != null; }

    fn get_asked_index(q: Question): usize? {
        let i: usize = 0;
        while (i < _.asked.items.len) : (i += 1) { if (_.asked.items[i].question.eql(q)) return i; }
        return null;
    }

    fn has_url_read(url: []const u8, levels: usize?): bool {
        for (item of _.urls_read.items) { if (item.eql_parts(url, levels)) return true; }
        return false;
    }

    fn insert_url_read(*_, url: []const u8, levels: usize?): bool! {
        if (_.has_url_read(url, levels)) return false;
        _.urls_read.append(UrlReadKey{ url: dup_bytes(_.allocator, url)?, levels: levels })?;
        return true;
    }

    ~init() {
        for (*a of _.asked.items) a.~init(); _.asked.deinit();
        _.named_otherwise.~init();
        for (*u of _.urls_read.items) u.~init(); _.urls_read.deinit();
        _.texts_in_program.~init();
        for (*c of _.code_of_levels.items) c.~init(); _.code_of_levels.deinit();
        for (*r of _.reach_in_front_of_drop.items) r.deinit(); _.reach_in_front_of_drop.deinit();
        for (*ep of _.entry_points.items) ep.~init(); _.entry_points.deinit();
        _.merely_guessed.~init(); _.named_for_more_than_a_worker_that_may_start.~init();
        _.matched_by_pattern.~init(); _.named_by_more_than_workers.~init();
        _.named_as_what_a_worker_may_start.~init();
        for (*nw of _.names_written.items) nw.~init(); _.names_written.deinit();
        for (*na of _.names_asked.items) na.~init(); _.names_asked.deinit();
        for (*nl of _.names_left_out.items) nl.~init(); _.names_left_out.deinit();
    }
}

pub struct PackagePublishedEntry {
    package: std.array_list.Managed(u8), files: ByteSet,
    ~init() { _.package.deinit(); _.files.~init(); }
}

pub struct PackageAddonEntry {
    package: std.array_list.Managed(u8), addons: std.array_list.Managed(std.array_list.Managed(u8)),
    ~init() { _.package.deinit(); for (*a of _.addons.items) a.deinit(); _.addons.deinit(); }
}

pub struct AddonsOfPackages {
    files_looked_at: ByteSet, files_that_name_addons: ByteSet,
    addons: std.array_list.Managed(PackageAddonEntry),

    static fn init(allocator: std.mem.Allocator): AddonsOfPackages {
        return AddonsOfPackages{
            files_looked_at: ByteSet.init(allocator),
            files_that_name_addons: ByteSet.init(allocator),
            addons: std.array_list.Managed(PackageAddonEntry).init(allocator),
        };
    }

    fn has_package(pkg: []const u8): bool {
        for (entry of _.addons.items) { if (std.mem.eql(u8, entry.package.items, pkg)) return true; }
        return false;
    }

    ~init() { _.files_looked_at.~init(); _.files_that_name_addons.~init(); for (*a of _.addons.items) a.~init(); _.addons.deinit(); }
}

pub struct ResolveWhoseFoldersBringNothing {
    file: std.array_list.Managed(u8), written_at: u32,
    is_found_in_listed_folders_alone: bool, found_by_search_that_goes_on_above: std.array_list.Managed(u8),
    ~init() { _.file.deinit(); _.found_by_search_that_goes_on_above.deinit(); }
}

pub struct CodeOptions {
    working_directory: std.array_list.Managed(u8),
    static fn init_copy(allocator: std.mem.Allocator, wd: []const u8): CodeOptions! {
        return CodeOptions{ working_directory: dup_bytes(allocator, wd)? };
    }
    ~init() { _.working_directory.deinit(); }
}

pub struct AtomStore {
    entries: []const []const u8 = "",
    fn bytes(atom: Atom): []const u8 { const idx: usize = atom; return if (idx < _.entries.len) _.entries[idx] else ""; }
}

pub struct CompiledModuleView {
    file_id: FileId, file_name: []const u8, hir: HirFile, bound: BoundFile,
    analysis: AnalysisFile, answers: []const CodeAnswer, parsed_source: ParsedSourceData?,
}

pub struct CodeSnapshot {
    atoms: AtomStore, builtins_table: BuiltinTable, modules: []const CompiledModuleView,
    compiled_files: []const FileId, entry_points: []const FileId,
    files_that_guesses_alone_bring: []const FileId, only_asked_whether_more_is_named: bool,

    fn find_module(file: FileId): CompiledModuleView? {
        for (m of _.modules) { if (m.file_id == file) return m; }
        return null;
    }
    fn file_name(file: FileId): []const u8 { if (m := _.find_module(file)) return m.file_name; return ""; }
    fn parsed_source_in(file: FileId): ParsedSourceData? { if (m := _.find_module(file)) return m.parsed_source; return null; }
    fn analysis(file: FileId): AnalysisFile { if (m := _.find_module(file)) return m.analysis; return AnalysisFile{}; }
    fn answers(file: FileId): []const CodeAnswer { if (m := _.find_module(file)) return m.answers; return ""; }
    fn is_only_asked_whether_more_is_named(): bool { return _.only_asked_whether_more_is_named; }
}

pub struct HostCallbacks {
    case_sensitivity: CaseSensitivity = .Sensitive, levels_above_root_val: usize? = null,
    highest_level_named_val: usize = 0, data_urls: []const []const u8 = "",
    plugin_sources: []const []const u8 = "", background_reads: []const []const u8 = "",

    fn is_plugin_source(path: []const u8): bool {
        for (p of _.plugin_sources) { if (std.mem.eql(u8, p, path)) return true; }
        return false;
    }
    fn has_background_read(path: []const u8): bool {
        for (p of _.background_reads) { if (std.mem.eql(u8, p, path)) return true; }
        return false;
    }
    fn is_file(path: []const u8): bool {
        if (path.len == 0 || std.mem.indexOfScalar(u8, path, 0) != null) return false;
        const st = std.fs.cwd().statFile(path) catch return false;
        return st.kind == .file;
    }
    fn is_dir(path: []const u8): bool {
        if (path.len == 0 || std.mem.indexOfScalar(u8, path, 0) != null) return false;
        const st = std.fs.cwd().statFile(path) catch return false;
        return st.kind == .directory;
    }
    fn realpath(allocator: std.mem.Allocator, path: []const u8): std.array_list.Managed(u8)! {
        if (path.len > 0 && std.mem.indexOfScalar(u8, path, 0) == null) {
            let buf: [4096]u8 = undefined;
            const resolved = std.fs.cwd().realpath(path, &buf) catch return dup_bytes(allocator, path);
            return dup_bytes(allocator, resolved);
        }
        return dup_bytes(allocator, path);
    }
    fn directory_of(path: []const u8): []const u8 { return parent_directory(path); }
    fn levels_of_text(path: []const u8): usize? {
        if (!std.mem.startsWith(u8, path, HOST_ROOT)) return null;
        const rest = path[HOST_ROOT.len..];
        if (!std.mem.startsWith(u8, rest, "levels/")) return null;
        const after = rest[7..];
        const slash = std.mem.indexOfScalar(u8, after, '/') ?? return null;
        return std.fmt.parseInt(usize, after[0..slash], 10) catch null;
    }
    fn levels_above_root(): usize? { return _.levels_above_root_val; }
    fn highest_level_named(): usize { return _.highest_level_named_val; }
    fn settle_levels_above_root(*_, levels: usize) { _.levels_above_root_val = levels; }
    fn levels_above_root_seen_from(file_name: []const u8): usize {
        if (lv := _.levels_of_text(file_name)) return lv;
        return _.levels_above_root_val ?? 0;
    }
    fn is_code(path: []const u8): bool {
        if (ld := loader_named_by_path(path)) return is_script_loader(ld);
        return _.is_file(path);
    }
}

/// `@scope/name` of `@scope/name/file`.
pub fn package_of(name: []const u8): []const u8 {
    let after_scope: usize = 0;
    if (std.mem.startsWith(u8, name, "@")) {
        if (at := std.mem.indexOfScalar(u8, name, '/')) { after_scope = at + 1; } else return name;
    }
    if (after_scope < name.len) {
        if (rel := std.mem.indexOfScalar(u8, name[after_scope..], '/')) return name[0 .. after_scope + rel];
    }
    return name;
}

pub fn is_absolute_path(name: []const u8): bool {
    if (name.len == 0) return false;
    if (name[0] == '/') return true;
    return name.len >= 3 && std.ascii.isAlphabetic(name[0]) && name[1] == ':' && (name[2] == '/' || name[2] == '\\');
}

pub fn is_relative_path(text: []const u8): bool {
    return std.mem.startsWith(u8, text, "./") || std.mem.startsWith(u8, text, "../");
}

pub fn is_bare_name(name: []const u8): bool { return !is_relative_path(name) && !is_absolute_path(name); }
pub fn is_package_path(name: []const u8): bool { return name.len > 0 && !is_relative_path(name) && !is_absolute_path(name) && name[0] != '#' && name[0] != '.'; }
pub fn names_directory(text: []const u8): bool { return text.len > 0 && (text[text.len - 1] == '/' || std.mem.endsWith(u8, text, "/.") || std.mem.endsWith(u8, text, "/..")); }
pub fn is_host_path(path: []const u8): bool { return path.len >= HOST_ROOT.len && path[1] == HOST_ROOT[1] && std.mem.startsWith(u8, path, HOST_ROOT); }
pub fn parent_directory(path: []const u8): []const u8 { if (idx := std.mem.lastIndexOfScalar(u8, path, '/')) return path[0..idx]; return ""; }
pub fn is_in_node_modules(path: []const u8): bool { return std.mem.indexOf(u8, parent_directory(path), "/node_modules/") != null; }
pub fn is_declaration_file_name(path: []const u8): bool { return std.mem.endsWith(u8, path, ".d.ts") || std.mem.endsWith(u8, path, ".d.mts") || std.mem.endsWith(u8, path, ".d.cts"); }
pub fn is_name_of_text(path: []const u8): bool { return std.mem.startsWith(u8, path, "data:") || std.mem.startsWith(u8, path, "blob:"); }

pub fn loader_named_by_path(path: []const u8): Loader? {
    if (std.mem.endsWith(u8, path, ".ts") || std.mem.endsWith(u8, path, ".mts") || std.mem.endsWith(u8, path, ".cts")) return LOADER_TS;
    if (std.mem.endsWith(u8, path, ".tsx")) return LOADER_TSX;
    if (std.mem.endsWith(u8, path, ".js") || std.mem.endsWith(u8, path, ".mjs") || std.mem.endsWith(u8, path, ".cjs")) return LOADER_JS;
    if (std.mem.endsWith(u8, path, ".jsx")) return LOADER_JSX;
    if (std.mem.endsWith(u8, path, ".json")) return LOADER_JSON;
    if (std.mem.endsWith(u8, path, ".txt")) return LOADER_TEXT;
    if (std.mem.endsWith(u8, path, ".toml")) return LOADER_TOML;
    if (std.mem.endsWith(u8, path, ".yaml") || std.mem.endsWith(u8, path, ".yml")) return LOADER_YAML;
    if (std.mem.endsWith(u8, path, ".node")) return LOADER_NAPI;
    return null;
}

pub fn is_script_loader(loader: Loader): bool { return loader == LOADER_JS || loader == LOADER_JSX || loader == LOADER_TS || loader == LOADER_TSX; }
pub fn gives_data_loader(loader: Loader): bool { return loader == LOADER_JSON || loader == LOADER_TEXT || loader == LOADER_TOML || loader == LOADER_YAML || loader == LOADER_FILE; }

pub fn without_trailing_slashes(path: []const u8): []const u8 {
    let end = path.len;
    while (end > 0 && path[end - 1] == '/') end -= 1;
    return path[0..end];
}

pub fn count_folders(path: []const u8): usize {
    let count: usize = 0;
    let it = std.mem.splitScalar(u8, path, '/');
    while (seg := it.next()) { if (seg.len > 0) count += 1; }
    return count;
}

pub fn normalize_segments(allocator: std.mem.Allocator, relative: []const u8): std.array_list.Managed([]const u8)! {
    let kept = std.array_list.Managed([]const u8).init(allocator);
    errdefer kept.deinit();
    let it = std.mem.splitScalar(u8, relative, '/');
    while (seg := it.next()) {
        if (seg.len == 0 || std.mem.eql(u8, seg, ".")) continue;
        if (std.mem.eql(u8, seg, "..") && kept.items.len > 0 && !std.mem.eql(u8, kept.items[kept.items.len - 1], "..")) {
            * = kept.pop();
        } else {
            kept.append(seg)?;
        }
    }
    return kept;
}

pub fn spell_folder_above_root(allocator: std.mem.Allocator, root: []const u8, levels_above_root: usize, level: usize): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    if (level == 0) {
        out.appendSlice(root)?;
        if (out.items.len > 0 && out.items[out.items.len - 1] != '/') out.append('/')?;
        return out;
    }
    if (level <= levels_above_root) {
        out.appendSlice(parent_directory(without_trailing_slashes(root)))?;
        out.append('/')?;
        let remain = levels_above_root - level + 1;
        let i: usize = 0;
        while (i < remain) : (i += 1) { out.appendSlice(FOLDER_ABOVE_ROOT)?; out.append('/')?; }
        return out;
    }
    out.appendSlice(root)?;
    if (out.items.len > 0 && out.items[out.items.len - 1] != '/') out.append('/')?;
    let i: usize = 0;
    while (i < level) : (i += 1) { out.appendSlice(FOLDER_ABOVE_ROOT)?; out.append('/')?; }
    return out;
}

pub fn join_below_root(allocator: std.mem.Allocator, root: []const u8, levels_above_root: usize, relative: []const u8): std.array_list.Managed(u8)! {
    let kept = normalize_segments(allocator, relative)?;
    defer kept.deinit();
    let level: usize = 0;
    while (level < kept.items.len && std.mem.eql(u8, kept.items[level], "..")) level += 1;
    let folder = spell_folder_above_root(allocator, root, levels_above_root, level)?;
    errdefer folder.deinit();
    let i = level;
    while (i < kept.items.len) : (i += 1) {
        if (i > level) folder.append('/')?;
        folder.appendSlice(kept.items[i])?;
    }
    return folder;
}

pub fn spell_with_other_levels(allocator: std.mem.Allocator, root: []const u8, path: []const u8, from_levels: usize, to_levels: usize): std.array_list.Managed(u8)! {
    if (from_levels == to_levels) return dup_bytes(allocator, path);
    let prefix = dup_bytes(allocator, parent_directory(without_trailing_slashes(root)))?;
    defer prefix.deinit();
    prefix.append('/')?;
    if (std.mem.startsWith(u8, path, prefix.items)) {
        let out = dup_bytes(allocator, prefix.items)?;
        errdefer out.deinit();
        if (to_levels > from_levels) {
            let extra = to_levels - from_levels;
            let i: usize = 0;
            while (i < extra) : (i += 1) { out.appendSlice(FOLDER_ABOVE_ROOT)?; out.append('/')?; }
        }
        out.appendSlice(path[prefix.items.len..])?;
        return out;
    }
    return dup_bytes(allocator, path);
}

pub fn spell_from_root(allocator: std.mem.Allocator, root_directory: []const u8, text: []const u8): std.array_list.Managed(std.array_list.Managed(u8))! {
    let named = normalize_segments(allocator, text)?;
    defer named.deinit();
    let folders = normalize_segments(allocator, root_directory)?;
    defer folders.deinit();

    let spelled = std.array_list.Managed(std.array_list.Managed(u8)).init(allocator);
    errdefer { for (*s of spelled.items) s.deinit(); spelled.deinit(); }
    spelled.append(dup_bytes(allocator, text)?)?;

    const max_count = @min(named.items.len, folders.items.len + 1);
    let count: usize = 1;
    while (count < max_count) : (count += 1) {
        if (count <= folders.items.len) {
            let matches = true;
            const start = folders.items.len - count;
            let k: usize = 0;
            while (k < count) : (k += 1) {
                if (!std.mem.eql(u8, folders.items[start + k], named.items[k])) { matches = false; break; }
            }
            if (matches) {
                let cand = dup_bytes(allocator, "./")?;
                errdefer cand.deinit();
                let j = count;
                while (j < named.items.len) : (j += 1) {
                    if (j > count) cand.append('/')?;
                    cand.appendSlice(named.items[j])?;
                }
                spelled.append(cand)?;
            }
        }
    }
    return spelled;
}

pub fn name_from_working_directory(allocator: std.mem.Allocator, relative: []const u8): std.array_list.Managed(u8)! {
    let kept = normalize_segments(allocator, relative)?;
    defer kept.deinit();
    let out = dup_bytes(allocator, "./")?;
    errdefer out.deinit();
    let i: usize = 0;
    while (i < kept.items.len) : (i += 1) {
        if (i > 0) out.append('/')?;
        out.appendSlice(kept.items[i])?;
    }
    return out;
}

pub fn spell_root_of_executable(allocator: std.mem.Allocator, paths: PathOptions): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    for (byte of paths.module_prefix) out.append(if (byte == '\\') '/' else byte)?;
    return out;
}

pub fn normalize_slashes_alloc(allocator: std.mem.Allocator, path: []const u8): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    for (b of path) out.append(if (b == '\\') '/' else b)?;
    return out;
}

pub fn inside_path(allocator: std.mem.Allocator, dir: []const u8, child: []const u8): std.array_list.Managed(u8)! {
    let out = dup_bytes(allocator, without_trailing_slashes(dir))?;
    errdefer out.deinit();
    out.append('/')?;
    out.appendSlice(child)?;
    return out;
}

pub fn join_unrooted(allocator: std.mem.Allocator, base: []const u8, rel: []const u8): std.array_list.Managed(u8)! {
    if (is_absolute_path(rel)) return dup_bytes(allocator, rel);
    let combined = inside_path(allocator, base, rel)?;
    defer combined.deinit();
    let segs = normalize_segments(allocator, combined.items)?;
    defer segs.deinit();
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    if (base.len > 0 && base[0] == '/') out.append('/')?;
    let i: usize = 0;
    while (i < segs.items.len) : (i += 1) {
        if (i > 0) out.append('/')?;
        out.appendSlice(segs.items[i])?;
    }
    return out;
}

pub fn compute_relative_path(allocator: std.mem.Allocator, base: []const u8, target: []const u8): (std.array_list.Managed(u8)?)! {
    let base_segs = normalize_segments(allocator, base)?;
    defer base_segs.deinit();
    let target_segs = normalize_segments(allocator, target)?;
    defer target_segs.deinit();
    let common: usize = 0;
    while (common < base_segs.items.len && common < target_segs.items.len) : (common += 1) {
        if (!std.mem.eql(u8, base_segs.items[common], target_segs.items[common])) break;
    }
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    let ups = base_segs.items.len - common;
    let first = true;
    let i: usize = 0;
    while (i < ups) : (i += 1) { if (!first) out.append('/')?; first = false; out.appendSlice("..")?; }
    let j = common;
    while (j < target_segs.items.len) : (j += 1) { if (!first) out.append('/')?; first = false; out.appendSlice(target_segs.items[j])?; }
    if (out.items.len == 0) out.append('.')?;
    return out;
}

pub fn read_file_url(allocator: std.mem.Allocator, text: []const u8): (std.array_list.Managed(u8)?)! {
    if (!std.mem.startsWith(u8, text, "file://")) return null;
    return dup_bytes(allocator, text[7..])?;
}

pub fn source_path_of(allocator: std.mem.Allocator, path: []const u8): std.array_list.Managed(u8)! {
    return dup_bytes(allocator, path);
}

pub fn lies_where_name_is_looked_for(allocator: std.mem.Allocator, file_name: []const u8, name: []const u8, path: []const u8): bool! {
    let folder = dup_bytes(allocator, "/node_modules/")?;
    defer folder.deinit();
    folder.appendSlice(package_of(name))?;
    folder.append('/')?;
    let looked_up_to: usize = 0;
    while (looked_up_to < path.len) {
        if (at := std.mem.indexOf(u8, path[looked_up_to..], folder.items)) {
            const above = path[0 .. looked_up_to + at];
            if (std.mem.startsWith(u8, file_name, above) && std.mem.startsWith(u8, file_name[above.len..], "/")) return true;
            looked_up_to += at + 1;
        } else break;
    }
    return false;
}

pub fn names_only_what_reaches_no_file(code: CodeSnapshot, file: FileId, builtins: ResolvedBuiltins): bool {
    const reaches_beyond_file: u32 = BUILTIN_FLAG_EVALUATES_TEXT | BUILTIN_FLAG_RUNS_UNSEEN_CODE | BUILTIN_FLAG_LOADS_MODULE_BY_NAME | BUILTIN_FLAG_IS_GLOBAL_OBJECT;
    const m = code.find_module(file) ?? return false;
    for (stmt of m.hir.stmts) { switch (stmt.kind) { .Try, .ForOfAwait => return false, else => {} } }
    for (f of m.hir.fns) { if ((f.flags & FN_FLAG_ASYNC) != 0) return false; }
    for (ex of m.hir.exprs) { switch (ex.kind) { .Await => return false, else => {} } }
    for (site of m.analysis.import_sites) { if (site.kind == .ImportCall) return false; }
    if (builtins.hands_on_loader_of_paths() || builtins.loads_unknown_modules() || builtins.has_loaded_modules()) return false;

    for (raw_id of builtins.mentioned_slice) {
        const id = code.builtins_table.canonical_id(raw_id);
        const ent = code.builtins_table.entry(id);
        switch (ent.origin) {
            .Engine => { if ((ent.flags & reaches_beyond_file) != 0 || code.builtins_table.is_held_by(id, BUILTIN_PROMISE)) return false; }
            .Host => {
                const is_mod = id == BUILTIN_MODULE_REQUIRE || id == BUILTIN_MODULE_OBJECT || id == BUILTIN_MODULE_OBJECT_EXPORTS;
                if (!is_mod && !code.builtins_table.is_held_by(id, BUILTIN_CONSOLE)) return false;
            }
        }
    }
    for (ib of m.bound.ident_bindings) {
        switch (ib.binding) {
            .Symbol, .CommonJs => {},
            .Arguments unit => { if (unit == .File) return false; }
            .Free => { if (builtins.builtin_of_expression(ib.expr) == null) return false; }
        }
    }
    return true;
}

pub fn spell_names(allocator: std.mem.Allocator, code: CodeSnapshot, file: FileId, spec: ImportSpecifier): std.array_list.Managed(NameKnownInPart)! {
    let out = std.array_list.Managed(NameKnownInPart).init(allocator);
    errdefer { for (*item of out.items) item.~init(); out.deinit(); }
    switch (spec) {
        .Constant atom => out.append(NameKnownInPart.init_exact(allocator, code.atoms.bytes(atom))?)?,
        .Pattern pat => out.append(NameKnownInPart.init_pattern(allocator, code.atoms.bytes(pat.prefix), code.atoms.bytes(pat.suffix))?)?,
        .OneOf => {
            for (alt of code.analysis(file).alternatives_of(spec)) {
                switch (alt) {
                    .Constant atom => out.append(NameKnownInPart.init_exact(allocator, code.atoms.bytes(atom))?)?,
                    .Pattern pat => out.append(NameKnownInPart.init_pattern(allocator, code.atoms.bytes(pat.prefix), code.atoms.bytes(pat.suffix))?)?,
                    .OneOf, .Unknown => {},
                }
            }
        }
        .Unknown => {},
    }
    return out;
}

pub fn join_to_folders_of_templates(allocator: std.mem.Allocator, code: CodeSnapshot, file: FileId, names: []const NameKnownInPart): std.array_list.Managed(NameKnownInPart)! {
    let out = std.array_list.Managed(NameKnownInPart).init(allocator);
    errdefer { for (*item of out.items) item.~init(); out.deinit(); }
    const source = code.parsed_source_in(file) ?? return out;
    for (folder_atom of source.contents.folders_of_templates) {
        const folder = code.atoms.bytes(folder_atom);
        for (nm of names) {
            let joined = dup_bytes(allocator, folder)?;
            errdefer joined.deinit();
            joined.appendSlice(nm.prefix.items)?;
            if (suf := nm.suffix) {
                out.append(NameKnownInPart{ prefix: joined, suffix: dup_bytes(allocator, suf.items)? })?;
            } else {
                out.append(NameKnownInPart{ prefix: joined, suffix: null })?;
            }
        }
    }
    return out;
}

pub fn find_loaded_file(code: CodeSnapshot, importer: FileId, site: u32): FileId? {
    const ans = code.answers(importer);
    const idx: usize = site;
    if (idx >= ans.len) return null;
    return switch (ans[idx]) { .File f => f, else => null };
}

pub fn describe_embedded_file(allocator: std.mem.Allocator, code: CodeSnapshot, copy: FileId): (Named?)! {
    const source = code.parsed_source_in(copy) ?? return null;
    if (source.kind != .Data || source.loader != LOADER_FILE || source.has_plugin_module) return null;
    const m = code.find_module(copy) ?? return null;
    for (stmt_id of m.hir.body_stmts) {
        const si: usize = stmt_id;
        if (si >= m.hir.stmts.len) continue;
        switch (m.hir.stmts[si].kind) {
            .ExportDefault expr_id => {
                const ei: usize = expr_id;
                if (ei >= m.hir.exprs.len) continue;
                switch (m.hir.exprs[ei].kind) {
                    .String path_atom => {
                        let p = dup_bytes(allocator, code.file_name(copy))?; errdefer p.deinit();
                        let poc = dup_bytes(allocator, code.atoms.bytes(path_atom))?; errdefer poc.deinit();
                        return Named{ File: NamedFileSpec{ path: p, path_of_copy: poc } };
                    }
                    else => {},
                }
            }
            else => {},
        }
    }
    return null;
}

pub fn find_embedded_file(allocator: std.mem.Allocator, code: CodeSnapshot, importer: FileId, site: u32): (Named?)! {
    const copy = find_loaded_file(code, importer, site) ?? return null;
    return describe_embedded_file(allocator, code, copy);
}

pub fn count_as_sure(entry_points: []KeyedEntryPoint, key: []const u8, because: FoundBecause) {
    for (*item of entry_points) {
        if (std.mem.eql(u8, item.key.items, key) && item.entry_point.because.is_for_worker()) {
            item.entry_point.because = item.entry_point.because.min_of(because);
        }
    }
}

pub fn mention_of_start(allocator: std.mem.Allocator, code: CodeSnapshot, file: FileId, start: WorkerStart): (Mention?)! {
    let read_as_opt: ReadAs? = null;
    let direct_named: Named? = null;
    switch (start.form) {
        .AsWritten => read_as_opt = .EntryPoint,
        .FromOwnFolder => read_as_opt = .PathFromOwnFolder,
        .WithoutExtension => read_as_opt = .PathWithoutExtension,
        .OwnFile => direct_named = Named{ File: NamedFileSpec{ path: dup_bytes(allocator, code.file_name(file))?, path_of_copy: null } },
        .Resolved form => read_as_opt = switch (form) { .Path => .Require, .Url, .UrlObject => .Url },
        .EmbeddedFile site => direct_named = find_embedded_file(allocator, code, file, site)?,
    }
    let named_val: Named? = direct_named;
    if (ra := read_as_opt) {
        let names = spell_names(allocator, code, file, start.name)?;
        errdefer { for (*item of names.items) item.~init(); names.deinit(); }
        const is_without_ext = switch (start.form) { .WithoutExtension => true, else => false };
        if (is_without_ext) {
            let extra = join_to_folders_of_templates(allocator, code, file, names.items)?;
            defer extra.deinit();
            for (ex of extra.items) names.append(ex)?;
        }
        if (names.items.len > 0) {
            const src: NameSource = if (start.place.is_elsewhere()) .WrittenElsewhere else .Written;
            let q = Question.init_new(allocator, code.file_name(file), ra, src)?;
            errdefer q.~init();
            q.names.deinit();
            q.names = names;
            named_val = Named{ ByName: q };
        } else {
            for (*item of names.items) item.~init();
            names.deinit();
        }
    }
    const final_named = named_val ?? return null;
    const because: FoundBecause = switch (start.place) {
        .Constructor, .Preload => .StartsWorker,
        .ForkedProcess => .StartsProcess,
        .Elsewhere => .MayStartWorker,
    };
    return Mention{
        named: final_named, because: because,
        started_at: StartedAt.init_copy(allocator, code.file_name(file), start.at)?, named_by: null,
    };
}

pub fn has_unknown_alternative(code: CodeSnapshot, file: FileId, spec: ImportSpecifier): bool {
    switch (spec) {
        .Unknown => return true,
        .OneOf => {
            for (alt of code.analysis(file).alternatives_of(spec)) {
                switch (alt) { .Unknown => return true, else => {} }
            }
            return false;
        }
        else => return false,
    }
}

pub fn find_named_workers(allocator: std.mem.Allocator, code: CodeSnapshot): std.array_list.Managed(FileExprPair)! {
    let workers = std.array_list.Managed(FileExprPair).init(allocator);
    errdefer workers.deinit();
    let stores_path_of_parameter = false;
    for (file of code.compiled_files) {
        if (src := code.parsed_source_in(file)) { if (src.contents.stores_path_of_parameter) { stores_path_of_parameter = true; break; } }
    }
    for (file of code.compiled_files) {
        const src = code.parsed_source_in(file) ?? continue;
        const m = code.find_module(file) ?? continue;
        const loses_paths = stores_path_of_parameter && m.bound.import_meta_may_be_modified;
        for (start of src.contents.worker_starts) {
            const is_on_trust: bool = switch (start.place) { .Constructor trust => trust, else => continue };
            const is_own_file = switch (start.form) { .OwnFile => true, else => false };
            const has_unknown = !is_own_file && has_unknown_alternative(code, file, start.name);
            if (!has_unknown && !(is_on_trust && loses_paths)) {
                if (men := mention_of_start(allocator, code, file, start)?) {
                    let owned_men = move men;
                    owned_men.~init();
                    workers.append(FileExprPair{ file: file, expr: start.at })?;
                }
            }
        }
        for (at of src.contents.known_code_workers) workers.append(FileExprPair{ file: file, expr: at })?;
    }
    return workers;
}

pub fn may_mention(code: CodeSnapshot, file: FileId): bool {
    const analysis = code.analysis(file);
    if (analysis.names_from_data_files.len > 0 || analysis.names_resolved_from_listed_folders.len > 0) return true;
    const source = code.parsed_source_in(file) ?? return false;
    const c = source.contents;
    const n = c.names;
    return c.worker_constructor.is_named() || c.starts_worker_out_of_sight || source.loader == LOADER_FILE ||
        c.worker_starts.len > 0 || c.urls_with_code.len > 0 || c.texts_behind_object_urls.len > 0 ||
        n.sought_from_unknown_folders.len > 0 || n.written_arms_of_unknown_names.len > 0 ||
        n.guessed_arms.len > 0 || n.names_for_held_require.len > 0 || n.followed_names.len > 0 || n.under_parameters.len > 0;
}

pub fn names_addon(code: CodeSnapshot, file: FileId): bool {
    const m = code.find_module(file) ?? return false;
    let rest = m.hir.text;
    while (rest.len >= 5) {
        if (at := std.mem.indexOf(u8, rest, ".node")) {
            rest = rest[at + 5 ..];
            if (rest.len > 0 && (rest[0] == '"' || rest[0] == '\'' || rest[0] == '`')) return true;
        } else break;
    }
    return false;
}

pub fn count_levels_above_root(code: CodeSnapshot, paths: PathOptions): usize {
    let max_levels: usize = 0;
    const root_depth = count_folders(paths.root_directory);
    for (file of code.compiled_files) {
        const fn_path = code.file_name(file);
        if (fn_path.len == 0 || is_host_path(fn_path) || std.mem.startsWith(u8, fn_path, paths.root_directory)) continue;
        let common: usize = 0;
        let it_r = std.mem.splitScalar(u8, paths.root_directory, '/');
        let it_f = std.mem.splitScalar(u8, fn_path, '/');
        while (true) {
            const sr = it_r.next() ?? break;
            const sf = it_f.next() ?? break;
            if (sr.len == 0 && sf.len == 0) continue;
            if (!std.mem.eql(u8, sr, sf)) break;
            if (sr.len > 0) common += 1;
        }
        const levels = if (root_depth > common) root_depth - common else 0;
        if (levels > max_levels) max_levels = levels;
    }
    return max_levels;
}

pub struct FinishResult {
    entry_points: std.array_list.Managed(FoundEntryPoint),
    followed_workers: std.array_list.Managed(FileExprPair),
    names_of_loads: std.array_list.Managed(NameOfLoad),

    static fn init(allocator: std.mem.Allocator): FinishResult {
        return FinishResult{
            entry_points: std.array_list.Managed(FoundEntryPoint).init(allocator),
            followed_workers: std.array_list.Managed(FileExprPair).init(allocator),
            names_of_loads: std.array_list.Managed(NameOfLoad).init(allocator),
        };
    }

    ~init() {
        for (*ep of _.entry_points.items) ep.~init(); _.entry_points.deinit();
        _.followed_workers.deinit();
        for (*nl of _.names_of_loads.items) nl.~init(); _.names_of_loads.deinit();
    }
}

pub struct SettleResult {
    dropped: std.array_list.Managed(std.array_list.Managed(u8)),
    mentions: std.array_list.Managed(Mention),

    static fn init(allocator: std.mem.Allocator): SettleResult {
        return SettleResult{
            dropped: std.array_list.Managed(std.array_list.Managed(u8)).init(allocator),
            mentions: std.array_list.Managed(Mention).init(allocator),
        };
    }

    ~init() {
        for (*d of _.dropped.items) d.deinit(); _.dropped.deinit();
        for (*m of _.mentions.items) m.~init(); _.mentions.deinit();
    }
}

pub struct EntryPointFinder {
    allocator: std.mem.Allocator,
    host: HostCallbacks,
    code_opts: CodeOptions,
    code_from_root: CodeOptions,
    options: FinderOptions,
    real_root: std.array_list.Managed(u8)?,
    case_sensitivity: CaseSensitivity,
    found: FoundSoFar,
    files_published_by_packages: std.array_list.Managed(PackagePublishedEntry),
    addons_of_packages: AddonsOfPackages,
    noted_files_may_start: ByteSet,
    noted_ways: ByteSet,
    noted_resolves: std.array_list.Managed(ResolveWhoseFoldersBringNothing),
    noted_lost_files: ByteSet,
    held_failed_loads: bool,

    static fn init(allocator: std.mem.Allocator, host: HostCallbacks, working_directory: []const u8, options: FinderOptions): EntryPointFinder! {
        let code_opts = CodeOptions.init_copy(allocator, working_directory)?;
        errdefer code_opts.~init();
        let root_norm = normalize_slashes_alloc(allocator, options.paths.root_directory)?;
        defer root_norm.deinit();
        let code_from_root = CodeOptions.init_copy(allocator, root_norm.items)?;
        errdefer code_from_root.~init();

        return EntryPointFinder{
            allocator: allocator, host: host, code_opts: code_opts, code_from_root: code_from_root,
            options: options, real_root: null, case_sensitivity: host.case_sensitivity,
            found: FoundSoFar.init(allocator),
            files_published_by_packages: std.array_list.Managed(PackagePublishedEntry).init(allocator),
            addons_of_packages: AddonsOfPackages.init(allocator),
            noted_files_may_start: ByteSet.init(allocator),
            noted_ways: ByteSet.init(allocator),
            noted_resolves: std.array_list.Managed(ResolveWhoseFoldersBringNothing).init(allocator),
            noted_lost_files: ByteSet.init(allocator),
            held_failed_loads: false,
        };
    }

    ~init() {
        _.code_opts.~init(); _.code_from_root.~init();
        if (*rr := _.real_root) rr.deinit();
        _.found.~init();
        for (*fp of _.files_published_by_packages.items) fp.~init(); _.files_published_by_packages.deinit();
        _.addons_of_packages.~init(); _.noted_files_may_start.~init(); _.noted_ways.~init();
        for (*nr of _.noted_resolves.items) nr.~init(); _.noted_resolves.deinit();
        _.noted_lost_files.~init();
    }

    fn key_of(path: []const u8): std.array_list.Managed(u8)! {
        if (_.case_sensitivity == .Insensitive) {
            let out = std.array_list.Managed(u8).init(_.allocator);
            errdefer out.deinit();
            for (b of path) out.append(std.ascii.toLower(b))?;
            return out;
        }
        return dup_bytes(_.allocator, path);
    }

    fn package_around(path: []const u8): ([]const u8)? {
        let cur = parent_directory(path);
        while (cur.len > 0) {
            let pkg_json = inside_path(_.allocator, cur, "package.json") catch return null;
            const exists = _.host.is_file(pkg_json.items);
            pkg_json.deinit();
            if (exists) return cur;
            const next = parent_directory(cur);
            if (next.len == cur.len) break;
            cur = next;
        }
        return null;
    }

    fn belongs_to_package(path: []const u8, package: []const u8): bool! {
        let real_path = _.host.realpath(_.allocator, path)?;
        defer real_path.deinit();
        let real_pkg = _.host.realpath(_.allocator, package)?;
        defer real_pkg.deinit();
        const pairs: [2][2][]const u8 = [ [ path, package ], [ real_path.items, real_pkg.items ] ];
        for (pair of pairs) {
            let pkg_key = _.key_of(without_trailing_slashes(pair[1]))?; defer pkg_key.deinit();
            let path_key = _.key_of(pair[0])?; defer path_key.deinit();
            if (!std.mem.startsWith(u8, path_key.items, pkg_key.items)) return false;
            const below = path_key.items[pkg_key.items.len..];
            if (!std.mem.startsWith(u8, below, "/") || is_in_node_modules(below)) return false;
            if (around := _.package_around(pair[0])) {
                let around_key = _.key_of(without_trailing_slashes(around))?; defer around_key.deinit();
                if (!std.mem.eql(u8, around_key.items, pkg_key.items)) return false;
            }
        }
        return true;
    }

    fn is_published_by_own_package(*_, path: []const u8, written_in: []const u8): bool! {
        const package = _.package_around(path) ?? return false;
        if (is_in_node_modules(path)) return false;
        const written_pkg = _.package_around(written_in) ?? return false;
        if (!std.mem.eql(u8, written_pkg, package)) return false;

        for (entry of _.files_published_by_packages.items) {
            if (std.mem.eql(u8, entry.package.items, package)) return entry.files.contains(path);
        }

        let pkg_buf = dup_bytes(_.allocator, package)?; errdefer pkg_buf.deinit();
        let files = ByteSet.init(_.allocator); errdefer files.~init();
        let pkg_json = inside_path(_.allocator, package, "package.json")?; defer pkg_json.deinit();
        const opened = std.fs.cwd().openFile(pkg_json.items, .{}) catch null;
        if (f := opened) {
            defer f.close();
            let text = std.array_list.Managed(u8).init(_.allocator);
            defer text.deinit();
            let chunk: [4096]u8 = undefined;
            while (true) {
                const n = f.read(&chunk) catch break;
                if (n == 0) break;
                text.appendSlice(chunk[0..n])?;
            }
            const keys: [3][]const u8 = [ "\"main\"", "\"module\"", "\"exports\"" ];
            for (key of keys) {
                if (pos := std.mem.indexOf(u8, text.items, key)) {
                    let rest = text.items[pos + key.len ..];
                    if (colon := std.mem.indexOfScalar(u8, rest, ':')) {
                        rest = rest[colon + 1 ..];
                        if (q1 := std.mem.indexOfScalar(u8, rest, '"')) {
                            const after_q1 = rest[q1 + 1 ..];
                            if (q2 := std.mem.indexOfScalar(u8, after_q1, '"')) {
                                let joined = join_unrooted(_.allocator, package, after_q1[0..q2])?;
                                defer joined.deinit();
                                * = files.insert(joined.items)?;
                            }
                        }
                    }
                }
            }
        }
        const found_in = files.contains(path);
        _.files_published_by_packages.append(PackagePublishedEntry{ package: pkg_buf, files: files })?;
        return found_in;
    }

    fn note_files_that_worker_may_start(*_): void! {
        for (item of _.found.entry_points.items) {
            if (item.entry_point.because == .MayStartWorker &&
                !_.found.named_for_more_than_a_worker_that_may_start.contains(item.key.items) &&
                is_in_node_modules(item.entry_point.source_path.items))
            {
                * = _.noted_files_may_start.insert(item.entry_point.source_path.items)?;
            }
        }
    }

    fn list_addons_of_packages(*_, code: CodeSnapshot): std.array_list.Managed(std.array_list.Managed(u8))! {
        let new_files = std.array_list.Managed(FileId).init(_.allocator);
        defer new_files.deinit();
        for (file of code.compiled_files) {
            const fn_path = code.file_name(file);
            if (is_in_node_modules(fn_path) && _.addons_of_packages.files_looked_at.insert(fn_path)?) {
                new_files.append(file)?;
                if (names_addon(code, file)) * = _.addons_of_packages.files_that_name_addons.insert(fn_path)?;
            }
        }
        for (file of new_files.items) {
            const fn_path = code.file_name(file);
            const self_names = _.addons_of_packages.files_that_name_addons.contains(fn_path);
            let loads_addon_namer = false;
            if (!self_names) {
                for (ans of code.answers(file)) {
                    switch (ans) {
                        .File target => {
                            if (_.addons_of_packages.files_that_name_addons.contains(code.file_name(target))) {
                                loads_addon_namer = true; break;
                            }
                        }
                        else => {},
                    }
                }
            }
            if (code.analysis(file).own_folder_arguments.len == 0 && !self_names && !loads_addon_namer) continue;
            const pkg = _.package_around(fn_path) ?? continue;
            if (_.addons_of_packages.has_package(pkg)) continue;

            let below = dup_bytes(_.allocator, pkg)?; defer below.deinit();
            below.append('/')?;
            let has_compiled_addon = false;
            for (cf of code.compiled_files) {
                const cf_name = code.file_name(cf);
                if (std.mem.endsWith(u8, cf_name, ".node") && std.mem.startsWith(u8, cf_name, below.items)) {
                    has_compiled_addon = true; break;
                }
            }
            if (has_compiled_addon) continue;
            _.addons_of_packages.addons.append(PackageAddonEntry{
                package: dup_bytes(_.allocator, pkg)?,
                addons: std.array_list.Managed(std.array_list.Managed(u8)).init(_.allocator),
            })?;
        }
        let result = std.array_list.Managed(std.array_list.Managed(u8)).init(_.allocator);
        errdefer { for (*r of result.items) r.deinit(); result.deinit(); }
        for (entry of _.addons_of_packages.addons.items) {
            for (addon of entry.addons.items) result.append(dup_bytes(_.allocator, addon.items)?)?;
        }
        return result;
    }

    fn forks_run_program(): bool { return !_.options.load.runs_tests(); }
    fn is_strict(): bool { return _.options.aot.code_generation_from_strings == .Strict; }
    fn builds_outside_root(): bool {
        return !_.options.aot.runs_in_place &&
            !std.mem.eql(u8, _.code_opts.working_directory.items, _.code_from_root.working_directory.items);
    }

    fn lies_in_root(*_, path: []const u8): bool! {
        const root = _.code_from_root.working_directory.items;
        if (_.real_root == null) _.real_root = _.host.realpath(_.allocator, root)?;
        const rr = if (v := _.real_root) v.items else root;
        let real_path = _.host.realpath(_.allocator, path)?; defer real_path.deinit();
        const check_paths: [2][]const u8 = [ path, real_path.items ];
        const roots: [2][]const u8 = [ root, rr ];
        for (cp of check_paths) {
            let p_key = _.key_of(cp)?; defer p_key.deinit();
            let matched_any = false;
            for (r of roots) {
                let r_key = _.key_of(without_trailing_slashes(r))?; defer r_key.deinit();
                if (std.mem.startsWith(u8, p_key.items, r_key.items) && std.mem.startsWith(u8, p_key.items[r_key.items.len..], "/")) {
                    matched_any = true; break;
                }
            }
            if (!matched_any) return false;
        }
        return true;
    }

    fn join_as_executable_does(*_, directory: []const u8, text: []const u8): (std.array_list.Managed(u8)?)! {
        if (_.options.aot.runs_in_place) return null;
        const below_root_opt = compute_relative_path(_.allocator, _.options.paths.root_directory, directory)?;
        let below_root = below_root_opt ?? return null;
        defer below_root.deinit();

        let way = dup_bytes(_.allocator, below_root.items)?; defer way.deinit();
        way.append('/')?; way.appendSlice(text)?;
        * = _.noted_ways.insert(way.items)?;

        let root = spell_root_of_executable(_.allocator, _.options.paths)?; defer root.deinit();
        const levels = count_folders(_.options.paths.root_directory);
        let folder = join_below_root(_.allocator, root.items, levels, below_root.items)?; defer folder.deinit();

        const floor: usize = if (!std.mem.startsWith(u8, root.items, "/")) 1 else 0;
        let kept = std.array_list.Managed([]const u8).init(_.allocator); defer kept.deinit();
        let it_f = std.mem.splitScalar(u8, folder.items, '/');
        while (seg := it_f.next()) { if (seg.len > 0) kept.append(seg)?; }

        let it_t = std.mem.splitScalar(u8, text, '/');
        while (seg := it_t.next()) {
            if (seg.len == 0 || std.mem.eql(u8, seg, ".")) continue;
            if (std.mem.eql(u8, seg, "..")) { if (kept.items.len > floor) * = kept.pop(); } else kept.append(seg)?;
        }

        let of_root = std.array_list.Managed([]const u8).init(_.allocator); defer of_root.deinit();
        let it_r = std.mem.splitScalar(u8, root.items, '/');
        while (seg := it_r.next()) { if (seg.len > 0) of_root.append(seg)?; }
        if (of_root.items.len == 0) return null;

        const name_of_root = of_root.items[of_root.items.len - 1];
        const above_root = of_root.items[0 .. of_root.items.len - 1];
        let starts_above = kept.items.len >= above_root.len;
        if (starts_above) {
            let i: usize = 0;
            while (i < above_root.len) : (i += 1) {
                if (!std.mem.eql(u8, kept.items[i], above_root[i])) { starts_above = false; break; }
            }
        }
        const mount: ([]const u8)? = if (above_root.len < kept.items.len) kept.items[above_root.len] else null;
        let mount_matches = false;
        if (m := mount) mount_matches = std.mem.eql(u8, m, name_of_root) || std.mem.eql(u8, m, FOLDER_ABOVE_ROOT);

        let out = std.array_list.Managed(u8).init(_.allocator); errdefer out.deinit();
        if (floor == 0) out.append('/')?;
        const need_splice = starts_above && !mount_matches;
        let idx: usize = 0;
        let emitted: usize = 0;
        while (idx < kept.items.len) : (idx += 1) {
            if (need_splice && idx == above_root.len) {
                let k: usize = 0;
                while (k < levels) : (k += 1) {
                    if (emitted > 0) out.append('/')?;
                    out.appendSlice(FOLDER_ABOVE_ROOT)?; emitted += 1;
                }
            }
            if (emitted > 0) out.append('/')?;
            out.appendSlice(kept.items[idx])?; emitted += 1;
        }
        if (need_splice && above_root.len == kept.items.len) {
            let k: usize = 0;
            while (k < levels) : (k += 1) {
                if (emitted > 0) out.append('/')?;
                out.appendSlice(FOLDER_ABOVE_ROOT)?; emitted += 1;
            }
        }
        return out;
    }

    fn find_scripts_named(*_, file_name: []const u8, text: []const u8): std.array_list.Managed(NamedFile)! {
        let out = std.array_list.Managed(NamedFile).init(_.allocator);
        errdefer { for (*nf of out.items) nf.~init(); out.deinit(); }
        const test_ends: [4][]const u8 = [ ".test", "_test", ".spec", "_spec" ];
        for (end of test_ends) { if (std.mem.endsWith(u8, text, end)) return out; }
        const exts: [8][]const u8 = [ ".ts", ".tsx", ".mts", ".cts", ".js", ".jsx", ".mjs", ".cjs" ];
        const own_folder = _.host.directory_of(file_name);
        const root = _.code_from_root.working_directory.items;
        const package = without_trailing_slashes(_.package_around(file_name) ?? root);
        const folders: [2][]const u8 = [ own_folder, package ];
        const folder_count: usize = if (!is_relative_path(text) && !std.mem.eql(u8, own_folder, package)) 2 else 1;
        let fi: usize = 0;
        while (fi < folder_count) : (fi += 1) {
            const folder = folders[fi];
            let base = join_unrooted(_.allocator, folder, text)?; defer base.deinit();
            for (ext of exts) {
                let cand = dup_bytes(_.allocator, base.items)?; defer cand.deinit();
                cand.appendSlice(ext)?;
                if (_.host.is_file(cand.items)) {
                    if (_.belongs_to_package(cand.items, package)? && _.lies_in_root(cand.items)?) {
                        let text_ext = dup_bytes(_.allocator, text)?; defer text_ext.deinit();
                        text_ext.appendSlice(ext)?;
                        let written = _.join_as_executable_does(folder, text_ext.items)?;
                        out.append(NamedFile{ path: dup_bytes(_.allocator, cand.items)?, written_down_as: written })?;
                    }
                    break;
                }
            }
        }
        return out;
    }

    fn find_entry_point_in_dir(dir: []const u8, written: []const u8): (std.array_list.Managed(u8)?)! {
        let resolved = join_unrooted(_.allocator, dir, written)?;
        if (_.host.is_file(resolved.items)) return resolved;
        const exts: [8][]const u8 = [ ".ts", ".tsx", ".mts", ".cts", ".js", ".jsx", ".mjs", ".cjs" ];
        for (ext of exts) {
            let cand = dup_bytes(_.allocator, resolved.items)?; errdefer cand.deinit();
            cand.appendSlice(ext)?;
            if (_.host.is_file(cand.items)) { resolved.deinit(); return cand; }
            cand.deinit();
        }
        resolved.deinit();
        return null;
    }

    fn find_file_written_as_entry_point(*_, file_name: []const u8, text: []const u8): (NamedFile?)! {
        * = file_name;
        const is_bare = is_bare_name(text);
        const wd = _.code_opts.working_directory.items;
        const root_dir = _.code_from_root.working_directory.items;
        if (_.options.aot.runs_in_place) {
            if (p := _.find_entry_point_in_dir(if (is_bare) root_dir else wd, text)?) return NamedFile{ path: p, written_down_as: null };
            return null;
        }
        let root = spell_root_of_executable(_.allocator, _.options.paths)?; defer root.deinit();
        const levels = count_folders(_.options.paths.root_directory);
        const is_written_down = !names_directory(text);
        if (!is_bare && !is_relative_path(text)) {
            if (p := _.find_entry_point_in_dir(wd, text)?) return NamedFile{ path: p, written_down_as: null };
            return null;
        }
        let below_root = _.find_entry_point_in_dir(root_dir, text)?;
        let elsewhere: std.array_list.Managed(u8)? = null;
        if (is_written_down && _.builds_outside_root()) {
            if (eh := _.find_entry_point_in_dir(wd, text)?) {
                let same = false;
                if (br := below_root) same = std.mem.eql(u8, br.items, eh.items);
                if (same) { let drop_eh = eh; drop_eh.deinit(); } else elsewhere = eh;
            }
        }
        const is_from_here = elsewhere != null;
        let chosen_path: std.array_list.Managed(u8) = undefined;
        if (eh := elsewhere) { if (*br := below_root) br.deinit(); chosen_path = eh; }
        else if (br := below_root) { chosen_path = br; }
        else return null;
        errdefer chosen_path.deinit();
        if (!is_written_down) return NamedFile{ path: chosen_path, written_down_as: null };

        let is_of_package = false;
        if (is_bare) {
            let dot_slash = dup_bytes(_.allocator, "./")?; defer dot_slash.deinit();
            dot_slash.appendSlice(text)?;
            if (direct := _.find_entry_point_in_dir(if (is_from_here) wd else root_dir, dot_slash.items)?) {
                is_of_package = !std.mem.eql(u8, direct.items, chosen_path.items);
                let drop_d = direct; drop_d.deinit();
            } else is_of_package = true;
        }
        let looked_for = std.array_list.Managed(u8).init(_.allocator); defer looked_for.deinit();
        if (is_of_package) looked_for.appendSlice("node_modules/")?;
        looked_for.appendSlice(text)?;
        const written_down = if (is_from_here)
            name_from_working_directory(_.allocator, looked_for.items)?
        else
            join_below_root(_.allocator, root.items, levels, looked_for.items)?;
        return NamedFile{ path: chosen_path, written_down_as: written_down };
    }

    fn find_file_in_root(*_, code: CodeSnapshot, mention: NameLeftOut): (NamedFile?)! {
        const text = mention.name.items;
        const root = _.code_from_root.working_directory.items;
        let spellings = spell_from_root(_.allocator, root, text)?;
        defer { for (*s of spellings.items) s.deinit(); spellings.deinit(); }
        if (code.entry_points.len > 0) {
            const main_dir = _.host.directory_of(code.file_name(code.entry_points[0]));
            spellings.append(inside_path(_.allocator, main_dir, text)?)?;
        }
        let outside: std.array_list.Managed(u8)? = null;
        errdefer { if (*o := outside) o.deinit(); }

        for (spelled of spellings.items) {
            let on_disk = _.find_entry_point_in_dir(root, spelled.items)? ?? continue;
            let on_disk_key = _.key_of(on_disk.items)?;
            let held = false;
            for (cf of code.compiled_files) {
                let ck = _.key_of(code.file_name(cf))?;
                const eq = std.mem.eql(u8, ck.items, on_disk_key.items);
                ck.deinit();
                if (eq) { held = true; break; }
            }
            on_disk_key.deinit();
            if (!_.lies_in_root(on_disk.items)? && !held) {
                if (outside == null) outside = on_disk else on_disk.deinit();
                continue;
            }
            let exec_root = spell_root_of_executable(_.allocator, _.options.paths)?; defer exec_root.deinit();
            const levels = count_folders(_.options.paths.root_directory);
            let written_opt: std.array_list.Managed(u8)? = null;
            if (!names_directory(text)) {
                written_opt = if (std.mem.eql(u8, spelled.items, text))
                    join_below_root(_.allocator, exec_root.items, levels, text)?
                else
                    name_from_working_directory(_.allocator, text)?;
            }
            if (*o := outside) o.deinit();
            return NamedFile{ path: on_disk, written_down_as: written_opt };
        }
        if (outside == null) {
            let cur = parent_directory(root);
            while (cur.len > 0) {
                let cand = inside_path(_.allocator, cur, text)?;
                const found_up = _.find_entry_point_in_dir(root, cand.items)?;
                cand.deinit();
                if (fu := found_up) { outside = fu; break; }
                const next = parent_directory(cur);
                if (next.len == cur.len) break;
                cur = next;
            }
        }
        if (out_path := outside) {
            let lo = NameLeftOut.init_copy(_.allocator, mention.because, out_path.items, mention.name.items, mention.written_in.items, mention.written_at)?;
            let drop_out = out_path; drop_out.deinit();
            _.found.names_left_out.append(lo)?;
        }
        return null;
    }

    fn answer(*_, question: Question): std.array_list.Managed(NamedFile)! {
        let out = std.array_list.Managed(NamedFile).init(_.allocator);
        errdefer { for (*nf of out.items) nf.~init(); out.deinit(); }
        switch (question.read_as) {
            .EntryPoint => {
                for (item of question.names.items) {
                    if (item.suffix == null) {
                        if (nf := _.find_file_written_as_entry_point(question.file_name.items, item.prefix.items)?) out.append(nf)?;
                    }
                }
                return out;
            }
            .PathWithoutExtension => {
                for (item of question.names.items) {
                    if (item.suffix == null) {
                        let scripts = _.find_scripts_named(question.file_name.items, item.prefix.items)?;
                        defer scripts.deinit();
                        for (sc of scripts.items) out.append(sc)?;
                    }
                }
                return out;
            }
            .Url => {
                if (question.names.items.len == 1 && question.names.items[0].suffix == null) {
                    const text = question.names.items[0].prefix.items;
                    const dir = _.host.directory_of(question.file_name.items);
                    let written = _.join_as_executable_does(dir, text)?;
                    if (p := _.find_entry_point_in_dir(dir, text)?) {
                        out.append(NamedFile{ path: p, written_down_as: written })?;
                    } else if (*w := written) w.deinit();
                }
                return out;
            }
            .PathFromOwnFolder => {
                const dir = _.host.directory_of(question.file_name.items);
                for (item of question.names.items) {
                    if (item.suffix == null) {
                        if (p := _.find_entry_point_in_dir(dir, item.prefix.items)?) {
                            out.append(NamedFile{ path: p, written_down_as: _.join_as_executable_does(dir, item.prefix.items)? })?;
                        }
                    }
                }
                return out;
            }
            .Import, .Require => {
                const dir = _.host.directory_of(question.file_name.items);
                for (item of question.names.items) {
                    if (item.suffix == null) {
                        if (p := _.find_entry_point_in_dir(dir, item.prefix.items)?) out.append(NamedFile{ path: p, written_down_as: null })?;
                    }
                }
                return out;
            }
        }
    }

    fn can_be_entry_point(path: []const u8, because: FoundBecause, starts_worker_by_whole_name: bool): bool {
        let fits = false;
        if (loader := loader_named_by_path(path)) {
            fits = is_script_loader(loader) || (gives_data_loader(loader) && !because.is_for_worker()) || (loader == LOADER_NAPI && because == .AddonOfPackage);
        } else {
            let base_start: usize = 0;
            if (slash_pos := std.mem.lastIndexOfScalar(u8, path, '/')) base_start = slash_pos + 1;
            const base_name = path[base_start..];
            fits = starts_worker_by_whole_name && std.mem.indexOfScalar(u8, base_name, '.') == null && _.host.is_code(path);
        }
        return fits && std.mem.startsWith(u8, path, "/") && !is_host_path(path) && !is_declaration_file_name(path);
    }

    fn write_down_names(*_, files: std.array_list.Managed(NamedFile), because: FoundBecause, starts_worker_by_whole_name: bool): std.array_list.Managed(std.array_list.Managed(u8))! {
        let owned_files = files; defer owned_files.deinit();
        let paths = std.array_list.Managed(std.array_list.Managed(u8)).init(_.allocator);
        errdefer { for (*p of paths.items) p.deinit(); paths.deinit(); }
        for (*file of owned_files.items) {
            if (pub_path := file.written_down_as) {
                if (_.can_be_entry_point(file.path.items, because, starts_worker_by_whole_name)) {
                    let sp = source_path_of(_.allocator, file.path.items)?; errdefer sp.deinit();
                    let pp = dup_bytes(_.allocator, pub_path.items)?; errdefer pp.deinit();
                    _.found.names_written.append(EntryPointPaths{ public_path: pp, source_path: sp })?;
                }
                let drop_w = pub_path; drop_w.deinit();
                file.written_down_as = null;
            }
            paths.append(file.path)?;
        }
        return paths;
    }

    fn may_get_contents_from_plugin(path: []const u8): bool { return _.host.is_plugin_source(path) || _.host.has_background_read(path); }

    fn find_name(path: []const u8, path_of_copy: ([]const u8)?, because: FoundBecause, starts_worker_by_whole_name: bool): (std.array_list.Managed(u8)?)! {
        if (!_.can_be_entry_point(path, because, starts_worker_by_whole_name)) return null;
        if (copy := path_of_copy) {
            const trimmed = if (std.mem.startsWith(u8, copy, _.options.paths.module_prefix)) copy[_.options.paths.module_prefix.len..] else copy;
            return dup_bytes(_.allocator, trimmed)?;
        }
        if (_.options.aot.runs_in_place) return dup_bytes(_.allocator, path)?;
        return compute_relative_path(_.allocator, _.options.paths.root_directory, path);
    }

    fn mention_code_of_workers(code: CodeSnapshot, levels: usize?, code_of_workers: CodeOfWorkers): std.array_list.Managed(Mention)! {
        let out = std.array_list.Managed(Mention).init(_.allocator);
        errdefer { for (*m of out.items) m.~init(); out.deinit(); }
        if (_.is_strict()) return out;
        for (url_atom of code_of_workers.urls.items) {
            const url = code.atoms.bytes(url_atom);
            if (!_.found.has_url_read(url, levels)) {
                out.append(Mention{ named: Named{ Url: NamedUrlSpec{ url: dup_bytes(_.allocator, url)?, levels: levels } }, because: .StartsWorker, started_at: null, named_by: null })?;
            }
        }
        for (tb of code_of_workers.texts.items) {
            const contents = code.atoms.bytes(tb.contents);
            if (!_.found.has_url_read(contents, levels)) {
                out.append(Mention{ named: Named{ Text: NamedTextSpec{ text: EntryText.init_copy(_.allocator, contents, contents, LOADER_JS)?, levels: levels } }, because: .StartsWorker, started_at: null, named_by: null })?;
            }
        }
        return out;
    }

    fn mention_code_that_holds_paths_above_root(code: CodeSnapshot, levels: usize): std.array_list.Managed(Mention)! {
        let of_levels = CodeOfWorkers.init(_.allocator); defer of_levels.~init();
        for (file of code.compiled_files) {
            const src = code.parsed_source_in(file) ?? continue;
            for (item of src.contents.code_by_levels_above_root) {
                if (item.levels == levels) {
                    if (!item.is_text) of_levels.urls.append(item.text)? else of_levels.texts.append(TextBehindObjectUrl{ contents: item.text, mime: item.kind })?;
                }
            }
        }
        return _.mention_code_of_workers(code, levels, of_levels);
    }

    fn settle_levels_above_root(*_, code: CodeSnapshot): SettleResult! {
        let res = SettleResult.init(_.allocator); errdefer res.~init();
        const settled = _.host.levels_above_root();
        const highest = _.host.highest_level_named();
        const named: usize = if (highest == 0) 0 else highest + 1;
        if (_.found.code_of_levels.items.len == 0 && settled == null && named == 0) return res;
        const counted = count_levels_above_root(code, _.options.paths);
        if (_.found.code_of_levels.items.len == 0 && settled == null && named <= counted) return res;
        const levels = @max(@max(counted, named), settled ?? 0);
        _.host.settle_levels_above_root(levels);

        let kept = std.array_list.Managed(CodeOfLevelEntry).init(_.allocator);
        let dropped_items = std.array_list.Managed(CodeOfLevelEntry).init(_.allocator);
        defer { for (*d of dropped_items.items) d.~init(); dropped_items.deinit(); }
        for (entry of _.found.code_of_levels.items) {
            if (entry.levels == levels) kept.append(entry)? else dropped_items.append(entry)?;
        }
        _.found.code_of_levels.deinit();
        _.found.code_of_levels = kept;

        if (dropped_items.items.len == 0) {
            let reach = ByteSet.init(_.allocator); defer reach.~init();
            for (cf of code.compiled_files) * = reach.insert(code.file_name(cf))?;
            for (prev of _.found.reach_in_front_of_drop.items) {
                if (!reach.contains(prev.items)) { * = _.noted_lost_files.insert(prev.items)?; break; }
            }
            for (*prev of _.found.reach_in_front_of_drop.items) prev.deinit();
            _.found.reach_in_front_of_drop.clearRetainingCapacity();
        } else {
            for (*prev of _.found.reach_in_front_of_drop.items) prev.deinit();
            _.found.reach_in_front_of_drop.clearRetainingCapacity();
            for (cf of code.compiled_files) {
                const fn_path = code.file_name(cf);
                if (_.host.levels_of_text(fn_path) == null) _.found.reach_in_front_of_drop.append(dup_bytes(_.allocator, fn_path)?)?;
            }
        }
        for (d of dropped_items.items) {
            * = _.found.texts_in_program.remove(d.name.items);
            res.dropped.append(dup_bytes(_.allocator, d.path.items)?)?;
        }
        let extra = _.mention_code_that_holds_paths_above_root(code, levels)?; defer extra.deinit();
        for (m of extra.items) res.mentions.append(m)?;
        return res;
    }

    fn collect_mentions(*_, code: CodeSnapshot): std.array_list.Managed(Mention)! {
        let mentions = std.array_list.Managed(Mention).init(_.allocator);
        errdefer { for (*m of mentions.items) m.~init(); mentions.deinit(); }

        let names_worker_constructor = false;
        let starts_out_of_sight = false;
        let embedded = std.array_list.Managed(FileId).init(_.allocator); defer embedded.deinit();
        let worker_files = std.array_list.Managed(FileId).init(_.allocator); defer worker_files.deinit();
        let worker_indices = std.array_list.Managed(usize).init(_.allocator); defer worker_indices.deinit();
        let sought = std.array_list.Managed(AtomBoolPair).init(_.allocator); defer sought.deinit();

        for (file of code.compiled_files) {
            if (!may_mention(code, file)) continue;
            const analysis = code.analysis(file);
            for (df of analysis.names_from_data_files) {
                let req_opt: bool? = null;
                for (site of analysis.import_sites) {
                    if (site.specifier_node == df.argument) {
                        if (site.kind == .Require || site.kind == .ImportMetaRequire) req_opt = true
                        else if (site.kind == .ImportCall) req_opt = false;
                        break;
                    }
                }
                const src_kind: NameSource = if (df.is_guess) .Guessed else .Written;
                const naming: Naming = if (df.is_guess) .GuessThatMayBeLeftOut else .Sure;
                let way_count: usize = 1;
                let ways: [2]bool? = [ req_opt, null ];
                if (req_opt == null && df.is_guess) { ways[0] = true; ways[1] = false; way_count = 2; }
                let wi: usize = 0;
                while (wi < way_count) : (wi += 1) {
                    const req = ways[wi];
                    const ra: ReadAs = if (r := req) (if (r) .Require else .Import) else .Import;
                    let q = Question.init_new(_.allocator, code.file_name(file), ra, src_kind)?; errdefer q.~init();
                    q.names.append(NameKnownInPart.init_exact(_.allocator, code.atoms.bytes(df.name))?)?;
                    const nb: NamingLoad? = if (r := req) NamingLoad{ file: file, written_in: file, requires: r, naming: naming } else null;
                    mentions.append(Mention{ named: Named{ ByName: q }, because: .NamedByData, started_at: null, named_by: nb })?;
                }
            }

            if (source := code.parsed_source_in(file)) {
                const c = source.contents;
                if (c.worker_constructor.is_named()) names_worker_constructor = true;
                if (c.starts_worker_out_of_sight || c.worker_constructor.is_handed_on()) starts_out_of_sight = true;
                if (source.loader == LOADER_FILE) embedded.append(file)?;
                let si: usize = 0;
                while (si < c.worker_starts.len) : (si += 1) { worker_files.append(file)?; worker_indices.append(si)?; }
                for (sq of c.names.sought_from_unknown_folders) {
                    let dup = false;
                    for (ex of sought.items) { if (ex.name == sq.name && ex.requires == sq.requires) { dup = true; break; } }
                    if (!dup) sought.append(sq)?;
                }
                for (arm of c.names.written_arms_of_unknown_names) {
                    let q = Question.init_new(_.allocator, code.file_name(file), if (arm.requires) .Require else .Import, .Written)?; errdefer q.~init();
                    q.names.append(NameKnownInPart.init_exact(_.allocator, code.atoms.bytes(arm.name))?)?;
                    mentions.append(Mention{ named: Named{ ByName: q }, because: .WrittenInArm, started_at: null, named_by: NamingLoad{ file: file, written_in: file, requires: arm.requires, naming: .Sure } })?;
                }
                for (ga of c.names.guessed_arms) {
                    let q = Question.init_new(_.allocator, code.file_name(file), .Require, .Guessed)?; errdefer q.~init();
                    q.names.append(NameKnownInPart.init_exact(_.allocator, code.atoms.bytes(ga.name))?)?;
                    mentions.append(Mention{ named: Named{ ByName: q }, because: .WrittenInArm, started_at: null, named_by: NamingLoad{ file: file, written_in: file, requires: true, naming: .GuessThatMayBeLeftOut } })?;
                }
                for (hn of c.names.names_for_held_require) {
                    let q = Question.init_new(_.allocator, code.file_name(file), .Require, .Written)?; errdefer q.~init();
                    q.names.append(NameKnownInPart.init_exact(_.allocator, code.atoms.bytes(hn))?)?;
                    mentions.append(Mention{ named: Named{ ByName: q }, because: .WrittenInArm, started_at: null, named_by: NamingLoad{ file: file, written_in: file, requires: true, naming: .Guess } })?;
                }
                for (fl of c.names.followed_names) {
                    let q = Question.init_new(_.allocator, code.file_name(file), if (fl.requires) .Require else .Import, .Computed)?; errdefer q.~init();
                    q.names.append(NameKnownInPart.init_exact(_.allocator, code.atoms.bytes(fl.name))?)?;
                    mentions.append(Mention{ named: Named{ ByName: q }, because: .WrittenInArm, started_at: null, named_by: NamingLoad{ file: file, written_in: file, requires: fl.requires, naming: .Guess } })?;
                }
            }
        }

        if (sought.items.len > 0) {
            let folders = ByteSet.init(_.allocator); defer folders.~init();
            for (cf of code.compiled_files) {
                const fn_path = code.file_name(cf);
                if (!folders.insert(parent_directory(fn_path))?) continue;
                for (sq of sought.items) {
                    let q = Question.init_new(_.allocator, fn_path, if (sq.requires) .Require else .Import, .Written)?; errdefer q.~init();
                    q.names.append(NameKnownInPart.init_exact(_.allocator, code.atoms.bytes(sq.name))?)?;
                    mentions.append(Mention{ named: Named{ ByName: q }, because: .PassedForParameter, started_at: null, named_by: null })?;
                }
            }
        }

        let wi: usize = 0;
        while (wi < worker_files.items.len) : (wi += 1) {
            const wf = worker_files.items[wi];
            const widx = worker_indices.items[wi];
            const src = code.parsed_source_in(wf) ?? continue;
            if (widx >= src.contents.worker_starts.len) continue;
            const st = src.contents.worker_starts[widx];
            if (st.place.is_forked_process()) {
                if (_.forks_run_program()) { if (men := mention_of_start(_.allocator, code, wf, st)?) mentions.append(men)?; }
            } else if (names_worker_constructor && (!st.place.is_elsewhere() || starts_out_of_sight)) {
                if (men := mention_of_start(_.allocator, code, wf, st)?) mentions.append(men)?;
            }
        }

        if (names_worker_constructor && starts_out_of_sight) {
            for (copy of embedded.items) {
                if (nm := describe_embedded_file(_.allocator, code, copy)?) {
                    mentions.append(Mention{ named: nm, because: .MayStartWorker, started_at: null, named_by: null })?;
                }
            }
        }
        if (!_.is_strict()) {
            for (url of _.host.data_urls) {
                mentions.append(Mention{ named: Named{ Url: NamedUrlSpec{ url: dup_bytes(_.allocator, url)?, levels: null } }, because: .NamedByData, started_at: null, named_by: null })?;
            }
        }
        if (!_.options.load.runs_tests()) {
            let addons = _.list_addons_of_packages(code)?; defer addons.deinit();
            for (addon of addons.items) {
                mentions.append(Mention{ named: Named{ File: NamedFileSpec{ path: addon, path_of_copy: null } }, because: .AddonOfPackage, started_at: null, named_by: null })?;
            }
        }

        let filtered = std.array_list.Managed(Mention).init(_.allocator);
        errdefer { for (*m of filtered.items) m.~init(); filtered.deinit(); }
        for (*men of mentions.items) {
            let keep = true;
            switch (men.named) { .ByName q => { if (_.found.has_asked(q)) keep = false; } else => {} }
            if (keep) filtered.append(men.*)? else men.~init();
        }
        mentions.deinit();
        return filtered;
    }

    pub fn find(*_, code: CodeSnapshot): EntryPointsFound! {
        let mentions = _.collect_mentions(code)?;
        if (code.is_only_asked_whether_more_is_named()) {
            defer { for (*m of mentions.items) m.~init(); mentions.deinit(); }
            let res = EntryPointsFound.init(_.allocator);
            let known = ByteSet.init(_.allocator); defer known.~init();
            for (ep of _.found.entry_points.items) * = known.insert(ep.key.items)?;
            for (ef of code.entry_points) { let k = _.key_of(code.file_name(ef))?; * = known.insert(k.items)?; k.deinit(); }
            let lies_above = false;
            if (lv := _.host.levels_above_root()) lies_above = count_levels_above_root(code, _.options.paths) > lv;
            let reaches_beyond = false;
            for (gf of code.files_that_guesses_alone_bring) {
                if (src := code.parsed_source_in(gf)) {
                    if (!names_only_what_reaches_no_file(code, gf, src.builtins)) { reaches_beyond = true; break; }
                }
            }
            let any_new = false;
            for (m of mentions.items) {
                switch (m.named) {
                    .ByName => { any_new = true; break; }
                    .File f => {
                        let k = _.key_of(f.path.items)?;
                        const is_new = _.found.merely_guessed.contains(k.items) || !known.contains(k.items);
                        k.deinit();
                        if (is_new) { any_new = true; break; }
                    }
                    .Url u => { if (!_.found.texts_in_program.contains(u.url.items)) { any_new = true; break; } }
                    .Text t => { if (!_.found.texts_in_program.contains(t.text.name.items)) { any_new = true; break; } }
                }
            }
            res.is_more_named = lies_above || reaches_beyond || any_new;
            return res;
        }
        if (!_.options.aot.runs_in_place) {
            const deepest = count_folders(_.options.paths.root_directory) + 2;
            let held = _.mention_code_that_holds_paths_above_root(code, deepest)?; defer held.deinit();
            for (hm of held.items) mentions.append(hm)?;
        }
        let followed = _.follow(code, mentions)?;
        if (followed.paths.items.len == 0) {
            let settled = _.settle_levels_above_root(code)?;
            let code_of_workers = _.follow(code, settled.mentions)?;
            for (*d of followed.dropped.items) d.deinit();
            followed.dropped.deinit(); followed.dropped = settled.dropped;
            followed.paths.deinit(); followed.paths = code_of_workers.paths;
            for (nb of code_of_workers.named_by.items) followed.named_by.append(nb)?;
            code_of_workers.named_by.deinit();
            for (*cd of code_of_workers.dropped.items) cd.deinit();
            code_of_workers.dropped.deinit();
        }
        return followed;
    }

    fn follow(*_, code: CodeSnapshot, mentions_in: std.array_list.Managed(Mention)): EntryPointsFound! {
        let mentions = mentions_in; defer mentions.deinit();
        let res = EntryPointsFound.init(_.allocator);
        if (mentions.items.len == 0) return res;
        errdefer res.~init();

        let known = ByteSet.init(_.allocator); defer known.~init();
        for (ef of code.entry_points) { let k = _.key_of(code.file_name(ef))?; * = known.insert(k.items)?; k.deinit(); }
        for (ep of _.found.entry_points.items) * = known.insert(ep.key.items)?;

        let further = std.array_list.Managed(FurtherEntryPoint).init(_.allocator);
        errdefer { for (*f of further.items) f.~init(); further.deinit(); }

        for (*men of mentions.items) {
            const because = men.because;
            const named_by = men.named_by;
            let keys_of_answer = std.array_list.Managed(std.array_list.Managed(u8)).init(_.allocator);
            errdefer { for (*k of keys_of_answer.items) k.deinit(); keys_of_answer.deinit(); }
            let starts_worker_by_whole_name = false;
            let is_pattern = false;
            let question_opt: Question? = null;
            let path_of_copy_opt: std.array_list.Managed(u8)? = null;
            let paths = std.array_list.Managed(std.array_list.Managed(u8)).init(_.allocator);
            defer {
                for (*p of paths.items) p.deinit(); paths.deinit();
                if (*poc := path_of_copy_opt) poc.deinit();
                if (*sa := men.started_at) sa.~init();
            }

            let skip_rest = false;
            switch (men.named) {
                .ByName *q => {
                    if (_.found.has_asked(q.*)) { q.~init(); skip_rest = true; } else {
                        const stays_in_root = q.source == .WrittenElsewhere && q.read_as == .EntryPoint && !_.options.aot.runs_in_place;
                        let files = std.array_list.Managed(NamedFile).init(_.allocator);
                        if (stays_in_root) {
                            const written_at: u32 = if (sa := men.started_at) sa.at else 0;
                            for (nm of q.names.items) {
                                if (nm.suffix == null) {
                                    let lo = NameLeftOut.init_copy(_.allocator, .LiesOutsideRoot, "", nm.prefix.items, q.file_name.items, written_at)?;
                                    defer lo.~init();
                                    if (nf := _.find_file_in_root(code, lo)?) files.append(nf)?;
                                }
                            }
                        } else { files.deinit(); files = _.answer(q.*)?; }
                        if (_.options.load.runs_tests() && q.source == .WrittenElsewhere) {
                            let kept_files = std.array_list.Managed(NamedFile).init(_.allocator);
                            for (*nf of files.items) {
                                if (!_.is_published_by_own_package(nf.path.items, q.file_name.items)?) kept_files.append(nf.*)? else nf.~init();
                            }
                            files.deinit(); files = kept_files;
                        }
                        let all_whole = true;
                        let all_pattern = q.names.items.len > 0;
                        for (nm of q.names.items) { if (nm.suffix != null) all_whole = false else all_pattern = false; }
                        is_pattern = because.is_sure_start() && all_pattern;
                        starts_worker_by_whole_name = because.is_sure_start() && all_whole && q.source != .Guessed;
                        let wp = _.write_down_names(files, because, starts_worker_by_whole_name)?;
                        paths.deinit(); paths = wp;
                        question_opt = q.*;
                    }
                }
                .File *f => {
                    if (f.path_of_copy != null && _.may_get_contents_from_plugin(f.path.items)) { f.~init(); skip_rest = true; }
                    else { paths.append(f.path)?; path_of_copy_opt = f.path_of_copy; }
                }
                .Url *u => {
                    if (!_.found.texts_in_program.contains(u.url.items) && _.found.insert_url_read(u.url.items, u.levels)?) {
                        * = _.found.texts_in_program.insert(u.url.items)?;
                        let ep = FoundEntryPoint.init_new(_.allocator, u.url.items, u.url.items, because, men.started_at)?;
                        let key = _.key_of(u.url.items)?;
                        * = _.found.named_otherwise.insert(key.items)?;
                        res.named_by.append(NamedLoadPath{ path: dup_bytes(_.allocator, u.url.items)?, load: named_by })?;
                        further.append(FurtherEntryPoint{ key: key, path: dup_bytes(_.allocator, u.url.items)?, entry_point: ep })?;
                    }
                    u.~init(); skip_rest = true;
                }
                .Text *t => {
                    if (!_.found.texts_in_program.contains(t.text.name.items) && _.found.insert_url_read(t.text.name.items, t.levels)?) {
                        * = _.found.texts_in_program.insert(t.text.name.items)?;
                        let ep = FoundEntryPoint.init_new(_.allocator, t.text.name.items, t.text.name.items, because, men.started_at)?;
                        let key = _.key_of(t.text.name.items)?;
                        * = _.found.named_otherwise.insert(key.items)?;
                        res.named_by.append(NamedLoadPath{ path: dup_bytes(_.allocator, t.text.name.items)?, load: named_by })?;
                        further.append(FurtherEntryPoint{ key: key, path: dup_bytes(_.allocator, t.text.name.items)?, entry_point: ep })?;
                    }
                    t.~init(); skip_rest = true;
                }
            }

            if (skip_rest) { for (*k of keys_of_answer.items) k.deinit(); keys_of_answer.deinit(); continue; }

            for (p of paths.items) {
                let pk = _.key_of(p.items)?;
                if (!because.is_for_worker()) * = _.found.named_by_more_than_workers.insert(pk.items)?;
                if (because == .MayStartWorker) * = _.found.named_as_what_a_worker_may_start.insert(pk.items)?;
                if (is_pattern) * = _.found.matched_by_pattern.insert(pk.items)?
                else if (because != .MayStartWorker) * = _.found.named_for_more_than_a_worker_that_may_start.insert(pk.items)?;
                keys_of_answer.append(pk)?;

                if (known.contains(pk.items)) {
                    if (because.is_sure_start()) count_as_sure(_.found.entry_points.items, pk.items, because);
                    res.named_by.append(NamedLoadPath{ path: dup_bytes(_.allocator, p.items)?, load: named_by })?;
                    continue;
                }
                const copy_slice: ([]const u8)? = if (poc := path_of_copy_opt) poc.items else null;
                let name_buf = _.find_name(p.items, copy_slice, because, starts_worker_by_whole_name)? ?? continue;
                defer name_buf.deinit();
                let sp = source_path_of(_.allocator, p.items)?; defer sp.deinit();
                let ep = FoundEntryPoint.init_new(_.allocator, sp.items, name_buf.items, because, men.started_at)?;
                res.named_by.append(NamedLoadPath{ path: dup_bytes(_.allocator, p.items)?, load: named_by })?;
                let fkey = _.key_of(p.items)?;
                if (!known.contains(fkey.items)) {
                    further.append(FurtherEntryPoint{ key: fkey, path: dup_bytes(_.allocator, p.items)?, entry_point: ep })?;
                } else { fkey.deinit(); ep.~init(); }
            }

            if (!because.is_for_worker() || men.started_at == null) {
                for (k of keys_of_answer.items) * = _.found.named_otherwise.insert(k.items)?;
            }
            if (q := question_opt) {
                if (named_by != null) {
                    if (pkg_name := q.name_of_package()) {
                        let asked_in = _.key_of(q.file_name.items)?;
                        let any_outside = false;
                        for (k of keys_of_answer.items) {
                            if (!lies_where_name_is_looked_for(_.allocator, asked_in.items, pkg_name, k.items)?) { any_outside = true; break; }
                        }
                        if (any_outside) {
                            let na = NameAsked.init_new(_.allocator, asked_in.items, pkg_name, if (q.read_as == .Require) .Require else .Import)?;
                            for (k of keys_of_answer.items) na.keys_of_answer.append(dup_bytes(_.allocator, k.items)?)?;
                            _.found.names_asked.append(na)?;
                        }
                        asked_in.deinit();
                    }
                }
                _.found.asked.append(AskedEntry{ question: q, answers: keys_of_answer })?;
            } else { for (*k of keys_of_answer.items) k.deinit(); keys_of_answer.deinit(); }
        }

        const guessed_before = _.found.merely_guessed.len();
        for (f of further.items) * = _.found.merely_guessed.insert(f.key.items)?;
        for (nb of res.named_by.items) {
            const may_leave = if (ld := nb.load) ld.may_be_left_out() else false;
            if (!may_leave) { let k = _.key_of(nb.path.items)?; * = _.found.merely_guessed.remove(k.items); k.deinit(); }
        }
        if (further.items.len == 0 && _.found.merely_guessed.len() == guessed_before) {
            _.note_files_that_worker_may_start()?;
            further.deinit();
            return res;
        }
        for (f of further.items) {
            if (f.entry_point.because == .StartsProcess || f.entry_point.because == .MayStartWorker || _.found.matched_by_pattern.contains(f.key.items)) {
                _.held_failed_loads = true; break;
            }
        }
        let seen_keys = ByteSet.init(_.allocator); defer seen_keys.~init();
        for (*f of further.items) {
            if (seen_keys.insert(f.key.items)?) {
                res.paths.append(f.path)?;
                _.found.entry_points.append(KeyedEntryPoint{ key: f.key, entry_point: f.entry_point })?;
            } else f.~init();
        }
        further.deinit();
        _.note_files_that_worker_may_start()?;
        return res;
    }

    pub fn take_excluded_names(*_): std.array_list.Managed(NameLeftOut)! {
        let out = std.array_list.Managed(NameLeftOut).init(_.allocator);
        errdefer { for (*n of out.items) n.~init(); out.deinit(); }
        for (*item of _.found.names_left_out.items) {
            let dup = false;
            for (kept of out.items) {
                if (kept.because == item.because && std.mem.eql(u8, kept.leads_to.items, item.leads_to.items)) { dup = true; break; }
            }
            if (!dup) out.append(item.*)? else item.~init();
        }
        _.found.names_left_out.clearRetainingCapacity();
        return out;
    }

    pub fn take_names_written(*_): std.array_list.Managed(EntryPointPaths) {
        let out = _.found.names_written;
        _.found.names_written = std.array_list.Managed(EntryPointPaths).init(_.allocator);
        return out;
    }

    pub fn finish(*_, code: CodeSnapshot, written_count: usize): FinishResult! {
        let res = FinishResult.init(_.allocator); errdefer res.~init();
        let keys = std.array_list.Managed(std.array_list.Managed(u8)).init(_.allocator);
        defer { for (*k of keys.items) k.deinit(); keys.deinit(); }
        if (written_count < code.entry_points.len) {
            let idx = written_count;
            while (idx < code.entry_points.len) : (idx += 1) keys.append(_.key_of(code.file_name(code.entry_points[idx]))?)?;
        }
        for (k of keys.items) {
            let found_ep: FoundEntryPoint? = null;
            for (told of _.found.entry_points.items) {
                if (std.mem.eql(u8, told.key.items, k.items)) { found_ep = FoundEntryPoint.clone_from(_.allocator, told.entry_point)?; break; }
            }
            if (ep := found_ep) res.entry_points.append(ep)?
            else res.entry_points.append(FoundEntryPoint.init_new(_.allocator, k.items, k.items, .NamedByData, null)?)?;
        }
        _.list_starts(code, keys.items, res.entry_points.items)?;
        let i: usize = 0;
        while (i < keys.items.len && i < res.entry_points.items.len) : (i += 1) {
            const key = keys.items[i].items;
            const is_sure = _.found.named_for_more_than_a_worker_that_may_start.contains(key);
            res.entry_points.items[i].is_guess = res.entry_points.items[i].because == .MayStartWorker && !is_sure;
            res.entry_points.items[i].only_matches_pattern = !is_sure && _.found.matched_by_pattern.contains(key);
        }
        let fw = _.list_followed_workers(code)?; res.followed_workers.deinit(); res.followed_workers = fw;
        let nl = _.list_names_of_loads(code)?; res.names_of_loads.deinit(); res.names_of_loads = nl;
        return res;
    }

    fn list_names_of_loads(*_, code: CodeSnapshot): std.array_list.Managed(NameOfLoad)! {
        let out = std.array_list.Managed(NameOfLoad).init(_.allocator);
        errdefer { for (*n of out.items) n.~init(); out.deinit(); }
        if (_.found.names_asked.items.len == 0) return out;
        for (asked of _.found.names_asked.items) {
            let asked_in_opt: FileId? = null;
            for (cf of code.compiled_files) {
                let ck = _.key_of(code.file_name(cf))?;
                const eq = std.mem.eql(u8, ck.items, asked.file_name.items);
                ck.deinit();
                if (eq) { asked_in_opt = cf; break; }
            }
            const asked_in = asked_in_opt ?? continue;
            let leads_to_opt: FileId? = null;
            for (ans_key of asked.keys_of_answer.items) {
                for (cf of code.compiled_files) {
                    let ck = _.key_of(code.file_name(cf))?;
                    const eq = std.mem.eql(u8, ck.items, ans_key.items);
                    ck.deinit();
                    if (eq) { leads_to_opt = cf; break; }
                }
                if (leads_to_opt != null) break;
            }
            if (leads_to := leads_to_opt) out.append(NameOfLoad.init_copy(_.allocator, asked_in, asked.name.items, asked.kind, leads_to)?)?;
        }
        return out;
    }

    fn list_followed_workers(*_, code: CodeSnapshot): std.array_list.Managed(FileExprPair)! {
        let begun = ByteSet.init(_.allocator); defer begun.~init();
        for (ef of code.entry_points) { let k = _.key_of(code.file_name(ef))?; * = begun.insert(k.items)?; k.deinit(); }
        let workers = std.array_list.Managed(FileExprPair).init(_.allocator); errdefer workers.deinit();
        let stores_path = false;
        for (cf of code.compiled_files) {
            if (src := code.parsed_source_in(cf)) { if (src.contents.stores_path_of_parameter) { stores_path = true; break; } }
        }
        for (file of code.compiled_files) {
            const src = code.parsed_source_in(file) ?? continue;
            const m = code.find_module(file) ?? continue;
            const loses_paths = stores_path && m.bound.import_meta_may_be_modified;
            for (start of src.contents.worker_starts) {
                const is_on_trust: bool = switch (start.place) { .Constructor trust => trust, else => continue };
                const is_own_file = switch (start.form) { .OwnFile => true, else => false };
                if ((!is_own_file && has_unknown_alternative(code, file, start.name)) || (is_on_trust && loses_paths)) continue;
                if (men := mention_of_start(_.allocator, code, file, start)?) {
                    let owned_men = move men;
                    let matched = false;
                    switch (owned_men.named) {
                        .ByName q => {
                            if (idx := _.found.get_asked_index(q)) {
                                for (k of _.found.asked.items[idx].answers.items) { if (begun.contains(k.items)) { matched = true; break; } }
                            }
                        }
                        .File f => { let fk = _.key_of(f.path.items)?; matched = begun.contains(fk.items); fk.deinit(); }
                        .Url, .Text => {},
                    }
                    owned_men.~init();
                    if (matched) workers.append(FileExprPair{ file: file, expr: start.at })?;
                }
            }
            for (at of src.contents.known_code_workers) workers.append(FileExprPair{ file: file, expr: at })?;
        }
        return workers;
    }

    fn list_starts(*_, code: CodeSnapshot, keys: []const std.array_list.Managed(u8), entry_points: []FoundEntryPoint): void! {
        let starts_out_of_sight = false;
        for (cf of code.compiled_files) {
            if (src := code.parsed_source_in(cf)) {
                if (src.contents.starts_worker_out_of_sight || src.contents.worker_constructor.is_handed_on()) { starts_out_of_sight = true; break; }
            }
        }
        for (file of code.compiled_files) {
            const src_opt = code.parsed_source_in(file);
            if (src_opt == null) {
                for (*ep of entry_points) ep.starts.clearRetainingCapacity();
                return;
            }
            const src = src_opt.?;
            for (start of src.contents.worker_starts) {
                const is_asked: bool = switch (start.place) {
                    .Constructor => true, .Preload => false,
                    .ForkedProcess => _.forks_run_program(), .Elsewhere => starts_out_of_sight,
                };
                if (!is_asked) continue;
                if (men := mention_of_start(_.allocator, code, file, start)?) {
                    let owned_men = move men; defer owned_men.~init();
                    switch (owned_men.named) {
                        .ByName q => {
                            const idx_opt = _.found.get_asked_index(q);
                            if (idx_opt == null) {
                                for (*ep of entry_points) ep.starts.clearRetainingCapacity();
                                return;
                            }
                            const idx = idx_opt.?;
                            for (ans_key of _.found.asked.items[idx].answers.items) {
                                let ki: usize = 0;
                                while (ki < keys.len && ki < entry_points.len) : (ki += 1) {
                                    if (std.mem.eql(u8, keys[ki].items, ans_key.items)) {
                                        const st = &entry_points[ki].starts;
                                        if (st.items.len == 0 || st.items[st.items.len - 1].file != file || st.items[st.items.len - 1].expr != start.at) {
                                            entry_points[ki].starts.append(FileExprPair{ file: file, expr: start.at })?;
                                        }
                                    }
                                }
                            }
                        }
                        .File f => {
                            let own_key = _.key_of(f.path.items)?; defer own_key.deinit();
                            let ki: usize = 0;
                            while (ki < keys.len && ki < entry_points.len) : (ki += 1) {
                                if (std.mem.eql(u8, keys[ki].items, own_key.items)) {
                                    const st = &entry_points[ki].starts;
                                    if (st.items.len == 0 || st.items[st.items.len - 1].file != file || st.items[st.items.len - 1].expr != start.at) {
                                        entry_points[ki].starts.append(FileExprPair{ file: file, expr: start.at })?;
                                    }
                                }
                            }
                        }
                        .Url, .Text => {},
                    }
                }
            }
        }
        let i: usize = 0;
        while (i < keys.len && i < entry_points.len) : (i += 1) {
            const key = keys[i].items;
            const waits_though_held = entry_points[i].because.is_for_worker() &&
                _.found.named_as_what_a_worker_may_start.contains(key) &&
                is_in_node_modules(entry_points[i].source_path.items) &&
                !_.found.named_by_more_than_workers.contains(key);
            if (waits_though_held) entry_points[i].because = .MayStartWorker;
            const is_named_otherwise = _.found.named_otherwise.contains(key) && !waits_though_held;
            if (!entry_points[i].because.is_for_worker() || is_named_otherwise) entry_points[i].starts.clearRetainingCapacity();
        }
    }
}
