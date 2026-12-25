// Source: bun-v1.5.0 src/aot/load/contents.rs | Eco: decouple

pub type FileId = u32; pub type ExprId = u32; pub type CallId = u32; pub type FnId = u32;
pub type StmtId = u32; pub type PatId = u32; pub type VarId = u32; pub type SymbolId = u32;
pub type Atom = u32; pub type BuiltinId = u32; pub type Loader = u8; pub type Platforms = u32;

pub const EXPR_NONE: ExprId = 0xFFFF_FFFF; pub const BUILTIN_COUNT: u32 = 512;
pub const BUILTIN_GLOBAL_THIS: BuiltinId = 1; pub const BUILTIN_FUNCTION: BuiltinId = 2;
pub const BUILTIN_OBJECT_GET_PROTOTYPE_OF: BuiltinId = 3; pub const BUILTIN_OBJECT_SET_PROTOTYPE_OF: BuiltinId = 4;
pub const BUILTIN_PROCESS: BuiltinId = 5; pub const LOADER_FILE: Loader = 6;
pub const LOADER_NAPI: Loader = 12; pub const FN_FLAG_HAS_DIRECT_EVAL: u32 = 1 << 0;
pub const BUILTIN_FLAG_IS_GLOBAL_OBJECT: u32 = 1 << 0;
pub const BUILTIN_FLAG_REQUIRES_HOLDER_AS_THIS: u32 = 1 << 1; pub const FILES_LOOKED_AT_IN_A_RUN: usize = 64;
const MOST_DECLARATIONS_FOLLOWED: u32 = 8;

pub enum Mutability: u8 { AlwaysLocked, ConstantUnlessWritten, ChangesOnItsOwn }
pub enum BuiltinScope: u8 { Realm, Global, Module }
pub enum BuiltinKind: u8 { Function, Object, Prototype, Value }
pub enum FnKind: u8 { Decl, Expr, Arrow }
pub enum HostLoaderKind: u8 { None, LoaderFile, LoaderNapi, LoaderOther }
pub enum WhoseFile: u8 { OfProduct, OfTest, OfHelper }

pub struct BuiltinEntry {
    mutability: Mutability = .ConstantUnlessWritten, scope: BuiltinScope = .Realm,
    kind: BuiltinKind = .Value, holder: BuiltinId? = null, canonical: BuiltinId = 0,
    flags: u32 = 0, members: []const BuiltinId = "",
}

pub struct BuiltinTable {
    entries: []const BuiltinEntry,
    fn entry(id: BuiltinId): BuiltinEntry { const idx: usize = id; return if (idx < _.entries.len) _.entries[idx] else BuiltinEntry{ canonical: id }; }
    fn has_flag(id: BuiltinId, flag: u32): bool { return (_.entry(id).flags & flag) != 0; }
    fn canonical_id(id: BuiltinId): BuiltinId { const e = _.entry(id); return if (e.canonical != 0) e.canonical else id; }
    fn members(id: BuiltinId): []const BuiltinId { return _.entry(id).members; }
}

pub struct Sym { file: FileId, id: SymbolId }
pub struct NodeData { start: u32 = 0, end: u32 = 0 }
pub struct FileExprPair { file: FileId, expr: ExprId }
pub struct BuiltinAtomPair { builtin: BuiltinId, name: Atom }
pub struct AtomOptAtom { first: Atom, second: Atom? }
pub struct CodeByLevelsEntry { levels: usize, name: Atom, inner: Atom?, has_outer: bool }
pub struct NamedLoads { loads_by_unknown_name: bool = false, loads_by_unknown_path: bool = false }
pub struct WorkerStart { at: ExprId = 0, name: Atom = 0 }
pub struct FoundEntryPoint { file: FileId = 0, reason: u8 = 0 }

/// Each is more than the one before.
pub enum WorkerConstructorUse: u8 {
    None,
    Named,
    HandedOn,
    fn is_named(): bool { return _ != .None; }
    fn is_handed_on(): bool { return _ == .HandedOn; }
    fn rank(): u8 {
        switch (_) {
            .None => return 0,
            .Named => return 1,
            .HandedOn => return 2,
        }
    }
    fn raise_to(*_, seen: WorkerConstructorUse) {
        if (seen.rank() > _.rank()) { _.* = seen; }
    }
}

pub struct NodeWorkerOutOfSight {
    at: NodeData, is_told_to_evaluate: bool,
}

pub struct FileContents {
    names: NamedLoads, worker_starts: std.array_list.Managed(WorkerStart),
    urls_with_code: std.array_list.Managed(Atom), folders_of_templates: std.array_list.Managed(Atom),
    texts_behind_object_urls: std.array_list.Managed(AtomOptAtom),
    code_by_levels_above_root: std.array_list.Managed(CodeByLevelsEntry), worker_constructor: WorkerConstructorUse,
    starts_worker_out_of_sight: bool, node_workers_out_of_sight: std.array_list.Managed(NodeWorkerOutOfSight),
    named_node_workers: std.array_list.Managed(ExprId), known_code_workers: std.array_list.Managed(ExprId),
    stores_path_of_parameter: bool,
    static fn init(allocator: std.mem.Allocator): FileContents {
        return FileContents{
            names: NamedLoads{},
            worker_starts: std.array_list.Managed(WorkerStart).init(allocator),
            urls_with_code: std.array_list.Managed(Atom).init(allocator),
            folders_of_templates: std.array_list.Managed(Atom).init(allocator),
            texts_behind_object_urls: std.array_list.Managed(AtomOptAtom).init(allocator),
            code_by_levels_above_root: std.array_list.Managed(CodeByLevelsEntry).init(allocator),
            worker_constructor: .None, starts_worker_out_of_sight: false,
            node_workers_out_of_sight: std.array_list.Managed(NodeWorkerOutOfSight).init(allocator),
            named_node_workers: std.array_list.Managed(ExprId).init(allocator),
            known_code_workers: std.array_list.Managed(ExprId).init(allocator), stores_path_of_parameter: false,
        };
    }
    ~init() {
        _.worker_starts.deinit(); _.urls_with_code.deinit();
        _.folders_of_templates.deinit(); _.texts_behind_object_urls.deinit();
        _.code_by_levels_above_root.deinit(); _.node_workers_out_of_sight.deinit();
        _.named_node_workers.deinit(); _.known_code_workers.deinit();
    }
}

