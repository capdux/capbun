// Source: bun-v1.5.0 src/sema/program/code_test_host.rs | Eco: standalone
//! In-memory test host, mini statement parser, and compile-context harness for code loading tests.
pub type HostLoader = u32;
pub type HostModuleId = u32;
pub type Atom = u32;
pub type ExprId = u32;
pub type StmtId = u32;
pub type CallId = u32;
pub type JsxId = u32;
pub type ImportId = u32;
pub const TEXT_LOADER: HostLoader = 1;
pub const NATIVE_ADDON_LOADER: HostLoader = 2;
pub const EMBEDDED_FILE_LOADER: HostLoader = 3;
pub const MAX_STRING_BYTES: usize = 1 << 16;
pub const EXPRESSION_EXPECTED: u32 = 1109;
pub const ID_NONE: u32 = 0xFFFF_FFFF;
pub const ATOM_NONE: Atom = 0;
pub const ATOM_REQUIRE: Atom = 1;
pub const RARE_IMPORT_META: u32 = 1 << 0;

pub struct ByteBuf {
    ptr: ([*]u8!)? = null, len_val: usize = 0, cap_val: usize = 0,
    static fn fromSlice(s: []const u8): ByteBuf {
        let b = ByteBuf{};
        b.appendSlice(s);
        return b;
    }
    fn ensureCap(*_, need: usize) {
        if (need <= _.cap_val) return;
        const nc = if (_.cap_val == 0) need else if (_.cap_val * 2 > need) _.cap_val * 2 else need;
        unsafe {
            const mem = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
                else std.heap.c_allocator.alloc(u8, nc) catch @panic("OOM");
            _.ptr = mem.ptr;
            _.cap_val = mem.len;
        }
    }
    fn push(*_, b: u8) {
        _.ensureCap(_.len_val + 1);
        unsafe { let p = _.ptr.?; p[_.len_val] = b; }
        _.len_val += 1;
    }
    fn appendSlice(*_, s: []const u8) {
        if (s.len == 0) return;
        _.ensureCap(_.len_val + s.len);
        unsafe {
            let p = _.ptr.?;
            let i: usize = 0;
            while (i < s.len) : (i += 1) p[_.len_val + i] = s[i];
        }
        _.len_val += s.len;
    }
    fn slice(): []const u8 {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        let empty: [0]u8 = undefined;
        return empty[0..0];
    }
    fn clone(): ByteBuf { return ByteBuf.fromSlice(_.slice()); }
    fn isEmpty(): bool { return _.len_val == 0; }
    fn clear(*_) { _.len_val = 0; }
    ~init() {
        unsafe { if (p := _.ptr) std.heap.c_allocator.free(p[0.._.cap_val]); }
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
    }
}

