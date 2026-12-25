// Source: bun-v1.5.0 src/sema/driver/compile/effects.rs | Eco: standalone
//! Computes file origins and applies diagnostic effect rules for AOT compilation.

pub type FileId = u32;
pub type SymbolId = u32;
pub type Atom = u32;

pub const ATOM_EXPORT_EQUALS: Atom = 1;
pub const SYM_FLAG_VALUE: u32 = 1 << 0;

pub struct Sym {
    file: FileId = 0,
    id: SymbolId = 0,
}

pub fn symEql(a: Sym, b: Sym): bool {
    return a.file == b.file && a.id == b.id;
}

pub enum FileOrigin: u8 {
    Runtime,
    NoFile,
    ProgramSource,
    TestedSource,
    ProgramJavaScript,
    DependencySource,
    DependencyJavaScript,
    Declarations,
    EvaluatedText,
}

pub enum FileRole: u8 {
    TypesOnly,
    Checked,
    Inferred,
}

pub enum FileKind: u8 {
    Code,
    Declaration,
    Json,
}

pub enum Category: u8 {
    Error,
    Warning,
    Suggestion,
    Message,
}

pub enum Requested: u8 {
    All,
    EarlyErrors,
    Types,
}

pub enum Effect: u8 {
    StopsBuild,
    Warns,
    WithdrawsTrust,
    Dropped,
    InternalError,
}

pub enum DiagnosticClass: u8 {
    EarlyError,
    Semantic,
    Style,
    MissingDeclaration,
    Other,

    static fn ofCode(code: u32): DiagnosticClass {
        if (containsU32(UNKNOWN_NAME_CODES[0..], code)) return .MissingDeclaration;
        if (code == 7006 || code == 7031 || code == 2683) return .Style;
        return .Semantic;
    }
}

pub union(enum) DiagnosticSubject {
    None,
    ModuleSpecifier: Atom,
    MemberContainer: Sym,
}

pub union(enum) ImportSpecifier {
    Constant: Atom,
    Dynamic,
}

pub struct ImportSite {
    specifier: ImportSpecifier = .Dynamic,
}

pub union(enum) CodeAnswer {
    File: FileId,
    ComputedModules: []const FileId,
    ComputedOther,
    Erased,
    NotFound,
    Other,
}

pub struct CompiledFileView {
    import_sites: []const ImportSite = [],
    code_answers: []const CodeAnswer = [],
}

pub struct ErrorLocation {
    path: []const u8 = "",
    start: u32 = 0,
}

pub struct WithoutBunTypes {
    incomplete_containers: [4]Sym? = [ null, null, null, null ],
    errors_with_bun_types: ([]const ErrorLocation)? = null,
}

pub union(enum) BunTypes {
    Installed,
    InstalledAndNotNamed,
    Brought,
    Missing: WithoutBunTypes,
}

pub struct MessageChain {
    code: u32 = 0,
    children: []const MessageChain = [],
}

pub struct Diagnostic {
    file: FileId? = null,
    path: []const u8 = "",
    start: u32 = 0,
    end: u32 = 0,
    code: u32 = 0,
    category: Category = .Error,
    diag_class: DiagnosticClass = .Semantic,
    subject: DiagnosticSubject = .None,
    has_undefined_range: bool = false,
    args: []const []const u8 = [],
    message_chain: []const MessageChain = [],
}

pub struct BuildDiagnostic {
    diagnostic: Diagnostic = Diagnostic{},
    effect: Effect = .StopsBuild,
}

pub struct Buf<T> {
    ptr: ([*]T)? = null,
    len: usize = 0,
    cap: usize = 0,

    ~init() {
        if (p := _.ptr) {
            unsafe { std.heap.c_allocator.free(p[0.._.cap]); }
            _.ptr = null;
            _.len = 0;
            _.cap = 0;
        }
    }

    fn slice(): []const T {
        if (p := _.ptr) return unsafe { p[0.._.len] };
        let empty: [0]T = undefined;
        return empty[0..0];
    }

    fn mutSlice(*_): []T {
        if (p := _.ptr) return unsafe { p[0.._.len] };
        let empty: [0]T = undefined;
        return empty[0..0];
    }

    fn push(*_, val: T) {
        if (_.len == _.cap) {
            const nc: usize = if (_.cap == 0) 8 else _.cap * 2;
            unsafe {
                const mem = if (_.ptr != null)
                    std.heap.c_allocator.realloc(_.ptr.?[0.._.cap], nc) catch @panic("OOM")
                else
                    std.heap.c_allocator.alloc(T, nc) catch @panic("OOM");
                _.ptr = mem.ptr;
                _.cap = mem.len;
            }
        }
        if (_.ptr != null) {
            let p = _.ptr.?;
            unsafe { p[_.len] = val; }
            _.len += 1;
        }
    }

