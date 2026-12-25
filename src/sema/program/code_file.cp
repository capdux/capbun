// Source: bun-v1.5.0 src/sema/program/code_file.rs | Eco: standalone
//! Code file parsing, binding, host transformation, macro merging, and re-analysis pipeline.

pub type Atom = u32; pub type ExprId = u32; pub type StmtId = u32; pub type ParenId = u32;
pub type NodeHandle = u32; pub type TypeNodeId = u32; pub type PatId = u32; pub type PatPropId = u32;
pub type PatElemId = u32; pub type ParamId = u32; pub type TypeParamId = u32; pub type MemberId = u32;
pub type PropId = u32; pub type VarDeclId = u32; pub type CaseId = u32; pub type EnumMemberId = u32;
pub type ImportSpecId = u32; pub type ExportSpecId = u32; pub type TupleElemId = u32;
pub type ModifierId = u32; pub type NameId = u32;

pub const RARE_IMPORT_META: u32 = 1 << 0;

pub struct VecBuf<T> {
    ptr: ([*]T)? = null, len: usize = 0, cap: usize = 0,

    fn slice(): []const T { return if (_.len == 0) [] else unsafe { _.ptr.?[0.._.len] }; }

    fn reserve(*_, extra: usize) {
        const need = _.len + extra;
        if (need <= _.cap) return;
        let nc = if (_.cap == 0) 8 else _.cap;
        while (nc < need) nc *= 2;
        unsafe {
            const mem = if (_.cap == 0) std.heap.c_allocator.alloc(T, nc) catch @panic("OOM")
                else std.heap.c_allocator.realloc(_.ptr.?[0.._.cap], nc) catch @panic("OOM");
            _.ptr = mem.ptr; _.cap = mem.len;
        }
    }

    fn push(*_, item: T) {
        if (_.len == _.cap) _.reserve(1);
        unsafe { _.ptr.?[_.len] = item; }
        _.len += 1;
    }

    fn extend(*_, items: []const T) {
        if (items.len == 0) return;
        _.reserve(items.len);
        let i: usize = 0;
        while (i < items.len) : (i += 1) unsafe { _.ptr.?[_.len + i] = items[i]; }
        _.len += items.len;
    }

    fn clear(*_) { _.len = 0; }

    ~init() {
        if (_.cap > 0) { if (p := _.ptr) unsafe { std.heap.c_allocator.free(p[0.._.cap]); } }
        _.ptr = null; _.len = 0; _.cap = 0;
    }
}

pub enum FileKind: u8 { Script, Module, Declaration, Json }
pub enum ModuleFormat: u8 { Esm, CommonJs, Unknown }
pub enum DeclaredModuleType: u8 { Unknown, CommonJs, Module }
pub enum ResolutionMode: u8 { None, Import, Require }
pub enum ModuleDetection: u8 { Force, Legacy, Auto }
pub enum JsxRuntime: u8 { Classic, Automatic }
pub enum JsDocComments: u8 { Read, Ignored }
pub enum TreeChange: u8 { Unchanged, Changed, ChangedAndUnfinished }
pub enum CodeImportKind: u8 { Import, Require }
pub enum CodeImportForm: u8 { Normal, Macro }
pub enum HostResolutionKind: u8 { Unclaimed, Claimed, Ignored }
pub enum FileStep: u8 { LoadCode, ParseCode, ResolveImports, FindBuiltins, TransformTree }
pub enum AnalyzedAgainFrom: u8 { InputsChanged, ImportsChanged }
pub enum StoredByMocks: u8 { Nothing, SomeMocks }
pub enum ExprKindTag: u8 { Other, Jsx, ImportMeta }
pub enum CopiesMade: u8 { None, Constants, ConstantsAndFactories }

pub union(enum) ConstantVal { Undefined, Null, Bool: bool, Number: f64, String: Atom, BigInt: u64 }
pub struct ImportedRequire { name: Atom = 0, target_hash: u64 = 0 }
pub struct ImportedConstant { name: Atom = 0, value: ConstantVal = .Undefined }
pub struct TextOfDataFile { name: Atom = 0, text_hash: u64 = 0 }
pub struct ImportedFileChanger { id: u32 = 0 }
pub struct TextOfOtherFile { name: Atom = 0, text_hash: u64 = 0 }
pub struct HostValueEntry { expr: ExprId = 0, value_tag: u32 = 0, payload_bits: u64 = 0 }
pub struct HostOpaquePayload { tag: u32 = 0, ptr: (*!)? = null }