pub struct List<T> {
    ptr: ([*]T!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn ensureCap(*_, need: usize) {
        if (need <= _.cap_val) return;
        const nc = if (_.cap_val == 0) need else if (_.cap_val * 2 > need) _.cap_val * 2 else need;
        unsafe {
            const mem = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
                else std.heap.c_allocator.alloc(T, nc) catch @panic("OOM");
            _.ptr = mem.ptr;
            _.cap_val = mem.len;
        }
    }
    fn push(*_, val: T) {
        _.ensureCap(_.len_val + 1);
        unsafe { let p = _.ptr.?; p[_.len_val] = val; }
        _.len_val += 1;
    }
    fn appendSlice(*_, s: []const T) {
        if (s.len == 0) return;
        _.ensureCap(_.len_val + s.len);
        unsafe {
            let p = _.ptr.?;
            let i: usize = 0;
            while (i < s.len) : (i += 1) p[_.len_val + i] = s[i];
        }
        _.len_val += s.len;
    }
    fn pop(*_): T? {
        if (_.len_val == 0) return null;
        _.len_val -= 1;
        return unsafe { _.ptr.?[_.len_val] };
    }
    fn slice(): []const T {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        let empty: [0]T = undefined;
        return empty[0..0];
    }
    fn sliceMut(*_): []T {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        let empty: [0]T = undefined;
        return empty[0..0];
    }
    fn isEmpty(): bool { return _.len_val == 0; }
    fn clear(*_) { _.len_val = 0; }
    ~init() {
        unsafe { if (p := _.ptr) std.heap.c_allocator.free(p[0.._.cap_val]); }
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
    }
}

pub struct ByteSpan { start: usize = 0, end: usize = 0, }

pub struct StringPool {
    data: ByteBuf = ByteBuf{},
    fn intern(*_, s: []const u8): ByteSpan {
        const start = _.data.len_val;
        _.data.appendSlice(s);
        return ByteSpan{ start: start, end: _.data.len_val };
    }
    fn get(span: ByteSpan): []const u8 { return _.data.slice()[span.start..span.end]; }
    ~init() {}
}

pub struct AtomInterner {
    pool: StringPool = StringPool{},
    spans: List<ByteSpan> = List<ByteSpan>{},
    static fn create(): AtomInterner {
        let it = AtomInterner{};
        // Atom 0 = NONE, Atom 1 = "require"
        it.spans.push(it.pool.intern(""));
        it.spans.push(it.pool.intern("require"));
        return it;
    }
    fn intern(*_, text: []const u8): Atom {
        const s = _.spans.slice();
        let i: usize = 1;
        while (i < s.len) : (i += 1) { if (bytesEql(_.pool.get(s[i]), text)) return @as(Atom, @intCast(i)); }
        const id = @as(Atom, @intCast(_.spans.len_val));
        _.spans.push(_.pool.intern(text));
        return id;
    }
    fn bytes(atom: Atom): []const u8 {
        const idx = @as(usize, atom);
        if (idx >= _.spans.len_val) return "";
        return _.pool.get(_.spans.slice()[idx]);
    }
    ~init() {}
}

pub enum CaseSensitivity: u8 { Sensitive, Insensitive }
pub enum CodeImportKind: u8 { EntryPoint, Import, Require }
pub enum ExternalKind: u8 { UncompiledCode, HostValue, Package }
pub enum ScriptKind: u8 {
    Js, Jsx, Ts, Tsx,
    static fn fromFileName(path: []const u8): ScriptKind? {
        if (bytesHasSuffix(path, ".tsx")) return .Tsx;
        if (bytesHasSuffix(path, ".ts") || bytesHasSuffix(path, ".mts") || bytesHasSuffix(path, ".cts")) return .Ts;
        if (bytesHasSuffix(path, ".jsx")) return .Jsx;
        if (bytesHasSuffix(path, ".js") || bytesHasSuffix(path, ".mjs") || bytesHasSuffix(path, ".cjs")) return .Js;
        return null;
    }
}
pub enum FileKind: u8 { Declaration, CodeJs, CodeJsx, CodeTs, CodeTsx }
pub enum ImportPhase: u8 { Evaluation, Defer, Source }
pub enum SpecifierKind: u8 { Import, SideEffect, ImportCall, RequireCall }
pub enum ResolutionMode: u8 { None, Import, Require }
pub enum DiagnosticKind: u8 { Parse, Bind, Check }
pub enum ChainKind: u8 { No, Yes }
pub enum BinOp: u8 { Add }
pub enum PropKind: u8 { Init, Method, Getter, Setter, Spread }
pub enum NameKind: u8 { Identifier, StringLiteral }
pub enum JsDocComments: u8 { Skip, Read }
pub enum TreeChange: u8 { Unchanged, Changed }

pub enum HostEventKind: u8 {
    ReadCode,
    StartedBackgroundReads,
    BackgroundRead,
    FinishedDeferredReads,
    ParsedCode,
    RanMacros,
    TransformedTree,
    FinishedFile,
}

pub struct HostEvent {
    kind: HostEventKind = .ReadCode,
    path: ByteSpan = ByteSpan{},
    list_start: usize = 0, list_len: usize = 0, pending_calls: usize = 0,
}

pub struct RecordedLoaderRequest {
    path: ByteSpan = ByteSpan{},
    kind: CodeImportKind = .Import, type_attribute: ByteSpan? = null, embed_attribute: ByteSpan? = null,
}

pub struct ParseInfo {
    path: ByteSpan = ByteSpan{},
    reads_jsdoc: bool = false,
}

pub enum HostResolutionKind: u8 { Unclaimed, Path, ModuleSource, Module, External, Erased }

pub struct HostResolution {
    kind: HostResolutionKind = .Unclaimed, path: []const u8 = "", module: HostModuleId = 0,
    ext_kind: ExternalKind = .Package,
    static fn unclaimed(): HostResolution { return HostResolution{ kind: .Unclaimed }; }
}

pub enum CodeReadKind: u8 { Text, Deferred }

pub struct CodeRead { kind: CodeReadKind = .Text, text: []const u8 = "", }

pub struct FileEntry { path: []const u8 = "", text: []const u8 = "", }

pub struct ClaimEntry {
    specifier: []const u8 = "",
    resolution: HostResolution = HostResolution{},
}

pub struct DeferredEntry { path: []const u8 = "", script_kind: ScriptKind = .Ts, }

pub struct PluginReadEntry { path: []const u8 = "", awaited: []const u8 = "", }

pub struct LoaderEntry { path: []const u8 = "", type_attr: ([]const u8)? = null, loader: HostLoader = 0, }

pub struct ImpliedEntry { path: []const u8 = "", resolutions: []const HostResolution = [], }

pub struct FollowRule { needed: []const u8 = "", importer: []const u8 = "", imported: []const u8 = "", }

pub struct CodeRequest { directory: []const u8 = "", specifier: []const u8 = "", kind: CodeImportKind = .Import, }

pub struct LoaderRequest {
    path: []const u8 = "", kind: CodeImportKind = .Import, type_attribute: ([]const u8)? = null,
    embed_attribute: ([]const u8)? = null,
}

pub struct ParseOptions { experimental_decorators: bool = false, }

pub struct CodeParseRequest {
    path: []const u8 = "", loader: HostLoader = 0,
    options: ParseOptions = ParseOptions{},
    jsdoc: JsDocComments = .Skip,
}

pub struct MacroRequest { pending_macro_calls: []const ExprId = [], }

pub struct MacroResult { call: ExprId = ID_NONE, is_null_data: bool = true, }

pub struct TransformRequest { path: []const u8 = "", }

pub struct FinishedFile { path: []const u8 = "", }

pub struct ParsedFileSummary { path: []const u8 = "", }

pub struct FollowTarget {
    importer_index: u32 = 0,
    imported: ByteSpan = ByteSpan{},
}

pub struct DeferredReadResult {
    path: ByteSpan = ByteSpan{},
    text: []const u8 = "",
}

// Lightweight JSON representation for parsePackageJson / parseRuntimeTsconfig
pub enum JsonKind: u8 { Null, Bool, String, Object }

pub struct JsonField {
    key: ByteSpan = ByteSpan{},
    val_idx: u32 = 0,
}

pub struct JsonNode {
    kind: JsonKind = .Null, bool_val: bool = false,
    str_val: ByteSpan = ByteSpan{},
    fields_start: usize = 0, fields_len: usize = 0,
}

pub struct JsonDoc {
    pool: StringPool = StringPool{},
    nodes: List<JsonNode> = List<JsonNode>{},
    fields: List<JsonField> = List<JsonField>{},
    root: u32 = ID_NONE,
    fn addBool(*_, v: bool): u32 {
        const idx = @as(u32, @intCast(_.nodes.len_val));
        _.nodes.push(JsonNode{ kind: .Bool, bool_val: v });
        return idx;
    }
    fn addStr(*_, s: []const u8): u32 {
        const idx = @as(u32, @intCast(_.nodes.len_val));
        _.nodes.push(JsonNode{ kind: .String, str_val: _.pool.intern(s) });
        return idx;
    }
    fn addObject(*_, pairs: []const JsonField): u32 {
        const start = _.fields.len_val;
        _.fields.appendSlice(pairs);
        const idx = @as(u32, @intCast(_.nodes.len_val));
        _.nodes.push(JsonNode{ kind: .Object, fields_start: start, fields_len: pairs.len });
        return idx;
    }
    ~init() {}
}

// HIR structures for StatementParser and DataModule
pub struct TextRange { pos: u32 = 0, end: u32 = 0, }

pub struct SpanRange { start: u32 = 0, len: u32 = 0, }

pub struct SpecifierUse { spec: Atom = ATOM_NONE, pos: u32 = 0, kind: SpecifierKind = .Import, mode: ResolutionMode = .None, }

pub struct ImportAttrEntry { pos: u32 = 0, expr: ExprId = ID_NONE, }

pub struct ImportNode {
    spec: Atom = ATOM_NONE, default_name: Atom = ATOM_NONE, default_pos: u32 = 0, namespace: Atom = ATOM_NONE,
    namespace_pos: u32 = 0, clause_start: u32 = 0, clause_end: u32 = 0, namespace_start: u32 = 0,
    named: SpanRange = SpanRange{},
    has_named_imports: bool = false, type_only: bool = false, phase: ImportPhase = .Evaluation,
    mode: ResolutionMode = .None, stmt: StmtId = ID_NONE, attributes: ExprId = ID_NONE, loaded_as: Atom = ATOM_NONE,
}

pub struct CallNode {
    callee: ExprId = ID_NONE,
    args: SpanRange = SpanRange{},
    close_pos: u32 = 0, chain: ChainKind = .No, is_pure: bool = false,
}

pub struct JsxNode { tag: ExprId = ID_NONE, close_tag: ExprId = ID_NONE, opening_end: u32 = 0, close_pos: u32 = ID_NONE, end: u32 = 0, }

pub struct PropNode {
    kind: PropKind = .Init, key_name: Atom = ATOM_NONE, name_kind: NameKind = .Identifier, value: ExprId = ID_NONE,
    pos: u32 = 0, start: u32 = 0, end: u32 = 0, postfix_token: u32 = 0,
}

pub enum ExprKindTag: u8 {
    Ident,
    String,
    False,
    ImportMeta,
    Dot,
    Call,
    ImportCall,
    Jsx,
    Binary,
    Object,
}

pub struct ExprNode {
    kind: ExprKindTag = .Ident, pos: u32 = 0, end: u32 = 0, atom: Atom = ATOM_NONE, ref_id: u32 = ID_NONE,
    left: ExprId = ID_NONE, right: ExprId = ID_NONE,
    span: SpanRange = SpanRange{},
    op: BinOp = .Add, phase: ImportPhase = .Evaluation, chain: ChainKind = .No,
}

pub enum StmtKindTag: u8 { Expr, Import, ExportStar, ExportAssign, If, }

pub struct StmtNode {
    kind: StmtKindTag = .Expr, start: u32 = 0,
    loc: TextRange = TextRange{},
    expr: ExprId = ID_NONE, import_id: ImportId = ID_NONE, test_expr: ExprId = ID_NONE, yes_stmt: StmtId = ID_NONE,
    no_stmt: StmtId = ID_NONE, export_spec: Atom = ATOM_NONE, star_pos: u32 = 0, alias_pos: u32 = 0,
}

pub struct Diagnostic { kind: DiagnosticKind = .Parse, start: u32 = 0, end: u32 = 0, code: u32 = 0, }

pub struct HirFile {
    kind: FileKind = .CodeTs, legacy_decorators: bool = false, source_len: u32 = 0, has_module_syntax: bool = false,
    strict_by_syntax: bool = false, has_errors: bool = false, has_parse_diagnostics: bool = false, rare_syntax: u32 = 0,
    body: SpanRange = SpanRange{},
    stmts: List<StmtNode> = List<StmtNode>{},
    exprs: List<ExprNode> = List<ExprNode>{},
    imports: List<ImportNode> = List<ImportNode>{},
    calls: List<CallNode> = List<CallNode>{},
    jsx_nodes: List<JsxNode> = List<JsxNode>{},
    props: List<PropNode> = List<PropNode>{},
    id_list: List<u32> = List<u32>{},
    specifier_uses: List<SpecifierUse> = List<SpecifierUse>{},
    import_attributes: List<ImportAttrEntry> = List<ImportAttrEntry>{},
    diagnostics: List<Diagnostic> = List<Diagnostic>{},
    fn isJs(): bool { return _.kind == .CodeJs || _.kind == .CodeJsx; }
    fn addStmt(*_, node: StmtNode): StmtId {
        const id = @as(StmtId, @intCast(_.stmts.len_val));
        _.stmts.push(node);
        return id;
    }
    fn addExpr(*_, node: ExprNode): ExprId {
        const id = @as(ExprId, @intCast(_.exprs.len_val));
        _.exprs.push(node);
        return id;
    }
    fn addImport(*_, node: ImportNode): ImportId {
        const id = @as(ImportId, @intCast(_.imports.len_val));
        _.imports.push(node);
        return id;
    }
    fn addCall(*_, node: CallNode): CallId {
        const id = @as(CallId, @intCast(_.calls.len_val));
        _.calls.push(node);
        return id;
    }
    fn addJsx(*_, node: JsxNode): JsxId {
        const id = @as(JsxId, @intCast(_.jsx_nodes.len_val));
        _.jsx_nodes.push(node);
        return id;
    }
    fn addProps(*_, items: []const PropNode): SpanRange {
        const start = @as(u32, @intCast(_.props.len_val));
        _.props.appendSlice(items);
        return SpanRange{ start: start, len: @as(u32, @intCast(items.len)) };
    }
    fn addIdList(*_, ids: []const u32): SpanRange {
        const start = @as(u32, @intCast(_.id_list.len_val));
        _.id_list.appendSlice(ids);
        return SpanRange{ start: start, len: @as(u32, @intCast(ids.len)) };
    }
    fn addError(*_, kind: DiagnosticKind, start: u32, end: u32, code: u32) {
        _.diagnostics.push(Diagnostic{ kind: kind, start: start, end: end, code: code });
    }
    ~init() {}
}

pub enum DataModuleKind: u8 { ValueString, RuntimeRequire, EmbeddedFile }

pub struct DataModule { kind: DataModuleKind = .ValueString, atom: Atom = ATOM_NONE, exports_keys: bool = false, }

pub struct ParsedCode {
    hir: HirFile = HirFile{},
    has_host_value: bool = false, data_module: DataModule? = null, parse_info: ParseInfo? = null,
    ~init() {}
}

// Pure byte & path helpers
pub fn bytesEql(a: []const u8, b: []const u8): bool { return std.mem.eql(u8, a, b); }

pub fn bytesHasPrefix(s: []const u8, p: []const u8): bool { return s.len >= p.len && std.mem.eql(u8, s[0..p.len], p); }

pub fn bytesHasSuffix(s: []const u8, suf: []const u8): bool { return s.len >= suf.len && std.mem.eql(u8, s[s.len - suf.len..], suf); }

pub fn eqIgnoreAsciiCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) { if (std.ascii.toLower(a[i]) != std.ascii.toLower(b[i])) return false; }
    return true;
}