    fn pop(*_): T? {
        if (_.len == 0) return null;
        _.len -= 1;
        if (p := _.ptr) return unsafe { p[_.len] };
        return null;
    }

    fn extendSlice(*_, items: []const T) {
        for (it of items) _.push(it);
    }

    fn fill(*_, count: usize, val: T) {
        let i: usize = 0;
        while (i < count) : (i += 1) _.push(val);
    }
}

pub type OptFileId = FileId?;
pub type OptAtom = Atom?;
pub type OptSym = Sym?;
pub type OptCompiled = CompiledFileView?;

pub struct ModuleMeta {
    file_name: []const u8 = "",
    is_from_external_library: bool = false,
    is_module_flag: bool = false,
    is_lib_flag: bool = false,
}

pub struct HirMeta {
    kind: FileKind = .Code,
    text: []const u8 = "",
    is_js_flag: bool = false,
    has_script_for_project: bool = false,
}

pub struct FilesView {
    ctx: *!? = null,
    modules_len: usize = 0,
    compiled_files_list: []const FileId = [],
    entry_points_list: []const FileId = [],
    lib_dir: []const u8 = "",
    file_specs: []const []const u8 = [],
    case_sensitive: bool = true,
    module_fn: (*const fn (*!?, FileId) ModuleMeta)? = null,
    hir_fn: (*const fn (*!?, FileId) HirMeta)? = null,
    role_fn: (*const fn (*!?, FileId) FileRole)? = null,
    is_compiled_fn: (*const fn (*!?, FileId) bool)? = null,
    compiled_fn: (*const fn (*!?, FileId) OptCompiled)? = null,
    is_of_last_resort_fn: (*const fn (*!?, FileId) bool)? = null,
    exact_optional_fn: (*const fn (*!?, FileId) bool)? = null,
    is_in_known_eval_fn: (*const fn (*!?, FileId, u32) bool)? = null,
    is_in_copied_factory_fn: (*const fn (*!?, FileId, u32) bool)? = null,
    is_in_jsdoc_fn: (*const fn (*!?, FileId, u32) bool)? = null,
    atom_lookup_fn: (*const fn (*!?, []const u8) OptAtom)? = null,
    atom_bytes_fn: (*const fn (*!?, Atom) []const u8)? = null,
    file_symbol_fn: (*const fn (*!?, FileId) Sym)? = null,
    has_export_fn: (*const fn (*!?, Sym, Atom) bool)? = null,
    global_fn: (*const fn (*!?, Atom, u32) OptSym)? = null,
    by_path_fn: (*const fn (*!?, []const u8) OptFileId)? = null,
    is_reached_from_code_fn: (*const fn (*!?, FileId) bool)? = null,
    disk_is_file_fn: (*const fn (*!?, []const u8) bool)? = null,

    fn module(file: FileId): ModuleMeta {
        if (f := _.module_fn) return f(_.ctx, file);
        return ModuleMeta{};
    }
    fn hir(file: FileId): HirMeta {
        if (f := _.hir_fn) return f(_.ctx, file);
        return HirMeta{};
    }
    fn role(file: FileId): FileRole {
        if (f := _.role_fn) return f(_.ctx, file);
        return .Checked;
    }
    fn isCompiled(file: FileId): bool {
        if (f := _.is_compiled_fn) return f(_.ctx, file);
        return false;
    }
    fn compiled(file: FileId): CompiledFileView? {
        if (f := _.compiled_fn) return f(_.ctx, file);
        return null;
    }
    fn isOfLastResort(file: FileId): bool {
        if (f := _.is_of_last_resort_fn) return f(_.ctx, file);
        return false;
    }
    fn hasExactOptional(file: FileId): bool {
        if (f := _.exact_optional_fn) return f(_.ctx, file);
        return false;
    }
    fn isInKnownEval(file: FileId, pos: u32): bool {
        if (f := _.is_in_known_eval_fn) return f(_.ctx, file, pos);
        return false;
    }
    fn isInCopiedFactory(file: FileId, pos: u32): bool {
        if (f := _.is_in_copied_factory_fn) return f(_.ctx, file, pos);
        return false;
    }
    fn isInJsdoc(file: FileId, pos: u32): bool {
        if (f := _.is_in_jsdoc_fn) return f(_.ctx, file, pos);
        return false;
    }
    fn lookupAtom(name: []const u8): Atom? {
        if (f := _.atom_lookup_fn) return f(_.ctx, name);
        return null;
    }
    fn atomBytes(a: Atom): []const u8 {
        if (f := _.atom_bytes_fn) return f(_.ctx, a);
        return "";
    }
    fn fileSymbol(file: FileId): Sym {
        if (f := _.file_symbol_fn) return f(_.ctx, file);
        return Sym{ file: file, id: 0 };
    }
    fn hasExport(sym: Sym, name: Atom): bool {
        if (f := _.has_export_fn) return f(_.ctx, sym, name);
        return false;
    }
    fn globalSym(name: Atom, flags: u32): Sym? {
        if (f := _.global_fn) return f(_.ctx, name, flags);
        return null;
    }
    fn byPath(path: []const u8): FileId? {
        if (f := _.by_path_fn) return f(_.ctx, path);
        return null;
    }
    fn isReachedFromCode(file: FileId): bool {
        if (f := _.is_reached_from_code_fn) return f(_.ctx, file);
        return false;
    }
    fn diskIsFile(path: []const u8): bool {
        if (f := _.disk_is_file_fn) return f(_.ctx, path);
        return false;
    }
}