pub struct FixedBuiltins {
    is_fixed: std.array_list.Managed(std.atomic.Value(bool)),
    static fn init(allocator: std.mem.Allocator): FixedBuiltins! {
        let flags = std.array_list.Managed(std.atomic.Value(bool)).init(allocator);
        errdefer flags.deinit();
        let i: u32 = 0;
        while (i < BUILTIN_COUNT) : (i += 1) { flags.append(std.atomic.Value(bool).init(false))?; }
        return FixedBuiltins{ is_fixed: flags };
    }
    fn note(member: BuiltinId) {
        const idx: usize = member;
        if (idx < _.is_fixed.items.len) { _.is_fixed.items[idx].store(true, .monotonic); }
    }
    fn list(allocator: std.mem.Allocator): std.array_list.Managed(BuiltinId)! {
        let out = std.array_list.Managed(BuiltinId).init(allocator);
        errdefer out.deinit();
        let i: u32 = 0;
        while (i < BUILTIN_COUNT) : (i += 1) {
            const idx: usize = i;
            if (idx < _.is_fixed.items.len && _.is_fixed.items[idx].load(.monotonic)) { out.append(i)?; }
        }
        return out;
    }
    ~init() { _.is_fixed.deinit(); }
}

pub struct RunLoads {
    every_file: bool = false,
    fn is_every_file(): bool { return _.every_file; }
}

pub struct RunContents {
    names_added: std.array_list.Managed(BuiltinAtomPair),
    members_written_as_reads: std.array_list.Managed(BuiltinId), mocks_any_module: bool,
    loader_functions_answer_requires: bool, loads: RunLoads,
    static fn init(allocator: std.mem.Allocator): RunContents {
        return RunContents{
            names_added: std.array_list.Managed(BuiltinAtomPair).init(allocator),
            members_written_as_reads: std.array_list.Managed(BuiltinId).init(allocator), mocks_any_module: false,
            loader_functions_answer_requires: false,
            loads: RunLoads{},
        };
    }
    ~init() { _.names_added.deinit(); _.members_written_as_reads.deinit(); }
}

pub struct ProgramContents {
    found_entry_points: std.array_list.Managed(FoundEntryPoint),
    /// The constructions whose files or code the program holds.
    followed_workers: std.array_list.Managed(FileExprPair), replaced_builtins: std.array_list.Managed(u32),
    fixed_builtins: FixedBuiltins, names_added_to_builtins: std.array_list.Managed(BuiltinAtomPair),
    mocks_any_module: bool, stores_loader_functions: bool,
    process_reaches_code_on_its_prototypes: bool, inspects_prototype_chain_of_process: bool,
    method_that_hands_out_global_object_may_come_out: bool, any_module_loads_again: bool,
    loads_by_unknown_name: bool, loads_by_unknown_path: bool,
    loads_code_on_disk_by_unknown_path: bool, embeds_addon_as_file: bool,
    worker_constructor: WorkerConstructorUse, starts_worker_out_of_sight: bool,
    run: RunContents, any_file_may_become_main_module: bool,
    fn can_replace_builtins(): bool {
        return _.replaced_builtins.items.len > 0 || _.names_added_to_builtins.items.len > 0;
    }
    fn can_replace_builtin_functions(): bool { return _.replaced_builtins.items.len > 0; }
    fn can_replace_prototype_functions(): bool {
        const listed_where_any_global_may_be_replaced: BuiltinId = BUILTIN_FUNCTION;
        const places: [4]BuiltinId = [
            BUILTIN_OBJECT_GET_PROTOTYPE_OF,
            BUILTIN_OBJECT_SET_PROTOTYPE_OF,
            BUILTIN_PROCESS,
            listed_where_any_global_may_be_replaced,
        ];
        for (place of places) {
            if (binary_search_u32(_.replaced_builtins.items, place)) { return true; }
        }
        return false;
    }
    fn is_followed_worker(file: FileId, at: ExprId): bool {
        for (pair of _.followed_workers.items) { if (pair.file == file && pair.expr == at) return true; }
        return false;
    }
    ~init() {
        _.found_entry_points.deinit(); _.followed_workers.deinit(); _.replaced_builtins.deinit();
        _.fixed_builtins.~init(); _.names_added_to_builtins.deinit();
        _.run.~init();
    }
}

pub struct LoadOptions {
    runs_tests_flag: bool = false, replaced_builtins: []const u32 = "",
    fn runs_tests(): bool { return _.runs_tests_flag; }
}
pub struct AotOptions { checks_only: bool = false, loads_code_from_disk: bool = false }
pub struct Options {
    load: LoadOptions = LoadOptions{}, aot: AotOptions = AotOptions{}, can_load_at_runtime: bool = false,
    fn can_load_code_at_run_time(): bool { return _.can_load_at_runtime; }
}
pub struct BuiltinNames { process_keys: []const Atom = "" }
pub struct InParallel { threads: u32 = 1 }
pub union(enum) ImportSiteKind { MockModule: ExprId, Other: void }
pub union(enum) ImportSpecifier { Constant: Atom, Dynamic: void }
pub struct ImportSite { kind: ImportSiteKind, specifier_alternatives: []const ImportSpecifier }
pub struct DecisionsView {
    dead_exprs: []const ExprId,
    fn is_dead_expr(expr: ExprId): bool { for (d of _.dead_exprs) { if (d == expr) return true; } return false; }
}
pub struct FileAnalysis {
    import_sites: []const ImportSite, decisions: DecisionsView, jsx_takes_this_flag: bool = false,
    fn jsx_takes_this(): bool { return _.jsx_takes_this_flag; }
}
pub struct CompiledFile { loader: Loader = 0, analysis: FileAnalysis }
pub union(enum) Binding { Symbol: SymbolId, Arguments: u32, CommonJs: u32, Free: void }
pub union(enum) Decl { Fn: FnId, Var: PatId, ExportExpr: StmtId, Other: void }
pub union(enum) PatParent { Var: VarId, Other: void }
pub union(enum) StmtKind { ExportDefault: ExprId, Other: void }
pub struct MemberExpr { object: ExprId, name: Atom? }
pub struct CallExpr { args: []const ExprId }
pub struct VarDecl { init_expr: ExprId = EXPR_NONE }
pub union(enum) ExprKind {
    Fn: FnId, Ident: Atom, Call: CallId, Class: u32, Member: MemberExpr, TypeAssertion: ExprId, Other: void,
}