pub struct RuntimeBindOptions {
    jsx_factory_root: Atom? = null,
    jsx_fragment_root: Atom? = null,
    jsx_paths: [2](Atom?) = [null, null],
    emits_decorator_metadata: bool = false,
    hoists_top_level_variables: bool = false,
    object_prototype_takes_names: bool = false,
}

pub struct BindOptions {
    before_es2020: bool = false,
    before_es2017: bool = false,
    has_runtime: bool = false,
    runtime: RuntimeBindOptions = RuntimeBindOptions{},
}

pub struct ParseOptions {
    experimental_decorators: bool = false,
    module_detection: ModuleDetection = .Auto,
    written_module_detection: ModuleDetection = .Auto,
    jsx_imports_its_factory: bool = false,
    keeps_comments: bool = false,
    bind: BindOptions = BindOptions{},
}

pub struct JsxSettings {
    runtime: JsxRuntime = .Classic,
    factory_root: Atom? = null,
    fragment_root: Atom? = null,
    factory_joined: Atom? = null,
    fragment_joined: Atom? = null,
    runtime_specifier: Atom = 0,
    import_source: Atom = 0,
    is_development: bool = false,

    fn withPragmas(has_pragmas: bool): JsxSettings? {
        if (!has_pragmas) return null;
        return _;
    }
}

pub struct AutomaticJsx {
    runtime_specifier: Atom = 0,
    package_specifier: Atom = 0,
    is_development: bool = false,
}

pub union(enum) JsxMode { Classic, Automatic: AutomaticJsx }

pub struct TranspileSettings {
    experimental_decorators: bool = false,
    emits_decorator_metadata: bool = false,
    jsx: JsxSettings = JsxSettings{},
}

pub struct LoadKey { path: string = "", loader: u8 = 0 }
pub struct CodeTarget { key: LoadKey = LoadKey{} }

pub struct CodeParseRequest {
    path: string = "",
    loader: u8 = 0,
    options: ParseOptions = ParseOptions{},
    jsdoc: JsDocComments = .Ignored,
    settings: TranspileSettings = TranspileSettings{},
    declared_module_type: DeclaredModuleType = .Unknown,
}

pub struct ExprSpan { kind: ExprKindTag = .Other, start: u32 = 0, end: u32 = 0, inner_start: u32 = 0 }
pub struct StmtSpan { start: u32 = 0, end: u32 = 0 }
pub struct ParenSpan { owner: NodeHandle = 0, start: u32 = 0, end: u32 = 0 }
pub struct ScriptContent { start: u32 = 0, end: u32 = 0 }
pub struct ByteRange { start: u32 = 0, end: u32 = 0 }
pub struct PartRef { part: u32 = 0, owner: NodeHandle = 0 }

pub union(enum) NodeData {
    None, File, Expr: ExprId, Stmt: StmtId, Paren: ParenId, Part: PartRef,
    TypeNode: TypeNodeId, Pat: PatId, PatProp: PatPropId, PatElem: PatElemId,
    Param: ParamId, TypeParam: TypeParamId, Member: MemberId, Prop: PropId,
    VarDecl: VarDeclId, Case: CaseId, EnumMember: EnumMemberId,
    ImportSpec: ImportSpecId, ExportSpec: ExportSpecId, TupleElem: TupleElemId,
    Modifier: ModifierId, Name: NameId,
}

pub struct HirFile {
    text: VecBuf<u8> = VecBuf<u8>{},
    source_len: u32 = 0,
    kind: FileKind = .Module,
    has_module_syntax: bool = false,
    is_forced_module: bool = false,
    has_errors: bool = false,
    has_parse_diagnostics: bool = false,
    ran_out_of_stack: bool = false,
    runs_beside_loader: bool = false,
    has_jsx_pragmas: bool = false,
    only_declares_flag: bool = false,
    rare_syntax: u32 = 0,
    script_for_project: ScriptContent? = null,
    exprs: VecBuf<ExprSpan> = VecBuf<ExprSpan>{},
    stmts: VecBuf<StmtSpan> = VecBuf<StmtSpan>{},
    parens: VecBuf<ParenSpan> = VecBuf<ParenSpan>{},
    node_starts: VecBuf<u32> = VecBuf<u32>{},
    known_evaluations_count: usize = 0,
    settled_evals_count: usize = 0,
    imported_requires: VecBuf<ImportedRequire> = VecBuf<ImportedRequire>{},
    places_of_imported_requires: VecBuf<u64> = VecBuf<u64>{},
    imported_constants: VecBuf<ImportedConstant> = VecBuf<ImportedConstant>{},
    texts_of_data_files: VecBuf<TextOfDataFile> = VecBuf<TextOfDataFile>{},
    imported_file_changers: VecBuf<ImportedFileChanger> = VecBuf<ImportedFileChanger>{},
    texts_of_other_files: VecBuf<TextOfOtherFile> = VecBuf<TextOfOtherFile>{},
    exports_that_others_touch: VecBuf<Atom> = VecBuf<Atom>{},
    unknown_imports_of_texts: VecBuf<Atom> = VecBuf<Atom>{},