pub struct CodeHostView {
    ctx: *!? = null,
    is_evaluated_text_fn: (*const fn (*!?, []const u8) bool)? = null,

    fn isEvaluatedText(name: []const u8): bool {
        if (f := _.is_evaluated_text_fn) return f(_.ctx, name);
        return false;
    }
}

pub fn effectOf(origin: FileOrigin, diag_class: DiagnosticClass, category: Category): Effect {
    if (category != .Error) return .Dropped;
    return switch (origin) {
        .Runtime => .InternalError,
        .NoFile, .ProgramSource, .TestedSource => switch (diag_class) {
            .EarlyError, .Semantic, .Style, .MissingDeclaration, .Other => .StopsBuild,
        },
        .ProgramJavaScript, .DependencySource, .DependencyJavaScript, .Declarations => switch (diag_class) {
            .EarlyError => .StopsBuild,
            else => .WithdrawsTrust,
        },
        .EvaluatedText => switch (diag_class) {
            .EarlyError => .WithdrawsTrust,
            else => .Dropped,
        },
    };
}

pub fn computeOrigins(files: FilesView, host: CodeHostView, project_origin: FileOrigin): Buf<FileOrigin> {
    let origins = Buf<FileOrigin>{};
    let i: usize = 0;
    while (i < files.modules_len) : (i += 1) {
        origins.push(originOf(files, host, @intCast(i), project_origin, false));
    }
    let texts = Buf<FileId>{};
    let entry_points = Buf<FileId>{};
    {
        const orig_sl = origins.slice();
        for (file of files.compiled_files_list) {
            const idx: usize = @intCast(file);
            if (idx < orig_sl.len && orig_sl[idx] == .EvaluatedText) {
                texts.push(file);
            }
        }
        if (texts.len > 0) {
            for (file of files.entry_points_list) {
                const idx: usize = @intCast(file);
                if (idx < orig_sl.len && orig_sl[idx] != .EvaluatedText) {
                    entry_points.push(file);
                }
            }
        }
    }
    if (texts.len == 0) return origins;
    const by_program = findFilesLoadedFrom(files, entry_points.slice());
    const by_texts = findFilesLoadedFrom(files, texts.slice());
    {
        const prog_sl = by_program.slice();
        const text_sl = by_texts.slice();
        let mut_origins = origins.mutSlice();
        for (file of files.compiled_files_list) {
            const at: usize = @intCast(file);
            if (at >= mut_origins.len) continue;
            const p = at < prog_sl.len && prog_sl[at];
            const t = at < text_sl.len && text_sl[at];
            if (p && t) {
                mut_origins[at] = originOf(files, host, file, project_origin, true);
            } else if (!p && t) {
                mut_origins[at] = .EvaluatedText;
            }
        }
    }
    return origins;
}

fn findFilesLoadedFrom(files: FilesView, seeds: []const FileId): Buf<bool> {
    let is_loaded = Buf<bool>{};
    is_loaded.fill(files.modules_len, false);
    let left = Buf<FileId>{};
    left.extendSlice(seeds);
    let loaded_sl = is_loaded.mutSlice();
    while (file := left.pop()) {
        const idx: usize = @intCast(file);
        if (idx >= loaded_sl.len || loaded_sl[idx]) continue;
        loaded_sl[idx] = true;
        if (comp := files.compiled(file)) {
            for (answer of comp.code_answers) {
                switch (answer) {
                    .File target => left.push(target),
                    .ComputedModules targets => left.extendSlice(targets),
                    else => {},
                }
            }
        }
    }
    return is_loaded;
}

fn originOf(
    files: FilesView,
    host: CodeHostView,
    file: FileId,
    project_origin: FileOrigin,
    is_loaded_by_program_and_text: bool,
): FileOrigin {
    if (project_origin == .Runtime) return .Runtime;
    const mod = files.module(file);
    if (!is_loaded_by_program_and_text && files.isCompiled(file) && host.isEvaluatedText(mod.file_name)) {
        return .EvaluatedText;
    }
    const is_dep = mod.is_from_external_library || project_origin == .DependencySource;
    return switch (files.role(file)) {
        .TypesOnly => .Declarations,
        .Checked => if (is_dep) .DependencySource else if (project_origin == .TestedSource) .TestedSource else .ProgramSource,
        .Inferred => if (is_dep) .DependencyJavaScript else .ProgramJavaScript,
    };
}