pub struct HirView {
    exprs: []const ExprKind, calls: []const CallExpr, vars: []const VarDecl,
    stmts: []const StmtKind, fn_kinds: []const FnKind, fn_evaluates_own_this: []const bool,
    fn skip_type_assertions(expr: ExprId): ExprId {
        let cur = expr; let guard: u32 = 0;
        while (guard < 64) : (guard += 1) {
            const idx: usize = cur;
            if (idx >= _.exprs.len) return cur;
            switch (_.exprs[idx]) {
                .TypeAssertion inner => { cur = inner; },
                else => return cur,
            }
        }
        return cur;
    }
    fn member_key(expr: ExprId): MemberExpr? {
        const idx: usize = expr;
        if (idx >= _.exprs.len) return null;
        switch (_.exprs[idx]) {
            .Member m => return if (m.name != null) m else null,
            else => return null,
        }
    }
    fn runtime_function_kind(function: FnId): FnKind {
        const idx: usize = function;
        return if (idx < _.fn_kinds.len) _.fn_kinds[idx] else .Decl;
    }
    fn evaluates_own_this_for(function: FnId, jsx_takes_this: bool): bool {
        * = jsx_takes_this; const idx: usize = function;
        return if (idx < _.fn_evaluates_own_this.len) _.fn_evaluates_own_this[idx] else false;
    }
}

pub struct FnBoundInfo { contains_this: bool = false, flags: u32 = 0 }
pub struct SymbolBoundInfo { decls: []const Decl }
pub struct BoundView {
    expr_bindings: []const Binding, symbols: []const SymbolBoundInfo,
    pat_parent: []const PatParent, fns: []const FnBoundInfo,
    fn binding(expr: ExprId): Binding { const idx: usize = expr; return if (idx < _.expr_bindings.len) _.expr_bindings[idx] else .Free; }
    fn function_flags(function: FnId): u32 { const idx: usize = function; return if (idx < _.fns.len) _.fns[idx].flags else 0; }
}

pub struct TextsRunReplacements {
    replaced_members: []const BuiltinId = "", opened_holders: []const BuiltinId = "", names_added: []const BuiltinAtomPair = "",
}
pub struct SourceOfRun {
    in_texts_written: TextsRunReplacements = TextsRunReplacements{},
    in_texts_handed_on: TextsRunReplacements = TextsRunReplacements{},
}
pub struct ImportedReplacement { builtin: BuiltinId, value: ExprId }

pub struct BuiltinUseSummary {
    names_added: []const BuiltinAtomPair = "", replaced_members: []const BuiltinId = "",
    opened_holders: []const BuiltinId = "", stores_loader_functions_flag: bool = false,
    hands_mock_on_flag: bool = false, keys_taken_out_of_module_cache: []const Atom = "",
    loses_sight_of_module_cache_flag: bool = false, resets_modules_flag: bool = false,
    process_reaches_code_on_its_prototypes_flag: bool = false,
    inspects_prototype_chain_of_process_flag: bool = false,
    method_that_hands_out_global_object_may_come_out_flag: bool = false,
    can_come_by_hook_of_instanceof_flag: bool = false, hands_builtins_to_hooks_of_instanceof_flag: bool = false,
    names_asked_for_that_are_not_listed: []const BuiltinAtomPair = "",
    imported_replacements: []const ImportedReplacement = "", loads_unknown_modules_flag: bool = false,
    hands_on_loader_of_paths_flag: bool = false, exposed_replaced: []const BuiltinId = "",
    exposed_opened: []const BuiltinId = "", exposed_stores_loader: bool = false,
    tests_laid_replaced: []const BuiltinId = "", tests_laid_opened: []const BuiltinId = "",
    tests_laid_stores_loader: bool = false, hooks_of_instanceof_noted: bool = false,
    unlocked: bool = false,
    fn note_that_hooks_of_instanceof_may_exist(*_) { _.hooks_of_instanceof_noted = true; }
    fn unlock(*_, written: []const BuiltinId) { * = written; _.unlocked = true; }
}

pub struct ParsedSourceRecord {
    builtins: BuiltinUseSummary, contents: FileContents, of_run: SourceOfRun,
    resolves_loads_through_imported_loaders: bool = false, can_lay_native_process_key: bool = false,
}
pub struct ModuleMeta { file_name: []const u8 = "" }

pub struct FilesView {
    compiled_file_ids: []const FileId, compiled_files: []const CompiledFile?,
    hirs: []const HirView, bounds: []const BoundView, sources: []ParsedSourceRecord?,
    modules: []const ModuleMeta, atom_bytes: []const []const u8, table: BuiltinTable,
    fn compiled(file: FileId): CompiledFile? { const idx: usize = file; return if (idx < _.compiled_files.len) _.compiled_files[idx] else null; }
    fn hir(file: FileId): HirView { const idx: usize = file; return _.hirs[idx]; }
    fn bound(file: FileId): BoundView { const idx: usize = file; return _.bounds[idx]; }
    fn module_file_name(file: FileId): []const u8 { const idx: usize = file; return if (idx < _.modules.len) _.modules[idx].file_name else ""; }
    fn atom_text(atom: Atom): []const u8 { const idx: usize = atom; return if (idx < _.atom_bytes.len) _.atom_bytes[idx] else ""; }
    fn resolve_alias(sym: Sym): Sym? { return sym; }
    fn module_export(sym: Sym, name: Atom): Sym? { * = name; return sym; }
}

