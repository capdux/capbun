// Source: bun-v1.5.0 src/aot/load/contents/worker_entries.rs | Eco: decouple

pub type Atom = u32;
pub type SymbolId = u32;
pub type ExprId = u32;
pub type CallId = u32;
pub type ClassId = u32;
pub type PatId = u32;
pub type PropId = u32;
pub type StmtId = u32;
pub type ImportId = u32;
pub type ImportSpecId = u32;
pub type ExportId = u32;
pub type ExportSpecId = u32;
pub type BuiltinId = u16;
pub type BuiltinName = u16;
pub type HostModuleId = u16;
pub const ATOM_NONE: Atom = 0;
pub const EXPR_ID_NONE: ExprId = 0xFFFF_FFFF;
pub const KNOWN_DEFAULT: Atom = 1;
pub const KNOWN_FILENAME: Atom = 2;
pub const KNOWN_URL: Atom = 3;
pub const KNOWN_META_FILENAME: Atom = 4;
pub const KNOWN_META_DIR: Atom = 5;
pub const KNOWN_META_DIRNAME: Atom = 6;
pub const KNOWN_PATH: Atom = 7;
pub const KNOWN_TYPE: Atom = 8;
pub const KNOWN_FILE_URL_TO_PATH: Atom = 9;
pub const KNOWN_PATH_TO_FILE_URL: Atom = 10;
pub const BUILTIN_IMPORT_META: BuiltinId = 10;
pub const BUILTIN_WORKER: BuiltinId = 20;
pub const BUILTIN_URL: BuiltinId = 21;
pub const BUILTIN_IMPORT_META_URL: BuiltinId = 22;
pub const BUILTIN_BLOB: BuiltinId = 23;
pub const BUILTIN_URL_CREATE_OBJECT_URL: BuiltinId = 24;
pub const BUILTIN_STRING_RAW: BuiltinId = 25;
pub const BUILTIN_BTOA: BuiltinId = 26;
pub const BUILTIN_ENCODE_URI_COMPONENT: BuiltinId = 27;
pub const BUILTIN_GLOBAL_THIS: BuiltinId = 28;
pub const BUILTIN_NAME_WORKER: BuiltinName = 1;
pub const BUILTIN_NAME_URL: BuiltinName = 2;
pub enum ResolvedForm: u8 { Path, Url }
pub enum Encoder: u8 { Base64, UriComponent }
pub enum Loader: u8 { File, Js, Ts, Json, Other }
pub enum Origin: u8 { Host, Other }
pub enum Constructor: u8 { Worker, Url }
pub enum ExternalKind: u8 { HostValue, UncompiledCode, Other }
pub enum CommonJsVariable: u8 { Filename, Dirname, Require, Module, Exports }
pub enum BinOp: u8 { Add, Instanceof, EqEq, NotEq, EqEqEq, NotEqEq, And, Or, Nullish, Comma, Other }
pub enum UnOp: u8 { Not, Typeof, Void, Other }
pub enum PropKind: u8 { Init, Shorthand, Spread, Method, Other }
pub enum RuntimeModule: u16 {
    WorkerThreads = 14,
    ChildProcess = 15,
    Cluster = 29,
    NodePath = 2,
    NodeUrl = 3,
    Other = 255,
    fn registry_id(): u16 { return @intFromEnum(_); }
    static fn from_registry_id(id: u16): RuntimeModule? {
        return switch (id) {
            14 => .WorkerThreads,
            15 => .ChildProcess,
            29 => .Cluster,
            2 => .NodePath,
            3 => .NodeUrl,
            255 => .Other,
            else => null,
        };
    }
    fn specifier(): []const u8 {
        return switch (_) {
            .WorkerThreads => "node:worker_threads",
            .ChildProcess => "node:child_process",
            .Cluster => "node:cluster",
            .NodePath => "node:path",
            .NodeUrl => "node:url",
            .Other => "",
        };
    }
}
pub enum WorkerConstructorUse: u8 {
    Unused = 0,
    Named = 1,
    HandedOn = 2,
    fn raise_to(*_, next: WorkerConstructorUse) { if (@intFromEnum(next) > @intFromEnum(_.*)) _.* = next; }
    fn is_handed_on(): bool { return _ == .HandedOn; }
}
pub union(enum) NodeData { None: void, Expr: ExprId, Stmt: StmtId, }
pub struct NodeWorkerOutOfSight { at: NodeData, is_told_to_evaluate: bool, }
pub union(enum) WorkerNameForm {
    AsWritten: void,
    FromOwnFolder: void,
    WithoutExtension: void,
    OwnFile: void,
    Resolved: ResolvedForm,
    EmbeddedFile: u32,
    fn eql(other: WorkerNameForm): bool {
        return switch (_) {
            .AsWritten => switch (other) { .AsWritten => true, else => false },
            .FromOwnFolder => switch (other) { .FromOwnFolder => true, else => false },
            .WithoutExtension => switch (other) { .WithoutExtension => true, else => false },
            .OwnFile => switch (other) { .OwnFile => true, else => false },
            .Resolved a => switch (other) { .Resolved b => a == b, else => false },
            .EmbeddedFile a => switch (other) { .EmbeddedFile b => a == b, else => false },
        };
    }
}
pub struct ResolvedWritten { name: Atom, form: ResolvedForm }
pub union(enum) NameWrittenElsewhere {
    AsWritten: Atom,
    FromOwnFolder: Atom,
    WithoutExtension: Atom,
    Resolved: ResolvedWritten,
    OwnFile: void,
}
pub union(enum) PlaceOfName { Constructor: bool, Preload: void, ForkedProcess: void, Elsewhere: void, }
pub struct PatternSpec { prefix: Atom, suffix: Atom }
pub struct IdSpan { start: u32 = 0, len: u32 = 0 }
pub union(enum) ImportSpecifier {
    Constant: Atom,
    Pattern: PatternSpec,
    OneOf: IdSpan,
    Unknown: void,
    fn is_unknown(): bool { return switch (_) { .Unknown => true, else => false }; }
}
pub struct WorkerStart { at: ExprId, name_node: ExprId, name: ImportSpecifier, form: WorkerNameForm, place: PlaceOfName, }
pub struct EncoderBinding { id: BuiltinId?, encoder: Encoder }
pub struct WorkerBuiltins {
    constructor: BuiltinId?,
    name_of_constructor: BuiltinName?,
    url_constructor: BuiltinId?,
    own_url: BuiltinId?,
    name_of_own_url: BuiltinName?,
    threads: RuntimeModule?,
    child_processes: RuntimeModule?,
    cluster: RuntimeModule?,
    encoders: [2]EncoderBinding,
    blob_constructor: BuiltinId?,
    object_url_maker: BuiltinId?,
    raw_text_maker: BuiltinId?,
    paths: RuntimeModule?,
    urls: RuntimeModule?,
}
pub fn worker_builtins(): WorkerBuiltins {
    return WorkerBuiltins{
        constructor: BUILTIN_WORKER,
        name_of_constructor: BUILTIN_NAME_WORKER,
        url_constructor: BUILTIN_URL,
        own_url: BUILTIN_IMPORT_META_URL,
        name_of_own_url: BUILTIN_NAME_URL,
        threads: .WorkerThreads,
        child_processes: .ChildProcess,
        cluster: .Cluster,
        encoders: [
            EncoderBinding{ id: BUILTIN_BTOA, encoder: .Base64 },
            EncoderBinding{ id: BUILTIN_ENCODE_URI_COMPONENT, encoder: .UriComponent },
        ],
        blob_constructor: BUILTIN_BLOB,
        object_url_maker: BUILTIN_URL_CREATE_OBJECT_URL,
        raw_text_maker: BUILTIN_STRING_RAW,
        paths: .NodePath,
        urls: .NodeUrl,
    };
}
pub fn builtin_name_text(name: BuiltinName): []const u8 {
    return switch (name) { BUILTIN_NAME_WORKER => "Worker", BUILTIN_NAME_URL => "url", else => "", };
}
pub fn builtin_origin(id: BuiltinId): Origin { return if (id >= 10 && id <= 40) .Host else .Other; }
pub fn builtin_global_by_name(name: []const u8): BuiltinId? {
    if (std.mem.eql(u8, name, "Worker")) return BUILTIN_WORKER;
    if (std.mem.eql(u8, name, "URL")) return BUILTIN_URL;
    if (std.mem.eql(u8, name, "Blob")) return BUILTIN_BLOB;
    if (std.mem.eql(u8, name, "btoa")) return BUILTIN_BTOA;
    if (std.mem.eql(u8, name, "encodeURIComponent")) return BUILTIN_ENCODE_URI_COMPONENT;
    return null;
}
pub fn loader_from_string(text: []const u8): Loader? {
    if (std.mem.eql(u8, text, "file")) return .File;
    if (std.mem.eql(u8, text, "js")) return .Js;
    if (std.mem.eql(u8, text, "ts")) return .Ts;
    if (std.mem.eql(u8, text, "json")) return .Json;
    return null;
}
pub union(enum) MemberKey { Name: Atom, Computed: ExprId, Private: Atom }
pub struct MemberKeyPair { obj: ExprId, key: MemberKey }
pub union(enum) PropKey { Name: Atom, Computed: ExprId, Private: Atom, None: void }
pub struct Branches { yes: ExprId, no: ExprId }
pub struct BinaryExpr { op: BinOp, left: ExprId, right: ExprId }
pub struct UnaryExpr { op: UnOp, operand: ExprId }
pub struct CondExpr { test_expr: ExprId, branches_idx: u32 }
pub struct DotExpr { obj: ExprId, name: Atom }
pub struct IndexExpr { obj: ExprId, index: ExprId }
pub union(enum) ExprKind {
    Ident: Atom, String: Atom, Template: IdSpan, Array: IdSpan, Object: IdSpan,
    Call: CallId, New: CallId, Dot: DotExpr, Index: IndexExpr,
    Binary: BinaryExpr, Unary: UnaryExpr, Cond: CondExpr, Spread: ExprId,
    Class: ClassId, ImportMeta: void, As: ExprId, Satisfies: ExprId, AsConst: ExprId, NonNull: ExprId, Other: void,
}
pub struct ExprNode { kind: ExprKind }
pub struct CallNode { callee: ExprId, args: IdSpan }
pub struct PropNode { kind: PropKind, key: PropKey, value: ExprId }
pub struct PatPropNode { key: PropKey, value: PatId, default_expr: ExprId, is_rest: bool }
pub union(enum) PatKind { Ident: Atom, Object: IdSpan, Array: IdSpan, Missing: void }
pub struct PatNode { kind: PatKind }
pub struct VarDeclNode { pat: PatId }
pub struct ClassNode { heritage: ExprId }
pub struct ImportAttr { key: Atom, value: Atom }
pub struct ImportNode { stmt: StmtId, attributes: IdSpan }
pub struct ImportSpecNode { import_id: ImportId, imported: Atom }
pub struct ExportItemNode { local: Atom, type_only: bool }
pub struct ExportFromNode { stmt: StmtId, items: IdSpan }
pub union(enum) StmtKind { Expr: ExprId, If: ExprId, While: ExprId, Other: void }
pub struct StmtNode { kind: StmtKind }
pub union(enum) Decl { ImportDefault: ImportId, ImportNamespace: ImportId, ImportSpec: ImportSpecId, Param: u32, Other: void, }
pub struct PatternPropInit { source: ExprId, path: []const Atom }
pub union(enum) BindingInitializer { Expression: ExprId, PatternProperty: PatternPropInit, Class: ClassId, None: void }
pub union(enum) Binding { Symbol: SymbolId, CommonJs: CommonJsVariable, Unbound: void }
pub struct SymbolInfo { decls: []const Decl, stable: bool, exported: bool, initializer: BindingInitializer }
pub union(enum) Parent { None: void, File: void, Expr: ExprId, Stmt: StmtId, VarInit: u32, Other: void, }
pub union(enum) ImportSiteKind {
    Import: ImportId, ExportFrom: ExportId, ExportStar: StmtId, ImportEquals: ImportId,
    Require: ExprId, ImportMetaRequire: ExprId, GetBuiltinModule: ExprId,
    ImportCall: ExprId, ImportByTestRunner: ExprId, RequireByTestRunner: ExprId,
    RequireResolve: ExprId, ImportMetaResolve: ExprId, MockModule: ExprId,
    JsxRuntime: void, JsxPackage: void,
    fn call(): ExprId? {
        return switch (_) {
            .Require e => e, .ImportMetaRequire e => e, .GetBuiltinModule e => e,
            .ImportCall e => e, .ImportByTestRunner e => e, .RequireByTestRunner e => e,
            .RequireResolve e => e, .ImportMetaResolve e => e, .MockModule e => e,
            else => null,
        };
    }
    fn eql_import(imp: ImportId): bool {
        return switch (_) { .Import i => i == imp, else => false };
    }
}
pub struct ImportSite { kind: ImportSiteKind, specifier_node: ExprId, specifier: ImportSpecifier }
pub struct FileTarget { host_module: HostModuleId? }
pub struct ExternalTarget { specifier: []const u8, kind: ExternalKind }
pub union(enum) CodeResolution { File: FileTarget, HostModule: HostModuleId, External: ExternalTarget, Erased: void, NotFound: u8 }
pub union(enum) ComputedCandidate { File: FileTarget, HostModule: HostModuleId }
pub union(enum) ComputedResolution { Candidates: []const ComputedCandidate, All: []const ComputedCandidate }
pub union(enum) SiteResolution { Constant: CodeResolution, Computed: ComputedResolution }
pub union(enum) Constant { String: Atom, Other: void }
pub union(enum) FoldedValue { Constant: Constant, ConstantOutsideDeadZone: Constant, Unknown: void }
pub struct PathFromOwnDir { expr: ExprId, name: Atom }
pub struct WorkerNameHint { expr: ExprId, name: ImportSpecifier, is_on_trust: bool }
pub struct ResolvedFormHint { expr: ExprId, form: ResolvedForm }
pub union(enum) ResolvedBuiltin {
    Builtin: BuiltinId,
    DynamicGlobal: BuiltinId,
    IntrinsicBuiltin: BuiltinId,
    IntrinsicOther: void,
}
pub struct Interner {
    entries: std.array_list.Managed(std.array_list.Managed(u8)),
    fn bytes(atom: Atom): []const u8 {
        if (atom == 0 || atom > _.entries.items.len) return "";
        return _.entries.items[atom - 1].items;
    }
    fn intern(*_, text: []const u8): Atom! {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.entries.items[i].items, text)) return @as(Atom, @intCast(i + 1));
        }
        let copy = std.array_list.Managed(u8).init(_.entries.allocator);
        errdefer copy.deinit();
        copy.appendSlice(text)?;
        _.entries.append(copy)?;
        return @as(Atom, @intCast(_.entries.items.len));
    }
    ~init() { for (*item of _.entries.items) item.deinit(); _.entries.deinit(); }
}
pub struct HIRFile {
    exprs: []const ExprNode,
    calls: []const CallNode,
    props: []const PropNode,
    pat_props: []const PatPropNode,
    pats: []const PatNode,
    var_decls: []const VarDeclNode,
    classes: []const ClassNode,
    imports: []const ImportNode,
    import_specs: []const ImportSpecNode,
    import_attrs: []const ImportAttr,
    export_froms: []const ExportFromNode,
    export_items: []const ExportItemNode,
    export_specs_len: u32,
    stmts: []const StmtNode,
    id_pool: []const u32,
    branches_pool: []const Branches,
    fn type_assertion_operand(expr: ExprId): ExprId? {
        if (expr >= _.exprs.len) return null;
        return switch (_.exprs[expr].kind) { .As i => i, .Satisfies i => i, .AsConst i => i, .NonNull i => i, else => null, };
    }
    fn skip_type_assertions(expr: ExprId): ExprId {
        let cur = expr;
        while (next := _.type_assertion_operand(cur)) cur = next;
        return cur;
    }
    fn ids(span: IdSpan): []const u32 {
        const s = @as(usize, span.start);
        const e = s + @as(usize, span.len);
        return if (e <= _.id_pool.len) _.id_pool[s..e] else _.id_pool[0..0];
    }
    fn branches(idx: u32): Branches {
        return if (idx < _.branches_pool.len) _.branches_pool[idx] else Branches{ yes: EXPR_ID_NONE, no: EXPR_ID_NONE };
    }
    fn member_key(expr: ExprId): MemberKeyPair? {
        if (expr >= _.exprs.len) return null;
        return switch (_.exprs[expr].kind) {
            .Dot d => MemberKeyPair{ obj: d.obj, key: MemberKey{ Name: d.name } },
            .Index idx => MemberKeyPair{ obj: idx.obj, key: MemberKey{ Computed: idx.index } },
            else => null,
        };
    }
    fn import_attribute(attrs: IdSpan, key: Atom): Atom? {
        const s = @as(usize, attrs.start);
        const e = s + @as(usize, attrs.len);
        let i = s;
        while (i < e && i < _.import_attrs.len) : (i += 1) { if (_.import_attrs[i].key == key) return _.import_attrs[i].value; }
        return null;
    }
}
pub struct Bound {
    expr_parents: []const Parent,
    expr_bindings: []const Binding,
    pat_bindings: []const Binding,
    symbols: []const SymbolInfo,
    evaluated_idents: []const bool,
    exported_bindings: []const Binding,
    eval_calls: []const ExprId,
    dynamic_lookup_exprs: []const ExprId,
    may_name_own_path_flag: bool,
    writes_import_meta_path_flag: bool,
    import_meta_may_be_modified_flag: bool,
    fn parent_of_expr(expr: ExprId): Parent {
        return if (expr < _.expr_parents.len) _.expr_parents[expr] else Parent{ None: {} };
    }
    fn binding(expr: ExprId): Binding {
        return if (expr < _.expr_bindings.len) _.expr_bindings[expr] else Binding{ Unbound: {} };
    }
    fn initialized_binding(pat: PatId): Binding {
        return if (pat < _.pat_bindings.len) _.pat_bindings[pat] else Binding{ Unbound: {} };
    }
    fn is_evaluated_ident(expr: ExprId): bool { return if (expr < _.evaluated_idents.len) _.evaluated_idents[expr] else false; }
    fn symbol(sym: SymbolId): SymbolInfo {
        if (sym < _.symbols.len) return _.symbols[sym];
        const empty: [0]Decl = undefined;
        return SymbolInfo{ decls: empty[0..0], stable: false, exported: false, initializer: BindingInitializer{ None: {} } };
    }
    fn is_stable_binding(sym: SymbolId): bool { return if (sym < _.symbols.len) _.symbols[sym].stable else false; }
    fn is_exported_symbol(sym: SymbolId): bool { return if (sym < _.symbols.len) _.symbols[sym].exported else false; }
    fn binding_initializer(sym: SymbolId): BindingInitializer { return if (sym < _.symbols.len) _.symbols[sym].initializer else BindingInitializer{ None: {} }; }
    fn has_dynamic_lookup(expr: ExprId): bool {
        for (e of _.dynamic_lookup_exprs) { if (e == expr) return true; }
        return false;
    }
}
pub struct Decisions {
    constants: []const FoldedValue,
    specifiers: []const ImportSpecifier,
    dead_exprs: []const bool,
    paths_from_own_dir: []const PathFromOwnDir,
    fn constant(expr: ExprId): FoldedValue { return if (expr < _.constants.len) _.constants[expr] else FoldedValue{ Unknown: {} }; }
    fn specifier(expr: ExprId): ImportSpecifier { return if (expr < _.specifiers.len) _.specifiers[expr] else ImportSpecifier{ Unknown: {} }; }
    fn is_dead_expr(expr: ExprId): bool { return if (expr < _.dead_exprs.len) _.dead_exprs[expr] else false; }
}
pub struct FileAnalysis {
    decisions: Decisions,
    import_sites: []const ImportSite,
    alternatives_pool: []const ImportSpecifier,
    worker_name_hints: []const WorkerNameHint,
    resolved_form_hints: []const ResolvedFormHint,
    own_dir_exprs: []const ExprId,
    unspelled_bindings: []const Binding,
    fn import_site_index_for_import(imp: ImportId): usize? {
        let i: usize = 0;
        while (i < _.import_sites.len) : (i += 1) { if (_.import_sites[i].kind.eql_import(imp)) return i; }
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
        return switch (spec) {
            .OneOf span => {
                const s = @as(usize, span.start);
                const e = s + @as(usize, span.len);
                return if (e <= _.alternatives_pool.len) _.alternatives_pool[s..e] else _.alternatives_pool[0..0];
            }
            else => _.alternatives_pool[0..0],
        };
    }
    fn find_name_of_worker(expr: ExprId): WorkerNameHint? {
        for (h of _.worker_name_hints) { if (h.expr == expr) return h; }
        return null;
    }
    fn find_resolved_form(expr: ExprId): ResolvedForm? {
        for (h of _.resolved_form_hints) { if (h.expr == expr) return h.form; }
        return null;
    }
    fn is_path_from_own_directory(expr: ExprId): bool {
        for (e of _.own_dir_exprs) { if (e == expr) return true; }
        return false;
    }
}
pub struct BuiltinsView {
    expr_resolved: []const ResolvedBuiltin?,
    fn of_expr(expr: ExprId): ResolvedBuiltin? { return if (expr < _.expr_resolved.len) _.expr_resolved[expr] else null; }
    fn builtin_of_expression(expr: ExprId): BuiltinId? {
        if (r := _.of_expr(expr)) {
            return switch (r) {
                .Builtin id => id,
                .DynamicGlobal id => id,
                .IntrinsicBuiltin id => id,
                .IntrinsicOther => null,
            };
        }
        return null;
    }
}
pub struct FinishedFile {
    path: []const u8,
    hir: HIRFile,
    bound: Bound,
    analysis: FileAnalysis,
    resolutions: []const SiteResolution,
}
pub struct FoundWorkers {
    worker_starts: std.array_list.Managed(WorkerStart),
    folders_of_templates: std.array_list.Managed(Atom),
    worker_constructor: WorkerConstructorUse,
    node_workers_out_of_sight: std.array_list.Managed(NodeWorkerOutOfSight),
    known_code_workers: std.array_list.Managed(ExprId),
    named_node_workers: std.array_list.Managed(ExprId),
    starts_worker_out_of_sight: bool,
    stores_path_of_parameter: bool,
    static fn init_empty(allocator: std.mem.Allocator): FoundWorkers {
        return FoundWorkers{
            worker_starts: std.array_list.Managed(WorkerStart).init(allocator),
            folders_of_templates: std.array_list.Managed(Atom).init(allocator),
            worker_constructor: .Unused,
            node_workers_out_of_sight: std.array_list.Managed(NodeWorkerOutOfSight).init(allocator),
            known_code_workers: std.array_list.Managed(ExprId).init(allocator),
            named_node_workers: std.array_list.Managed(ExprId).init(allocator),
            starts_worker_out_of_sight: false,
            stores_path_of_parameter: false,
        };
    }
    ~init() {
        _.worker_starts.deinit();
        _.folders_of_templates.deinit();
        _.node_workers_out_of_sight.deinit();
        _.known_code_workers.deinit();
        _.named_node_workers.deinit();
    }
}
pub fn may_load(resolution: SiteResolution, module: RuntimeModule): bool {
    const target_id = module.registry_id();
    switch (resolution) {
        .Constant c => {
            return switch (c) {
                .File f => f.host_module != null && f.host_module.? == target_id,
                .HostModule id => id == target_id,
                .External ext => {
                    if (ext.kind != .HostValue) return false;
                    const listed = module.specifier();
                    if (std.mem.eql(u8, ext.specifier, listed)) return true;
                    return std.mem.startsWith(u8, listed, "node:") && std.mem.eql(u8, ext.specifier, listed[5..]);
                }
                .Erased, .NotFound => false,
            };
        }
        .Computed comp => {
            const list = switch (comp) { .Candidates c => c, .All c => c };
            for (cand of list) {
                const matched = switch (cand) {
                    .File f => f.host_module != null && f.host_module.? == target_id,
                    .HostModule id => id == target_id,
                };
                if (matched) return true;
            }
            return false;
        }
    }
}
pub fn loads_runtime_module(resolution: SiteResolution): bool {
    return switch (resolution) {
        .Constant c => switch (c) {
            .File f => f.host_module != null,
            .HostModule => true,
            .External ext => ext.kind == .HostValue,
            .Erased, .NotFound => false,
        },
        .Computed => false,
    };
}
fn makes_another_value(kind: ExprKind): bool {
    return switch (kind) { .Binary b => b.op == .Add, .Template, .Dot, .Index => true, else => false, };
}
pub fn begins_with_scheme(text: []const u8): bool {
    const end = std.mem.indexOfScalar(u8, text, ':');
    if (end == null || end.? == 0) return false;
    if (!std.ascii.isAlphabetic(text[0])) return false;
    for (b of text[0..end.?]) { if (!std.ascii.isAlphanumeric(b) && b != '+' && b != '-' && b != '.') return false; }
    return true;
}
fn hex_digit_value(b: u8): u8? {
    if (b >= '0' && b <= '9') return b - '0';
    if (b >= 'a' && b <= 'f') return b - 'a' + 10;
    if (b >= 'A' && b <= 'F') return b - 'A' + 10;
    return null;
}
pub fn decode_relative_url(allocator: std.mem.Allocator, url: []const u8): std.array_list.Managed(u8)? {
    let end = url.len;
    if (q := std.mem.indexOfAny(u8, url, "?#")) end = q;
    let path = std.array_list.Managed(u8).init(allocator);
    let i: usize = 0;
    while (i < end) {
        const b = url[i];
        i += 1;
        if (b != '%') {
            path.append(b) catch { path.deinit(); return null; };
            continue;
        }
        if (i + 2 > end) { path.deinit(); return null; }
        const hi = hex_digit_value(url[i]);
        const lo = hex_digit_value(url[i + 1]);
        if (hi == null || lo == null) { path.deinit(); return null; }
        i += 2;
        const decoded: u8 = hi.? * 16 + lo.?;
        if (decoded == '/' || decoded == '\\' || decoded == '%' || decoded == '?' || decoded == '#' || std.ascii.isControl(decoded)) {
            path.deinit();
            return null;
        }
        path.append(decoded) catch { path.deinit(); return null; };
    }
    if (!is_plain_relative_path(path.items)) { path.deinit(); return null; }
    return path;
}
pub fn is_plain_relative_path(text: []const u8): bool {
    if (text.len == 0) return false;
    if (text[0] == '/' || text[0] == ' ' || text[text.len - 1] == ' ') return false;
    if (std.mem.indexOfAny(u8, text, "%?#\\") != null) return false;
    for (b of text) { if (std.ascii.isControl(b)) return false; }
    return !begins_with_scheme(text);
}
pub fn may_be_path_without_extension(text: []const u8): bool {
    if (std.mem.indexOfScalar(u8, text, '/') == null || std.mem.endsWith(u8, text, "/")) return false;
    for (b of text) { if (std.ascii.isWhitespace(b)) return false; }
    return is_plain_relative_path(text);
}
pub fn is_url_with_code(text: []const u8): bool {
    if (!std.mem.startsWith(u8, text, "data:")) return false;
    const written = text[5..];
    const comma = std.mem.indexOfScalar(u8, written, ',');
    if (comma == null || comma.? + 1 == written.len) return false;
    const header = written[0..comma.?];
    const semi = std.mem.indexOfScalar(u8, header, ';');
    const media = if (semi != null) header[0..semi.?] else header;
    let lower_buf: [128]u8 = undefined;
    const n = @min(media.len, 128);
    let i: usize = 0;
    while (i < n) : (i += 1) lower_buf[i] = std.ascii.toLower(media[i]);
    const lower = lower_buf[0..n];
    return std.mem.indexOf(u8, lower, "script") != null
        || std.mem.endsWith(u8, lower, "jsx")
        || std.mem.endsWith(u8, lower, "tsx");
}
fn is_relative_path(specifier: []const u8): bool {
    return std.mem.startsWith(u8, specifier, "./")
        || std.mem.startsWith(u8, specifier, "../")
        || std.mem.eql(u8, specifier, ".")
        || std.mem.eql(u8, specifier, "..");
}
fn is_in_node_modules(path: []const u8): bool {
    return std.mem.indexOf(u8, path, "/node_modules/") != null
        || std.mem.indexOf(u8, path, "\\node_modules\\") != null
        || std.mem.startsWith(u8, path, "node_modules/");
}
fn is_name_of_text(text: []const u8): bool {
    return std.mem.startsWith(u8, text, "data:") || std.mem.startsWith(u8, text, "blob:");
}
fn ends_in_name_with_extension(text: []const u8): bool {
    const slash = std.mem.lastIndexOfScalar(u8, text, '/');
    const base = if (slash != null) text[slash.? + 1..] else text;
    const dot = std.mem.lastIndexOfScalar(u8, base, '.');
    return dot != null && dot.? > 0 && dot.? + 1 < base.len;
}
fn is_condition_or_unused(hir: HIRFile, node: ExprId, statement: StmtId): bool {
    if (statement >= hir.stmts.len) return false;
    return switch (hir.stmts[statement].kind) {
        .Expr e => e == node,
        .If e => e == node,
        .While e => e == node,
        .Other => false,
    };
}
fn u32_lt(ctx: void, a: u32, b: u32): bool { * = ctx; return a < b; }
fn binary_search_u32(items: []const u32, needle: u32): bool {
    let lo: usize = 0;
    let hi: usize = items.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (items[mid] == needle) return true;
        if (items[mid] < needle) { lo = mid + 1; } else { hi = mid; }
    }
    return false;
}
pub struct AtomFormPair { name: Atom, form: WorkerNameForm }
pub struct SpecFormPair { name: ImportSpecifier, form: WorkerNameForm }
pub struct ForkedFileResult { name_node: ExprId, name: ImportSpecifier, form: WorkerNameForm }
pub struct ExprAtomPair { expr: ExprId, name: Atom }
pub struct ExprCallPair { expr: ExprId, call: CallId }
pub struct WorkerEntriesScan {
    allocator: std.mem.Allocator,
    request: FinishedFile,
    atoms: Interner,
    builtins: BuiltinsView,
    found: FoundWorkers,
    holders_of_own_file: std.array_list.Managed(SymbolId),
    is_plugin_module: bool,
    static fn init(
        allocator: std.mem.Allocator,
        request: FinishedFile,
        move atoms: Interner,
        builtins: BuiltinsView,
    ): WorkerEntriesScan {
        return WorkerEntriesScan{
            allocator: allocator,
            request: request,
            atoms: atoms,
            builtins: builtins,
            found: FoundWorkers.init_empty(allocator),
            holders_of_own_file: std.array_list.Managed(SymbolId).init(allocator),
            is_plugin_module: false,
        };
    }
    fn is_part_of_longer_text(expression: ExprId): bool {
        const above = switch (_.request.bound.parent_of_expr(expression)) { .Expr e => e, else => return false };
        if (above >= _.request.hir.exprs.len) return false;
        return switch (_.request.hir.exprs[above].kind) { .Binary b => b.op == .Add, .Template => true, else => false, };
    }
    fn is_made_of_texts(expression: ExprId): bool {
        if (expression >= _.request.hir.exprs.len) return false;
        return switch (_.request.hir.exprs[expression].kind) {
            .String, .Template => true,
            .Binary b => b.op == .Add && _.find_constant_text(expression) != null,
            else => false,
        };
    }
    fn is_written_as_value(expression: ExprId): bool {
        return switch (_.request.bound.parent_of_expr(expression)) { .None, .File => false, else => true, };
    }
    fn look_at_construction(*_, expression: ExprId)! {
        if (expression >= _.request.hir.exprs.len) return;
        let call: CallId = 0;
        let callee: ExprId = EXPR_ID_NONE;
        switch (_.request.hir.exprs[expression].kind) {
            .New c => { if (c >= _.request.hir.calls.len) return; call = c; callee = _.request.hir.calls[c].callee; }
            else => { return; },
        }
        const is_none = switch (_.request.bound.parent_of_expr(expression)) { .None => true, else => false };
        if (is_none) return;
        if (ctor := _.find_constructor(callee)) {
            switch (ctor) {
                .Worker => _.add_start_of_worker(expression, call, callee)?,
                .Url => {
                    if (!_.is_worker_argument(expression)) {
                        if (found := _.find_file_named_by_own_url(call)?) {
                            _.add_name_written_elsewhere(expression, found.expr, NameWrittenElsewhere{ FromOwnFolder: found.name })?;
                        }
                    }
                }
            }
        }
    }
    fn may_have_module_that_forks(): bool {
        const b = worker_builtins();
        let site: usize = 0;
        while (site < _.request.resolutions.len) : (site += 1) {
            if (cp := b.child_processes) { if (_.loads_module(site, cp)) return true; }
            if (cl := b.cluster) { if (_.loads_module(site, cl)) return true; }
        }
        return false;
    }
    fn look_at_fork(*_, expression: ExprId, call: CallId)! {
        if (call >= _.request.hir.calls.len) return;
        const args = _.request.hir.ids(_.request.hir.calls[call].args);
        if (args.len == 0) return;
        const is_none = switch (_.request.bound.parent_of_expr(expression)) { .None => true, else => false };
        if (is_none) return;
        const argument = args[0];
        const callee = _.request.hir.skip_type_assertions(_.request.hir.calls[call].callee);
        const b = worker_builtins();
        if (cp := b.child_processes) {
            if (exp := _.find_export_named(callee, cp)) {
                if (std.mem.eql(u8, _.atoms.bytes(exp), "fork")) {
                    let directory: ExprId? = null;
                    let i: usize = 1;
                    while (i < args.len) : (i += 1) {
                        if (d := _.find_setting(args[i], "cwd")) { directory = d; break; }
                    }
                    _.add_file_forked(expression, argument, directory)?;
                    return;
                }
            }
        }
        if (cl := b.cluster) {
            if (exp := _.find_export_named(callee, cl)) {
                const name = _.atoms.bytes(exp);
                if (std.mem.eql(u8, name, "setupPrimary") || std.mem.eql(u8, name, "setupMaster")) {
                    if (file := _.find_setting(argument, "exec")) {
                        const directory = _.find_setting(argument, "cwd");
                        _.add_file_forked(expression, file, directory)?;
                    }
                }
            }
        }
    }
    fn find_setting(settings: ExprId, name: []const u8): ExprId? {
        const under = _.find_value_under_name(settings);
        if (under >= _.request.hir.exprs.len) return null;
        const props = switch (_.request.hir.exprs[under].kind) { .Object p => p, else => return null };
        let i = @as(usize, props.start) + @as(usize, props.len);
        while (i > @as(usize, props.start)) {
            i -= 1;
            if (i >= _.request.hir.props.len) continue;
            const p = _.request.hir.props[i];
            if (p.kind != .Init && p.kind != .Shorthand) continue;
            switch (p.key) {
                .Name key => { if (std.mem.eql(u8, _.atoms.bytes(key), name)) return p.value; }
                else => {},
            }
        }
        return null;
    }
    fn find_file_below(*_, directory: ExprId, name: Atom): AtomFormPair?! {
        const dir_found = _.find_file_named_by_value(_.find_value_under_name(directory))?;
        if (dir_found == null) return null;
        const form = dir_found.?.form;
        const ok_form = switch (form) { .AsWritten, .FromOwnFolder => true, else => false };
        const dir_bytes = _.atoms.bytes(dir_found.?.name);
        const name_bytes = _.atoms.bytes(name);
        const name_rooted = std.mem.startsWith(u8, name_bytes, "/") || begins_with_scheme(name_bytes);
        if (!ok_form || dir_bytes.len == 0 || name_rooted) return null;
        const dir_rooted = std.mem.startsWith(u8, dir_bytes, "/") || begins_with_scheme(dir_bytes);
        let buf = std.array_list.Managed(u8).init(_.allocator);
        defer buf.deinit();
        if (!is_relative_path(dir_bytes) && !dir_rooted) buf.appendSlice("./")?;
        buf.appendSlice(dir_bytes)?;
        buf.append('/')?;
        buf.appendSlice(name_bytes)?;
        const interned = _.atoms.intern(buf.items)?;
        return AtomFormPair{ name: interned, form: form };
    }
    fn add_file_forked(*_, fork: ExprId, argument: ExprId, directory: ExprId?)! {
        const found = _.find_file_forked(argument, directory)?;
        _.found.worker_starts.append(WorkerStart{
            at: fork,
            name_node: found.name_node,
            name: found.name,
            form: found.form,
            place: PlaceOfName{ ForkedProcess: {} },
        })?;
    }
    fn find_file_forked(*_, argument: ExprId, directory: ExprId?): ForkedFileResult! {
        let name_node = argument;
        let found = _.find_name_given_to_worker(argument)?;
        if (found.name.is_unknown() && found.form.eql(WorkerNameForm{ AsWritten: {} })) {
            const under = _.find_value_under_name(argument);
            if (under < _.request.hir.exprs.len) {
                switch (_.request.hir.exprs[under].kind) {
                    .Call call => {
                        if (_.spells_same_file(call) && call < _.request.hir.calls.len) {
                            const args = _.request.hir.ids(_.request.hir.calls[call].args);
                            if (args.len > 0) {
                                name_node = args[0];
                                found = _.find_name_given_to_worker(_.find_value_under_name(args[0]))?;
                            }
                        }
                    }
                    else => {},
                }
            }
        }
        if (found.name.is_unknown() && found.form.eql(WorkerNameForm{ AsWritten: {} })) {
            if (by_val := _.find_file_named_by_value(_.find_value_under_name(argument))?) {
                found = SpecFormPair{ name: ImportSpecifier{ Constant: by_val.name }, form: by_val.form };
            }
        }
        if (found.form.eql(WorkerNameForm{ AsWritten: {} })) {
            switch (found.name) {
                .Constant name => {
                    if (dir := directory) {
                        if (below := _.find_file_below(dir, name)?) {
                            found = SpecFormPair{ name: ImportSpecifier{ Constant: below.name }, form: below.form };
                        }
                    }
                }
                else => {},
            }
        }
        return ForkedFileResult{ name_node: name_node, name: found.name, form: found.form };
    }
    fn add_name_written_elsewhere(*_, at: ExprId, name_node: ExprId, written: NameWrittenElsewhere)! {
        if (is_in_node_modules(_.request.path)
            || _.request.analysis.decisions.is_dead_expr(at)
            || !_.is_written_as_value(at)
            || _.is_worker_argument(at)
            || _.find_value_handed_on(at) == null)
        { return; }
        let name: ImportSpecifier = ImportSpecifier{ Unknown: {} };
        let form: WorkerNameForm = WorkerNameForm{ OwnFile: {} };
        switch (written) {
            .AsWritten n => { name = ImportSpecifier{ Constant: n }; form = WorkerNameForm{ AsWritten: {} }; }
            .FromOwnFolder n => { name = ImportSpecifier{ Constant: n }; form = WorkerNameForm{ FromOwnFolder: {} }; }
            .WithoutExtension n => { name = ImportSpecifier{ Constant: n }; form = WorkerNameForm{ WithoutExtension: {} }; }
            .Resolved r => { name = ImportSpecifier{ Constant: r.name }; form = WorkerNameForm{ Resolved: r.form }; }
            .OwnFile => { name = ImportSpecifier{ Unknown: {} }; form = WorkerNameForm{ OwnFile: {} }; }
        }
        _.found.worker_starts.append(WorkerStart{
            at: at,
            name_node: name_node,
            name: name,
            form: form,
            place: PlaceOfName{ Elsewhere: {} },
        })?;
    }
    fn look_at_paths_written_from_own_folder(*_)! {
        for (p of _.request.analysis.decisions.paths_from_own_dir) {
            if (!_.is_part_of_longer_text(p.expr)) {
                _.add_name_written_elsewhere(p.expr, p.expr, NameWrittenElsewhere{ FromOwnFolder: p.name })?;
            }
        }
    }
    fn look_at_name_asked_of_resolver(*_, index: usize)! {
        if (index >= _.request.analysis.import_sites.len) return;
        const site = _.request.analysis.import_sites[index];
        let call: ExprId = EXPR_ID_NONE;
        let form: ResolvedForm = .Path;
        switch (site.kind) {
            .RequireResolve c => { call = c; form = .Path; }
            .ImportMetaResolve c => { call = c; form = .Url; }
            else => { return; },
        }
        if (call >= _.request.hir.exprs.len) return;
        const call_id = switch (_.request.hir.exprs[call].kind) { .Call c => c, else => return };
        const name = switch (site.specifier) { .Constant n => n, else => return };
        if (call_id < _.request.hir.calls.len && _.request.hir.calls[call_id].args.len == 1 && is_relative_path(_.atoms.bytes(name))) {
            _.add_name_written_elsewhere(call, site.specifier_node, NameWrittenElsewhere{ Resolved: ResolvedWritten{ name: name, form: form } })?;
        }
    }
    fn look_at_relative_path(*_, expression: ExprId, text: Atom)! {
        const bytes = _.atoms.bytes(text);
        let written: NameWrittenElsewhere? = null;
        if (is_relative_path(bytes) && ends_in_name_with_extension(bytes)) {
            written = NameWrittenElsewhere{ AsWritten: text };
        } else if (may_be_path_without_extension(bytes)) {
            written = NameWrittenElsewhere{ WithoutExtension: text };
        }
        if (w := written) {
            if (!_.is_plugin_module && _.is_made_of_texts(expression) && !_.is_part_of_longer_text(expression)) {
                _.add_name_written_elsewhere(expression, expression, w)?;
            }
        }
    }
    fn look_at_folder_of_template(*_, begins_with: Atom)! {
        const text = _.atoms.bytes(begins_with);
        if (is_relative_path(text) && std.mem.endsWith(u8, text, "/")) {
            for (f of _.found.folders_of_templates.items) { if (f == begins_with) return; }
            _.found.folders_of_templates.append(begins_with)?;
        }
    }
    fn look_at_names_of_own_file(*_)! {
        if (!_.request.bound.may_name_own_path_flag) return;
        let i: usize = 0;
        while (i < _.request.hir.exprs.len) : (i += 1) {
            const mention = @as(ExprId, @intCast(i));
            if (!_.request.analysis.decisions.is_dead_expr(mention)) {
                _.look_at_name_of_own_file(mention, _.request.hir.exprs[i].kind)?;
            }
        }
        _.look_at_holders_of_own_file()?;
    }
    fn look_at_name_of_own_file(*_, mention: ExprId, kind: ExprKind)! {
        switch (kind) {
            .Ident name => {
                if (name == KNOWN_FILENAME) {
                    const is_cjs = switch (_.request.bound.binding(mention)) { .CommonJs v => v == .Filename, else => false };
                    if (is_cjs) _.look_at_own_file_held(mention, true)?;
                }
            }
            .ImportMeta => _.look_at_import_meta(mention)?,
            else => {},
        }
    }
    fn look_at_import_meta(*_, written: ExprId)! {
        let meta = written;
        while (true) {
            const above = switch (_.request.bound.parent_of_expr(meta)) { .Expr e => e, else => break };
            if (_.request.hir.type_assertion_operand(above) == null) break;
            meta = above;
        }
        switch (_.request.bound.parent_of_expr(meta)) {
            .Expr above => {
                if (mk := _.request.hir.member_key(above)) {
                    if (mk.obj == meta) {
                        const is_file_prop = switch (mk.key) {
                            .Name n => n == KNOWN_URL || n == KNOWN_META_FILENAME || n == KNOWN_PATH,
                            .Computed => true,
                            .Private => false,
                        };
                        if (is_file_prop) _.look_at_own_file_held(above, true)?;
                        return;
                    }
                }
            }
            else => {},
        }
        _.look_at_own_file_held(meta, false)?;
    }
    fn look_at_own_file_held(*_, held: ExprId, follows_holder: bool)! {
        const value = _.find_value_handed_on(held);
        if (value == null) return;
        let holder: PatId? = null;
        switch (_.request.bound.parent_of_expr(value.?)) {
            .VarInit decl => {
                if (follows_holder && decl < _.request.hir.var_decls.len) { holder = _.request.hir.var_decls[decl].pat; }
            }
            .Expr above => {
                if (above < _.request.hir.exprs.len && makes_another_value(_.request.hir.exprs[above].kind)) return;
            }
            else => {},
        }
        if (h := holder) {
            if (_.is_stable_unexported_name(h)) {
                switch (_.request.bound.initialized_binding(h)) {
                    .Symbol sym => { _.holders_of_own_file.append(sym)?; return; }
                    else => {},
                }
            }
        }
        _.add_name_written_elsewhere(value.?, held, NameWrittenElsewhere{ OwnFile: {} })?;
    }
    fn look_at_holders_of_own_file(*_)! {
        if (_.holders_of_own_file.items.len == 0) return;
        let holders = _.holders_of_own_file;
        _.holders_of_own_file = std.array_list.Managed(SymbolId).init(_.allocator);
        defer holders.deinit();
        const sort_ctx: void = undefined;
        std.mem.sort(u32, holders.items, sort_ctx, u32_lt);
        let i: usize = 0;
        while (i < _.request.hir.exprs.len) : (i += 1) {
            const read = @as(ExprId, @intCast(i));
            const is_ident = switch (_.request.hir.exprs[i].kind) { .Ident => true, else => false };
            if (!is_ident) continue;
            if (sym := _.find_symbol_read(read)) {
                if (binary_search_u32(holders.items, sym)) { _.look_at_own_file_held(read, false)?; }
            }
        }
    }
    fn find_value_handed_on(written: ExprId): ExprId? {
        let value = written;
        while (cg := _.find_call_given(value)) {
            if (_.spells_same_file(cg.call)) {
                value = _.find_text_of_url(cg.expr) ?? cg.expr;
            } else if (_.calls_builtin(cg.call)) {
                return null;
            } else { break; }
        }
        return value;
    }
    fn find_text_of_url(url: ExprId): ExprId? {
        const above = switch (_.request.bound.parent_of_expr(url)) { .Expr e => e, else => return null };
        if (mk := _.request.hir.member_key(above)) {
            if (mk.obj == url) {
                switch (mk.key) {
                    .Name name => {
                        const bytes = _.atoms.bytes(name);
                        if (std.mem.eql(u8, bytes, "href") || std.mem.eql(u8, bytes, "pathname")) return above;
                    }
                    else => {},
                }
            }
        }
        return null;
    }
    fn find_call_given(value: ExprId): ExprCallPair? {
        let node = value;
        while (true) {
            const parent = switch (_.request.bound.parent_of_expr(node)) { .Expr e => e, else => return null };
            if (_.request.hir.type_assertion_operand(parent) != null) { node = parent; continue; }
            if (parent >= _.request.hir.exprs.len) return null;
            const call = switch (_.request.hir.exprs[parent].kind) { .Call c => c, .New c => c, else => return null, };
            if (call >= _.request.hir.calls.len) return null;
            for (arg of _.request.hir.ids(_.request.hir.calls[call].args)) {
                if (arg == node) return ExprCallPair{ expr: parent, call: call };
            }
            return null;
        }
    }
    fn calls_builtin(call: CallId): bool {
        if (call >= _.request.hir.calls.len) return false;
        const callee = _.request.hir.skip_type_assertions(_.request.hir.calls[call].callee);
        if (b := _.find_builtin_that_may_be_named(callee)) { if (builtin_origin(b) == .Host) return true; }
        return _.is_export_of_runtime_module(callee);
    }
    fn is_export_of_runtime_module(callee: ExprId): bool {
        let holder = callee;
        if (mk := _.request.hir.member_key(callee)) { holder = _.request.hir.skip_type_assertions(mk.obj); }
        let load: usize? = null;
        if (holder < _.request.hir.exprs.len) {
            switch (_.request.hir.exprs[holder].kind) {
                .Ident => { if (sym := _.find_symbol_read(holder)) load = _.find_load_that_fills(sym); }
                else => load = _.find_load_at(holder),
            }
        }
        if (l := load) { return l < _.request.resolutions.len && loads_runtime_module(_.request.resolutions[l]); }
        return false;
    }
    fn find_load_that_fills(symbol: SymbolId): usize? {
        const info = _.request.bound.symbol(symbol);
        if (info.decls.len == 1) {
            const imp: ImportId? = switch (info.decls[0]) {
                .ImportNamespace i => i,
                .ImportDefault i => i,
                .ImportSpec sp => if (sp < _.request.hir.import_specs.len) _.request.hir.import_specs[sp].import_id else null,
                else => null,
            };
            if (i := imp) return _.request.analysis.import_site_index_for_import(i);
        }
        return switch (_.request.bound.binding_initializer(symbol)) {
            .Expression src => _.find_load_at(_.request.hir.skip_type_assertions(src)),
            .PatternProperty pp => _.find_load_at(_.request.hir.skip_type_assertions(pp.source)),
            else => null,
        };
    }
    fn find_load_at(call: ExprId): usize? {
        if (call >= _.request.hir.exprs.len) return null;
        return switch (_.request.hir.exprs[call].kind) { .Call => _.request.analysis.import_site_of_call(call), else => null, };
    }
    fn spells_same_file(call: CallId): bool {
        if (call >= _.request.hir.calls.len || _.request.hir.calls[call].args.len != 1) return false;
        const callee = _.request.hir.skip_type_assertions(_.request.hir.calls[call].callee);
        if (urls := worker_builtins().urls) {
            if (exp := _.find_export_named(callee, urls)) {
                if (exp == KNOWN_FILE_URL_TO_PATH || exp == KNOWN_PATH_TO_FILE_URL) return true;
            }
        }
        if (ctor := _.find_constructor_called(call)) return ctor == .Url;
        return false;
    }
    fn look_at_name_of_worker_constructor(*_, expression: ExprId) {
        const is_none = switch (_.request.bound.parent_of_expr(expression)) { .None => true, else => false };
        if (is_none) return;
        const seen: WorkerConstructorUse = if (_.is_constructed_or_only_tested(expression)) .Named else .HandedOn;
        _.found.worker_constructor.raise_to(seen);
    }
    fn find_node_of_site(kind: ImportSiteKind): NodeData {
        return switch (kind) {
            .Import i => if (i < _.request.hir.imports.len) NodeData{ Stmt: _.request.hir.imports[i].stmt } else NodeData{ None: {} },
            .ExportFrom e => if (e < _.request.hir.export_froms.len) NodeData{ Stmt: _.request.hir.export_froms[e].stmt } else NodeData{ None: {} },
            .ExportStar st => NodeData{ Stmt: st },
            .ImportEquals i => if (i < _.request.hir.imports.len) NodeData{ Stmt: _.request.hir.imports[i].stmt } else NodeData{ None: {} },
            else => if (c := kind.call()) NodeData{ Expr: c } else NodeData{ None: {} },
        };
    }
    fn note_node_worker_handed_on(*_, at: NodeData)! {
        _.found.worker_constructor = .HandedOn;
        _.found.node_workers_out_of_sight.append(NodeWorkerOutOfSight{ at: at, is_told_to_evaluate: false })?;
    }
    fn look_at_loads_of_worker_threads(*_)! {
        const threads = worker_builtins().threads;
        if (threads == null) return;
        let bound_at: NodeData? = null;
        let escapes_at: NodeData? = null;
        let is_loaded_by_uncertain_name = false;
        const n = @min(_.request.analysis.import_sites.len, _.request.resolutions.len);
        let i: usize = 0;
        while (i < n) : (i += 1) {
            const site = _.request.analysis.import_sites[i];
            const res = _.request.resolutions[i];
            if (!may_load(res, threads.?)) continue;
            const is_certain = switch (res) { .Constant => true, .Computed => false };
            switch (site.kind) {
                .Import, .Require, .ImportMetaRequire, .GetBuiltinModule => {
                    if (is_certain) {
                        if (bound_at == null) bound_at = _.find_node_of_site(site.kind);
                    } else { is_loaded_by_uncertain_name = true; }
                }
                .ExportFrom exp => {
                    if (is_certain) {
                        if (exp < _.request.hir.export_froms.len) {
                            const items = _.request.hir.export_froms[exp].items;
                            let j = @as(usize, items.start);
                            const end = j + @as(usize, items.len);
                            while (j < end && j < _.request.hir.export_items.len) : (j += 1) {
                                const it = _.request.hir.export_items[j];
                                if (!it.type_only && (it.local == KNOWN_DEFAULT || _.is_name_of_worker(it.local))) {
                                    if (escapes_at == null) escapes_at = _.find_node_of_site(site.kind);
                                    break;
                                }
                            }
                        }
                    } else { is_loaded_by_uncertain_name = true; }
                }
                .RequireResolve, .ImportMetaResolve, .MockModule, .JsxRuntime, .JsxPackage => {},
                else => {
                    if (is_certain) {
                        if (escapes_at == null) escapes_at = _.find_node_of_site(site.kind);
                    } else { is_loaded_by_uncertain_name = true; }
                }
            }
        }
        if (bound_at != null && escapes_at == null) {
            let escapes = false;
            for (ec of _.request.bound.eval_calls) {
                if (!_.request.analysis.decisions.is_dead_expr(ec)) { escapes = true; break; }
            }
            if (!escapes) {
                for (b of _.request.bound.exported_bindings) {
                    switch (b) {
                        .Symbol sym => { if (_.holds_worker_threads(sym) || _.holds_node_worker(sym)) { escapes = true; break; } }
                        else => {},
                    }
                }
            }
            if (!escapes) {
                for (b of _.request.analysis.unspelled_bindings) {
                    switch (b) {
                        .Symbol sym => { if (_.holds_worker_threads(sym) || _.holds_node_worker(sym)) { escapes = true; break; } }
                        else => {},
                    }
                }
            }
            if (escapes) escapes_at = bound_at;
        }
        if (is_loaded_by_uncertain_name) _.found.worker_constructor = .HandedOn;
        if (at := escapes_at) { _.note_node_worker_handed_on(at)?; return; }
        if (bound_at == null) return;
        let ei: usize = 0;
        while (ei < _.request.hir.exprs.len) : (ei += 1) {
            const expr = @as(ExprId, @intCast(ei));
            const may_name_part = switch (_.request.hir.exprs[ei].kind) { .Ident, .Dot, .Index, .Call => true, else => false, };
            const is_none = switch (_.request.bound.parent_of_expr(expr)) { .None => true, else => false };
            if (!may_name_part || _.request.analysis.decisions.is_dead_expr(expr) || is_none) continue;
            let is_handed_on = false;
            if (_.is_node_worker(expr)) {
                _.found.worker_constructor.raise_to(.Named);
                is_handed_on = !_.is_constructed_or_only_tested(expr);
            } else { is_handed_on = _.names_worker_threads(expr) && !_.reads_only_named_members(expr); }
            if (is_handed_on) {
                _.note_node_worker_handed_on(NodeData{ Expr: expr })?;
                return;
            }
        }
    }
    fn find_builtin_that_may_be_named(expression: ExprId): BuiltinId? {
        if (r := _.builtins.of_expr(expression)) {
            return switch (r) {
                .Builtin id => id,
                .DynamicGlobal id => id,
                .IntrinsicBuiltin id => id,
                .IntrinsicOther => null,
            };
        }
        return _.find_member_of_dynamic_global(expression);
    }
    fn find_member_of_dynamic_global(member: ExprId): BuiltinId? {
        const mk = _.request.hir.member_key(member);
        if (mk == null) return null;
        const name = switch (mk.?.key) { .Name n => n, else => return null };
        const obj = _.request.hir.skip_type_assertions(mk.?.obj);
        if (r := _.builtins.of_expr(obj)) {
            switch (r) {
                .DynamicGlobal id => { if (id == BUILTIN_GLOBAL_THIS) return builtin_global_by_name(_.atoms.bytes(name)); }
                else => {},
            }
        }
        return null;
    }
    fn look_at_constructions_behind_module_handed_on(*_)! {
        if (!_.found.worker_constructor.is_handed_on()) return;
        let i: usize = 0;
        while (i < _.request.hir.exprs.len) : (i += 1) {
            const expr = @as(ExprId, @intCast(i));
            const call = switch (_.request.hir.exprs[i].kind) { .New c => c, else => continue };
            if (call >= _.request.hir.calls.len) continue;
            const callee = _.request.hir.skip_type_assertions(_.request.hir.calls[call].callee);
            const mk = _.request.hir.member_key(callee);
            if (mk == null) continue;
            const member = switch (mk.?.key) { .Name m => m, else => continue };
            const is_none = switch (_.request.bound.parent_of_expr(expr)) { .None => true, else => false };
            if (_.is_name_of_worker(member) && !_.request.analysis.decisions.is_dead_expr(expr) && !is_none && _.find_constructor_called(call) == null) {
                _.add_start_of_worker(expr, call, _.request.hir.calls[call].callee)?;
            }
        }
    }
    fn find_constructor_called(call: CallId): Constructor? {
        if (call >= _.request.hir.calls.len) return null;
        return _.find_constructor(_.request.hir.calls[call].callee);
    }
    fn find_inherited_constructor(start_callee: ExprId): ExprId {
        let callee = start_callee;
        let met_buf: [16]ClassId = undefined;
        let met_len: usize = 0;
        while (true) {
            callee = _.request.hir.skip_type_assertions(callee);
            if (callee >= _.request.hir.exprs.len) return callee;
            let cls: ClassId? = null;
            switch (_.request.hir.exprs[callee].kind) {
                .Class c => cls = c,
                .Ident => {
                    if (sym := _.find_symbol_read(callee)) {
                        if (_.request.bound.is_stable_binding(sym)) {
                            switch (_.request.bound.binding_initializer(sym)) {
                                .Class c => cls = c,
                                else => {},
                            }
                        }
                    }
                }
                else => {},
            }
            if (c := cls) {
                let seen = false;
                let k: usize = 0;
                while (k < met_len) : (k += 1) { if (met_buf[k] == c) { seen = true; break; } }
                if (seen || met_len >= 16 || c >= _.request.hir.classes.len) return callee;
                met_buf[met_len] = c;
                met_len += 1;
                const heritage = _.request.hir.classes[c].heritage;
                if (heritage == EXPR_ID_NONE) return callee;
                callee = heritage;
            } else { return callee; }
        }
    }
    fn find_constructor(raw_callee: ExprId): Constructor? {
        const known = worker_builtins();
        const callee = _.find_inherited_constructor(raw_callee);
        if (id := _.find_builtin_that_may_be_named(callee)) {
            if (known.constructor != null && id == known.constructor.?) return .Worker;
            if (known.url_constructor != null && id == known.url_constructor.?) return .Url;
        }
        if (_.is_node_worker(callee)) return .Worker;
        return null;
    }
    fn add_start_of_worker(*_, construction: ExprId, call: CallId, raw_callee: ExprId)! {
        _.found.worker_constructor.raise_to(.Named);
        if (call >= _.request.hir.calls.len) return;
        const args = _.request.hir.ids(_.request.hir.calls[call].args);
        if (args.len == 0) return;
        const argument = args[0];
        const options: ExprId? = if (args.len >= 2) args[1] else null;
        if (opt := options) _.add_preloads(construction, opt)?;
        const nf = _.find_name_given_to_worker(argument)?;
        const callee = _.find_inherited_constructor(raw_callee);
        const builtin = _.find_builtin_that_may_be_named(callee);
        const is_of_web = builtin != null && worker_builtins().constructor != null && builtin.? == worker_builtins().constructor.?;
        const is_told_to_eval = if (opt := options) _.find_setting(opt, "eval") != null else false;
        const is_name_in_sight = nf.form.eql(WorkerNameForm{ OwnFile: {} }) || !_.may_be_out_of_sight(nf.name);
        const may_be_out = is_told_to_eval || !is_name_in_sight;
        if (may_be_out && !is_of_web) {
            _.found.node_workers_out_of_sight.append(NodeWorkerOutOfSight{
                at: NodeData{ Expr: construction },
                is_told_to_evaluate: is_told_to_eval,
            })?;
        } else if (!may_be_out && !is_of_web) { _.found.named_node_workers.append(construction)?; }
        if (_.is_inline_worker_source(nf.name)) { _.found.starts_worker_out_of_sight = true; return; }
        const is_on_trust = _.is_worker_named_on_trust(argument, nf.form);
        _.found.starts_worker_out_of_sight = _.found.starts_worker_out_of_sight || !is_name_in_sight || is_on_trust;
        _.found.worker_starts.append(WorkerStart{
            at: construction,
            name_node: argument,
            name: nf.name,
            form: nf.form,
            place: PlaceOfName{ Constructor: is_on_trust },
        })?;
    }
    fn add_preloads(*_, construction: ExprId, options: ExprId)! {
        let literals = std.array_list.Managed(ExprId).init(_.allocator);
        defer literals.deinit();
        literals.append(_.find_value_under_name(options))?;
        let looked_at: usize = 0;
        while (looked_at < literals.items.len) : (looked_at += 1) {
            const literal = literals.items[looked_at];
            if (literal >= _.request.hir.exprs.len) continue;
            const props = switch (_.request.hir.exprs[literal].kind) { .Object p => p, else => continue };
            let i = @as(usize, props.start);
            const end = i + @as(usize, props.len);
            while (i < end && i < _.request.hir.props.len) : (i += 1) {
                const prop = _.request.hir.props[i];
                if (prop.kind == .Spread) {
                    const sp = _.find_value_under_name(prop.value);
                    let exists = false;
                    for (l of literals.items) { if (l == sp) { exists = true; break; } }
                    if (!exists) literals.append(sp)?;
                } else if (prop.kind == .Init || prop.kind == .Shorthand) {
                    switch (prop.key) {
                        .Name name => {
                            if (std.mem.eql(u8, _.atoms.bytes(name), "preload")) {
                                _.add_files_preloaded(construction, prop.value)?;
                            }
                        }
                        else => {},
                    }
                }
            }
        }
    }
    fn add_files_preloaded(*_, construction: ExprId, preload: ExprId)! {
        let values = std.array_list.Managed(ExprId).init(_.allocator);
        defer values.deinit();
        values.append(_.find_value_under_name(preload))?;
        let looked_at: usize = 0;
        while (looked_at < values.items.len) : (looked_at += 1) {
            const val = values.items[looked_at];
            if (val < _.request.hir.exprs.len) {
                switch (_.request.hir.exprs[val].kind) {
                    .Array held => {
                        for (h of _.request.hir.ids(held)) {
                            const u = _.find_value_under_name(h);
                            let dup = false;
                            for (v of values.items) { if (v == u) { dup = true; break; } }
                            if (!dup) values.append(u)?;
                        }
                    }
                    .Spread held => {
                        const u = _.find_value_under_name(held);
                        let dup = false;
                        for (v of values.items) { if (v == u) { dup = true; break; } }
                        if (!dup) values.append(u)?;
                    }
                    .Cond cond => {
                        const br = _.request.hir.branches(cond.branches_idx);
                        const y = _.find_value_under_name(br.yes);
                        const n = _.find_value_under_name(br.no);
                        let dup_y = false;
                        let dup_n = false;
                        for (v of values.items) { if (v == y) dup_y = true; if (v == n) dup_n = true; }
                        if (!dup_y) values.append(y)?;
                        if (!dup_n) values.append(n)?;
                    }
                    else => {},
                }
            }
            if (nf := _.find_file_named_by_value(val)?) {
                _.found.worker_starts.append(WorkerStart{
                    at: construction,
                    name_node: val,
                    name: ImportSpecifier{ Constant: nf.name },
                    form: nf.form,
                    place: PlaceOfName{ Preload: {} },
                })?;
            }
        }
    }
    fn find_file_named_by_value(*_, written: ExprId): AtomFormPair?! {
        if (text := _.find_constant_text(written)) {
            return AtomFormPair{ name: text, form: WorkerNameForm{ AsWritten: {} } };
        }
        for (p of _.request.analysis.decisions.paths_from_own_dir) {
            if (p.expr == written) return AtomFormPair{ name: p.name, form: WorkerNameForm{ FromOwnFolder: {} } };
        }
        let url = written;
        if (written < _.request.hir.exprs.len) {
            switch (_.request.hir.exprs[written].kind) {
                .Call call => {
                    if (_.spells_same_file(call) && call < _.request.hir.calls.len) {
                        const args = _.request.hir.ids(_.request.hir.calls[call].args);
                        if (args.len == 0) return null;
                        url = args[0];
                    }
                }
                else => {
                    if (mk := _.request.hir.member_key(written)) {
                        switch (mk.key) {
                            .Name name => {
                                const b = _.atoms.bytes(name);
                                if (std.mem.eql(u8, b, "href") || std.mem.eql(u8, b, "pathname")) url = mk.obj;
                            }
                            else => {},
                        }
                    }
                }
            }
        }
        url = _.find_value_under_name(url);
        if (load := _.find_load_at(url)) {
            if (load < _.request.analysis.import_sites.len) {
                const site = _.request.analysis.import_sites[load];
                switch (site.specifier) {
                    .Constant name => {
                        return switch (site.kind) {
                            .RequireResolve => AtomFormPair{ name: name, form: WorkerNameForm{ Resolved: .Path } },
                            .ImportMetaResolve => AtomFormPair{ name: name, form: WorkerNameForm{ Resolved: .Url } },
                            else => null,
                        };
                    }
                    else => return null,
                }
            }
        }
        if (url < _.request.hir.exprs.len) {
            switch (_.request.hir.exprs[url].kind) {
                .New call => {
                    if (ctor := _.find_constructor_called(call)) {
                        if (ctor == .Url) {
                            if (found := _.find_file_by_url(call)?) {
                                return AtomFormPair{ name: found.name, form: WorkerNameForm{ FromOwnFolder: {} } };
                            }
                        }
                    }
                }
                else => {},
            }
        }
        return null;
    }
    fn find_value_under_name(raw_expr: ExprId): ExprId {
        const expr = _.request.hir.skip_type_assertions(raw_expr);
        if (expr >= _.request.hir.exprs.len) return expr;
        switch (_.request.hir.exprs[expr].kind) {
            .Ident => {
                if (sym := _.find_symbol_read(expr)) {
                    switch (_.request.bound.binding_initializer(sym)) {
                        .Expression val => return _.request.hir.skip_type_assertions(val),
                        else => {},
                    }
                }
            }
            else => {},
        }
        return expr;
    }
    fn find_name_given_to_worker(*_, argument: ExprId): SpecFormPair! {
        if (site := _.find_import_of_embedded_file(argument)) {
            const name = _.request.analysis.import_sites[site].specifier;
            return SpecFormPair{ name: name, form: WorkerNameForm{ EmbeddedFile: @as(u32, @intCast(site)) } };
        }
        let name: ImportSpecifier = ImportSpecifier{ Unknown: {} };
        if (h := _.request.analysis.find_name_of_worker(argument)) {
            name = h.name;
        } else if (t := _.find_constant_text(argument)) {
            name = ImportSpecifier{ Constant: t };
        } else { name = _.request.analysis.decisions.specifier(argument); }
        if (name.is_unknown()) {
            const clean = _.request.hir.skip_type_assertions(argument);
            if (clean < _.request.hir.exprs.len) {
                switch (_.request.hir.exprs[clean].kind) {
                    .New call => {
                        if (ctor := _.find_constructor_called(call)) {
                            if (ctor == .Url) {
                                if (found := _.find_file_by_url(call)?) {
                                    return SpecFormPair{ name: ImportSpecifier{ Constant: found.name }, form: WorkerNameForm{ FromOwnFolder: {} } };
                                }
                            }
                        }
                    }
                    else => {},
                }
            }
        }
        let has_unknown = name.is_unknown();
        if (!has_unknown) {
            for (alt of _.request.analysis.alternatives_of(name)) {
                if (alt.is_unknown()) { has_unknown = true; break; }
            }
        }
        if (has_unknown) {
            if (_.spells_own_file(argument)) return SpecFormPair{ name: ImportSpecifier{ Unknown: {} }, form: WorkerNameForm{ OwnFile: {} } };
            if (is_in_node_modules(_.request.path)) return SpecFormPair{ name: ImportSpecifier{ Unknown: {} }, form: WorkerNameForm{ AsWritten: {} } };
        }
        let form: WorkerNameForm = WorkerNameForm{ AsWritten: {} };
        if (rf := _.request.analysis.find_resolved_form(argument)) {
            form = WorkerNameForm{ Resolved: rf };
        } else if (_.request.analysis.is_path_from_own_directory(argument)) {
            form = WorkerNameForm{ FromOwnFolder: {} };
        }
        return SpecFormPair{ name: name, form: form };
    }
    fn is_worker_named_on_trust(argument: ExprId, form: WorkerNameForm): bool {
        if (h := _.request.analysis.find_name_of_worker(argument)) return h.is_on_trust;
        const own_folder = switch (form) { .OwnFile, .FromOwnFolder => true, else => false };
        return own_folder && _.request.bound.import_meta_may_be_modified_flag;
    }
    fn look_at_path_stored(*_, op: BinOp?, raw_target: ExprId) {
        const target = _.request.hir.skip_type_assertions(raw_target);
        const mk = _.request.hir.member_key(target);
        if (mk == null) return;
        const is_path_prop = switch (mk.?.key) {
            .Name n => n == KNOWN_META_DIR || n == KNOWN_META_DIRNAME || n == KNOWN_META_FILENAME,
            else => false,
        };
        if (!is_path_prop) return;
        const obj = _.request.hir.skip_type_assertions(mk.?.obj);
        let is_param = false;
        switch (_.request.bound.binding(obj)) {
            .Symbol sym => {
                const info = _.request.bound.symbol(sym);
                if (info.decls.len == 1) {
                    is_param = switch (info.decls[0]) { .Param => true, else => false };
                }
            }
            else => {},
        }
        const is_stored = op == null || (op.? != .Nullish && op.? != .Or);
        _.found.stores_path_of_parameter = _.found.stores_path_of_parameter || (is_param && is_stored);
    }
    fn follow_own_expr(raw: ExprId): ExprId {
        const written = _.request.hir.skip_type_assertions(raw);
        if (written < _.request.hir.exprs.len) {
            switch (_.request.hir.exprs[written].kind) {
                .Ident => {
                    if (sym := _.find_symbol_read(written)) { if (!_.request.bound.is_stable_binding(sym)) return written; }
                }
                else => {},
            }
        }
        return _.find_value_under_name(written);
    }
    fn spells_own_file(written: ExprId): bool {
        if (_.request.bound.writes_import_meta_path_flag) return false;
        let passed: [16]ExprId = undefined;
        let passed_len: usize = 0;
        let value = _.follow_own_expr(written);
        while (value < _.request.hir.exprs.len) {
            const call: CallId? = switch (_.request.hir.exprs[value].kind) { .Call c => c, .New c => c, else => null, };
            if (call == null || !_.spells_same_file(call.?) || call.? >= _.request.hir.calls.len) break;
            const args = _.request.hir.ids(_.request.hir.calls[call.?].args);
            if (args.len == 0) break;
            let seen = false;
            let k: usize = 0;
            while (k < passed_len) : (k += 1) { if (passed[k] == value) { seen = true; break; } }
            if (seen || passed_len >= 16) break;
            passed[passed_len] = value;
            passed_len += 1;
            value = _.follow_own_expr(args[0]);
        }
        return _.names_own_url(value);
    }
    fn is_inline_worker_source(name: ImportSpecifier): bool {
        switch (name) {
            .Constant start => return is_name_of_text(_.atoms.bytes(start)),
            .Pattern p => return is_name_of_text(_.atoms.bytes(p.prefix)),
            .OneOf => {
                const alts = _.request.analysis.alternatives_of(name);
                if (alts.len == 0) return false;
                for (alt of alts) {
                    const ok = switch (alt) {
                        .Constant s => is_name_of_text(_.atoms.bytes(s)),
                        .Pattern p => is_name_of_text(_.atoms.bytes(p.prefix)),
                        else => false,
                    };
                    if (!ok) return false;
                }
                return true;
            }
            .Unknown => return false,
        }
    }
    fn may_be_out_of_sight(name: ImportSpecifier): bool {
        switch (name) {
            .Unknown => return true,
            .OneOf => {
                for (alt of _.request.analysis.alternatives_of(name)) {
                    if (alt.is_unknown() || _.is_inline_worker_source(alt)) return true;
                }
                return false;
            }
            else => return _.is_inline_worker_source(name),
        }
    }
    fn find_constant_text(raw_expr: ExprId): Atom? {
        const expr = _.request.hir.skip_type_assertions(raw_expr);
        return switch (_.request.analysis.decisions.constant(expr)) {
            .Constant c => switch (c) { .String t => t, .Other => null },
            .ConstantOutsideDeadZone c => switch (c) { .String t => t, .Other => null },
            .Unknown => null,
        };
    }
    fn find_import_of_embedded_file(raw_arg: ExprId): usize? {
        const argument = _.request.hir.skip_type_assertions(raw_arg);
        const value = _.find_value_under_name(argument);
        if (value != argument) {
            const holder = _.find_symbol_read(argument);
            if (holder == null || !_.request.bound.is_stable_binding(holder.?) || _.request.bound.has_dynamic_lookup(argument)) {
                return null;
            }
        }
        let name = value;
        let is_member = false;
        if (mk := _.request.hir.member_key(value)) {
            switch (mk.key) {
                .Name member => {
                    if (member != KNOWN_DEFAULT) return null;
                    name = _.request.hir.skip_type_assertions(mk.obj);
                    is_member = true;
                }
                else => return null,
            }
        }
        if (name >= _.request.hir.exprs.len) return null;
        const is_ident = switch (_.request.hir.exprs[name].kind) { .Ident => true, else => false };
        if (!is_ident) return null;
        const symbol = _.find_symbol_read(name);
        if (symbol == null) return null;
        const info = _.request.bound.symbol(symbol.?);
        if (info.decls.len != 1) return null;
        let imp: ImportId? = null;
        switch (info.decls[0]) {
            .ImportDefault i => { if (!is_member) imp = i; }
            .ImportNamespace i => { if (is_member) imp = i; }
            .ImportSpec sp => {
                if (!is_member && sp < _.request.hir.import_specs.len && _.request.hir.import_specs[sp].imported == KNOWN_DEFAULT) {
                    imp = _.request.hir.import_specs[sp].import_id;
                }
            }
            else => {},
        }
        if (imp == null || _.request.bound.has_dynamic_lookup(name) || imp.? >= _.request.hir.imports.len) return null;
        const written = _.request.hir.import_attribute(_.request.hir.imports[imp.?].attributes, KNOWN_TYPE);
        if (written == null) return null;
        if (loader_from_string(_.atoms.bytes(written.?)) != .File) return null;
        return _.request.analysis.import_site_index_for_import(imp.?);
    }
    fn find_file_named_by_own_url(*_, call: CallId): ExprAtomPair?! {
        const found = _.find_file_by_url(call)?;
        if (found == null) return null;
        const text = _.find_constant_text(found.?.expr);
        if (text == null) return null;
        if (!is_plain_relative_path(_.atoms.bytes(text.?))) return null;
        return found;
    }
    fn find_file_by_url(*_, call: CallId): ExprAtomPair?! {
        if (call >= _.request.hir.calls.len) return null;
        const args = _.request.hir.ids(_.request.hir.calls[call].args);
        if (args.len < 2) return null;
        const written = args[0];
        const base = args[1];
        if (!_.names_own_url(base) || _.request.bound.writes_import_meta_path_flag) return null;
        const text_atom = _.find_constant_text(written);
        if (text_atom == null) return null;
        let path_opt = decode_relative_url(_.allocator, _.atoms.bytes(text_atom.?));
        if (path_opt == null) return null;
        defer path_opt.?.deinit();
        let name_atom: Atom = ATOM_NONE;
        if (std.mem.startsWith(u8, path_opt.?.items, "./")) {
            name_atom = _.atoms.intern(path_opt.?.items)?;
        } else {
            let prefixed = std.array_list.Managed(u8).init(_.allocator);
            defer prefixed.deinit();
            prefixed.appendSlice("./")?;
            prefixed.appendSlice(path_opt.?.items)?;
            name_atom = _.atoms.intern(prefixed.items)?;
        }
        return ExprAtomPair{ expr: written, name: name_atom };
    }
    fn names_own_url(expression: ExprId): bool {
        const known = worker_builtins();
        const clean = _.request.hir.skip_type_assertions(expression);
        if (b := _.builtins.builtin_of_expression(clean)) { return known.own_url != null && b == known.own_url.?; }
        if (mk := _.request.hir.member_key(clean)) {
            switch (mk.key) {
                .Name name => {
                    const obj_b = _.builtins.builtin_of_expression(_.request.hir.skip_type_assertions(mk.obj));
                    return obj_b != null && obj_b.? == BUILTIN_IMPORT_META && _.is_named(name, known.name_of_own_url);
                }
                else => {},
            }
        }
        return false;
    }
    fn is_worker_argument(url: ExprId): bool {
        let node = url;
        while (true) {
            const parent = switch (_.request.bound.parent_of_expr(node)) { .Expr p => p, else => return false };
            if (_.request.hir.type_assertion_operand(parent) != null) { node = parent; continue; }
            if (parent >= _.request.hir.exprs.len) return false;
            const call = switch (_.request.hir.exprs[parent].kind) { .New c => c, else => return false };
            if (call >= _.request.hir.calls.len) return false;
            const args = _.request.hir.ids(_.request.hir.calls[call].args);
            if (args.len == 0 || args[0] != node) return false;
            if (ctor := _.find_constructor_called(call)) return ctor == .Worker;
            return false;
        }
    }
    fn is_constructed_or_only_tested(mention: ExprId): bool {
        let node = mention;
        while (true) {
            let parent: ExprId = EXPR_ID_NONE;
            switch (_.request.bound.parent_of_expr(node)) {
                .Expr p => parent = p,
                .Stmt st => return is_condition_or_unused(_.request.hir, node, st),
                .VarInit decl => {
                    if (decl >= _.request.hir.var_decls.len) return false;
                    const pat = _.request.hir.var_decls[decl].pat;
                    if (!_.is_stable_unexported_name(pat)) return false;
                    return switch (_.request.bound.initialized_binding(pat)) {
                        .Symbol sym => _.holds_node_worker(sym),
                        else => false,
                    };
                }
                else => return false,
            }
            if (parent >= _.request.hir.exprs.len) return false;
            if (_.request.hir.type_assertion_operand(parent) != null) { node = parent; continue; }
            switch (_.request.hir.exprs[parent].kind) {
                .New call => return call < _.request.hir.calls.len && _.request.hir.skip_type_assertions(_.request.hir.calls[call].callee) == mention,
                .Unary u => return u.op == .Not || u.op == .Typeof || u.op == .Void,
                .Binary b => {
                    if (b.op == .Instanceof) return node == b.right;
                    if (b.op == .EqEq || b.op == .NotEq || b.op == .EqEqEq || b.op == .NotEqEq) return true;
                    if ((b.op == .And || b.op == .Comma) && node == b.left) return true;
                    if (b.op == .And || b.op == .Or || b.op == .Nullish || b.op == .Comma) { node = parent; continue; }
                    return false;
                }
                .Cond c => { if (node == c.test_expr) return true; node = parent; continue; }
                else => return false,
            }
        }
    }
    fn is_named(name: Atom, listed: BuiltinName?): bool {
        if (l := listed) return std.mem.eql(u8, _.atoms.bytes(name), builtin_name_text(l));
        return false;
    }
    fn is_name_of_worker(name: Atom): bool { return _.is_named(name, worker_builtins().name_of_constructor); }
    fn find_symbol_read(name: ExprId): SymbolId? {
        return switch (_.request.bound.binding(name)) {
            .Symbol sym => if (_.request.bound.is_evaluated_ident(name)) sym else null,
            else => null,
        };
    }
    fn loads_module(site_opt: usize?, module: RuntimeModule): bool {
        if (site_opt == null) return false;
        const site = site_opt.?;
        if (site >= _.request.analysis.import_sites.len || site >= _.request.resolutions.len) return false;
        const evals_mod = switch (_.request.analysis.import_sites[site].kind) {
            .Import, .Require, .ImportMetaRequire, .GetBuiltinModule => true,
            else => false,
        };
        const res = _.request.resolutions[site];
        const is_const = switch (res) { .Constant => true, .Computed => false };
        return evals_mod && is_const && may_load(res, module);
    }
    fn requires_module(call: ExprId, module: RuntimeModule): bool {
        if (call >= _.request.hir.exprs.len) return false;
        const is_call = switch (_.request.hir.exprs[call].kind) { .Call => true, else => false };
        return is_call && _.loads_module(_.request.analysis.import_site_of_call(call), module);
    }
    fn holds_module(symbol: SymbolId, module: RuntimeModule): bool {
        const info = _.request.bound.symbol(symbol);
        if (info.decls.len == 1) {
            let imp: ImportId? = null;
            switch (info.decls[0]) {
                .ImportNamespace i => imp = i,
                .ImportDefault i => imp = i,
                .ImportSpec sp => {
                    if (sp < _.request.hir.import_specs.len && _.request.hir.import_specs[sp].imported == KNOWN_DEFAULT) {
                        imp = _.request.hir.import_specs[sp].import_id;
                    }
                }
                else => {},
            }
            if (i := imp) return _.loads_module(_.request.analysis.import_site_index_for_import(i), module);
        }
        return switch (_.request.bound.binding_initializer(symbol)) {
            .Expression src => _.requires_module(_.request.hir.skip_type_assertions(src), module),
            else => false,
        };
    }
    fn names_module(expression: ExprId, module: RuntimeModule): bool {
        if (expression >= _.request.hir.exprs.len) return false;
        return switch (_.request.hir.exprs[expression].kind) {
            .Call => _.requires_module(expression, module),
            .Ident => if (sym := _.find_symbol_read(expression)) _.holds_module(sym, module) else false,
            else => false,
        };
    }
    fn find_export_read_off_module(member: ExprId, module: RuntimeModule): Atom? {
        if (mk := _.request.hir.member_key(member)) {
            switch (mk.key) {
                .Name name => { if (_.names_module(_.request.hir.skip_type_assertions(mk.obj), module)) return name; }
                else => {},
            }
        }
        return null;
    }
    fn find_export_held(symbol: SymbolId, module: RuntimeModule): Atom? {
        const info = _.request.bound.symbol(symbol);
        if (info.decls.len == 1) {
            switch (info.decls[0]) {
                .ImportSpec sp => {
                    if (sp < _.request.hir.import_specs.len) {
                        const spec = _.request.hir.import_specs[sp];
                        if (_.loads_module(_.request.analysis.import_site_index_for_import(spec.import_id), module)) {
                            return spec.imported;
                        }
                    }
                    return null;
                }
                else => {},
            }
        }
        return switch (_.request.bound.binding_initializer(symbol)) {
            .PatternProperty pp => {
                if (pp.path.len == 1 && _.names_module(_.request.hir.skip_type_assertions(pp.source), module)) return pp.path[0];
                return null;
            }
            .Expression src => _.find_export_read_off_module(_.request.hir.skip_type_assertions(src), module),
            else => null,
        };
    }
    fn find_export_named(expression: ExprId, module: RuntimeModule): Atom? {
        if (expression >= _.request.hir.exprs.len) return null;
        return switch (_.request.hir.exprs[expression].kind) {
            .Dot, .Index => _.find_export_read_off_module(expression, module),
            .Ident => if (sym := _.find_symbol_read(expression)) _.find_export_held(sym, module) else null,
            else => null,
        };
    }
    fn holds_worker_threads(symbol: SymbolId): bool {
        if (t := worker_builtins().threads) return _.holds_module(symbol, t);
        return false;
    }
    fn holds_node_worker(symbol: SymbolId): bool {
        if (t := worker_builtins().threads) { if (exp := _.find_export_held(symbol, t)) return _.is_name_of_worker(exp); }
        return false;
    }
    fn names_worker_threads(expression: ExprId): bool {
        if (t := worker_builtins().threads) return _.names_module(expression, t);
        return false;
    }
    fn is_node_worker(expression: ExprId): bool {
        if (t := worker_builtins().threads) { if (exp := _.find_export_named(expression, t)) return _.is_name_of_worker(exp); }
        return false;
    }
    fn reads_only_named_members(mention: ExprId): bool {
        let node = mention;
        while (true) {
            switch (_.request.bound.parent_of_expr(node)) {
                .Expr parent => {
                    if (_.request.hir.type_assertion_operand(parent) != null) { node = parent; continue; }
                    if (mk := _.request.hir.member_key(parent)) {
                        return switch (mk.key) { .Name name => mk.obj == node && name != KNOWN_DEFAULT, else => false, };
                    }
                    return false;
                }
                .VarInit decl => {
                    if (decl >= _.request.hir.var_decls.len) return false;
                    return _.binds_only_named_members(_.request.hir.var_decls[decl].pat, mention);
                }
                .Stmt st => {
                    if (st >= _.request.hir.stmts.len) return false;
                    return switch (_.request.hir.stmts[st].kind) { .Expr => true, else => false };
                }
                else => return false,
            }
        }
    }
    fn is_stable_unexported_name(pat: PatId): bool {
        if (pat >= _.request.hir.pats.len) return false;
        const is_ident = switch (_.request.hir.pats[pat].kind) { .Ident => true, else => false };
        if (!is_ident) return false;
        return switch (_.request.bound.initialized_binding(pat)) {
            .Symbol sym => _.request.bound.is_stable_binding(sym) && !_.request.bound.is_exported_symbol(sym),
            else => false,
        };
    }
    fn binds_only_named_members(pattern: PatId, mention: ExprId): bool {
        if (pattern >= _.request.hir.pats.len) return false;
        switch (_.request.hir.pats[pattern].kind) {
            .Ident => {
                const is_call = mention < _.request.hir.exprs.len && switch (_.request.hir.exprs[mention].kind) { .Call => true, else => false };
                return is_call && _.is_stable_unexported_name(pattern);
            }
            .Object props => {
                let i = @as(usize, props.start);
                const end = i + @as(usize, props.len);
                while (i < end && i < _.request.hir.pat_props.len) : (i += 1) {
                    const prop = _.request.hir.pat_props[i];
                    const name = switch (prop.key) { .Name n => n, else => return false };
                    const ctor_escapes = _.is_name_of_worker(name) && (prop.default_expr != EXPR_ID_NONE || !_.is_stable_unexported_name(prop.value));
                    if (prop.is_rest || name == KNOWN_DEFAULT || ctor_escapes) return false;
                }
                return true;
            }
            .Array, .Missing => return false,
        }
    }
    ~init() { _.atoms.~init(); _.found.~init(); _.holders_of_own_file.deinit(); }
}
pub struct PathOptions { module_prefix: []const u8, root_directory: []const u8, }
pub fn is_absolute(path: []const u8): bool {
    if (std.mem.startsWith(u8, path, "/")) return true;
    return path.len >= 3 && std.ascii.isAlphabetic(path[0]) && path[1] == ':' && path[2] == '/';
}
pub fn with_forward_slashes(allocator: std.mem.Allocator, path: []const u8): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    for (b of path) out.append(if (b == '\\') '/' else b)?;
    return out;
}
fn hex_upper_char(nibble: u8): u8 { return if (nibble < 10) '0' + nibble else 'A' + (nibble - 10); }
pub fn write_file_url(allocator: std.mem.Allocator, path: []const u8): std.array_list.Managed(u8)?! {
    if (!is_absolute(path)) return null;
    let url = std.array_list.Managed(u8).init(allocator);
    errdefer url.deinit();
    url.appendSlice("file://")?;
    if (!std.mem.startsWith(u8, path, "/")) url.append('/')?;
    for (byte of path) {
        const excluded = byte == '"' || byte == '#' || byte == '%' || byte == '<' || byte == '>'
            || byte == '?' || byte == '`' || byte == '{' || byte == '}' || byte == '\\'
            || byte == '[' || byte == ']' || byte == '^' || byte == '|' || byte == '~';
        if (std.ascii.isPrint(byte) && byte != ' ' && !excluded) {
            url.append(byte)?;
        } else { url.append('%')?; url.append(hex_upper_char(byte >> 4))?; url.append(hex_upper_char(byte & 0x0F))?; }
    }
    return url;
}
pub fn write_url_of_module(allocator: std.mem.Allocator, public_path: []const u8): std.array_list.Managed(u8)?! {
    let fwd = with_forward_slashes(allocator, public_path)?;
    defer fwd.deinit();
    return write_file_url(allocator, fwd.items)?;
}
pub fn write_url_of_path(allocator: std.mem.Allocator, path: []const u8): std.array_list.Managed(u8)?! {
    let norm = with_separators_of_program(allocator, path)?;
    defer norm.deinit();
    return write_file_url(allocator, norm.items)?;
}
pub fn join_to_url_of_module(allocator: std.mem.Allocator, public_path: []const u8, name: []const u8): std.array_list.Managed(u8)?! {
    let url = write_url_of_module(allocator, public_path)?;
    if (url == null) return null;
    defer url.?.deinit();
    let kept = std.array_list.Managed([]const u8).init(allocator);
    defer kept.deinit();
    let it = std.mem.splitScalar(u8, url.?.items[7..], '/');
    while (seg := it.next()) { if (seg.len > 0) kept.append(seg)?; }
    const floor: usize = if (kept.items.len > 0 && kept.items[0].len == 2 && std.ascii.isAlphabetic(kept.items[0][0]) && kept.items[0][1] == ':') 1 else 0;
    if (kept.items.len > 0) * = kept.pop();
    let nit = std.mem.splitScalar(u8, name, '/');
    while (seg := nit.next()) {
        if (seg.len == 0 || std.mem.eql(u8, seg, ".")) continue;
        if (std.mem.eql(u8, seg, "..")) {
            if (kept.items.len > floor) * = kept.pop();
        } else { kept.append(seg)?; }
    }
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    out.appendSlice("file:///")?;
    let i: usize = 0;
    while (i < kept.items.len) : (i += 1) { if (i > 0) out.append('/')?; out.appendSlice(kept.items[i])?; }
    return out;
}
pub fn read_file_url(allocator: std.mem.Allocator, url: []const u8): std.array_list.Managed(u8)?! {
    if (!std.mem.startsWith(u8, url, "file://")) return null;
    const written = url[7..];
    if (!std.mem.startsWith(u8, written, "/") || std.mem.indexOfAny(u8, written, "?#") != null) return null;
    let path = std.array_list.Managed(u8).init(allocator);
    errdefer path.deinit();
    let i: usize = 0;
    while (i < written.len) {
        const b = written[i];
        i += 1;
        if (b != '%') { path.append(b)?; continue; }
        if (i + 2 > written.len) { path.deinit(); return null; }
        const hi = hex_digit_value(written[i]);
        const lo = hex_digit_value(written[i + 1]);
        if (hi == null || lo == null) { path.deinit(); return null; }
        i += 2;
        path.append(hi.? * 16 + lo.?)?;
    }
    if (path.items.len > 1 && is_absolute(path.items[1..])) {
        let stripped = std.array_list.Managed(u8).init(allocator);
        errdefer stripped.deinit();
        stripped.appendSlice(path.items[1..])?;
        path.deinit();
        return stripped;
    }
    return path;
}
pub fn resolve_paths(allocator: std.mem.Allocator, parts: []const []const u8): std.array_list.Managed(u8)?! {
    let first: usize? = null;
    let idx = parts.len;
    while (idx > 0) {
        idx -= 1;
        if (is_absolute(parts[idx])) { first = idx; break; }
    }
    if (first == null) return null;
    const root_len: usize = if (std.mem.startsWith(u8, parts[first.?], "/")) 1 else 3;
    let segments = std.array_list.Managed([]const u8).init(allocator);
    defer segments.deinit();
    let pi = first.?;
    while (pi < parts.len) : (pi += 1) {
        const part = parts[pi];
        if (std.mem.indexOfScalar(u8, part, '\\') != null || std.mem.indexOfScalar(u8, part, 0) != null) return null;
        const slice = if (pi == first.?) part[root_len..] else part;
        let it = std.mem.splitScalar(u8, slice, '/');
        while (seg := it.next()) {
            if (seg.len == 0 || std.mem.eql(u8, seg, ".")) continue;
            if (std.mem.eql(u8, seg, "..")) {
                if (segments.items.len > 0) * = segments.pop();
            } else { segments.append(seg)?; }
        }
    }
    let resolved = std.array_list.Managed(u8).init(allocator);
    errdefer resolved.deinit();
    resolved.appendSlice(parts[first.?][0..root_len])?;
    let i: usize = 0;
    while (i < segments.items.len) : (i += 1) { if (i > 0) resolved.append('/')?; resolved.appendSlice(segments.items[i])?; }
    return resolved;
}
fn with_separators_of_program(allocator: std.mem.Allocator, directory: []const u8): std.array_list.Managed(u8)! {
    if (directory.len >= 3 && std.ascii.isAlphabetic(directory[0]) && directory[1] == ':' && directory[2] == '\\') {
        return with_forward_slashes(allocator, directory)?;
    }
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    out.appendSlice(directory)?;
    return out;
}
pub struct AboveRootResult { level: usize, below: []const u8 }
fn read_path_above_root(root: []const u8, levels_above_root: usize, named: []const u8): AboveRootResult? {
    if (levels_above_root == 0) return null;
    const trimmed = if (std.mem.endsWith(u8, root, "/")) root[0..root.len - 1] else root;
    const slash = std.mem.lastIndexOfScalar(u8, trimmed, '/');
    if (slash == null) return null;
    const base = trimmed[0..slash.? + 1];
    if (!std.mem.startsWith(u8, named, base)) return null;
    let rest = named[base.len..];
    let level: usize = 0;
    while (level < levels_above_root && std.mem.startsWith(u8, rest, "_.._/")) { rest = rest[5..]; level += 1; }
    if (level == 0) return null;
    return AboveRootResult{ level: level, below: rest };
}
fn find_way_from_root_directory(
    allocator: std.mem.Allocator,
    root: []const u8,
    levels_above_root: usize,
    named: []const u8,
): std.array_list.Managed(u8)?! {
    if (std.mem.startsWith(u8, named, root)) {
        const below = named[root.len..];
        let out = std.array_list.Managed(u8).init(allocator);
        errdefer out.deinit();
        let it = std.mem.splitScalar(u8, below, '/');
        let first = true;
        while (seg := it.next()) {
            if (!first) out.append('/')?;
            first = false;
            if (std.mem.eql(u8, seg, "_.._")) { out.appendSlice("..")?; } else { out.appendSlice(seg)?; }
        }
        return out;
    }
    const above = read_path_above_root(root, levels_above_root, named);
    if (above == null) return null;
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    let i: usize = 0;
    while (i < above.?.level) : (i += 1) out.appendSlice("../")?;
    out.appendSlice(above.?.below)?;
    return out;
}
pub fn find_way_named_as_in_executable(
    allocator: std.mem.Allocator,
    paths: PathOptions,
    levels_above_root: usize,
    name: []const u8,
): std.array_list.Managed(u8)?! {
    let root = with_forward_slashes(allocator, paths.module_prefix)?;
    defer root.deinit();
    if (std.mem.startsWith(u8, name, "file:")) {
        let decoded = read_file_url(allocator, name)?;
        if (decoded == null) return null;
        defer decoded.?.deinit();
        return find_way_from_root_directory(allocator, root.items, levels_above_root, decoded.?.items)?;
    }
    return find_way_from_root_directory(allocator, root.items, levels_above_root, name)?;
}
pub fn count_highest_level_on_way(way: []const u8): usize {
    let level: isize = 0;
    let highest: isize = 0;
    let it = std.mem.splitScalar(u8, way, '/');
    while (seg := it.next()) {
        if (seg.len == 0 || std.mem.eql(u8, seg, ".")) continue;
        if (std.mem.eql(u8, seg, "..")) { level += 1; } else { level -= 1; }
        if (level > highest) highest = level;
    }
    return @intCast(highest);
}
pub fn find_file_on_way(allocator: std.mem.Allocator, paths: PathOptions, way: []const u8): std.array_list.Managed(u8)?! {
    let root = with_separators_of_program(allocator, paths.root_directory)?;
    defer root.deinit();
    const parts: [2][]const u8 = [root.items, way];
    return resolve_paths(allocator, parts[0..2])?;
}
pub fn find_file_named_as_in_executable(
    allocator: std.mem.Allocator,
    paths: PathOptions,
    levels_above_root: usize,
    name: []const u8,
): std.array_list.Managed(u8)?! {
    let way = find_way_named_as_in_executable(allocator, paths, levels_above_root, name)?;
    if (way == null) return null;
    defer way.?.deinit();
    return find_file_on_way(allocator, paths, way.?.items)?;
}
pub fn source_path_of(allocator: std.mem.Allocator, path: []const u8): std.array_list.Managed(u8)! {
    return with_separators_of_program(allocator, path)?;
}