pub fn canLoseTrust(origin: FileOrigin): bool {
    return effectOf(origin, .EarlyError, .Error) == .WithdrawsTrust;
}

pub fn requestedDiagnostics(origin: FileOrigin, looks_for_type_errors: bool): Requested {
    if (looks_for_type_errors) {
        const sem = effectOf(origin, .Semantic, .Error);
        if (sem == .StopsBuild || sem == .Warns) return .All;
    }
    return switch (effectOf(origin, .EarlyError, .Error)) {
        .StopsBuild, .Warns, .WithdrawsTrust => .EarlyErrors,
        .Dropped, .InternalError => .Types,
    };
}

pub const UNKNOWN_MODULE_CODES: [4]u32 = [ 2307, 2792, 2882, 7016 ];

pub const ENDINGS_OF_A_RELATIVE_IMPORT: [10][]const u8 = [
    "",
    ".ts",
    ".tsx",
    ".d.ts",
    ".mts",
    ".cts",
    "/index.ts",
    "/index.tsx",
    "/index.d.ts",
    ".json",
];

pub const UNTYPED_MODULE_CODE: u32 = 7016;
pub const AUGMENTATION_OF_UNKNOWN_MODULE_CODE: u32 = 2664;
pub const UMD_GLOBAL_IN_MODULE_CODE: u32 = 2686;
pub const THIS_IS_UNDEFINED_CODES: [2]u32 = [ 2407, 2532 ];
pub const USED_BEFORE_ASSIGNED_CODE: u32 = 2454;
pub const USES_OF_WHAT_HAS_NO_DECLARATION_CODES: [2]u32 = [ 2347, 2709 ];
pub const UNKNOWN_TYPE_LIBRARY_CODE: u32 = 2688;
pub const UNREADABLE_FILE_CODE: u32 = 5083;
pub const UNUSED_EXPECT_ERROR_CODE: u32 = 2578;
pub const BODY_TOO_LARGE_FOR_FLOW_ANALYSIS_CODE: u32 = 2563;
pub const EXACT_OPTIONAL_PROPERTY_CODES: [3]u32 = [ 2375, 2379, 2412 ];
pub const UNKNOWN_MEMBER_CODES: [6]u32 = [ 2305, 2339, 2551, 2614, 2694, 2724 ];

pub const UNKNOWN_NAME_CODES: [25]u32 = [
    2304, 2311, 2318, 2468, 2503, 2550, 2552, 2580, 2581, 2582, 2583, 2584, 2585,
    2591, 2592, 2593, 2662, 2663, 2812, 2833, 2867, 2868, 2874, 2879, 18004,
];

pub const DECLARATION_OF_ANOTHER_KIND_CODES: [2]u32 = [ 2315, 2749 ];

fn containsU32(arr: []const u32, target: u32): bool {
    for (v of arr) {
        if (v == target) return true;
    }
    return false;
}

fn isRelativeSpecifier(spec: []const u8): bool {
    if (spec.len >= 2 && spec[0] == '.' && spec[1] == '/') return true;
    if (spec.len >= 3 && spec[0] == '.' && spec[1] == '.' && spec[2] == '/') return true;
    return std.mem.eql(u8, spec, ".") || std.mem.eql(u8, spec, "..");
}

fn samePath(a: []const u8, b: []const u8, case_sensitive: bool): bool {
    if (case_sensitive) return std.mem.eql(u8, a, b);
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (std.ascii.toLower(a[i]) != std.ascii.toLower(b[i])) return false;
    }
    return true;
}

fn cmpErrorLoc(a_path: []const u8, a_start: u32, b_path: []const u8, b_start: u32): i32 {
    const ord = std.mem.order(u8, a_path, b_path);
    if (ord == .lt) return -1;
    if (ord == .gt) return 1;
    if (a_start < b_start) return -1;
    if (a_start > b_start) return 1;
    return 0;
}

pub fn saysThatNameIsNotFound(code: u32): bool {
    if (code == 2693 || code == 2708) return true;
    return code != 2550 && code != 2812 && containsU32(UNKNOWN_NAME_CODES[0..], code);
}

fn isAboutExactOptionalProperty(code: u32, chain: []const MessageChain): bool {
    if (containsU32(EXACT_OPTIONAL_PROPERTY_CODES[0..], code)) return true;
    for (link of chain) {
        if (isAboutExactOptionalProperty(link.code, link.children)) return true;
    }
    return false;
}