pub struct ContentsInput {
    files: *FilesView, options: *const Options,
    found_entry_points: std.array_list.Managed(FoundEntryPoint),
    followed_workers: std.array_list.Managed(FileExprPair), any_file_may_become_main_module: bool,
    is_every_text_asked: bool, builtin_names: *const BuiltinNames,
    platform: Platforms, in_parallel: InParallel,
    whose_files_override: ([]const WhoseFile)? = null, rejects_uncompiled_override: ([]const bool)? = null,
    added_through_helpers: []const BuiltinAtomPair = "",
}

struct FilesOfRun { whose: []const WhoseFile, rejects_uncompiled_code: []const bool }
struct LookInput { files: *const FilesView, run: FilesOfRun? }

fn binary_search_u32(haystack: []const u32, needle: u32): bool {
    let lo: usize = 0; let hi: usize = haystack.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2; const val = haystack[mid];
        if (val == needle) return true;
        if (val < needle) { lo = mid + 1; } else { hi = mid; }
    }
    return false;
}

fn host_loader_kind(loader: Loader): HostLoaderKind {
    if (loader == LOADER_FILE) return .LoaderFile;
    if (loader == LOADER_NAPI) return .LoaderNapi;
    if (loader == 0) return .None;
    return .LoaderOther;
}

fn loader_by_name(file_name: []const u8): Loader {
    return if (std.mem.endsWith(u8, file_name, ".node")) LOADER_NAPI else 0;
}

fn mocks_module_that_it_does_not_spell(files: *const FilesView, file: FileId): bool {
    if (compiled := files.compiled(file)) {
        const analysis = compiled.analysis;
        for (site of analysis.import_sites) {
            switch (site.kind) {
                .MockModule call => {
                    if (analysis.decisions.is_dead_expr(call)) continue;
                    let all_spelled = true;
                    for (alt of site.specifier_alternatives) {
                        switch (alt) {
                            .Constant => {},
                            .Dynamic => { all_spelled = false; break; },
                        }
                    }
                    if (!all_spelled) return true;
                },
                .Other => {},
            }
        }
    }
    return false;
}

struct LoadsByUnknown {
    bits: u8 = 0,
    static const NAME: u8 = 1 << 0; static const PATH: u8 = 1 << 1;
    static const PATH_OF_CODE_ON_DISK: u8 = 1 << 2;
    static fn empty(): LoadsByUnknown { return LoadsByUnknown{ bits: 0 }; }
    static fn all(): LoadsByUnknown { return LoadsByUnknown{ bits: LoadsByUnknown.NAME | LoadsByUnknown.PATH | LoadsByUnknown.PATH_OF_CODE_ON_DISK }; }
    static fn init(by_name: bool, by_path: bool): LoadsByUnknown {
        let loads = LoadsByUnknown.empty(); loads.set(LoadsByUnknown.NAME, by_name);
        loads.set(LoadsByUnknown.PATH | LoadsByUnknown.PATH_OF_CODE_ON_DISK, by_path);
        return loads;
    }
    fn set(*_, mask: u8, value: bool) {
        if (value) { _.bits |= mask; } else { _.bits &= ~mask; }
    }
    fn contains(mask: u8): bool { return (_.bits & mask) == mask; }
    fn is_empty(): bool { return _.bits == 0; }
    fn union_with(*_, other: LoadsByUnknown) { _.bits |= other.bits; }
    fn without(mask: u8): LoadsByUnknown { return LoadsByUnknown{ bits: _.bits & ~mask }; }
}

