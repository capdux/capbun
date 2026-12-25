// Source: bun-v1.5.0 src/sema/program/code_walk.rs | Eco: standalone
//! Concurrent code graph walker, multi-round fixed-point re-analysis, barrel pruning,
//! module sharing, topological ordering, and package depth computation.
pub type Atom = u32; pub type ExprId = u32; pub type StmtId = u32; pub type ImportId = u32; pub type ExportId = u32;
pub type FileId = u32; pub type HostLoader = u16; pub type HostModuleId = u32; pub const NONE_ID: u32 = 0xFFFF_FFFF;
pub const NOT_LOADED: u32 = 0xFFFF_FFFF; pub const DEFAULT_LOADER: HostLoader = 0; pub const KNOWN_DEFAULT: Atom = 1;
pub const READ_BATCH_SIZE: usize = 16; pub const MAX_READY_TEXTS: usize = 256; pub const MAX_PLUGIN_READERS: usize = 64;
pub const MAX_BACKGROUND_READERS: usize = MAX_PLUGIN_READERS; pub const FILES_OF_ONE_SHARE: usize = 1024;
pub const FEWEST_RUNS_OF_FILES: usize = 64;
// Core RAII containers (Safe CP with isolated unsafe allocator blocks)
pub struct ByteBuf {
    ptr: ([*]u8!)? = null, len_val: usize = 0, cap_val: usize = 0,
    static fn fromSlice(s: []const u8): ByteBuf {
        let b = ByteBuf{};
        b.appendSlice(s);
        return b;
    }
    fn ensureCap(*_, need: usize) {
        if (need <= _.cap_val) return;
        const nc = if (_.cap_val == 0) (if (need < 16) 16 else need)
            else if (_.cap_val * 2 > need) _.cap_val * 2 else need;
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
        unsafe { _.ptr.?[_.len_val] = b; }
        _.len_val += 1;
    }
    fn slice(): []const u8 {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        let empty: [0]u8 = undefined;
        return empty[0..0];
    }
    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }
    fn clear(*_) { _.len_val = 0; }
    fn cloneBuf(): ByteBuf { return ByteBuf.fromSlice(_.slice()); }
    ~init() { unsafe { if (p := _.ptr) std.heap.c_allocator.free(p[0.._.cap_val]); } _.ptr = null; _.len_val = 0; _.cap_val = 0; }
}
pub struct List<T> {
    ptr: ([*]T!)? = null, len_val: usize = 0, cap_val: usize = 0,
    static fn withCapacity(cap: usize): List<T> {
        let out = List<T>{};
        if (cap > 0) out.ensureCap(cap);
        return out;
    }
    fn ensureCap(*_, need: usize) {
        if (need <= _.cap_val) return;
        const nc = if (_.cap_val == 0) (if (need < 8) 8 else need)
            else if (_.cap_val * 2 > need) _.cap_val * 2 else need;
        unsafe {
            const mem = if (p := _.ptr)
                std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
            else
                std.heap.c_allocator.alloc(T, nc) catch @panic("OOM");
            _.ptr = mem.ptr;
            _.cap_val = mem.len;
        }
    }
    fn push(*_, val: T) {
        _.ensureCap(_.len_val + 1);
        unsafe { _.ptr.?[_.len_val] = val; }
        _.len_val += 1;
    }
    fn pop(*_): T? {
        if (_.len_val == 0) return null;
        _.len_val -= 1;
        return unsafe { _.ptr.?[_.len_val] };
    }
    fn extendSlice(*_, items: []const T) {
        if (items.len == 0) return;
        _.ensureCap(_.len_val + items.len);
        let i: usize = 0;
        while (i < items.len) : (i += 1) { unsafe { _.ptr.?[_.len_val + i] = items[i]; } }
        _.len_val += items.len;
    }
    fn resizeFill(*_, new_len: usize, fill: T) {
        if (new_len <= _.len_val) { _.len_val = new_len; return; }
        _.ensureCap(new_len);
        let i = _.len_val;
        while (i < new_len) : (i += 1) { unsafe { _.ptr.?[i] = fill; } }
        _.len_val = new_len;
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
    fn get(idx: usize): T? { if (idx >= _.len_val) return null; return unsafe { _.ptr.?[idx] }; }
    fn set(*_, idx: usize, val: T) { if (idx < _.len_val) unsafe { _.ptr.?[idx] = val; } }
    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }
    fn clear(*_) { _.len_val = 0; }
    fn truncate(*_, n: usize) { if (n < _.len_val) _.len_val = n; }
    fn cloneList(): List<T> {
        let out = List<T>.withCapacity(_.len_val);
        out.extendSlice(_.slice());
        return out;
    }
    ~init() { unsafe { if (p := _.ptr) std.heap.c_allocator.free(p[0.._.cap_val]); } _.ptr = null; _.len_val = 0; _.cap_val = 0; }
}
pub struct Deque<T> {
    ptr: ([*]T!)? = null, head: usize = 0, len_val: usize = 0, cap_val: usize = 0,
    fn grow(*_, min_cap: usize) {
        let nc: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
        while (nc < min_cap) nc *= 2;
        unsafe {
            let mem = std.heap.c_allocator.alloc(T, nc) catch @panic("OOM");
            if (old := _.ptr) {
                let i: usize = 0;
                while (i < _.len_val) : (i += 1) { const src_idx = (_.head + i) % _.cap_val; mem[i] = old[src_idx]; }
                std.heap.c_allocator.free(old[0.._.cap_val]);
            }
            _.ptr = mem.ptr;
            _.cap_val = mem.len;
            _.head = 0;
        }
    }
    fn pushBack(*_, val: T) {
        if (_.len_val == _.cap_val) _.grow(_.len_val + 1);
        const idx = (_.head + _.len_val) % _.cap_val;
        unsafe { _.ptr.?[idx] = val; }
        _.len_val += 1;
    }
    fn pushFront(*_, val: T) {
        if (_.len_val == _.cap_val) _.grow(_.len_val + 1);
        _.head = if (_.head == 0) _.cap_val - 1 else _.head - 1;
        unsafe { _.ptr.?[_.head] = val; }
        _.len_val += 1;
    }
    fn popFront(*_): T? {
        if (_.len_val == 0) return null;
        const val = unsafe { _.ptr.?[_.head] };
        _.head = (_.head + 1) % _.cap_val;
        _.len_val -= 1;
        return val;
    }
    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }
    fn clear(*_) { _.head = 0; _.len_val = 0; }
    ~init() {
        unsafe { if (p := _.ptr) std.heap.c_allocator.free(p[0.._.cap_val]); }
        _.ptr = null;
        _.head = 0;
        _.len_val = 0;
        _.cap_val = 0;
    }
}
// Byte & sorting helpers
fn bytesEql(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) { if (a[i] != b[i]) return false; }
    return true;
}
fn asciiLowerByte(b: u8): u8 { if (b >= 'A' && b <= 'Z') return b + 32; return b; }
fn bytesEqlInsensitive(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) { if (asciiLowerByte(a[i]) != asciiLowerByte(b[i])) return false; }
    return true;
}
fn bytesContains(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0) return true;
    if (haystack.len < needle.len) return false;
    let i: usize = 0;
    const limit = haystack.len - needle.len;
    while (i <= limit) : (i += 1) { if (bytesEql(haystack[i..(i + needle.len)], needle)) return true; }
    return false;
}
fn bytesHasPrefix(s: []const u8, prefix: []const u8): bool {
    if (s.len < prefix.len) return false;
    return bytesEql(s[0..prefix.len], prefix);
}
fn bytesHasSuffix(s: []const u8, suffix: []const u8): bool {
    if (s.len < suffix.len) return false;
    return bytesEql(s[(s.len - suffix.len)..s.len], suffix);
}
fn lastIndexOfChar(s: []const u8, ch: u8): usize? {
    let i = s.len;
    while (i > 0) { i -= 1; if (s[i] == ch) return i; }
    return null;
}
fn parseUsizeAscii(s: []const u8): usize? {
    if (s.len == 0) return null;
    let acc: usize = 0;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (c < '0' || c > '9') return null;
        const d: usize = c - '0';
        if (acc > (std.math.maxInt(usize) - d) / 10) return null;
        acc = acc * 10 + d;
    }
    return acc;
}
fn isDeclarationFileName(path: []const u8): bool {
    return bytesHasSuffix(path, ".d.ts")
        || bytesHasSuffix(path, ".d.mts")
        || bytesHasSuffix(path, ".d.cts");
}
fn basenameOf(path: []const u8): []const u8 {
    if (idx := lastIndexOfChar(path, '/')) { return path[(idx + 1)..path.len]; }
    if (idx := lastIndexOfChar(path, '\\')) { return path[(idx + 1)..path.len]; }
    return path;
}
pub fn folderOf(path: []const u8): []const u8 {
    if (idx := lastIndexOfChar(path, '/')) { return path[0..idx]; }
    return path[0..0];
}
/// `import paths from "./paths.mjs"` asks for a member of the default export
/// as `import * as paths` does for one of the file.
pub fn isExportRequested(members: []const u8, asked: []const u8): bool {
    if (bytesEql(members, asked)) return true;
    const prefix = "default\x00";
    if (bytesHasPrefix(members, prefix)) { return bytesEql(members[prefix.len..members.len], asked); }
    return false;
}
fn sortAndDedupU32(list: *List<u32>) {
    const n = list.len();
    if (n <= 1) return;
    let s = list.sliceMut();
    // Insertion/shell sort (stable, zero-alloc, fast for small-to-medium lists)
    let gap: usize = n / 2;
    while (gap > 0) : (gap /= 2) {
        let i: usize = gap;
        while (i < n) : (i += 1) {
            const tmp = s[i];
            let j = i;
            while (j >= gap && s[j - gap] > tmp) : (j -= gap) { s[j] = s[j - gap]; }
            s[j] = tmp;
        }
    }
    let write: usize = 1;
    let read: usize = 1;
    while (read < n) : (read += 1) { if (s[read] != s[write - 1]) { s[write] = s[read]; write += 1; } }
    list.truncate(write);
}
fn sortAndDedupU32Pairs(list: *List<U32Pair>) {
    const n = list.len();
    if (n <= 1) return;
    let s = list.sliceMut();
    let gap: usize = n / 2;
    while (gap > 0) : (gap /= 2) {
        let i: usize = gap;
        while (i < n) : (i += 1) {
            const tmp = s[i];
            let j = i;
            while (j >= gap && (s[j - gap].a > tmp.a || (s[j - gap].a == tmp.a && s[j - gap].b > tmp.b))) : (j -= gap) {
                s[j] = s[j - gap];
            }
            s[j] = tmp;
        }
    }
    let write: usize = 1;
    let read: usize = 1;
    while (read < n) : (read += 1) {
        if (s[read].a != s[write - 1].a || s[read].b != s[write - 1].b) { s[write] = s[read]; write += 1; }
    }
    list.truncate(write);
}
fn containsU32(slice: []const u32, needle: u32): bool {
    for (v of slice) { if (v == needle) return true; }
    return false;
}
fn containsAtomPair(slice: []const AtomPair, a: Atom, b: Atom): bool {
    for (p of slice) { if (p.a == a && p.b == b) return true; }
    return false;
}
fn containsAtomFirst(slice: []const AtomPair, a: Atom): bool {
    for (p of slice) { if (p.a == a) return true; }
    return false;
}
// Domain enums & lightweight value types
pub enum CaseSensitivity: u8 { Sensitive, Insensitive }
pub enum FileRole: u8 { TypesOnly, Code, Asset, Json }
pub enum ModuleFormat: u8 { Unknown, Esm, CommonJs }
pub enum DeclaredModuleType: u8 { Unknown, CommonJs, Module }
pub enum AnalyzedAgainFrom: u8 { Folding, ImportScan }
pub enum StoredByMocks: u8 { Nothing, EveryExport }
pub enum SharedTypeSite: u8 { Statement, CodeExport, Call }
pub enum RequireOrigin: u8 { Made, OfFile }
pub enum OtherValues: u8 { None, Falsy, Any }
pub enum JsxMode: u8 { None, Classic, Automatic }
pub enum LoadSteps: u8 {
    Read, Process, ReadAndProcess,
    fn reads(): bool {
        return switch (_) { .Read => true, .ReadAndProcess => true, .Process => false, };
    }
    fn processes(): bool {
        return switch (_) { .Process => true, .ReadAndProcess => true, .Read => false, };
    }
}
/// What has happened to a file that is added.
pub enum Revision: u8 {
    Analyzed,
    /// Only `finishCodeFile` has run.
    Finished,
}
pub enum Progress: u8 {
    Running,
    /// Nothing is left to do in this round.
    Drained,
    /// No round follows.
    Finished,
}
pub enum LoadedBy: u8 {
    Require, ImportAlone, Both,
    fn isImportAlone(): bool { return _ == .ImportAlone; }
}
pub struct U32Pair { a: u32 = 0, b: u32 = 0 }
pub struct AtomPair { a: Atom = 0, b: Atom = 0 }
pub struct PathBoolPair { path: []const u8 = "", flag: bool = false }
pub struct StackFrame { index: u32 = 0, next: usize = 0 }
pub struct DepthQueueItem { index: u32 = 0, depth: u32 = 0 }
pub struct LoadKey {
    path: []const u8 = "", loader: HostLoader = DEFAULT_LOADER,
    fn eql(other: LoadKey, cs: CaseSensitivity): bool {
        if (_.loader != other.loader) return false;
        return switch (cs) {
            .Sensitive => bytesEql(_.path, other.path),
            .Insensitive => bytesEqlInsensitive(_.path, other.path),
        };
    }
}
pub fn isSamePath(a: []const u8, b: []const u8, cs: CaseSensitivity): bool {
    return switch (cs) { .Sensitive => bytesEql(a, b), .Insensitive => bytesEqlInsensitive(a, b), };
}
pub struct CodeTarget {
    key: LoadKey = LoadKey{}, host_module: HostModuleId? = null, has_loader_attribute: bool = false,
    is_linked_by_bundler: bool = false, increases_depth: bool = false, is_loaded_with_importer: bool = false,
    is_name_followed: bool = false, shared_type: SharedTypeSite? = null, required: ([]const u8)? = null,
}
pub struct ExportedRequire {
    export_name: Atom = 0, path: Atom? = null, origin: RequireOrigin = .OfFile, other_values: OtherValues = .Any,
}
pub struct ImportedRequire {
    specifier: Atom = 0, export_name: Atom = 0, path: Atom = 0, origin: RequireOrigin = .OfFile,
    other_values: OtherValues = .Any,
    fn eql(other: ImportedRequire): bool {
        return _.specifier == other.specifier
            && _.export_name == other.export_name
            && _.path == other.path
            && _.origin == other.origin
            && _.other_values == other.other_values;
    }
}
pub struct ImportedConstant { specifier: Atom = 0, export_name: Atom = 0, value_hash: u64 = 0, }
pub struct TextOfDataFile {
    specifier: Atom = 0, path: Atom = 0, text: Atom = 0,
    fn eql(other: TextOfDataFile): bool {
        return _.specifier == other.specifier
            && _.path == other.path
            && _.text == other.text;
    }
}
pub struct ExportedFileChanger {
    export_name: Atom = 0, place: u32 = 0, reaches_below: bool = false, start: Atom = 0, end: Atom = 0,
    starts_at_own_directory: bool = false,
}
pub struct ImportedFileChanger {
    specifier: Atom = 0, export_name: Atom = 0, place: u32 = 0, reaches_below: bool = false, start: Atom = 0, end: Atom = 0,
    starts_at_own_directory: bool = false,
    fn eql(other: ImportedFileChanger): bool {
        return _.specifier == other.specifier
            && _.export_name == other.export_name
            && _.place == other.place
            && _.reaches_below == other.reaches_below
            && _.start == other.start
            && _.end == other.end
            && _.starts_at_own_directory == other.starts_at_own_directory;
    }
}
pub struct TextOfOtherFile {
    specifier: Atom = 0, export_name: Atom = 0, text: Atom = 0, starts_at_own_directory: bool = false,
    fn eql(other: TextOfOtherFile): bool {
        return _.specifier == other.specifier
            && _.export_name == other.export_name
            && _.text == other.text
            && _.starts_at_own_directory == other.starts_at_own_directory;
    }
}
pub struct ExportedPathInfo { members: Atom = 0, path: Atom = 0, }
pub struct ExportedTextInfo { export_name: Atom = 0, text: Atom = 0, starts_at_own_directory: bool = false, }
pub union(enum) ImportSiteKind {
    Import: ImportId, ExportFrom: StmtId, ExportStar: StmtId, RequireResolve: ExprId, ImportMetaResolve: ExprId, Other,
}
pub union(enum) ImportSpecifier {
    Constant: Atom, Unknown,
    fn isUnknown(): bool {
        return switch (_) { .Unknown => true, else => false, };
    }
}
pub struct ImportSite { kind: ImportSiteKind = .Other, specifier: ImportSpecifier = .Unknown, }
pub struct ResolutionTarget { path: []const u8 = "", loader: HostLoader = DEFAULT_LOADER, }
pub struct ResolutionEntry { targets_start: usize = 0, targets_len: usize = 0, }
pub struct DataProp { name: Atom = 0, val_idx: u32 = NONE_ID, }
pub union(enum) DataValue { Null, Bool: bool, Number: f64, String: Atom, Object: []const DataProp, Array: []const u32, }
pub struct DataPool {
    values: List<DataValue> = List<DataValue>{},
    fn get(idx: u32): DataValue? { if (idx == NONE_ID || idx >= _.values.len()) return null; return _.values.get(idx); }
    ~init() { _.values.~init(); }
}
pub struct HostValueEntry { expr: ExprId = NONE_ID, data_root: u32 = NONE_ID, }
pub struct ImportDeclInfo { named: []const Atom = [], has_namespace: bool = false, has_default: bool = false, }
pub struct ExportFromInfo { locals: []const Atom = [], }
pub struct ExportStarInfo { has_alias: bool = false, }
pub struct ParsedHir {
    expr_count: usize = 0, imports: []const ImportDeclInfo = [], export_froms: []const ExportFromInfo = [],
    export_stars: []const ExportStarInfo = [], role: FileRole = .Code,
}
pub struct BoundInfo { specifier_count: usize = 0, }
pub struct ParseResult { hir: ParsedHir = ParsedHir{}, bound: BoundInfo = BoundInfo{}, }
pub struct ModuleFormats {
    for_unknown: ModuleFormat = .Unknown,
    for_commonjs: ModuleFormat = .CommonJs,
    for_module: ModuleFormat = .Esm,
    fn get(declared: DeclaredModuleType): ModuleFormat {
        return switch (declared) { .Unknown => _.for_unknown, .CommonJs => _.for_commonjs, .Module => _.for_module, };
    }
}
pub struct FileAnalysis {
    import_sites: []const ImportSite = [], data_file_queries: []const AtomPair = [],
    other_file_queries: []const AtomPair = [], own_path_queries: []const AtomPair = [],
    own_export_queries: []const Atom = [], exported_file_changers: []const ExportedFileChanger = [],
    asks_for_main_module: bool = false, is_finished_later: bool = false, module_format: ModuleFormat = .Unknown,
    module_formats: ModuleFormats = ModuleFormats{}, decisions_tag: u32 = 0,
}
pub struct TranspileSettings { id: u32 = 0, jsx_mode: JsxMode = .None, }
pub struct EnclosingPackage { directory: []const u8 = "", name: []const u8 = "", version: []const u8 = "", }
pub struct ListedSideEffects { directory: []const u8 = "", entries: []const []const u8 = [], }
pub union(enum) DeclaredSideEffects { Unspecified, None, Listed: ListedSideEffects, }
pub struct AnalyzedCode {
    analysis: FileAnalysis = FileAnalysis{}, declared_module_type: DeclaredModuleType = .Unknown,
    import_meta_main: bool? = null, host_values: []const HostValueEntry = [], jsx_mode: JsxMode = .None,
    settings: TranspileSettings = TranspileSettings{}, package: EnclosingPackage? = null,
    side_effects: DeclaredSideEffects = .Unspecified,
}
pub struct BarrelRequest { target_idx: usize = 0, specifier: Atom = 0, is_waiting: bool = false, }
pub struct CodeFileData {
    analyzed: AnalyzedCode = AnalyzedCode{}, targets: List<CodeTarget> = List<CodeTarget>{},
    resolutions: List<ResolutionEntry> = List<ResolutionEntry>{},
    resolution_targets: List<ResolutionTarget> = List<ResolutionTarget>{},
    requests: List<BarrelRequest> = List<BarrelRequest>{},
    exported_requires: List<ExportedRequire> = List<ExportedRequire>{},
    ~init() {
        _.targets.~init(); _.resolutions.~init(); _.resolution_targets.~init(); _.requests.~init();
        _.exported_requires.~init();
    }
}
pub struct HostOpaquePayload { tag: u32 = 0, ptr: (*!)? = null, unreadable_text: bool = false, }
pub struct ParsedCodeFile {
    parse: ParseResult = ParseResult{}, code: CodeFileData = CodeFileData{}, payload: HostOpaquePayload? = null,
    data_pool: DataPool = DataPool{},
    ~init() { _.code.~init(); _.data_pool.~init(); }
}
pub struct CodeAnswer { site_idx: u32 = 0, target_file: FileId? = null, is_implied: bool = false, }
pub struct CodeAnswerPair {
    written: List<CodeAnswer> = List<CodeAnswer>{}, implied: List<CodeAnswer> = List<CodeAnswer>{},
    initialized: bool = false,
    ~init() { _.written.~init(); _.implied.~init(); }
}
pub struct LoadedTypes { key: LoadKey = LoadKey{}, predicted_count: usize = 0, }
pub struct FinalCodeFile { key: LoadKey = LoadKey{}, role: FileRole = .Code, }
pub struct CodeEntry {
    key: LoadKey = LoadKey{}, host_module: HostModuleId? = null, role: FileRole = .TypesOnly,
    package_depth: u32 = std.math.maxInt(u32), targets: List<u32> = List<u32>{},
    predicted_type_files: List<PathBoolPair> = List<PathBoolPair>{}, jsdoc_imports: List<u32> = List<u32>{},
    loaded: LoadedTypes? = null, code: FinalCodeFile? = null, payload: HostOpaquePayload? = null,
    settings: TranspileSettings? = null, package: EnclosingPackage? = null, side_effects: DeclaredSideEffects = .Unspecified,
    file_idx: u32? = null,
    ~init() { _.targets.~init(); _.predicted_type_files.~init(); _.jsdoc_imports.~init(); }
}
pub struct EntryUpdate {
    key: LoadKey = LoadKey{}, role: FileRole = .TypesOnly, predicted_type_files: List<PathBoolPair> = List<PathBoolPair>{},
    payload: HostOpaquePayload? = null, settings: TranspileSettings? = null, package: EnclosingPackage? = null,
    side_effects: DeclaredSideEffects = .Unspecified,
    ~init() { _.predicted_type_files.~init(); }
}
pub struct NamedEntryLoad {
    path: []const u8 = "", may_be_left_out_flag: bool = false, has_load: bool = false,
    fn mayBeLeftOut(): bool { return _.has_load && _.may_be_left_out_flag; }
}
pub struct FoundEntryPoints {
    paths: List<[]const u8> = List<[]const u8>{}, dropped: List<[]const u8> = List<[]const u8>{},
    named_by: List<NamedEntryLoad> = List<NamedEntryLoad>{}, is_more_named: bool = false,
    ~init() { _.paths.~init(); _.dropped.~init(); _.named_by.~init(); }
}
pub struct ChosenImport { position: u32 = 0, path: []const u8 = "", }
pub union(enum) CodeRead { Text: ByteBuf, Deferred, }
pub struct DeferredReadEntry {
    path: []const u8 = "", text: ByteBuf = ByteBuf{},
    ~init() { _.text.~init(); }
}
pub struct FileInputs {
    declared_module_type: DeclaredModuleType = .Unknown, import_meta_main: bool? = null, is_library: bool = false,
    host_values: []const HostValueEntry = [], jsx: JsxMode = .None, own_name: []const u8 = "",
}
// Interner (standalone atom table)
pub struct Interner {
    entries: List<ByteBuf> = List<ByteBuf>{},
    fn intern(*_, raw: []const u8): Atom {
        const s = _.entries.slice();
        let i: usize = 0;
        while (i < s.len) : (i += 1) { if (bytesEql(s[i].slice(), raw)) return @as(Atom, @intCast(i + 1)); }
        _.entries.push(ByteBuf.fromSlice(raw));
        return @as(Atom, @intCast(_.entries.len()));
    }
    fn bytes(atom: Atom): []const u8 {
        if (atom == 0) return "";
        const idx: usize = atom - 1;
        const s = _.entries.slice();
        if (idx >= s.len) return "";
        return s[idx].slice();
    }
    ~init() { let s = _.entries.sliceMut(); let i: usize = 0; while (i < s.len) : (i += 1) s[i].~init(); _.entries.~init(); }
}
// BarrelRequests & NamesLookedUp helpers
pub struct WaitingBarrelEntry {
    file: u32 = 0, waiting_targets: List<usize> = List<usize>{},
    ~init() { _.waiting_targets.~init(); }
}
pub struct BarrelRequests {
    waiting: List<WaitingBarrelEntry> = List<WaitingBarrelEntry>{},
    fn forgetParsedFile(*_, index: u32) {
        let s = _.waiting.sliceMut();
        let i: usize = 0;
        while (i < s.len) : (i += 1) { if (s[i].file == index) s[i].waiting_targets.clear(); }
    }
    fn forgetFoldedFile(*_, index: u32) { _.forgetParsedFile(index); }
    fn recordWaiting(*_, file: u32, target_idx: usize) {
        let s = _.waiting.sliceMut();
        let i: usize = 0;
        while (i < s.len) : (i += 1) { if (s[i].file == file) { s[i].waiting_targets.push(target_idx); return; } }
        let entry = WaitingBarrelEntry{ file: file };
        entry.waiting_targets.push(target_idx);
        _.waiting.push(move entry);
    }
    ~init() { let s = _.waiting.sliceMut(); let i: usize = 0; while (i < s.len) : (i += 1) s[i].~init(); _.waiting.~init(); }
}
pub struct NamesLookedUp {
    mocks_any_file_flag: bool = false, noted_files: List<u32> = List<u32>{},
    fn mocksAnyFile(): bool { return _.mocks_any_file_flag; }
    fn noteParsedFile(*_, index: u32, parsed: *const ParsedCodeFile) { * = parsed; _.noted_files.push(index); }
    ~init() { _.noted_files.~init(); }
}
// WalkedFile, FileToRevisit, CopiedLoadInputs, PluginReadTimes, WalkState
pub struct LoadInputsView {
    stored_by_mocks: StoredByMocks = .Nothing, is_only_imported: bool = false,
    imported_requires: []const ImportedRequire = [], imported_constants: []const ImportedConstant = [],
    texts_of_data_files: []const TextOfDataFile = [], imported_file_changers: []const ImportedFileChanger = [],
    texts_of_other_files: []const TextOfOtherFile = [], exports_that_others_touch: []const Atom = [],
}
pub struct CopiedLoadInputs {
    stored_by_mocks: StoredByMocks = .Nothing, is_only_imported: bool = false,
    imported_requires: List<ImportedRequire> = List<ImportedRequire>{},
    imported_constants: List<ImportedConstant> = List<ImportedConstant>{},
    texts_of_data_files: List<TextOfDataFile> = List<TextOfDataFile>{},
    imported_file_changers: List<ImportedFileChanger> = List<ImportedFileChanger>{},
    texts_of_other_files: List<TextOfOtherFile> = List<TextOfOtherFile>{},
    exports_that_others_touch: List<Atom> = List<Atom>{},
    fn asLoadInputs(): LoadInputsView {
        return LoadInputsView{
            stored_by_mocks: _.stored_by_mocks, is_only_imported: _.is_only_imported,
            imported_requires: _.imported_requires.slice(), imported_constants: _.imported_constants.slice(),
            texts_of_data_files: _.texts_of_data_files.slice(), imported_file_changers: _.imported_file_changers.slice(),
            texts_of_other_files: _.texts_of_other_files.slice(),
            exports_that_others_touch: _.exports_that_others_touch.slice(),
        };
    }
    ~init() {
        _.imported_requires.~init(); _.imported_constants.~init(); _.texts_of_data_files.~init();
        _.imported_file_changers.~init(); _.texts_of_other_files.~init(); _.exports_that_others_touch.~init();
    }
}
pub struct WalkedFile {
    target: CodeTarget = CodeTarget{}, parsed: (*ParsedCodeFile!)? = null, targets: List<u32> = List<u32>{},
    stored_by_mocks: StoredByMocks = .Nothing, loaded_by: LoadedBy = .Require,
    imported_requires: List<ImportedRequire> = List<ImportedRequire>{},
    imported_constants: List<ImportedConstant> = List<ImportedConstant>{},
    texts_of_data_files: List<TextOfDataFile> = List<TextOfDataFile>{},
    imported_file_changers: List<ImportedFileChanger> = List<ImportedFileChanger>{},
    texts_of_other_files: List<TextOfOtherFile> = List<TextOfOtherFile>{},
    exports_that_others_touch: List<Atom> = List<Atom>{}, reaches_modules_unnamed: bool? = null,
    foldings_with_constants: u32 = 0, version: u32 = 0, depth: u32 = 0,
    fn codeTargets(): []const CodeTarget {
        if (p := _.parsed) { return unsafe { p.code.targets.slice() }; }
        let empty: [0]CodeTarget = undefined;
        return empty[0..0];
    }
    fn copyLoadInputs(): CopiedLoadInputs {
        return CopiedLoadInputs{
            stored_by_mocks: _.stored_by_mocks, is_only_imported: _.loaded_by.isImportAlone(),
            imported_requires: _.imported_requires.cloneList(), imported_constants: _.imported_constants.cloneList(),
            texts_of_data_files: _.texts_of_data_files.cloneList(),
            imported_file_changers: _.imported_file_changers.cloneList(),
            texts_of_other_files: _.texts_of_other_files.cloneList(),
            exports_that_others_touch: _.exports_that_others_touch.cloneList(),
        };
    }
    fn freeParsed(*_) {
        if (p := _.parsed) {
            unsafe { p.~init(); std.heap.c_allocator.destroy(p); }
            _.parsed = null;
        }
    }
    ~init() {
        _.freeParsed();
        _.targets.~init(); _.imported_requires.~init(); _.imported_constants.~init(); _.texts_of_data_files.~init();
        _.imported_file_changers.~init(); _.texts_of_other_files.~init(); _.exports_that_others_touch.~init();
    }
}
fn allocParsedFile(move val: ParsedCodeFile): *ParsedCodeFile! {
    unsafe { const ptr = std.heap.c_allocator.create(ParsedCodeFile) catch @panic("OOM"); ptr.* = val; return ptr; }
}
pub struct FileToRevisit {
    index: u32 = 0, loaded: (*ParsedCodeFile!)? = null, analyzed_again_from: AnalyzedAgainFrom? = null,
}
pub struct PluginReadTimes {
    has_queued: bool = false, first_queued_ns: u64 = 0, last_queued_ns: u64 = 0, underway: usize = 0,
    last_answer_ns: u64 = 0, without_files_ns: u64 = 0, waited_ns: u64 = 0,
    fn noteQueued(*_, now_ns: u64) {
        if (_.underway == 0 && _.has_queued) {
            if (now_ns > _.last_answer_ns) { _.without_files_ns += now_ns - _.last_answer_ns; }
        }
        _.underway += 1;
        if (!_.has_queued) { _.first_queued_ns = now_ns; _.has_queued = true; }
        _.last_queued_ns = now_ns;
    }
    fn noteAnswered(*_, asked_ns: u64, now_ns: u64) {
        if (_.underway > 0) _.underway -= 1;
        _.last_answer_ns = now_ns;
        if (now_ns > asked_ns) { _.waited_ns += now_ns - asked_ns; }
    }
}
pub struct ExporterImporters {
    exporter: u32 = 0, importers: List<u32> = List<u32>{},
    ~init() { _.importers.~init(); }
}
pub struct ImportersOfRequires {
    has_scanned_again: bool = false, scanned_again: List<u32> = List<u32>{}, has_by_exporter: bool = false,
    by_exporter: List<ExporterImporters> = List<ExporterImporters>{},
    fn clearAll(*_) {
        _.has_scanned_again = false;
        _.scanned_again.clear();
        _.has_by_exporter = false;
        let s = _.by_exporter.sliceMut();
        let i: usize = 0;
        while (i < s.len) : (i += 1) s[i].~init();
        _.by_exporter.clear();
    }
    fn addImporter(*_, exporter: u32, importer: u32) {
        let s = _.by_exporter.sliceMut();
        let i: usize = 0;
        while (i < s.len) : (i += 1) { if (s[i].exporter == exporter) { s[i].importers.push(importer); return; } }
        let entry = ExporterImporters{ exporter: exporter };
        entry.importers.push(importer);
        _.by_exporter.push(move entry);
    }
    fn getImporters(exporter: u32): []const u32 {
        const s = _.by_exporter.slice();
        let i: usize = 0;
        while (i < s.len) : (i += 1) { if (s[i].exporter == exporter) return s[i].importers.slice(); }
        let empty: [0]u32 = undefined;
        return empty[0..0];
    }
    ~init() { _.clearAll(); _.scanned_again.~init(); _.by_exporter.~init(); }
}
pub struct KeyIndexEntry { key: LoadKey = LoadKey{}, index: u32 = 0, }
pub struct ReadyTextEntry {
    index: u32 = 0, text: ByteBuf = ByteBuf{},
    ~init() { _.text.~init(); }
}
pub struct LongestLoadInfo { took_ns: u64 = 0, began_ns: u64 = 0, bytes: usize = 0, }
pub struct DepthRange { first: u32 = 0, deepest: u32 = 0, }
pub struct WalkState {
    files: List<WalkedFile> = List<WalkedFile>{}, index_of: List<KeyIndexEntry> = List<KeyIndexEntry>{},
    found: List<u32> = List<u32>{}, own_to_read: Deque<u32> = Deque<u32>{}, to_read: Deque<u32> = Deque<u32>{},
    to_read_by_plugin: Deque<u32> = Deque<u32>{}, plugin_readers: usize = 0, idle_plugin_readers: usize = 0,
    pending_assets: List<u32> = List<u32>{}, background_reads_disabled: bool = false, early_loaders: usize = 0,
    asleep: usize = 0, has_plugin_reader: bool = false, progress: Progress = .Running,
    ready: Deque<ReadyTextEntry> = Deque<ReadyTextEntry>{}, deferred: List<u32> = List<u32>{}, in_progress: usize = 0,
    to_revisit: List<FileToRevisit> = List<FileToRevisit>{}, barrels: BarrelRequests = BarrelRequests{},
    has_exported_requires: bool = false, importers_of_requires: ImportersOfRequires = ImportersOfRequires{},
    has_exported_file_changers: bool = false, names_looked_up: NamesLookedUp = NamesLookedUp{},
    unfinished: List<u32> = List<u32>{}, askers_of_data_files: List<u32> = List<u32>{},
    askers_of_other_files: List<u32> = List<u32>{}, askers_of_own_exports: List<u32> = List<u32>{},
    askers_for_main_module: List<u32> = List<u32>{}, files_read_by_plugins: usize = 0, time_loading_ns: u64 = 0,
    longest_load: LongestLoadInfo = LongestLoadInfo{}, time_asleep_ns: u64 = 0, last_read_ns: u64 = 0,
    plugin_reads: PluginReadTimes = PluginReadTimes{}, found_by_time: List<u32> = List<u32>{}, deepest: u32 = 0,
    depths_read_by_plugins: DepthRange? = null,
    /// Files with what they loaded before they were analyzed again, if the host `notesUnreachedFiles()`.
    track_targets_before: bool = false, targets_before: List<U32Pair> = List<U32Pair>{},
    /// As `CodeHost::noteValueSource()` gets them.
    track_value_sources: bool = false, value_sources: List<U32Pair> = List<U32Pair>{},
    fn lookupIndex(key: LoadKey, cs: CaseSensitivity): u32? {
        const s = _.index_of.slice();
        let i: usize = 0;
        while (i < s.len) : (i += 1) { if (s[i].key.eql(key, cs)) return s[i].index; }
        return null;
    }
    fn insertIndex(*_, key: LoadKey, index: u32, cs: CaseSensitivity) {
        let s = _.index_of.sliceMut();
        let i: usize = 0;
        while (i < s.len) : (i += 1) { if (s[i].key.eql(key, cs)) { s[i].index = index; return; } }
        _.index_of.push(KeyIndexEntry{ key: key, index: index });
    }
    fn hasIdleThreads(): bool {
        const waiting = _.own_to_read.len() + _.to_read.len() + _.ready.len();
        return waiting <= _.asleep && _.in_progress > 0;
    }
    fn hasFilesToRead(): bool { return !_.own_to_read.isEmpty() || !_.to_read.isEmpty(); }
    fn takeFilesToRead(*_): List<u32> {
        let out = List<u32>.withCapacity(READ_BATCH_SIZE);
        let taken: usize = 0;
        if (!_.own_to_read.isEmpty()) {
            while (taken < READ_BATCH_SIZE) : (taken += 1) {
                if (idx := _.own_to_read.popFront()) {
                    out.push(idx);
                } else { break; }
            }
        } else {
            while (taken < READ_BATCH_SIZE) : (taken += 1) {
                if (idx := _.to_read.popFront()) {
                    out.push(idx);
                } else { break; }
            }
        }
        return out;
    }
    ~init() {
        let fs = _.files.sliceMut();
        let i: usize = 0;
        while (i < fs.len) : (i += 1) fs[i].~init();
        _.files.~init(); _.index_of.~init(); _.found.~init(); _.own_to_read.~init(); _.to_read.~init();
        _.to_read_by_plugin.~init(); _.pending_assets.~init();
        while (item := _.ready.popFront()) { let mut_item = item; mut_item.~init(); }
        _.ready.~init(); _.deferred.~init();
        const rev = _.to_revisit.slice();
        let r: usize = 0;
        while (r < rev.len) : (r += 1) {
            if (p := rev[r].loaded) { unsafe { p.~init(); std.heap.c_allocator.destroy(p); } }
        }
        _.to_revisit.~init(); _.barrels.~init(); _.importers_of_requires.~init(); _.names_looked_up.~init();
        _.unfinished.~init(); _.askers_of_data_files.~init(); _.askers_of_other_files.~init();
        _.askers_of_own_exports.~init(); _.askers_for_main_module.~init(); _.found_by_time.~init(); _.targets_before.~init();
        _.value_sources.~init();
    }
}
// Host / Resolver / Context hooks (Eco: standalone abstraction)
pub struct CodeInputsFlags {
    mocks_any_file: bool = false, follows_paths_to_functions_of_other_files: bool = false, builds_executable: bool = false,
    fold_flags: u32 = 0,
}
pub struct CodeHostHooks {
    ctx: (*!)? = null, notes_unreached_files_flag: bool = false, follows_imports_on_request_flag: bool = false,
    may_any_file_become_main_module_flag: bool = false, may_start_workers_flag: bool = false,
    reads_in_background_after_load_flag: bool = false, threads_count: usize = 1, has_io_pool: bool = false,
    loader_of_code_in_place_fn: (*const fn((*!)?, []const u8): HostLoader?)? = null,
    has_script_kind_fn: (*const fn((*!)?, []const u8): bool)? = null,
    is_read_by_plugin_fn: (*const fn((*!)?, []const u8): bool)? = null,
    can_read_in_background_fn: (*const fn((*!)?, []const u8, HostLoader): bool)? = null,
    start_background_reads_fn: (*const fn((*!)?, []const []const u8): bool)? = null,
    read_code_fn: (*const fn((*!)?, []const u8): CodeRead)? = null,
    finish_deferred_reads_fn: (*const fn((*!)?, *List<DeferredReadEntry>))? = null,
    choose_imports_fn: (*const fn((*!)?, []const u32, *List<ChosenImport>))? = null,
    note_unreached_file_fn: (*const fn((*!)?, []const u8, HostOpaquePayload?, []const []const u8, []const []const u8))? = null,
    note_value_source_fn: (*const fn((*!)?, []const u8, []const u8))? = null,
    loads_as_code_fn: (*const fn((*!)?, []const u8, HostLoader): bool)? = null,
    is_evaluated_text_fn: (*const fn((*!)?, []const u8): bool)? = null,
    load_code_file_fn: (*const fn((*!)?, CodeTarget, []const u8, *const LoadInputsView): ParsedCodeFile)? = null,
    finish_code_file_fn: (*const fn((*!)?, CodeTarget, *ParsedCodeFile): bool)? = null,
    analyze_again_fn: (*const fn((*!)?, CodeTarget, *ParsedCodeFile, *const LoadInputsView, AnalyzedAgainFrom): bool)? = null,
    find_entry_points_fn: (*const fn((*!)?, *const WalkedCode): FoundEntryPoints)? = null,
    import_meta_main_fn: (*const fn((*!)?, LoadKey): bool?)? = null,
    find_exported_paths_fn: (*const fn((*!)?, *const ParsedHir, *const BoundInfo, *const FileInputs, *List<ExportedPathInfo>))? = null,
    find_texts_of_exports_fn: (*const fn((*!)?, *const ParsedHir, *const BoundInfo, *const FileInputs, *List<ExportedTextInfo>))? = null,
    touches_export_fn: (*const fn((*!)?, *const ParsedHir, *const BoundInfo, ImportSiteKind, Atom): bool)? = null,
    reaches_modules_unnamed_fn: (*const fn((*!)?, *const ParsedHir, *const BoundInfo): bool)? = null,
    is_module_that_reaches_modules_fn: (*const fn((*!)?, []const u8): bool)? = null,
    fn notesUnreachedFiles(): bool { return _.notes_unreached_files_flag; }
    fn followsImportsOnRequest(): bool { return _.follows_imports_on_request_flag; }
    fn mayAnyFileBecomeMainModule(): bool { return _.may_any_file_become_main_module_flag; }
    fn mayStartWorkers(): bool { return _.may_start_workers_flag; }
    fn readsInBackgroundAfterLoad(): bool { return _.reads_in_background_after_load_flag; }
    fn threads(): usize { return if (_.threads_count == 0) 1 else _.threads_count; }
    fn loaderOfCodeInPlaceOfTypedFile(path: []const u8): HostLoader? {
        if (f := _.loader_of_code_in_place_fn) return f(_.ctx, path);
        return null;
    }
    fn hasScriptKind(path: []const u8): bool { if (f := _.has_script_kind_fn) return f(_.ctx, path); return false; }
    fn isReadByPlugin(path: []const u8): bool { if (f := _.is_read_by_plugin_fn) return f(_.ctx, path); return false; }
    fn canReadInBackground(path: []const u8, loader: HostLoader): bool {
        if (f := _.can_read_in_background_fn) return f(_.ctx, path, loader);
        return false;
    }
    fn startBackgroundReads(paths: []const []const u8): bool {
        if (f := _.start_background_reads_fn) return f(_.ctx, paths);
        return false;
    }
    fn readCode(path: []const u8): CodeRead {
        if (f := _.read_code_fn) return f(_.ctx, path);
        return CodeRead{ Text: ByteBuf{} };
    }
    fn loadsAsCode(path: []const u8, loader: HostLoader): bool {
        if (f := _.loads_as_code_fn) return f(_.ctx, path, loader);
        return loader == DEFAULT_LOADER;
    }
    fn isEvaluatedText(path: []const u8): bool { if (f := _.is_evaluated_text_fn) return f(_.ctx, path); return false; }
    fn standsForTextThatCannotBeRead(payload: HostOpaquePayload): bool { return payload.unreadable_text; }
    fn noteValueSource(user: []const u8, source: []const u8) { if (f := _.note_value_source_fn) f(_.ctx, user, source); }
    fn noteUnreachedFile(path: []const u8, payload: HostOpaquePayload?, loads: []const []const u8, askers: []const []const u8) {
        if (f := _.note_unreached_file_fn) f(_.ctx, path, payload, loads, askers);
    }
}
pub struct ResolverHooks {
    ctx: (*!)? = null, required_replacements: List<[]const u8> = List<[]const u8>{},
    module_type_fn: (*const fn((*!)?, []const u8): DeclaredModuleType)? = null,
    is_found_with_side_effects_fn: (*const fn((*!)?, []const u8): bool)? = null,
    fn moduleTypeWhereImported(path: []const u8): DeclaredModuleType {
        if (f := _.module_type_fn) return f(_.ctx, path);
        return .Unknown;
    }
    fn isFoundWithSideEffects(path: []const u8): bool {
        if (f := _.is_found_with_side_effects_fn) return f(_.ctx, path);
        return false;
    }
    fn filesRequiredInPlaceOfOthers(): []const []const u8 { return _.required_replacements.slice(); }
    ~init() { _.required_replacements.~init(); }
}
pub struct PrefetchState {
    active: bool = false, pending_work: usize = 0, paused: bool = false,
    fn hasWorkForMoreThan(runs: usize): bool { return _.active && !_.paused && _.pending_work > runs; }
    fn pause(*_) { _.paused = true; }
    fn loadStep(*_): bool {
        if (!_.active || _.paused || _.pending_work == 0) return false;
        _.pending_work -= 1;
        return _.pending_work > 0;
    }
}
pub struct CodeFiles {
    case_sensitivity: CaseSensitivity = .Sensitive, entries: List<CodeEntry> = List<CodeEntry>{},
    entry_points: List<u32> = List<u32>{}, entry_of_file: List<u32> = List<u32>{},
    is_in_types_program: List<bool> = List<bool>{}, typed_files_with_other_code: List<ByteBuf> = List<ByteBuf>{},
    reads_code_on_request: bool = false,
    ~init() {
        let es = _.entries.sliceMut();
        let i: usize = 0;
        while (i < es.len) : (i += 1) es[i].~init();
        _.entries.~init(); _.entry_points.~init(); _.entry_of_file.~init(); _.is_in_types_program.~init();
        let tf = _.typed_files_with_other_code.sliceMut();
        let j: usize = 0;
        while (j < tf.len) : (j += 1) tf[j].~init();
        _.typed_files_with_other_code.~init();
    }
}
pub struct CodeLoadContext {
    host: CodeHostHooks = CodeHostHooks{}, resolver: ResolverHooks = ResolverHooks{}, atoms: Interner = Interner{},
    inputs: CodeInputsFlags = CodeInputsFlags{}, case_sensitivity: CaseSensitivity = .Sensitive,
    entry_points_list: List<CodeTarget> = List<CodeTarget>{}, runs_first_paths: List<[]const u8> = List<[]const u8>{},
    guesses_held_back: List<[]const u8> = List<[]const u8>{}, mere_guesses: List<[]const u8> = List<[]const u8>{},
    dropped_entries: List<CodeTarget> = List<CodeTarget>{}, kept_paths: List<ByteBuf> = List<ByteBuf>{},
    fn entryPoints(): []const CodeTarget { return _.entry_points_list.slice(); }
    fn entryPointCount(): usize { return _.entry_points_list.len(); }
    fn holdsBackGuesses(): bool { return !_.guesses_held_back.isEmpty(); }
    fn canonicalKey(*_, key: LoadKey): LoadKey {
        if (_.case_sensitivity == .Sensitive) return key;
        let has_upper = false;
        let i: usize = 0;
        while (i < key.path.len) : (i += 1) { if (key.path[i] >= 'A' && key.path[i] <= 'Z') { has_upper = true; break; } }
        if (!has_upper) return key;
        let buf = ByteBuf{};
        buf.ensureCap(key.path.len);
        let j: usize = 0;
        while (j < key.path.len) : (j += 1) { buf.push(asciiLowerByte(key.path[j])); }
        _.kept_paths.push(move buf);
        const kept = _.kept_paths.slice()[_.kept_paths.len() - 1].slice();
        return LoadKey{ path: kept, loader: key.loader };
    }
    fn keyOfReadCode(key: LoadKey): LoadKey {
        if (key.loader != DEFAULT_LOADER) return key;
        if (loader := _.host.loaderOfCodeInPlaceOfTypedFile(key.path)) { return LoadKey{ path: key.path, loader: loader }; }
        return key;
    }
    fn isTypesOnlyTarget(key: LoadKey): bool {
        return key.loader == DEFAULT_LOADER
            && isDeclarationFileName(key.path)
            && !_.host.hasScriptKind(key.path);
    }
    fn isInPlaceOfTypedFile(key: LoadKey): bool { return key.loader != DEFAULT_LOADER && isDeclarationFileName(key.path); }
    fn runsFirst(key: LoadKey): bool {
        for (p of _.runs_first_paths.slice()) { if (isSamePath(p, key.path, _.case_sensitivity)) return true; }
        return false;
    }
    fn isMereGuess(key: LoadKey): bool {
        for (p of _.mere_guesses.slice()) { if (isSamePath(p, key.path, _.case_sensitivity)) return true; }
        return false;
    }
    fn holdBackGuess(*_, path: []const u8) {
        for (p of _.guesses_held_back.slice()) { if (isSamePath(p, path, _.case_sensitivity)) return; }
        _.guesses_held_back.push(path);
    }
    fn takeGuessesHeldBack(*_): List<[]const u8> {
        let out = _.guesses_held_back.cloneList();
        _.guesses_held_back.clear();
        return out;
    }
    fn letNoGuessIn(*_, decided_by: ([]const u8)?) { * = decided_by; _.guesses_held_back.clear(); }
    fn addEntryPoint(*_, path: []const u8): CodeTarget? {
        for (ep of _.entry_points_list.slice()) {
            if (ep.key.loader == DEFAULT_LOADER && isSamePath(ep.key.path, path, _.case_sensitivity)) { return null; }
        }
        const target = CodeTarget{ key: LoadKey{ path: path, loader: DEFAULT_LOADER } };
        _.entry_points_list.push(target);
        return target;
    }
    fn bringBackEntryPoint(*_, path: []const u8): CodeTarget? {
        let i: usize = 0;
        const s = _.guesses_held_back.slice();
        while (i < s.len) : (i += 1) { if (isSamePath(s[i], path, _.case_sensitivity)) { return _.addEntryPoint(path); } }
        return null;
    }
    fn dropFoundEntryPoint(*_, path: []const u8): CodeTarget? {
        const s = _.entry_points_list.slice();
        let i: usize = 0;
        while (i < s.len) : (i += 1) {
            if (isSamePath(s[i].key.path, path, _.case_sensitivity)) {
                const dropped = s[i];
                _.dropped_entries.push(dropped);
                return dropped;
            }
        }
        return null;
    }
    fn noteLoadThatNames(*_, path: []const u8, load: NamedEntryLoad): bool {
        if (!load.has_load) return false;
        if (load.may_be_left_out_flag) {
            for (p of _.mere_guesses.slice()) { if (isSamePath(p, path, _.case_sensitivity)) return false; }
            _.mere_guesses.push(path);
            return true;
        }
        return false;
    }
    fn importMetaMainFor(key: LoadKey): bool? {
        if (f := _.host.import_meta_main_fn) return f(_.host.ctx, key);
        if (_.entry_points_list.len() == 1) { return _.entry_points_list.slice()[0].key.eql(key, _.case_sensitivity); }
        return null;
    }
    ~init() {
        _.resolver.~init(); _.atoms.~init(); _.entry_points_list.~init(); _.runs_first_paths.~init();
        _.guesses_held_back.~init(); _.mere_guesses.~init(); _.dropped_entries.~init();
        let kp = _.kept_paths.sliceMut();
        let i: usize = 0;
        while (i < kp.len) : (i += 1) kp[i].~init();
        _.kept_paths.~init();
    }
}
// Standalone path / import-site helpers used by code_walk
fn writeQuestionWhereFileLies(call_expr: ExprId): ByteBuf {
    let buf = ByteBuf{};
    buf.appendSlice("__where_file_lies__");
    let v = call_expr;
    let digits: [16]u8 = undefined;
    let count: usize = 0;
    if (v == 0) { buf.push('0'); return buf; }
    while (v > 0 && count < 16) : (count += 1) { digits[count] = @as(u8, @intCast('0' + (v % 10))); v /= 10; }
    let i = count;
    while (i > 0) { i -= 1; buf.push(digits[i]); }
    return buf;
}
fn writeFromOtherFolder(text: []const u8, from_folder: []const u8, to_folder: []const u8): ByteBuf? {
    if (text.len == 0 && from_folder.len == 0 && to_folder.len == 0) return null;
    let full = ByteBuf{};
    if (from_folder.len > 0 && (text.len == 0 || text[0] != '/')) {
        full.appendSlice(from_folder);
        if (text.len > 0) { full.push('/'); full.appendSlice(text); }
    } else { full.appendSlice(text); }
    if (to_folder.len == 0) return full;
    if (bytesHasPrefix(full.slice(), to_folder)) {
        const rest = full.slice()[to_folder.len..full.len()];
        if (rest.len > 0 && rest[0] == '/') {
            let rel = ByteBuf{};
            rel.appendSlice("./");
            rel.appendSlice(rest[1..rest.len]);
            return rel;
        }
        if (rest.len == 0) { return ByteBuf.fromSlice("."); }
    }
    return full;
}
fn writeStartFromOtherFolder(start: []const u8, from_folder: []const u8, to_folder: []const u8): ByteBuf? {
    return writeFromOtherFolder(start, from_folder, to_folder);
}
fn findAnswersSoFar(code: *const CodeFileData, target_files: []const FileId?, out_written: *List<CodeAnswer>, out_implied: *List<CodeAnswer>) {
    out_written.clear();
    out_implied.clear();
    const sites = code.analyzed.analysis.import_sites;
    const resolutions = code.resolutions.slice();
    let next_target: usize = 0;
    let i: usize = 0;
    while (i < sites.len && i < resolutions.len) : (i += 1) {
        const count = resolutions[i].targets_len;
        const target_file: FileId? = if (count > 0 && next_target < target_files.len) target_files[next_target] else null;
        const ans = CodeAnswer{ site_idx: @as(u32, @intCast(i)), target_file: target_file, is_implied: false, };
        if (sites[i].specifier.isUnknown()) {
            out_implied.push(CodeAnswer{ site_idx: ans.site_idx, target_file: ans.target_file, is_implied: true, });
        } else { out_written.push(ans); }
        next_target += count;
    }
}
fn eraseImportsNotFollowed(code: *CodeFileData, targets: *List<u32>) {
    let ts = targets.sliceMut();
    let code_ts = code.targets.sliceMut();
    let write: usize = 0;
    let i: usize = 0;
    while (i < ts.len && i < code_ts.len) : (i += 1) {
        if (ts[i] != NOT_LOADED) {
            ts[write] = ts[i];
            code_ts[write] = code_ts[i];
            write += 1;
        }
    }
    targets.truncate(write);
    code.targets.truncate(write);
}
fn eraseWaitingSites(code: *CodeFileData, targets: *List<u32>, waiting: []const usize) {
    let ts = targets.sliceMut();
    let code_ts = code.targets.sliceMut();
    for (w of waiting) { if (w < ts.len) ts[w] = NOT_LOADED; }
    let write: usize = 0;
    let i: usize = 0;
    while (i < ts.len && i < code_ts.len) : (i += 1) {
        if (ts[i] != NOT_LOADED) {
            ts[write] = ts[i];
            code_ts[write] = code_ts[i];
            write += 1;
        }
    }
    targets.truncate(write);
    code.targets.truncate(write);
}
// CodeWalk: core graph walker & round scheduler
pub struct CodeWalk {
    state: WalkState = WalkState{}, paths_without_loader: List<[]const u8> = List<[]const u8>{}, began_ns: u64 = 0,
    logs_rounds: bool = false, early_prefetch: PrefetchState = PrefetchState{},
    spawn_background_fn: (*const fn((*!)?, []const []const u8))? = null, spawn_background_ctx: (*!)? = null,
    fn nowNs(): u64 {
        const ts = std.time.nanoTimestamp();
        if (ts <= 0) return 0;
        return @as(u64, @intCast(ts));
    }
    fn elapsedNs(): u64 {
        const now = _.nowNs();
        if (now <= _.began_ns) return 0;
        return now - _.began_ns;
    }
    fn nowIfLogged(): u64? { if (!_.logs_rounds) return null; return _.elapsedNs(); }
    fn notePluginAnswer(*_, asked_ns: u64?) {
        if (asked := asked_ns) { const now = _.elapsedNs(); _.state.plugin_reads.noteAnswered(asked, now); }
    }
    fn recordPathWithoutLoader(*_, path: []const u8, cs: CaseSensitivity) {
        for (existing of _.paths_without_loader.slice()) { if (isSamePath(existing, path, cs)) return; }
        _.paths_without_loader.push(path);
    }
    fn isCodeFile(context: *const CodeLoadContext, path: []const u8): bool {
        for (existing of _.paths_without_loader.slice()) {
            if (isSamePath(existing, path, context.case_sensitivity)) return true;
        }
        return false;
    }
    fn enqueue(*_, context: *CodeLoadContext, target: CodeTarget, depth: u32): u32 {
        const lookup_key = LoadKey{ path: target.key.path, loader: target.key.loader, };
        if (existing_idx := _.state.lookupIndex(lookup_key, context.case_sensitivity)) {
            let known = &_.state.files.sliceMut()[existing_idx].target;
            if (known.host_module == null) known.host_module = target.host_module;
            if (target.has_loader_attribute) known.has_loader_attribute = true;
            return existing_idx;
        }
        const index = @as(u32, @intCast(_.state.files.len()));
        const mocks_any = context.inputs.mocks_any_file || _.state.names_looked_up.mocksAnyFile();
        const stored: StoredByMocks = if (mocks_any) .EveryExport else .Nothing;
        let walked = WalkedFile{
            target: target, parsed: null, stored_by_mocks: stored, loaded_by: .Require, reaches_modules_unnamed: null,
            foldings_with_constants: 0, version: 0, depth: depth,
        };
        _.state.files.push(move walked);
        if (now := _.nowIfLogged()) {
            const tenth: usize = @as(usize, @intCast((now / 1_000_000) / 100));
            if (_.state.found_by_time.len() <= tenth) { _.state.found_by_time.resizeFill(tenth + 1, 0); }
            let fbt = _.state.found_by_time.sliceMut();
            fbt[tenth] += 1;
            if (depth > _.state.deepest) _.state.deepest = depth;
        }
        const key = context.canonicalKey(target.key);
        _.state.insertIndex(key, index, context.case_sensitivity);
        if (key.loader == DEFAULT_LOADER) { _.recordPathWithoutLoader(key.path, context.case_sensitivity); }
        if (!context.isTypesOnlyTarget(target.key)) { _.state.found.push(index); }
        return index;
    }
    fn addParsedFile(*_, context: *CodeLoadContext, index: u32, parsed_ptr: *ParsedCodeFile!, revision: Revision) {
        let requests = List<BarrelRequest>{};
        let target_count: usize = 0;
        unsafe {
            requests.extendSlice(parsed_ptr.code.requests.slice());
            parsed_ptr.code.requests.clear();
            if (!parsed_ptr.code.exported_requires.isEmpty()) { _.state.has_exported_requires = true; }
            const analysis = parsed_ptr.code.analyzed.analysis;
            if (analysis.exported_file_changers.len > 0) { _.state.has_exported_file_changers = true; }
            if (analysis.data_file_queries.len > 0) { _.state.askers_of_data_files.push(index); }
            if (analysis.other_file_queries.len > 0 || analysis.own_path_queries.len > 0) {
                _.state.askers_of_other_files.push(index);
            }
            if (analysis.own_export_queries.len > 0) { _.state.askers_of_own_exports.push(index); }
            if (analysis.asks_for_main_module) { _.state.askers_for_main_module.push(index); }
            if (revision == .Analyzed) {
                _.state.names_looked_up.noteParsedFile(index, parsed_ptr);
                if (analysis.is_finished_later) { _.state.unfinished.push(index); }
            }
            target_count = parsed_ptr.code.targets.len();
        }
        let file = &_.state.files.sliceMut()[index];
        file.freeParsed();
        file.targets.clear();
        file.targets.resizeFill(target_count, NOT_LOADED);
        file.parsed = parsed_ptr;
        file.version += 1;
        if (context.host.followsImportsOnRequest()) { _.followDeclarationFiles(context, index); return; }
        // Process barrel requests: follow active targets, record waiting sites
        const reqs = requests.slice();
        let r: usize = 0;
        while (r < reqs.len) : (r += 1) {
            const req = reqs[r];
            if (req.is_waiting) {
                _.state.barrels.recordWaiting(index, req.target_idx);
            } else if (req.target_idx < target_count) { _.follow(context, index, req.target_idx); }
        }
        if (reqs.len == 0) {
            let t: usize = 0;
            while (t < target_count) : (t += 1) { _.follow(context, index, t); }
        }
    }
    fn follow(*_, context: *CodeLoadContext, file: u32, target: usize) {
        const cur = _.state.files.slice()[file].targets.get(target) ?? NOT_LOADED;
        if (cur == NOT_LOADED) {
            const code_targets = _.state.files.slice()[file].codeTargets();
            if (target >= code_targets.len) return;
            const code_target = code_targets[target];
            const depth = _.state.files.slice()[file].depth + 1;
            const loaded = _.enqueue(context, code_target, depth);
            _.state.files.sliceMut()[file].targets.set(target, loaded);
        }
    }
    fn followDeclarationFiles(*_, context: *CodeLoadContext, file: u32) {
        const count = _.state.files.slice()[file].targets.len();
        let target: usize = 0;
        while (target < count) : (target += 1) {
            const code_targets = _.state.files.slice()[file].codeTargets();
            if (target < code_targets.len && context.isTypesOnlyTarget(code_targets[target].key)) {
                _.follow(context, file, target);
            }
        }
    }
    fn followChosenImports(*_, context: *CodeLoadContext): bool {
        if (!context.host.followsImportsOnRequest()) return false;
        let indexes = List<u32>{};
        const fs = _.state.files.slice();
        let i: usize = 0;
        while (i < fs.len) : (i += 1) { if (fs[i].parsed != null) { indexes.push(@as(u32, @intCast(i))); } }
        let chosen = List<ChosenImport>{};
        if (f := context.host.choose_imports_fn) { f(context.host.ctx, indexes.slice(), *chosen); }
        for (item of chosen.slice()) {
            if (item.position < indexes.len()) {
                const file = indexes.slice()[item.position];
                const count = _.state.files.slice()[file].targets.len();
                let target: usize = 0;
                while (target < count) : (target += 1) {
                    const cts = _.state.files.slice()[file].codeTargets();
                    if (target < cts.len && isSamePath(cts[target].key.path, item.path, context.case_sensitivity)) {
                        _.follow(context, file, target);
                    }
                }
            }
        }
        return !_.state.found.isEmpty();
    }
    fn beginAtFoundEntryPoints(*_, context: *CodeLoadContext): bool {
        const find_fn = context.host.find_entry_points_fn;
        if (find_fn == null) return false;
        let view = WalkedCode.new(context, &_.state, false);
        let found = find_fn.?(context.host.ctx, &view);
        let dropped_count: usize = 0;
        for (path of found.dropped.slice()) {
            if (entry_point := context.dropFoundEntryPoint(path)) {
                const key = context.canonicalKey(entry_point.key);
                if (idx := _.state.lookupIndex(key, context.case_sensitivity)) { dropParsedFile(*_.state, idx); }
                dropped_count += 1;
            }
        }
        let sure = List<[]const u8>{};
        let named = List<[]const u8>{};
        for (item of found.named_by.slice()) {
            named.push(item.path);
            if (!item.mayBeLeftOut()) { sure.push(item.path); }
        }
        let added = List<CodeTarget>{};
        for (path of found.paths.slice()) {
            let is_named = false;
            for (n of named.slice()) { if (bytesEql(n, path)) { is_named = true; break; } }
            let is_sure = false;
            for (s of sure.slice()) { if (bytesEql(s, path)) { is_sure = true; break; } }
            if (is_named && !is_sure) {
                context.holdBackGuess(path);
            } else { if (ep := context.addEntryPoint(path)) { added.push(ep); } }
        }
        for (item of found.named_by.slice()) {
            let is_sure = false;
            for (s of sure.slice()) { if (bytesEql(s, item.path)) { is_sure = true; break; } }
            if (is_sure) { if (ep := context.bringBackEntryPoint(item.path)) { added.push(ep); } }
        }
        let has_learned = false;
        for (item of found.named_by.slice()) { if (context.noteLoadThatNames(item.path, item)) { has_learned = true; } }
        const began = _.beginAt(context, added.slice());
        return began || has_learned || dropped_count > 0;
    }
    fn letGuessesIn(*_, context: *CodeLoadContext): bool {
        if (!context.holdsBackGuesses()) return false;
        if (decided := findFileOfKindThatLoaderDecides(context, &_.state)) { context.letNoGuessIn(decided); return false; }
        if (programRulesOutGuesses(context, &_.state)) { context.letNoGuessIn(null); return false; }
        let held_back = context.takeGuessesHeldBack();
        let added = List<CodeTarget>{};
        for (path of held_back.slice()) { if (ep := context.addEntryPoint(path)) { added.push(ep); } }
        return _.beginAt(context, added.slice());
    }
    fn letGuessesGoThatComeInPart(*_, context: *CodeLoadContext): bool {
        const find_fn = context.host.find_entry_points_fn;
        if (find_fn == null) return false;
        let has_mere_guess = false;
        for (ep of context.entryPoints()) { if (context.isMereGuess(ep.key)) { has_mere_guess = true; break; } }
        if (!has_mere_guess) return false;
        let rules_out = programRulesOutGuesses(context, &_.state);
        if (!rules_out) {
            let view = WalkedCode.new(context, &_.state, true);
            let found = find_fn.?(context.host.ctx, &view);
            rules_out = found.is_more_named;
        }
        if (!rules_out) return false;
        return letAllGuessesGo(context, *_.state);
    }
    fn beginAt(*_, context: *CodeLoadContext, added: []const CodeTarget): bool {
        for (ep of added) { * = _.enqueue(context, ep, 0); }
        if (added.len == 0) return false;
        const was_alone = context.entryPointCount() - added.len <= 1;
        const to_check = if (was_alone) context.entryPoints() else added;
        for (ep of to_check) {
            const key = context.canonicalKey(ep.key);
            if (index := _.state.lookupIndex(key, context.case_sensitivity)) {
                if (parsed := _.state.files.slice()[index].parsed) {
                    const folded_with = unsafe { parsed.code.analyzed.import_meta_main };
                    const is_main = context.importMetaMainFor(ep.key);
                    if (known := folded_with) {
                        let differs = true;
                        if (m := is_main) { differs = known != m; }
                        if (differs) { setImportMetaMain(*_.state, index, is_main); }
                    }
                }
            }
        }
        return true;
    }
    fn queueFoundFiles(*_, context: *CodeLoadContext): usize {
        if (_.state.found.isEmpty()) return 0;
        let queued: usize = 0;
        let found = _.state.found.cloneList();
        _.state.found.clear();
        for (index of found.slice()) {
            const path = _.state.files.slice()[index].target.key.path;
            const is_by_plugin = context.host.isReadByPlugin(path);
            if (!is_by_plugin) {
                if (bytesContains(path, "/node_modules/")) {
                    _.state.to_read.pushBack(index);
                } else { _.state.own_to_read.pushBack(index); }
                queued += 1;
                continue;
            }
            _.state.files_read_by_plugins += 1;
            const loader = _.state.files.slice()[index].target.key.loader;
            if (!_.state.background_reads_disabled && context.host.canReadInBackground(path, loader)) {
                _.state.pending_assets.push(index);
                continue;
            }
            _.state.to_read_by_plugin.pushBack(index);
            if (now := _.nowIfLogged()) {
                _.state.plugin_reads.noteQueued(now);
                const depth = _.state.files.slice()[index].depth;
                if (cur := _.state.depths_read_by_plugins) {
                    const deepest = if (depth > cur.deepest) depth else cur.deepest;
                    _.state.depths_read_by_plugins = DepthRange{ first: cur.first, deepest: deepest };
                } else { _.state.depths_read_by_plugins = DepthRange{ first: depth, deepest: depth }; }
            }
        }
        return queued;
    }
    fn run(*_, context: *CodeLoadContext) {
        if (_.state.found.isEmpty()) return;
        * = _.queueFoundFiles(context);
        _.allowEarlyLoad();
        _.work(context, .ReadAndProcess);
        while (_.startsNextRound(context)) { _.work(context, .ReadAndProcess); }
    }
    fn startsNextRound(*_, context: *CodeLoadContext): bool {
        _.state.importers_of_requires.clearAll();
        while (true) {
            const has_folded = foldFilesThatImportConstantsAgain(context, *_.state);
            const has_learned = !has_folded && scanImportersOfRequiresAgain(context, *_.state);
            const goes_on = has_folded
                || has_learned
                || scanAskersOfDataFilesAgain(*context.atoms, *_.state)
                || scanImportersOfFileChangersAgain(context, *_.state)
                || scanAskersOfOtherFilesAgain(context, *_.state)
                || scanFilesWhoseExportsOthersTouchAgain(context, *_.state)
                || leaveOutGuessesThatDecideFormats(context, *_.state)
                || forgetFilesThatAnotherLoaderReads(context, *_.state)
                || finishFiles(*_.state)
                || addBothModuleForms(context, *_.state)
                || _.followChosenImports(context)
                || _.beginAtFoundEntryPoints(context)
                || forgetFilesFoldedWithMainModule(context, *_.state)
                || _.letGuessesIn(context)
                || _.letGuessesGoThatComeInPart(context);
            if (goes_on && !has_learned) { _.state.importers_of_requires.clearAll(); }
            _.logRound();
            if (!goes_on) {
                _.state.progress = .Finished;
                _.early_prefetch.pause();
                return false;
            }
            _.revisitFiles(context);
            if (_.state.found.isEmpty()) { continue; }
            _.state.in_progress += 1;
            * = _.queueFoundFiles(context);
            _.state.in_progress -= 1;
            _.state.progress = .Running;
            return true;
        }
    }
    fn logRound() {
        if (!_.logs_rounds) return;
        let folded_again: usize = 0;
        let scanned_again: usize = 0;
        let host_looked: usize = 0;
        for (item of _.state.to_revisit.slice()) {
            if (from_step := item.analyzed_again_from) {
                if (from_step == .Folding) {
                    folded_again += 1;
                } else { scanned_again += 1; }
            } else { host_looked += 1; }
        }
        let loaded_again: usize = 0;
        for (idx of _.state.found.slice()) { if (_.state.files.slice()[idx].version > 0) loaded_again += 1; }
        * = folded_again;
        * = scanned_again;
        * = host_looked;
        * = loaded_again;
    }
    fn revisitFiles(*_, context: *CodeLoadContext) {
        if (_.state.to_revisit.isEmpty()) return;
        let files = _.state.to_revisit.cloneList();
        _.state.to_revisit.clear();
        // Sort revisit tasks by file index for deterministic ordering
        const n = files.len();
        if (n > 1) {
            let s = files.sliceMut();
            let i: usize = 1;
            while (i < n) : (i += 1) {
                const tmp = s[i];
                let j = i;
                while (j > 0 && s[j - 1].index > tmp.index) : (j -= 1) { s[j] = s[j - 1]; }
                s[j] = tmp;
            }
        }
        let changed_idx = List<u32>{};
        let changed_rev = List<Revision>{};
        let changed_ptr = List<*ParsedCodeFile!>{};
        for (task of files.slice()) {
            const index = task.index;
            const parsed_opt = task.loaded;
            if (parsed_opt == null) continue;
            const parsed_ptr = parsed_opt.?;
            const target = _.state.files.slice()[index].target;
            if (from_step := task.analyzed_again_from) {
                let inputs = _.state.files.slice()[index].copyLoadInputs();
                const view = inputs.asLoadInputs();
                let keep = true;
                if (f := context.host.analyze_again_fn) {
                    unsafe { keep = f(context.host.ctx, target, parsed_ptr, &view, from_step); }
                }
                if (keep) {
                    changed_idx.push(index);
                    changed_rev.push(.Analyzed);
                    changed_ptr.push(parsed_ptr);
                } else { unsafe { parsed_ptr.~init(); std.heap.c_allocator.destroy(parsed_ptr); } _.state.found.push(index); }
            } else {
                let changed = false;
                if (f := context.host.finish_code_file_fn) { unsafe { changed = f(context.host.ctx, target, parsed_ptr); } }
                if (changed) {
                    forgetTargets(*_.state, index);
                    changed_idx.push(index);
                    changed_rev.push(.Finished);
                    changed_ptr.push(parsed_ptr);
                } else { _.state.files.sliceMut()[index].parsed = parsed_ptr; }
            }
        }
        let c: usize = 0;
        while (c < changed_idx.len()) : (c += 1) {
            _.addParsedFile(context, changed_idx.slice()[c], changed_ptr.slice()[c], changed_rev.slice()[c]);
        }
    }
    fn allowEarlyLoad(*_) {
        if (!_.early_prefetch.active) return;
        if (!_.state.hasIdleThreads()) return;
        if (_.state.early_loaders == 0) {
            if (!_.early_prefetch.hasWorkForMoreThan(FEWEST_RUNS_OF_FILES)) return;
            _.state.early_loaders = 1;
            _.loadEarly();
        }
    }
    fn loadEarly(*_) {
        if (!_.early_prefetch.active) return;
        while (_.state.progress != .Finished) {
            if (!_.state.hasIdleThreads()) break;
            if (!_.early_prefetch.loadStep()) return;
        }
    }
    fn readByPlugin(*_, context: *CodeLoadContext) {
        while (index := _.state.to_read_by_plugin.popFront()) {
            _.state.in_progress += 1;
            const asked = _.nowIfLogged();
            const path = _.state.files.slice()[index].target.key.path;
            _.readOne(context, index, path);
            _.notePluginAnswer(asked);
        }
    }
    fn work(*_, context: *CodeLoadContext, steps: LoadSteps) {
        const reads = steps.reads();
        const processes = steps.processes();
        while (true) {
            const can_read_by_plugin = reads && _.state.plugin_readers == 0 && !_.state.has_plugin_reader;
            if (can_read_by_plugin && !_.state.to_read_by_plugin.isEmpty()) {
                if (index := _.state.to_read_by_plugin.popFront()) {
                    _.state.has_plugin_reader = true;
                    _.state.in_progress += 1;
                    const asked = _.nowIfLogged();
                    const path = _.state.files.slice()[index].target.key.path;
                    _.readOne(context, index, path);
                    _.notePluginAnswer(asked);
                    _.state.has_plugin_reader = false;
                }
            } else if (reads && _.state.hasFilesToRead() && _.state.ready.len() <= MAX_READY_TEXTS) {
                let batch = _.state.takeFilesToRead();
                _.state.in_progress += batch.len();
                _.readBatch(context, batch.slice());
                if (now := _.nowIfLogged()) { _.state.last_read_ns = now; }
            } else if (processes && !_.state.ready.isEmpty()) {
                if (ready_item := _.state.ready.popFront()) {
                    let item = ready_item;
                    const index = item.index;
                    const target = _.state.files.slice()[index].target;
                    let inputs = _.state.files.slice()[index].copyLoadInputs();
                    const view = inputs.asLoadInputs();
                    const began = _.elapsedNs();
                    const bytes = item.text.len();
                    let parsed_val = ParsedCodeFile{};
                    if (f := context.host.load_code_file_fn) {
                        parsed_val = f(context.host.ctx, target, item.text.slice(), &view);
                    }
                    item.~init();
                    const parsed_ptr = allocParsedFile(move parsed_val);
                    const elapsed = _.elapsedNs();
                    const took = if (elapsed > began) elapsed - began else 0;
                    _.state.time_loading_ns += took;
                    if (took > _.state.longest_load.took_ns) {
                        _.state.longest_load = LongestLoadInfo{ took_ns: took, began_ns: began, bytes: bytes, };
                    }
                    _.addParsedFile(context, index, parsed_ptr, .Analyzed);
                    * = _.queueFoundFiles(context);
                    if (_.state.in_progress > 0) _.state.in_progress -= 1;
                }
            } else if (_.state.in_progress == 0 && !_.state.hasFilesToRead() && _.state.to_read_by_plugin.isEmpty()) {
                if (!_.state.pending_assets.isEmpty()) {
                    let pending = _.state.pending_assets.cloneList();
                    _.state.pending_assets.clear();
                    const has_deferred = !_.state.deferred.isEmpty();
                    _.state.in_progress += pending.len();
                    _.finishWithoutAssets(context, pending.slice(), has_deferred);
                    continue;
                }
                if (!_.state.deferred.isEmpty()) {
                    let deferred = _.state.deferred.cloneList();
                    _.state.deferred.clear();
                    _.state.in_progress += deferred.len();
                    _.readDeferred(context, deferred.slice());
                    continue;
                }
                if (_.state.progress == .Running) { _.state.progress = .Drained; }
                return;
            } else { return; }
        }
    }
    fn finishWithoutAssets(*_, context: *CodeLoadContext, pending_assets: []const u32, has_deferred_reads: bool) {
        let paths = _.pathsOf(pending_assets);
        const reads_in_bg = !has_deferred_reads && context.host.startBackgroundReads(paths.slice());
        if (reads_in_bg && !context.host.readsInBackgroundAfterLoad()) {
            if (f := _.spawn_background_fn) { f(_.spawn_background_ctx, paths.slice()); }
        }
        if (reads_in_bg) {
            for (index of pending_assets) { _.state.ready.pushBack(ReadyTextEntry{ index: index, text: ByteBuf{} }); }
        } else {
            _.state.background_reads_disabled = true;
            const count = pending_assets.len;
            _.state.found.extendSlice(pending_assets);
            * = _.queueFoundFiles(context);
            if (_.state.in_progress >= count) _.state.in_progress -= count else _.state.in_progress = 0;
        }
    }
    fn readBatch(*_, context: *CodeLoadContext, batch: []const u32) {
        let paths = _.pathsOf(batch);
        let i: usize = 0;
        while (i < batch.len && i < paths.len()) : (i += 1) { _.readOne(context, batch[i], paths.slice()[i]); }
    }
    fn readOne(*_, context: *CodeLoadContext, index: u32, path: []const u8) {
        const res = context.host.readCode(path);
        switch (res) {
            .Text text => { _.state.ready.pushBack(ReadyTextEntry{ index: index, text: move text }); },
            .Deferred => { _.state.deferred.push(index); if (_.state.in_progress > 0) _.state.in_progress -= 1; },
        }
    }
    fn readDeferred(*_, context: *CodeLoadContext, files: []const u32) {
        let entries = List<DeferredReadEntry>{};
        if (f := context.host.finish_deferred_reads_fn) { f(context.host.ctx, *entries); }
        let paths = _.pathsOf(files);
        let i: usize = 0;
        while (i < files.len && i < paths.len()) : (i += 1) {
            const path = paths.slice()[i];
            let found_text = ByteBuf{};
            for (entry of entries.slice()) {
                if (bytesEql(entry.path, path)) { found_text = entry.text.cloneBuf(); break; }
            }
            _.state.ready.pushBack(ReadyTextEntry{ index: files[i], text: move found_text });
        }
        let es = entries.sliceMut();
        let j: usize = 0;
        while (j < es.len) : (j += 1) es[j].~init();
    }
    fn pathsOf(files: []const u32): List<[]const u8> {
        let out = List<[]const u8>.withCapacity(files.len);
        const fs = _.state.files.slice();
        for (index of files) { out.push(fs[index].target.key.path); }
        return out;
    }
    ~init() { _.state.~init(); _.paths_without_loader.~init(); }
}
// High-level entry point: loadCodeFiles
pub fn loadCodeFiles(
    context: *CodeLoadContext, early_prefetch: PrefetchState, spawn_background_fn: (*const fn((*!)?, []const []const u8))?,
    spawn_background_ctx: (*!)?,
): CodeFiles {
    let walk = CodeWalk{
        began_ns: 0, logs_rounds: false, early_prefetch: early_prefetch, spawn_background_fn: spawn_background_fn,
        spawn_background_ctx: spawn_background_ctx,
    };
    walk.began_ns = walk.nowNs();
    walk.state.track_targets_before = context.host.notesUnreachedFiles();
    walk.state.track_value_sources = context.host.notesUnreachedFiles();
    let initial_eps = context.entry_points_list.cloneList();
    for (ep of initial_eps.slice()) { * = walk.enqueue(context, ep, 0); }
    walk.run(context);
    eraseSitesNothingAskedFor(*walk.state);
    if (context.host.followsImportsOnRequest()) {
        let fs = walk.state.files.sliceMut();
        let i: usize = 0;
        while (i < fs.len) : (i += 1) {
            if (p := fs[i].parsed) { unsafe { eraseImportsNotFollowed(*p.code, *fs[i].targets); } }
        }
    }
    importWhatIsRequired(context, *walk.state);
    shareCommonJsModules(context, *walk.state);
    let ordered = orderFiles(context, *walk.state);
    if (walk.state.track_targets_before) {
        noteUnreachedFiles(&context.host, walk.state.files.slice(), walk.state.targets_before.slice());
    }
    if (walk.state.track_value_sources) {
        sortAndDedupU32Pairs(*walk.state.value_sources);
        const fs = walk.state.files.slice();
        for (pair of walk.state.value_sources.slice()) {
            context.host.noteValueSource(fs[pair.a].target.key.path, fs[pair.b].target.key.path);
        }
    }
    const entry_count = ordered.entries.len();
    let updates = List<EntryUpdate>.withCapacity(entry_count);
    let i: usize = 0;
    while (i < entry_count) : (i += 1) {
        const entry = &ordered.entries.slice()[i];
        updates.push(EntryUpdate{ key: entry.key, role: entry.role, side_effects: .Unspecified, });
    }
    let copies = CopiesInSession{};
    let idx: usize = 0;
    while (idx < entry_count) : (idx += 1) {
        let upd = &updates.sliceMut()[idx];
        const entry_key = ordered.entries.slice()[idx].key;
        upd.key = context.keyOfReadCode(entry_key);
        const parsed_opt = ordered.parsed.slice()[idx];
        if (parsed_opt == null) continue;
        const parsed_ptr = parsed_opt.?;
        unsafe {
            upd.role = parsed_ptr.parse.hir.role;
            copies.copyToSession(context, entry_key.path, parsed_ptr, upd);
            upd.payload = parsed_ptr.payload;
        }
        let ent = &ordered.entries.sliceMut()[idx];
        ent.loaded = LoadedTypes{ key: upd.key, predicted_count: upd.predicted_type_files.len() };
        ent.code = FinalCodeFile{ key: upd.key, role: upd.role };
    }
    let package_depths = computePackageDepths(
        &context.host, ordered.entries.slice(), ordered.entry_points.slice(), ordered.steps.slice(),
    );
    let k: usize = 0;
    while (k < entry_count) : (k += 1) {
        let entry = &ordered.entries.sliceMut()[k];
        let upd = &updates.sliceMut()[k];
        entry.key = upd.key;
        entry.role = upd.role;
        if (k < package_depths.len()) entry.package_depth = package_depths.slice()[k];
        entry.predicted_type_files.clear();
        entry.predicted_type_files.extendSlice(upd.predicted_type_files.slice());
        entry.payload = upd.payload;
        entry.settings = upd.settings;
        entry.package = upd.package;
        entry.side_effects = upd.side_effects;
    }
    let typed_with_other = List<ByteBuf>{};
    for (entry of ordered.entries.slice()) {
        if (context.isInPlaceOfTypedFile(entry.key)) { typed_with_other.push(ByteBuf.fromSlice(entry.key.path)); }
    }
    let out = CodeFiles{
        case_sensitivity: context.case_sensitivity, entries: move ordered.entries, entry_points: move ordered.entry_points,
        typed_files_with_other_code: move typed_with_other, reads_code_on_request: context.host.followsImportsOnRequest(),
    };
    let upd_s = updates.sliceMut();
    let u: usize = 0;
    while (u < upd_s.len) : (u += 1) upd_s[u].~init();
    return out;
}
// WalkedCode (CodeView implementation)
pub struct WalkedCode {
    files: []const WalkedFile = [], answers_cache: List<CodeAnswerPair> = List<CodeAnswerPair>{},
    entry_points: List<FileId> = List<FileId>{}, compiled_files: List<FileId> = List<FileId>{}, sure_file_count: usize = 0,
    holds_guesses: bool = false,
    static fn new(context: *CodeLoadContext, state: *const WalkState, holds_guesses: bool): WalkedCode {
        const files = state.files.slice();
        let sure_eps = List<u32>{};
        let guessed_eps = List<u32>{};
        for (ep of context.entryPoints()) {
            const key = context.canonicalKey(ep.key);
            if (idx := state.lookupIndex(key, context.case_sensitivity)) {
                if (context.isMereGuess(ep.key)) {
                    guessed_eps.push(idx);
                } else { sure_eps.push(idx); }
            }
        }
        const sure_count = sure_eps.len();
        let entry_points = List<u32>.withCapacity(sure_count + guessed_eps.len());
        entry_points.extendSlice(sure_eps.slice());
        if (holds_guesses) { entry_points.extendSlice(guessed_eps.slice()); }
        let sure_file_count: usize? = null;
        let compiled_files = List<FileId>.withCapacity(files.len);
        let seen = List<bool>{};
        seen.resizeFill(files.len, false);
        let stack = List<StackFrame>{};
        let place: usize = 0;
        while (place < entry_points.len()) : (place += 1) {
            const root = entry_points.slice()[place];
            if (place == sure_count) { sure_file_count = compiled_files.len(); }
            if (!seen.slice()[root]) { seen.set(root, true); stack.push(StackFrame{ index: root, next: 0 }); }
            while (!stack.isEmpty()) {
                const top_idx = stack.len() - 1;
                let top = &stack.sliceMut()[top_idx];
                const idx = top.index;
                const next = top.next;
                const targets = files[idx].targets.slice();
                if (next < targets.len) {
                    const reached = targets[next];
                    top.next = next + 1;
                    if (reached != NOT_LOADED && !seen.slice()[reached]) {
                        seen.set(reached, true);
                        stack.push(StackFrame{ index: reached, next: 0 });
                    }
                } else { if (files[idx].parsed != null) { compiled_files.push(idx); } * = stack.pop(); }
            }
        }
        let answers_cache = List<CodeAnswerPair>.withCapacity(files.len);
        let i: usize = 0;
        while (i < files.len) : (i += 1) { answers_cache.push(CodeAnswerPair{}); }
        const final_sure = sure_file_count ?? compiled_files.len();
        return WalkedCode{
            files: files, answers_cache: move answers_cache, entry_points: move entry_points,
            compiled_files: move compiled_files, sure_file_count: final_sure, holds_guesses: holds_guesses,
        };
    }
    fn parsed(file: FileId): *const ParsedCodeFile { return unsafe { _.files[file].parsed.? }; }
    fn hir(file: FileId): *const ParsedHir { return unsafe { &_.parsed(file).parse.hir }; }
    fn bound(file: FileId): *const BoundInfo { return unsafe { &_.parsed(file).parse.bound }; }
    fn analysis(file: FileId): *const FileAnalysis { return unsafe { &_.parsed(file).code.analyzed.analysis }; }
    fn ensureAnswers(*_, file: FileId): bool {
        const walked = &_.files[file];
        const parsed_opt = walked.parsed;
        if (parsed_opt == null) return false;
        let slot = &_.answers_cache.sliceMut()[file];
        if (!slot.initialized) {
            let target_files = List<FileId?>.withCapacity(walked.targets.len());
            for (t of walked.targets.slice()) {
                if (t != NOT_LOADED) {
                    target_files.push(t);
                } else { target_files.push(null); }
            }
            unsafe { findAnswersSoFar(&parsed_opt.?.code, target_files.slice(), *slot.written, *slot.implied); }
            slot.initialized = true;
        }
        return true;
    }
    fn fileName(file: FileId): []const u8 { return _.files[file].target.key.path; }
    fn entryPoints(): []const FileId { return _.entry_points.slice(); }
    fn compiledFiles(): []const FileId { return _.compiled_files.slice(); }
    fn isOnlyAskedWhetherMoreIsNamed(): bool { return _.holds_guesses; }
    fn filesThatGuessesAloneBring(): []const FileId {
        const cf = _.compiled_files.slice();
        if (_.sure_file_count >= cf.len) return cf[cf.len..cf.len];
        return cf[_.sure_file_count..cf.len];
    }
    fn hostPayload(file: FileId): HostOpaquePayload? {
        if (p := _.files[file].parsed) { return unsafe { p.payload }; }
        return null;
    }
    ~init() {
        let cs = _.answers_cache.sliceMut();
        let i: usize = 0;
        while (i < cs.len) : (i += 1) cs[i].~init();
        _.answers_cache.~init(); _.entry_points.~init(); _.compiled_files.~init();
    }
}
// Free functions: re-analysis, invalidation, require/data/changer/export scans
pub fn takeNotedFiles(noted: *List<u32>, files: []const WalkedFile, pred: *const fn(*const WalkedFile): bool): List<u32> {
    let out = noted.cloneList();
    noted.clear();
    sortAndDedupU32(*out);
    let write: usize = 0;
    let i: usize = 0;
    let s = out.sliceMut();
    while (i < s.len) : (i += 1) {
        const idx = s[i];
        if (idx < files.len && pred(&files[idx])) { s[write] = idx; write += 1; }
    }
    out.truncate(write);
    return out;
}
pub fn dropParsedFile(state: *WalkState, index: u32) {
    state.files.sliceMut()[index].freeParsed();
    clearTargets(state, index);
    state.barrels.forgetParsedFile(index);
}
pub fn forgetParsedFile(state: *WalkState, index: u32) { dropParsedFile(state, index); state.found.push(index); }
pub fn forgetFilesFoldedWithMainModule(context: *const CodeLoadContext, state: *WalkState): bool {
    if (!context.host.mayAnyFileBecomeMainModule() && !context.host.mayStartWorkers()) { return false; }
    let askers = state.askers_for_main_module.cloneList();
    sortAndDedupU32(*askers);
    let decided = List<u32>{};
    const fs = state.files.slice();
    for (index of askers.slice()) {
        if (index >= fs.len) continue;
        if (parsed := fs[index].parsed) {
            const is_decided = unsafe {
                parsed.code.analyzed.import_meta_main != null
                    && parsed.code.analyzed.analysis.asks_for_main_module
                    && context.importMetaMainFor(fs[index].target.key) == null
            };
            if (is_decided) decided.push(index);
        }
    }
    for (index of decided.slice()) { setImportMetaMain(state, index, null); }
    return !decided.isEmpty();
}
pub fn setImportMetaMain(state: *WalkState, index: u32, is_main: bool?) {
    const parsed_opt = state.files.slice()[index].parsed;
    if (parsed_opt == null) return;
    const parsed = parsed_opt.?;
    const old_val = unsafe { parsed.code.analyzed.import_meta_main };
    const old_outside = if (v := old_val) !v else false;
    const new_outside = if (v := is_main) !v else false;
    if (old_outside != new_outside) {
        // The tree may depend on it.
        forgetParsedFile(state, index);
        return;
    }
    unsafe { parsed.code.analyzed.import_meta_main = is_main; }
    const asks = unsafe { parsed.code.analyzed.analysis.asks_for_main_module };
    if (asks) { foldParsedFileAgain(state, index); }
}
pub fn clearTargets(state: *WalkState, index: u32) {
    let targets = &state.files.sliceMut()[index].targets;
    if (state.track_targets_before) {
        for (t of targets.slice()) { if (t != NOT_LOADED) { state.targets_before.push(U32Pair{ a: index, b: t }); } }
    }
    targets.clear();
}
pub fn noteUnreachedFiles(host: *const CodeHostHooks, files: []const WalkedFile, targets_before: []const U32Pair) {
    let i: usize = 0;
    while (i < files.len) : (i += 1) {
        if (parsed := files[i].parsed) {
            let loads = List<[]const u8>{};
            unsafe { for (t of parsed.code.targets.slice()) { loads.push(t.key.path); } }
            let askers = List<[]const u8>{};
            for (pair of targets_before) {
                if (pair.b == @as(u32, @intCast(i))) { askers.push(files[pair.a].target.key.path); }
            }
            const payload = unsafe { parsed.payload };
            host.noteUnreachedFile(files[i].target.key.path, payload, loads.slice(), askers.slice());
        }
    }
}
pub fn noteValueSources(state: *WalkState, user: u32, specifiers: []const Atom) {
    if (!state.track_value_sources) return;
    const file = &state.files.slice()[user];
    const parsed_opt = file.parsed;
    if (parsed_opt == null) return;
    const parsed = parsed_opt.?;
    const sites = unsafe { parsed.code.analyzed.analysis.import_sites };
    const resolutions = unsafe { parsed.code.resolutions.slice() };
    let next_target: usize = 0;
    let i: usize = 0;
    while (i < sites.len && i < resolutions.len) : (i += 1) {
        const target = next_target;
        next_target += resolutions[i].targets_len;
        const asks_for_path = switch (sites[i].kind) { .RequireResolve => true, .ImportMetaResolve => true, else => false, };
        if (asks_for_path) continue;
        const spec_atom: Atom? = switch (sites[i].specifier) { .Constant s => s, .Unknown => null, };
        if (spec := spec_atom) {
            let matched = false;
            for (s of specifiers) { if (s == spec) { matched = true; break; } }
            if (matched) {
                const ts = file.targets.slice();
                let t = target;
                while (t < next_target && t < ts.len) : (t += 1) {
                    if (ts[t] != NOT_LOADED) { state.value_sources.push(U32Pair{ a: user, b: ts[t] }); }
                }
            }
        }
    }
}
pub fn forgetTargets(state: *WalkState, index: u32) { clearTargets(state, index); state.barrels.forgetFoldedFile(index); }
pub fn revisitFile(state: *WalkState, index: u32, analyzed_again_from: AnalyzedAgainFrom?) {
    let file = &state.files.sliceMut()[index];
    const loaded = file.parsed;
    file.parsed = null;
    state.to_revisit.push(FileToRevisit{ index: index, loaded: loaded, analyzed_again_from: analyzed_again_from, });
}
pub fn foldParsedFileAgain(state: *WalkState, index: u32) {
    forgetTargets(state, index);
    revisitFile(state, index, .Folding);
}
pub fn scanParsedFileAgain(state: *WalkState, index: u32) {
    forgetTargets(state, index);
    revisitFile(state, index, .ImportScan);
}
pub fn finishFiles(state: *WalkState): bool {
    let unfinished = state.unfinished.cloneList();
    state.unfinished.clear();
    sortAndDedupU32(*unfinished);
    for (index of unfinished.slice()) {
        if (state.files.slice()[index].parsed != null) { revisitFile(state, index, null); }
    }
    return !unfinished.isEmpty();
}
pub fn findNamesWrittenIn(hir: *const ParsedHir, site: ImportSiteKind): List<Atom> {
    let out = List<Atom>{};
    switch (site) {
        .Import imp_id => { if (imp_id < hir.imports.len) { out.extendSlice(hir.imports[imp_id].named); } },
        .ExportFrom stmt_id => {
            if (stmt_id < hir.export_froms.len) { out.extendSlice(hir.export_froms[stmt_id].locals); }
        }, else => {},
    }
    return out;
}
pub fn namesExport(hir: *const ParsedHir, site: ImportSiteKind, written: []const Atom, export_name: Atom): bool {
    return switch (site) {
        .Import imp_id => {
            if (imp_id >= hir.imports.len) return false;
            const imp = hir.imports[imp_id];
            if (imp.has_namespace) return true;
            if (export_name == KNOWN_DEFAULT && imp.has_default) return true;
            return containsU32(written, export_name);
        },
        .ExportFrom => containsU32(written, export_name),
        .ExportStar stmt_id => {
            if (stmt_id >= hir.export_stars.len) return false;
            const passes = !hir.export_stars[stmt_id].has_alias;
            return passes && export_name != KNOWN_DEFAULT;
        }, else => false,
    };
}
fn importedRequiresEql(a: []const ImportedRequire, b: []const ImportedRequire): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) { if (!a[i].eql(b[i])) return false; }
    return true;
}
pub fn findImportedRequires(atoms: *Interner, files: []const WalkedFile, file: *const WalkedFile): List<ImportedRequire> {
    let found = List<ImportedRequire>{};
    const parsed_opt = file.parsed;
    if (parsed_opt == null) return found;
    const parsed = parsed_opt.?;
    const sites = unsafe { parsed.code.analyzed.analysis.import_sites };
    const resolutions = unsafe { parsed.code.resolutions.slice() };
    let next_target: usize = 0;
    let i: usize = 0;
    while (i < sites.len && i < resolutions.len) : (i += 1) {
        const target = next_target;
        next_target += resolutions[i].targets_len;
        const spec_opt: Atom? = switch (sites[i].specifier) { .Constant s => s, .Unknown => null, };
        if (spec_opt == null) continue;
        const specifier = spec_opt.?;
        if (next_target == target || target >= file.targets.len()) continue;
        const target_file_idx = file.targets.slice()[target];
        if (target_file_idx == NOT_LOADED) continue;
        const exporter = &files[target_file_idx];
        const exporting_opt = exporter.parsed;
        if (exporting_opt == null) continue;
        const exporting = exporting_opt.?;
        const exp_reqs = unsafe { exporting.code.exported_requires.slice() };
        if (exp_reqs.len == 0) continue;
        let written = unsafe { findNamesWrittenIn(&parsed.parse.hir, sites[i].kind) };
        for (req of exp_reqs) {
            const matches_exp = unsafe { namesExport(&parsed.parse.hir, sites[i].kind, written.slice(), req.export_name) };
            if (matches_exp) {
                let req_path: Atom = 0;
                if (p := req.path) { req_path = p; } else { req_path = atoms.intern(exporter.target.key.path); }
                found.push(ImportedRequire{
                    specifier: specifier, export_name: req.export_name, path: req_path, origin: req.origin,
                    other_values: req.other_values,
                });
            }
        }
    }
    return found;
}
fn noteImporters(importers: *ImportersOfRequires, files: []const WalkedFile, importing: []const u32) {
    for (index of importing) {
        for (target of files[index].targets.slice()) { if (target != NOT_LOADED) { importers.addImporter(target, index); } }
    }
}
pub fn scanImportersOfRequiresAgain(context: *CodeLoadContext, state: *WalkState): bool {
    if (!state.has_exported_requires) return false;
    let due = List<u32>{};
    const file_count = state.files.len();
    if (!state.importers_of_requires.has_scanned_again) {
        let i: usize = 0;
        while (i < file_count) : (i += 1) due.push(@as(u32, @intCast(i)));
    } else {
        if (!state.importers_of_requires.has_by_exporter) {
            state.importers_of_requires.has_by_exporter = true;
            let all_ids = List<u32>.withCapacity(file_count);
            let i: usize = 0;
            while (i < file_count) : (i += 1) all_ids.push(@as(u32, @intCast(i)));
            noteImporters(*state.importers_of_requires, state.files.slice(), all_ids.slice());
        } else {
            let scanned = state.importers_of_requires.scanned_again.cloneList();
            noteImporters(*state.importers_of_requires, state.files.slice(), scanned.slice());
        }
        for (idx of state.importers_of_requires.scanned_again.slice()) {
            due.extendSlice(state.importers_of_requires.getImporters(idx));
            due.push(idx);
        }
        sortAndDedupU32(*due);
    }
    let learned_idx = List<u32>{};
    let learned_reqs = List<ImportedReqList>{};
    const fs = state.files.slice();
    for (index of due.slice()) {
        let found = findImportedRequires(*context.atoms, fs, &fs[index]);
        if (!importedRequiresEql(found.slice(), fs[index].imported_requires.slice())) {
            learned_idx.push(index);
            learned_reqs.push(move found);
        }
    }
    state.importers_of_requires.has_scanned_again = true;
    state.importers_of_requires.scanned_again.clear();
    state.importers_of_requires.scanned_again.extendSlice(learned_idx.slice());
    const has_importers = !learned_idx.isEmpty();
    let k: usize = 0;
    while (k < learned_idx.len()) : (k += 1) {
        const idx = learned_idx.slice()[k];
        const reqs_slice = learned_reqs.slice()[k].slice();
        let specs = List<Atom>.withCapacity(reqs_slice.len);
        for (r of reqs_slice) specs.push(r.specifier);
        noteValueSources(state, idx, specs.slice());
        state.files.sliceMut()[idx].imported_requires.clear();
        state.files.sliceMut()[idx].imported_requires.extendSlice(reqs_slice);
        scanParsedFileAgain(state, idx);
    }
    let lr = learned_reqs.sliceMut();
    let j: usize = 0;
    while (j < lr.len) : (j += 1) lr[j].~init();
    return has_importers;
}
pub fn readTextOfData(pool: *const DataPool, root_idx: u32, atoms: *Interner, path: []const u8): Atom? {
    let cur_idx = root_idx;
    let start: usize = 0;
    while (start <= path.len) {
        let end = start;
        while (end < path.len && path[end] != 0) : (end += 1) {}
        const key = path[start..end];
        const val_opt = pool.get(cur_idx);
        if (val_opt == null) return null;
        switch (val_opt.?) {
            .Object props => {
                const name = atoms.intern(key);
                let found_idx: u32? = null;
                let p = props.len;
                while (p > 0) {
                    p -= 1;
                    if (props[p].name == name) { found_idx = props[p].val_idx; break; }
                }
                if (next := found_idx) {
                    cur_idx = next;
                } else { return null; }
            },
            .Array places => {
                if (arr_idx := parseUsizeAscii(key)) {
                    if (arr_idx < places.len) {
                        cur_idx = places[arr_idx];
                    } else { return null; }
                } else { return null; }
            }, else => return null,
        }
        if (end >= path.len) break;
        start = end + 1;
    }
    if (final_val := pool.get(cur_idx)) {
        return switch (final_val) { .String text => text, else => null, };
    }
    return null;
}
fn sortAndDedupTextsOfData(list: *List<TextOfDataFile>) {
    const n = list.len();
    if (n <= 1) return;
    let s = list.sliceMut();
    let i: usize = 1;
    while (i < n) : (i += 1) {
        const tmp = s[i];
        let j = i;
        while (j > 0 && (s[j - 1].specifier > tmp.specifier
            || (s[j - 1].specifier == tmp.specifier && s[j - 1].path > tmp.path)
            || (s[j - 1].specifier == tmp.specifier && s[j - 1].path == tmp.path && s[j - 1].text > tmp.text))) : (j -= 1) {
            s[j] = s[j - 1];
        }
        s[j] = tmp;
    }
    let write: usize = 1;
    let read: usize = 1;
    while (read < n) : (read += 1) { if (!s[read].eql(s[write - 1])) { s[write] = s[read]; write += 1; } }
    list.truncate(write);
}
fn textsOfDataEql(a: []const TextOfDataFile, b: []const TextOfDataFile): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) { if (!a[i].eql(b[i])) return false; }
    return true;
}
pub fn findTextsOfDataFiles(atoms: *Interner, files: []const WalkedFile, file: *const WalkedFile): List<TextOfDataFile> {
    let found = List<TextOfDataFile>{};
    const parsed_opt = file.parsed;
    if (parsed_opt == null) return found;
    const parsed = parsed_opt.?;
    const sites = unsafe { parsed.code.analyzed.analysis.import_sites };
    const asked = unsafe { parsed.code.analyzed.analysis.data_file_queries };
    const resolutions = unsafe { parsed.code.resolutions.slice() };
    const res_targets = unsafe { parsed.code.resolution_targets.slice() };
    let next_target: usize = 0;
    let i: usize = 0;
    while (i < sites.len && i < resolutions.len) : (i += 1) {
        const target = next_target;
        next_target += resolutions[i].targets_len;
        const spec_opt: Atom? = switch (sites[i].specifier) { .Constant s => s, .Unknown => null, };
        if (spec_opt == null) continue;
        const specifier = spec_opt.?;
        const resolve_call: ExprId? = switch (sites[i].kind) { .RequireResolve c => c, .ImportMetaResolve c => c, else => null, };
        if (call_id := resolve_call) {
            let qbuf = writeQuestionWhereFileLies(call_id);
            const path_atom = atoms.intern(qbuf.slice());
            const own_folder = folderOf(file.target.key.path);
            if (containsAtomPair(asked, specifier, path_atom) && resolutions[i].targets_len > 0) {
                const ans_path = res_targets[resolutions[i].targets_start].path;
                if (written := writeFromOtherFolder(ans_path, "", own_folder)) {
                    let wbuf = written;
                    const text_atom = atoms.intern(wbuf.slice());
                    found.push(TextOfDataFile{ specifier: specifier, path: path_atom, text: text_atom, });
                }
            }
            continue;
        }
        if (next_target == target || target >= file.targets.len()) continue;
        const target_file_idx = file.targets.slice()[target];
        if (target_file_idx == NOT_LOADED) continue;
        const holder_opt = files[target_file_idx].parsed;
        if (holder_opt == null) continue;
        const holder = holder_opt.?;
        const host_vals = unsafe { holder.code.analyzed.host_values };
        if (host_vals.len != 1 || host_vals[0].data_root == NONE_ID) continue;
        const data_root = host_vals[0].data_root;
        for (q of asked) {
            if (q.a != specifier) continue;
            const path_bytes = atoms.bytes(q.b);
            if (text := unsafe { readTextOfData(&holder.data_pool, data_root, atoms, path_bytes) }) {
                found.push(TextOfDataFile{ specifier: specifier, path: q.b, text: text, });
            }
        }
    }
    sortAndDedupTextsOfData(*found);
    return found;
}
fn fileAsksDataFiles(file: *const WalkedFile): bool {
    if (p := file.parsed) { return unsafe { p.code.analyzed.analysis.data_file_queries.len > 0 }; }
    return false;
}
pub fn scanAskersOfDataFilesAgain(atoms: *Interner, state: *WalkState): bool {
    let asking = takeNotedFiles(*state.askers_of_data_files, state.files.slice(), &fileAsksDataFiles);
    let askers_idx = List<u32>{};
    let askers_found = List<DataTextList>{};
    const fs = state.files.slice();
    for (index of asking.slice()) {
        let found = findTextsOfDataFiles(atoms, fs, &fs[index]);
        if (!textsOfDataEql(found.slice(), fs[index].texts_of_data_files.slice())) {
            askers_idx.push(index);
            askers_found.push(move found);
        }
    }
    state.askers_of_data_files.clear();
    state.askers_of_data_files.extendSlice(asking.slice());
    const has_askers = !askers_idx.isEmpty();
    let k: usize = 0;
    while (k < askers_idx.len()) : (k += 1) {
        const idx = askers_idx.slice()[k];
        const items = askers_found.slice()[k].slice();
        let specs = List<Atom>.withCapacity(items.len);
        for (it of items) specs.push(it.specifier);
        noteValueSources(state, idx, specs.slice());
        state.files.sliceMut()[idx].texts_of_data_files.clear();
        state.files.sliceMut()[idx].texts_of_data_files.extendSlice(items);
        scanParsedFileAgain(state, idx);
    }
    let af = askers_found.sliceMut();
    let j: usize = 0;
    while (j < af.len) : (j += 1) af[j].~init();
    return has_askers;
}
fn sortAndDedupFileChangers(list: *List<ImportedFileChanger>) {
    const n = list.len();
    if (n <= 1) return;
    let s = list.sliceMut();
    let i: usize = 1;
    while (i < n) : (i += 1) {
        const tmp = s[i];
        let j = i;
        while (j > 0 && (s[j - 1].specifier > tmp.specifier
            || (s[j - 1].specifier == tmp.specifier && s[j - 1].export_name > tmp.export_name)
            || (s[j - 1].specifier == tmp.specifier && s[j - 1].export_name == tmp.export_name && s[j - 1].place > tmp.place))) : (j -= 1) {
            s[j] = s[j - 1];
        }
        s[j] = tmp;
    }
    let write: usize = 1;
    let read: usize = 1;
    while (read < n) : (read += 1) { if (!s[read].eql(s[write - 1])) { s[write] = s[read]; write += 1; } }
    list.truncate(write);
}
fn fileChangersEql(a: []const ImportedFileChanger, b: []const ImportedFileChanger): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) { if (!a[i].eql(b[i])) return false; }
    return true;
}
pub fn findImportedFileChangers(atoms: *Interner, files: []const WalkedFile, file: *const WalkedFile): List<ImportedFileChanger> {
    let found = List<ImportedFileChanger>{};
    const parsed_opt = file.parsed;
    if (parsed_opt == null) return found;
    const parsed = parsed_opt.?;
    const sites = unsafe { parsed.code.analyzed.analysis.import_sites };
    const resolutions = unsafe { parsed.code.resolutions.slice() };
    let next_target: usize = 0;
    let i: usize = 0;
    while (i < sites.len && i < resolutions.len) : (i += 1) {
        const target = next_target;
        next_target += resolutions[i].targets_len;
        const spec_opt: Atom? = switch (sites[i].specifier) { .Constant s => s, .Unknown => null, };
        if (spec_opt == null) continue;
        const specifier = spec_opt.?;
        if (next_target == target || target >= file.targets.len()) continue;
        const target_file_idx = file.targets.slice()[target];
        if (target_file_idx == NOT_LOADED) continue;
        const exporter = &files[target_file_idx];
        const exporting_opt = exporter.parsed;
        if (exporting_opt == null) continue;
        const exported = unsafe { exporting_opt.?.code.analyzed.analysis.exported_file_changers };
        for (it of exported) {
            let start_atom = it.start;
            if (it.starts_at_own_directory) {
                const start_bytes = atoms.bytes(it.start);
                if (written := writeStartFromOtherFolder(start_bytes, folderOf(exporter.target.key.path), folderOf(file.target.key.path))) {
                    let wbuf = written;
                    start_atom = atoms.intern(wbuf.slice());
                } else { continue; }
            }
            found.push(ImportedFileChanger{
                specifier: specifier, export_name: it.export_name, place: it.place, reaches_below: it.reaches_below,
                start: start_atom, end: it.end, starts_at_own_directory: it.starts_at_own_directory,
            });
        }
    }
    sortAndDedupFileChangers(*found);
    return found;
}
pub fn scanImportersOfFileChangersAgain(context: *CodeLoadContext, state: *WalkState): bool {
    if (!state.has_exported_file_changers || !context.inputs.follows_paths_to_functions_of_other_files) { return false; }
    let imp_idx = List<u32>{};
    let imp_found = List<ChangerList>{};
    const fs = state.files.slice();
    let i: usize = 0;
    while (i < fs.len) : (i += 1) {
        let found = findImportedFileChangers(*context.atoms, fs, &fs[i]);
        if (!fileChangersEql(found.slice(), fs[i].imported_file_changers.slice())) {
            imp_idx.push(@as(u32, @intCast(i)));
            imp_found.push(move found);
        }
    }
    const has_importers = !imp_idx.isEmpty();
    let k: usize = 0;
    while (k < imp_idx.len()) : (k += 1) {
        const idx = imp_idx.slice()[k];
        const items = imp_found.slice()[k].slice();
        let specs = List<Atom>.withCapacity(items.len);
        for (it of items) specs.push(it.specifier);
        noteValueSources(state, idx, specs.slice());
        state.files.sliceMut()[idx].imported_file_changers.clear();
        state.files.sliceMut()[idx].imported_file_changers.extendSlice(items);
        scanParsedFileAgain(state, idx);
    }
    let imf = imp_found.sliceMut();
    let j: usize = 0;
    while (j < imf.len) : (j += 1) imf[j].~init();
    return has_importers;
}
fn sortAndDedupTextsOfOther(list: *List<TextOfOtherFile>) {
    const n = list.len();
    if (n <= 1) return;
    let s = list.sliceMut();
    let i: usize = 1;
    while (i < n) : (i += 1) {
        const tmp = s[i];
        let j = i;
        while (j > 0 && (s[j - 1].specifier > tmp.specifier
            || (s[j - 1].specifier == tmp.specifier && s[j - 1].export_name > tmp.export_name)
            || (s[j - 1].specifier == tmp.specifier && s[j - 1].export_name == tmp.export_name && s[j - 1].text > tmp.text))) : (j -= 1) {
            s[j] = s[j - 1];
        }
        s[j] = tmp;
    }
    let write: usize = 1;
    let read: usize = 1;
    while (read < n) : (read += 1) { if (!s[read].eql(s[write - 1])) { s[write] = s[read]; write += 1; } }
    list.truncate(write);
}
fn textsOfOtherEql(a: []const TextOfOtherFile, b: []const TextOfOtherFile): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) { if (!a[i].eql(b[i])) return false; }
    return true;
}
pub fn findTextsOfOtherFiles(context: *CodeLoadContext, files: []const WalkedFile, file: *const WalkedFile): List<TextOfOtherFile> {
    let found = List<TextOfOtherFile>{};
    const parsed_opt = file.parsed;
    if (parsed_opt == null) return found;
    const parsed = parsed_opt.?;
    const analysis = unsafe { parsed.code.analyzed.analysis };
    const asked: []const AtomPair = if (context.inputs.follows_paths_to_functions_of_other_files) analysis.other_file_queries else [];
    const paths_asked: []const AtomPair = if (context.inputs.builds_executable) analysis.own_path_queries else [];
    const sites = analysis.import_sites;
    const resolutions = unsafe { parsed.code.resolutions.slice() };
    let next_target: usize = 0;
    let i: usize = 0;
    while (i < sites.len && i < resolutions.len) : (i += 1) {
        const target = next_target;
        next_target += resolutions[i].targets_len;
        const spec_opt: Atom? = switch (sites[i].specifier) { .Constant s => s, .Unknown => null, };
        if (spec_opt == null) continue;
        const specifier = spec_opt.?;
        const asked_any = containsAtomFirst(asked, specifier);
        const paths_any = containsAtomFirst(paths_asked, specifier);
        if (next_target == target || target >= file.targets.len() || (!asked_any && !paths_any)) continue;
        const target_file_idx = file.targets.slice()[target];
        if (target_file_idx == NOT_LOADED) continue;
        const holder = &files[target_file_idx];
        const holding_opt = holder.parsed;
        if (holding_opt == null) continue;
        const holding = holding_opt.?;
        const inputs = unsafe {
            FileInputs{
                declared_module_type: holding.code.analyzed.declared_module_type,
                import_meta_main: holding.code.analyzed.import_meta_main, is_library: false,
                host_values: holding.code.analyzed.host_values, jsx: holding.code.analyzed.jsx_mode,
                own_name: basenameOf(holder.target.key.path),
            }
        };
        if (paths_any) {
            let exported_paths = List<ExportedPathInfo>{};
            if (f := context.host.find_exported_paths_fn) {
                unsafe { f(context.host.ctx, &holding.parse.hir, &holding.parse.bound, &inputs, *exported_paths); }
            }
            for (ep of exported_paths.slice()) {
                const members = context.atoms.bytes(ep.members);
                if (written := writeFromOtherFolder(context.atoms.bytes(ep.path), folderOf(holder.target.key.path), folderOf(file.target.key.path))) {
                    let wbuf = written;
                    const text_atom = context.atoms.intern(wbuf.slice());
                    for (q of paths_asked) {
                        if (q.a == specifier && isExportRequested(members, context.atoms.bytes(q.b))) {
                            found.push(TextOfOtherFile{
                                specifier: specifier, export_name: q.b, text: text_atom, starts_at_own_directory: true,
                            });
                        }
                    }
                }
            }
        }
        if (!asked_any) continue;
        let texts = List<ExportedTextInfo>{};
        if (f := context.host.find_texts_of_exports_fn) {
            unsafe { f(context.host.ctx, &holding.parse.hir, &holding.parse.bound, &inputs, *texts); }
        }
        for (txt of texts.slice()) {
            if (!containsAtomPair(asked, specifier, txt.export_name)) continue;
            let text_atom: Atom? = null;
            if (!txt.starts_at_own_directory) {
                text_atom = txt.text;
            } else if (written := writeFromOtherFolder(context.atoms.bytes(txt.text), folderOf(holder.target.key.path), folderOf(file.target.key.path))) {
                let wbuf = written;
                text_atom = context.atoms.intern(wbuf.slice());
            }
            if (ta := text_atom) {
                found.push(TextOfOtherFile{
                    specifier: specifier, export_name: txt.export_name, text: ta,
                    starts_at_own_directory: txt.starts_at_own_directory,
                });
            }
        }
    }
    sortAndDedupTextsOfOther(*found);
    return found;
}
fn fileAsksOtherFiles(file: *const WalkedFile): bool {
    if (p := file.parsed) {
        return unsafe {
            p.code.analyzed.analysis.other_file_queries.len > 0
                || p.code.analyzed.analysis.own_path_queries.len > 0
        };
    }
    return false;
}
pub fn scanAskersOfOtherFilesAgain(context: *CodeLoadContext, state: *WalkState): bool {
    if (!context.inputs.follows_paths_to_functions_of_other_files && !context.inputs.builds_executable) { return false; }
    let asking = takeNotedFiles(*state.askers_of_other_files, state.files.slice(), &fileAsksOtherFiles);
    let askers_idx = List<u32>{};
    let askers_found = List<OtherTextList>{};
    const fs = state.files.slice();
    for (index of asking.slice()) {
        let found = findTextsOfOtherFiles(context, fs, &fs[index]);
        if (!textsOfOtherEql(found.slice(), fs[index].texts_of_other_files.slice())) {
            askers_idx.push(index);
            askers_found.push(move found);
        }
    }
    state.askers_of_other_files.clear();
    state.askers_of_other_files.extendSlice(asking.slice());
    const has_askers = !askers_idx.isEmpty();
    let k: usize = 0;
    while (k < askers_idx.len()) : (k += 1) {
        const idx = askers_idx.slice()[k];
        const items = askers_found.slice()[k].slice();
        let specs = List<Atom>.withCapacity(items.len);
        for (it of items) specs.push(it.specifier);
        noteValueSources(state, idx, specs.slice());
        state.files.sliceMut()[idx].texts_of_other_files.clear();
        state.files.sliceMut()[idx].texts_of_other_files.extendSlice(items);
        scanParsedFileAgain(state, idx);
    }
    let af = askers_found.sliceMut();
    let j: usize = 0;
    while (j < af.len) : (j += 1) af[j].~init();
    return has_askers;
}
fn atomsEql(a: []const Atom, b: []const Atom): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) { if (a[i] != b[i]) return false; }
    return true;
}
pub fn findExportsThatOthersTouch(context: *const CodeLoadContext, files: []const WalkedFile, index: u32): List<Atom> {
    let out = List<Atom>{};
    const file = &files[index];
    const parsed_opt = file.parsed;
    if (parsed_opt == null) return out;
    const asked = unsafe { parsed_opt.?.code.analyzed.analysis.own_export_queries };
    for (it of files) {
        if (rmu := it.reaches_modules_unnamed) { if (rmu) { out.extendSlice(asked); return out; } }
    }
    let touched = file.exports_that_others_touch.cloneList();
    for (importer of files) {
        const imp_opt = importer.parsed;
        if (imp_opt == null) continue;
        const importing = imp_opt.?;
        const sites = unsafe { importing.code.analyzed.analysis.import_sites };
        const resolutions = unsafe { importing.code.resolutions.slice() };
        let next_target: usize = 0;
        let i: usize = 0;
        while (i < sites.len && i < resolutions.len) : (i += 1) {
            const start = next_target;
            const end = start + resolutions[i].targets_len;
            next_target = end;
            let loads_file = sites[i].specifier.isUnknown();
            if (!loads_file && end <= importer.targets.len()) {
                loads_file = containsU32(importer.targets.slice()[start..end], index);
            }
            if (!loads_file) continue;
            for (key of asked) {
                if (containsU32(touched.slice(), key)) continue;
                let touches = false;
                if (f := context.host.touches_export_fn) {
                    unsafe { touches = f(context.host.ctx, &importing.parse.hir, &importing.parse.bound, sites[i].kind, key); }
                }
                if (touches) touched.push(key);
            }
        }
    }
    sortAndDedupU32(*touched);
    return touched;
}
fn fileAsksOwnExports(file: *const WalkedFile): bool {
    if (p := file.parsed) { return unsafe { p.code.analyzed.analysis.own_export_queries.len > 0 }; }
    return false;
}
pub fn scanFilesWhoseExportsOthersTouchAgain(context: *const CodeLoadContext, state: *WalkState): bool {
    let asking = takeNotedFiles(*state.askers_of_own_exports, state.files.slice(), &fileAsksOwnExports);
    if (!asking.isEmpty()) {
        let fs = state.files.sliceMut();
        let i: usize = 0;
        while (i < fs.len) : (i += 1) {
            if (fs[i].reaches_modules_unnamed == null) {
                if (parsed := fs[i].parsed) {
                    const sites = unsafe { parsed.code.analyzed.analysis.import_sites };
                    let loads_one = false;
                    for (site of sites) {
                        switch (site.specifier) {
                            .Constant name => {
                                if (f := context.host.is_module_that_reaches_modules_fn) {
                                    if (f(context.host.ctx, context.atoms.bytes(name))) { loads_one = true; break; }
                                }
                            },
                            .Unknown => {},
                        }
                    }
                    let reaches = loads_one;
                    if (!reaches) {
                        if (f := context.host.reaches_modules_unnamed_fn) {
                            unsafe { reaches = f(context.host.ctx, &parsed.parse.hir, &parsed.parse.bound); }
                        }
                    }
                    fs[i].reaches_modules_unnamed = reaches;
                }
            }
        }
    }
    let touched_idx = List<u32>{};
    let touched_lists = List<AtomList>{};
    const fs = state.files.slice();
    for (index of asking.slice()) {
        let found = findExportsThatOthersTouch(context, fs, index);
        if (!atomsEql(found.slice(), fs[index].exports_that_others_touch.slice())) {
            touched_idx.push(index);
            touched_lists.push(move found);
        }
    }
    state.askers_of_own_exports.clear();
    state.askers_of_own_exports.extendSlice(asking.slice());
    const any_touched = !touched_idx.isEmpty();
    let k: usize = 0;
    while (k < touched_idx.len()) : (k += 1) {
        const idx = touched_idx.slice()[k];
        state.files.sliceMut()[idx].exports_that_others_touch.clear();
        state.files.sliceMut()[idx].exports_that_others_touch.extendSlice(touched_lists.slice()[k].slice());
        scanParsedFileAgain(state, idx);
    }
    let tl = touched_lists.sliceMut();
    let j: usize = 0;
    while (j < tl.len) : (j += 1) tl[j].~init();
    return any_touched;
}
pub fn eraseSitesNothingAskedFor(state: *WalkState) {
    let ws = state.barrels.waiting.sliceMut();
    let i: usize = 0;
    while (i < ws.len) : (i += 1) {
        if (ws[i].waiting_targets.isEmpty()) continue;
        const file_idx = ws[i].file;
        let file = &state.files.sliceMut()[file_idx];
        if (parsed := file.parsed) {
            unsafe { eraseWaitingSites(*parsed.code, *file.targets, ws[i].waiting_targets.slice()); }
        }
        ws[i].waiting_targets.clear();
    }
}
// Submodule hooks: imported_constants & only_imported standalone integration
fn foldFilesThatImportConstantsAgain(context: *const CodeLoadContext, state: *WalkState): bool {
    * = context;
    * = state;
    return false;
}
fn findFilesOfProgram(context: *CodeLoadContext, state: *const WalkState): List<bool> {
    const n = state.files.len();
    let reachable = List<bool>{};
    reachable.resizeFill(n, false);
    let queue = Deque<u32>{};
    for (ep of context.entryPoints()) {
        const key = context.canonicalKey(ep.key);
        if (idx := state.lookupIndex(key, context.case_sensitivity)) {
            if (!reachable.slice()[idx]) { reachable.set(idx, true); queue.pushBack(idx); }
        }
    }
    while (idx := queue.popFront()) {
        for (target of state.files.slice()[idx].targets.slice()) {
            if (target != NOT_LOADED && target < n && !reachable.slice()[target]) {
                reachable.set(target, true);
                queue.pushBack(target);
            }
        }
    }
    return reachable;
}
fn findFileOfKindThatLoaderDecides(context: *const CodeLoadContext, state: *const WalkState): ([]const u8)? {
    * = context;
    * = state;
    return null;
}
fn programRulesOutGuesses(context: *const CodeLoadContext, state: *const WalkState): bool {
    * = context;
    * = state;
    return false;
}
fn letAllGuessesGo(context: *CodeLoadContext, state: *WalkState): bool {
    let dropped_any = false;
    for (path of context.mere_guesses.slice()) {
        if (ep := context.dropFoundEntryPoint(path)) {
            const key = context.canonicalKey(ep.key);
            if (idx := state.lookupIndex(key, context.case_sensitivity)) {
                dropParsedFile(state, idx);
                dropped_any = true;
            }
        }
    }
    context.mere_guesses.clear();
    return dropped_any;
}
fn leaveOutGuessesThatDecideFormats(context: *const CodeLoadContext, state: *WalkState): bool {
    * = context;
    * = state;
    return false;
}
fn forgetFilesThatAnotherLoaderReads(context: *const CodeLoadContext, state: *WalkState): bool {
    * = context;
    * = state;
    return false;
}
fn addBothModuleForms(context: *const CodeLoadContext, state: *WalkState): bool {
    * = context;
    * = state;
    return false;
}
// Replacement, module sharing, topological ordering & package depths
pub struct ReplacementEntry { path: []const u8 = "", index: u32 = 0, target: CodeTarget = CodeTarget{}, }
pub fn findFilesRequiredInPlaceOfOthers(context: *CodeLoadContext, state: *const WalkState): List<ReplacementEntry> {
    let replacements = List<ReplacementEntry>{};
    let is_of_program = findFilesOfProgram(context, state);
    for (required of context.resolver.filesRequiredInPlaceOfOthers()) {
        const key = LoadKey{ path: required, loader: DEFAULT_LOADER };
        if (index := state.lookupIndex(key, context.case_sensitivity)) {
            if (index < is_of_program.len() && is_of_program.slice()[index]) {
                replacements.push(ReplacementEntry{ path: required, index: index, target: state.files.slice()[index].target, });
            }
        }
    }
    return replacements;
}
pub fn findFirstLoads(context: *CodeLoadContext, state: *const WalkState): List<CodeTarget?> {
    const n = state.files.len();
    let first_loads = List<CodeTarget?>{};
    first_loads.resizeFill(n, null);
    let to_visit = Deque<u32>{};
    for (ep of context.entryPoints()) {
        const key = context.canonicalKey(ep.key);
        if (index := state.lookupIndex(key, context.case_sensitivity)) {
            if (first_loads.slice()[index] == null) { first_loads.set(index, ep); to_visit.pushBack(index); }
        }
    }
    while (index := to_visit.popFront()) {
        const file = &state.files.slice()[index];
        const ts = file.targets.slice();
        const cts = file.codeTargets();
        let i: usize = 0;
        while (i < ts.len && i < cts.len) : (i += 1) {
            const loaded = ts[i];
            if (loaded != NOT_LOADED && loaded < n && first_loads.slice()[loaded] == null) {
                first_loads.set(loaded, cts[i]);
                to_visit.pushBack(loaded);
            }
        }
    }
    return first_loads;
}
pub fn importWhatIsRequired(context: *CodeLoadContext, state: *WalkState) {
    let replacements = findFilesRequiredInPlaceOfOthers(context, state);
    if (replacements.isEmpty()) return;
    let first_loads = findFirstLoads(context, state);
    let reps = replacements.sliceMut();
    let r: usize = 0;
    while (r < reps.len) : (r += 1) {
        const idx = reps[r].index;
        const found = state.files.slice()[idx].target;
        const base = first_loads.slice()[idx] ?? found;
        reps[r].target = CodeTarget{
            key: found.key, host_module: found.host_module, has_loader_attribute: base.has_loader_attribute,
            is_linked_by_bundler: base.is_linked_by_bundler, increases_depth: base.increases_depth,
            is_loaded_with_importer: base.is_loaded_with_importer, is_name_followed: base.is_name_followed,
            shared_type: base.shared_type, required: base.required,
        };
    }
    let fs = state.files.sliceMut();
    let f_idx: usize = 0;
    while (f_idx < fs.len) : (f_idx += 1) {
        const parsed_opt = fs[f_idx].parsed;
        if (parsed_opt == null) continue;
        const parsed = parsed_opt.?;
        let loaded_ts = fs[f_idx].targets.sliceMut();
        let code_ts = unsafe { parsed.code.targets.sliceMut() };
        let i: usize = 0;
        while (i < loaded_ts.len && i < code_ts.len) : (i += 1) {
            if (loaded_ts[i] == NOT_LOADED) continue;
            if (req_path := code_ts[i].required) {
                for (rep of reps) {
                    if (bytesEql(rep.path, req_path)) {
                        loaded_ts[i] = rep.index;
                        const orig = code_ts[i];
                        code_ts[i] = CodeTarget{
                            key: rep.target.key, host_module: rep.target.host_module,
                            has_loader_attribute: rep.target.has_loader_attribute,
                            is_linked_by_bundler: rep.target.is_linked_by_bundler, increases_depth: orig.increases_depth,
                            is_loaded_with_importer: orig.is_loaded_with_importer, is_name_followed: orig.is_name_followed,
                            shared_type: rep.target.shared_type, required: null,
                        };
                        break;
                    }
                }
            }
        }
    }
}
pub struct PathIndexEntry { path: []const u8 = "", index: u32 = 0, }
pub struct FirstForms {
    imports: List<PathIndexEntry> = List<PathIndexEntry>{}, code_exports: List<PathIndexEntry> = List<PathIndexEntry>{},
    fn findIn(list: []const PathIndexEntry, path: []const u8): u32? {
        for (e of list) { if (bytesEql(e.path, path)) return e.index; }
        return null;
    }
    fn hasImport(path: []const u8): bool { return _.findIn(_.imports.slice(), path) != null; }
    fn importForm(*_, host: *const CodeHostHooks, key: LoadKey, asked_for: u32): u32 {
        if (existing := _.findIn(_.imports.slice(), key.path)) { return existing; }
        const exported: u32? = if (host.loadsAsCode(key.path, key.loader))
            _.findIn(_.code_exports.slice(), key.path)
        else
            null;
        const first = exported ?? asked_for;
        _.imports.push(PathIndexEntry{ path: key.path, index: first });
        return first;
    }
    fn codeExportForm(*_, host: *const CodeHostHooks, files: []const WalkedFile, path: []const u8, asked_for: u32): u32 {
        if (imp_idx := _.findIn(_.imports.slice(), path)) {
            const k = files[imp_idx].target.key;
            if (host.loadsAsCode(k.path, k.loader)) return imp_idx;
        }
        if (existing := _.findIn(_.code_exports.slice(), path)) { return existing; }
        _.code_exports.push(PathIndexEntry{ path: path, index: asked_for });
        return asked_for;
    }
    ~init() { _.imports.~init(); _.code_exports.~init(); }
}
pub fn retargetLoad(files: []WalkedFile, importer: u32, next: usize, reached: u32) {
    const key = files[reached].target.key;
    files[importer].targets.set(next, reached);
    if (parsed := files[importer].parsed) {
        unsafe { let cts = parsed.code.targets.sliceMut(); if (next < cts.len) cts[next].key = key; }
    }
}
pub fn shareForm(host: *const CodeHostHooks, files: []WalkedFile, first_forms: *FirstForms, index: u32, next: usize) {
    const target = files[index].codeTargets()[next];
    const path = target.key.path;
    const asked_for = files[index].targets.slice()[next];
    if (asked_for == NOT_LOADED || asked_for >= files.len) return;
    let cannot_be_read = false;
    if (parsed := files[asked_for].parsed) {
        if (pl := unsafe { parsed.payload }) { cannot_be_read = host.standsForTextThatCannotBeRead(pl); }
    }
    if (!first_forms.hasImport(path) && cannot_be_read) { return; }
    let is_code_export = false;
    if (st := target.shared_type) { is_code_export = (st == .CodeExport); }
    const reached = if (is_code_export)
        first_forms.codeExportForm(host, files, path, asked_for)
    else
        first_forms.importForm(host, target.key, asked_for);
    retargetLoad(files, index, next, reached);
}
fn isCallWithWrittenType(target: CodeTarget, builds_executable: bool): bool {
    let is_call = false;
    if (st := target.shared_type) { is_call = (st == .Call); }
    return builds_executable && is_call && target.has_loader_attribute && target.is_linked_by_bundler;
}
fn isStatementWithType(target: CodeTarget): bool {
    if (st := target.shared_type) { return st == .Statement || st == .CodeExport; }
    return false;
}
pub fn shareModulesAmongTypes(
    host: *const CodeHostHooks, files: []WalkedFile, entry_points: []const u32, builds_executable: bool,
) {
    let any_shared = false;
    for (file of files) {
        for (t of file.codeTargets()) {
            if (isStatementWithType(t) || isCallWithWrittenType(t, builds_executable)) { any_shared = true; break; }
        }
        if (any_shared) break;
    }
    if (!any_shared) return;
    let seen = List<bool>{};
    seen.resizeFill(files.len, false);
    const graph_count: usize = if (builds_executable) entry_points.len else 1;
    let g: usize = 0;
    while (g < graph_count) : (g += 1) {
        let later = Deque<u32>{};
        if (builds_executable) {
            later.pushBack(entry_points[g]);
        } else { for (ep of entry_points) later.pushBack(ep); }
        let first_forms = FirstForms{};
        while (root := later.popFront()) {
            let level = Deque<u32>{};
            level.pushBack(root);
            let loaded_together = List<u32>{};
            while (index := level.popFront()) {
                if (index >= files.len || seen.slice()[index]) continue;
                seen.set(index, true);
                loaded_together.push(index);
                const ct_len = files[index].codeTargets().len;
                let next: usize = 0;
                while (next < ct_len) : (next += 1) {
                    const target = files[index].codeTargets()[next];
                    if (isStatementWithType(target)) { shareForm(host, files, *first_forms, index, next); }
                    const reached = files[index].targets.slice()[next];
                    if (reached != NOT_LOADED) {
                        if (target.is_loaded_with_importer) {
                            level.pushBack(reached);
                        } else { later.pushBack(reached); }
                    }
                }
            }
            for (index of loaded_together.slice()) {
                const ct_len = files[index].codeTargets().len;
                let next: usize = 0;
                while (next < ct_len) : (next += 1) {
                    if (isCallWithWrittenType(files[index].codeTargets()[next], builds_executable)) {
                        shareForm(host, files, *first_forms, index, next);
                    }
                }
            }
        }
    }
}
fn isCommonJsFile(context: *const CodeLoadContext, file: *const WalkedFile): bool {
    const parsed_opt = file.parsed;
    if (parsed_opt == null) return false;
    const analysis = unsafe { parsed_opt.?.code.analyzed.analysis };
    const where_imp = context.resolver.moduleTypeWhereImported(file.target.key.path);
    return analysis.module_format == .CommonJs
        && analysis.module_formats.get(where_imp) == .CommonJs
        && context.host.loadsAsCode(file.target.key.path, file.target.key.loader);
}
pub fn shareCommonJsModules(context: *CodeLoadContext, state: *WalkState) {
    let replacements = List<U32Pair>{};
    const fs = state.files.slice();
    let form_idx: usize = 0;
    while (form_idx < fs.len) : (form_idx += 1) {
        const file = &fs[form_idx];
        if (file.target.key.loader == DEFAULT_LOADER || !isCommonJsFile(context, file)) continue;
        const key = context.canonicalKey(LoadKey{ path: file.target.key.path, loader: DEFAULT_LOADER });
        if (shared := state.lookupIndex(key, context.case_sensitivity)) {
            if (isCommonJsFile(context, &fs[shared])) {
                replacements.push(U32Pair{ a: @as(u32, @intCast(form_idx)), b: shared });
            }
        }
    }
    if (replacements.isEmpty()) return;
    let is_of_program = findFilesOfProgram(context, state);
    let active = List<U32Pair>{};
    for (rep of replacements.slice()) {
        if (rep.b < is_of_program.len() && is_of_program.slice()[rep.b]) { active.push(rep); }
    }
    if (active.isEmpty()) return;
    let files_mut = state.files.sliceMut();
    let importer: usize = 0;
    while (importer < files_mut.len) : (importer += 1) {
        const ct_len = files_mut[importer].codeTargets().len;
        let next: usize = 0;
        while (next < ct_len) : (next += 1) {
            const loaded = files_mut[importer].targets.slice()[next];
            for (rep of active.slice()) {
                if (rep.a == loaded) { retargetLoad(files_mut, @as(u32, @intCast(importer)), next, rep.b); break; }
            }
        }
    }
}
pub type BoolList = List<bool>; pub type ImportedReqList = List<ImportedRequire>;
pub type DataTextList = List<TextOfDataFile>; pub type ChangerList = List<ImportedFileChanger>;
pub type OtherTextList = List<TextOfOtherFile>; pub type AtomList = List<Atom>;
pub struct OrderedFiles {
    entries: List<CodeEntry> = List<CodeEntry>{}, entry_points: List<u32> = List<u32>{},
    parsed: List<(*ParsedCodeFile!)?> = List<(*ParsedCodeFile!)?>{}, steps: List<BoolList> = List<BoolList>{},
    ~init() {
        let es = _.entries.sliceMut();
        let i: usize = 0;
        while (i < es.len) : (i += 1) es[i].~init();
        _.entries.~init(); _.entry_points.~init();
        const ps = _.parsed.slice();
        let p: usize = 0;
        while (p < ps.len) : (p += 1) {
            if (ptr := ps[p]) { unsafe { ptr.~init(); std.heap.c_allocator.destroy(ptr); } }
        }
        _.parsed.~init();
        let st = _.steps.sliceMut();
        let s: usize = 0;
        while (s < st.len) : (s += 1) st[s].~init();
        _.steps.~init();
    }
}
pub fn orderFiles(context: *CodeLoadContext, state: *WalkState): OrderedFiles {
    let first_eps = List<u32>{};
    let other_eps = List<u32>{};
    for (ep of context.entryPoints()) {
        const key = context.canonicalKey(ep.key);
        if (idx := state.lookupIndex(key, context.case_sensitivity)) {
            if (context.runsFirst(ep.key)) {
                first_eps.push(idx);
            } else { other_eps.push(idx); }
        }
    }
    let ordered_ep_idxs = List<u32>.withCapacity(first_eps.len() + other_eps.len());
    ordered_ep_idxs.extendSlice(first_eps.slice());
    ordered_ep_idxs.extendSlice(other_eps.slice());
    shareModulesAmongTypes(&context.host, state.files.sliceMut(), ordered_ep_idxs.slice(), context.inputs.builds_executable);
    const file_count = state.files.len();
    let roots = List<u32>.withCapacity(context.entryPointCount());
    let order = List<u32>.withCapacity(file_count);
    let seen = List<bool>{};
    seen.resizeFill(file_count, false);
    let stack = List<StackFrame>{};
    let files_mut = state.files.sliceMut();
    for (ep of context.entryPoints()) {
        const key = context.canonicalKey(ep.key);
        if (root := state.lookupIndex(key, context.case_sensitivity)) {
            roots.push(root);
            if (!seen.slice()[root]) {
                seen.set(root, true);
                files_mut[root].target.key = ep.key;
                stack.push(StackFrame{ index: root, next: 0 });
            }
            while (!stack.isEmpty()) {
                const top_idx = stack.len() - 1;
                let top = &stack.sliceMut()[top_idx];
                const idx = top.index;
                const next = top.next;
                const cts = files_mut[idx].codeTargets();
                if (next < cts.len) {
                    const reached = files_mut[idx].targets.slice()[next];
                    top.next = next + 1;
                    if (reached != NOT_LOADED && reached < file_count && !seen.slice()[reached]) {
                        seen.set(reached, true);
                        files_mut[reached].target.key = cts[next].key;
                        stack.push(StackFrame{ index: reached, next: 0 });
                    }
                } else { order.push(idx); * = stack.pop(); }
            }
        }
    }
    let entry_of = List<u32>{};
    entry_of.resizeFill(file_count, 0);
    let pos: usize = 0;
    while (pos < order.len()) : (pos += 1) { entry_of.set(order.slice()[pos], @as(u32, @intCast(pos))); }
    let out_eps = List<u32>.withCapacity(roots.len());
    for (root of roots.slice()) { out_eps.push(entry_of.slice()[root]); }
    let ordered = OrderedFiles{
        entries: List<CodeEntry>.withCapacity(order.len()), entry_points: move out_eps,
        parsed: List<(*ParsedCodeFile!)?>.withCapacity(order.len()), steps: List<BoolList>.withCapacity(order.len()),
    };
    for (idx of order.slice()) {
        let file = &files_mut[idx];
        let step_list = List<bool>.withCapacity(file.codeTargets().len);
        for (ct of file.codeTargets()) { step_list.push(ct.increases_depth); }
        let targets = file.targets.cloneList();
        file.targets.clear();
        let ts = targets.sliceMut();
        let t: usize = 0;
        while (t < ts.len) : (t += 1) {
            if (ts[t] != NOT_LOADED && ts[t] < file_count) { ts[t] = entry_of.slice()[ts[t]]; }
        }
        ordered.steps.push(move step_list);
        ordered.entries.push(CodeEntry{
            key: file.target.key, host_module: file.target.host_module, role: .TypesOnly,
            package_depth: std.math.maxInt(u32), targets: move targets, side_effects: .Unspecified,
        });
        const taken_parsed = file.parsed;
        file.parsed = null;
        ordered.parsed.push(taken_parsed);
    }
    return ordered;
}
pub fn computePackageDepths(
    host: *const CodeHostHooks, entries: []const CodeEntry, entry_points: []const u32, steps: []const List<bool>,
): List<u32> {
    let depths = List<u32>{};
    depths.resizeFill(entries.len, std.math.maxInt(u32));
    let queue = Deque<DepthQueueItem>{};
    for (ep of entry_points) {
        if (ep >= entries.len) continue;
        const depth: u32 = if (host.isEvaluatedText(entries[ep].key.path)) 1 else 0;
        if (depth < depths.slice()[ep]) {
            depths.set(ep, depth);
            if (depth == 0) {
                queue.pushFront(DepthQueueItem{ index: ep, depth: depth });
            } else { queue.pushBack(DepthQueueItem{ index: ep, depth: depth }); }
        }
    }
    while (item := queue.popFront()) {
        const idx = item.index;
        const depth = item.depth;
        if (depths.slice()[idx] != depth) continue;
        const step_slice = steps[idx].slice();
        const targets = entries[idx].targets.slice();
        let at: usize = 0;
        while (at < step_slice.len && at < targets.len) : (at += 1) {
            const inc = step_slice[at];
            const target = targets[at];
            if (target >= entries.len) continue;
            const target_depth = depth + @as(u32, if (inc) 1 else 0);
            if (target_depth >= depths.slice()[target]) continue;
            depths.set(target, target_depth);
            if (inc) {
                queue.pushBack(DepthQueueItem{ index: target, depth: target_depth });
            } else { queue.pushFront(DepthQueueItem{ index: target, depth: target_depth }); }
        }
    }
    return depths;
}
pub struct CachedPackage { directory: []const u8 = "", pkg: EnclosingPackage = EnclosingPackage{}, }
pub struct CachedSideEffects { directory: []const u8 = "", effects: DeclaredSideEffects = .Unspecified, }
pub struct CopiesInSession {
    settings: List<TranspileSettings> = List<TranspileSettings>{}, packages: List<CachedPackage> = List<CachedPackage>{},
    listed: List<CachedSideEffects> = List<CachedSideEffects>{},
    fn copyToSession(
        *_, context: *const CodeLoadContext, path: []const u8, parsed: *const ParsedCodeFile, update: *EntryUpdate,
    ) {
        const analyzed = &parsed.code.analyzed;
        let found_settings: TranspileSettings? = null;
        for (s of _.settings.slice()) { if (s.id == analyzed.settings.id) { found_settings = s; break; } }
        if (fs := found_settings) {
            update.settings = fs;
        } else { _.settings.push(analyzed.settings); update.settings = analyzed.settings; }
        if (pkg := analyzed.package) {
            let cached: EnclosingPackage? = null;
            for (p of _.packages.slice()) { if (bytesEql(p.directory, pkg.directory)) { cached = p.pkg; break; } }
            if (c := cached) {
                update.package = c;
            } else { _.packages.push(CachedPackage{ directory: pkg.directory, pkg: pkg }); update.package = pkg; }
        } else { update.package = null; }
        switch (analyzed.side_effects) {
            .Unspecified => { update.side_effects = .Unspecified; },
            .None => {
                if (context.resolver.isFoundWithSideEffects(path)) {
                    update.side_effects = .Unspecified;
                } else { update.side_effects = .None; }
            },
            .Listed listed_se => {
                if (context.resolver.isFoundWithSideEffects(path)) {
                    update.side_effects = .Unspecified;
                } else {
                    let cached_se: DeclaredSideEffects? = null;
                    for (entry of _.listed.slice()) {
                        if (bytesEql(entry.directory, listed_se.directory)) { cached_se = entry.effects; break; }
                    }
                    if (c := cached_se) {
                        update.side_effects = c;
                    } else {
                        const val = DeclaredSideEffects{ Listed: listed_se };
                        _.listed.push(CachedSideEffects{ directory: listed_se.directory, effects: val });
                        update.side_effects = val;
                    }
                }
            },
        }
    }
    ~init() { _.settings.~init(); _.packages.~init(); _.listed.~init(); }
}