fn hadDeclarationWithBunTypes(missing: WithoutBunTypes, diagnostic: Diagnostic): bool {
    const errors_opt = missing.errors_with_bun_types;
    if (errors_opt == null) return false;
    const errors = errors_opt.?;
    const lacks_decl = containsU32(UNKNOWN_NAME_CODES[0..], diagnostic.code)
        || containsU32(UNKNOWN_MEMBER_CODES[0..], diagnostic.code)
        || containsU32(DECLARATION_OF_ANOTHER_KIND_CODES[0..], diagnostic.code);
    if (!lacks_decl || diagnostic.file == null) return false;
    let lo: usize = 0;
    let hi = errors.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const c = cmpErrorLoc(errors[mid].path, errors[mid].start, diagnostic.path, diagnostic.start);
        if (c < 0) lo = mid + 1 else if (c > 0) hi = mid else return false;
    }
    return true;
}

fn containsIncompleteContainer(missing: WithoutBunTypes, target: Sym): bool {
    for (item of missing.incomplete_containers) {
        if (s := item) {
            if (symEql(s, target)) return true;
        }
    }
    return false;
}

fn sortAndDeduplicateDiagnostics(items: *Buf<Diagnostic>) {
    let sl = items.mutSlice();
    let i: usize = 1;
    while (i < sl.len) : (i += 1) {
        const key = sl[i];
        let j = i;
        while (j > 0 && diagLessThan(key, sl[j - 1])) {
            sl[j] = sl[j - 1];
            j -= 1;
        }
        sl[j] = key;
    }
    if (sl.len <= 1) return;
    let w: usize = 1;
    let r: usize = 1;
    while (r < sl.len) : (r += 1) {
        if (!diagEqual(sl[r], sl[w - 1])) {
            sl[w] = sl[r];
            w += 1;
        }
    }
    items.len = w;
}

fn diagLessThan(a: Diagnostic, b: Diagnostic): bool {
    const ord = std.mem.order(u8, a.path, b.path);
    if (ord != .eq) return ord == .lt;
    if (a.start != b.start) return a.start < b.start;
    if (a.end != b.end) return a.end < b.end;
    return a.code < b.code;
}

fn diagEqual(a: Diagnostic, b: Diagnostic): bool {
    if (a.code != b.code || a.start != b.start || a.end != b.end) return false;
    if (!std.mem.eql(u8, a.path, b.path)) return false;
    if (a.category != b.category) return false;
    if (a.args.len != b.args.len) return false;
    let i: usize = 0;
    while (i < a.args.len) : (i += 1) {
        if (!std.mem.eql(u8, a.args[i], b.args[i])) return false;
    }
    return true;
}

pub struct ProgramOrigins {
    files: FilesView? = null,
    origins: []const FileOrigin = [],
    project_origin: FileOrigin = .NoFile,
    bun_types: BunTypes = .Installed,
    has_configuration_file: bool = false,

    fn originOfDiag(diagnostic: Diagnostic): FileOrigin {
        if (file := diagnostic.file) {
            const idx: usize = @intCast(file);
            if (idx < _.origins.len) return _.origins[idx];
        }
        if (_.project_origin == .TestedSource) return .NoFile;
        return _.project_origin;
    }

    fn isForLackOfBunTypes(origin: FileOrigin, diagnostic: Diagnostic): bool {
        let missing_opt: WithoutBunTypes? = null;
        switch (_.bun_types) {
            .Installed => return false,
            .InstalledAndNotNamed, .Brought => {},
            .Missing m => missing_opt = m,
        }
        const code = diagnostic.code;
        if (origin != .ProgramSource && origin != .TestedSource) return false;
        if (m := missing_opt) {
            if (hadDeclarationWithBunTypes(m, diagnostic)) return true;
        }
        if (containsU32(UNKNOWN_MODULE_CODES[0..], code)) {
            return switch (diagnostic.subject) {
                .ModuleSpecifier spec => _.isImportThatTheBuildLoads(diagnostic, spec),
                .None, .MemberContainer => false,
            };
        } else if (containsU32(UNKNOWN_MEMBER_CODES[0..], code)) {
            if (m := missing_opt) {
                return switch (diagnostic.subject) {
                    .MemberContainer container => containsIncompleteContainer(m, container)
                        || _.isDeclaredInPlaceOfBunTypes(container)
                        || _.isDeclaredForBrowsers(container),
                    .None, .ModuleSpecifier => false,
                };
            }
            return false;
        } else if (diagnostic.diag_class == .Style) {
            return !_.has_configuration_file;
        } else {
            return containsU32(USES_OF_WHAT_HAS_NO_DECLARATION_CODES[0..], code);
        }
    }

    fn isAboutNameStoredBesideModuleExports(diagnostic: Diagnostic): bool {
        const files_opt = _.files;
        if (files_opt == null) return false;
        const files = files_opt.?;
        const container = switch (diagnostic.subject) {
            .MemberContainer c => c,
            else => return false,
        };
        let raw_name: ([]const u8)? = null;
        if (diagnostic.code == 2305 && diagnostic.args.len > 1) {
            raw_name = diagnostic.args[1];
        } else if (diagnostic.code == 2339 && diagnostic.args.len > 0) {
            raw_name = diagnostic.args[0];
        }
        if (raw_name == null) return false;
        const name_opt = files.lookupAtom(raw_name.?);
        if (name_opt == null) return false;
        const name = name_opt.?;
        if (!files.hir(container.file).is_js_flag || !files.module(container.file).is_module_flag) {
            return false;
        }
        const module_sym = files.fileSymbol(container.file);
        return name != ATOM_EXPORT_EQUALS
            && files.hasExport(module_sym, ATOM_EXPORT_EQUALS)
            && files.hasExport(module_sym, name);
    }