struct FoundInFiles {
    replaced_members: std.array_list.Managed(BuiltinId), opened_holders: std.array_list.Managed(BuiltinId),
    names_added: std.array_list.Managed(BuiltinAtomPair), mocks_any_module: bool,
    stores_loader_functions: bool, process_reaches_code_on_its_prototypes: bool,
    inspects_prototype_chain_of_process: bool, method_that_hands_out_global_object_may_come_out: bool,
    can_come_by_hook_of_instanceof: bool, hand_builtins_to_hooks_of_instanceof: std.array_list.Managed(FileId),
    ask_for_names_that_are_not_listed: std.array_list.Managed(FileId),
    with_imported_replacements: std.array_list.Managed(FileId), any_module_loads_again: bool,
    loads_by_unknown: LoadsByUnknown, worker_constructor: WorkerConstructorUse,
    starts_worker_out_of_sight: bool,
    static fn init(allocator: std.mem.Allocator): FoundInFiles {
        return FoundInFiles{
            replaced_members: std.array_list.Managed(BuiltinId).init(allocator),
            opened_holders: std.array_list.Managed(BuiltinId).init(allocator),
            names_added: std.array_list.Managed(BuiltinAtomPair).init(allocator), mocks_any_module: false,
            stores_loader_functions: false, process_reaches_code_on_its_prototypes: false,
            inspects_prototype_chain_of_process: false, method_that_hands_out_global_object_may_come_out: false,
            can_come_by_hook_of_instanceof: false,
            hand_builtins_to_hooks_of_instanceof: std.array_list.Managed(FileId).init(allocator),
            ask_for_names_that_are_not_listed: std.array_list.Managed(FileId).init(allocator),
            with_imported_replacements: std.array_list.Managed(FileId).init(allocator), any_module_loads_again: false,
            loads_by_unknown: LoadsByUnknown.empty(), worker_constructor: .None,
            starts_worker_out_of_sight: false,
        };
    }
    ~init() {
        _.replaced_members.deinit(); _.opened_holders.deinit();
        _.names_added.deinit(); _.hand_builtins_to_hooks_of_instanceof.deinit();
        _.ask_for_names_that_are_not_listed.deinit(); _.with_imported_replacements.deinit();
    }
    fn note_file_without_payload(*_) {
        _.mocks_any_module = true; _.stores_loader_functions = true;
        _.process_reaches_code_on_its_prototypes = true; _.inspects_prototype_chain_of_process = true;
        _.method_that_hands_out_global_object_may_come_out = true; _.can_come_by_hook_of_instanceof = true;
        _.any_module_loads_again = true; _.loads_by_unknown = LoadsByUnknown.all();
        _.worker_constructor = .HandedOn; _.starts_worker_out_of_sight = true;
    }
    fn look_at(*_, input: *const LookInput, file: FileId)! {
        const files = input.files; const idx: usize = file;
        if (idx >= files.sources.len || files.sources[idx] == null) { _.note_file_without_payload(); return; }
        const source = files.sources[idx].?; const builtins = source.builtins;
        _.names_added.appendSlice(builtins.names_added)?;
        if (run := input.run) {
            if (idx < run.whose.len && run.whose[idx] != .OfProduct) {
                _.replaced_members.appendSlice(builtins.replaced_members)?;
                _.opened_holders.appendSlice(builtins.opened_holders)?; const of_run = source.of_run;
                _.replaced_members.appendSlice(of_run.in_texts_written.replaced_members)?;
                _.opened_holders.appendSlice(of_run.in_texts_written.opened_holders)?;
                _.names_added.appendSlice(of_run.in_texts_written.names_added)?;
                _.replaced_members.appendSlice(of_run.in_texts_handed_on.replaced_members)?;
                _.opened_holders.appendSlice(of_run.in_texts_handed_on.opened_holders)?;
                _.names_added.appendSlice(of_run.in_texts_handed_on.names_added)?;
            }
        }
        const stores_loader_functions = builtins.stores_loader_functions_flag;
        const mocks_any_module = builtins.hands_mock_on_flag || mocks_module_that_it_does_not_spell(files, file);
        const any_module_loads_again = input.run == null
            && (builtins.keys_taken_out_of_module_cache.len > 0
                || builtins.loses_sight_of_module_cache_flag
                || builtins.resets_modules_flag);
        const names = source.contents.names; let loads_by_unknown = LoadsByUnknown.empty();
        if (source.resolves_loads_through_imported_loaders) { loads_by_unknown = LoadsByUnknown.all(); } else {
            const loads = LoadsByUnknown.init(names.loads_by_unknown_name, names.loads_by_unknown_path);
            let rejects = false;
            if (run := input.run) {
                if (idx < run.rejects_uncompiled_code.len && run.rejects_uncompiled_code[idx]) { rejects = true; }
            }
            loads_by_unknown = if (rejects) loads.without(LoadsByUnknown.PATH_OF_CODE_ON_DISK) else loads;
        }
        _.mocks_any_module = _.mocks_any_module || mocks_any_module;
        _.stores_loader_functions = _.stores_loader_functions || stores_loader_functions;
        _.process_reaches_code_on_its_prototypes = _.process_reaches_code_on_its_prototypes || builtins.process_reaches_code_on_its_prototypes_flag;
        _.inspects_prototype_chain_of_process = _.inspects_prototype_chain_of_process || builtins.inspects_prototype_chain_of_process_flag;
        _.method_that_hands_out_global_object_may_come_out = _.method_that_hands_out_global_object_may_come_out || builtins.method_that_hands_out_global_object_may_come_out_flag;
        _.can_come_by_hook_of_instanceof = _.can_come_by_hook_of_instanceof || builtins.can_come_by_hook_of_instanceof_flag;
        if (builtins.hands_builtins_to_hooks_of_instanceof_flag) { _.hand_builtins_to_hooks_of_instanceof.append(file)?; }
        if (builtins.names_asked_for_that_are_not_listed.len > 0) { _.ask_for_names_that_are_not_listed.append(file)?; }
        if (builtins.imported_replacements.len > 0) { _.with_imported_replacements.append(file)?; }
        _.any_module_loads_again = _.any_module_loads_again || any_module_loads_again;
        _.loads_by_unknown.union_with(loads_by_unknown);
        _.worker_constructor.raise_to(source.contents.worker_constructor);
        _.starts_worker_out_of_sight = _.starts_worker_out_of_sight || source.contents.starts_worker_out_of_sight;
    }
    fn append_from(*_, following: *const FoundInFiles)! {
        _.replaced_members.appendSlice(following.replaced_members.items)?;
        _.opened_holders.appendSlice(following.opened_holders.items)?;
        _.names_added.appendSlice(following.names_added.items)?;
        _.mocks_any_module = _.mocks_any_module || following.mocks_any_module;
        _.stores_loader_functions = _.stores_loader_functions || following.stores_loader_functions;
        _.process_reaches_code_on_its_prototypes = _.process_reaches_code_on_its_prototypes || following.process_reaches_code_on_its_prototypes;
        _.inspects_prototype_chain_of_process = _.inspects_prototype_chain_of_process || following.inspects_prototype_chain_of_process;
        _.method_that_hands_out_global_object_may_come_out = _.method_that_hands_out_global_object_may_come_out || following.method_that_hands_out_global_object_may_come_out;
        _.can_come_by_hook_of_instanceof = _.can_come_by_hook_of_instanceof || following.can_come_by_hook_of_instanceof;
        _.hand_builtins_to_hooks_of_instanceof.appendSlice(following.hand_builtins_to_hooks_of_instanceof.items)?;
        _.ask_for_names_that_are_not_listed.appendSlice(following.ask_for_names_that_are_not_listed.items)?;
        _.with_imported_replacements.appendSlice(following.with_imported_replacements.items)?;
        _.any_module_loads_again = _.any_module_loads_again || following.any_module_loads_again;
        _.loads_by_unknown.union_with(following.loads_by_unknown);
        _.worker_constructor.raise_to(following.worker_constructor);
        _.starts_worker_out_of_sight = _.starts_worker_out_of_sight || following.starts_worker_out_of_sight;
    }
}

/// `value` is an imported name, or a member of one.
fn may_import_read_this(files: *const FilesView, file: FileId, value: ExprId): bool {
    const hir = files.hir(file);
    if (member := hir.member_key(value)) {
        if (name := member.name) {
            const obj = hir.skip_type_assertions(member.object);
            if (module_sym := resolve_name(files, file, obj)) {
                if (exp_sym := files.module_export(module_sym, name)) {
                    if (target := files.resolve_alias(exp_sym)) {
                        return may_declaration_read_this(files, target, MOST_DECLARATIONS_FOLLOWED);
                    }
                }
            }
            return false;
        }
    }
    return may_name_read_this(files, file, value, MOST_DECLARATIONS_FOLLOWED);
}