pub fn isSamePath(a: []const u8, b: []const u8, cs: CaseSensitivity): bool {
    return if (cs == .Sensitive) bytesEql(a, b) else eqIgnoreAsciiCase(a, b);
}

pub fn isDeclarationFileName(path: []const u8): bool {
    return bytesHasSuffix(path, ".d.ts") || bytesHasSuffix(path, ".d.mts") || bytesHasSuffix(path, ".d.cts");
}

pub fn parentDirectory(path: []const u8): []const u8 {
    let end = path.len;
    while (end > 1 && path[end - 1] == '/') : (end -= 1) {}
    let i = end;
    while (i > 0) {
        i -= 1;
        if (path[i] == '/') return if (i == 0) "/" else path[0..i];
    }
    return "";
}

pub fn bytesLess(a: []const u8, b: []const u8): bool {
    const n = if (a.len < b.len) a.len else b.len;
    let i: usize = 0;
    while (i < n) : (i += 1) { if (a[i] != b[i]) return a[i] < b[i]; }
    return a.len < b.len;
}

pub fn findBySpecifier(table: []const ClaimEntry, specifier: []const u8): HostResolution {
    for (entry of table) { if (bytesEql(entry.specifier, specifier)) return entry.resolution; }
    return HostResolution.unclaimed();
}

