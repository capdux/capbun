// Source: bun-v1.5.0 src/aot/load/contents/load_names.rs | Eco: decouple

pub type Atom = u32; pub type SymbolId = u32; pub type ExprId = u32; pub type CallId = u32; pub type FnId = u32; pub type StmtId = u32; pub type PatId = u32; pub type PropId = u32;
pub type MemberId = u32; pub type VarDeclId = u32; pub type ImportId = u32; pub type ImportSpecId = u32; pub type FileId = u32; pub type BuiltinId = u16;
pub const ATOM_NONE: Atom = 0; pub const EXPR_ID_NONE: ExprId = 0xFFFF_FFFF; pub const KNOWN_DEFAULT: Atom = 1; pub const KNOWN_EXPORTS: Atom = 2;
pub const KNOWN_REQUIRE: Atom = 3; pub const KNOWN_MODULE: Atom = 4; pub const BUILTIN_PROCESS_GET_BUILTIN_MODULE: BuiltinId = 101; pub const BUILTIN_PLUGIN_START: BuiltinId = 200;
pub const BUILTIN_PLUGIN_END: BuiltinId = 220;
pub fn is_plugin_builtin(id: BuiltinId): bool { return id >= BUILTIN_PLUGIN_START && id < BUILTIN_PLUGIN_END; }
pub enum RuntimeModule: u16 {
    Bun = 0, NodeFs = 1, NodePath = 2, NodeUrl = 3, NodeCrypto = 4, NodeHttp = 5, NodeOs = 6, NodeProcess = 7, NodeBuffer = 8, NodeEvents = 9, NodeStream = 10,
    NodeUtil = 11, NodeModule = 12, NodeVm = 13, NodeWorkerThreads = 14, NodeChildProcess = 15, NodeZlib = 16, NodeAssert = 17, NodeQuerystring = 18,
    NodeStringDecoder = 19, NodeTimers = 20, NodeNet = 21, NodeTls = 22, NodeDns = 23, NodeDgram = 24, BunSqlite = 25, BunFfi = 26, BunTest = 27, BunJsc = 28,
    Other = 255,
    fn registry_id(): u16 { return @intFromEnum(_); }
    static fn from_registry_id(id: u16): RuntimeModule? {
        return switch (id) {
            0 => .Bun,
            1 => .NodeFs,
            2 => .NodePath,
            3 => .NodeUrl,
            4 => .NodeCrypto,
            5 => .NodeHttp,
            6 => .NodeOs,
            7 => .NodeProcess,
            8 => .NodeBuffer,
            9 => .NodeEvents,
            10 => .NodeStream,
            11 => .NodeUtil,
            12 => .NodeModule,
            13 => .NodeVm,
            14 => .NodeWorkerThreads,
            15 => .NodeChildProcess,
            16 => .NodeZlib,
            17 => .NodeAssert,
            18 => .NodeQuerystring,
            19 => .NodeStringDecoder,
            20 => .NodeTimers,
            21 => .NodeNet,
            22 => .NodeTls,
            23 => .NodeDns,
            24 => .NodeDgram,
            25 => .BunSqlite,
            26 => .BunFfi,
            27 => .BunTest,
            28 => .BunJsc,
            255 => .Other,
            else => null,
        };
    }
    static fn by_specifier(spec: []const u8): RuntimeModule? {
        if (std.mem.eql(u8, spec, "bun")) return .Bun; if (std.mem.eql(u8, spec, "bun:sqlite")) return .BunSqlite;
        if (std.mem.eql(u8, spec, "bun:ffi")) return .BunFfi; if (std.mem.eql(u8, spec, "bun:test")) return .BunTest;
        if (std.mem.eql(u8, spec, "bun:jsc")) return .BunJsc; const stripped = if (std.mem.startsWith(u8, spec, "node:")) spec[5..] else spec;
        if (std.mem.eql(u8, stripped, "fs") || std.mem.eql(u8, stripped, "fs/promises")) return .NodeFs;
        if (std.mem.eql(u8, stripped, "path") || std.mem.eql(u8, stripped, "path/posix") || std.mem.eql(u8, stripped, "path/win32")) return .NodePath;
        if (std.mem.eql(u8, stripped, "url")) return .NodeUrl; if (std.mem.eql(u8, stripped, "crypto")) return .NodeCrypto;
        if (std.mem.eql(u8, stripped, "http") || std.mem.eql(u8, stripped, "https")) return .NodeHttp; if (std.mem.eql(u8, stripped, "os")) return .NodeOs;
        if (std.mem.eql(u8, stripped, "process")) return .NodeProcess; if (std.mem.eql(u8, stripped, "buffer")) return .NodeBuffer;
        if (std.mem.eql(u8, stripped, "events")) return .NodeEvents; if (std.mem.eql(u8, stripped, "stream")) return .NodeStream;
        if (std.mem.eql(u8, stripped, "util")) return .NodeUtil; if (std.mem.eql(u8, stripped, "module")) return .NodeModule;
        if (std.mem.eql(u8, stripped, "vm")) return .NodeVm; if (std.mem.eql(u8, stripped, "worker_threads")) return .NodeWorkerThreads;
        if (std.mem.eql(u8, stripped, "child_process")) return .NodeChildProcess; if (std.mem.eql(u8, stripped, "zlib")) return .NodeZlib;
        if (std.mem.eql(u8, stripped, "assert")) return .NodeAssert; if (std.mem.eql(u8, stripped, "querystring")) return .NodeQuerystring;
        if (std.mem.eql(u8, stripped, "string_decoder")) return .NodeStringDecoder; if (std.mem.eql(u8, stripped, "timers")) return .NodeTimers;
        if (std.mem.eql(u8, stripped, "net")) return .NodeNet; if (std.mem.eql(u8, stripped, "tls")) return .NodeTls;
        if (std.mem.eql(u8, stripped, "dns")) return .NodeDns; if (std.mem.eql(u8, stripped, "dgram")) return .NodeDgram; return null;
    }
}
pub struct AliasEntry { name: []const u8, path: []const u8, }
pub const BUN_ALIASES: [24]AliasEntry = [
    AliasEntry{ name: "bun", path: "bun" },
    AliasEntry{ name: "bun:sqlite", path: "bun:sqlite" },
    AliasEntry{ name: "bun:ffi", path: "bun:ffi" },
    AliasEntry{ name: "bun:test", path: "bun:test" },
    AliasEntry{ name: "bun:jsc", path: "bun:jsc" },
    AliasEntry{ name: "fs", path: "node:fs" },
    AliasEntry{ name: "node:fs", path: "node:fs" },
    AliasEntry{ name: "path", path: "node:path" },
    AliasEntry{ name: "node:path", path: "node:path" },
    AliasEntry{ name: "url", path: "node:url" },
    AliasEntry{ name: "node:url", path: "node:url" },
    AliasEntry{ name: "crypto", path: "node:crypto" },
    AliasEntry{ name: "node:crypto", path: "node:crypto" },
    AliasEntry{ name: "http", path: "node:http" },
    AliasEntry{ name: "os", path: "node:os" },
    AliasEntry{ name: "process", path: "node:process" },
    AliasEntry{ name: "buffer", path: "node:buffer" },
    AliasEntry{ name: "events", path: "node:events" },
    AliasEntry{ name: "stream", path: "node:stream" },
    AliasEntry{ name: "util", path: "node:util" },
    AliasEntry{ name: "module", path: "node:module" },
    AliasEntry{ name: "vm", path: "node:vm" },
    AliasEntry{ name: "worker_threads", path: "node:worker_threads" },
    AliasEntry{ name: "child_process", path: "node:child_process" },
]; pub const NAMES_OF_TEST_RUNNERS: [2][]const u8 = ["@jest/globals", "vitest"];
pub fn alias_get_path(name: []const u8): ([]const u8)? {
    for (entry of BUN_ALIASES) { if (std.mem.eql(u8, entry.name, name)) return entry.path; }
    if (std.mem.startsWith(u8, name, "node:")) { if (RuntimeModule.by_specifier(name) != null) return name; }
    return null;
}
pub struct NamedModule {
    argument: ExprId, name: Atom, module: RuntimeModule,
    fn eql(other: NamedModule): bool { return _.argument == other.argument && _.name == other.name && _.module == other.module; }
}
pub struct LoadUnderParameter {
    property: Atom, place: u32, requires: bool,
    fn eql(other: LoadUnderParameter): bool { return _.property == other.property && _.place == other.place && _.requires == other.requires; }
}
pub struct TextPassedToProperty { property: Atom, place: u32, text: Atom, loaded_at: u32?, }
pub struct SymbolNamedModule { symbol: SymbolId, module: NamedModule, }
pub struct AtomBoolPair { name: Atom, requires: bool, }
pub struct AtomExprPair { name: Atom, argument: ExprId, }
pub struct LoadsThroughImportedLoaders {
    modules: std.array_list.Managed(NamedModule), gives_unknown_name: bool,
    ~init() { _.modules.deinit(); }
}
pub struct NamedLoads {
    modules: std.array_list.Managed(NamedModule), passed_to_imports: std.array_list.Managed(SymbolNamedModule),
    imports_given_unknown_names: std.array_list.Managed(SymbolId), through_imported_loaders: LoadsThroughImportedLoaders?,
    passed_for_parameters: std.array_list.Managed(RuntimeModule), written_as_values: std.array_list.Managed(RuntimeModule),
    written_as_keys: std.array_list.Managed(RuntimeModule), loads_by_unknown_name: bool, loads_by_path_alone: bool, loads_by_unknown_path: bool,
    loads_by_unknown_name_without_site: bool, may_go_to_loader_of_host: bool, known_name_may_go_to_loader_of_host: bool,
    sites_left_to_loader_of_host: std.array_list.Managed(u32), unknown_names_at: std.array_list.Managed(u32),
    sought_from_unknown_folders: std.array_list.Managed(AtomBoolPair), written_arms_of_unknown_names: std.array_list.Managed(AtomBoolPair),
    followed_names: std.array_list.Managed(AtomBoolPair), guessed_arms: std.array_list.Managed(AtomExprPair),
    names_for_held_require: std.array_list.Managed(Atom), files_missing_at_build_at: std.array_list.Managed(u32),
    data_missing_at_build_at: std.array_list.Managed(u32), under_parameters: std.array_list.Managed(LoadUnderParameter),
    texts_passed_to_properties: std.array_list.Managed(TextPassedToProperty), whole_exports_at: u32?,
    static fn init_empty(allocator: std.mem.Allocator): NamedLoads {
        return NamedLoads{
            modules: std.array_list.Managed(NamedModule).init(allocator), passed_to_imports: std.array_list.Managed(SymbolNamedModule).init(allocator),
            imports_given_unknown_names: std.array_list.Managed(SymbolId).init(allocator), through_imported_loaders: null,
            passed_for_parameters: std.array_list.Managed(RuntimeModule).init(allocator),
            written_as_values: std.array_list.Managed(RuntimeModule).init(allocator), written_as_keys: std.array_list.Managed(RuntimeModule).init(allocator),
            loads_by_unknown_name: false, loads_by_path_alone: false, loads_by_unknown_path: false, loads_by_unknown_name_without_site: false,
            may_go_to_loader_of_host: false, known_name_may_go_to_loader_of_host: false,
            sites_left_to_loader_of_host: std.array_list.Managed(u32).init(allocator), unknown_names_at: std.array_list.Managed(u32).init(allocator),
            sought_from_unknown_folders: std.array_list.Managed(AtomBoolPair).init(allocator),
            written_arms_of_unknown_names: std.array_list.Managed(AtomBoolPair).init(allocator),
            followed_names: std.array_list.Managed(AtomBoolPair).init(allocator), guessed_arms: std.array_list.Managed(AtomExprPair).init(allocator),
            names_for_held_require: std.array_list.Managed(Atom).init(allocator), files_missing_at_build_at: std.array_list.Managed(u32).init(allocator),
            data_missing_at_build_at: std.array_list.Managed(u32).init(allocator), under_parameters: std.array_list.Managed(LoadUnderParameter).init(allocator),
            texts_passed_to_properties: std.array_list.Managed(TextPassedToProperty).init(allocator), whole_exports_at: null,
        };
    }
    fn all_modules(): []const NamedModule {
        if (found := _.through_imported_loaders) { return found.modules.items; }
        return _.modules.items;
    }
    ~init() {
        if (_.through_imported_loaders != null) { _.through_imported_loaders.?.~init(); }
        _.modules.deinit(); _.passed_to_imports.deinit(); _.imports_given_unknown_names.deinit(); _.passed_for_parameters.deinit();
        _.written_as_values.deinit(); _.written_as_keys.deinit(); _.sites_left_to_loader_of_host.deinit(); _.unknown_names_at.deinit();
        _.sought_from_unknown_folders.deinit(); _.written_arms_of_unknown_names.deinit(); _.followed_names.deinit(); _.guessed_arms.deinit();
        _.names_for_held_require.deinit(); _.files_missing_at_build_at.deinit(); _.data_missing_at_build_at.deinit(); _.under_parameters.deinit();
        _.texts_passed_to_properties.deinit();
    }
}
pub enum PathAlone: u8 { ByItsStart, ByTestOfWholePath, }
pub enum BinOp: u8 { Add, And, Or, Nullish, Comma, Other, }
pub enum PropKind: u8 { Init, Spread, Other, }
pub enum FnKind: u8 { Decl, Expr, Arrow, Method, Getter, Setter, }
pub enum CommonJsVariable: u8 { Require, Module, Exports, Filename, Dirname, }
pub enum MadeByCall: u8 { WholePath, Part, }
pub enum ExternalKind: u8 { UncompiledCode, Other, }
pub enum CodeFailure: u8 { ModuleNotFound, Other, }
pub enum LoadArgument: u8 { ModuleOrPath, LibraryModule, }
pub union(enum) PropKey {
    Name: Atom, PrivateName: Atom, Computed: ExprId, None: void,
    fn name(): Atom? {
        return switch (_) { .Name n => n, else => null, };
    }
}
pub struct IdSpan { start: u32, len: u32, }
pub struct Branches { yes: ExprId, no: ExprId, }
pub struct BinaryExpr { op: BinOp, left: ExprId, right: ExprId, }
pub struct AssignExpr { has_op: bool, target: ExprId, value: ExprId, }
pub struct CondExpr { test_expr: ExprId, branches_idx: u32, }
pub struct DotExpr { obj: ExprId, name: Atom, }
pub struct IndexExpr { obj: ExprId, index: ExprId, }
pub union(enum) ExprKind {
    String: Atom, Ident: Atom, Template: IdSpan, Binary: BinaryExpr, Assign: AssignExpr, Cond: CondExpr, Unary: ExprId, As: ExprId, Satisfies: ExprId,
    AsConst: ExprId, NonNull: ExprId, Index: IndexExpr, Dot: DotExpr, Call: CallId, ImportCall: ExprId, Spread: ExprId, Other: void,
}
pub struct ExprNode { kind: ExprKind, pos: u32, }
pub struct PropNode { kind: PropKind, key: PropKey, }
pub struct MemberNode { key: PropKey, }
pub struct ClassNode { members: IdSpan, }
pub struct CallNode { callee: ExprId, args: IdSpan, }
pub struct ImportSpecNode { import_id: ImportId, imported: Atom, type_only: bool, }
pub struct VarDeclNode { pat: PatId, }
pub union(enum) PatKind { Ident: Atom, Other: void, }
pub struct PatNode { kind: PatKind, }
pub union(enum) StmtKind { Expr: ExprId, Return: ExprId, Throw: ExprId, ExportDefault: ExprId, ExportAssign: ExprId, Other: void, }
pub struct StmtNode { kind: StmtKind, }
pub struct FnNode { kind: FnKind, }
pub union(enum) FnOwner { Member: MemberId, Expr: ExprId, Other: void, }
pub struct BoundFnInfo { owner: FnOwner, }
pub union(enum) Decl { ImportSpec: ImportSpecId, ImportDefault: ImportId, ImportNamespace: ImportId, ImportEquals: ImportId, FnDecl: FnId, Other: void, }
pub struct SymbolInfo { decls: []const Decl, stable: bool, initializer: BindingInitializer, }
pub struct PatternPropInit { source: ExprId, path: []const Atom, }
pub union(enum) BindingInitializer { Expression: ExprId, PatternProperty: PatternPropInit, None: void, }
pub union(enum) Binding {
    Symbol: SymbolId, CommonJs: CommonJsVariable, Unbound: void,
    fn eql_cjs(v: CommonJsVariable): bool {
        return switch (_) { .CommonJs c => c == v, else => false, };
    }
}
pub union(enum) Parent {
    None: void, File: void, Expr: ExprId, Stmt: StmtId, VarInit: VarDeclId, ParamDefault: u32, PatPropDefault: u32, PatElemDefault: u32, Prop: PropId,
    MemberInit: MemberId, FnBody: FnId, EnumInit: u32, PropKey: PropId, PatKey: PatId, MemberKey: MemberId, MethodKey: MemberId, Case: u32, ClassExtends: u32,
    ClassDecorator: u32, MemberDecorator: u32, ParamDecorator: u32, Module: u32,
}
pub union(enum) Constant { String: Atom, Other: void, }
pub union(enum) FoldedValue { Constant: Constant, ConstantOutsideDeadZone: Constant, Unknown: void, }
pub struct PatternSpec { prefix: Atom, suffix: Atom, }
pub union(enum) ImportSpecifier {
    Constant: Atom, Pattern: PatternSpec, OneOf: IdSpan, Unknown: void,
    fn is_unknown(): bool {
        return switch (_) { .Unknown => true, else => false, };
    }
}
pub union(enum) ImportSiteKind {
    ImportCall: ExprId, Require: ExprId, ImportMetaRequire: ExprId, ImportByTestRunner: ExprId, RequireByTestRunner: ExprId, GetBuiltinModule: ExprId,
    JsxRuntime: void, JsxPackage: void, Import: ImportId, ExportFrom: ImportId, ExportStar: ImportId, ImportEquals: ImportId, RequireResolve: ExprId,
    ImportMetaResolve: ExprId, MockModule: ExprId,
    fn call(): ExprId? {
        return switch (_) {
            .ImportCall e => e,
            .Require e => e,
            .ImportMetaRequire e => e,
            .ImportByTestRunner e => e,
            .RequireByTestRunner e => e,
            .GetBuiltinModule e => e,
            .RequireResolve e => e,
            .ImportMetaResolve e => e,
            .MockModule e => e,
            else => null,
        };
    }
    fn eql(other: ImportSiteKind): bool {
        return switch (_) {
            .Import a => switch (other) { .Import b => a == b, else => false },
            .ImportEquals a => switch (other) { .ImportEquals b => a == b, else => false },
            .ImportCall a => switch (other) { .ImportCall b => a == b, else => false },
            .Require a => switch (other) { .Require b => a == b, else => false },
            .ImportMetaRequire a => switch (other) { .ImportMetaRequire b => a == b, else => false },
            else => false,
        };
    }
}
pub struct ImportSite { kind: ImportSiteKind, specifier_node: ExprId, specifier: ImportSpecifier, is_host_value: bool, }
pub struct ExternalSpec { specifier: []const u8, kind: ExternalKind, }
pub union(enum) CodeResolution { File: FileId, HostModule: u32, Erased: void, External: ExternalSpec, NotFound: CodeFailure, }
pub struct CandidateSpelling { text: []const u8, }
pub union(enum) ComputedResolution { Candidates: []const CandidateSpelling, Other: void, }
pub union(enum) SiteResolution { Constant: CodeResolution, Computed: ComputedResolution, }
pub union(enum) CodeAnswer { File: FileId, Other: void, }
pub union(enum) KeyOfModuleCache { Text: Atom, Computed: ExprId, }
pub union(enum) LoaderAlias { Local: void, Import: SymbolId, }
pub union(enum) RuntimeResolution { Module: u16, HostValue: void, }
pub struct Interner {
    entries: []const []const u8,
    fn bytes(atom: Atom): []const u8 { if (atom == 0 || atom > _.entries.len) return ""; return _.entries[atom - 1]; }
}
pub struct HIRFile {
    exprs: []const ExprNode, props: []const PropNode, members: []const MemberNode, classes: []const ClassNode, calls: []const CallNode,
    import_specs: []const ImportSpecNode, var_decls: []const VarDeclNode, pats: []const PatNode, stmts: []const StmtNode, fns: []const FnNode,
    id_pool: []const u32, branches_pool: []const Branches,
    fn skip_type_assertions(expr: ExprId): ExprId {
        let cur = expr;
        while (cur < _.exprs.len) {
            switch (_.exprs[cur].kind) { .As inner => cur = inner, .Satisfies inner => cur = inner, .AsConst inner => cur = inner, .NonNull inner => cur = inner, else => return cur, }
        }
        return cur;
    }
    fn ids(span: IdSpan): []const u32 { const s = @as(usize, span.start); const e = s + @as(usize, span.len); if (e <= _.id_pool.len) return _.id_pool[s..e]; return _.id_pool[0..0]; }
    fn branches(idx: u32): Branches {
        if (idx < _.branches_pool.len) return _.branches_pool[idx]; return Branches{ yes: EXPR_ID_NONE, no: EXPR_ID_NONE };
    }
    fn runtime_function_kind(f: FnId): FnKind { if (f < _.fns.len) return _.fns[f].kind; return .Expr; }
}
pub struct UnboundStore { target: ExprId, value: ExprId, }
pub struct Bound {
    expr_parents: []const Parent, stmt_parents: []const Parent, expr_bindings: []const Binding, pat_bindings: []const Binding, symbols: []const SymbolInfo,
    fns: []const BoundFnInfo, var_stmt: []const StmtId, evaluated_idents: []const bool, fn_decl_symbols: []const SymbolId?,
    unbound_stores: []const UnboundStore,
    fn parent_of_expr(expr: ExprId): Parent {
        if (expr < _.expr_parents.len) return _.expr_parents[expr]; return Parent{ None: {} };
    }
    fn parent_of_stmt(stmt: StmtId): Parent {
        if (stmt < _.stmt_parents.len) return _.stmt_parents[stmt]; return Parent{ None: {} };
    }
    fn binding(expr: ExprId): Binding {
        if (expr < _.expr_bindings.len) return _.expr_bindings[expr]; return Binding{ Unbound: {} };
    }
    fn initialized_binding(pat: PatId): Binding {
        if (pat < _.pat_bindings.len) return _.pat_bindings[pat]; return Binding{ Unbound: {} };
    }
    fn symbol(sym: SymbolId): SymbolInfo {
        if (sym < _.symbols.len) return _.symbols[sym]; const empty_decls: [0]Decl = undefined;
        return SymbolInfo{
            decls: empty_decls[0..0], stable: false,
            initializer: BindingInitializer{ None: {} },
        };
    }
    fn is_stable_binding(sym: SymbolId): bool { if (sym < _.symbols.len) return _.symbols[sym].stable; return false; }
    fn binding_initializer(sym: SymbolId): BindingInitializer {
        if (sym < _.symbols.len) return _.symbols[sym].initializer; return BindingInitializer{ None: {} };
    }
    fn is_evaluated_ident(expr: ExprId): bool { if (expr < _.evaluated_idents.len) return _.evaluated_idents[expr]; return false; }
    fn declared_fn_symbol(f: FnId): SymbolId? { if (f < _.fn_decl_symbols.len) return _.fn_decl_symbols[f]; return null; }
    fn unbound_name_stores(): []const UnboundStore { return _.unbound_stores; }
}
pub struct Decisions {
    made_by_call: []const MadeByCall?, specifiers: []const ImportSpecifier, path_from_own_dir: []const bool, constants: []const FoldedValue,
    dead_exprs: []const bool,
    fn find_what_call_made(expr: ExprId): MadeByCall? { if (expr < _.made_by_call.len) return _.made_by_call[expr]; return null; }
    fn specifier(expr: ExprId): ImportSpecifier {
        if (expr < _.specifiers.len) return _.specifiers[expr]; return ImportSpecifier{ Unknown: {} };
    }
    fn is_path_from_own_directory(expr: ExprId): bool { if (expr < _.path_from_own_dir.len) return _.path_from_own_dir[expr]; return false; }
    fn constant(expr: ExprId): FoldedValue {
        if (expr < _.constants.len) return _.constants[expr]; return FoldedValue{ Unknown: {} };
    }
    fn is_dead_expr(expr: ExprId): bool { if (expr < _.dead_exprs.len) return _.dead_exprs[expr]; return false; }
}
pub struct CacheKeyEntry { key: ExprId, specifier: ImportSpecifier, }
pub struct KnownLoadNameEntry { expr: ExprId, name: Atom, }
pub struct FileAnalysis {
    decisions: Decisions, import_sites: []const ImportSite, alternatives_pool: []const ImportSpecifier, cache_keys: []const CacheKeyEntry,
    known_load_names: []const KnownLoadNameEntry, names_from_data_files: []const Atom,
    fn import_site_index(kind: ImportSiteKind): usize? {
        let i: usize = 0;
        while (i < _.import_sites.len) : (i += 1) { if (_.import_sites[i].kind.eql(kind)) return i; }
        return null;
    }
    fn import_site_of_call(call_expr: ExprId): usize? {
        let i: usize = 0;
        while (i < _.import_sites.len) : (i += 1) {
            if (c := _.import_sites[i].kind.call()) { if (c == call_expr) return i; }
        }
        return null;
    }
    fn alternatives_of(spec: ImportSpecifier): []const ImportSpecifier {
        switch (spec) {
            .OneOf span => {
                const s = @as(usize, span.start); const e = s + @as(usize, span.len);
                if (e <= _.alternatives_pool.len) return _.alternatives_pool[s..e]; return _.alternatives_pool[0..0];
            }
            else => return _.alternatives_pool[0..0],
        }
    }
    fn find_key_stored_in_cache(key: ExprId): ImportSpecifier? {
        for (entry of _.cache_keys) { if (entry.key == key) return entry.specifier; }
        return null;
    }
}
pub struct ResolvedBuiltins {
    has_names_plugin: bool, has_stores_loader_functions: bool, has_loads_unknown_modules: bool, has_hands_on_loader_of_paths: bool,
    exposed_list: []const BuiltinId, mentioned_list: []const BuiltinId, cache_keys: []const KeyOfModuleCache, expr_builtins: []const BuiltinId?,
    fn names_plugin(): bool { return _.has_names_plugin; }
    fn stores_loader_functions(): bool { return _.has_stores_loader_functions; }
    fn loads_unknown_modules(): bool { return _.has_loads_unknown_modules; }
    fn hands_on_loader_of_paths(): bool { return _.has_hands_on_loader_of_paths; }
    fn exposed(): []const BuiltinId { return _.exposed_list; }
    fn mentioned(): []const BuiltinId { return _.mentioned_list; }
    fn keys_taken_out_of_module_cache(): []const KeyOfModuleCache { return _.cache_keys; }
    fn builtin_of_expression(expr: ExprId): BuiltinId? { if (expr < _.expr_builtins.len) return _.expr_builtins[expr]; return null; }
}
pub struct RuntimeModules {
    host_modules: []const []const u8,
    fn resolve_module(name: []const u8, suffix: []const u8): RuntimeResolution? {
        if (suffix.len == 0) {
            for (h of _.host_modules) {
                if (std.mem.eql(u8, h, name)) return RuntimeResolution{ HostValue: {} };
            }
            if (m := RuntimeModule.by_specifier(name)) {
                return RuntimeResolution{ Module: m.registry_id() };
            }
        }
        return null;
    }
    fn has_matching_modules(prefix: []const u8, suffix: []const u8): bool {
        for (entry of BUN_ALIASES) {
            if (std.mem.startsWith(u8, entry.name, prefix) && std.mem.endsWith(u8, entry.name, suffix)) { return true; }
        }
        return false;
    }
}
pub struct ScanInput {
    runtime_modules: RuntimeModules, runs_tests: bool, loads_code_from_disk: bool, data_extensions: []const []const u8, existing_files: []const []const u8,
    fn is_data(path: []const u8): bool {
        for (ext of _.data_extensions) { if (std.mem.endsWith(u8, path, ext)) return true; }
        return std.mem.endsWith(u8, path, ".json") || std.mem.endsWith(u8, path, ".toml") || std.mem.endsWith(u8, path, ".txt");
    }
    fn is_file(path: []const u8): bool {
        for (f of _.existing_files) { if (std.mem.eql(u8, f, path)) return true; }
        return false;
    }
}
pub struct FinishedFile { path: []const u8, hir: HIRFile, bound: Bound, analysis: FileAnalysis, atoms: Interner, resolutions: []const SiteResolution, }
pub struct ParsedSource {
    builtins: ResolvedBuiltins, names: NamedLoads, library_modules_named_in_text_left_to_run_time: []const RuntimeModule,
    ~init() { _.names.~init(); }
}
pub struct CompiledFileEntry {
    file_id: FileId, file_name: []const u8, hir: HIRFile, bound: Bound, analysis: FileAnalysis, code_answers: []const CodeAnswer, has_answers: bool,
    parsed: ParsedSource?, exported_loader_aliases: []const ExportedLoaderAlias,
    ~init() {
        if (_.parsed != null) { _.parsed.?.~init(); }
    }
}
pub struct ExportedLoaderAlias { export_name: Atom, alias: LoaderAlias, }
pub struct FilesView {
    compiled_ids: []const FileId, entries: []CompiledFileEntry, atoms: Interner,
    fn compiled_files(): []const FileId { return _.compiled_ids; }
    fn find_entry(file: FileId): usize? {
        let i: usize = 0;
        while (i < _.entries.len) : (i += 1) { if (_.entries[i].file_id == file) return i; }
        return null;
    }
    fn file_name(file: FileId): []const u8 { if (idx := _.find_entry(file)) return _.entries[idx].file_name; return ""; }
}
pub fn names_plugin(files: FilesView): bool {
    for (file of files.compiled_files()) {
        if (idx := files.find_entry(file)) {
            if (src := files.entries[idx].parsed) { if (src.builtins.names_plugin()) return true; }
        }
    }
    return false;
}
pub fn is_object_handed_on(files: FilesView, object: BuiltinId): bool {
    for (file of files.compiled_files()) {
        if (idx := files.find_entry(file)) {
            if (src := files.entries[idx].parsed) {
                for (exp of src.builtins.exposed()) { if (exp == object) return true; }
            }
        }
    }
    return false;
}
pub fn mentions_plugin(files: FilesView): bool {
    for (file of files.compiled_files()) {
        if (idx := files.find_entry(file)) {
            if (src := files.entries[idx].parsed) {
                for (id of src.builtins.mentioned()) { if (is_plugin_builtin(id)) return true; }
            }
        }
    }
    return false;
}
pub fn may_library_module_begin_with(start: []const u8): bool {
    for (entry of BUN_ALIASES) { if (std.mem.startsWith(u8, entry.name, start)) return true; }
    for (runner of NAMES_OF_TEST_RUNNERS) { if (std.mem.startsWith(u8, runner, start)) return true; }
    return false;
}
pub fn find_why_resolver_takes_name_for_path(analysis: FileAnalysis, atoms: Interner, name: ExprId,): PathAlone? {
    const decisions = analysis.decisions;
    if (made := decisions.find_what_call_made(name)) {
        return switch (made) { .WholePath => .ByTestOfWholePath, .Part => null, };
    }
    if (decisions.is_path_from_own_directory(name)) { return .ByItsStart; }
    switch (decisions.specifier(name)) {
        .Pattern pat => {
            const start = atoms.bytes(pat.prefix); const may_be_name = start.len == 0 || std.mem.startsWith(u8, start, "#") || may_library_module_begin_with(start);
            if (!may_be_name) return .ByItsStart; return null;
        }
        else => return null,
    }
}
fn answers_for_names_itself(builtins: ResolvedBuiltins): bool { return builtins.names_plugin() || builtins.stores_loader_functions(); }
pub fn does_some_file_answer_for_names(files: FilesView): bool {
    for (file of files.compiled_files()) {
        if (idx := files.find_entry(file)) {
            if (src := files.entries[idx].parsed) {
                if (answers_for_names_itself(src.builtins)) return true;
            } else { return true; }
        } else { return true; }
    }
    return false;
}
pub fn is_name_written_out(hir: HIRFile, node: ExprId): bool {
    if (node == EXPR_ID_NONE) return false; const clean = hir.skip_type_assertions(node);
    if (clean >= hir.exprs.len) return false; return switch (hir.exprs[clean].kind) { .String => true, else => false, };
}
pub fn is_name_read_by_transpiler(hir: HIRFile, bound: Bound, decisions: Decisions, kind: ImportSiteKind,): bool {
    * = bound;
    if (call := kind.call()) { if (decisions.is_dead_expr(call)) return false; return call < hir.exprs.len; }
    return true;
}
pub fn is_followed_further_than_bundler(files: FilesView, file: FileId, site: ImportSite,): bool {
    const loads = switch (site.kind) { .ImportCall, .Require, .ImportMetaRequire => true, else => false, }; if (!loads) return false;
    const idx = files.find_entry(file); if (idx == null) return false; const entry = files.entries[idx.?];
    return !is_name_written_out(entry.hir, site.specifier_node)
        || !is_name_read_by_transpiler(entry.hir, entry.bound, entry.analysis.decisions, site.kind);
}
fn byte_slice_less_than(ctx: void, lhs: std.array_list.Managed(u8), rhs: std.array_list.Managed(u8)): bool { * = ctx; return std.mem.lessThan(u8, lhs.items, rhs.items); }
pub fn find_files_followed_further_than_bundler(allocator: std.mem.Allocator, files: FilesView,): std.array_list.Managed(std.array_list.Managed(u8))! {
    let found = std.array_list.Managed(std.array_list.Managed(u8)).init(allocator);
    errdefer { for (*item of found.items) item.deinit(); found.deinit(); }
    if (!names_plugin(files)) return found;
    for (file of files.compiled_files()) {
        const idx = files.find_entry(file); if (idx == null) continue; const entry = files.entries[idx.?]; if (!entry.has_answers) continue;
        const n = @min(entry.analysis.import_sites.len, entry.code_answers.len); let i: usize = 0;
        while (i < n) : (i += 1) {
            const site = entry.analysis.import_sites[i]; if (!is_followed_further_than_bundler(files, file, site)) continue;
            switch (entry.code_answers[i]) {
                .File target => { let copy = std.array_list.Managed(u8).init(allocator); errdefer copy.deinit(); copy.appendSlice(files.file_name(target))?; found.append(copy)?; }
                .Other => {},
            }
        }
    }
    const sort_ctx: void = undefined; std.mem.sort(std.array_list.Managed(u8), found.items, sort_ctx, byte_slice_less_than); let write_idx: usize = 0; let read_idx: usize = 0;
    while (read_idx < found.items.len) : (read_idx += 1) {
        if (write_idx > 0 && std.mem.eql(u8, found.items[write_idx - 1].items, found.items[read_idx].items)) {
            found.items[read_idx].deinit();
        } else {
            if (write_idx != read_idx) { found.items[write_idx] = found.items[read_idx]; }
            write_idx += 1;
        }
    }
    found.shrinkRetainingCapacity(write_idx); return found;
}
pub fn modules_named_in(named: []const NamedModule, argument: ExprId): []const NamedModule {
    let first: usize = 0;
    while (first < named.len && named[first].argument < argument) : (first += 1) {}
    let count: usize = 0;
    while (first + count < named.len && named[first + count].argument == argument) : (count += 1) {}
    return named[first..first + count];
}
fn runtime_module_less_than(ctx: void, lhs: RuntimeModule, rhs: RuntimeModule): bool { * = ctx; return lhs.registry_id() < rhs.registry_id(); }
pub fn sort_modules(modules: *std.array_list.Managed(RuntimeModule)) {
    const sort_ctx: void = undefined; std.mem.sort(RuntimeModule, modules.items, sort_ctx, runtime_module_less_than); let write_idx: usize = 0; let read_idx: usize = 0;
    while (read_idx < modules.items.len) : (read_idx += 1) {
        if (write_idx == 0 || modules.items[write_idx - 1] != modules.items[read_idx]) { modules.items[write_idx] = modules.items[read_idx]; write_idx += 1; }
    }
    modules.shrinkRetainingCapacity(write_idx);
}
fn named_module_less_than(atoms: Interner, lhs: NamedModule, rhs: NamedModule): bool {
    if (lhs.argument != rhs.argument) return lhs.argument < rhs.argument;
    if (lhs.module.registry_id() != rhs.module.registry_id()) { return lhs.module.registry_id() < rhs.module.registry_id(); }
    return std.mem.lessThan(u8, atoms.bytes(lhs.name), atoms.bytes(rhs.name));
}
pub fn sort_named_modules(named: *std.array_list.Managed(NamedModule), atoms: Interner) {
    std.mem.sort(NamedModule, named.items, atoms, named_module_less_than); let write_idx: usize = 0; let read_idx: usize = 0;
    while (read_idx < named.items.len) : (read_idx += 1) {
        if (write_idx == 0 || !named.items[write_idx - 1].eql(named.items[read_idx])) { named.items[write_idx] = named.items[read_idx]; write_idx += 1; }
    }
    named.shrinkRetainingCapacity(write_idx);
}
fn u32_less_than(ctx: void, lhs: u32, rhs: u32): bool { * = ctx; return lhs < rhs; }
fn sort_and_dedup_u32(list: *std.array_list.Managed(u32)) {
    const sort_ctx: void = undefined; std.mem.sort(u32, list.items, sort_ctx, u32_less_than); let write_idx: usize = 0; let read_idx: usize = 0;
    while (read_idx < list.items.len) : (read_idx += 1) {
        if (write_idx == 0 || list.items[write_idx - 1] != list.items[read_idx]) { list.items[write_idx] = list.items[read_idx]; write_idx += 1; }
    }
    list.shrinkRetainingCapacity(write_idx);
}
pub struct UnknownNames {
    modules: std.array_list.Managed(RuntimeModule), written: std.array_list.Managed(RuntimeModule), loads_by_unknown_name: bool, loads_by_path_alone: bool,
    is_answered_otherwise: bool,
    static fn init_empty(allocator: std.mem.Allocator): UnknownNames {
        return UnknownNames{
            modules: std.array_list.Managed(RuntimeModule).init(allocator), written: std.array_list.Managed(RuntimeModule).init(allocator),
            loads_by_unknown_name: false, loads_by_path_alone: false, is_answered_otherwise: false,
        };
    }
    fn add_file(*_, allocator: std.mem.Allocator, application: *FilesView, file: FileId)! {
        const idx = application.find_entry(file); const resolved_unknown = resolve_loads_through_imported_loaders(allocator, application, file)?;
        if (idx == null || application.entries[idx.?].parsed == null) { _.loads_by_unknown_name = true; return; }
        const src = application.entries[idx.?].parsed.?;
        _.loads_by_unknown_name = _.loads_by_unknown_name
            || src.names.loads_by_unknown_name
            || src.builtins.loads_unknown_modules()
            || resolved_unknown;
        _.loads_by_path_alone = _.loads_by_path_alone || src.names.loads_by_path_alone; _.is_answered_otherwise = _.is_answered_otherwise || answers_for_names_itself(src.builtins);
        _.modules.appendSlice(src.library_modules_named_in_text_left_to_run_time)?; _.modules.appendSlice(src.names.passed_for_parameters.items)?;
        _.written.appendSlice(src.names.written_as_values.items)?; _.written.appendSlice(src.names.written_as_keys.items)?;
    }
    ~init() { _.modules.deinit(); _.written.deinit(); }
}
pub fn find_library_modules_that_unknown_names_may_stand_for(allocator: std.mem.Allocator, application: *FilesView,): std.array_list.Managed(RuntimeModule)! {
    let names = UnknownNames.init_empty(allocator);
    for (file of application.compiled_files()) { names.add_file(allocator, application, file)?; }
    let modules = std.array_list.Managed(RuntimeModule).init(allocator); errdefer modules.deinit(); modules.appendSlice(names.modules.items)?;
    if (names.loads_by_unknown_name || (names.loads_by_path_alone && names.is_answered_otherwise)) { modules.appendSlice(names.written.items)?; }
    sort_modules(*modules); return modules;
}
pub struct RequireEntry { key: []const u8, module: RuntimeModule, }
pub fn find_entry_that_require_looks_for(name: []const u8): RequireEntry? {
    const path = alias_get_path(name); if (path == null) return null; const p = path.?; const key = if (std.mem.startsWith(u8, p, "node:")) name else p;
    const module = RuntimeModule.by_specifier(p); if (module == null) return null;
    if (!std.mem.startsWith(u8, key, "node:") && module.? != .Bun) {
        return RequireEntry{ key: key, module: module.? };
    }
    return null;
}
pub fn find_module_looked_up_in_cache(name: []const u8): RuntimeModule? {
    if (entry := find_entry_that_require_looks_for(name)) { return entry.module; }
    return null;
}
pub fn find_library_modules_stored_in_cache(allocator: std.mem.Allocator, files: FilesView, file: FileId,): std.array_list.Managed(RuntimeModule)! {
    let result = std.array_list.Managed(RuntimeModule).init(allocator); errdefer result.deinit(); const idx = files.find_entry(file); if (idx == null) return result;
    const entry = files.entries[idx.?]; if (entry.parsed == null) return result; const src = entry.parsed.?; let spelled = std.array_list.Managed(Atom).init(allocator);
    defer spelled.deinit();
    for (key of src.builtins.keys_taken_out_of_module_cache()) {
        switch (key) {
            .Text text => spelled.append(text)?,
            .Computed expr => {
                if (spec := entry.analysis.find_key_stored_in_cache(expr)) {
                    switch (spec) {
                        .Constant t => spelled.append(t)?,
                        .OneOf => {
                            for (alt of entry.analysis.alternatives_of(spec)) {
                                switch (alt) {
                                    .Constant t => spelled.append(t)?,
                                    else => {},
                                }
                            }
                        }
                        else => {},
                    }
                }
            }
        }
    }
    for (atom of spelled.items) {
        const key_bytes = files.atoms.bytes(atom);
        if (req_entry := find_entry_that_require_looks_for(key_bytes)) {
            if (std.mem.eql(u8, req_entry.key, key_bytes)) { result.append(req_entry.module)?; }
        }
    }
    return result;
}
pub struct ImportRef { import_id: ImportId, export_name: Atom, }
fn find_import_of(files: FilesView, file: FileId, symbol: SymbolId): ImportRef? {
    const idx = files.find_entry(file); if (idx == null) return null; const entry = files.entries[idx.?]; const info = entry.bound.symbol(symbol);
    for (declaration of info.decls) {
        switch (declaration) {
            .ImportSpec spec_id => {
                if (spec_id < entry.hir.import_specs.len) {
                    const spec = entry.hir.import_specs[spec_id];
                    if (!spec.type_only) {
                        return ImportRef{ import_id: spec.import_id, export_name: spec.imported };
                    }
                }
            }
            .ImportDefault imp => {
                return ImportRef{ import_id: imp, export_name: KNOWN_DEFAULT };
            }
            else => {},
        }
    }
    return null;
}
pub struct FileSymbolPair { file: FileId, symbol: SymbolId, }
fn resolve_exported_loader_alias_in_entry(entry: CompiledFileEntry, export_name: Atom): LoaderAlias? {
    for (item of entry.exported_loader_aliases) { if (item.export_name == export_name) return item.alias; }
    return null;
}
fn imports_loader(allocator: std.mem.Allocator, files: FilesView, start_file: FileId, start_symbol: SymbolId): bool! {
    let followed = std.array_list.Managed(FileSymbolPair).init(allocator); defer followed.deinit(); let cur_file = start_file; let cur_symbol = start_symbol;
    while (true) {
        let seen = false;
        for (pair of followed.items) {
            if (pair.file == cur_file && pair.symbol == cur_symbol) { seen = true; break; }
        }
        if (seen) break; followed.append(FileSymbolPair{ file: cur_file, symbol: cur_symbol })?;
        const imp_ref = find_import_of(files, cur_file, cur_symbol); if (imp_ref == null) return false; const idx = files.find_entry(cur_file); if (idx == null) return false;
        const entry = files.entries[idx.?]; const kind = ImportSiteKind{ Import: imp_ref.?.import_id };
        const site = entry.analysis.import_site_index(kind); if (site == null || !entry.has_answers || site.? >= entry.code_answers.len) return false;
        const exporter = switch (entry.code_answers[site.?]) { .File f => f, .Other => return false, }; const exp_idx = files.find_entry(exporter);
        if (exp_idx == null) return false; const exp_entry = files.entries[exp_idx.?];
        if (alias := resolve_exported_loader_alias_in_entry(exp_entry, imp_ref.?.export_name)) {
            switch (alias) {
                .Local => return true,
                .Import next_sym => { cur_file = exporter; cur_symbol = next_sym; }
            }
        } else { return false; }
    }
    return false;
}
pub fn resolve_loads_through_imported_loaders(allocator: std.mem.Allocator, files: *FilesView, file: FileId,): bool! {
    const idx = files.find_entry(file); if (idx == null) return false; if (files.entries[idx.?].parsed == null) return false;
    if (files.entries[idx.?].parsed.?.names.passed_to_imports.items.len == 0
        && files.entries[idx.?].parsed.?.names.imports_given_unknown_names.items.len == 0)
    { return false; }
    if (cached := files.entries[idx.?].parsed.?.names.through_imported_loaders) { return cached.gives_unknown_name; }
    let loader_cache_keys = std.array_list.Managed(SymbolId).init(allocator); defer loader_cache_keys.deinit();
    let loader_cache_vals = std.array_list.Managed(bool).init(allocator); defer loader_cache_vals.deinit();
    let modules = std.array_list.Managed(NamedModule).init(allocator); errdefer modules.deinit(); modules.appendSlice(files.entries[idx.?].parsed.?.names.modules.items)?;
    for (pair of files.entries[idx.?].parsed.?.names.passed_to_imports.items) {
        let found_val: bool? = null; let k: usize = 0;
        while (k < loader_cache_keys.items.len) : (k += 1) {
            if (loader_cache_keys.items[k] == pair.symbol) { found_val = loader_cache_vals.items[k]; break; }
        }
        let is_ldr = false;
        if (v := found_val) {
            is_ldr = v;
        } else { is_ldr = imports_loader(allocator, files.*, file, pair.symbol)?; loader_cache_keys.append(pair.symbol)?; loader_cache_vals.append(is_ldr)?; }
        if (is_ldr) { modules.append(pair.module)?; }
    }
    sort_named_modules(*modules, files.atoms); let gives_unknown = false;
    for (callee of files.entries[idx.?].parsed.?.names.imports_given_unknown_names.items) {
        let found_val: bool? = null; let k: usize = 0;
        while (k < loader_cache_keys.items.len) : (k += 1) {
            if (loader_cache_keys.items[k] == callee) { found_val = loader_cache_vals.items[k]; break; }
        }
        let is_ldr = false;
        if (v := found_val) {
            is_ldr = v;
        } else { is_ldr = imports_loader(allocator, files.*, file, callee)?; loader_cache_keys.append(callee)?; loader_cache_vals.append(is_ldr)?; }
        if (is_ldr) { gives_unknown = true; break; }
    }
    files.entries[idx.?].parsed.?.names.through_imported_loaders = LoadsThroughImportedLoaders{ modules: modules, gives_unknown_name: gives_unknown, }; return gives_unknown;
}
pub fn load_argument_of(kind: ImportSiteKind): LoadArgument? {
    return switch (kind) {
        .ImportCall, .Require, .ImportMetaRequire, .ImportByTestRunner, .RequireByTestRunner => .ModuleOrPath,
        .GetBuiltinModule => .LibraryModule,
        .JsxRuntime, .JsxPackage, .Import, .ExportFrom, .ExportStar, .ImportEquals, .RequireResolve, .ImportMetaResolve, .MockModule => null,
    };
}
fn find_module(input: ScanInput, atoms: Interner, name: Atom): RuntimeModule? {
    if (res := input.runtime_modules.resolve_module(atoms.bytes(name), "")) {
        return switch (res) { .Module id => RuntimeModule.from_registry_id(id), .HostValue => null, };
    }
    return null;
}
fn is_one_word(text: []const u8): bool {
    for (b of text) { if (!std.ascii.isAlphanumeric(b)) return false; }
    return true;
}
fn find_module_spelled_as_key(input: ScanInput, atoms: Interner, key: PropKey): RuntimeModule? {
    switch (key) {
        .Name name => {
            if (!is_one_word(atoms.bytes(name))) { return find_module(input, atoms, name); }
            return null;
        }
        else => return null,
    }
}
pub fn find_modules_spelled_as_keys_in_data(allocator: std.mem.Allocator, request: FinishedFile, input: ScanInput,): std.array_list.Managed(RuntimeModule)! {
    let modules = std.array_list.Managed(RuntimeModule).init(allocator); errdefer modules.deinit();
    for (prop of request.hir.props) {
        if (m := find_module_spelled_as_key(input, request.atoms, prop.key)) { modules.append(m)?; }
    }
    sort_modules(*modules); return modules;
}
pub fn find_modules_spelled_in_data(allocator: std.mem.Allocator, request: FinishedFile, input: ScanInput,): std.array_list.Managed(RuntimeModule)! {
    let modules = std.array_list.Managed(RuntimeModule).init(allocator); errdefer modules.deinit(); let i: usize = 0;
    while (i < request.hir.exprs.len) : (i += 1) {
        const expr_id = @as(ExprId, @intCast(i));
        switch (request.hir.exprs[i].kind) {
            .String text => {
                if (is_written_as_value(request, expr_id)) {
                    if (m := find_module(input, request.atoms, text)) { modules.append(m)?; }
                }
            }
            else => {},
        }
    }
    sort_modules(*modules); return modules;
}
pub fn is_in_node_modules(path: []const u8): bool {
    return std.mem.indexOf(u8, path, "/node_modules/") != null
        || std.mem.indexOf(u8, path, "\\node_modules\\") != null
        || std.mem.startsWith(u8, path, "node_modules/");
}
pub fn is_relative_path(specifier: []const u8): bool {
    return std.mem.startsWith(u8, specifier, "./")
        || std.mem.startsWith(u8, specifier, "../")
        || std.mem.eql(u8, specifier, ".")
        || std.mem.eql(u8, specifier, "..");
}
pub fn is_absolute_path(specifier: []const u8): bool {
    if (specifier.len == 0) return false; if (specifier[0] == '/') return true;
    if (specifier.len >= 3 && std.ascii.isAlphabetic(specifier[0]) && specifier[1] == ':' && (specifier[2] == '\\' || specifier[2] == '/')) { return true; }
    return false;
}
fn is_path_that_program_may_write(importer: []const u8, specifier: []const u8): bool {
    const starts = std.mem.startsWith(u8, specifier, "./")
        || std.mem.startsWith(u8, specifier, "../")
        || std.mem.startsWith(u8, specifier, "/");
    return starts && !is_in_node_modules(importer);
}
fn may_find_file_later(input: ScanInput, site: ImportSite): bool {
    return switch (site.kind) { .ImportCall, .Require, .ImportMetaRequire => site.specifier_node != EXPR_ID_NONE, .Import, .ExportFrom, .ExportStar => input.runs_tests, else => false, };
}
fn may_be_written_specifier(request: FinishedFile, input: ScanInput, spec: ImportSpecifier): bool {
    return switch (spec) { .Constant text => is_path_that_program_may_write(request.path, request.atoms.bytes(text)) && !input.is_data(request.atoms.bytes(text)), else => false, };
}
fn is_spelled_in_candidates(spellings: []const CandidateSpelling, text: []const u8): bool {
    let lo: usize = 0; let hi: usize = spellings.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2; const ord = std.mem.order(u8, spellings[mid].text, text); if (ord == .eq) return true;
        if (ord == .lt) {
            lo = mid + 1;
        } else { hi = mid; }
    }
    return false;
}
fn names_file_missing_at_build(request: FinishedFile, input: ScanInput, site: ImportSite, resolution: SiteResolution,): bool {
    if (!may_find_file_later(input, site)) return false;
    switch (resolution) {
        .Constant code_res => {
            switch (code_res) {
                .External ext => {
                    if (ext.kind != .UncompiledCode) return false;
                    return is_absolute_path(ext.specifier)
                        && std.mem.indexOfScalar(u8, ext.specifier, '?') == null
                        && !input.is_data(ext.specifier)
                        && !input.is_file(ext.specifier);
                }
                .NotFound failure => { if (failure != .ModuleNotFound) return false; return may_be_written_specifier(request, input, site.specifier); }
                else => return false,
            }
        }
        .Computed comp => {
            switch (comp) {
                .Candidates spellings => {
                    const alts = request.analysis.alternatives_of(site.specifier);
                    for (alt of alts) {
                        if (!may_be_written_specifier(request, input, alt)) continue;
                        const spelled = switch (alt) { .Constant t => is_spelled_in_candidates(spellings, request.atoms.bytes(t)), else => false, }; if (!spelled) return true;
                    }
                    return false;
                }
                .Other => return false,
            }
        }
    }
}
fn names_data_missing_at_build(request: FinishedFile, input: ScanInput, site: ImportSite, resolution: SiteResolution,): bool {
    const is_not_found = switch (resolution) {
        .Constant c => switch (c) { .NotFound f => f == .ModuleNotFound, else => false, },
        .Computed => false,
    }; if (!is_not_found || !may_find_file_later(input, site)) return false;
    return switch (site.specifier) { .Constant text => is_path_that_program_may_write(request.path, request.atoms.bytes(text)) && input.is_data(request.atoms.bytes(text)), else => false, };
}
pub fn constant_text(request: FinishedFile, expression: ExprId): Atom? {
    return switch (request.analysis.decisions.constant(expression)) {
        .Constant c => switch (c) { .String t => t, .Other => null },
        .ConstantOutsideDeadZone c => switch (c) { .String t => t, .Other => null },
        .Unknown => null,
    };
}
fn is_left_operand_of_sum(request: FinishedFile, expression: ExprId): bool {
    const above = switch (request.bound.parent_of_expr(expression)) { .Expr e => e, else => return false, }; if (above >= request.hir.exprs.len) return false;
    return switch (request.hir.exprs[above].kind) { .Binary b => b.op == .Add && b.left == expression, else => false, };
}
pub fn is_part_of_longer_text(request: FinishedFile, expression: ExprId): bool {
    const above = switch (request.bound.parent_of_expr(expression)) { .Expr e => e, else => return false, }; if (above >= request.hir.exprs.len) return false;
    return switch (request.hir.exprs[above].kind) { .Binary b => b.op == .Add, .Template => true, else => false, };
}
pub fn is_made_of_texts(request: FinishedFile, expression: ExprId): bool {
    if (expression >= request.hir.exprs.len) return false;
    return switch (request.hir.exprs[expression].kind) { .String, .Template => true, .Binary b => b.op == .Add && constant_text(request, expression) != null, else => false, };
}
pub struct ExprAtomPair { expr: ExprId, text: Atom, }
fn find_whole_text(request: FinishedFile, part: ExprId, text: Atom): ExprAtomPair {
    let whole = ExprAtomPair{ expr: part, text: text }; let reached = part;
    while (true) {
        const above = switch (request.bound.parent_of_expr(reached)) { .Expr e => e, else => break, }; if (above >= request.hir.exprs.len) break;
        let last_made: ExprId? = null; let is_binary = false;
        switch (request.hir.exprs[above].kind) {
            .Binary b => { if (b.op != .Add) break; is_binary = true; last_made = if (is_made_of_texts(request, b.right)) b.right else b.left; }
            .Template exprs => {
                const items = request.hir.ids(exprs); let idx = items.len;
                while (idx > 0) {
                    idx -= 1;
                    if (is_made_of_texts(request, items[idx])) { last_made = items[idx]; break; }
                }
            }
            else => break,
        }
        if (last_made == null || last_made.? != reached) break;
        if (t := constant_text(request, above)) {
            whole = ExprAtomPair{ expr: above, text: t };
        } else if (!(is_binary && is_left_operand_of_sum(request, above))) { break; }
        reached = above;
    }
    return whole;
}
fn is_fully_known_load_argument(analysis: FileAnalysis, call: ExprId, argument: ExprId): bool {
    const index = analysis.import_site_of_call(call); if (index == null) return false; const site = analysis.import_sites[index.?];
    if (site.specifier_node != argument || site.is_host_value || load_argument_of(site.kind) == null) { return false; }
    switch (site.specifier) {
        .Constant => return true,
        .OneOf => {
            for (alt of analysis.alternatives_of(site.specifier)) {
                const is_const = switch (alt) { .Constant => true, else => false }; if (!is_const) return false;
            }
            return true;
        }
        else => return false,
    }
}
fn is_written_as_key(request: FinishedFile, expression: ExprId): bool {
    return switch (request.bound.parent_of_expr(expression)) {
        .PropKey, .MemberKey, .MethodKey => true,
        .Expr above => {
            if (above >= request.hir.exprs.len) return false; return switch (request.hir.exprs[above].kind) { .Index idx => idx.index == expression, else => false, };
        }
        else => false,
    };
}
pub fn is_written_as_value(request: FinishedFile, start_expression: ExprId): bool {
    let expression = start_expression;
    while (true) {
        const above = switch (request.bound.parent_of_expr(expression)) {
            .Expr a => a,
            .Stmt statement => {
                if (statement >= request.hir.stmts.len) return false;
                return switch (request.hir.stmts[statement].kind) { .Return, .Throw, .ExportDefault, .ExportAssign => true, .Other => false, };
            }
            .VarInit, .ParamDefault, .PatPropDefault, .PatElemDefault, .Prop, .MemberInit, .FnBody, .EnumInit => return true,
            else => return false,
        }; if (above >= request.hir.exprs.len) return true;
        switch (request.hir.exprs[above].kind) {
            .As, .Satisfies, .AsConst, .NonNull => expression = above,
            .Binary b => {
                if (b.op == .Comma && b.left == expression) return false;
                if (b.op == .And || b.op == .Or || b.op == .Nullish || b.op == .Comma) {
                    expression = above;
                } else if (b.op == .Add && constant_text(request, above) == null) {
                    return true;
                } else { return false; }
            }
            .Cond c => { if (c.test_expr == expression) return false; expression = above; }
            .Unary => return false,
            .Template => { if (constant_text(request, above) == null) return true; return false; }
            .Index idx => { if (idx.index == expression) return false; return true; }
            .Dot d => { if (d.obj != expression) return false; return true; }
            .Call, .ImportCall => { if (is_fully_known_load_argument(request.analysis, above, expression)) return false; return true; }
            else => return true,
        }
    }
}
fn push_properties_that_hold(hir: HIRFile, bound: Bound, start_value: ExprId, properties: *std.array_list.Managed(Atom),)! {
    let value = start_value;
    while (true) {
        let found_name: Atom? = null; let next_above: ExprId? = null;
        switch (bound.parent_of_expr(value)) {
            .Prop prop => {
                if (prop < hir.props.len && hir.props[prop].kind != .Spread) {
                    found_name = hir.props[prop].key.name();
                } else { return; }
            }
            .MemberInit member => {
                if (member < hir.members.len) {
                    found_name = hir.members[member].key.name();
                } else { return; }
            }
            .Expr above => {
                if (above >= hir.exprs.len) return;
                switch (hir.exprs[above].kind) {
                    .Assign a => {
                        if (!a.has_op && a.value == value) {
                            const tgt = hir.skip_type_assertions(a.target);
                            if (tgt < hir.exprs.len) {
                                switch (hir.exprs[tgt].kind) {
                                    .Dot d => found_name = d.name,
                                    else => {},
                                }
                            }
                            next_above = above;
                        } else { return; }
                    }
                    else => { return; },
                }
            }
            else => { return; },
        }
        if (name := found_name) {
            let exists = false;
            for (p of properties.items) {
                if (p == name) { exists = true; break; }
            }
            if (!exists) properties.append(name)?;
        }
        if (above := next_above) {
            value = above;
        } else { return; }
    }
}
pub struct ParamLoadMatch { function: FnId, place: u32, requires: bool, }
fn find_parameter_named(hir: HIRFile, bound: Bound, name: ExprId): ParamLoadMatch? {
    if (name >= hir.exprs.len) return null;
    switch (hir.exprs[name].kind) {
        .Ident => {},
        else => return null,
    }
    const sym = switch (bound.binding(name)) { .Symbol s => s, else => return null, }; let i: usize = 0;
    while (i < bound.fns.len) : (i += 1) {
        if (bound.declared_fn_symbol(@as(FnId, @intCast(i))) == sym) {
            return ParamLoadMatch{ function: @as(FnId, @intCast(i)), place: 0, requires: false };
        }
    }
    return null;
}
fn find_parameter_that_names_load(request: FinishedFile, site: ImportSite): ParamLoadMatch? {
    const requires = switch (site.kind) { .Require, .ImportMetaRequire => true, else => false, }; const is_import_call = switch (site.kind) { .ImportCall => true, else => false, };
    const loads = requires || is_import_call; if (!loads || !site.specifier.is_unknown()) return null; const name = request.hir.skip_type_assertions(site.specifier_node);
    if (found := find_parameter_named(request.hir, request.bound, name)) {
        return ParamLoadMatch{ function: found.function, place: found.place, requires: requires };
    }
    return null;
}
pub struct WrittenIdentBucket {
    name: Atom, exprs: std.array_list.Managed(ExprId),
    ~init() { _.exprs.deinit(); }
}
pub struct WrittenNamesCache {
    initialized: bool, buckets: std.array_list.Managed(WrittenIdentBucket),
    static fn init_empty(allocator: std.mem.Allocator): WrittenNamesCache {
        return WrittenNamesCache{ initialized: false, buckets: std.array_list.Managed(WrittenIdentBucket).init(allocator), };
    }
    fn ensure_init(*_, allocator: std.mem.Allocator, hir: HIRFile)! {
        if (_.initialized) return; _.initialized = true; let i: usize = 0;
        while (i < hir.exprs.len) : (i += 1) {
            switch (hir.exprs[i].kind) {
                .Ident name => {
                    let found_idx: usize? = null; let b: usize = 0;
                    while (b < _.buckets.items.len) : (b += 1) {
                        if (_.buckets.items[b].name == name) { found_idx = b; break; }
                    }
                    if (idx := found_idx) {
                        _.buckets.items[idx].exprs.append(@as(ExprId, @intCast(i)))?;
                    } else {
                        let list = std.array_list.Managed(ExprId).init(allocator); errdefer list.deinit();
                        list.append(@as(ExprId, @intCast(i)))?; _.buckets.append(WrittenIdentBucket{ name: name, exprs: list })?;
                    }
                }
                else => {},
            }
        }
    }
    fn get(name: Atom): []const ExprId {
        for (bucket of _.buckets.items) { if (bucket.name == name) return bucket.exprs.items; }
        const empty_ids: [0]ExprId = undefined; return empty_ids[0..0];
    }
    ~init() { for (*b of _.buckets.items) b.exprs.deinit(); _.buckets.deinit(); }
}
fn find_loads_under_parameter(allocator: std.mem.Allocator, request: FinishedFile, site: ImportSite, written_names: *WrittenNamesCache,): std.array_list.Managed(LoadUnderParameter)! {
    let out = std.array_list.Managed(LoadUnderParameter).init(allocator); errdefer out.deinit();
    const matched = find_parameter_that_names_load(request, site); if (matched == null) return out; const m = matched.?; written_names.ensure_init(allocator, request.hir)?;
    let properties = std.array_list.Managed(Atom).init(allocator); defer properties.deinit(); const kind = request.hir.runtime_function_kind(m.function);
    if (m.function < request.bound.fns.len) {
        const owner = request.bound.fns[m.function].owner;
        switch (owner) {
            .Member member => {
                if (kind == .Method && member < request.hir.members.len) {
                    if (name := request.hir.members[member].key.name()) {
                        let exists = false;
                        for (p of properties.items) {
                            if (p == name) { exists = true; break; }
                        }
                        if (!exists) properties.append(name)?;
                    }
                }
            }
            .Expr value => {
                if (kind == .Expr || kind == .Arrow || kind == .Method) { push_properties_that_hold(request.hir, request.bound, value, *properties)?; }
            }
            .Other => {},
        }
    }
    for (prop of properties.items) {
        out.append(LoadUnderParameter{
            property: prop, place: m.place, requires: m.requires,
        })?;
    }
    return out;
}
fn find_symbol_of_function(request: FinishedFile, function: FnId): SymbolId? {
    if (function < request.hir.fns.len && request.hir.fns[function].kind == .Decl) { return request.bound.declared_fn_symbol(function); }
    if (function >= request.bound.fns.len) return null; const value = switch (request.bound.fns[function].owner) { .Expr v => v, else => return null, };
    const declaration = switch (request.bound.parent_of_expr(value)) { .VarInit d => d, else => return null, }; if (declaration >= request.hir.var_decls.len) return null;
    const pattern = request.hir.var_decls[declaration].pat; if (pattern >= request.hir.pats.len) return null;
    const is_ident = switch (request.hir.pats[pattern].kind) { .Ident => true, .Other => false }; if (!is_ident) return null;
    return switch (request.bound.initialized_binding(pattern)) { .Symbol sym => sym, else => null, };
}
fn find_site_of_require(request: FinishedFile, raw_value: ExprId): u32? {
    const value = request.hir.skip_type_assertions(raw_value); const site = request.analysis.import_site_of_call(value);
    if (site == null) return null; const requires = switch (request.analysis.import_sites[site.?].kind) { .Require, .ImportMetaRequire => true, else => false, };
    if (requires) return @as(u32, @intCast(site.?)); return null;
}
fn find_initial_value(request: FinishedFile, name: ExprId): BindingInitializer? {
    if (name >= request.hir.exprs.len) return null; const is_ident = switch (request.hir.exprs[name].kind) { .Ident => true, else => false };
    if (!is_ident) return null;
    return switch (request.bound.binding(name)) {
        .Symbol sym => {
            if (request.bound.is_stable_binding(sym)) { return request.bound.binding_initializer(sym); }
            return null;
        }
        else => null,
    };
}
fn find_site_behind(request: FinishedFile, raw_value: ExprId): u32? {
    const value = request.hir.skip_type_assertions(raw_value);
    if (value < request.hir.exprs.len) {
        const is_ident = switch (request.hir.exprs[value].kind) { .Ident => true, else => false };
        if (is_ident) {
            switch (request.bound.binding(value)) {
                .Symbol sym => {
                    const info = request.bound.symbol(sym);
                    for (declaration of info.decls) {
                        const imp_kind: ImportSiteKind? = switch (declaration) {
                            .ImportDefault imp => ImportSiteKind{ Import: imp },
                            .ImportNamespace imp => ImportSiteKind{ Import: imp },
                            .ImportEquals imp => ImportSiteKind{ ImportEquals: imp },
                            else => null,
                        };
                        if (ik := imp_kind) {
                            if (s := request.analysis.import_site_index(ik)) { return @as(u32, @intCast(s)); }
                            return null;
                        }
                    }
                }
                else => {},
            }
        }
    }
    if (init_val := find_initial_value(request, value)) {
        switch (init_val) { .Expression held => return find_site_of_require(request, held), else => return find_site_of_require(request, value), }
    }
    return find_site_of_require(request, value);
}
pub struct CalledProperty { property: Atom, loaded_at: u32?, }
fn find_properties_called(allocator: std.mem.Allocator, request: FinishedFile, raw_callee: ExprId,): std.array_list.Managed(CalledProperty)! {
    let called = std.array_list.Managed(CalledProperty).init(allocator); errdefer called.deinit(); let callee = request.hir.skip_type_assertions(raw_callee);
    if (callee < request.hir.exprs.len) {
        switch (request.hir.exprs[callee].kind) {
            .Binary b => {
                if (b.op == .Comma) { callee = request.hir.skip_type_assertions(b.right); }
            }
            else => {},
        }
    }
    if (site := find_site_of_require(request, callee)) {
        called.append(CalledProperty{ property: KNOWN_EXPORTS, loaded_at: site })?; return called;
    }
    if (callee >= request.hir.exprs.len) return called;
    switch (request.hir.exprs[callee].kind) {
        .Dot d => {
            called.append(CalledProperty{ property: d.name, loaded_at: find_site_behind(request, d.obj) })?;
            if (d.name == KNOWN_DEFAULT) {
                if (init_val := find_initial_value(request, request.hir.skip_type_assertions(d.obj))) {
                    switch (init_val) {
                        .Expression raw_held => {
                            const held = request.hir.skip_type_assertions(raw_held); let site = find_site_of_require(request, held);
                            if (site == null && held < request.hir.exprs.len) {
                                switch (request.hir.exprs[held].kind) {
                                    .Call call_id => {
                                        if (call_id < request.hir.calls.len) {
                                            const args = request.hir.ids(request.hir.calls[call_id].args);
                                            if (args.len > 0) { site = find_site_of_require(request, args[0]); }
                                        }
                                    }
                                    else => {},
                                }
                            }
                            if (s := site) {
                                called.append(CalledProperty{ property: KNOWN_EXPORTS, loaded_at: s })?;
                            }
                        }
                        else => {},
                    }
                }
            }
            return called;
        }
        .Ident => {},
        else => return called,
    }
    const sym = switch (request.bound.binding(callee)) { .Symbol s => s, else => return called, }; const info = request.bound.symbol(sym);
    for (declaration of info.decls) {
        let imp_kind: ImportSiteKind? = null; let name: Atom? = null;
        switch (declaration) {
            .ImportSpec spec_id => {
                if (spec_id < request.hir.import_specs.len) {
                    const sp = request.hir.import_specs[spec_id]; imp_kind = ImportSiteKind{ Import: sp.import_id };
                    name = sp.imported;
                }
            }
            .ImportDefault imp => {
                imp_kind = ImportSiteKind{ Import: imp }; name = KNOWN_DEFAULT;
            }
            .ImportEquals imp => {
                imp_kind = ImportSiteKind{ ImportEquals: imp }; name = null;
            }
            else => continue,
        }
        if (ik := imp_kind) {
            const site_opt = request.analysis.import_site_index(ik); const site_u32: u32? = if (site_opt != null) @as(u32, @intCast(site_opt.?)) else null;
            if (n := name) {
                called.append(CalledProperty{ property: n, loaded_at: site_u32 })?;
            }
            const is_whole = name == null || name.? == KNOWN_DEFAULT;
            if (is_whole && site_u32 != null) {
                called.append(CalledProperty{ property: KNOWN_EXPORTS, loaded_at: site_u32 })?;
            }
            return called;
        }
    }
    if (init_val := find_initial_value(request, callee)) {
        switch (init_val) {
            .PatternProperty pp => {
                if (pp.path.len > 0) {
                    if (site := find_site_behind(request, pp.source)) {
                        const loaded_at: u32? = if (pp.path.len == 1) site else null; called.append(CalledProperty{ property: pp.path[pp.path.len - 1], loaded_at: loaded_at })?;
                    }
                }
            }
            .Expression raw_val => {
                const val = request.hir.skip_type_assertions(raw_val);
                if (site := find_site_of_require(request, val)) {
                    called.append(CalledProperty{ property: KNOWN_EXPORTS, loaded_at: site })?;
                } else if (val < request.hir.exprs.len) {
                    switch (request.hir.exprs[val].kind) {
                        .Dot d => {
                            if (site := find_site_behind(request, d.obj)) {
                                called.append(CalledProperty{ property: d.name, loaded_at: site })?;
                            }
                        }
                        else => {},
                    }
                }
            }
            .None => {},
        }
    }
    return called;
}
fn stands_at_top_in_front_of_imports(request: FinishedFile, call: ExprId): bool {
    let statement: StmtId = 0; let stands_alone = false;
    switch (request.bound.parent_of_expr(call)) {
        .Stmt s => {
            statement = s;
            if (s < request.hir.stmts.len) {
                stands_alone = switch (request.hir.stmts[s].kind) { .Expr => true, else => false };
            }
        }
        .VarInit decl_id => {
            if (decl_id < request.bound.var_stmt.len) { statement = request.bound.var_stmt[decl_id]; stands_alone = true; }
        }
        else => return false,
    }
    if (!stands_alone) return false; const is_file_parent = switch (request.bound.parent_of_stmt(statement)) { .File => true, else => false };
    if (!is_file_parent || request.analysis.decisions.is_dead_expr(call)) return false; const call_pos = if (call < request.hir.exprs.len) request.hir.exprs[call].pos else 0;
    for (site of request.analysis.import_sites) {
        switch (site.kind) {
            .ImportCall imp => { const imp_pos = if (imp < request.hir.exprs.len) request.hir.exprs[imp].pos else 0; if (!(call_pos < imp_pos)) return false; }
            else => {},
        }
    }
    return true;
}
fn is_own_require(hir: HIRFile, bound: Bound, expression: ExprId): bool {
    if (expression >= hir.exprs.len) return false; const is_ident = switch (hir.exprs[expression].kind) { .Ident => true, else => false };
    return is_ident && bound.binding(expression).eql_cjs(.Require);
}
fn is_made_with_own_require(request: FinishedFile, callee: ExprId): bool {
    let made = callee;
    if (init_val := find_initial_value(request, callee)) {
        switch (init_val) {
            .Expression v => made = request.hir.skip_type_assertions(v),
            else => {},
        }
    }
    if (made >= request.hir.exprs.len) return false; const call_id = switch (request.hir.exprs[made].kind) { .Call c => c, else => return false, };
    if (call_id >= request.hir.calls.len) return false;
    for (arg of request.hir.ids(request.hir.calls[call_id].args)) {
        if (is_own_require(request.hir, request.bound, request.hir.skip_type_assertions(arg))) { return true; }
    }
    return false;
}
pub fn is_url_with_code(text: []const u8): bool { return std.mem.startsWith(u8, text, "data:") || std.mem.startsWith(u8, text, "blob:"); }
pub struct PendingNameExpr { expr: ExprId, is_passed: bool, }
pub struct FoundContents {
    names: NamedLoads, urls_with_code: std.array_list.Managed(Atom),
    static fn init_empty(allocator: std.mem.Allocator): FoundContents {
        return FoundContents{ names: NamedLoads.init_empty(allocator), urls_with_code: std.array_list.Managed(Atom).init(allocator), };
    }
    ~init() { _.names.~init(); _.urls_with_code.deinit(); }
}
pub struct ContentsScan {
    allocator: std.mem.Allocator, request: FinishedFile, input: ScanInput, builtins: ResolvedBuiltins, found: FoundContents, written_names: WrittenNamesCache,
    mentions_of_require: std.array_list.Managed(ExprId), reads_create_require: bool, loader_alias_exprs: []const ExprId,
    loader_alias_kinds: []const LoaderAlias,
    static fn init(allocator: std.mem.Allocator, request: FinishedFile, input: ScanInput, builtins: ResolvedBuiltins,): ContentsScan {
        const empty_exprs: [0]ExprId = undefined; const empty_aliases: [0]LoaderAlias = undefined;
        return ContentsScan{
            allocator: allocator, request: request, input: input, builtins: builtins, found: FoundContents.init_empty(allocator),
            written_names: WrittenNamesCache.init_empty(allocator), mentions_of_require: std.array_list.Managed(ExprId).init(allocator),
            reads_create_require: false, loader_alias_exprs: empty_exprs[0..0], loader_alias_kinds: empty_aliases[0..0],
        };
    }
    fn resolve_loader_alias(callee: ExprId): LoaderAlias? {
        const n = @min(_.loader_alias_exprs.len, _.loader_alias_kinds.len); let i: usize = 0;
        while (i < n) : (i += 1) { if (_.loader_alias_exprs[i] == callee) return _.loader_alias_kinds[i]; }
        return null;
    }
    fn add_names_in(*_, argument: ExprId, follows_parameters: bool): bool! {
        let has_unknown_name = false; let followed = std.array_list.Managed(SymbolId).init(_.allocator);
        defer followed.deinit(); let pending = std.array_list.Managed(PendingNameExpr).init(_.allocator);
        defer pending.deinit(); pending.append(PendingNameExpr{ expr: argument, is_passed: false })?;
        while (pending.items.len > 0) {
            const item = pending.pop().?; const expression = _.request.hir.skip_type_assertions(item.expr); if (_.request.analysis.decisions.is_dead_expr(expression)) continue;
            switch (_.request.analysis.decisions.constant(expression)) {
                .Constant c => {
                    switch (c) {
                        .String name => {
                            if (module := find_module(_.input, _.request.atoms, name)) {
                                if (item.is_passed) {
                                    _.found.names.passed_for_parameters.append(module)?;
                                } else {
                                    _.found.names.modules.append(NamedModule{
                                        argument: argument, name: name, module: module,
                                    })?;
                                }
                            }
                        }
                        .Other => {},
                    }
                }
                .ConstantOutsideDeadZone c => {
                    switch (c) {
                        .String name => {
                            if (module := find_module(_.input, _.request.atoms, name)) {
                                if (item.is_passed) {
                                    _.found.names.passed_for_parameters.append(module)?;
                                } else {
                                    _.found.names.modules.append(NamedModule{
                                        argument: argument, name: name, module: module,
                                    })?;
                                }
                            }
                        }
                        .Other => {},
                    }
                }
                .Unknown => {
                    if (expression >= _.request.hir.exprs.len) { has_unknown_name = true; continue; }
                    switch (_.request.hir.exprs[expression].kind) {
                        .Cond cond => {
                            const br = _.request.hir.branches(cond.branches_idx); pending.append(PendingNameExpr{ expr: br.yes, is_passed: item.is_passed })?;
                            pending.append(PendingNameExpr{ expr: br.no, is_passed: item.is_passed })?;
                        }
                        .Ident => {
                            if (follows_parameters) {
                                switch (_.request.bound.binding(expression)) {
                                    .Symbol param => {
                                        let seen = false;
                                        for (f of followed.items) {
                                            if (f == param) { seen = true; break; }
                                        }
                                        if (!seen) { followed.append(param)?; has_unknown_name = true; }
                                    }
                                    else => has_unknown_name = true,
                                }
                            } else { has_unknown_name = true; }
                        }
                        else => has_unknown_name = true,
                    }
                }
            }
        }
        return has_unknown_name;
    }
    fn look_at_site(*_, index: usize)! {
        if (index >= _.request.analysis.import_sites.len) return; const site = _.request.analysis.import_sites[index];
        if (call := site.kind.call()) { if (_.request.analysis.decisions.is_dead_expr(call)) return; }
        switch (site.kind) {
            .Require value => {
                switch (_.request.bound.parent_of_expr(value)) {
                    .Expr above => {
                        if (above < _.request.hir.exprs.len) {
                            switch (_.request.hir.exprs[above].kind) {
                                .Assign a => {
                                    if (!a.has_op && a.value == value && a.target < _.request.hir.exprs.len) {
                                        switch (_.request.hir.exprs[a.target].kind) {
                                            .Dot d => {
                                                if (d.name == KNOWN_EXPORTS && _.request.bound.binding(d.obj).eql_cjs(.Module)) {
                                                    _.found.names.whole_exports_at = @as(u32, @intCast(index));
                                                }
                                            }
                                            else => {},
                                        }
                                    }
                                }
                                else => {},
                            }
                        }
                    }
                    else => {},
                }
            }
            else => {},
        }
        if (index < _.request.resolutions.len) {
            const resolution = _.request.resolutions[index];
            const handled_by_bundler = switch (resolution) {
                .Constant c => switch (c) { .File, .HostModule, .Erased => true, else => false, },
                .Computed => false,
            };
            if (!handled_by_bundler) { _.found.names.may_go_to_loader_of_host = true; _.found.names.sites_left_to_loader_of_host.append(@as(u32, @intCast(index)))?; }
            if (_.input.loads_code_from_disk) {
                if (names_file_missing_at_build(_.request, _.input, site, resolution)) { _.found.names.files_missing_at_build_at.append(@as(u32, @intCast(index)))?; }
                if (names_data_missing_at_build(_.request, _.input, site, resolution)) { _.found.names.data_missing_at_build_at.append(@as(u32, @intCast(index)))?; }
            }
        }
        const argument_kind = load_argument_of(site.kind); if (argument_kind == null || site.specifier_node == EXPR_ID_NONE) return;
        const is_choice = switch (site.specifier) { .OneOf => true, else => false }; let is_known = true;
        let may_name_library_module = false;
        if (is_choice) {
            for (alt of _.request.analysis.alternatives_of(site.specifier)) {
                switch (alt) {
                    .Constant name => {
                        if (module := find_module(_.input, _.request.atoms, name)) {
                            _.found.names.modules.append(NamedModule{
                                argument: site.specifier_node, name: name, module: module,
                            })?;
                        }
                    }
                    .Pattern pat => {
                        is_known = false; const prefix = _.request.atoms.bytes(pat.prefix); const suffix = _.request.atoms.bytes(pat.suffix);
                        may_name_library_module = may_name_library_module
                            || _.input.runtime_modules.has_matching_modules(prefix, suffix);
                    }
                    .OneOf, .Unknown => { is_known = false; may_name_library_module = true; }
                }
            }
        } else {
            switch (site.specifier) {
                .Constant => {},
                .Pattern pat => {
                    is_known = false; const prefix = _.request.atoms.bytes(pat.prefix);
                    const suffix = _.request.atoms.bytes(pat.suffix); may_name_library_module = _.input.runtime_modules.has_matching_modules(prefix, suffix);
                }
                .OneOf, .Unknown => { is_known = false; may_name_library_module = true; }
            }
        }
        if (sought := find_name_sought_from_unknown_folder(_.request, site)) { _.found.names.sought_from_unknown_folders.append(sought)?; }
        const name = site.specifier_node; const requires = switch (site.kind) { .ImportCall => false, else => true };
        if (is_known) {
            for (kn of _.request.analysis.known_load_names) {
                if (kn.expr == name) {
                    _.found.names.followed_names.append(AtomBoolPair{ name: kn.name, requires: requires })?;
                }
            }
            return;
        }
        const is_path_alone = find_why_resolver_takes_name_for_path(_.request.analysis, _.request.atoms, name) != null;
        _.found.names.unknown_names_at.append(@as(u32, @intCast(index)))?;
        _.found.names.loads_by_unknown_name = _.found.names.loads_by_unknown_name || (may_name_library_module && !is_path_alone);
        _.found.names.loads_by_path_alone = _.found.names.loads_by_path_alone || is_path_alone;
        _.found.names.loads_by_unknown_path = _.found.names.loads_by_unknown_path || (argument_kind.? == .ModuleOrPath);
        let under = find_loads_under_parameter(_.allocator, _.request, site, *_.written_names)?; defer under.deinit(); _.found.names.under_parameters.appendSlice(under.items)?;
        for (kn of _.request.analysis.known_load_names) {
            if (kn.expr == name) {
                _.found.names.followed_names.append(AtomBoolPair{ name: kn.name, requires: requires })?;
            }
        }
    }
    fn look_at_texts_passed(*_, call: CallId)! {
        if (call >= _.request.hir.calls.len) return; const call_node = _.request.hir.calls[call];
        const args = _.request.hir.ids(call_node.args); let called: std.array_list.Managed(CalledProperty)? = null;
        defer { if (called != null) called.?.deinit(); }
        let place: usize = 0;
        while (place < args.len) : (place += 1) {
            const arg = args[place];
            if (arg < _.request.hir.exprs.len) {
                const is_spread = switch (_.request.hir.exprs[arg].kind) { .Spread => true, else => false }; if (is_spread) break;
            }
            const text = constant_text(_.request, _.request.hir.skip_type_assertions(arg)); if (text == null) continue;
            if (called == null) { called = find_properties_called(_.allocator, _.request, call_node.callee)?; }
            for (c of called.?.items) {
                _.found.names.texts_passed_to_properties.append(TextPassedToProperty{
                    property: c.property, place: @as(u32, @intCast(place)), text: text.?, loaded_at: c.loaded_at,
                })?;
            }
        }
    }
    fn look_at_call(*_, expression: ExprId, call: CallId)! {
        const is_none_parent = switch (_.request.bound.parent_of_expr(expression)) { .None => true, else => false };
        if (is_none_parent || _.request.analysis.import_site_of_call(expression) != null) return; _.look_at_texts_passed(call)?;
        if (call >= _.request.hir.calls.len) return; const args = _.request.hir.ids(_.request.hir.calls[call].args); if (args.len == 0) return; const argument = args[0];
        const callee = _.request.hir.skip_type_assertions(_.request.hir.calls[call].callee);
        if (b := _.builtins.builtin_of_expression(callee)) {
            if (b == BUILTIN_PROCESS_GET_BUILTIN_MODULE) {
                const has_unknown = _.add_names_in(argument, true)?; _.found.names.loads_by_unknown_name = _.found.names.loads_by_unknown_name || has_unknown;
                _.found.names.loads_by_unknown_name_without_site = _.found.names.loads_by_unknown_name_without_site || has_unknown; return;
            }
        }
        if (is_made_with_own_require(_.request, callee)) {
            if (text := constant_text(_.request, _.request.hir.skip_type_assertions(argument))) {
                const is_proven = stands_at_top_in_front_of_imports(_.request, expression);
                if (is_proven) {
                    _.found.names.names_for_held_require.append(text)?;
                } else {
                    _.found.names.guessed_arms.append(AtomExprPair{ name: text, argument: argument })?;
                }
            }
        }
        if (alias := _.resolve_loader_alias(callee)) {
            switch (alias) {
                .Local => {
                    const has_unknown = _.add_names_in(argument, true)?; _.found.names.loads_by_unknown_name = _.found.names.loads_by_unknown_name || has_unknown;
                    _.found.names.loads_by_unknown_path = _.found.names.loads_by_unknown_path || has_unknown;
                    _.found.names.loads_by_unknown_name_without_site = _.found.names.loads_by_unknown_name_without_site || has_unknown;
                }
                .Import sym => {
                    const first_new = _.found.names.modules.items.len; const has_unknown = _.add_names_in(argument, false)?;
                    if (has_unknown) { _.found.names.imports_given_unknown_names.append(sym)?; }
                    let i = first_new;
                    while (i < _.found.names.modules.items.len) : (i += 1) {
                        _.found.names.passed_to_imports.append(SymbolNamedModule{
                            symbol: sym, module: _.found.names.modules.items[i],
                        })?;
                    }
                    _.found.names.modules.shrinkRetainingCapacity(first_new);
                }
            }
        }
    }
    fn look_at_text(*_, expression: ExprId, text: Atom)! {
        const whole = find_whole_text(_.request, expression, text); const bytes = _.request.atoms.bytes(whole.text);
        if (is_url_with_code(bytes)) {
            if (!is_part_of_longer_text(_.request, whole.expr) && is_written_as_value(_.request, whole.expr)) { _.found.urls_with_code.append(whole.text)?; }
            return;
        }
        const module = find_module(_.input, _.request.atoms, whole.text);
        if (module == null) {
            if (is_written_as_value(_.request, whole.expr)) { _.look_at_json_text(bytes)?; }
            return;
        }
        if (is_written_as_key(_.request, whole.expr)) {
            _.look_at_key(PropKey{ Name: whole.text })?; return;
        }
        let exists = false;
        for (m of _.found.names.written_as_values.items) {
            if (m == module.?) { exists = true; break; }
        }
        if (!exists && is_written_as_value(_.request, whole.expr)) { _.found.names.written_as_values.append(module.?)?; }
    }
    fn look_at_keys_of_classes(*_)! {
        for (cls of _.request.hir.classes) {
            const s = @as(usize, cls.members.start); const e = s + @as(usize, cls.members.len); let i = s;
            while (i < e && i < _.request.hir.members.len) : (i += 1) { _.look_at_key(_.request.hir.members[i].key)?; }
        }
    }
    fn look_at_keys(*_, properties: IdSpan)! {
        const s = @as(usize, properties.start); const e = s + @as(usize, properties.len); let i = s;
        while (i < e && i < _.request.hir.props.len) : (i += 1) { _.look_at_key(_.request.hir.props[i].key)?; }
    }
    fn look_at_key(*_, key: PropKey)! {
        if (module := find_module_spelled_as_key(_.input, _.request.atoms, key)) { _.found.names.written_as_keys.append(module)?; }
    }
    fn look_at_json_text(*_, text: []const u8)! {
        const trimmed = std.mem.trimLeft(u8, text, " \t\r\n"); if (trimmed.len == 0 || (trimmed[0] != '[' && trimmed[0] != '{')) return;
        let pos: usize = 0; let first_quote = std.mem.indexOfScalarPos(u8, text, pos, '"'); if (first_quote == null) return; pos = first_quote.? + 1;
        while (pos < text.len) {
            const end_quote = std.mem.indexOfScalarPos(u8, text, pos, '"'); if (end_quote == null) break; const name = text[pos..end_quote.?]; pos = end_quote.? + 1;
            const next_quote = std.mem.indexOfScalarPos(u8, text, pos, '"'); const after = if (next_quote != null) text[pos..next_quote.?] else text[pos..];
            const after_trimmed = std.mem.trimLeft(u8, after, " \t\r\n"); const is_key = std.mem.startsWith(u8, after_trimmed, ":");
            if (next_quote != null) {
                pos = next_quote.? + 1;
            } else { pos = text.len; }
            if (is_key && is_one_word(name)) continue;
            if (found := _.input.runtime_modules.resolve_module(name, "")) {
                switch (found) {
                    .Module id => {
                        if (m := RuntimeModule.from_registry_id(id)) { _.found.names.written_as_values.append(m)?; }
                    }
                    .HostValue => {},
                }
            }
        }
    }
    fn look_at_text_in_data(*_, text: Atom)! {
        if (module := find_module(_.input, _.request.atoms, text)) { _.found.names.written_as_values.append(module)?; }
    }
    fn look_at_mentions_of_functions_that_load(*_)! {
        let load_syms = std.array_list.Managed(SymbolId).init(_.allocator); defer load_syms.deinit();
        let load_places = std.array_list.Managed(u32).init(_.allocator); defer load_places.deinit();
        let load_reqs = std.array_list.Managed(bool).init(_.allocator); defer load_reqs.deinit();
        for (index of _.found.names.unknown_names_at.items) {
            if (index >= _.request.analysis.import_sites.len) continue; const site = _.request.analysis.import_sites[index];
            if (m := find_parameter_that_names_load(_.request, site)) {
                if (sym := find_symbol_of_function(_.request, m.function)) {
                    let dup = false; let k: usize = 0;
                    while (k < load_syms.items.len) : (k += 1) {
                        if (load_syms.items[k] == sym && load_places.items[k] == m.place && load_reqs.items[k] == m.requires) { dup = true; break; }
                    }
                    if (!dup) { load_syms.append(sym)?; load_places.append(m.place)?; load_reqs.append(m.requires)?; }
                }
            }
        }
        if (load_syms.items.len == 0) return; let mention_idx: usize = 0;
        while (mention_idx < _.request.hir.exprs.len) : (mention_idx += 1) {
            const mention = @as(ExprId, @intCast(mention_idx)); const is_ident = switch (_.request.hir.exprs[mention_idx].kind) { .Ident => true, else => false };
            if (!is_ident || !_.request.bound.is_evaluated_ident(mention) || _.request.analysis.decisions.is_dead_expr(mention)) { continue; }
            const sym = switch (_.request.bound.binding(mention)) { .Symbol s => s, else => continue, }; let has_any = false;
            for (ls of load_syms.items) {
                if (ls == sym) { has_any = true; break; }
            }
            if (!has_any) continue; let handled_call = false;
            switch (_.request.bound.parent_of_expr(mention)) {
                .Expr above => {
                    if (above < _.request.hir.exprs.len) {
                        switch (_.request.hir.exprs[above].kind) {
                            .Call call_id => {
                                if (call_id < _.request.hir.calls.len && _.request.hir.calls[call_id].callee == mention) {
                                    handled_call = true; const args = _.request.hir.ids(_.request.hir.calls[call_id].args); let k: usize = 0;
                                    while (k < load_syms.items.len) : (k += 1) {
                                        if (load_syms.items[k] != sym) continue; const place = @as(usize, load_places.items[k]);
                                        const requires = load_reqs.items[k]; if (place >= args.len) continue; let has_spread = false; let p: usize = 0;
                                        while (p <= place) : (p += 1) {
                                            if (args[p] < _.request.hir.exprs.len) {
                                                switch (_.request.hir.exprs[args[p]].kind) {
                                                    .Spread => { has_spread = true; break; }
                                                    else => {},
                                                }
                                            }
                                        }
                                        if (has_spread) continue;
                                        if (text := constant_text(_.request, _.request.hir.skip_type_assertions(args[place]))) {
                                            _.found.names.written_arms_of_unknown_names.append(AtomBoolPair{
                                                name: text, requires: requires,
                                            })?;
                                        }
                                    }
                                }
                            }
                            else => {},
                        }
                    }
                }
                else => {},
            }
            if (handled_call) continue; let properties = std.array_list.Managed(Atom).init(_.allocator);
            defer properties.deinit(); push_properties_that_hold(_.request.hir, _.request.bound, mention, *properties)?; let k: usize = 0;
            while (k < load_syms.items.len) : (k += 1) {
                if (load_syms.items[k] != sym) continue;
                for (prop of properties.items) {
                    const load = LoadUnderParameter{ property: prop, place: load_places.items[k], requires: load_reqs.items[k], }; let exists = false;
                    for (existing of _.found.names.under_parameters.items) {
                        if (existing.eql(load)) { exists = true; break; }
                    }
                    if (!exists) { _.found.names.under_parameters.append(load)?; }
                }
            }
        }
    }
    fn finish_names(*_)! {
        _.look_at_mentions_of_functions_that_load()?; _.found.names.loads_by_unknown_name = _.found.names.loads_by_unknown_name || _.builtins.loads_unknown_modules();
        _.found.names.loads_by_unknown_path = _.found.names.loads_by_unknown_path
            || _.builtins.hands_on_loader_of_paths()
            || _.found.names.files_missing_at_build_at.items.len > 0;
        for (name of _.request.analysis.names_from_data_files) {
            if (module := find_module(_.input, _.request.atoms, name)) { _.found.names.written_as_values.append(module)?; }
        }
        let stores_require = false;
        for (store of _.request.bound.unbound_name_stores()) {
            if (_.request.bound.binding(store.target).eql_cjs(.Require)
                && !_.request.analysis.decisions.is_dead_expr(store.target))
            { stores_require = true; break; }
        }
        if (stores_require) {
            for (site of _.request.analysis.import_sites) {
                const is_live_req = switch (site.kind) { .Require call => !_.request.analysis.decisions.is_dead_expr(call), else => false, }; if (!is_live_req) continue;
                switch (site.specifier) {
                    .Constant text => {
                        if (!is_relative_path(_.request.atoms.bytes(text))) {
                            _.found.names.guessed_arms.append(AtomExprPair{
                                name: text, argument: site.specifier_node,
                            })?;
                        }
                    }
                    .OneOf => {
                        for (alt of _.request.analysis.alternatives_of(site.specifier)) {
                            switch (alt) {
                                .Constant text => {
                                    if (!is_relative_path(_.request.atoms.bytes(text))) {
                                        _.found.names.guessed_arms.append(AtomExprPair{
                                            name: text, argument: site.specifier_node,
                                        })?;
                                    }
                                }
                                else => {},
                            }
                        }
                    }
                    else => {},
                }
            }
        }
        sort_named_modules(*_.found.names.modules, _.request.atoms); sort_modules(*_.found.names.written_as_values);
        sort_modules(*_.found.names.written_as_keys); sort_modules(*_.found.names.passed_for_parameters);
        sort_and_dedup_u32(*_.found.names.imports_given_unknown_names); sort_and_dedup_u32(*_.found.names.unknown_names_at);
        sort_and_dedup_u32(*_.found.names.files_missing_at_build_at); sort_and_dedup_u32(*_.found.names.data_missing_at_build_at); let known_goes_to_host = false;
        for (site_idx of _.found.names.sites_left_to_loader_of_host.items) {
            if (!binary_search_u32(_.found.names.unknown_names_at.items, site_idx)) { known_goes_to_host = true; break; }
        }
        _.found.names.sites_left_to_loader_of_host.clearRetainingCapacity(); _.found.names.known_name_may_go_to_loader_of_host = known_goes_to_host;
    }
    ~init() { _.found.~init(); _.written_names.~init(); _.mentions_of_require.deinit(); }
}
fn find_name_sought_from_unknown_folder(request: FinishedFile, site: ImportSite): AtomBoolPair? {
    let requires = false;
    switch (site.kind) { .ImportByTestRunner => requires = false, .RequireByTestRunner => requires = true, else => return null, }
    const name = switch (site.specifier) { .Constant n => n, else => return null, };
    if (is_relative_path(request.atoms.bytes(name))) {
        return AtomBoolPair{ name: name, requires: requires };
    }
    return null;
}
fn binary_search_u32(items: []const u32, needle: u32): bool {
    let lo: usize = 0; let hi: usize = items.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2; if (items[mid] == needle) return true;
        if (items[mid] < needle) {
            lo = mid + 1;
        } else { hi = mid; }
    }
    return false;
}