fn resolve_name(files: *const FilesView, file: FileId, name: ExprId): Sym? {
    const bound = files.bound(file);
    switch (bound.binding(name)) {
        .Symbol id => return files.resolve_alias(Sym{ file: file, id: id }),
        .Arguments, .CommonJs, .Free => return null,
    }
}

fn may_name_read_this(files: *const FilesView, file: FileId, name: ExprId, most: u32): bool {
    if (target := resolve_name(files, file, name)) {
        if (most == 0) return true;
        return may_declaration_read_this(files, target, most - 1);
    }
    return false;
}

fn may_declaration_read_this(files: *const FilesView, target: Sym, most: u32): bool {
    const file = target.file; const hir = files.hir(file);
    const bound = files.bound(file); const sym_idx: usize = target.id;
    if (sym_idx >= bound.symbols.len) return false;
    for (declaration of bound.symbols[sym_idx].decls) {
        let value: ExprId = EXPR_NONE;
        switch (declaration) {
            .Fn function => { if (may_function_read_this(files, file, function)) return true; continue; },
            .Var pattern => {
                const pat_idx: usize = pattern;
                if (pat_idx >= bound.pat_parent.len) return true;
                switch (bound.pat_parent[pat_idx]) {
                    .Var variable => {
                        const var_idx: usize = variable;
                        if (var_idx < hir.vars.len) { value = hir.vars[var_idx].init_expr; }
                    },
                    .Other => return true,
                }
            },
            .ExportExpr statement => {
                const stmt_idx: usize = statement;
                if (stmt_idx >= hir.stmts.len) return true;
                switch (hir.stmts[stmt_idx]) {
                    .ExportDefault exp_val => { value = exp_val; },
                    .Other => return true,
                }
            },
            .Other => continue,
        }
        if (value == EXPR_NONE) continue;
        const unwrapped = hir.skip_type_assertions(value); const u_idx: usize = unwrapped;
        if (u_idx >= hir.exprs.len) return true;
        switch (hir.exprs[u_idx]) {
            .Fn function => { if (may_function_read_this(files, file, function)) return true; },
            .Ident => { if (may_name_read_this(files, file, unwrapped, most)) return true; },
            .Call call => {
                const call_idx: usize = call;
                if (call_idx < hir.calls.len) {
                    for (raw_op of hir.calls[call_idx].args) {
                        const operand = hir.skip_type_assertions(raw_op); const op_idx: usize = operand;
                        if (op_idx >= hir.exprs.len) continue;
                        switch (hir.exprs[op_idx]) {
                            .Fn function => { if (may_function_read_this(files, file, function)) return true; },
                            .Ident => { if (may_name_read_this(files, file, operand, most)) return true; },
                            else => {},
                        }
                    }
                }
            },
            .Class => {},
            else => return true,
        }
    }
    return false;
}

fn may_function_read_this(files: *const FilesView, file: FileId, function: FnId): bool {
    const hir = files.hir(file); const bound = files.bound(file);
    const compiled_opt = files.compiled(file);
    if (compiled_opt == null) return true;
    const compiled = compiled_opt.?; const jsx_takes_this = compiled.analysis.jsx_takes_this();
    const has_eval = (bound.function_flags(function) & FN_FLAG_HAS_DIRECT_EVAL) != 0;
    const fn_idx: usize = function;
    const contains_this = if (fn_idx < bound.fns.len) bound.fns[fn_idx].contains_this else false;
    return hir.runtime_function_kind(function) != .Arrow
        && (contains_this || has_eval || hir.evaluates_own_this_for(function, jsx_takes_this));
}

fn object_held_at(tbl: *const BuiltinTable, place: BuiltinId): BuiltinId {
    if (tbl.has_flag(place, BUILTIN_FLAG_IS_GLOBAL_OBJECT)) return BUILTIN_GLOBAL_THIS;
    return tbl.canonical_id(place);
}

fn comes_with_holder(tbl: *const BuiltinTable, holder: BuiltinId, member: BuiltinId): bool {
    const e = tbl.entry(member); const is_cheap = e.mutability == .ConstantUnlessWritten;
    return e.mutability != .ChangesOnItsOwn && e.scope == .Realm && (is_cheap || holder != BUILTIN_GLOBAL_THIS);
}

fn is_locked_prototype(tbl: *const BuiltinTable, member: BuiltinId): bool {
    const e = tbl.entry(member);
    return e.kind == .Prototype && e.mutability == .AlwaysLocked;
}

fn holder_of_builtin(tbl: *const BuiltinTable, id: BuiltinId): BuiltinId? {
    if (h := tbl.entry(id).holder) return tbl.canonical_id(h);
    return null;
}

fn leads_from_prototype_to_its_class(tbl: *const BuiltinTable, place: BuiltinId, object: BuiltinId): bool {
    if (holder := holder_of_builtin(tbl, place)) {
        if (tbl.entry(holder).kind == .Prototype) {
            if (parent := holder_of_builtin(tbl, holder)) return parent == object;
        }
    }
    return false;
}

fn may_be_taken_for_constant(tbl: *const BuiltinTable, place: BuiltinId): bool {
    const e = tbl.entry(place);
    if (e.mutability != .ChangesOnItsOwn) return true;
    if (h := e.holder) return tbl.entry(h).mutability == .AlwaysLocked;
    return false;
}

