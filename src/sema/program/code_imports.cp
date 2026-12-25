// Source: bun-v1.5.0 src/sema/program/code_imports.rs | Eco: standalone
//! Code import resolution for every import site in an analyzed file, producing targets and resolutions.
pub type Atom = u32;
pub type ExprId = u32;
pub type StmtId = u32;
pub type ImportId = u32;
pub type ExportId = u32;
pub type CallId = u32;
pub type PropId = u32;
pub type HostLoader = u16;
pub type HostModuleId = u32;
pub const NONE_ID: u32 = 0xFFFF_FFFF;
pub const DEFAULT_LOADER: HostLoader = 0;
pub const KNOWN_TYPE: Atom = 1;
pub const KNOWN_MACRO: Atom = 2;
pub const KNOWN_WITH: Atom = 3;
pub const KNOWN_EMBED: Atom = 4;
pub const KNOWN_PROTO: Atom = 5;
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
            const mem = if (p := _.ptr)
                std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
            else
                std.heap.c_allocator.alloc(u8, nc) catch @panic("OOM");
            _.ptr = mem.ptr;
            _.cap_val = mem.len;
        }
    }
    fn appendSlice(*_, s: []const u8) {
        if (s.len == 0) return;
        _.ensureCap(_.len_val + s.len);
        unsafe { let p = _.ptr.?; @memcpy(p[_.len_val..(_.len_val + s.len)], s); }
        _.len_val += s.len;
    }
    fn push(*_, b: u8) {
        _.ensureCap(_.len_val + 1);
        unsafe { let p = _.ptr.?; p[_.len_val] = b; }
        _.len_val += 1;
    }
    fn slice(): []const u8 {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        let empty: [0]u8 = undefined;
        return empty[0..0];
    }
    fn isEmpty(): bool { return _.len_val == 0; }
    ~init() {
        unsafe { if (p := _.ptr) std.heap.c_allocator.free(p[0.._.cap_val]); }
        _.ptr = null;
        _.len_val = 0;
        _.cap_val = 0;
    }
}
pub struct List<T> {
    ptr: ([*]T!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn ensureCap(*_, need: usize) {
        if (need <= _.cap_val) return;
        const nc = if (_.cap_val == 0) (if (need < 8) 8 else need) else if (_.cap_val * 2 > need) _.cap_val * 2 else need;
        unsafe {
            const mem = if (p := _.ptr)
                std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
            else
                std.heap.c_allocator.alloc(T, nc) catch @panic("OOM");
            _.ptr = mem.ptr;
            _.cap_val = mem.len;
        }
    }
    static fn withCapacity(cap: usize): List<T> {
        let out = List<T>{};
        if (cap > 0) out.ensureCap(cap);
        return out;
    }
    fn push(*_, val: T) {
        _.ensureCap(_.len_val + 1);
        unsafe { let p = _.ptr.?; p[_.len_val] = val; }
        _.len_val += 1;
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
    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }
    fn clear(*_) { _.len_val = 0; }
    fn truncate(*_, n: usize) { if (n < _.len_val) _.len_val = n; }
    ~init() {
        unsafe { if (p := _.ptr) std.heap.c_allocator.free(p[0.._.cap_val]); }
        _.ptr = null;
        _.len_val = 0;
        _.cap_val = 0;
    }
}
fn bytesEql(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) { if (a[i] != b[i]) return false; }
    return true;
}
fn bytesHasPrefix(s: []const u8, prefix: []const u8): bool { if (s.len < prefix.len) return false; return bytesEql(s[0..prefix.len], prefix); }
fn bytesHasSuffix(s: []const u8, suffix: []const u8): bool { if (s.len < suffix.len) return false; return bytesEql(s[(s.len - suffix.len)..s.len], suffix); }
fn isRelativeSpecifier(spec: []const u8): bool {
    if (spec.len == 0) return false;
    if (spec[0] == '.') {
        if (spec.len == 1) return true;
        if (spec[1] == '/' || spec[1] == '\\') return true;
        if (spec[1] == '.' && (spec.len == 2 || spec[2] == '/' || spec[2] == '\\')) return true;
    }
    return false;
}
fn isAbsolutePath(path: []const u8): bool {
    if (path.len == 0) return false;
    if (path[0] == '/') return true;
    if (path.len >= 3 && path[1] == ':' && (path[2] == '/' || path[2] == '\\')) { const c = path[0]; return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'); }
    return false;
}
fn joinPaths(base: []const u8, rel: []const u8): ByteBuf {
    let out = ByteBuf.fromSlice(base);
    if (rel.len == 0) return out;
    if (out.len_val > 0) {
        const sl = out.slice();
        if (sl[sl.len - 1] != '/' && rel[0] != '/') { out.push('/'); }
    }
    out.appendSlice(rel);
    return out;
}
fn binarySearchUsize(sorted: []const usize, needle: usize): bool {
    let lo: usize = 0;
    let hi: usize = sorted.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const v = sorted[mid];
        if (v == needle) return true;
        if (v < needle) {
            lo = mid + 1;
        } else { hi = mid; }
    }
    return false;
}
pub enum CodeImportKind: u8 {
    Import,
    Require,
    static fn fromSite(kind: ImportSiteKind): CodeImportKind {
        return switch (kind) { .Require => .Require, .RequireResolve => .Require, .ImportMetaRequire => .Require, .ImportEquals => .Require, .RequireByTestRunner => .Require, else => .Import, };
    }
}
pub enum CodeImportForm: u8 {
    Static,
    Dynamic,
    ResolveOnly,
    Macro,
    WrittenByHost,
    Guess,
    static fn fromSite(kind: ImportSiteKind): CodeImportForm {
        return switch (kind) {
            .ImportCall => .Dynamic,
            .RequireResolve => .ResolveOnly,
            .ImportMetaResolve => .ResolveOnly,
            .JsxRuntime => .WrittenByHost,
            .JsxPackage => .WrittenByHost,
            else => .Static,
        };
    }
}
pub enum CodeFailure: u8 { ModuleNotFound, QueryString, InvalidSpecifier, }
pub enum ExternalKind: u8 { HostValue, UncompiledCode, }
pub enum ComputedUnknown: u8 { NoPattern, TooBroad, }
pub enum ModuleStatement: u8 { Import, Export, }
pub enum SharedTypeSite: u8 { Call, Statement, CodeExport, }
pub enum NamesKnown: u8 { ToTranspiler, ToLoader, }
pub enum ImportPhase: u8 { Source, Defer, }
pub enum PropKind: u8 { Init, Shorthand, Spread, Method, Getter, Setter, }
pub union(enum) PropKey { Name: Atom, Computed: ExprId, Private: Atom, }
pub struct PropInfo {
    kind: PropKind = .Init,
    key: PropKey = PropKey{ Name: NONE_ID },
    value: ExprId = NONE_ID,
}
pub struct IdRange { start: u32 = 0, len: u32 = 0, }
pub struct CallInfo {
    callee: ExprId = NONE_ID,
    args: IdRange = IdRange{},
}
pub struct ImportEqualsInfo { stmt: StmtId = NONE_ID, }
pub struct ImportItemInfo { type_only: bool = false, }
pub struct ImportDeclInfo {
    has_default: bool = false,
    named: IdRange = IdRange{},
}
pub struct ExportFromInfo {
    items: IdRange = IdRange{},
}
pub struct TextRange {
    start: u32 = 0, end: u32 = 0,
    fn isEmpty(): bool { return _.start == 0 && _.end == 0; }
}
pub struct StmtInfo {
    loc: TextRange = TextRange{},
}
pub union(enum) ExprKind { Object: IdRange, String: Atom, ImportCall: IdRange, Call: CallId, Other, }
pub union(enum) ImportSiteKind {
    Import: ImportId, ExportFrom: ExportId, ExportStar: ExportId, ImportEquals: ImportId, ImportCall: ExprId, Require: ExprId,
    RequireResolve: ExprId, ImportMetaRequire: ExprId, ImportMetaResolve: ExprId, GetBuiltinModule: ExprId, MockModule: ExprId,
    JsxRuntime,
    JsxPackage,
    ImportByTestRunner: ExprId, RequireByTestRunner: ExprId,
    fn loadsModule(): bool {
        return switch (_) { .RequireResolve => false, .ImportMetaResolve => false, .GetBuiltinModule => false, else => true, };
    }
}
pub struct PatternSpec { prefix: Atom = NONE_ID, suffix: Atom = NONE_ID, }
pub union(enum) ImportSpecifier { Constant: Atom, Pattern: PatternSpec, OneOf: IdRange, Unknown, }
pub struct ImportSite {
    kind: ImportSiteKind = ImportSiteKind.JsxRuntime, specifier: ImportSpecifier = ImportSpecifier.Unknown,
    specifier_node: ExprId = NONE_ID, attributes: ExprId = NONE_ID, is_host_value: bool = false, re_export_specifier: Atom? = null,
    fn specifierOfReExport(): Atom? { return _.re_export_specifier; }
}
pub union(enum) ResolvedFrom { File: Atom, PathFromOwnFolder: Atom, }
pub struct CodeFile {
    path: []const u8 = "", host_module: HostModuleId? = null, required: ([]const u8)? = null,
    fn eql(other: CodeFile): bool {
        if (!bytesEql(_.path, other.path)) return false;
        if (a := _.host_module) {
            if (b := other.host_module) { if (a != b) return false; } else return false;
        } else if (other.host_module != null) return false;
        if (a := _.required) { if (b := other.required) return bytesEql(a, b); return false; }
        return other.required == null;
    }
}
pub struct ExternalInfo { specifier: []const u8 = "", kind: ExternalKind = .HostValue, }
pub union(enum) CodeResolution { File: CodeFile, HostModule: HostModuleId, External: ExternalInfo, Erased, NotFound: CodeFailure, }
pub union(enum) ComputedCandidate {
    File: CodeFile, HostModule: HostModuleId,
    fn eql(other: ComputedCandidate): bool {
        return switch (_) {
            .File f1 => switch (other) { .File f2 => f1.eql(f2), .HostModule => false, },
            .HostModule m1 => switch (other) { .HostModule m2 => m1 == m2, .File => false, },
        };
    }
}
pub struct ComputedSpelling { candidate: u32 = 0, text: []const u8 = "", }
pub struct CandidatesData { candidates: []const ComputedCandidate = [], spellings: []const ComputedSpelling = [], }
pub struct AllComputedData { cause: ComputedUnknown = .NoPattern, host_modules: []const ComputedCandidate = [], }
pub union(enum) ComputedResolution { Candidates: CandidatesData, All: AllComputedData, }
pub union(enum) SiteResolution { Constant: CodeResolution, Computed: ComputedResolution, }
/// Who asks for the names of one site, and from where.
pub struct SiteKey {
    path: []const u8 = "",
    /// Takes the place of the folder of `path`.
    resolve_dir: ([]const u8)? = null,
}
pub struct SiteOfComputedLoad {
    folder: []const u8 = "", opens_database: bool = false, starts_at_own_folder: bool = false, type_attribute: ([]const u8)? = null,
    is_written_in_load: bool = false,
}
pub struct AttrPair { key: []const u8 = "", value: []const u8 = "", }
pub struct CodeRequest {
    specifier: []const u8 = "", importer: []const u8 = "", directory: []const u8 = "", kind: CodeImportKind = .Import,
    form: CodeImportForm = .Static, attributes: []const AttrPair = [],
}
pub struct ComputedCodeRequest {
    prefix: []const u8 = "", suffix: []const u8 = "", importer: []const u8 = "", directory: []const u8 = "",
    kind: CodeImportKind = .Import, form: CodeImportForm = .Static,
    site: SiteOfComputedLoad = SiteOfComputedLoad{},
}
pub struct AlternativeText { text: []const u8 = "", end: ([]const u8)? = null, }
pub struct LoaderRequest {
    path: []const u8 = "", kind: CodeImportKind = .Import, type_attribute: ([]const u8)? = null, embed_attribute: ([]const u8)? = null,
    is_linked_by_bundler: bool = false,
}
pub struct PhaseRequest {
    phase: ImportPhase = .Source, importer: []const u8 = "", specifier: []const u8 = "",
    target: CodeResolution = CodeResolution.Erased, type_attribute: ([]const u8)? = null, embed_attribute: ([]const u8)? = null,
}
pub struct ModuleSourceInfo { module: HostModuleId = 0, path: []const u8 = "", }
pub union(enum) HostResolution { Path: []const u8, ModuleSource: ModuleSourceInfo, Module: HostModuleId, Ignore, }
pub struct PrepareNameItem { name: []const u8 = "", kind: CodeImportKind = .Import, form: CodeImportForm = .Static, }
pub struct LoadKey { path: []const u8 = "", loader: HostLoader = DEFAULT_LOADER, }
pub struct CodeTarget {
    key: LoadKey = LoadKey{},
    host_module: HostModuleId? = null, required: ([]const u8)? = null, increases_depth: bool = false,
    has_loader_attribute: bool = false, is_linked_by_bundler: bool = false, is_loaded_with_importer: bool = false,
    shared_type: SharedTypeSite? = null, is_name_followed: bool = false, is_module_of_phase: bool = false,
}
pub struct SpecifierTargetEntry { specifier: Atom = NONE_ID, kind: CodeImportKind = .Import, target: u32 = 0, }
pub struct ImportRequests { count: u32 = 0, }
pub struct TargetOrigin {
    kind: CodeImportKind = .Import, is_linked_by_bundler: bool = false, type_attribute: ([]const u8)? = null,
    may_have_unread_type: bool = false, embed_attribute: ([]const u8)? = null, statement: ModuleStatement? = null,
    increases_depth: bool = false, is_name_followed: bool = false, may_import_module_form: bool = false,
}
pub const IMPLIED_IMPORT: TargetOrigin = TargetOrigin{
    kind: .Import, is_linked_by_bundler: true, type_attribute: null, may_have_unread_type: false, embed_attribute: null,
    statement: .Import, increases_depth: false, is_name_followed: false, may_import_module_form: false,
};
pub union(enum) WrittenMember { Unread, Absent, Value: ExprId, }
pub struct LoaderAttributes {
    type_attribute: Atom? = null, embed_attribute: Atom? = null,
    static fn ofSite(hir: HirFileView, site: ImportSite): LoaderAttributes {
        return LoaderAttributes{ type_attribute: loaderAttribute(hir, site), embed_attribute: embedAttribute(hir, site), };
    }
    fn isEmpty(): bool { return _.type_attribute == null && _.embed_attribute == null; }
    fn requireCode(context: CodeLoadContext, path: []const u8): bool {
        if (_.isEmpty()) return true;
        let type_attr: ([]const u8)? = null;
        if (t := _.type_attribute) type_attr = context.atoms.bytes(t);
        let embed_attr: ([]const u8)? = null;
        if (em := _.embed_attribute) embed_attr = context.atoms.bytes(em);
        let request = context.resolver.loaderRequest(path, .Require, type_attr, embed_attr);
        request.is_linked_by_bundler = false;
        const loader = context.host.loaderOf(request);
        return context.host.loadsAsCode(path, loader);
    }
}
pub struct FoundRequireCall {
    args: IdRange = IdRange{},
}
pub type OptBytes = ([]const u8)?;
pub type OptAtom = Atom?;
pub type OptPhase = ImportPhase?;
pub type OptLoader = HostLoader?;
pub type OptExternalKind = ExternalKind?;
pub type OptResolvedFrom = ResolvedFrom?;
pub type OptFoundRequire = FoundRequireCall?;
pub const AtomBytesFn = *const fn (*const void!, Atom) []const u8;
pub const SkipTypeAssertFn = *const fn (*const void!, ExprId) ExprId;
pub const ImportAttrFn = *const fn (*const void!, ExprId, Atom) OptAtom;
pub const PhaseOfWrittenFn = *const fn (*const void!, ImportSiteKind) OptPhase;
pub const FindFoldedNamesFn = *const fn (*const void!, ExprId) []const Atom;
pub const IsLinkedByBundlerFn = *const fn (*const void!, ImportSiteKind) bool;
pub const IsNameReadFn = *const fn (*const void!, ImportSiteKind) bool;
pub const IsNameWrittenOutFn = *const fn (*const void!, ExprId) bool;
pub const IsSiteHandedUrlFn = *const fn (*const void!, ExprId) bool;
pub const FindWrittenArmsFn = *const fn (*const void!, ImportSite) []const Atom;
pub const FindRequireCallFn = *const fn (*const void!, ExprId, IdRange) OptFoundRequire;
pub const PathFromOwnDirFn = *const fn (*const void!, ExprId) bool;
pub const PathToResolveFromFn = *const fn (*const void!, usize) OptResolvedFrom;
pub const AlternativesOfFn = *const fn (*const void!, ImportSpecifier) []const ImportSpecifier;
pub const HasResolvedFormFn = *const fn (*const void!, ExprId) bool;
pub const KnownLoadNamesFn = *const fn (*const void!, ExprId) []const Atom;
pub const DirOfFn = *const fn (*const void!, []const u8) []const u8;
pub const ResolveDirOfFn = *const fn (*const void!, []const u8) OptBytes;
pub const IsTranspilerAloneFn = *const fn (*const void!, []const u8) bool;
pub const PrepareToResolveFn = *const fn (*const void!, []const u8, []const PrepareNameItem) void;
pub const NoteImportAttrsFn = *const fn (*const void!, []const u8, []const AttrPair) void;
pub const LeavesPackagesOutsideFn = *const fn (*const void!) bool;
pub const LeavesTypeToRunTimeFn = *const fn (*const void!, []const u8) bool;
pub const LeavesToRunTimeFn = *const fn (*const void!, []const u8) bool;
pub const LoaderOfFn = *const fn (*const void!, LoaderRequest) HostLoader;
pub const LoadsAsCodeFn = *const fn (*const void!, []const u8, HostLoader) bool;
pub const IsImpliedByExtFn = *const fn (*const void!, []const u8, HostLoader) bool;
pub const IsIgnoredByReExportFn = *const fn (*const void!, []const u8, []const u8) bool;
pub const CreateFromDataUrlFn = *const fn (*const void!, []const u8) OptBytes;
pub const CreateDatabaseFileFn = *const fn (*const void!, []const u8) OptBytes;
pub const CreatePhaseModuleFn = *const fn (*const void!, PhaseRequest) OptBytes;
pub const KindMissingAtBuildFn = *const fn (*const void!) OptExternalKind;
pub const FinishFileFn = *const fn (*const void!, []const u8, HostLoader, []const SiteResolution, *void!) []const HostResolution;
pub const TypesAskedUnreadFn = *const fn (*const void!, []const u8) []const []const u8;
pub const KeepBytesFn = *const fn (*const void!, []const u8) []const u8;
pub const ResolveCodeFn = *const fn (*const void!, CodeRequest) CodeResolution;
pub const ResolveComputedFn = *const fn (*const void!, ComputedCodeRequest) ComputedResolution;
pub const ResolveAltCodeFn = *const fn (*const void!, ComputedCodeRequest, []const AlternativeText) ComputedResolution;
pub const LeadsIntoOutsideFn = *const fn (*const void!, CodeRequest, []const u8) bool;
pub const LoaderRequestFn = *const fn (*const void!, []const u8, CodeImportKind, OptBytes, OptBytes) LoaderRequest;
pub const IsSamePackageFn = *const fn (*const void!, []const u8, []const u8) bool;
pub const AllocCandidatesFn = *const fn (*const void!, []const ComputedCandidate) []const ComputedCandidate;
pub const FilesReqUnknownFn = *const fn (*const void!, []const u8) []const CodeFile;
pub const LoaderModuleFormFn = *const fn (*const void!, []const u8) OptLoader;
pub struct InternerView {
    ctx: *const void!, bytes_fn: AtomBytesFn,
    fn bytes(atom: Atom): []const u8 { return _.bytes_fn(_.ctx, atom); }
}
pub struct HirFileView {
    ctx: *const void!, exprs: []const ExprKind = [], props: []const PropInfo = [], calls: []const CallInfo = [],
    expr_ids: []const ExprId = [], stmts: []const StmtInfo = [], import_equals: []const ImportEqualsInfo = [],
    imports: []const ImportDeclInfo = [], import_items: []const ImportItemInfo = [], export_froms: []const ExportFromInfo = [],
    skip_type_assertions_fn: SkipTypeAssertFn, import_attribute_fn: ImportAttrFn, phase_of_written_fn: PhaseOfWrittenFn,
    find_folded_names_fn: FindFoldedNamesFn, is_linked_by_bundler_fn: IsLinkedByBundlerFn, is_name_read_fn: IsNameReadFn,
    is_name_written_out_fn: IsNameWrittenOutFn, is_site_handed_url_fn: IsSiteHandedUrlFn, find_written_arms_fn: FindWrittenArmsFn,
    find_require_call_fn: FindRequireCallFn,
    fn exprKind(id: ExprId): ExprKind { if (id == NONE_ID || id >= _.exprs.len) return ExprKind.Other; return _.exprs[id]; }
    fn skipTypeAssertions(id: ExprId): ExprId { return _.skip_type_assertions_fn(_.ctx, id); }
    fn importAttribute(attrs: ExprId, key: Atom): Atom? { return _.import_attribute_fn(_.ctx, attrs, key); }
    fn phaseOfWrittenModule(kind: ImportSiteKind): ImportPhase? { return _.phase_of_written_fn(_.ctx, kind); }
    fn idsSlice(range: IdRange): []const ExprId {
        const start: usize = range.start;
        const end: usize = start + range.len;
        if (end > _.expr_ids.len) { let empty: [0]ExprId = undefined; return empty[0..0]; }
        return _.expr_ids[start..end];
    }
    fn nthId(range: IdRange, index: usize): ExprId? { const sl = _.idsSlice(range); if (index >= sl.len) return null; return sl[index]; }
}
pub struct FileAnalysisView {
    ctx: *const void!, import_sites: []const ImportSite = [], is_path_from_own_dir_fn: PathFromOwnDirFn,
    path_to_resolve_from_fn: PathToResolveFromFn, alternatives_of_fn: AlternativesOfFn, has_resolved_form_fn: HasResolvedFormFn,
    known_load_names_fn: KnownLoadNamesFn,
    fn isPathFromOwnDirectory(node: ExprId): bool { return _.is_path_from_own_dir_fn(_.ctx, node); }
    fn pathToResolveFrom(index: usize): ResolvedFrom? { return _.path_to_resolve_from_fn(_.ctx, index); }
    fn alternativesOf(specifier: ImportSpecifier): []const ImportSpecifier { return _.alternatives_of_fn(_.ctx, specifier); }
    fn hasResolvedForm(node: ExprId): bool { return _.has_resolved_form_fn(_.ctx, node); }
    fn knownLoadNamesAt(node: ExprId): []const Atom { return _.known_load_names_fn(_.ctx, node); }
}
pub struct CodeHostView {
    ctx: *const void!, directory_of_fn: DirOfFn, directory_of_dynamic_fn: DirOfFn, resolve_dir_of_fn: ResolveDirOfFn,
    is_transpiler_alone_fn: IsTranspilerAloneFn, prepare_to_resolve_fn: PrepareToResolveFn, note_import_attrs_fn: NoteImportAttrsFn,
    leaves_packages_outside_fn: LeavesPackagesOutsideFn, leaves_type_to_run_time_fn: LeavesTypeToRunTimeFn,
    leaves_to_run_time_fn: LeavesToRunTimeFn, loader_of_fn: LoaderOfFn, loads_as_code_fn: LoadsAsCodeFn,
    is_implied_by_ext_fn: IsImpliedByExtFn, is_ignored_by_re_export_fn: IsIgnoredByReExportFn,
    create_from_data_url_fn: CreateFromDataUrlFn, create_database_file_fn: CreateDatabaseFileFn,
    create_phase_module_fn: CreatePhaseModuleFn, kind_missing_at_build_fn: KindMissingAtBuildFn, finish_file_fn: FinishFileFn,
    types_asked_unread_fn: TypesAskedUnreadFn,
    fn directoryOf(path: []const u8): []const u8 { return _.directory_of_fn(_.ctx, path); }
    fn directoryOfDynamicImports(path: []const u8): []const u8 { return _.directory_of_dynamic_fn(_.ctx, path); }
    fn resolveDirOf(path: []const u8): ([]const u8)? { return _.resolve_dir_of_fn(_.ctx, path); }
    fn isNameForTranspilerAlone(name: []const u8): bool { return _.is_transpiler_alone_fn(_.ctx, name); }
    fn prepareToResolve(path: []const u8, items: []const PrepareNameItem) { _.prepare_to_resolve_fn(_.ctx, path, items); }
    fn noteImportAttributes(path: []const u8, attrs: []const AttrPair) { _.note_import_attrs_fn(_.ctx, path, attrs); }
    fn leavesPackagesOutside(): bool { return _.leaves_packages_outside_fn(_.ctx); }
    fn leavesTypeToRunTime(type_attr: []const u8): bool { return _.leaves_type_to_run_time_fn(_.ctx, type_attr); }
    fn leavesToRunTime(path: []const u8): bool { return _.leaves_to_run_time_fn(_.ctx, path); }
    fn loaderOf(req: LoaderRequest): HostLoader { return _.loader_of_fn(_.ctx, req); }
    fn loadsAsCode(path: []const u8, loader: HostLoader): bool { return _.loads_as_code_fn(_.ctx, path, loader); }
    fn isImpliedByExtension(path: []const u8, loader: HostLoader): bool { return _.is_implied_by_ext_fn(_.ctx, path, loader); }
    fn isIgnoredByReExport(type_attr: []const u8, re_export_spec: []const u8): bool { return _.is_ignored_by_re_export_fn(_.ctx, type_attr, re_export_spec); }
    fn createModuleFromDataUrl(spec: []const u8): ([]const u8)? { return _.create_from_data_url_fn(_.ctx, spec); }
    fn createFileOfDatabase(path: []const u8): ([]const u8)? { return _.create_database_file_fn(_.ctx, path); }
    fn createModuleOfPhase(req: PhaseRequest): ([]const u8)? { return _.create_phase_module_fn(_.ctx, req); }
    fn kindOfFileMissingAtBuild(): ExternalKind? { return _.kind_missing_at_build_fn(_.ctx); }
    fn finishFile(path: []const u8, loader: HostLoader, resolutions: []const SiteResolution, host_data: *void!): []const HostResolution {
        return _.finish_file_fn(_.ctx, path, loader, resolutions, host_data);
    }
    fn typesAskedWhereOptionsAreUnread(path: []const u8): []const []const u8 { return _.types_asked_unread_fn(_.ctx, path); }
}
pub struct ResolverView {
    ctx: *const void!, keep_fn: KeepBytesFn, resolve_code_fn: ResolveCodeFn, resolve_computed_fn: ResolveComputedFn,
    resolve_alt_code_fn: ResolveAltCodeFn, leads_into_outside_fn: LeadsIntoOutsideFn, loader_request_fn: LoaderRequestFn,
    is_same_package_fn: IsSamePackageFn, alloc_candidates_fn: AllocCandidatesFn,
    fn keep(bytes: []const u8): []const u8 { return _.keep_fn(_.ctx, bytes); }
    fn resolveCode(req: CodeRequest): CodeResolution { return _.resolve_code_fn(_.ctx, req); }
    fn resolveComputedCode(req: ComputedCodeRequest): ComputedResolution { return _.resolve_computed_fn(_.ctx, req); }
    fn resolveAlternativeCode(req: ComputedCodeRequest, texts: []const AlternativeText): ComputedResolution { return _.resolve_alt_code_fn(_.ctx, req, texts); }
    fn leadsIntoPackageLeftOutside(req: CodeRequest, path: []const u8): bool { return _.leads_into_outside_fn(_.ctx, req, path); }
    fn loaderRequest(path: []const u8, kind: CodeImportKind, type_attr: ([]const u8)?, embed_attr: ([]const u8)?): LoaderRequest {
        return _.loader_request_fn(_.ctx, path, kind, type_attr, embed_attr);
    }
    fn isSamePackage(importer: []const u8, target: []const u8): bool { return _.is_same_package_fn(_.ctx, importer, target); }
    fn allocCandidates(cands: []const ComputedCandidate): []const ComputedCandidate { return _.alloc_candidates_fn(_.ctx, cands); }
}
pub struct CodeLoadContext {
    ctx: *const void!, atoms: InternerView, host: CodeHostView, resolver: ResolverView, files_required_fn: FilesReqUnknownFn,
    loader_of_module_form_fn: LoaderModuleFormFn,
    fn filesRequiredByUnknownNamesIn(path: []const u8): []const CodeFile { return _.files_required_fn(_.ctx, path); }
    fn loaderOfModuleForm(path: []const u8): HostLoader? { return _.loader_of_module_form_fn(_.ctx, path); }
}
pub struct Analyzed { analysis: FileAnalysisView, }
pub struct LoadedCode {
    analyzed: Analyzed,
    resolutions: List<SiteResolution> = List<SiteResolution>{},
    implied: List<CodeResolution> = List<CodeResolution>{},
    targets: List<CodeTarget> = List<CodeTarget>{},
    targets_by_specifier: List<SpecifierTargetEntry> = List<SpecifierTargetEntry>{},
    sites_outside_resolve_dir: List<usize> = List<usize>{},
    types_answers: List<u32> = List<u32>{},
    is_in_types_program: bool = false,
    requests: ImportRequests = ImportRequests{},
    exported_requires: List<u32> = List<u32>{},
    ~init() {
        _.resolutions.~init();
        _.implied.~init();
        _.targets.~init();
        _.targets_by_specifier.~init();
        _.sites_outside_resolve_dir.~init();
        _.types_answers.~init();
        _.exported_requires.~init();
    }
    fn forgetImplied(*_) {
        let of_sites: usize = 0;
        for (res of _.resolutions.slice()) { of_sites += countFilesOf(res); }
        _.targets.truncate(of_sites);
        _.implied.clear();
    }
    fn insertTargetBySpecifier(*_, specifier: Atom, kind: CodeImportKind, target: u32) {
        for (entry of _.targets_by_specifier.slice()) { if (entry.specifier == specifier && entry.kind == kind) return; }
        _.targets_by_specifier.push(SpecifierTargetEntry{ specifier: specifier, kind: kind, target: target, });
    }
    fn indexTargetsBySpecifier(*_) {
        _.targets_by_specifier.clear();
        let target: u32 = 0;
        const analysis = _.analyzed.analysis;
        const sites = analysis.import_sites;
        const res_slice = _.resolutions.slice();
        const outside = _.sites_outside_resolve_dir.slice();
        const tgts = _.targets.slice();
        let index: usize = 0;
        while (index < sites.len && index < res_slice.len) : (index += 1) {
            const site = sites[index];
            const resolution = res_slice[index];
            let is_const_file = false;
            switch (resolution) { .Constant cr => { switch (cr) { .File => { is_const_file = true; } else => {} }
                }
                .Computed => {}
            }
            if (is_const_file) {
                switch (site.specifier) {
                    .Constant spec => {
                        if (analysis.pathToResolveFrom(index) == null && !binarySearchUsize(outside, index) && target < tgts.len
                            && !tgts[target].is_module_of_phase)
                        { const kind = CodeImportKind.fromSite(site.kind); _.insertTargetBySpecifier(spec, kind, target); }
                    }
                    else => {}
                }
            }
            const delta: u32 = @intCast(countFilesOf(resolution));
            target += delta;
        }
    }
    fn addImplied(*_, context: CodeLoadContext, key: LoadKey, hir: HirFileView, host_data: *void!) {
        const answers = context.host.finishFile(key.path, key.loader, _.resolutions.slice(), host_data);
        for (answer of answers) {
            let resolution: CodeResolution? = null;
            switch (answer) {
                .Path p => {
                    resolution = CodeResolution{
                        File: CodeFile{ path: context.resolver.keep(p), host_module: null, required: null, },
                    };
                }
                .ModuleSource ms => {
                    resolution = CodeResolution{
                        File: CodeFile{ path: context.resolver.keep(ms.path), host_module: ms.module, required: null, },
                    };
                }
                .Module m => {
                    resolution = CodeResolution{ HostModule: m };
                }
                .Ignore => {}
            }
            if (res := resolution) {
                _.implied.push(res);
                if (file := fileOf(res)) { * = addTarget(context, *_.targets, IMPLIED_IMPORT, file); }
            }
        }
        let asked_under_unread_types = List<CodeFile>{};
        const sites = _.analyzed.analysis.import_sites;
        const res_slice = _.resolutions.slice();
        let i: usize = 0;
        while (i < sites.len && i < res_slice.len) : (i += 1) {
            const site = sites[i];
            let is_pattern = false;
            switch (site.specifier) { .Pattern => { is_pattern = true; } else => {} }
            if (hasUnreadOptions(hir, site) && hir.phaseOfWrittenModule(site.kind) == null && !is_pattern)
            { collectFilesOf(res_slice[i], *asked_under_unread_types); }
        }
        for (file of asked_under_unread_types.slice()) {
            const type_attrs = context.host.typesAskedWhereOptionsAreUnread(file.path);
            for (type_attribute of type_attrs) {
                let origin = IMPLIED_IMPORT;
                origin.is_linked_by_bundler = false;
                origin.type_attribute = type_attribute;
                origin.statement = null;
                _.implied.push(CodeResolution{ File: file });
                * = addTarget(context, *_.targets, origin, file);
            }
        }
    }
}
fn containsAtom(haystack: []const Atom, needle: Atom): bool {
    for (item of haystack) { if (item == needle) return true; }
    return false;
}
/// Only a name that a bundler links. The rest is looked up at run time, from the module's own folder.
fn startsAtResolveDir(hir: HirFileView, analysis: FileAnalysisView, site: ImportSite): bool {
    switch (site.kind) { .JsxRuntime => return true, .JsxPackage => return true, else => {} }
    if (!hir.is_linked_by_bundler_fn(hir.ctx, site.kind)) return false;
    if (isPathWrittenInLoad(hir, site, .ToTranspiler)) return true;
    const node = site.specifier_node;
    if (node == NONE_ID || !site.kind.loadsModule() || analysis.isPathFromOwnDirectory(node)) { return false; }
    const folded = hir.find_folded_names_fn(hir.ctx, node);
    const alts = analysis.alternativesOf(site.specifier);
    for (alt of alts) {
        switch (alt) { .Constant name => { if (!containsAtom(folded, name)) return false; } else => return false, }
    }
    return true;
}
pub fn resolveCodeImports(context: CodeLoadContext, key: LoadKey, hir: HirFileView, analyzed: Analyzed): LoadedCode {
    const atoms = context.atoms;
    const analysis = analyzed.analysis;
    const sites = analysis.import_sites;
    let resolutions = List<SiteResolution>.withCapacity(sites.len);
    let targets = List<CodeTarget>{};
    const folder_of_text = context.host.directoryOf(key.path);
    let resolve_dir: ([]const u8)? = null;
    if (rd := context.host.resolveDirOf(key.path)) resolve_dir = context.resolver.keep(rd);
    let sites_outside_resolve_dir = List<usize>{};
    if (resolve_dir != null) {
        let idx: usize = 0;
        while (idx < sites.len) : (idx += 1) {
            if (!startsAtResolveDir(hir, analysis, sites[idx])) { sites_outside_resolve_dir.push(idx); }
        }
    }
    const required = context.filesRequiredByUnknownNamesIn(key.path);
    let prepare_names = List<PrepareNameItem>{};
    let p_idx: usize = 0;
    while (p_idx < sites.len) : (p_idx += 1) {
        const site = sites[p_idx];
        switch (site.specifier) {
            .Constant name_atom => {
                const name = atoms.bytes(name_atom);
                let is_import_equals = false;
                switch (site.kind) { .ImportEquals => { is_import_equals = true; } else => {} }
                const is_resolved_from_file = !site.is_host_value && !is_import_equals && !isMacroImport(hir, site)
                    && !context.host.isNameForTranspilerAlone(name) && !binarySearchUsize(sites_outside_resolve_dir.slice(), p_idx)
                    && analysis.pathToResolveFrom(p_idx) == null;
                if (is_resolved_from_file && site.attributes == NONE_ID) {
                    prepare_names.push(PrepareNameItem{ name: name, kind: CodeImportKind.fromSite(site.kind), form: CodeImportForm.fromSite(site.kind), });
                }
            }
            else => {}
        }
    }
    context.host.prepareToResolve(key.path, prepare_names.slice());
    let index: usize = 0;
    while (index < sites.len) : (index += 1) {
        const site = sites[index];
        let site_key = SiteKey{ path: key.path, resolve_dir: if (!binarySearchUsize(sites_outside_resolve_dir.slice(), index)) resolve_dir else null, };
        if (rf := analysis.pathToResolveFrom(index)) {
            switch (rf) { .File p_atom => { site_key = SiteKey{ path: context.resolver.keep(atoms.bytes(p_atom)), resolve_dir: null, }; }
                .PathFromOwnFolder p_atom => {
                    const p_bytes = atoms.bytes(p_atom);
                    let whole = joinPaths(context.host.directoryOf(key.path), p_bytes);
                    if (bytesHasSuffix(p_bytes, "/")) { whole.appendSlice("/noop.js"); }
                    site_key = SiteKey{ path: context.resolver.keep(whole.slice()), resolve_dir: null, };
                }
            }
        }
        const alternatives = analysis.alternativesOf(site.specifier);
        let is_folded = true;
        switch (site.specifier) {
            .Constant name_atom => {
                if (site.specifier_node != NONE_ID && context.host.isNameForTranspilerAlone(atoms.bytes(name_atom)))
                { const folded = hir.find_folded_names_fn(hir.ctx, site.specifier_node); is_folded = containsAtom(folded, name_atom); }
            }
            else => {}
        }
        const is_read = is_folded && hir.is_name_read_fn(hir.ctx, site.kind);
        const names_known: NamesKnown = if (is_read) .ToTranspiler else .ToLoader;
        const loader_attr_atom = loaderAttribute(hir, site);
        const embed_attr_atom = embedAttribute(hir, site);
        let is_sqlite = false;
        let type_attr_bytes: ([]const u8)? = null;
        if (la := loader_attr_atom) { const lb = atoms.bytes(la); is_sqlite = bytesEql(lb, "sqlite"); type_attr_bytes = lb; }
        let is_embed_true = false;
        if (ea := embed_attr_atom) is_embed_true = bytesEql(atoms.bytes(ea), "true");
        const from_own_dir = analysis.isPathFromOwnDirectory(site.specifier_node);
        const written = SiteOfComputedLoad{
            folder: folder_of_text,
            opens_database: is_sqlite && !is_embed_true && !from_own_dir && !analysis.hasResolvedForm(site.specifier_node),
            starts_at_own_folder: from_own_dir,
            type_attribute: type_attr_bytes,
            is_written_in_load: !mayHaveUnreadType(hir, site) && isPathWrittenInLoad(hir, site, names_known),
        };
        let resolution = resolveSite(context, site_key, hir, site, alternatives, names_known, written);
        switch (site.kind) {
            .Require call => {
                let all_alts_json = true;
                for (alt of alternatives) {
                    switch (alt) { .Constant name_atom => { if (!bytesHasSuffix(atoms.bytes(name_atom), ".json")) { all_alts_json = false; break; } }
                        else => { all_alts_json = false; break; }
                    }
                }
                if (all_alts_json && !allFilesAreJson(resolution) && hir.is_site_handed_url_fn(hir.ctx, call)) {
                    const not_found = CodeResolution{ NotFound: .ModuleNotFound };
                    resolution = switch (resolution) {
                        .Constant => SiteResolution{ Constant: not_found },
                        .Computed => SiteResolution{
                            Computed: ComputedResolution{
                                Candidates: CandidatesData{ candidates: [], spellings: [] },
                            },
                        },
                    };
                }
            }
            else => {}
        }
        switch (site.specifier) {
            .Unknown => { const arms = hir.find_written_arms_fn(hir.ctx, site); resolution = addWrittenArms(context, site_key, site, arms, resolution); }
            else => {}
        }
        const written_count = countFilesOf(resolution);
        const followed = analysis.knownLoadNamesAt(site.specifier_node);
        resolution = addFollowedNames(context, site_key, site, followed, resolution);
        if (mayRequireFilesNoted(site.kind)) {
            const attributes = LoaderAttributes.ofSite(hir, site);
            let matching_req = List<CodeFile>{};
            for (req_file of required) {
                if (attributes.requireCode(context, req_file.path)) { matching_req.push(req_file); }
            }
            resolution = addFilesToUnknown(context, resolution, matching_req.slice());
        }
        const of_phase = resolvePhase(context, site_key, hir, site, resolution);
        if (ph := of_phase) { resolution = ph; }
        resolutions.push(resolution);
        let is_const_spec = false;
        switch (site.specifier) { .Constant => { is_const_spec = true; } else => {} }
        let filtered_type_attr: ([]const u8)? = null;
        if (la := loader_attr_atom) {
            const val_bytes = atoms.bytes(la);
            let ignored = false;
            if (re_spec := site.specifierOfReExport()) { ignored = context.host.isIgnoredByReExport(val_bytes, atoms.bytes(re_spec)); }
            if (!ignored) filtered_type_attr = val_bytes;
        }
        let stmt_kind: ModuleStatement? = null;
        switch (site.kind) {
            .Import => { stmt_kind = .Import; }
            .ExportFrom => { stmt_kind = .Export; }
            .ExportStar => { stmt_kind = .Export; }
            else => {}
        }
        let increases_depth_base = false;
        for (alt of alternatives) {
            if (!isRelativeSpecifier(constantPrefix(atoms, alt))) { increases_depth_base = true; break; }
        }
        let embed_attr_bytes: ([]const u8)? = null;
        if (ea := embed_attr_atom) embed_attr_bytes = atoms.bytes(ea);
        let origin = TargetOrigin{
            kind: loaderKind(site),
            is_linked_by_bundler: is_const_spec && hir.is_linked_by_bundler_fn(hir.ctx, site.kind),
            type_attribute: filtered_type_attr,
            may_have_unread_type: mayHaveUnreadType(hir, site),
            embed_attribute: embed_attr_bytes,
            statement: stmt_kind,
            increases_depth: increases_depth_base,
            is_name_followed: false,
            may_import_module_form: mayImportModuleForm(hir, site.kind),
        };
        if (of_phase != null) { let phase_origin = IMPLIED_IMPORT; phase_origin.statement = origin.statement; origin = phase_origin; }
        let resolved_files = List<CodeFile>{};
        collectFilesOf(resolution, *resolved_files);
        let place: usize = 0;
        for (file of resolved_files.slice()) {
            let file_origin = origin;
            file_origin.increases_depth = origin.increases_depth
                && (file.host_module != null || !context.resolver.isSamePackage(site_key.path, file.path));
            file_origin.is_name_followed = place >= written_count;
            const target_idx = addTarget(context, *targets, file_origin, file);
            let tgts_mut = targets.sliceMut();
            tgts_mut[target_idx].is_module_of_phase = of_phase != null;
            place += 1;
        }
    }
    let code = LoadedCode{ analyzed: analyzed, resolutions: move resolutions, targets: move targets, sites_outside_resolve_dir: move sites_outside_resolve_dir, };
    code.indexTargetsBySpecifier();
    return code;
}
fn allFilesAreJson(resolution: SiteResolution): bool {
    let files = List<CodeFile>{};
    collectFilesOf(resolution, *files);
    for (file of files.slice()) { if (!bytesHasSuffix(file.path, ".json")) return false; }
    return true;
}
fn createPhaseModule(
    context: CodeLoadContext, key: SiteKey, hir: HirFileView, site: ImportSite, phase: ImportPhase, specifier: []const u8,
    target: CodeResolution,
): CodeFile? {
    const atoms = context.atoms;
    let ta_bytes: ([]const u8)? = null;
    if (la := loaderAttribute(hir, site)) ta_bytes = atoms.bytes(la);
    let ea_bytes: ([]const u8)? = null;
    if (ea := embedAttribute(hir, site)) ea_bytes = atoms.bytes(ea);
    const req = PhaseRequest{ phase: phase, importer: key.path, specifier: specifier, target: target, type_attribute: ta_bytes, embed_attribute: ea_bytes, };
    const path = context.host.createModuleOfPhase(req);
    if (p := path) {
        return CodeFile{ path: context.resolver.keep(p), host_module: null, required: null, };
    }
    return null;
}
fn resolvePhase(context: CodeLoadContext, key: SiteKey, hir: HirFileView, site: ImportSite, resolution: SiteResolution): SiteResolution? {
    const phase = hir.phaseOfWrittenModule(site.kind);
    if (phase == null) return null;
    const ph = phase.?;
    const atoms = context.atoms;
    switch (resolution) {
        .Constant target => {
            if (module := createPhaseModule(context, key, hir, site, ph, constantPrefix(atoms, site.specifier), target)) {
                return SiteResolution{ Constant: CodeResolution{ File: module } };
            }
            return null;
        }
        .Computed comp => {
            switch (comp) {
                .Candidates data => {
                    let modules = List<ComputedCandidate>.withCapacity(data.candidates.len);
                    for (c of data.candidates) { modules.push(c); }
                    let mod_mut = modules.sliceMut();
                    for (spelling of data.spellings) {
                        const idx: usize = spelling.candidate;
                        if (idx >= data.candidates.len) return null;
                        const target = switch (data.candidates[idx]) {
                            .File f => CodeResolution{ File: f },
                            .HostModule m => CodeResolution{ HostModule: m },
                        };
                        if (made := createPhaseModule(context, key, hir, site, ph, spelling.text, target)) {
                            mod_mut[idx] = ComputedCandidate{ File: made };
                        } else { return null; }
                    }
                    return SiteResolution{
                        Computed: ComputedResolution{
                            Candidates: CandidatesData{ candidates: context.resolver.allocCandidates(modules.slice()), spellings: data.spellings, },
                        },
                    };
                }
                .All => return null,
            }
        }
    }
}
fn addWrittenArms(
    context: CodeLoadContext, key: SiteKey, site: ImportSite, arms: []const Atom, resolution: SiteResolution,
): SiteResolution {
    if (arms.len == 0) return resolution;
    const kind = CodeImportKind.fromSite(site.kind);
    const form = CodeImportForm.fromSite(site.kind);
    let files = List<CodeFile>{};
    for (arm of arms) {
        switch (resolveSpecifier(context, key, context.atoms.bytes(arm), kind, form)) { .File f => files.push(f), else => {} }
    }
    return addFilesToUnknown(context, resolution, files.slice());
}
/// Code of an installed package gets no file of another package by a path that it makes.
fn mayLoadComputed(importer: []const u8, specifier: []const u8, target: []const u8): bool {
    if (isRelativeSpecifier(specifier)) return true;
    return bytesEql(importer, target) || !bytesHasPrefix(importer, "/node_modules/");
}
fn addFollowedNames(
    context: CodeLoadContext, key: SiteKey, site: ImportSite, names: []const Atom, resolution: SiteResolution,
): SiteResolution {
    if (names.len == 0) return resolution;
    const kind = CodeImportKind.fromSite(site.kind);
    const form = CodeImportForm.fromSite(site.kind);
    let files = List<CodeFile>{};
    for (name_atom of names) {
        const name = context.atoms.bytes(name_atom);
        switch (resolveSpecifier(context, key, name, kind, form)) { .File f => { if (mayLoadComputed(key.path, name, f.path)) { files.push(f); } }
            else => {}
        }
    }
    return addFilesToUnknown(context, resolution, files.slice());
}
fn addFilesToUnknown(context: CodeLoadContext, resolution: SiteResolution, files: []const CodeFile): SiteResolution {
    if (files.len == 0) return resolution;
    switch (resolution) {
        .Constant => return resolution,
        .Computed comp => {
            switch (comp) {
                .Candidates => return resolution,
                .All data => {
                    let candidates = List<ComputedCandidate>.withCapacity(data.host_modules.len + files.len);
                    for (hm of data.host_modules) { candidates.push(hm); }
                    for (file of files) {
                        const cand = ComputedCandidate{ File: file };
                        let exists = false;
                        for (cur of candidates.slice()) {
                            if (cur.eql(cand)) { exists = true; break; }
                        }
                        if (!exists) candidates.push(cand);
                    }
                    if (candidates.len() == data.host_modules.len) return resolution;
                    return SiteResolution{
                        Computed: ComputedResolution{
                            All: AllComputedData{ cause: data.cause, host_modules: context.resolver.allocCandidates(candidates.slice()), },
                        },
                    };
                }
            }
        }
    }
}
fn isUnknownToLoader(context: CodeLoadContext, names: NamesKnown, name: []const u8): bool { return names == .ToLoader && context.host.isNameForTranspilerAlone(name); }
fn resolveSite(
    context: CodeLoadContext, key: SiteKey, hir: HirFileView, site: ImportSite, alternatives: []const ImportSpecifier,
    names: NamesKnown, written: SiteOfComputedLoad,
): SiteResolution {
    const atoms = context.atoms;
    const resolver = context.resolver;
    let form = CodeImportForm.fromSite(site.kind);
    switch (site.kind) {
        .ImportEquals ie_id => {
            if (ie_id < hir.import_equals.len) {
                const stmt_id = hir.import_equals[ie_id].stmt;
                if (stmt_id < hir.stmts.len && hir.stmts[stmt_id].loc.isEmpty()) { form = .WrittenByHost; }
            }
        }
        else => {}
    }
    const kind = CodeImportKind.fromSite(site.kind);
    let specifier: []const u8 = "";
    switch (site.specifier) {
        .Constant spec_atom => { specifier = atoms.bytes(spec_atom); }
        .Pattern pat => {
            const prefix = atoms.bytes(pat.prefix);
            const suffix = atoms.bytes(pat.suffix);
            const comp = resolvePattern(context, key, prefix, suffix, kind, form, written);
            return SiteResolution{ Computed: comp };
        }
        .OneOf => {
            let texts = List<AlternativeText>{};
            for (alt of alternatives) {
                switch (alt) {
                    .Constant t => {
                        const tb = atoms.bytes(t);
                        if (!isUnknownToLoader(context, names, tb)) {
                            texts.push(AlternativeText{ text: tb, end: null });
                        }
                    }
                    .Pattern pat => {
                        texts.push(AlternativeText{ text: atoms.bytes(pat.prefix), end: atoms.bytes(pat.suffix) });
                    }
                    .OneOf => {
                        texts.push(AlternativeText{ text: "", end: "" });
                    }
                    .Unknown => {
                        texts.push(AlternativeText{ text: "", end: "" });
                    }
                }
            }
            const req = ComputedCodeRequest{ prefix: "", suffix: "", importer: key.path, directory: directoryOfRequest(context, key, form), kind: kind, form: form, site: written, };
            return SiteResolution{ Computed: resolver.resolveAlternativeCode(req, texts.slice()) };
        }
        .Unknown => {
            const comp = resolvePattern(context, key, "", "", kind, form, written);
            return SiteResolution{
                Computed: ComputedResolution{
                    All: AllComputedData{ cause: .NoPattern, host_modules: candidatesOf(comp), },
                },
            };
        }
    }
    if (site.is_host_value) {
        return SiteResolution{
            Constant: CodeResolution{
                External: ExternalInfo{ specifier: resolver.keep(specifier), kind: .HostValue, },
            },
        };
    }
    if (isMacroImport(hir, site)) {
        return SiteResolution{ Constant: CodeResolution.Erased };
    }
    let attributes = writtenAttributes(hir, site, atoms);
    let resolution: CodeResolution = if (isUnknownToLoader(context, names, specifier))
        CodeResolution{ NotFound: .ModuleNotFound }
    else
        resolver.resolveCode(CodeRequest{ specifier: specifier, importer: key.path, directory: directoryOfRequest(context, key, form), kind: kind, form: form, attributes: attributes.slice(), });
    switch (resolution) { .File file => { if (!attributes.isEmpty()) { context.host.noteImportAttributes(file.path, attributes.slice()); } }
        else => {}
    }
    if (outside := leaveOutsideWithPackage(context, key, hir, site, names, resolution)) { resolution = outside; }
    resolution = resolveFileLoadedAnotherWay(context, key, hir, site, specifier, resolution);
    if (data_res := resolveDataUrl(context, hir, site, names, resolution)) { resolution = data_res; }
    if (db_res := resolveDatabase(context, hir, site, written, specifier, resolution)) { resolution = db_res; }
    if (rt_res := resolveAtRunTime(context, site, specifier, resolution)) { resolution = rt_res; }
    const final_res = if (isGetBuiltinModule(site.kind)) builtinModuleOrErased(resolution) else resolution;
    return SiteResolution{ Constant: final_res };
}
fn leaveOutsideWithPackage(
    context: CodeLoadContext, key: SiteKey, hir: HirFileView, site: ImportSite, names: NamesKnown, resolution: CodeResolution,
): CodeResolution? {
    let file_path: []const u8 = "";
    switch (resolution) { .File f => { file_path = f.path; } else => return null, }
    let spec_atom: Atom = NONE_ID;
    switch (site.specifier) { .Constant s => { spec_atom = s; } else => return null, }
    const loads = switch (site.kind) { .ImportCall => true, .Require => true, .ImportMetaRequire => true, else => false, };
    if (!loads || !context.host.leavesPackagesOutside()) return null;
    const form = CodeImportForm.fromSite(site.kind);
    const spec_bytes = context.atoms.bytes(spec_atom);
    const req = CodeRequest{ specifier: spec_bytes, importer: key.path, directory: directoryOfRequest(context, key, form), kind: CodeImportKind.fromSite(site.kind), form: form, attributes: [], };
    if (!context.resolver.leadsIntoPackageLeftOutside(req, file_path)) return null;
    const is_read_by_bundler = names == .ToTranspiler && hir.is_name_written_out_fn(hir.ctx, site.specifier_node);
    if (is_read_by_bundler) return null;
    return CodeResolution{
        External: ExternalInfo{ specifier: context.resolver.keep(spec_bytes), kind: .UncompiledCode, },
    };
}
fn resolveFileLoadedAnotherWay(
    context: CodeLoadContext, key: SiteKey, hir: HirFileView, site: ImportSite, specifier: []const u8, resolution: CodeResolution,
): CodeResolution {
    const type_attr_opt = loaderAttribute(hir, site);
    if (type_attr_opt == null) return resolution;
    const type_attr_bytes = context.atoms.bytes(type_attr_opt.?);
    let is_import_call = false;
    switch (site.kind) { .ImportCall => { is_import_call = true; } else => {} }
    if (is_import_call && context.host.leavesTypeToRunTime(type_attr_bytes)) {
        return switch (resolution) { .File f => CodeResolution{ External: ExternalInfo{ specifier: f.path, kind: .HostValue, }, }, else => resolution, };
    }
    switch (resolution) { .External => {} else => return resolution, }
    const kind = CodeImportKind.fromSite(site.kind);
    const resolved_macro = resolveSpecifier(context, key, specifier, kind, .Macro);
    let path: []const u8 = "";
    switch (resolved_macro) {
        .External ext => {
            if (ext.kind != .HostValue || !context.host.leavesToRunTime(ext.specifier)) { return resolution; }
            path = ext.specifier;
        }
        else => return resolution,
    }
    const lk = loaderKind(site);
    const req_with = context.resolver.loaderRequest(path, lk, type_attr_bytes, null);
    const req_without = context.resolver.loaderRequest(path, lk, null, null);
    if (context.host.loaderOf(req_with) == context.host.loaderOf(req_without)) { return resolution; }
    return CodeResolution{
        File: CodeFile{ path: path, host_module: null, required: null, },
    };
}
fn resolveDataUrl(
    context: CodeLoadContext, hir: HirFileView, site: ImportSite, names: NamesKnown, resolution: CodeResolution,
): CodeResolution? {
    let spec: []const u8 = "";
    switch (resolution) { .External ext => { if (ext.kind != .UncompiledCode) return null; spec = ext.specifier; } else => return null, }
    const has_type = loaderAttribute(hir, site) != null || mayHaveUnreadType(hir, site);
    if (has_type || !isPathWrittenInLoad(hir, site, names)) return null;
    if (p := context.host.createModuleFromDataUrl(spec)) {
        return CodeResolution{
            File: CodeFile{ path: context.resolver.keep(p), host_module: null, required: null, },
        };
    }
    return null;
}
/// Whether a bundler reads the path, which is written out where it is loaded.
fn isPathWrittenInLoad(hir: HirFileView, site: ImportSite, names: NamesKnown): bool {
    return switch (site.kind) {
        .Import => true,
        .ExportFrom => true,
        .ExportStar => true,
        .ImportEquals => true,
        .ImportCall => names == .ToTranspiler && hir.is_name_written_out_fn(hir.ctx, site.specifier_node),
        .Require => names == .ToTranspiler && hir.is_name_written_out_fn(hir.ctx, site.specifier_node),
        else => false,
    };
}
fn resolveDatabase(
    context: CodeLoadContext, hir: HirFileView, site: ImportSite, written: SiteOfComputedLoad, specifier: []const u8,
    resolution: CodeResolution,
): CodeResolution? {
    const is_path = bytesHasPrefix(specifier, "./") || bytesHasPrefix(specifier, "../");
    if (!is_path) return null;
    let is_opened_at_run = false;
    switch (resolution) {
        .File f => { is_opened_at_run = f.host_module == null && written.opens_database; }
        .NotFound nf => {
            if (nf == .ModuleNotFound) {
                let is_sq = false;
                if (la := loaderAttribute(hir, site)) is_sq = bytesEql(context.atoms.bytes(la), "sqlite");
                let is_em = false;
                if (ea := embedAttribute(hir, site)) is_em = bytesEql(context.atoms.bytes(ea), "true");
                is_opened_at_run = is_sq && !is_em;
            }
        }
        else => {}
    }
    if (!is_opened_at_run) return null;
    let created: ([]const u8)? = null;
    if (written.starts_at_own_folder) {
        let joined = joinPaths(written.folder, specifier);
        created = context.host.createFileOfDatabase(joined.slice());
    } else { created = context.host.createFileOfDatabase(specifier); }
    if (p := created) {
        return CodeResolution{
            File: CodeFile{ path: context.resolver.keep(p), host_module: null, required: null, },
        };
    }
    return null;
}
enum SiteForm: u8 { Call, Declaration, }
fn resolveAtRunTime(context: CodeLoadContext, site: ImportSite, specifier: []const u8, resolution: CodeResolution): CodeResolution? {
    const form: SiteForm = switch (site.kind) {
        .ImportCall => .Call,
        .Require => .Call,
        .RequireResolve => .Call,
        .ImportMetaRequire => .Call,
        .Import => .Declaration,
        .ExportFrom => .Declaration,
        .ExportStar => .Declaration,
        .ImportEquals => .Declaration,
        else => return null,
    };
    const missing_kind = context.host.kindOfFileMissingAtBuild();
    if (missing_kind == null) return null;
    const mk = missing_kind.?;
    let is_absent = false;
    switch (resolution) {
        .NotFound nf => {
            if (nf == .ModuleNotFound) {
                is_absent = form == .Call && isAbsolutePath(specifier);
            } else if (nf == .QueryString) { is_absent = mk == .UncompiledCode; }
        }
        else => {}
    }
    if (!is_absent) return null;
    return CodeResolution{
        External: ExternalInfo{ specifier: context.resolver.keep(specifier), kind: mk, },
    };
}
fn isGetBuiltinModule(kind: ImportSiteKind): bool {
    return switch (kind) { .GetBuiltinModule => true, else => false, };
}
fn builtinModuleOrErased(resolution: CodeResolution): CodeResolution {
    return switch (resolution) {
        .HostModule => resolution,
        .External ext => if (ext.kind == .HostValue) resolution else CodeResolution.Erased,
        .File f => if (f.host_module != null) resolution else CodeResolution.Erased,
        .Erased => CodeResolution.Erased,
        .NotFound => CodeResolution.Erased,
    };
}
fn directoryOfRequest(context: CodeLoadContext, key: SiteKey, form: CodeImportForm): []const u8 {
    if (rd := key.resolve_dir) return rd;
    if (form == .Dynamic) return context.host.directoryOfDynamicImports(key.path);
    return context.host.directoryOf(key.path);
}
fn resolveSpecifier(
    context: CodeLoadContext, key: SiteKey, specifier: []const u8, kind: CodeImportKind, form: CodeImportForm,
): CodeResolution {
    return context.resolver.resolveCode(CodeRequest{ specifier: specifier, importer: key.path, directory: directoryOfRequest(context, key, form), kind: kind, form: form, attributes: [], });
}
fn resolvePattern(
    context: CodeLoadContext, key: SiteKey, prefix: []const u8, suffix: []const u8, kind: CodeImportKind, form: CodeImportForm,
    site: SiteOfComputedLoad,
): ComputedResolution {
    return context.resolver.resolveComputedCode(ComputedCodeRequest{
        prefix: prefix,
        suffix: suffix,
        importer: key.path,
        directory: directoryOfRequest(context, key, form),
        kind: kind,
        form: form,
        site: site,
    });
}
fn constantPrefix(atoms: InternerView, specifier: ImportSpecifier): []const u8 {
    return switch (specifier) { .Constant text => atoms.bytes(text), .Pattern pat => atoms.bytes(pat.prefix), .OneOf => "", .Unknown => "", };
}
fn typeAttribute(hir: HirFileView, site: ImportSite): Atom? { if (site.attributes == NONE_ID) return null; return hir.importAttribute(site.attributes, KNOWN_TYPE); }
fn writtenAttributes(hir: HirFileView, site: ImportSite, atoms: InternerView): List<AttrPair> {
    let entries = List<AttrPair>{};
    if (CodeImportKind.fromSite(site.kind) != .Import) return entries;
    if (site.attributes == NONE_ID) return entries;
    switch (hir.exprKind(site.attributes)) {
        .Object props_range => {
            const start: usize = props_range.start;
            const end: usize = start + props_range.len;
            let i = start;
            while (i < end && i < hir.props.len) : (i += 1) {
                const prop = hir.props[i];
                if (prop.value == NONE_ID) continue;
                switch (prop.key) {
                    .Name key_atom => {
                        switch (hir.exprKind(prop.value)) {
                            .String val_atom => {
                                entries.push(AttrPair{ key: atoms.bytes(key_atom), value: atoms.bytes(val_atom), });
                            }
                            else => {}
                        }
                    }
                    else => {}
                }
            }
        }
        else => {}
    }
    return entries;
}
fn isMacroImport(hir: HirFileView, site: ImportSite): bool {
    const is_decl = switch (site.kind) { .Import => true, .ExportFrom => true, .ExportStar => true, else => false, };
    if (!is_decl) return false;
    if (ta := typeAttribute(hir, site)) return ta == KNOWN_MACRO;
    return false;
}
fn loaderAttribute(hir: HirFileView, site: ImportSite): Atom? {
    if (ta := typeAttribute(hir, site)) { if (ta != KNOWN_MACRO) return ta; }
    return null;
}
fn mayHaveUnreadType(hir: HirFileView, site: ImportSite): bool {
    let call_id: ExprId = NONE_ID;
    switch (site.kind) { .ImportCall c => { call_id = c; } else => return false, }
    const has_options = switch (hir.exprKind(call_id)) { .ImportCall args => args.len > 1, else => true, };
    return has_options && typeAttribute(hir, site) == null;
}
/// Whether a `require()` has options that may name a type that the build doesn't know.
pub fn mayNameTypeAtRunTime(hir: HirFileView, site: ImportSite): bool {
    let expr_id: ExprId = NONE_ID;
    switch (site.kind) { .Require c => { expr_id = c; } .ImportMetaRequire c => { expr_id = c; } else => return false, }
    let call_idx: CallId = NONE_ID;
    switch (hir.exprKind(expr_id)) { .Call c => { call_idx = c; } else => return false, }
    if (call_idx >= hir.calls.len) return false;
    const call_info = hir.calls[call_idx];
    const found = hir.find_require_call_fn(hir.ctx, call_info.callee, call_info.args);
    let arguments = call_info.args;
    if (f := found) arguments = f.args;
    const options = hir.nthId(arguments, 1);
    if (options == null) return false;
    const names_type = switch (writtenMember(hir, options.?, KNOWN_TYPE)) { .Absent => false, else => true, };
    return names_type && typeAttribute(hir, site) == null;
}
fn writtenMember(hir: HirFileView, object: ExprId, name: Atom): WrittenMember {
    const skipped = hir.skipTypeAssertions(object);
    let props_range = IdRange{};
    switch (hir.exprKind(skipped)) { .Object r => { props_range = r; } else => return WrittenMember.Unread, }
    let found: WrittenMember = .Absent;
    const start: usize = props_range.start;
    const end: usize = start + props_range.len;
    let i = start;
    while (i < end && i < hir.props.len) : (i += 1) {
        const prop = hir.props[i];
        if (prop.kind == .Spread) return WrittenMember.Unread;
        switch (prop.key) {
            .Computed => return WrittenMember.Unread,
            .Name key => {
                if (key == KNOWN_PROTO) return WrittenMember.Unread;
                if (key == name) {
                    if (prop.kind == .Init) {
                        found = WrittenMember{ Value: prop.value };
                    } else { return WrittenMember.Unread; }
                }
            }
            .Private => {}
        }
    }
    return found;
}
pub fn writesOutOptionsWithoutType(hir: HirFileView, site: ImportSite): bool {
    let call_id: ExprId = NONE_ID;
    switch (site.kind) { .ImportCall c => { call_id = c; } else => return false, }
    let args = IdRange{};
    switch (hir.exprKind(call_id)) { .ImportCall a => { args = a; } else => return false, }
    const options = hir.nthId(args, 1);
    if (options == null) return false;
    return switch (writtenMember(hir, options.?, KNOWN_WITH)) {
        .Unread => false,
        .Absent => true,
        .Value with_expr => switch (writtenMember(hir, with_expr, KNOWN_TYPE)) { .Absent => true, else => false, },
    };
}
pub fn hasUnreadOptions(hir: HirFileView, site: ImportSite): bool { return mayHaveUnreadType(hir, site) && !writesOutOptionsWithoutType(hir, site); }
fn embedAttribute(hir: HirFileView, site: ImportSite): Atom? { if (site.attributes == NONE_ID) return null; return hir.importAttribute(site.attributes, KNOWN_EMBED); }
pub fn mayRequireFilesNoted(site: ImportSiteKind): bool {
    return switch (site) { .Require => true, .ImportMetaRequire => true, else => false, };
}
fn loaderKind(site: ImportSite): CodeImportKind {
    return switch (site.kind) { .ImportEquals => .Require, .Require => .Require, .ImportMetaRequire => .Require, else => .Import, };
}
/// Whether the site loads a file as an ES module and names none of its exports.
fn mayImportModuleForm(hir: HirFileView, site: ImportSiteKind): bool {
    switch (site) {
        .Import imp_id => {
            if (imp_id >= hir.imports.len) return false;
            const imp = hir.imports[imp_id];
            if (imp.has_default) return false;
            const start: usize = imp.named.start;
            const end: usize = start + imp.named.len;
            let i = start;
            while (i < end && i < hir.import_items.len) : (i += 1) { if (!hir.import_items[i].type_only) return false; }
            return true;
        }
        .ExportFrom exp_id => {
            if (exp_id >= hir.export_froms.len) return false;
            const exp = hir.export_froms[exp_id];
            const start: usize = exp.items.start;
            const end: usize = start + exp.items.len;
            let i = start;
            while (i < end && i < hir.import_items.len) : (i += 1) { if (!hir.import_items[i].type_only) return false; }
            return true;
        }
        .ExportStar => return true,
        .ImportCall => return true,
        .ImportByTestRunner => return true,
        else => return false,
    }
}
fn addTarget(context: CodeLoadContext, targets: *List<CodeTarget>, origin: TargetOrigin, file: CodeFile): u32 {
    const host = context.host;
    const resolver = context.resolver;
    let request = resolver.loaderRequest(file.path, origin.kind, origin.type_attribute, origin.embed_attribute);
    request.is_linked_by_bundler = origin.is_linked_by_bundler;
    const has_no_type = origin.type_attribute == null && origin.embed_attribute == null;
    let module_form: HostLoader? = null;
    if (origin.may_import_module_form && has_no_type && file.host_module == null) { module_form = context.loaderOfModuleForm(file.path); }
    const loader = module_form ?? host.loaderOf(request);
    const key = LoadKey{ path: file.path, loader: loader };
    const index: u32 = @intCast(targets.len());
    // `add_re_export_import_record` of the parser drops its type.
    let is_export_stmt = false;
    if (st := origin.statement) is_export_stmt = st == .Export;
    const is_plain_data_export = is_export_stmt && host.isImpliedByExtension(file.path, loader) && !host.loadsAsCode(file.path, loader);
    let has_type_of_shared_kind = origin.may_have_unread_type;
    if (!has_type_of_shared_kind) {
        if (ta := origin.type_attribute) {
            if (!bytesEql(ta, "json") && !is_plain_data_export) { has_type_of_shared_kind = true; }
        }
    }
    let shared_type: SharedTypeSite? = null;
    if (has_type_of_shared_kind) {
        if (st := origin.statement) {
            if (st == .Export) {
                const untyped = resolver.loaderRequest(file.path, origin.kind, null, null);
                const is_code = host.loadsAsCode(file.path, loader) && host.loadsAsCode(file.path, host.loaderOf(untyped));
                shared_type = if (is_code) .CodeExport else .Statement;
            } else { shared_type = .Statement; }
        } else { shared_type = .Call; }
    }
    targets.push(CodeTarget{
        key: key,
        host_module: file.host_module,
        required: if (loader == DEFAULT_LOADER) file.required else null,
        increases_depth: origin.increases_depth,
        has_loader_attribute: origin.type_attribute != null,
        is_linked_by_bundler: origin.is_linked_by_bundler,
        is_loaded_with_importer: origin.statement != null,
        shared_type: shared_type,
        is_name_followed: origin.is_name_followed,
        is_module_of_phase: false,
    });
    return index;
}
pub fn countFilesOf(resolution: SiteResolution): usize {
    switch (resolution) {
        .Constant cr => return if (fileOf(cr) != null) 1 else 0,
        .Computed comp => {
            let n: usize = 0;
            for (cand of candidatesOf(comp)) { if (fileOfCandidate(cand) != null) n += 1; }
            return n;
        }
    }
}
pub fn collectFilesOf(resolution: SiteResolution, out: *List<CodeFile>) {
    switch (resolution) {
        .Constant cr => { if (f := fileOf(cr)) out.push(f); }
        .Computed comp => {
            for (cand of candidatesOf(comp)) { if (f := fileOfCandidate(cand)) out.push(f); }
        }
    }
}
fn fileOf(resolution: CodeResolution): CodeFile? {
    return switch (resolution) { .File f => f, else => null, };
}
fn fileOfCandidate(candidate: ComputedCandidate): CodeFile? {
    return switch (candidate) { .File f => f, .HostModule => null, };
}
fn candidatesOf(resolution: ComputedResolution): []const ComputedCandidate {
    return switch (resolution) { .Candidates data => data.candidates, .All data => data.host_modules, };
}