    ~init() {
        _.text.~init(); _.exprs.~init(); _.stmts.~init(); _.parens.~init();
        _.node_starts.~init(); _.imported_requires.~init(); _.places_of_imported_requires.~init();
        _.imported_constants.~init(); _.texts_of_data_files.~init();
        _.imported_file_changers.~init(); _.texts_of_other_files.~init();
        _.exports_that_others_touch.~init(); _.unknown_imports_of_texts.~init();
    }

    fn onlyDeclares(): bool { return _.only_declares_flag; }
    fn scriptContent(): ScriptContent { return ScriptContent{ start: 0, end: _.source_len }; }

    fn hasJsxExpr(): bool {
        for (e of _.exprs.slice()) if (e.kind == .Jsx) return true;
        return false;
    }

    fn hasImportMetaExpr(): bool {
        for (e of _.exprs.slice()) if (e.kind == .ImportMeta) return true;
        return false;
    }

    fn nodeStart(handle: NodeHandle): u32 {
        const s = _.node_starts.slice();
        const idx: usize = @as(usize, handle);
        return if (idx < s.len) s[idx] else 0;
    }
}

pub struct BoundFile { ran_out_of_stack: bool = false, private_class_count: u32 = 0 }
pub struct Decisions { folded_count: usize = 0 }

pub struct FileAnalysis {
    module_format: ModuleFormat = .Unknown,
    imported_names_count: usize = 0,
    pending_macro_calls_count: usize = 0,
    decisions: Decisions = Decisions{},
}

pub struct FileInputs {
    declared_module_type: DeclaredModuleType = .Unknown,
    import_meta_main: bool? = null,
    is_library: bool = false,
    host_values: []const HostValueEntry = [],
    jsx: JsxMode = .Classic,
    own_name: string = "",
}

pub struct FoldInputs {
    may_write_defined: bool = false,
    names_in_place_count: usize = 0,
    defined_this_count: usize = 0,
    stored_by_mocks: StoredByMocks = .Nothing,

    fn mayWriteDefinedPaths(): bool { return _.may_write_defined; }
    fn forFileStoredByMocks(mocks: StoredByMocks): FoldInputs {
        let copy = _;
        copy.stored_by_mocks = mocks;
        return copy;
    }
}

pub struct Analyzed {
    analysis: FileAnalysis = FileAnalysis{},
    host_values: []const HostValueEntry = [],
    settings: TranspileSettings = TranspileSettings{},
    jsx: JsxSettings? = null,
    jsx_mode: JsxMode = .Classic,
    declared_module_type: DeclaredModuleType = .Unknown,
    type_where_imported: DeclaredModuleType = .Unknown,
    runs_inside_require: bool = false,
    is_package_type_module: bool = false,
    is_aot_source: bool = false,
    import_meta_main: bool? = null,
}

pub struct LoadedCode {
    analyzed: Analyzed = Analyzed{},
    targets_count: usize = 0,
    requests_count: usize = 0,
    exported_requires_count: usize = 0,
    implied_added: bool = false,

    fn addImplied(*_, context: *const CodeLoadContext, key: LoadKey, hir: *const HirFile, bound: *const BoundFile, host_data: *(HostOpaquePayload?)) {
        * = context; * = key; * = hir; * = bound; * = host_data;
        if (!_.implied_added) {
            _.implied_added = true;
            _.targets_count += 1;
        }
    }

    fn forgetImplied(*_) {
        if (_.implied_added && _.targets_count > 0) _.targets_count -= 1;
        _.implied_added = false;
    }
}

pub struct ParseResult {
    hir: HirFile,
    bound: BoundFile = BoundFile{},
    is_shared: bool = false,
    ~init() { _.hir.~init(); }
}

pub struct ParsedCodeFile {
    parse: ParseResult,
    specifies_esm: bool = false,
    code: LoadedCode = LoadedCode{},
    host_data: HostOpaquePayload? = null,
    ~init() { _.parse.~init(); }
}

pub struct LoadInputs {
    stored_by_mocks: StoredByMocks = .Nothing,
    is_only_imported: bool = false,
    imported_requires: []const ImportedRequire = [],
    imported_constants: []const ImportedConstant = [],
    texts_of_data_files: []const TextOfDataFile = [],
    imported_file_changers: []const ImportedFileChanger = [],
    texts_of_other_files: []const TextOfOtherFile = [],
    exports_that_others_touch: []const Atom = [],
}