struct ReplacedPlaces {
    is_listed: std.array_list.Managed(bool), pending: std.array_list.Managed(BuiltinId),
    static fn init(allocator: std.mem.Allocator): ReplacedPlaces! {
        let listed = std.array_list.Managed(bool).init(allocator);
        errdefer listed.deinit();
        let i: u32 = 0;
        while (i < BUILTIN_COUNT) : (i += 1) { listed.append(false)?; }
        return ReplacedPlaces{ is_listed: listed, pending: std.array_list.Managed(BuiltinId).init(allocator) };
    }
    ~init() { _.is_listed.deinit(); _.pending.deinit(); }
    fn add(*_, place: BuiltinId)! {
        const idx: usize = place;
        if (idx >= _.is_listed.items.len) return;
        if (!_.is_listed.items[idx]) { _.is_listed.items[idx] = true; _.pending.append(place)?; }
    }
    fn add_members_of(*_, tbl: *const BuiltinTable, holder: BuiltinId)! {
        const object = object_held_at(tbl, holder);
        for (member of tbl.members(object)) {
            if (comes_with_holder(tbl, object, member) && !is_locked_prototype(tbl, member)) { _.add(member)?; }
        }
    }
    fn add_what_looks_up(*_, tbl: *const BuiltinTable, place: BuiltinId)! {
        let owner_cls: BuiltinId? = null;
        if (holder := holder_of_builtin(tbl, place)) {
            owner_cls = if (tbl.entry(holder).kind == .Prototype) holder_of_builtin(tbl, holder) else holder;
        }
        if (cls_id := owner_cls) {
            for (member of tbl.members(cls_id)) {
                if (tbl.has_flag(member, BUILTIN_FLAG_REQUIRES_HOLDER_AS_THIS)) { _.add(member)?; }
            }
        }
    }
    fn add_members_transitively(*_, tbl: *const BuiltinTable)! {
        while (_.pending.items.len > 0) {
            const place = _.pending.pop().?; _.add_what_looks_up(tbl, place)?;
            const object = object_held_at(tbl, place);
            if (object != place) {
                if (!leads_from_prototype_to_its_class(tbl, place, object)) { _.add(object)?; }
                continue;
            }
            for (member of tbl.members(object)) {
                if (comes_with_holder(tbl, object, member)) { _.add(member)?; }
            }
        }
    }
    fn finish(move _, tbl: *const BuiltinTable, given: []const u32, allocator: std.mem.Allocator): std.array_list.Managed(u32)! {
        let out = std.array_list.Managed(u32).init(allocator);
        errdefer out.deinit();
        let i: u32 = 0;
        while (i < BUILTIN_COUNT) : (i += 1) {
            const idx: usize = i;
            if (idx < _.is_listed.items.len && _.is_listed.items[idx]) {
                if (may_be_taken_for_constant(tbl, i) || binary_search_u32(given, i)) { out.append(i)?; }
            }
        }
        return out;
    }
}

fn list_replaced_builtins(
    allocator: std.mem.Allocator, tbl: *const BuiltinTable,
    given: []const u32, replaced: []const BuiltinId,
    opened: []const BuiltinId,
): std.array_list.Managed(u32)! {
    let places = ReplacedPlaces.init(allocator)?;
    for (number of given) { if (number < BUILTIN_COUNT) { places.add(number)?; } }
    for (place of replaced) { places.add(place)?; }
    for (holder of opened) { places.add_members_of(tbl, holder)?; }
    places.add_members_transitively(tbl)?;
    return places.finish(tbl, given, allocator);
}

fn embeds_addon_as_file(files: *const FilesView): bool {
    for (file of files.compiled_file_ids) {
        if (compiled := files.compiled(file)) {
            if (host_loader_kind(compiled.loader) == .LoaderFile
                && loader_by_name(files.module_file_name(file)) == LOADER_NAPI)
            { return true; }
        }
    }
    return false;
}

fn sort_names_added(names: *std.array_list.Managed(BuiltinAtomPair), files: *const FilesView) {
    let items = names.items;
    if (items.len <= 1) return;
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i]; let j: usize = i;
        while (j > 0) {
            const prev = items[j - 1];
            const prev_greater = if (prev.builtin != key.builtin)
                prev.builtin > key.builtin
            else
                std.mem.order(u8, files.atom_text(prev.name), files.atom_text(key.name)) == .gt;
            if (!prev_greater) break;
            items[j] = prev; j -= 1;
        }
        items[j] = key;
    }
    let write_idx: usize = 1; let read_idx: usize = 1;
    while (read_idx < items.len) : (read_idx += 1) {
        const cur = items[read_idx]; const last = items[write_idx - 1];
        if (cur.builtin != last.builtin || cur.name != last.name) { items[write_idx] = cur; write_idx += 1; }
    }
    names.shrinkRetainingCapacity(write_idx);
}

fn has_name_laid_above(all_names: []const BuiltinAtomPair, helper_names: []const BuiltinAtomPair, target_name: Atom): bool {
    for (pair of all_names) { if (pair.name == target_name) return true; }
    for (pair of helper_names) { if (pair.name == target_name) return true; }
    return false;
}