    fn isInKnownEvaluation(diagnostic: Diagnostic): bool {
        if (_.files == null || diagnostic.file == null || diagnostic.has_undefined_range) return false;
        const files = _.files.?;
        const file = diagnostic.file.?;
        return files.isInKnownEval(file, diagnostic.start) || files.isInCopiedFactory(file, diagnostic.start);
    }

    fn isInJsdocComment(diagnostic: Diagnostic): bool {
        if (_.files == null || diagnostic.file == null || diagnostic.has_undefined_range) return false;
        return _.files.?.isInJsdoc(diagnostic.file.?, diagnostic.start);
    }

    fn isDeclaredInPlaceOfBunTypes(container: Sym): bool {
        if (files := _.files) return files.isOfLastResort(container.file);
        return false;
    }

    fn isDeclaredForBrowsers(container: Sym): bool {
        if (files := _.files) {
            const path = files.module(container.file).file_name;
            if (std.mem.startsWith(u8, path, files.lib_dir)) {
                const rest = path[files.lib_dir.len..];
                return std.mem.startsWith(u8, rest, "/lib.dom.") || std.mem.startsWith(u8, rest, "/lib.webworker.");
            }
        }
        return false;
    }

    fn isFromOptionTheFileDoesNotHave(diagnostic: Diagnostic): bool {
        if (_.files == null || diagnostic.file == null) return false;
        return !_.files.?.hasExactOptional(diagnostic.file.?)
            && isAboutExactOptionalProperty(diagnostic.code, diagnostic.message_chain);
    }

    fn comesOfRunningAScriptAsAModule(diagnostic: Diagnostic): bool {
        if (_.files == null || diagnostic.file == null || diagnostic.has_undefined_range) return false;
        const files = _.files.?;
        const file = diagnostic.file.?;
        const hir = files.hir(file);
        if (!hir.has_script_for_project) return false;
        const code = diagnostic.code;
        if (code == AUGMENTATION_OF_UNKNOWN_MODULE_CODE || code == UMD_GLOBAL_IN_MODULE_CODE) return true;
        if (containsU32(THIS_IS_UNDEFINED_CODES[0..], code)) {
            const s: usize = @intCast(diagnostic.start);
            const e: usize = @intCast(diagnostic.end);
            if (s <= e && e <= hir.text.len) {
                return std.mem.eql(u8, hir.text[s..e], "this");
            }
            return false;
        }
        if (code == USED_BEFORE_ASSIGNED_CODE) {
            if (diagnostic.args.len == 0) return false;
            if (name := files.lookupAtom(diagnostic.args[0])) {
                if (g := files.globalSym(name, SYM_FLAG_VALUE)) {
                    return files.hir(g.file).kind == .Declaration;
                }
            }
        }
        return false;
    }

    fn isImportOfFileWrittenSinceTheLoad(diagnostic: Diagnostic): bool {
        if (_.files == null || diagnostic.file == null) return false;
        const spec_atom = switch (diagnostic.subject) {
            .ModuleSpecifier a => a,
            else => return false,
        };
        const files = _.files.?;
        const spec = files.atomBytes(spec_atom);
        if (!containsU32(UNKNOWN_MODULE_CODES[0..], diagnostic.code) || !isRelativeSpecifier(spec)) {
            return false;
        }
        const importer = files.module(diagnostic.file.?).file_name;
        const slash = std.mem.lastIndexOfScalar(u8, importer, '/') ?? 0;
        const folder = importer[0..slash];
        let joined = Buf<u8>{};
        joined.extendSlice(folder);
        if (folder.len > 0 && spec.len > 0 && spec[0] != '/') joined.push('/');
        joined.extendSlice(spec);
        const base_len = joined.len;
        for (ending of ENDINGS_OF_A_RELATIVE_IMPORT) {
            joined.len = base_len;
            joined.extendSlice(ending);
            if (files.diskIsFile(joined.slice())) return true;
        }
        return false;
    }

    fn isUnreadableFileThatNoCodeRefersTo(diagnostic: Diagnostic): bool {
        if (_.files == null || diagnostic.file != null || diagnostic.code != UNREADABLE_FILE_CODE || diagnostic.args.len == 0) {
            return false;
        }
        const files = _.files.?;
        const file_opt = files.byPath(diagnostic.args[0]);
        if (file_opt == null) return false;
        const file = file_opt.?;
        const mod = files.module(file);
        for (named of files.file_specs) {
            if (samePath(named, mod.file_name, files.case_sensitive)) return false;
        }
        return !mod.is_lib_flag && !mod.is_from_external_library && !files.isReachedFromCode(file);
    }