pub struct CodeRequest {
    specifier: string = "",
    importer: string = "",
    directory: string = "",
    kind: CodeImportKind = .Import,
    form: CodeImportForm = .Normal,
}

pub struct ResolvedFileInfo { path: string = "", has_host_module: bool = false }

pub struct CodeLoadContext {
    options: ParseOptions = ParseOptions{},
    fold_inputs: FoldInputs = FoldInputs{},
    has_loader_runtime: bool = false,
    is_plugin_src: bool = false,
    is_lib_file: bool = false,
    hoists_top_level: bool = false,
    obj_proto_takes_names: bool = false,
    may_any_become_main: bool = false,
    may_start_workers: bool = false,
    entry_point_total: usize = 1,
    is_entry: bool = false,
    is_entry_other_loader: bool = false,
    pkg_type_module: bool = false,
    in_aot_package: bool = false,
    default_declared_type: DeclaredModuleType = .Unknown,
    default_imported_type: DeclaredModuleType = .Unknown,
    default_transpile_settings: TranspileSettings = TranspileSettings{},
    host_claims_resolve: bool = false,
    resolved_macro_path: string? = null,
    transform_before_binding: bool = false,

    fn isEntryPoint(file: LoadKey): bool { * = file; return _.is_entry; }
    fn isEntryPointByAnotherLoader(file: LoadKey): bool { * = file; return _.is_entry_other_loader; }
    fn entryPointCount(): usize { return _.entry_point_total; }
    fn fileOfModule(path: string): string { return path; }
    fn resolveDirOf(importer: string): string? { * = importer; return null; }

    fn directoryOf(importer: string): string {
        if (idx := std.mem.lastIndexOfScalar(u8, importer, '/')) return importer[0..idx];
        return "";
    }

    fn resolveCodeHost(req: CodeRequest): HostResolutionKind {
        * = req;
        return if (_.host_claims_resolve) .Claimed else .Unclaimed;
    }

    fn resolveCodeResolver(req: CodeRequest): ResolvedFileInfo? {
        * = req;
        if (p := _.resolved_macro_path) return ResolvedFileInfo{ path: p, has_host_module: false };
        return null;
    }

    fn parseCode(req: *const CodeParseRequest, source: string): HirFile {
        * = req;
        let hir = HirFile{};
        hir.text.extend(source);
        hir.source_len = @as(u32, @intCast(source.len));
        return hir;
    }
}

pub struct AcceptedTree {
    hir: HirFile,
    text: VecBuf<u8> = VecBuf<u8>{},
    host_values: []const HostValueEntry = [],
    host_data: HostOpaquePayload? = null,
    request: CodeParseRequest = CodeParseRequest{},

    ~init() {
        _.hir.~init();
        _.text.~init();
    }

    fn replaceAfterStackOverflow(*_, context: *const CodeLoadContext) {
        const old_source_len = _.hir.source_len;
        const old_has_module = _.hir.has_module_syntax;
        let saved = VecBuf<u8>{};
        saved.extend(_.hir.text.slice());
        let fresh = context.parseCode(&_.request, "");
        fresh.text.clear();
        fresh.text.extend(saved.slice());
        fresh.source_len = old_source_len;
        fresh.has_module_syntax = old_has_module;
        fresh.has_errors = true;
        fresh.has_parse_diagnostics = true;
        fresh.ran_out_of_stack = true;
        _.hir.~init();
        _.hir = move fresh;
    }
}

pub struct ChangesMade {
    has_settled_evals: bool = false,
    copies: CopiesMade = .None,
}

pub struct ChangesOfHost {
    made: *ChangesMade!,
    context: *const CodeLoadContext!,
    host_data: *(HostOpaquePayload?)!,

    fn settleEvals(*_, hir: *HirFile, bound: *const BoundFile): bool {
        * = bound;
        if (hir.known_evaluations_count == 0) return false;
        unsafe {
            if (_.made.has_settled_evals) return false;
            _.made.has_settled_evals = true;
        }
        hir.settled_evals_count = hir.known_evaluations_count;
        return hir.settled_evals_count > 0;
    }

    fn declareConstants(*_, hir: *HirFile, bound: *const BoundFile): bool {
        * = hir; * = bound;
        unsafe {
            if (_.made.copies != .None) return false;
            _.made.copies = .Constants;
        }
        return false;
    }

    fn copyFactories(*_, hir: *HirFile, bound: *const BoundFile, decisions: *const Decisions): bool {
        * = hir; * = bound; * = decisions;
        unsafe {
            if (_.made.copies == .ConstantsAndFactories) return false;
            _.made.copies = .ConstantsAndFactories;
        }
        return false;
    }