pub struct StatementsHost {
    files: []const FileEntry = [], resolve_dir: ([]const u8)? = null, claims: []const ClaimEntry = [],
    runtime_modules: []const ClaimEntry = [], code_request_count: usize = 0, deferred: []const DeferredEntry = [],
    unfinished: List<ByteSpan> = List<ByteSpan>{},
    has_finished_reads: bool = false, read_by_plugin: []const PluginReadEntry = [], has_waited_in_vain: bool = false,
    background_readable: []const []const u8 = [], rejects_background_reads: bool = false,
    loaders: []const LoaderEntry = [],
    loader_requests: List<RecordedLoaderRequest> = List<RecordedLoaderRequest>{},
    plugin_sources: []const []const u8 = [], implied: []const ImpliedEntry = [],
    followed_on_request: ([]const FollowRule)? = null, max_macro_values: usize = 0, macro_round_count: usize = 0,
    transformed: []const []const u8 = [], evaluated_texts: []const []const u8 = [],
    events: List<HostEvent> = List<HostEvent>{},
    bg_path_spans: List<ByteSpan> = List<ByteSpan>{},
    pool: StringPool = StringPool{},
    case_sensitivity: CaseSensitivity = .Sensitive, threads: usize = 1, has_io_pool: bool = false,
    fn withProcessIoPool(*_, thread_count: usize) {
        _.threads = thread_count;
        _.has_io_pool = true;
    }
    fn record(*_, ev: HostEvent) { _.events.push(ev); }
    fn hasParsedEvent(path: []const u8): bool {
        for (ev of _.events.slice()) { if (ev.kind == .ParsedCode && bytesEql(_.pool.get(ev.path), path)) return true; }
        return false;
    }
    fn waitUntilParsed(*_, path: []const u8) {
        if (!_.hasParsedEvent(path)) { _.has_waited_in_vain = true; }
    }
    fn eventSlice(): []const HostEvent { return _.events.slice(); }
    fn loaderRequestSlice(): []const RecordedLoaderRequest { return _.loader_requests.slice(); }
    fn codeRequestCount(): usize { return _.code_request_count; }
    fn isAtPath(file: []const u8, path: []const u8): bool { return isSamePath(file, path, _.case_sensitivity); }
    fn listsPath(paths: []const []const u8, path: []const u8): bool {
        for (listed of paths) { if (_.isAtPath(listed, path)) return true; }
        return false;
    }
    fn childName(directory: []const u8, path: []const u8): ([]const u8)? {
        if (path.len < directory.len) return null;
        if (!isSamePath(path[0..directory.len], directory, _.case_sensitivity)) return null;
        let rest = path[directory.len..];
        if (!bytesHasSuffix(directory, "/")) {
            if (!bytesHasPrefix(rest, "/")) return null;
            rest = rest[1..];
        }
        let end: usize = 0;
        while (end < rest.len && rest[end] != '/') : (end += 1) {}
        if (end == 0) return null;
        return rest[0..end];
    }
    fn fileKind(path: []const u8): FileKind {
        const plugin_lang = _.scriptKind(path);
        if (plugin_lang == null && isDeclarationFileName(path)) return .Declaration;
        const lang = plugin_lang ?? ScriptKind.fromFileName(path);
        if (l := lang) {
            if (l == .Tsx) return .CodeTsx;
            if (l == .Js || l == .Jsx) return .CodeJsx;
        }
        return .CodeTs;
    }
    // Host trait methods
    fn read(path: []const u8): ([]const u8)? {
        for (f of _.files) { if (_.isAtPath(f.path, path)) return f.text; }
        return null;
    }
    fn isFile(path: []const u8): bool { return _.read(path) != null; }
    fn isDir(path: []const u8): bool {
        for (f of _.files) {
            const base = parentDirectory(f.path);
            let dir_len = base.len;
            while (dir_len > 0) {
                const dir = base[0..dir_len];
                if (isSamePath(dir, path, _.case_sensitivity)) return true;
                const next = parentDirectory(dir);
                if (next.len == dir_len) break;
                dir_len = next.len;
            }
        }
        return false;
    }
    fn realpath(path: []const u8): ByteBuf { return ByteBuf.fromSlice(path); }
    fn listDir(*_, path: []const u8): List<ByteSpan> {
        let out = List<ByteSpan>{};
        for (f of _.files) {
            if (name := _.childName(path, f.path)) { out.push(_.pool.intern(name)); }
        }
        // Sort & dedup
        let s = out.sliceMut();
        let i: usize = 1;
        while (i < s.len) : (i += 1) {
            const cur = s[i];
            const cb = _.pool.get(cur);
            let j: usize = i;
            while (j > 0 && bytesLess(cb, _.pool.get(s[j - 1]))) : (j -= 1) { s[j] = s[j - 1]; }
            s[j] = cur;
        }
        let w: usize = 0;
        let k: usize = 0;
        while (k < s.len) : (k += 1) {
            if (w == 0 || !bytesEql(_.pool.get(s[w - 1]), _.pool.get(s[k]))) {
                s[w] = s[k];
                w += 1;
            }
        }
        out.len_val = w;
        return out;
    }
    fn scriptKind(path: []const u8): ScriptKind? {
        if (!_.has_finished_reads) return null;
        for (d of _.deferred) { if (_.isAtPath(d.path, path)) return d.script_kind; }
        return null;
    }
    fn parse(path: []const u8, text: []const u8, atoms: *AtomInterner, options: ParseOptions): HirFile {
        let hir = HirFile{
            kind: _.fileKind(path), legacy_decorators: options.experimental_decorators,
            source_len: @as(u32, @intCast(text.len)),
        };
        return StatementParser.parse(move hir, text, atoms);
    }
    fn parsePackageJson(text: []const u8): JsonDoc? {
        let at_idx: usize? = null;
        let i: usize = text.len;
        while (i > 0) {
            i -= 1;
            if (text[i] == '@') { at_idx = i; break; }
        }
        if (at_idx == null || at_idx.? == 0) return null;
        const name = text[0..at_idx.?];
        const version = text[at_idx.? + 1..];
        let doc = JsonDoc{};
        const name_val = doc.addStr(name);
        const ver_val = doc.addStr(version);
        const pairs: [2]JsonField = [
            JsonField{ key: doc.pool.intern("name"), val_idx: name_val },
            JsonField{ key: doc.pool.intern("version"), val_idx: ver_val },
        ];
        doc.root = doc.addObject(pairs[0..]);
        return doc;
    }
    // CodeHost trait methods
    fn resolveDirOf(path: []const u8): ([]const u8)? {
        * = path;
        return _.resolve_dir;
    }
    fn parseRuntimeTsconfig(text: []const u8): JsonDoc {
        let doc = JsonDoc{};
        let flag_fields = List<JsonField>{};
        let pos: usize = 0;
        while (pos <= text.len) {
            let nl = pos;
            while (nl < text.len && text[nl] != '\n') : (nl += 1) {}
            const line = text[pos..nl];
            if (line.len > 0) {
                const bv = doc.addBool(true);
                flag_fields.push(JsonField{ key: doc.pool.intern(line), val_idx: bv });
            }
            if (nl == text.len) break;
            pos = nl + 1;
        }
        const opts_obj = doc.addObject(flag_fields.slice());
        const top: [1]JsonField = [
            JsonField{ key: doc.pool.intern("compilerOptions"), val_idx: opts_obj },
        ];
        doc.root = doc.addObject(top[0..]);
        return doc;
    }
    fn resolveCode(*_, request: CodeRequest): HostResolution {
        _.code_request_count += 1;
        const claim = findBySpecifier(_.claims, request.specifier);
        if (claim.kind == .Unclaimed) return _.resolveRuntimeModule(request.specifier);
        return claim;
    }
    fn leavesPackagesOutside(): bool { return _.claims.len > 0; }
    fn resolveRuntimeModule(specifier: []const u8): HostResolution { return findBySpecifier(_.runtime_modules, specifier); }
    fn findRuntimeModules(prefix: []const u8, suffix: []const u8): List<HostResolution> {
        let out = List<HostResolution>{};
        for (m of _.runtime_modules) {
            if (m.specifier.len >= prefix.len + suffix.len
                && bytesHasPrefix(m.specifier, prefix)
                && bytesHasSuffix(m.specifier, suffix))
            { out.push(m.resolution); }
        }
        return out;
    }
    fn loaderOf(*_, request: LoaderRequest): HostLoader {
        let ta: ByteSpan? = null;
        if (t := request.type_attribute) ta = _.pool.intern(t);
        let ea: ByteSpan? = null;
        if (e := request.embed_attribute) ea = _.pool.intern(e);
        _.loader_requests.push(RecordedLoaderRequest{
            path: _.pool.intern(request.path), kind: request.kind, type_attribute: ta, embed_attribute: ea,
        });
        for (entry of _.loaders) {
            if (!_.isAtPath(entry.path, request.path)) continue;
            let attr_match = request.type_attribute == null;
            if (a := entry.type_attr) {
                if (b := request.type_attribute) { attr_match = bytesEql(a, b); } else { attr_match = false; }
            }
            if (attr_match) return entry.loader;
        }
        return 0;
    }
    fn readCode(*_, path: []const u8): CodeRead {
        _.record(HostEvent{ kind: .ReadCode, path: _.pool.intern(path) });
        for (p of _.read_by_plugin) {
            if (_.isAtPath(p.path, path)) {
                _.waitUntilParsed(p.awaited);
                break;
            }
        }
        let is_deferred = false;
        for (d of _.deferred) {
            if (_.isAtPath(d.path, path)) { is_deferred = true; break; }
        }
        if (is_deferred && !_.has_finished_reads) {
            _.unfinished.push(_.pool.intern(path));
            return CodeRead{ kind: .Deferred };
        }
        return CodeRead{ kind: .Text, text: _.read(path) ?? "" };
    }
    fn isReadByPlugin(path: []const u8): bool {
        for (p of _.read_by_plugin) { if (_.isAtPath(p.path, path)) return true; }
        return false;
    }
    fn canReadInBackground(path: []const u8, loader: HostLoader): bool {
        * = loader;
        return _.listsPath(_.background_readable, path);
    }
    fn startBackgroundReads(*_, paths: []const []const u8): bool {
        const start = _.bg_path_spans.len_val;
        for (p of paths) _.bg_path_spans.push(_.pool.intern(p));
        // Sort the newly appended slice
        let s = _.bg_path_spans.sliceMut()[start..];
        let i: usize = 1;
        while (i < s.len) : (i += 1) {
            const cur = s[i];
            const cb = _.pool.get(cur);
            let j: usize = i;
            while (j > 0 && bytesLess(cb, _.pool.get(s[j - 1]))) : (j -= 1) { s[j] = s[j - 1]; }
            s[j] = cur;
        }
        _.record(HostEvent{ kind: .StartedBackgroundReads, list_start: start, list_len: paths.len, });
        return !_.rejects_background_reads;
    }
    fn readInBackground(*_, path: []const u8) {
        _.record(HostEvent{ kind: .BackgroundRead, path: _.pool.intern(path) });
    }
    fn finishDeferredReads(*_): List<DeferredReadResult> {
        _.record(HostEvent{ kind: .FinishedDeferredReads });
        _.has_finished_reads = true;
        let out = List<DeferredReadResult>{};
        for (sp of _.unfinished.slice()) {
            const path = _.pool.get(sp);
            if (txt := _.read(path)) {
                out.push(DeferredReadResult{ path: sp, text: txt });
            }
        }
        _.unfinished.clear();
        return out;
    }
    fn isPluginSource(path: []const u8): bool { return _.listsPath(_.plugin_sources, path); }
    fn parseCode(*_, request: CodeParseRequest, text: []const u8, atoms: *AtomInterner): ParsedCode {
        const path_span = _.pool.intern(request.path);
        _.record(HostEvent{ kind: .ParsedCode, path: path_span });
        let data_mod: DataModule? = null;
        if (request.loader == TEXT_LOADER) {
            data_mod = DataModule{ kind: .ValueString, atom: atoms.intern(text), exports_keys: false };
        } else if (request.loader == NATIVE_ADDON_LOADER) {
            data_mod = DataModule{ kind: .RuntimeRequire, atom: atoms.intern(request.path), exports_keys: false };
        } else if (request.loader == EMBEDDED_FILE_LOADER) {
            data_mod = DataModule{ kind: .EmbeddedFile, atom: atoms.intern(text), exports_keys: false };
        }
        let hir = if (data_mod != null) HirFile{ has_module_syntax: true } else _.parse(request.path, text, atoms, request.options);
        return ParsedCode{
            hir: move hir, has_host_value: data_mod != null, data_module: data_mod,
            parse_info: ParseInfo{ path: path_span, reads_jsdoc: request.jsdoc == .Read, },
        };
    }
    fn runMacros(*_, request: MacroRequest): MacroResult? {
        const pending = request.pending_macro_calls;
        _.record(HostEvent{ kind: .RanMacros, pending_calls: pending.len });
        const round = _.macro_round_count;
        _.macro_round_count += 1;
        if (pending.len > 0 && round < _.max_macro_values) {
            return MacroResult{ call: pending[0], is_null_data: true };
        }
        return null;
    }
    fn transformTree(*_, request: TransformRequest): TreeChange {
        let already = false;
        for (ev of _.events.slice()) {
            if (ev.kind == .TransformedTree && bytesEql(_.pool.get(ev.path), request.path)) {
                already = true;
                break;
            }
        }
        _.record(HostEvent{ kind: .TransformedTree, path: _.pool.intern(request.path) });
        if (!already && _.listsPath(_.transformed, request.path)) return .Changed;
        return .Unchanged;
    }
    fn finishFile(*_, request: FinishedFile): []const HostResolution {
        _.record(HostEvent{ kind: .FinishedFile, path: _.pool.intern(request.path) });
        for (imp of _.implied) { if (_.isAtPath(imp.path, request.path)) return imp.resolutions; }
        let empty: [0]HostResolution = undefined;
        return empty[0..0];
    }
    fn isEvaluatedText(path: []const u8): bool {
        for (t of _.evaluated_texts) { if (bytesEql(t, path)) return true; }
        return false;
    }
    fn followsImportsOnRequest(): bool { return _.followed_on_request != null; }
    fn chooseImportsToFollow(*_, parsed_files: []const ParsedFileSummary): List<FollowTarget> {
        let out = List<FollowTarget>{};
        if (rules := _.followed_on_request) {
            for (rule of rules) {
                let has_needed = false;
                let imp_idx: u32? = null;
                let i: usize = 0;
                while (i < parsed_files.len) : (i += 1) {
                    if (bytesEql(parsed_files[i].path, rule.needed)) has_needed = true;
                    if (imp_idx == null && bytesEql(parsed_files[i].path, rule.importer)) { imp_idx = @as(u32, @intCast(i)); }
                }
                if (has_needed) {
                    if (idx := imp_idx) {
                        out.push(FollowTarget{ importer_index: idx, imported: _.pool.intern(rule.imported), });
                    }
                }
            }
        }
        return out;
    }
    ~init() {}
}