    fn isImportThatTheBuildLoads(diagnostic: Diagnostic, specifier: Atom): bool {
        if (_.files == null || diagnostic.file == null) return false;
        const files = _.files.?;
        const file = diagnostic.file.?;
        const comp_opt = files.compiled(file);
        if (comp_opt == null) return false;
        const comp = comp_opt.?;
        const pair_len = if (comp.import_sites.len < comp.code_answers.len) comp.import_sites.len else comp.code_answers.len;
        let matched_any = false;
        let loaded_any = false;
        let i: usize = 0;
        while (i < pair_len) : (i += 1) {
            const is_match = switch (comp.import_sites[i].specifier) {
                .Constant a => a == specifier,
                .Dynamic => false,
            };
            if (is_match) {
                matched_any = true;
                const ok = switch (comp.code_answers[i]) {
                    .Erased, .ComputedModules, .ComputedOther, .NotFound => false,
                    .File, .Other => true,
                };
                if (ok) loaded_any = true;
            }
        }
        if (!matched_any) {
            const text = files.hir(file).text;
            const pos: usize = @intCast(diagnostic.start);
            const names_mod = pos < text.len && (text[pos] == '"' || text[pos] == '\'');
            return names_mod && diagnostic.code == UNTYPED_MODULE_CODE;
        }
        return loaded_any;
    }

    fn applyEffects(diagnostics: []const Diagnostic): Buf<BuildDiagnostic> {
        return _.applyEffectsToCheck(diagnostics, false);
    }

    fn applyEffectsToCheck(diagnostics_in: []const Diagnostic, keeps_dependency_errors: bool): Buf<BuildDiagnostic> {
        let sorted = Buf<Diagnostic>{};
        sorted.extendSlice(diagnostics_in);
        sortAndDeduplicateDiagnostics(*sorted);
        let out = Buf<BuildDiagnostic>{};
        for (d_raw of sorted.slice()) {
            let diagnostic = d_raw;
            if (_.isInKnownEvaluation(diagnostic)) continue;
            const origin = _.originOfDiag(diagnostic);
            if (diagnostic.diag_class == .EarlyError) {
                diagnostic.category = .Error;
            }
            const is_for_lack = _.isForLackOfBunTypes(origin, diagnostic);
            const is_installed = switch (_.bun_types) { .Installed => true, else => false };
            const is_installed_not_named = switch (_.bun_types) { .InstalledAndNotNamed => true, else => false };
            const names_missing_type_lib = !is_installed && diagnostic.code == UNKNOWN_TYPE_LIBRARY_CODE;
            const eff_by_origin = effectOf(origin, diagnostic.diag_class, diagnostic.category);
            const is_kept_dep = keeps_dependency_errors
                && origin == .DependencySource
                && eff_by_origin == .WithdrawsTrust
                && diagnostic.file != null;
            const base_eff: Effect = if (is_kept_dep) .StopsBuild else eff_by_origin;
            let eff = base_eff;
            if (base_eff == .Dropped) continue;
            if ((base_eff == .StopsBuild || base_eff == .Warns) && _.isInJsdocComment(diagnostic)) continue;
            if ((base_eff == .StopsBuild || base_eff == .WithdrawsTrust || base_eff == .Warns)
                && _.isFromOptionTheFileDoesNotHave(diagnostic)) continue;
            if ((base_eff == .StopsBuild || base_eff == .WithdrawsTrust || base_eff == .Warns)
                && _.isAboutNameStoredBesideModuleExports(diagnostic)) continue;
            if ((base_eff == .StopsBuild || base_eff == .Warns)
                && diagnostic.code == BODY_TOO_LARGE_FOR_FLOW_ANALYSIS_CODE) continue;
            if ((base_eff == .StopsBuild || base_eff == .Warns)
                && _.comesOfRunningAScriptAsAModule(diagnostic)) continue;
            if ((base_eff == .StopsBuild || base_eff == .Warns)
                && _.isImportOfFileWrittenSinceTheLoad(diagnostic)) continue;

            if (base_eff == .StopsBuild && diagnostic.code == UNUSED_EXPECT_ERROR_CODE) {
                eff = .Warns;
            } else if (base_eff == .StopsBuild && _.isUnreadableFileThatNoCodeRefersTo(diagnostic)) {
                eff = .Warns;
            } else if (base_eff == .StopsBuild && is_for_lack) {
                continue;
            } else if (base_eff == .Warns && origin == .TestedSource && is_for_lack) {
                continue;
            } else if (base_eff == .StopsBuild && names_missing_type_lib && !is_installed_not_named) {
                eff = .Warns;
            } else if (base_eff == .StopsBuild
                && diagnostic.file == null
                && _.project_origin == .TestedSource
                && diagnostic.diag_class != .EarlyError)
            {
                eff = .Warns;
            } else if (base_eff == .WithdrawsTrust && diagnostic.file == null) {
                eff = .InternalError;
            } else if (base_eff == .WithdrawsTrust && diagnostic.diag_class != .EarlyError) {
                continue;
            }

            const final_eff: Effect = if (is_kept_dep) .WithdrawsTrust else eff;
            out.push(BuildDiagnostic{ diagnostic: diagnostic, effect: final_eff });
        }
        return out;
    }
}