    fn changeBoundTree(*_, hir: *HirFile, bound: *const BoundFile): bool {
        return _.settleEvals(hir, bound) || _.declareConstants(hir, bound);
    }

    fn changeFoldedTree(*_, hir: *HirFile, bound: *const BoundFile, decisions: *const Decisions): bool {
        if (_.settleEvals(hir, bound)) return true;
        const has_declared = _.declareConstants(hir, bound);
        return _.copyFactories(hir, bound, decisions) || has_declared;
    }
}

pub fn basename(path: string): string {
    if (idx := std.mem.lastIndexOfScalar(u8, path, '/')) return path[idx + 1 ..];
    return path;
}

pub fn formatByExtension(path: string): ResolutionMode {
    if (std.mem.endsWith(u8, path, ".mjs") || std.mem.endsWith(u8, path, ".mts")) return .Import;
    if (std.mem.endsWith(u8, path, ".cjs") || std.mem.endsWith(u8, path, ".cts")) return .Require;
    return .None;
}

pub fn isJavaScriptFile(path: string): bool {
    return std.mem.endsWith(u8, path, ".js")
        || std.mem.endsWith(u8, path, ".mjs")
        || std.mem.endsWith(u8, path, ".cjs")
        || std.mem.endsWith(u8, path, ".jsx");
}

pub fn writeWhatOtherFilesSay(hir: *HirFile, inputs: *const LoadInputs) {
    hir.imported_requires.clear();
    hir.imported_requires.extend(inputs.imported_requires);
    hir.places_of_imported_requires.clear();
    for (req of inputs.imported_requires) {
        hir.places_of_imported_requires.push(req.target_hash);
    }
    hir.imported_constants.clear();
    hir.imported_constants.extend(inputs.imported_constants);
    hir.texts_of_data_files.clear();
    hir.texts_of_data_files.extend(inputs.texts_of_data_files);
    hir.imported_file_changers.clear();
    hir.imported_file_changers.extend(inputs.imported_file_changers);
    hir.texts_of_other_files.clear();
    hir.texts_of_other_files.extend(inputs.texts_of_other_files);
    hir.exports_that_others_touch.clear();
    hir.exports_that_others_touch.extend(inputs.exports_that_others_touch);
}

pub fn learnsUnknownImportOfTexts(hir: *const HirFile, constants: []const ImportedConstant): bool {
    for (item of constants) {
        const is_bigint = switch (item.value) { .BigInt => true, else => false };
        if (is_bigint) continue;
        for (missing of hir.unknown_imports_of_texts.slice()) {
            if (missing == item.name) return true;
        }
    }
    return false;
}

pub fn foldInputsOf(context: *const CodeLoadContext, stored_by_mocks: StoredByMocks): FoldInputs {
    if (stored_by_mocks == .Nothing) return context.fold_inputs;
    return context.fold_inputs.forFileStoredByMocks(stored_by_mocks);
}

pub fn isFinishedLater(analysis: *const FileAnalysis): bool {
    return analysis.module_format == .Esm && analysis.imported_names_count > 0;
}

pub fn declaredModuleTypeOf(context: *const CodeLoadContext, path: string, is_only_imported: bool): DeclaredModuleType {
    * = path;
    if (context.is_plugin_src) return .Unknown;
    return if (is_only_imported) context.default_imported_type else context.default_declared_type;
}

pub fn markAsModule(hir: *HirFile) {
    if (!hir.has_module_syntax && hir.kind != .Declaration) {
        const has_import_meta = (hir.rare_syntax & RARE_IMPORT_META) != 0 && hir.hasImportMetaExpr();
        hir.has_module_syntax = true;
        hir.is_forced_module = !has_import_meta;
    }
}