pub fn collect_program_contents(allocator: std.mem.Allocator, move input: ContentsInput): ProgramContents! {
    const files = input.files; const options = input.options;
    const is_test_run = options.load.runs_tests() && !options.aot.checks_only;
    let empty_bools: [0]bool = undefined; let run_opt: FilesOfRun? = null;
    if (is_test_run) {
        if (whose := input.whose_files_override) {
            let rejects: []const bool = empty_bools[0..0];
            if (r := input.rejects_uncompiled_override) { rejects = r; }
            run_opt = FilesOfRun{ whose: whose, rejects_uncompiled_code: rejects };
        }
    }
    const look_input = LookInput{ files: files, run: run_opt };
    let all = FoundInFiles.init(allocator); const total_compiled = files.compiled_file_ids.len;
    let offset: usize = 0;
    while (offset < total_compiled) : (offset += FILES_LOOKED_AT_IN_A_RUN) {
        const end = @min(offset + FILES_LOOKED_AT_IN_A_RUN, total_compiled);
        let chunk_found = FoundInFiles.init(allocator); let ci: usize = offset;
        while (ci < end) : (ci += 1) { chunk_found.look_at(&look_input, files.compiled_file_ids[ci])?; }
        all.append_from(&chunk_found)?;
    }
    if (!all.process_reaches_code_on_its_prototypes && !options.can_load_code_at_run_time()) {
        * = input.builtin_names; * = input.platform;
        * = input.in_parallel;
        for (file of files.compiled_file_ids) {
            const idx: usize = file;
            if (idx < files.sources.len) {
                if (src := files.sources[idx]) {
                    if (src.can_lay_native_process_key) { all.process_reaches_code_on_its_prototypes = true; break; }
                }
            }
        }
    }
    let has_napi_file = false;
    for (file of files.compiled_file_ids) {
        if (loader_by_name(files.module_file_name(file)) == LOADER_NAPI) { has_napi_file = true; break; }
        if (compiled := files.compiled(file)) {
            if (host_loader_kind(compiled.loader) == .LoaderNapi) { has_napi_file = true; break; }
        }
    }
    const unseen_code_may_run = options.can_load_code_at_run_time()
        || options.aot.loads_code_from_disk
        || !all.loads_by_unknown.is_empty()
        || has_napi_file;
    if (all.can_come_by_hook_of_instanceof || unseen_code_may_run || !input.is_every_text_asked) {
        for (file of all.hand_builtins_to_hooks_of_instanceof.items) {
            const idx: usize = file;
            if (idx >= files.sources.len || files.sources[idx] == null) continue;
            let src = files.sources[idx].?; src.builtins.note_that_hooks_of_instanceof_may_exist();
            all.loads_by_unknown.union_with(LoadsByUnknown.init(
                src.builtins.loads_unknown_modules_flag,
                src.builtins.hands_on_loader_of_paths_flag,
            )); files.sources[idx] = src;
        }
    }
    for (file of all.with_imported_replacements.items) {
        const idx: usize = file;
        if (idx >= files.sources.len || files.sources[idx] == null) continue;
        const src = files.sources[idx].?; let any_reads_this = false;
        for (rep of src.builtins.imported_replacements) {
            if (may_import_read_this(files, file, rep.value)) { any_reads_this = true; break; }
        }
        if (!any_reads_this) continue;
        all.replaced_members.appendSlice(src.builtins.exposed_replaced)?;
        all.opened_holders.appendSlice(src.builtins.exposed_opened)?;
        all.stores_loader_functions = all.stores_loader_functions || src.builtins.exposed_stores_loader;
        all.loads_by_unknown.union_with(LoadsByUnknown.init(
            src.builtins.loads_unknown_modules_flag,
            src.builtins.hands_on_loader_of_paths_flag,
        ));
    }
    let empty_pairs: [0]BuiltinAtomPair = undefined;
    const helper_names: []const BuiltinAtomPair = if (all.ask_for_names_that_are_not_listed.items.len == 0)
        empty_pairs[0..0]
    else
        input.added_through_helpers;
    for (file of all.ask_for_names_that_are_not_listed.items) {
        const idx: usize = file;
        if (idx >= files.sources.len || files.sources[idx] == null) continue;
        const src = files.sources[idx].?; let matched = false;
        for (asked of src.builtins.names_asked_for_that_are_not_listed) {
            if (has_name_laid_above(all.names_added.items, helper_names, asked.name)) { matched = true; break; }
        }
        if (!matched) continue;
        all.replaced_members.appendSlice(src.builtins.tests_laid_replaced)?;
        all.opened_holders.appendSlice(src.builtins.tests_laid_opened)?;
        all.stores_loader_functions = all.stores_loader_functions || src.builtins.tests_laid_stores_loader;
        all.loads_by_unknown.union_with(LoadsByUnknown.init(
            src.builtins.loads_unknown_modules_flag,
            src.builtins.hands_on_loader_of_paths_flag,
        ));
    }
    let replaced_builtins = list_replaced_builtins(
        allocator, &files.table, options.load.replaced_builtins,
        all.replaced_members.items, all.opened_holders.items,
    )?;
    errdefer replaced_builtins.deinit();
    let run = RunContents.init(allocator);
    errdefer run.~init();
    run.loader_functions_answer_requires = is_test_run && all.stores_loader_functions;
    all.names_added.appendSlice(run.names_added.items)?; sort_names_added(&all.names_added, files);
    let fixed_builtins = FixedBuiltins.init(allocator)?;
    errdefer fixed_builtins.~init();
    if (is_test_run) {
        for (rep_id of replaced_builtins.items) { fixed_builtins.note(rep_id); }
        for (file of files.compiled_file_ids) {
            const idx: usize = file;
            if (idx < files.sources.len && files.sources[idx] != null) {
                let src = files.sources[idx].?; src.builtins.unlock(run.members_written_as_reads.items);
                files.sources[idx] = src;
            }
        }
    }
    let names_added_out = std.array_list.Managed(BuiltinAtomPair).init(allocator);
    errdefer names_added_out.deinit();
    names_added_out.appendSlice(all.names_added.items)?;
    const any_loads_again = if (is_test_run) run.loads.is_every_file() else all.any_module_loads_again;
    return ProgramContents{
        found_entry_points: input.found_entry_points, followed_workers: input.followed_workers,
        replaced_builtins: replaced_builtins, fixed_builtins: fixed_builtins,
        names_added_to_builtins: names_added_out, mocks_any_module: all.mocks_any_module || run.mocks_any_module,
        stores_loader_functions: all.stores_loader_functions,
        process_reaches_code_on_its_prototypes: all.process_reaches_code_on_its_prototypes,
        inspects_prototype_chain_of_process: all.inspects_prototype_chain_of_process,
        method_that_hands_out_global_object_may_come_out: all.method_that_hands_out_global_object_may_come_out,
        any_module_loads_again: any_loads_again,
        loads_by_unknown_name: all.loads_by_unknown.contains(LoadsByUnknown.NAME),
        loads_by_unknown_path: all.loads_by_unknown.contains(LoadsByUnknown.PATH),
        loads_code_on_disk_by_unknown_path: all.loads_by_unknown.contains(LoadsByUnknown.PATH_OF_CODE_ON_DISK),
        embeds_addon_as_file: embeds_addon_as_file(files), worker_constructor: all.worker_constructor,
        starts_worker_out_of_sight: all.starts_worker_out_of_sight, run: run,
        any_file_may_become_main_module: input.any_file_may_become_main_module,
    };
}