fn makeGlobalDiag(code: u32, args: []const []const u8): Diagnostic {
    return Diagnostic{
        code: code,
        category: .Error,
        diag_class: DiagnosticClass.ofCode(code),
        args: args,
    };
}

pub fn verifyEffectTable(): bool {
    const origins_list: [9]FileOrigin = [
        .NoFile, .ProgramSource, .TestedSource, .ProgramJavaScript,
        .DependencySource, .DependencyJavaScript, .Declarations, .Runtime, .EvaluatedText,
    ];
    for (orig of origins_list) {
        const expected_req: Requested = if (orig == .Runtime) .Types else .EarlyErrors;
        if (requestedDiagnostics(orig, false) != expected_req) return false;
        const checked_req: Requested = if (orig == .NoFile || orig == .ProgramSource || orig == .TestedSource) .All else expected_req;
        if (requestedDiagnostics(orig, true) != checked_req) return false;
        if (canLoseTrust(orig) != (orig == .EvaluatedText)) return false;
    }
    return true;
}

pub fn verifyBodyTooLargeAndDropped(): bool {
    const origins_pair: [2]FileOrigin = [ .ProgramSource, .TestedSource ];
    for (orig of origins_pair) {
        let arr: [1]FileOrigin = [ orig ];
        const po = ProgramOrigins{
            origins: arr[0..1],
            project_origin: .NoFile,
            bun_types: .Installed,
            has_configuration_file: true,
        };
        let diags: [2]Diagnostic = [
            Diagnostic{ file: 0, code: 2563, diag_class: .Semantic },
            Diagnostic{ file: 0, code: 2532, diag_class: .Semantic },
        ];
        const rep = po.applyEffects(diags[0..2]);
        if (rep.len != 1 || rep.slice()[0].diagnostic.code != 2532) return false;
    }
    const po2 = ProgramOrigins{
        project_origin: .NoFile,
        bun_types: .Installed,
        has_configuration_file: true,
    };
    let arg_a: [1][]const u8 = [ "a" ];
    let arg_b: [1][]const u8 = [ "b" ];
    let diags2: [2]Diagnostic = [
        Diagnostic{ code: 5083, category: .Message, args: arg_b[0..1] },
        makeGlobalDiag(5083, arg_a[0..1]),
    ];
    const rep2 = po2.applyEffects(diags2[0..2]);
    if (rep2.len != 1 || rep2.slice()[0].effect != .StopsBuild) return false;
    return true;
}

pub fn verifyMissingBunTypesAndConfigErrors(): bool {
    const bun_mod = Sym{ file: 1, id: 0 };
    const import_meta = Sym{ file: 1, id: 1 };
    const own_type = Sym{ file: 1, id: 2 };
    const node_ns = Sym{ file: 1, id: 3 };
    const missing = BunTypes{
        Missing: WithoutBunTypes{
            incomplete_containers: [ bun_mod, import_meta, null, node_ns ],
            errors_with_bun_types: null,
        },
    };
    let orig_arr: [1]FileOrigin = [ .ProgramSource ];
    const po_missing = ProgramOrigins{
        origins: orig_arr[0..1],
        project_origin: .NoFile,
        bun_types: missing,
        has_configuration_file: false,
    };
    let d_bun: [1]Diagnostic = [
        Diagnostic{
            file: 0,
            code: 2339,
            diag_class: .Semantic,
            subject: DiagnosticSubject{ MemberContainer: bun_mod },
        },
    ];
    if (po_missing.applyEffects(d_bun[0..1]).len != 0) return false;
    let d_own: [1]Diagnostic = [
        Diagnostic{
            file: 0,
            code: 2339,
            diag_class: .Semantic,
            subject: DiagnosticSubject{ MemberContainer: own_type },
        },
    ];
    if (po_missing.applyEffects(d_own[0..1]).len != 1) return false;

    const po_runtime = ProgramOrigins{
        project_origin: .Runtime,
        bun_types: .Installed,
        has_configuration_file: true,
    };
    let arg_a: [1][]const u8 = [ "a" ];
    let d_cfg: [1]Diagnostic = [ makeGlobalDiag(5083, arg_a[0..1]) ];
    const rep_rt = po_runtime.applyEffects(d_cfg[0..1]);
    return rep_rt.len == 1 && rep_rt.slice()[0].effect == .InternalError;
}