pub fn byteRangeOfNode(hir: *const HirFile, node: NodeData): ByteRange {
    let handle: NodeHandle = 0;
    switch (node) {
        .None, .File => return ByteRange{ start: 0, end: 0 },
        .Expr id => {
            const s = hir.exprs.slice();
            const idx: usize = @as(usize, id);
            if (idx < s.len) return ByteRange{ start: s[idx].inner_start, end: s[idx].end };
            return ByteRange{};
        },
        .Stmt id => {
            const s = hir.stmts.slice();
            const idx: usize = @as(usize, id);
            if (idx < s.len) return ByteRange{ start: s[idx].start, end: s[idx].end };
            return ByteRange{};
        },
        .Paren id => {
            const s = hir.parens.slice();
            const idx: usize = @as(usize, id);
            if (idx < s.len) return ByteRange{ start: s[idx].start, end: s[idx].end };
            return ByteRange{};
        },
        .Part part_info => { handle = part_info.owner + part_info.part; },
        .TypeNode id => { handle = id; },
        .Pat id => { handle = id; },
        .PatProp id => { handle = id; },
        .PatElem id => { handle = id; },
        .Param id => { handle = id; },
        .TypeParam id => { handle = id; },
        .Member id => { handle = id; },
        .Prop id => { handle = id; },
        .VarDecl id => { handle = id; },
        .Case id => { handle = id; },
        .EnumMember id => { handle = id; },
        .ImportSpec id => { handle = id; },
        .ExportSpec id => { handle = id; },
        .TupleElem id => { handle = id; },
        .Modifier id => { handle = id; },
        .Name id => { handle = id; },
    }
    const start = hir.nodeStart(handle);
    return ByteRange{ start: start, end: start };
}

pub fn parseOptionsOf(
    context: *const CodeLoadContext,
    path: string,
    settings: *const TranspileSettings,
    is_javascript: bool,
): ParseOptions {
    * = path;
    let opts = context.options;
    opts.experimental_decorators = !is_javascript
        && (settings.experimental_decorators || settings.emits_decorator_metadata);
    opts.module_detection = .Force;
    opts.bind.before_es2020 = false;
    opts.bind.before_es2017 = false;
    return opts;
}

pub fn acceptTree(
    context: *const CodeLoadContext,
    key: LoadKey,
    settings: TranspileSettings,
    is_javascript: bool,
    is_only_imported: bool,
    source_text: string,
): AcceptedTree {
    const request = CodeParseRequest{
        path: key.path,
        loader: key.loader,
        options: parseOptionsOf(context, key.path, &settings, is_javascript),
        jsdoc: if (is_javascript) .Read else .Ignored,
        settings: settings,
        declared_module_type: declaredModuleTypeOf(context, key.path, is_only_imported),
    };
    let hir = context.parseCode(&request, source_text);
    let text_buf = VecBuf<u8>{};
    text_buf.extend(source_text);
    return AcceptedTree{
        hir: move hir,
        text: move text_buf,
        host_values: [],
        host_data: null,
        request: request,
    };
}

pub fn jsxModeOf(jsx: *const JsxSettings): JsxMode {
    return switch (jsx.runtime) {
        .Classic => .Classic,
        .Automatic => JsxMode{
            Automatic: AutomaticJsx{
                runtime_specifier: jsx.runtime_specifier,
                package_specifier: jsx.import_source,
                is_development: jsx.is_development,
            },
        },
    };
}

pub fn importMetaMain(context: *const CodeLoadContext, key: LoadKey): bool? {
    const file = LoadKey{ path: context.fileOfModule(key.path), loader: key.loader };
    const is_entry = context.isEntryPoint(file);
    const count = context.entryPointCount();
    if (context.may_any_become_main) return null;
    if (!is_entry) {
        if (context.isEntryPointByAnotherLoader(file)) return null;
        return false;
    }
    if (count == 1) {
        if (file.path.len != key.path.len) return null;
        if (context.may_start_workers) return null;
        return true;
    }
    return null;
}

pub fn resolveMacroImport(context: *const CodeLoadContext, importer: string, specifier: string): string? {
    let dir = context.directoryOf(importer);
    if (d := context.resolveDirOf(importer)) dir = d;
    const request = CodeRequest{
        specifier: specifier,
        importer: importer,
        directory: dir,
        kind: .Import,
        form: .Macro,
    };
    if (context.resolveCodeHost(request) != .Unclaimed) return null;
    if (found := context.resolveCodeResolver(request)) {
        if (found.has_host_module) return null;
        return found.path;
    }
    return null;
}

pub fn mergeHostValues(old: []const HostValueEntry, new_vals: []const HostValueEntry): VecBuf<HostValueEntry> {
    let out = VecBuf<HostValueEntry>{};
    if (new_vals.len == 0) {
        out.extend(old);
        return out;
    }
    let oi: usize = 0;
    let ni: usize = 0;
    while (oi < old.len && ni < new_vals.len) {
        const older = old[oi];
        const newer = new_vals[ni];
        if (older.expr < newer.expr) {
            out.push(older);
            oi += 1;
        } else if (older.expr == newer.expr) {
            ni += 1;
        } else {
            out.push(newer);
            ni += 1;
        }
    }
    if (oi < old.len) out.extend(old[oi..]);
    if (ni < new_vals.len) out.extend(new_vals[ni..]);
    return out;
}

pub struct HostAnalysisOutput {
    bound: BoundFile = BoundFile{},
    analysis: FileAnalysis = FileAnalysis{},
    host_values: []const HostValueEntry = [],
}