// Mini StatementParser mirroring `StatementParser` in code_test_host.rs
pub struct Token { text: Atom = ATOM_NONE, start: u32 = 0, end: u32 = 0, }

pub struct OpenObject {
    start: u32 = 0,
    key: Token = Token{},
    props_start: usize = 0,
}

pub struct StatementParser {
    text: []const u8 = "", position: usize = 0,
    file: HirFile = HirFile{},
    static fn parse(move hir: HirFile, text: []const u8, atoms: *AtomInterner): HirFile {
        let parser = StatementParser{ text: text, position: 0, file: move hir, };
        let statements = List<StmtId>{};
        while (parser.position < text.len) {
            if (parser.eat("\n")) continue;
            const start = parser.offset();
            const opt_stmt = parser.statement(atoms);
            if (opt_stmt != null && parser.isAtLineEnd()) {
                statements.push(opt_stmt.?);
            } else { parser.skipInvalidLine(start); }
        }
        parser.file.body = parser.file.addIdList(statements.slice());
        if (parser.file.isJs() && parser.file.has_module_syntax) { parser.file.strict_by_syntax = true; }
        return move parser.file;
    }
    fn offset(): u32 { return @as(u32, @intCast(_.position)); }
    fn isAt(token: []const u8): bool { return bytesHasPrefix(_.text[_.position..], token); }
    fn isAtLineEnd(): bool { return _.position == _.text.len || _.isAt("\n"); }
    fn eat(*_, token: []const u8): bool {
        if (_.isAt(token)) {
            _.position += token.len;
            return true;
        }
        return false;
    }
    fn take(*_, len: usize, atoms: *AtomInterner): Token {
        const start = _.offset();
        const text = atoms.intern(_.text[_.position.._.position + len]);
        _.position += len;
        return Token{ text: text, start: start, end: _.offset() };
    }
    fn identifier(*_, atoms: *AtomInterner): Token? {
        const rest = _.text[_.position..];
        let len: usize = 0;
        while (len < rest.len) : (len += 1) {
            const b = rest[len];
            const ok = (b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z') || (b >= '0' && b <= '9') || b == '_' || b == '$';
            if (!ok) break;
        }
        if (len == 0 || (rest[0] >= '0' && rest[0] <= '9')) return null;
        return _.take(len, atoms);
    }
    fn string(*_, atoms: *AtomInterner): Token? {
        const start = _.offset();
        if (!_.eat("\"")) return null;
        const rest = _.text[_.position..];
        let len: usize = 0;
        while (len < rest.len && rest[len] != '"' && rest[len] != '\n') : (len += 1) {}
        if (len >= rest.len) return null;
        const tok = _.take(len, atoms);
        if (!_.eat("\"")) return null;
        return Token{ text: tok.text, start: start, end: _.offset() };
    }
    fn skipInvalidLine(*_, start: u32) {
        const rest = _.text[_.position..];
        let i: usize = 0;
        while (i < rest.len && rest[i] != '\n') : (i += 1) {}
        _.position += i;
        _.file.has_errors = true;
        _.file.has_parse_diagnostics = true;
        _.file.addError(.Parse, start, _.offset(), EXPRESSION_EXPECTED);
    }
    fn addName(*_, name: Token): ExprId {
        return _.file.addExpr(ExprNode{ kind: .Ident, pos: name.start, end: name.end, atom: name.text, });
    }
    fn addSpecifierUse(*_, specifier: Token, kind: SpecifierKind) {
        _.file.specifier_uses.push(SpecifierUse{ spec: specifier.text, pos: specifier.start, kind: kind, mode: .None, });
    }
    fn addCallSpecifierUse(*_, argument: ExprId, kind: SpecifierKind) {
        const ex = _.file.exprs.slice()[@as(usize, argument)];
        if (ex.kind == .String) {
            _.addSpecifierUse(Token{ text: ex.atom, start: ex.pos, end: ex.end }, kind);
        }
    }
    fn statement(*_, atoms: *AtomInterner): StmtId? {
        const start = _.offset();
        if (_.eat("import ")) return _.importStatement(start, atoms);
        if (_.isAt("export * from ")) return _.exportStarStatement(start, atoms);
        if (_.isAt("{ ")) {
            const obj = _.objectExpr(atoms);
            if (obj == null) return null;
            return _.file.addStmt(StmtNode{
                kind: .ExportAssign, start: start,
                loc: TextRange{ pos: start, end: _.offset() },
                expr: obj.?,
            });
        }
        if (!_.eat("if (")) return _.expressionStatement(atoms);
        const test_start = _.offset();
        if (!_.eat("false")) return null;
        const test_expr = _.file.addExpr(ExprNode{ kind: .False, pos: test_start, end: _.offset() });
        if (!_.eat(") ")) return null;
        const yes_stmt = _.expressionStatement(atoms);
        if (yes_stmt == null) return null;
        return _.file.addStmt(StmtNode{
            kind: .If, start: start,
            loc: TextRange{ pos: start, end: _.offset() },
            test_expr: test_expr, yes_stmt: yes_stmt.?, no_stmt: ID_NONE,
        });
    }
    fn importStatement(*_, start: u32, atoms: *AtomInterner): StmtId? {
        const clause_start = _.offset();
        const type_only = _.eat("type ");
        let def_tok: Token? = null;
        if (!_.isAt("\"")) {
            def_tok = _.identifier(atoms);
            if (def_tok == null) return null;
        }
        const clause_end = _.offset();
        if (def_tok != null) {
            if (!_.eat(" from ")) return null;
        } else if (type_only) { return null; }
        const opt_spec = _.string(atoms);
        if (opt_spec == null) return null;
        const specifier = opt_spec.?;
        const opt_attrs = _.importAttributes(atoms);
        if (opt_attrs == null) return null;
        const kind: SpecifierKind = if (def_tok != null) .Import else .SideEffect;
        _.addSpecifierUse(specifier, kind);
        _.file.has_module_syntax = true;
        const imp_id = _.file.addImport(ImportNode{
            spec: specifier.text, default_name: if (d := def_tok) d.text else ATOM_NONE,
            default_pos: if (d := def_tok) d.start else 0, clause_start: clause_start, clause_end: clause_end,
            type_only: type_only, phase: .Evaluation, attributes: opt_attrs.?,
        });
        return _.file.addStmt(StmtNode{
            kind: .Import, start: start,
            loc: TextRange{ pos: start, end: _.offset() },
            import_id: imp_id,
        });
    }
    fn importAttributes(*_, atoms: *AtomInterner): ExprId? {
        if (!_.eat(" ")) return ID_NONE;
        const start = _.offset();
        if (!_.eat("with ")) return null;
        const attrs = _.objectExpr(atoms);
        if (attrs == null) return null;
        _.file.import_attributes.push(ImportAttrEntry{ pos: start, expr: attrs.? });
        return attrs.?;
    }
    fn exportStarStatement(*_, start: u32, atoms: *AtomInterner): StmtId? {
        if (!_.eat("export ")) return null;
        const star_pos = _.offset();
        if (!_.eat("* ")) return null;
        const alias_pos = _.offset();
        if (!_.eat("from ")) return null;
        const opt_spec = _.string(atoms);
        if (opt_spec == null) return null;
        const specifier = opt_spec.?;
        _.addSpecifierUse(specifier, .Import);
        _.file.has_module_syntax = true;
        return _.file.addStmt(StmtNode{
            kind: .ExportStar, start: start,
            loc: TextRange{ pos: start, end: _.offset() },
            export_spec: specifier.text, star_pos: star_pos, alias_pos: alias_pos,
        });
    }
    fn expressionStatement(*_, atoms: *AtomInterner): StmtId? {
        const start = _.offset();
        const opt_expr = _.expression(atoms);
        if (opt_expr == null) return null;
        return _.file.addStmt(StmtNode{
            kind: .Expr, start: start,
            loc: TextRange{ pos: start, end: _.offset() },
            expr: opt_expr.?,
        });
    }
    fn expression(*_, atoms: *AtomInterner): ExprId? {
        const start = _.offset();
        if (_.eat("<")) return _.jsxElement(start, atoms);
        if (_.eat("import(")) return _.importCall(start, atoms);
        const opt_prim = _.primaryExpression(atoms);
        if (opt_prim == null) return null;
        let expr = opt_prim.?;
        while (_.eat(".")) {
            const opt_name = _.identifier(atoms);
            if (opt_name == null) return null;
            const nm = opt_name.?;
            expr = _.file.addExpr(ExprNode{ kind: .Dot, pos: start, end: nm.end, atom: nm.text, left: expr, chain: .No, });
        }
        if (_.eat("(")) return _.callExpr(expr, start, atoms);
        return expr;
    }
    fn primaryExpression(*_, atoms: *AtomInterner): ExprId? {
        const start = _.offset();
        if (_.eat("import.meta")) {
            _.file.rare_syntax |= RARE_IMPORT_META;
            return _.file.addExpr(ExprNode{ kind: .ImportMeta, pos: start, end: _.offset() });
        }
        const opt_name = _.identifier(atoms);
        if (opt_name == null) return null;
        return _.addName(opt_name.?);
    }
    fn jsxElement(*_, start: u32, atoms: *AtomInterner): ExprId? {
        const opt_name = _.identifier(atoms);
        if (opt_name == null) return null;
        if (!_.eat(" />")) return null;
        const end = _.offset();
        const tag = _.addName(opt_name.?);
        const jsx_id = _.file.addJsx(JsxNode{ tag: tag, close_tag: ID_NONE, opening_end: end, close_pos: ID_NONE, end: end, });
        return _.file.addExpr(ExprNode{ kind: .Jsx, pos: start, end: end, ref_id: jsx_id });
    }
    fn importCall(*_, start: u32, atoms: *AtomInterner): ExprId? {
        let args = List<ExprId>{};
        if (!_.arguments(*args, atoms)) return null;
        _.addCallSpecifierUse(args.slice()[0], .ImportCall);
        const span = _.file.addIdList(args.slice());
        return _.file.addExpr(ExprNode{ kind: .ImportCall, pos: start, end: _.offset(), span: span, phase: .Evaluation, });
    }
    fn callExpr(*_, callee: ExprId, start: u32, atoms: *AtomInterner): ExprId? {
        let args = List<ExprId>{};
        if (!_.arguments(*args, atoms)) return null;
        const callee_node = _.file.exprs.slice()[@as(usize, callee)];
        const is_req = _.file.isJs() && args.len_val == 1 && callee_node.kind == .Ident && callee_node.atom == ATOM_REQUIRE;
        if (is_req) _.addCallSpecifierUse(args.slice()[0], .RequireCall);
        const end = _.offset();
        const call_id = _.file.addCall(CallNode{
            callee: callee, args: _.file.addIdList(args.slice()), close_pos: end - 1, chain: .No, is_pure: false,
        });
        return _.file.addExpr(ExprNode{ kind: .Call, pos: start, end: end, ref_id: call_id });
    }
    fn arguments(*_, out: *List<ExprId>, atoms: *AtomInterner): bool {
        const first = _.concatenation(atoms);
        if (first == null) return false;
        out.push(first.?);
        while (_.eat(", ")) {
            const obj = _.objectExpr(atoms);
            if (obj == null) return false;
            out.push(obj.?);
        }
        return _.eat(")");
    }
    fn concatenation(*_, atoms: *AtomInterner): ExprId? {
        const start = _.offset();
        const opt_left = _.operand(atoms);
        if (opt_left == null) return null;
        let left = opt_left.?;
        while (_.eat(" + ")) {
            const opt_right = _.operand(atoms);
            if (opt_right == null) return null;
            left = _.file.addExpr(ExprNode{ kind: .Binary, pos: start, end: _.offset(), left: left, right: opt_right.?, op: .Add, });
        }
        return left;
    }
    fn operand(*_, atoms: *AtomInterner): ExprId? {
        if (_.isAt("\"")) return _.stringLiteral(atoms);
        const opt_name = _.identifier(atoms);
        if (opt_name == null) return null;
        return _.addName(opt_name.?);
    }
    fn stringLiteral(*_, atoms: *AtomInterner): ExprId? {
        const opt_tok = _.string(atoms);
        if (opt_tok == null) return null;
        const tok = opt_tok.?;
        return _.file.addExpr(ExprNode{ kind: .String, pos: tok.start, end: tok.end, atom: tok.text });
    }
    fn propertyKey(*_, atoms: *AtomInterner): Token? {
        const opt_key = _.identifier(atoms);
        if (opt_key == null) return null;
        if (!_.eat(": ")) return null;
        return opt_key.?;
    }
    fn objectExpr(*_, atoms: *AtomInterner): ExprId? {
        let open = List<OpenObject>{};
        let prop_stack = List<PropNode>{};
        while (true) {
            const start = _.offset();
            if (_.eat("{ ")) {
                const opt_key = _.propertyKey(atoms);
                if (opt_key == null) return null;
                open.push(OpenObject{ start: start, key: opt_key.?, props_start: prop_stack.len_val });
                continue;
            }
            const opt_val = _.stringLiteral(atoms);
            if (opt_val == null) return null;
            let value = opt_val.?;
            while (true) {
                if (open.isEmpty()) return null;
                const last_idx = open.len_val - 1;
                const key = open.slice()[last_idx].key;
                prop_stack.push(PropNode{
                    kind: .Init, key_name: key.text, name_kind: .Identifier, value: value, pos: key.start,
                    start: key.start, end: _.offset(), postfix_token: 0,
                });
                if (_.eat(", ")) {
                    const next_key = _.propertyKey(atoms);
                    if (next_key == null) return null;
                    open.sliceMut()[last_idx].key = next_key.?;
                    break;
                }
                if (!_.eat(" }")) return null;
                const closed = open.pop().?;
                const props_span = _.file.addProps(prop_stack.slice()[closed.props_start..]);
                prop_stack.len_val = closed.props_start;
                value = _.file.addExpr(ExprNode{ kind: .Object, pos: closed.start, end: _.offset(), span: props_span, });
                if (open.isEmpty()) return value;
            }
        }
    }
    ~init() {}
}

// TestBuild & CompileInputs helpers
pub struct BuildOptions { experimental_decorators: bool = false, }

pub struct CodeBuildOptions { working_directory: []const u8 = "/", prefers_module_field: bool = false, }

pub struct TestBuild {
    entry_points: []const []const u8 = [], roots: []const []const u8 = [],
    options: BuildOptions = BuildOptions{},
    code: CodeBuildOptions = CodeBuildOptions{},
    static fn create(entry_points: []const []const u8): TestBuild {
        return TestBuild{ entry_points: entry_points };
    }
}

pub struct CompileInputs {
    entry_points: []const []const u8 = [], max_string_bytes: usize = MAX_STRING_BYTES,
    code: CodeBuildOptions = CodeBuildOptions{},
    atoms: AtomInterner = AtomInterner{},
    static fn fromBuild(build: TestBuild): CompileInputs {
        return CompileInputs{
            entry_points: build.entry_points, max_string_bytes: MAX_STRING_BYTES, code: build.code,
            atoms: AtomInterner.create(),
        };
    }
    ~init() {}
}

pub fn toPathSpans(paths: []const []const u8, pool: *StringPool): List<ByteSpan> {
    let out = List<ByteSpan>{};
    for (p of paths) out.push(pool.intern(p));
    return out;
}