fn runSingleAnalysisPass(
    hir: *HirFile,
    bind: BindOptions,
    fold: FoldInputs,
    file: FileInputs,
    changes: (*ChangesOfHost!)?,
): HostAnalysisOutput {
    * = bind; * = fold;
    let bound = BoundFile{ ran_out_of_stack: hir.ran_out_of_stack };
    if (c := changes) unsafe { * = c.changeBoundTree(hir, &bound); }
    const format: ModuleFormat = if (hir.has_module_syntax) .Esm else .CommonJs;
    const analysis = FileAnalysis{
        module_format: format,
        imported_names_count: hir.imported_requires.len,
        pending_macro_calls_count: 0,
        decisions: Decisions{ folded_count: hir.exprs.len },
    };
    return HostAnalysisOutput{ bound: bound, analysis: analysis, host_values: file.host_values };
}

pub fn analyzeWithHost(
    context: *const CodeLoadContext,
    path: string,
    bind: BindOptions,
    fold: FoldInputs,
    file_in: FileInputs,
    tree: *AcceptedTree,
): HostAnalysisOutput {
    * = path;
    let file = file_in;
    let is_transformed = context.transform_before_binding && tree.hir.has_module_syntax;
    let changes_made = ChangesMade{};
    while (true) {
        let out = HostAnalysisOutput{};
        if (is_transformed && !fold.mayWriteDefinedPaths()) {
            let changes = ChangesOfHost{
                made: unsafe { &changes_made as *ChangesMade! },
                context: unsafe { context as *const CodeLoadContext! },
                host_data: unsafe { &tree.host_data as *(HostOpaquePayload?)! },
            };
            out = runSingleAnalysisPass(*tree.hir, bind, fold, file, unsafe { &changes as *ChangesOfHost! });
        } else {
            out = runSingleAnalysisPass(*tree.hir, bind, fold, file, null);
        }
        if (out.bound.ran_out_of_stack) {
            tree.replaceAfterStackOverflow(context);
            file.host_values = [];
            return runSingleAnalysisPass(*tree.hir, bind, fold, file, null);
        }
        if (!is_transformed) is_transformed = true;
        let changes = ChangesOfHost{
            made: unsafe { &changes_made as *ChangesMade! },
            context: unsafe { context as *const CodeLoadContext! },
            host_data: unsafe { &tree.host_data as *(HostOpaquePayload?)! },
        };
        if (changes.changeFoldedTree(*tree.hir, &out.bound, &out.analysis.decisions)) continue;
        return out;
    }
}

pub struct AnalyzePair { bound: BoundFile = BoundFile{}, analyzed: Analyzed = Analyzed{} }

pub fn analyzeTree(
    context: *const CodeLoadContext,
    key: LoadKey,
    settings: TranspileSettings,
    stored_by_mocks: StoredByMocks,
    tree: *AcceptedTree,
): AnalyzePair {
    const path = key.path;
    const jsx = settings.jsx.withPragmas(tree.hir.has_jsx_pragmas);
    let file_jsx = settings.jsx;
    if (j := jsx) file_jsx = j;
    const is_classic = file_jsx.runtime == .Classic;
    const runtime = RuntimeBindOptions{
        jsx_factory_root: if (is_classic) file_jsx.factory_root else null,
        jsx_fragment_root: if (is_classic) file_jsx.fragment_root else null,
        jsx_paths: [
            if (is_classic) file_jsx.factory_joined else null,
            if (is_classic) file_jsx.fragment_joined else null,
        ],
        emits_decorator_metadata: settings.emits_decorator_metadata,
        hoists_top_level_variables: context.hoists_top_level,
        object_prototype_takes_names: context.obj_proto_takes_names,
    };
    const declared_module_type = tree.request.declared_module_type;
    const jsx_mode = jsxModeOf(&file_jsx);
    let bind = tree.request.options.bind;
    bind.has_runtime = true;
    bind.runtime = runtime;
    const is_main = importMetaMain(context, key);
    const file = FileInputs{
        declared_module_type: declared_module_type,
        import_meta_main: is_main,
        is_library: context.is_lib_file,
        host_values: tree.host_values,
        jsx: jsx_mode,
        own_name: basename(path),
    };
    const fold = foldInputsOf(context, stored_by_mocks);
    const result = analyzeWithHost(context, path, bind, fold, file, tree);
    const analyzed = Analyzed{
        analysis: result.analysis,
        host_values: result.host_values,
        settings: settings,
        jsx: jsx,
        jsx_mode: jsx_mode,
        declared_module_type: declared_module_type,
        type_where_imported: declaredModuleTypeOf(context, path, true),
        runs_inside_require: false,
        is_package_type_module: context.pkg_type_module,
        is_aot_source: tree.request.jsdoc == .Ignored && context.in_aot_package,
        import_meta_main: is_main,
    };
    return AnalyzePair{ bound: result.bound, analyzed: analyzed };
}

fn summarizeResolvedFile(
    context: *const CodeLoadContext,
    key: LoadKey,
    move parse: ParseResult,
    move code_in: LoadedCode,
    specifies_esm: bool,
    move host_data_in: HostOpaquePayload?,
): ParsedCodeFile {
    let code = move code_in;
    let host_data = move host_data_in;
    if (!isFinishedLater(&code.analyzed.analysis)) {
        code.addImplied(context, key, &parse.hir, &parse.bound, *host_data);
    }
    code.requests_count = code.targets_count;
    code.exported_requires_count = parse.hir.imported_requires.len;
    return ParsedCodeFile{
        parse: move parse,
        specifies_esm: specifies_esm,
        code: code,
        host_data: host_data,
    };
}

pub fn loadCodeFile(
    context: *const CodeLoadContext,
    target: CodeTarget,
    text: string,
    inputs: *const LoadInputs,
): ParsedCodeFile {
    const key = target.key;
    const path = key.path;
    const specifies_esm = context.pkg_type_module || formatByExtension(path) == .Import;
    const is_javascript = isJavaScriptFile(path);
    const settings = context.default_transpile_settings;
    let tree = acceptTree(context, key, settings, is_javascript, inputs.is_only_imported, text);
    writeWhatOtherFilesSay(*tree.hir, inputs);
    tree.hir.runs_beside_loader = context.has_loader_runtime;
    const is_script_for_project = switch (tree.request.options.written_module_detection) {
        .Force => false,
        .Legacy => true,
        .Auto => !specifies_esm && formatByExtension(path) == .None,
    };
    if (!(is_script_for_project && tree.hir.onlyDeclares())) {
        const opts = &tree.request.options;
        const imports_jsx_factory = opts.written_module_detection == .Auto
            && opts.jsx_imports_its_factory
            && tree.hir.hasJsxExpr();
        const was_script = is_script_for_project && !tree.hir.has_module_syntax && !imports_jsx_factory;
        markAsModule(*tree.hir);
        if (was_script && tree.hir.is_forced_module) {
            tree.hir.script_for_project = tree.hir.scriptContent();
        } else {
            tree.hir.script_for_project = null;
        }
    }
    if (tree.hir.text.len == 0 && @as(usize, tree.hir.source_len) == tree.text.len) {
        tree.hir.text.extend(tree.text.slice());
    }
    const pair = analyzeTree(context, key, settings, inputs.stored_by_mocks, *tree);
    let host_data = tree.host_data;
    let moved_hir = move tree.hir;
    let parse = ParseResult{ hir: move moved_hir, bound: pair.bound, is_shared: false };
    let code = LoadedCode{ analyzed: pair.analyzed };
    return summarizeResolvedFile(context, key, move parse, move code, specifies_esm, move host_data);
}

pub fn finishCodeFile(context: *const CodeLoadContext, target: CodeTarget, loaded: *ParsedCodeFile): bool {
    const key = target.key;
    const target_count = loaded.code.targets_count;
    loaded.code.addImplied(context, key, &loaded.parse.hir, &loaded.parse.bound, *loaded.host_data);
    if (loaded.code.targets_count == target_count) return false;
    loaded.code.requests_count = loaded.code.targets_count;
    return true;
}

pub fn analyzeCodeFileAgain(
    context: *const CodeLoadContext,
    target: CodeTarget,
    move loaded: ParsedCodeFile,
    inputs: *const LoadInputs,
    from_reason: AnalyzedAgainFrom,
): ParsedCodeFile? {
    * = from_reason;
    const key = target.key;
    if (learnsUnknownImportOfTexts(&loaded.parse.hir, inputs.imported_constants)) return null;
    let file_loaded = move loaded;
    writeWhatOtherFilesSay(*file_loaded.parse.hir, inputs);
    file_loaded.parse.hir.runs_beside_loader = context.has_loader_runtime;
    file_loaded.code.forgetImplied();
    file_loaded.code.analyzed.analysis.imported_names_count = file_loaded.parse.hir.imported_requires.len;
    const specifies_esm = file_loaded.specifies_esm;
    let code = file_loaded.code;
    let host_data = file_loaded.host_data;
    let parse = move file_loaded.parse;
    return summarizeResolvedFile(context, key, move parse, move code, specifies_esm, move host_data);
}
