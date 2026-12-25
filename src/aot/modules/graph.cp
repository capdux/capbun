// Source: bun-v1.5.0 src/aot/modules/graph.rs | Eco: decouple

import builtins_id from "../builtins/id.cp";
import ir_gen from "../ir/generated.cp";
import load_proj from "../load/project.cp";
import bindings_mod from "./bindings.cp";
import deferred_mod from "./deferred_exports.cp";
import failures_mod from "./failures.cp";
import interop_mod from "./interop.cp";
import instances_mod from "./instances.cp";
import reexport_mod from "./reexport_paths.cp";
pub const RuntimeModule = builtins_id.RuntimeModule; pub const ModuleRequestKind = ir_gen.ModuleRequestKind; pub const FileId = load_proj.FileId;
pub const Atom = bindings_mod.Atom; pub const SymbolId = bindings_mod.SymbolId; pub const ExprId = bindings_mod.ExprId; pub const FnId = u32;
pub const PatId = u32; pub const Sym = bindings_mod.Sym; pub const AccessedModule = bindings_mod.AccessedModule;
pub const AnswerMember = bindings_mod.AnswerMember; pub const ExportBinding = bindings_mod.ExportBinding;
pub const ExportLookup = bindings_mod.ExportLookup; pub const ExportOrigin = bindings_mod.ExportOrigin; pub const ExportUse = bindings_mod.ExportUse;
pub const Holder = bindings_mod.Holder; pub const ImportBinding = bindings_mod.ImportBinding; pub const ModuleExport = bindings_mod.ModuleExport;
pub const ModuleRequest = bindings_mod.ModuleRequest; pub const NO_STAR_PLACE = bindings_mod.NO_STAR_PLACE;
pub const RequiredName = bindings_mod.RequiredName; pub const SpelledModule = bindings_mod.SpelledModule;
pub const StarExport = bindings_mod.StarExport; pub const SyntheticExport = bindings_mod.SyntheticExport;
pub const SyntheticExportId = bindings_mod.SyntheticExportId; pub const ModuleFailure = failures_mod.ModuleFailure;
pub const ModuleFailureId = failures_mod.ModuleFailureId; pub const ModuleRef = failures_mod.ModuleRef;
pub const ImportSiteKind = failures_mod.ImportSiteKind; pub const ExternalKind = interop_mod.ExternalKind; pub const Interop = interop_mod.Interop;
pub const ModuleKind = interop_mod.ModuleKind; pub const InstanceLayout = instances_mod.InstanceLayout;
pub const ReexportPaths = reexport_mod.ReexportPaths;
pub const KNOWN_DEFAULT: u32 = 1;
pub const KNOWN_ES_MODULE: u32 = 2;
pub struct RangeU32 { start: u32, end: u32, }
pub union(enum) StoredSiteAnswer {
    Module: ModuleRef,
    AllModules: void,
    Candidates: RangeU32,
    Failed: ModuleFailureId,
    Erased: void,
    fn eql(other: StoredSiteAnswer): bool {
        return switch (_) {
            .Module a => switch (other) { .Module b => moduleRefEql(a, b), else => false },
            .AllModules => switch (other) { .AllModules => true, else => false },
            .Candidates a => switch (other) { .Candidates b => a.start == b.start && a.end == b.end, else => false },
            .Failed a => switch (other) { .Failed b => a.raw == b.raw, else => false },
            .Erased => switch (other) { .Erased => true, else => false },
        };
    }
}
pub union(enum) GraphCandidates { All: void, Modules: []const SpelledModule, }
pub union(enum) GraphSiteAnswer { Module: ModuleRef, Computed: GraphCandidates, Failed: ModuleFailureId, Erased: void, }
pub struct SiteKey {
    kind: u8, id: u32,
    fn cmp(other: SiteKey): std.math.Order { const k = std.math.order(_.kind, other.kind); if (k != .eq) return k; return std.math.order(_.id, other.id); }
    fn eql(other: SiteKey): bool { return _.kind == other.kind && _.id == other.id; }
}
pub struct StoredSite { referrer: ModuleRef, target: ModuleRef, is_bare: bool, }
pub enum PlanStage: u8 { Open = 0, Settled = 1, }
pub struct InnerModuleId {
    file: FileId,
    callback: FnId,
    fn cmp(other: InnerModuleId): std.math.Order { const f = std.math.order(_.file.raw, other.file.raw); if (f != .eq) return f; return std.math.order(_.callback, other.callback); }
    fn eql(other: InnerModuleId): bool { return _.file.raw == other.file.raw && _.callback == other.callback; }
}
pub struct JsxImport {
    kind: u8, id: u32,
    fn eql(other: JsxImport): bool { return _.kind == other.kind && _.id == other.id; }
}
pub struct GraphMember { kind: u8, id: u32, }
pub union(enum) GraphNamedMember { Binding: ImportBinding, Fixed: GraphMember, }
pub struct SiteEntry { site: ImportSiteKind, answer: StoredSiteAnswer, }
pub struct ImportEntry { symbol: SymbolId, binding: ImportBinding, }
pub struct MemberEntry { expr: ExprId, binding: ImportBinding, }
pub struct AccessedEntry { expr: ExprId, accessed: AccessedModule, }
pub struct FixedMemberEntry { expr: ExprId, module: ModuleRef, member: GraphMember, }
pub struct SpreadNameEntry { name: Atom, symbol: SymbolId, }
pub struct NamespaceSpreadEntry {
    expr: ExprId, names: std.array_list.Managed(SpreadNameEntry),
    ~init() { _.names.deinit(); }
}
pub struct NamedMemberEntry { module: ModuleRef, name: Atom, member: GraphNamedMember, }
pub struct JsxEntry { jsx_import: JsxImport, binding: ImportBinding, }
pub struct EvaluatingSiteEntry { key: SiteKey, site: StoredSite, }
pub struct UnreadSiteEntry { expr: ExprId, is_unread: bool, }
pub struct DestructuredHolderEntry { expr: ExprId, symbol: SymbolId, module: ModuleRef, }
pub struct PatternImportCallEntry { pat: PatId, module: ModuleRef, }
pub struct FilePairEntry { first: FileId, second: FileId, }
pub struct SymbolAtomEntry { symbol: SymbolId, name: Atom, }
pub struct FileAtomEntry { file: FileId, name: Atom, }
pub struct AtomFileEntry { name: Atom, file: FileId, }
pub struct HandedOnEntry { name: Atom, target_module: ModuleRef, target_name: Atom, }
pub struct TargetPlaceEntry { target: FileId, place: u32, }
pub struct ExternalKindEntry { importer: FileId, specifier: Atom, kind: ExternalKind, }
pub struct LoadFailureEntry { file: FileId, failure: ModuleFailureId, }
pub struct AnswerMemberEntry { expr: ExprId, answer: AnswerMember, }
pub struct SyntheticVarEntry { module: ModuleRef, name: Atom, id: SyntheticExportId, }
pub struct SpelledSiteItem { spelled: SpelledModule, kind: ImportSiteKind, }
pub struct ByteSliceOwned {
    bytes: std.array_list.Managed(u8),
    static fn initCopy(allocator: std.mem.Allocator, src: []const u8): ByteSliceOwned! {
        let buf = std.array_list.Managed(u8).init(allocator); errdefer buf.deinit(); buf.appendSlice(src)?;
        return ByteSliceOwned{ bytes: move buf };
    }
    ~init() { _.bytes.deinit(); }
}
pub struct StarNamesLeftOut {
    names: std.AutoHashMap(Atom, void),
    files: std.array_list.Managed(FileId),
    static fn init(allocator: std.mem.Allocator): StarNamesLeftOut {
        return StarNamesLeftOut{
            names: std.AutoHashMap(Atom, void).init(allocator),
            files: std.array_list.Managed(FileId).init(allocator),
        };
    }
    ~init() { _.names.deinit(); _.files.deinit(); }
}
pub struct GraphPlanState {
    stage: PlanStage,
    inner_modules: std.array_list.Managed(InnerModuleId),
    inner_requests: std.array_list.Managed(std.array_list.Managed(ModuleRequest)),
    named_members: std.array_list.Managed(NamedMemberEntry), variables: std.array_list.Managed(SyntheticVarEntry),
    seen_namespaces: std.array_list.Managed(ModuleRef), evicted_modules: std.array_list.Managed(ModuleRef), every_module_evicted: bool,
    copied_modules: std.array_list.Managed(ModuleRef), mocked_modules: std.array_list.Managed(ModuleRef), every_module_mocked: bool,
    program_modules: std.array_list.Managed(ModuleRef),
    static fn init(allocator: std.mem.Allocator): GraphPlanState {
        return GraphPlanState{
            stage: .Open,
            inner_modules: std.array_list.Managed(InnerModuleId).init(allocator),
            inner_requests: std.array_list.Managed(std.array_list.Managed(ModuleRequest)).init(allocator),
            named_members: std.array_list.Managed(NamedMemberEntry).init(allocator), variables: std.array_list.Managed(SyntheticVarEntry).init(allocator),
            seen_namespaces: std.array_list.Managed(ModuleRef).init(allocator), evicted_modules: std.array_list.Managed(ModuleRef).init(allocator),
            every_module_evicted: false, copied_modules: std.array_list.Managed(ModuleRef).init(allocator),
            mocked_modules: std.array_list.Managed(ModuleRef).init(allocator), every_module_mocked: false,
            program_modules: std.array_list.Managed(ModuleRef).init(allocator),
        };
    }
    ~init() {
        _.inner_modules.deinit(); for (*list of _.inner_requests.items) list.deinit();
        _.inner_requests.deinit(); _.named_members.deinit(); _.variables.deinit(); _.seen_namespaces.deinit();
        _.evicted_modules.deinit(); _.copied_modules.deinit(); _.mocked_modules.deinit(); _.program_modules.deinit();
    }
    fn reopen(*_) { _.stage = .Open; }
    fn settle(*_) { _.stage = .Settled; }
    fn innerModules(): []const InnerModuleId { return _.inner_modules.items; }
    static fn containsModule(list: []const ModuleRef, module: ModuleRef): bool {
        for (m of list) { if (moduleRefEql(m, module)) return true; }
        return false;
    }
    fn mayBeEvicted(module: ModuleRef): bool { return _.every_module_evicted || GraphPlanState.containsModule(_.evicted_modules.items, module); }
    fn isNamedByCopies(module: ModuleRef): bool { return GraphPlanState.containsModule(_.copied_modules.items, module); }
    fn isNamedByMock(module: ModuleRef): bool { return _.every_module_mocked || GraphPlanState.containsModule(_.mocked_modules.items, module); }
    fn isCodeOfProgram(module: ModuleRef): bool { if (_.program_modules.items.len == 0) return true; return GraphPlanState.containsModule(_.program_modules.items, module); }
}
pub struct CommonJsFacadeView {
    capturing_facades: std.array_list.Managed(FileId),
    static fn init(allocator: std.mem.Allocator): CommonJsFacadeView {
        return CommonJsFacadeView{
            capturing_facades: std.array_list.Managed(FileId).init(allocator),
        };
    }
    ~init() { _.capturing_facades.deinit(); }
    fn hasCapturingFacade(file: FileId): bool { return binarySearchFileId(_.capturing_facades.items, file) != null; }
}
pub struct FileRow {
    file: FileId, interop: Interop, runtime_module: RuntimeModule?, is_library: bool, has_dynamic_names: bool, has_top_level_await: bool,
    has_no_side_effects: bool, requests: std.array_list.Managed(ModuleRequest), sites: std.array_list.Managed(SiteEntry),
    spellings: std.array_list.Managed(SpelledModule), imports: std.array_list.Managed(ImportEntry), members: std.array_list.Managed(MemberEntry),
    accessed: std.array_list.Managed(AccessedEntry), fixed_members: std.array_list.Managed(FixedMemberEntry),
    namespaces_spread: std.array_list.Managed(NamespaceSpreadEntry), named_members: std.array_list.Managed(NamedMemberEntry),
    jsx: std.array_list.Managed(JsxEntry), namespace_values: std.array_list.Managed(ModuleRef),
    evaluating_sites: std.array_list.Managed(EvaluatingSiteEntry), unread_sites: std.array_list.Managed(UnreadSiteEntry),
    destructured_holders: std.array_list.Managed(DestructuredHolderEntry), patterns_of_import_calls: std.array_list.Managed(PatternImportCallEntry),
    members_of_import_calls: std.array_list.Managed(ExprId), owners_behind_import_calls: std.array_list.Managed(FilePairEntry),
    holders: std.array_list.Managed(Holder), holders_by_call: std.array_list.Managed(u32), holders_by_call_init: bool,
    answer_members: std.array_list.Managed(AnswerMemberEntry), names_read_on_answers: std.array_list.Managed(SymbolAtomEntry),
    exports: std.array_list.Managed(ModuleExport), ambiguous_names: std.array_list.Managed(Atom), unread_exports: std.array_list.Managed(SymbolId),
    names_left_out: std.array_list.Managed(Atom), is_left_to_loader: bool, required_names: std.array_list.Managed(RequiredName),
    names_searched_behind_stars: std.array_list.Managed(FileAtomEntry), handed_on: std.array_list.Managed(HandedOnEntry),
    named_by_stars: std.array_list.Managed(FileId), names_from_stars: std.array_list.Managed(Atom),
    names_of_unlisted_stars: std.array_list.Managed(AtomFileEntry), names_of_dynamic_stars: std.array_list.Managed(AtomFileEntry),
    names_of_dynamic_stars_init: bool, requests_by_target: std.array_list.Managed(TargetPlaceEntry), requests_by_target_init: bool,
    name_stars: std.array_list.Managed(AtomFileEntry), reaches_mock: bool,
    static fn init(allocator: std.mem.Allocator, file: FileId, interop: Interop): FileRow {
        return FileRow{
            file: file,
            interop: interop,
            runtime_module: null, is_library: false, has_dynamic_names: false, has_top_level_await: false, has_no_side_effects: false,
            requests: std.array_list.Managed(ModuleRequest).init(allocator), sites: std.array_list.Managed(SiteEntry).init(allocator),
            spellings: std.array_list.Managed(SpelledModule).init(allocator), imports: std.array_list.Managed(ImportEntry).init(allocator),
            members: std.array_list.Managed(MemberEntry).init(allocator), accessed: std.array_list.Managed(AccessedEntry).init(allocator),
            fixed_members: std.array_list.Managed(FixedMemberEntry).init(allocator),
            namespaces_spread: std.array_list.Managed(NamespaceSpreadEntry).init(allocator),
            named_members: std.array_list.Managed(NamedMemberEntry).init(allocator), jsx: std.array_list.Managed(JsxEntry).init(allocator),
            namespace_values: std.array_list.Managed(ModuleRef).init(allocator), evaluating_sites: std.array_list.Managed(EvaluatingSiteEntry).init(allocator),
            unread_sites: std.array_list.Managed(UnreadSiteEntry).init(allocator),
            destructured_holders: std.array_list.Managed(DestructuredHolderEntry).init(allocator),
            patterns_of_import_calls: std.array_list.Managed(PatternImportCallEntry).init(allocator),
            members_of_import_calls: std.array_list.Managed(ExprId).init(allocator),
            owners_behind_import_calls: std.array_list.Managed(FilePairEntry).init(allocator), holders: std.array_list.Managed(Holder).init(allocator),
            holders_by_call: std.array_list.Managed(u32).init(allocator), holders_by_call_init: false,
            answer_members: std.array_list.Managed(AnswerMemberEntry).init(allocator),
            names_read_on_answers: std.array_list.Managed(SymbolAtomEntry).init(allocator), exports: std.array_list.Managed(ModuleExport).init(allocator),
            ambiguous_names: std.array_list.Managed(Atom).init(allocator), unread_exports: std.array_list.Managed(SymbolId).init(allocator),
            names_left_out: std.array_list.Managed(Atom).init(allocator), is_left_to_loader: false,
            required_names: std.array_list.Managed(RequiredName).init(allocator),
            names_searched_behind_stars: std.array_list.Managed(FileAtomEntry).init(allocator), handed_on: std.array_list.Managed(HandedOnEntry).init(allocator),
            named_by_stars: std.array_list.Managed(FileId).init(allocator), names_from_stars: std.array_list.Managed(Atom).init(allocator),
            names_of_unlisted_stars: std.array_list.Managed(AtomFileEntry).init(allocator),
            names_of_dynamic_stars: std.array_list.Managed(AtomFileEntry).init(allocator), names_of_dynamic_stars_init: false,
            requests_by_target: std.array_list.Managed(TargetPlaceEntry).init(allocator), requests_by_target_init: false,
            name_stars: std.array_list.Managed(AtomFileEntry).init(allocator), reaches_mock: false,
        };
    }
    ~init() {
        _.requests.deinit(); _.sites.deinit(); _.spellings.deinit(); _.imports.deinit();
        _.members.deinit(); _.accessed.deinit(); _.fixed_members.deinit();
        for (*s of _.namespaces_spread.items) s.~init();
        _.namespaces_spread.deinit(); _.named_members.deinit(); _.jsx.deinit(); _.namespace_values.deinit();
        _.evaluating_sites.deinit(); _.unread_sites.deinit(); _.destructured_holders.deinit(); _.patterns_of_import_calls.deinit();
        _.members_of_import_calls.deinit(); _.owners_behind_import_calls.deinit(); _.holders.deinit(); _.holders_by_call.deinit();
        _.answer_members.deinit(); _.names_read_on_answers.deinit(); _.exports.deinit(); _.ambiguous_names.deinit();
        _.unread_exports.deinit(); _.names_left_out.deinit(); _.required_names.deinit(); _.names_searched_behind_stars.deinit();
        _.handed_on.deinit(); _.named_by_stars.deinit(); _.names_from_stars.deinit(); _.names_of_unlisted_stars.deinit();
        _.names_of_dynamic_stars.deinit(); _.requests_by_target.deinit(); _.name_stars.deinit();
    }
}
pub struct NamesByStar {
    entries: std.array_list.Managed(AtomFileEntry),
    ~init() { _.entries.deinit(); }
    fn filesThatList(name: Atom): []const AtomFileEntry { return findAllAtomFiles(_.entries.items, name); }
}
pub struct AtomTableView {
    ctx: *!?,
    bytes_fn: *const fn (*!?, Atom): []const u8,
    fn bytes(atom: Atom): []const u8 { return _.bytes_fn(_.ctx, atom); }
}
pub struct ExportUseCallback {
    ctx: *!?,
    call_fn: *const fn (*!?, FileId, *const ModuleExport): ExportUse,
    fn call(file: FileId, exp: *const ModuleExport): ExportUse { return _.call_fn(_.ctx, file, exp); }
}
pub struct RequestKeepCallback {
    ctx: *!?,
    call_fn: *const fn (*!?, ModuleRef, *const ModuleRequest): bool,
    fn call(module: ModuleRef, req: *const ModuleRequest): bool { return _.call_fn(_.ctx, module, req); }
}
pub fn retainUsedExports(exports: *std.array_list.Managed(ModuleExport), file: FileId, find_use: ExportUseCallback) {
    let write_idx: usize = 0; let read_idx: usize = 0;
    while (read_idx < exports.items.len) : (read_idx += 1) {
        let exp = exports.items[read_idx]; const use_kind = find_use.call(file, &exp);
        exp.is_read_from_object = use_kind == .ReadFromObject;
        if (use_kind != .None) { exports.items[write_idx] = exp; write_idx += 1; }
    }
    exports.items.len = write_idx;
}
fn findAllAtomFiles(entries: []const AtomFileEntry, name: Atom): []const AtomFileEntry {
    const start = partitionPointAtomFileLt(entries, name); const end = partitionPointAtomFileLe(entries, name); return entries[start..end];
}
fn partitionPointAtomFileLt(entries: []const AtomFileEntry, name: Atom): usize {
    let lo: usize = 0; let hi: usize = entries.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (entries[mid].name < name) { lo = mid + 1; } else { hi = mid; }
    }
    return lo;
}
fn partitionPointAtomFileLe(entries: []const AtomFileEntry, name: Atom): usize {
    let lo: usize = 0; let hi: usize = entries.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (entries[mid].name <= name) { lo = mid + 1; } else { hi = mid; }
    }
    return lo;
}
fn binarySearchFileId(files: []const FileId, target: FileId): usize? {
    let lo: usize = 0; let hi: usize = files.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2; const cur = files[mid].raw;
        if (cur == target.raw) return mid;
        if (cur < target.raw) { lo = mid + 1; } else { hi = mid; }
    }
    return null;
}
fn binarySearchAtom(atoms: []const Atom, target: Atom): usize? {
    let lo: usize = 0; let hi: usize = atoms.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2; const cur = atoms[mid];
        if (cur == target) return mid;
        if (cur < target) { lo = mid + 1; } else { hi = mid; }
    }
    return null;
}
fn binarySearchInner(items: []const InnerModuleId, target: InnerModuleId): usize? {
    let lo: usize = 0; let hi: usize = items.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2; const ord = items[mid].cmp(target);
        if (ord == .eq) return mid;
        if (ord == .lt) { lo = mid + 1; } else { hi = mid; }
    }
    return null;
}
fn importSiteKindKey(site: ImportSiteKind): u64 {
    const tag: u64 = switch (site) {
        .Import => 0,
        .ExportFrom => 1,
        .ExportStar => 2,
        .ImportCall => 3,
        .Require => 4,
        .RequireResolve => 5,
        .ImportMetaRequire => 6,
        .ImportMetaResolve => 7,
        .MockModule => 8,
        .ImportByTestRunner => 9,
        .RequireByTestRunner => 10,
    };
    const payload: u64 = switch (site) {
        .Import v => v,
        .ExportFrom v => v,
        .ExportStar v => v,
        .ImportCall v => v,
        .Require v => v,
        .RequireResolve v => v,
        .ImportMetaRequire v => v,
        .ImportMetaResolve v => v,
        .MockModule v => v,
        .ImportByTestRunner v => v,
        .RequireByTestRunner v => v,
    };
    return (tag << 32) | payload;
}
fn moduleRefEql(a: ModuleRef, b: ModuleRef): bool {
    return switch (a) {
        .File fa => switch (b) { .File fb => fa.raw == fb.raw, else => false },
        .Inner ia => switch (b) { .Inner ib => ia.file.raw == ib.file.raw && ia.callback == ib.callback, else => false },
        .Facade fa => switch (b) { .Facade fb => fa.raw == fb.raw, else => false },
        .Check fa => switch (b) { .Check fb => fa.raw == fb.raw, else => false },
        .Runtime ra => switch (b) { .Runtime rb => ra == rb, else => false },
        .External ea => switch (b) { .External eb => ea.importer.raw == eb.importer.raw && ea.specifier == eb.specifier && ea.type_attribute == eb.type_attribute, else => false },
    };
}
fn isAmong(files: []const FileId, module: ModuleRef): bool {
    if (files.len == 0) return false;
    return switch (module) {
        .File f => binarySearchFileId(files, f) != null,
        .Inner inner => binarySearchFileId(files, inner.file) != null,
        .Facade f => binarySearchFileId(files, f) != null,
        .Check f => binarySearchFileId(files, f) != null,
        .Runtime => false,
        .External => false,
    };
}
fn spelledIn(row: *const FileRow, range: RangeU32): []const SpelledModule {
    const start = @as(usize, range.start); const end = @as(usize, range.end); return row.spellings.items[start..end];
}
fn addSeenNamespaces(row: *const FileRow, seen: *std.array_list.Managed(ModuleRef))! {
    seen.appendSlice(row.namespace_values.items)?;
    for (entry of row.sites.items) {
        const is_import_call = switch (entry.site) { .ImportCall => true, else => false, };
        if (!is_import_call) continue;
        switch (entry.answer) {
            .Module m => seen.append(m)?,
            .Candidates range => {
                const slice = spelledIn(row, range); for (sp of slice) seen.append(sp.module)?;
            },
            else => {},
        }
    }
    for (exp of row.exports.items) {
        switch (exp.binding) {
            .Namespace ns => seen.append(ns.module)?,
            else => {},
        }
    }
}
fn compareCodeUnits(a: []const u8, b: []const u8): std.math.Order { return std.mem.order(u8, a, b); }
fn lessThanFileId(_: void, a: FileId, b: FileId): bool { return a.raw < b.raw; }
fn lessThanU32(_: void, a: u32, b: u32): bool { return a < b; }
fn lessThanInner(_: void, a: InnerModuleId, b: InnerModuleId): bool { return a.cmp(b) == .lt; }
fn lessThanTargetPlace(_: void, a: TargetPlaceEntry, b: TargetPlaceEntry): bool {
    if (a.target.raw != b.target.raw) return a.target.raw < b.target.raw; return a.place < b.place;
}
fn lessThanAtomFile(_: void, a: AtomFileEntry, b: AtomFileEntry): bool { if (a.name != b.name) return a.name < b.name; return a.file.raw < b.file.raw; }
fn lessThanSiteEntry(_: void, a: SiteEntry, b: SiteEntry): bool { return importSiteKindKey(a.site) < importSiteKindKey(b.site); }
fn lessThanExternalKind(_: void, a: ExternalKindEntry, b: ExternalKindEntry): bool {
    if (a.importer.raw != b.importer.raw) return a.importer.raw < b.importer.raw; return a.specifier < b.specifier;
}
fn lessThanRuntimeModule(_: void, a: RuntimeModule, b: RuntimeModule): bool { return @intFromEnum(a) < @intFromEnum(b); }
fn dedupFileIds(list: *std.array_list.Managed(FileId)) {
    if (list.items.len <= 1) return; let w: usize = 1; let r: usize = 1;
    while (r < list.items.len) : (r += 1) {
        if (list.items[r].raw != list.items[w - 1].raw) { list.items[w] = list.items[r]; w += 1; }
    }
    list.items.len = w;
}
fn dedupU32(list: *std.array_list.Managed(u32)) {
    if (list.items.len <= 1) return; let w: usize = 1; let r: usize = 1;
    while (r < list.items.len) : (r += 1) {
        if (list.items[r] != list.items[w - 1]) { list.items[w] = list.items[r]; w += 1; }
    }
    list.items.len = w;
}
fn dedupRuntimeModules(list: *std.array_list.Managed(RuntimeModule)) {
    if (list.items.len <= 1) return; let w: usize = 1; let r: usize = 1;
    while (r < list.items.len) : (r += 1) {
        if (list.items[r] != list.items[w - 1]) { list.items[w] = list.items[r]; w += 1; }
    }
    list.items.len = w;
}
struct SccResult {
    component_of: std.array_list.Managed(u32),
    components: std.array_list.Managed(std.array_list.Managed(usize)),
    ~init() { _.component_of.deinit(); for (*comp of _.components.items) comp.deinit(); _.components.deinit(); }
}
struct SccFrame { node: usize, edge_idx: usize, }
fn computeScc(allocator: std.mem.Allocator, edges: []const std.array_list.Managed(u32)): SccResult! {
    const n = edges.len; let component_of = std.array_list.Managed(u32).init(allocator); errdefer component_of.deinit(); component_of.resize(n)?;
    for (*slot of component_of.items) slot.* = 0; let components = std.array_list.Managed(std.array_list.Managed(usize)).init(allocator);
    errdefer { for (*c of components.items) c.deinit(); components.deinit(); }
    let indices = std.array_list.Managed(u32).init(allocator); defer indices.deinit(); indices.resize(n)?; const UNVISITED: u32 = std.math.maxInt(u32);
    for (*slot of indices.items) slot.* = UNVISITED; let lowlink = std.array_list.Managed(u32).init(allocator); defer lowlink.deinit();
    lowlink.resize(n)?; for (*slot of lowlink.items) slot.* = 0; let on_stack = std.array_list.Managed(bool).init(allocator); defer on_stack.deinit();
    on_stack.resize(n)?; for (*slot of on_stack.items) slot.* = false; let stack = std.array_list.Managed(usize).init(allocator); defer stack.deinit();
    let call_stack = std.array_list.Managed(SccFrame).init(allocator); defer call_stack.deinit(); let next_index: u32 = 0; let start_node: usize = 0;
    while (start_node < n) : (start_node += 1) {
        if (indices.items[start_node] != UNVISITED) continue; indices.items[start_node] = next_index; lowlink.items[start_node] = next_index; next_index += 1;
        stack.append(start_node)?; on_stack.items[start_node] = true;
        call_stack.append(SccFrame{ node: start_node, edge_idx: 0 })?;
        while (call_stack.items.len > 0) {
            const top_idx = call_stack.items.len - 1; const v = call_stack.items[top_idx].node; const ei = call_stack.items[top_idx].edge_idx;
            if (ei < edges[v].items.len) {
                call_stack.items[top_idx].edge_idx = ei + 1; const w = @as(usize, edges[v].items[ei]);
                if (indices.items[w] == UNVISITED) {
                    indices.items[w] = next_index; lowlink.items[w] = next_index; next_index += 1; stack.append(w)?; on_stack.items[w] = true;
                    call_stack.append(SccFrame{ node: w, edge_idx: 0 })?;
                } else if (on_stack.items[w]) {
                    if (indices.items[w] < lowlink.items[v]) { lowlink.items[v] = indices.items[w]; }
                }
            } else {
                call_stack.items.len -= 1;
                if (call_stack.items.len > 0) {
                    const parent = call_stack.items[call_stack.items.len - 1].node;
                    if (lowlink.items[v] < lowlink.items[parent]) { lowlink.items[parent] = lowlink.items[v]; }
                }
                if (lowlink.items[v] == indices.items[v]) {
                    const comp_id: u32 = @intCast(components.items.len); let comp = std.array_list.Managed(usize).init(allocator);
                    errdefer comp.deinit();
                    while (stack.items.len > 0) {
                        const w = stack.items[stack.items.len - 1]; stack.items.len -= 1; on_stack.items[w] = false; component_of.items[w] = comp_id; comp.append(w)?;
                        if (w == v) break;
                    }
                    components.append(move comp)?;
                }
            }
        }
    }
    return SccResult{
        component_of: move component_of,
        components: move components,
    };
}
struct RequestKey {
    target: ModuleRef, form_tag: u8,
    fn eql(other: RequestKey): bool { return _.form_tag == other.form_tag && moduleRefEql(_.target, other.target); }
}
fn requestFormTag(req: ModuleRequest): u8 {
    return switch (req.form) { .Import => 0, .Require => 1, .Runtime => 2, };
}
fn findRequestPlace(list: []const ModuleRequest, key: RequestKey): usize? {
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        const cur = RequestKey{ target: list[i].target, form_tag: requestFormTag(list[i]) };
        if (cur.eql(key)) return i;
    }
    return null;
}
fn starExportMax(a: StarExport, b: StarExport): StarExport { return if (@intFromEnum(a) >= @intFromEnum(b)) a else b; }
pub struct ModuleGraph {
    allocator: std.mem.Allocator,
    row_by_file: std.array_list.Managed(u32?), rows: std.array_list.Managed(FileRow), record_files: std.array_list.Managed(FileId),
    left_out_files: std.array_list.Managed(FileId), placeholder_files: std.array_list.Managed(FileId),
    left_out_inner_modules: std.array_list.Managed(InnerModuleId), other_modules: std.array_list.Managed(ModuleRef),
    external_kinds: std.array_list.Managed(ExternalKindEntry), runs_code_out_of_sight: bool, synthetic_exports: std.array_list.Managed(SyntheticExport),
    errors: std.array_list.Managed(ModuleFailure), failures: std.array_list.Managed(ModuleFailure),
    load_failures: std.array_list.Managed(LoadFailureEntry), files_that_sites_name: std.array_list.Managed(bool),
    mocked_library_modules: std.array_list.Managed(RuntimeModule),
    commonjs_exports: CommonJsFacadeView,
    plan: GraphPlanState,
    reexport_paths: ReexportPaths,
    data_linked_by_names_alone: std.array_list.Managed(FileId), forms_require_checks_first: std.array_list.Managed(FilePairEntry),
    module_forms: std.array_list.Managed(FileId), folders_of_databases: std.array_list.Managed(FileId),
    star_names_left_out: StarNamesLeftOut,
    names_laid_on_object_prototype: std.array_list.Managed(ByteSliceOwned),
    enums_stored_into: std.AutoHashMap(Sym, void),
    static fn init(allocator: std.mem.Allocator, file_count: usize): ModuleGraph! {
        let row_by_file = std.array_list.Managed(u32?).init(allocator); errdefer row_by_file.deinit(); row_by_file.resize(file_count)?;
        for (*slot of row_by_file.items) slot.* = null;
        return ModuleGraph{
            allocator: allocator,
            row_by_file: move row_by_file,
            rows: std.array_list.Managed(FileRow).init(allocator), record_files: std.array_list.Managed(FileId).init(allocator),
            left_out_files: std.array_list.Managed(FileId).init(allocator), placeholder_files: std.array_list.Managed(FileId).init(allocator),
            left_out_inner_modules: std.array_list.Managed(InnerModuleId).init(allocator), other_modules: std.array_list.Managed(ModuleRef).init(allocator),
            external_kinds: std.array_list.Managed(ExternalKindEntry).init(allocator), runs_code_out_of_sight: false,
            synthetic_exports: std.array_list.Managed(SyntheticExport).init(allocator), errors: std.array_list.Managed(ModuleFailure).init(allocator),
            failures: std.array_list.Managed(ModuleFailure).init(allocator), load_failures: std.array_list.Managed(LoadFailureEntry).init(allocator),
            files_that_sites_name: std.array_list.Managed(bool).init(allocator), mocked_library_modules: std.array_list.Managed(RuntimeModule).init(allocator),
            commonjs_exports: CommonJsFacadeView.init(allocator),
            plan: GraphPlanState.init(allocator),
            reexport_paths: ReexportPaths.init(allocator),
            data_linked_by_names_alone: std.array_list.Managed(FileId).init(allocator),
            forms_require_checks_first: std.array_list.Managed(FilePairEntry).init(allocator), module_forms: std.array_list.Managed(FileId).init(allocator),
            folders_of_databases: std.array_list.Managed(FileId).init(allocator),
            star_names_left_out: StarNamesLeftOut.init(allocator),
            names_laid_on_object_prototype: std.array_list.Managed(ByteSliceOwned).init(allocator),
            enums_stored_into: std.AutoHashMap(Sym, void).init(allocator),
        };
    }
    ~init() {
        _.row_by_file.deinit(); for (*r of _.rows.items) r.~init();
        _.rows.deinit(); _.record_files.deinit(); _.left_out_files.deinit(); _.placeholder_files.deinit();
        _.left_out_inner_modules.deinit(); _.other_modules.deinit(); _.external_kinds.deinit(); _.synthetic_exports.deinit();
        _.errors.deinit(); _.failures.deinit(); _.load_failures.deinit(); _.files_that_sites_name.deinit();
        _.mocked_library_modules.deinit(); _.commonjs_exports.~init(); _.plan.~init(); _.reexport_paths.~init();
        _.data_linked_by_names_alone.deinit(); _.forms_require_checks_first.deinit(); _.module_forms.deinit(); _.folders_of_databases.deinit();
        _.star_names_left_out.~init(); for (*b of _.names_laid_on_object_prototype.items) b.~init();
        _.names_laid_on_object_prototype.deinit(); _.enums_stored_into.deinit();
    }
    fn findRowIndex(file: FileId): usize? {
        const idx = @as(usize, file.raw); if (idx >= _.row_by_file.items.len) return null;
        if (row_idx := _.row_by_file.items[idx]) { return @as(usize, row_idx); }
        return null;
    }
    fn findRow(file: FileId): (*const FileRow)? {
        if (idx := _.findRowIndex(file)) { const items = _.rows.items; return &items[idx]; }
        return null;
    }
    fn row(file: FileId): *const FileRow { return _.findRow(file) ?? @panic("a file without a module record"); }
    fn kind(file: FileId): ModuleKind { return _.row(file).interop.kind; }
    fn interop(module: ModuleRef): Interop {
        return switch (module) {
            .File f => _.row(f).interop,
            .Inner => Interop.INNER_MODULE,
            .Facade f => {
                if (_.commonjs_exports.hasCapturingFacade(f)) { let base = Interop.ES_MODULE; base.export_rule = _.row(f).interop.export_rule; return base; }
                return Interop.ES_MODULE;
            },
            .Check => Interop.ES_MODULE,
            .Runtime => Interop.RUNTIME,
            .External => {
                const ext_kind = _.externalKind(module) ?? .UncompiledCode; return Interop.ofExternal(ext_kind);
            },
        };
    }
    fn importerOfExternal(importer: FileId, specifier: Atom): FileId { * = specifier; return importer; }
    fn runsCodeOutOfSight(): bool { return _.runs_code_out_of_sight; }
    fn importersOfUncompiledCode(allocator: std.mem.Allocator): (std.array_list.Managed(FileId))! {
        let importers = std.array_list.Managed(FileId).init(allocator); errdefer importers.deinit();
        for (entry of _.external_kinds.items) {
            if (entry.kind == .UncompiledCode) { importers.append(entry.importer)?; }
        }
        const empty_ctx: void = undefined; std.mem.sort(FileId, importers.items, empty_ctx, lessThanFileId); dedupFileIds(&importers); return move importers;
    }
    fn externalKind(module: ModuleRef): ExternalKind? {
        const ext = switch (module) { .External e => e, else => return null, };
        const items = _.external_kinds.items; let lo: usize = 0; let hi: usize = items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2; const cur = items[mid];
            if (cur.importer.raw == ext.importer.raw && cur.specifier == ext.specifier) { return cur.kind; }
            if (cur.importer.raw < ext.importer.raw || (cur.importer.raw == ext.importer.raw && cur.specifier < ext.specifier)) { lo = mid + 1; } else { hi = mid; }
        }
        return null;
    }
    fn requests(file: FileId): []const ModuleRequest { return _.row(file).requests.items; }
    fn requestPlaces(*_, importer: FileId, target: FileId): ([]const TargetPlaceEntry)! {
        const row_idx = _.findRowIndex(importer) ?? @panic("a file without a module record"); const r = &_.rows.items[row_idx];
        if (!r.requests_by_target_init) {
            r.requests_by_target.clearRetainingCapacity(); let i: u32 = 0;
            while (i < r.requests.items.len) : (i += 1) {
                const req = r.requests.items[i];
                switch (req.target) {
                    .File t => r.requests_by_target.append(TargetPlaceEntry{ target: t, place: i })?,
                    .Facade t => r.requests_by_target.append(TargetPlaceEntry{ target: t, place: i })?,
                    else => {},
                }
            }
            const empty_ctx: void = undefined; std.mem.sort(TargetPlaceEntry, r.requests_by_target.items, empty_ctx, lessThanTargetPlace);
            r.requests_by_target_init = true;
        }
        const by_target = r.requests_by_target.items; let lo: usize = 0; let hi: usize = by_target.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (by_target[mid].target.raw < target.raw) { lo = mid + 1; } else { hi = mid; }
        }
        let end = lo;
        while (end < by_target.len && by_target[end].target.raw == target.raw) : (end += 1) {}
        return by_target[lo..end];
    }
    fn requestsTransitively(allocator: std.mem.Allocator, importer: FileId, target: FileId): bool! {
        let left = std.array_list.Managed(FileId).init(allocator); defer left.deinit(); let reached = std.AutoHashMap(u32, void).init(allocator);
        defer reached.deinit(); left.append(importer)?;
        while (left.items.len > 0) {
            const file = left.items[left.items.len - 1]; left.items.len -= 1; if (file.raw == target.raw) return true; if (reached.contains(file.raw)) continue;
            if (r := _.findRow(file)) {
                reached.put(file.raw, {})?;
                for (req of r.requests.items) {
                    switch (req.target) {
                        .File next_f => left.append(next_f)?,
                        .Facade next_f => left.append(next_f)?,
                        else => {},
                    }
                }
            }
        }
        return false;
    }
    fn siteAnswer(file: FileId, site: ImportSiteKind): GraphSiteAnswer { return _.findSiteAnswer(file, site) ?? @panic("no live import site at this node"); }
    fn findSiteAnswer(file: FileId, site: ImportSiteKind): GraphSiteAnswer? {
        const r = _.findRow(file) ?? return null; const sites = r.sites.items; const target_key = importSiteKindKey(site); let lo: usize = 0;
        let hi: usize = sites.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2; const cur_key = importSiteKindKey(sites[mid].site);
            if (cur_key == target_key) {
                return switch (sites[mid].answer) {
                    .Module m => GraphSiteAnswer{ .Module = m },
                    .AllModules => GraphSiteAnswer{ .Computed = GraphCandidates{ .All = {} } },
                    .Candidates range => GraphSiteAnswer{ .Computed = GraphCandidates{ .Modules = spelledIn(r, range) } },
                    .Failed f => GraphSiteAnswer{ .Failed = f },
                    .Erased => GraphSiteAnswer{ .Erased = {} },
                };
            }
            if (cur_key < target_key) { lo = mid + 1; } else { hi = mid; }
        }
        return null;
    }
    fn importBinding(file: FileId, symbol: SymbolId): ImportBinding {
        const imports = _.row(file).imports.items;
        if (imports.len == 0) return ImportBinding{ .Local = {} };
        const first = imports[0].symbol; const last = imports[imports.len - 1].symbol;
        if (symbol < first || symbol > last) return ImportBinding{ .Local = {} };
        const direct = @as(usize, symbol - first);
        if (direct < imports.len && imports[direct].symbol == symbol) { return imports[direct].binding; }
        let lo: usize = 0; let hi: usize = imports.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2; const cur = imports[mid].symbol;
            if (cur == symbol) return imports[mid].binding;
            if (cur < symbol) { lo = mid + 1; } else { hi = mid; }
        }
        return ImportBinding{ .Local = {} };
    }
    fn memberBinding(file: FileId, member: ExprId): ImportBinding? {
        const r = _.row(file); const members = r.members.items; let lo: usize = 0; let hi: usize = members.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2; const cur = members[mid].expr;
            if (cur == member) {
                const acc = r.accessed.items[mid].accessed; const is_ns = acc.request_kind == .Import || _.interop(acc.module).kind != .CommonJs;
                return if (is_ns) members[mid].binding else null;
            }
            if (cur < member) { lo = mid + 1; } else { hi = mid; }
        }
        return null;
    }
    fn isMemberOfImport(file: FileId, member: ExprId): bool {
        const accessed = _.row(file).accessed.items; let lo: usize = 0; let hi: usize = accessed.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2; const cur = accessed[mid].expr;
            if (cur == member) return accessed[mid].accessed.request_kind == .Import;
            if (cur < member) { lo = mid + 1; } else { hi = mid; }
        }
        return false;
    }
    fn findModuleAccessed(file: FileId, member: ExprId): ModuleRef? {
        const accessed = _.row(file).accessed.items; let lo: usize = 0; let hi: usize = accessed.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2; const cur = accessed[mid].expr;
            if (cur == member) return accessed[mid].accessed.module;
            if (cur < member) { lo = mid + 1; } else { hi = mid; }
        }
        return null;
    }
    fn findStoredSite(file: FileId, key: SiteKey): StoredSite? {
        const r = _.findRow(file) ?? return null; const sites = r.evaluating_sites.items; let lo: usize = 0; let hi: usize = sites.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2; const ord = sites[mid].key.cmp(key);
            if (ord == .eq) return sites[mid].site;
            if (ord == .lt) { lo = mid + 1; } else { hi = mid; }
        }
        return null;
    }
    fn holders(file: FileId): []const Holder { std.debug.assert(_.plan.stage != .Open); return _.row(file).holders.items; }
    fn jsxBinding(file: FileId, jsx_import: JsxImport): ImportBinding {
        for (entry of _.row(file).jsx.items) { if (entry.jsx_import.eql(jsx_import)) return entry.binding; }
        @panic("a JSX import that is not in use");
    }
    fn leaveOutFiles(*_, files: []const FileId)! {
        for (*r of _.rows.items) { r.has_no_side_effects = false; }
        if (files.len == 0) { _.plan.settle(); return; }
        _.plan.reopen(); let placeholders = _.findPlaceholderFiles(files)?; _.placeholder_files.deinit(); _.placeholder_files = move placeholders;
        _.passRequestsThrough(files)?; _.left_out_files.clearRetainingCapacity(); _.left_out_files.appendSlice(files)?;
        for (*r of _.rows.items) {
            let ew: usize = 0;
            for (exp of r.exports.items) {
                const leads = switch (exp.binding) {
                    .Variable sym => isAmong(files, ModuleRef{ .File = sym.file }),
                    .Synthetic id => isAmong(files, _.synthetic_exports.items[id.raw].module),
                    .Namespace ns => isAmong(files, ns.module),
                    .Indirect ind => isAmong(files, ind.module),
                };
                if (!leads) { r.exports.items[ew] = exp; ew += 1; }
            }
            r.exports.items.len = ew; let rw: usize = 0;
            for (req_name of r.required_names.items) {
                if (!isAmong(files, req_name.module)) { r.required_names.items[rw] = req_name; rw += 1; }
            }
            r.required_names.items.len = rw;
        }
        for (file of _.placeholder_files.items) {
            const idx = _.findRowIndex(file) ?? @panic("a placeholder has a row"); const r = &_.rows.items[idx];
            r.exports.clearRetainingCapacity(); r.required_names.clearRetainingCapacity(); r.has_top_level_await = false;
        }
        let rec_w: usize = 0;
        for (f of _.record_files.items) {
            if (binarySearchFileId(files, f) == null || binarySearchFileId(_.placeholder_files.items, f) != null) { _.record_files.items[rec_w] = f; rec_w += 1; }
        }
        _.record_files.items.len = rec_w; let oth_w: usize = 0;
        for (m of _.other_modules.items) {
            const keep = switch (m) { .External ext => binarySearchFileId(files, ext.importer) == null, else => true, };
            if (keep) { _.other_modules.items[oth_w] = m; oth_w += 1; }
        }
        _.other_modules.items.len = oth_w; _.plan.settle();
    }
    fn limitRequests(*_, keeps: RequestKeepCallback) {
        _.plan.reopen();
        for (*r of _.rows.items) {
            const module = ModuleRef{ .File = r.file };
            let rw: usize = 0;
            for (req of r.requests.items) {
                if (keeps.call(module, &req)) { r.requests.items[rw] = req; rw += 1; }
            }
            r.requests.items.len = rw; let nw: usize = 0;
            for (req_name of r.required_names.items) {
                const is_ext = switch (req_name.module) { .External => true, else => false, };
                let keep_name = !is_ext;
                if (is_ext) {
                    for (req of r.requests.items) {
                        if (moduleRefEql(req.target, req_name.module)) { keep_name = true; break; }
                    }
                }
                if (keep_name) { r.required_names.items[nw] = req_name; nw += 1; }
            }
            r.required_names.items.len = nw;
        }
        let i: usize = 0;
        while (i < _.plan.inner_modules.items.len && i < _.plan.inner_requests.items.len) : (i += 1) {
            const inner = _.plan.inner_modules.items[i];
            const module = ModuleRef{ .Inner = .{ file: inner.file, callback: inner.callback } };
            const reqs = &_.plan.inner_requests.items[i]; let rw: usize = 0;
            for (req of reqs.items) {
                if (keeps.call(module, &req)) { reqs.items[rw] = req; rw += 1; }
            }
            reqs.items.len = rw;
        }
    }
    fn addImports(*_, imports: []const struct { importer: FileId, target: ModuleRef })! {
        _.plan.reopen();
        for (pair of imports) {
            const idx = _.findRowIndex(pair.importer) ?? @panic("an importer has a row"); const reqs = &_.rows.items[idx].requests; let asked = false;
            for (req of reqs.items) {
                if (moduleRefEql(req.target, pair.target) && req.kind() == .Import) { asked = true; break; }
            }
            if (!asked) { reqs.append(ModuleRequest.importRequest(pair.target))?; }
        }
    }
    fn leaveOutInnerModules(*_, modules: []const ModuleRef)! {
        let left_out = std.array_list.Managed(InnerModuleId).init(_.allocator); errdefer left_out.deinit();
        for (m of modules) {
            switch (m) {
                .Inner inner => left_out.append(InnerModuleId{ file: inner.file, callback: inner.callback })?,
                else => {},
            }
        }
        const empty_ctx: void = undefined; std.mem.sort(InnerModuleId, left_out.items, empty_ctx, lessThanInner);
        for (*r of _.rows.items) {
            let rw: usize = 0;
            for (req of r.requests.items) {
                const keep = switch (req.target) {
                    .Inner inner => binarySearchInner(left_out.items, InnerModuleId{ file: inner.file, callback: inner.callback }) == null,
                    else => true,
                };
                if (keep) { r.requests.items[rw] = req; rw += 1; }
            }
            r.requests.items.len = rw;
        }
        for (*reqs of _.plan.inner_requests.items) {
            let rw: usize = 0;
            for (req of reqs.items) {
                const keep = switch (req.target) {
                    .Inner inner => binarySearchInner(left_out.items, InnerModuleId{ file: inner.file, callback: inner.callback }) == null,
                    else => true,
                };
                if (keep) { reqs.items[rw] = req; rw += 1; }
            }
            reqs.items.len = rw;
        }
        _.plan.reopen(); _.left_out_inner_modules.deinit(); _.left_out_inner_modules = move left_out;
    }
    fn findPlaceholderFiles(left_out_files: []const FileId): (std.array_list.Managed(FileId))! {
        let imported = std.array_list.Managed(std.array_list.Managed(u32)).init(_.allocator);
        defer { for (*list of imported.items) list.deinit(); imported.deinit(); }
        let r_idx: usize = 0;
        while (r_idx < _.rows.items.len) : (r_idx += 1) { imported.append(std.array_list.Managed(u32).init(_.allocator))?; }
        for (r of _.rows.items) {
            if (imp_idx := _.findRowIndex(r.file)) {
                for (req of r.requests.items) {
                    if (req.kind() != .Import) continue;
                    switch (req.target) {
                        .File target => {
                            if (t_idx := _.findRowIndex(target)) { imported.items[imp_idx].append(@intCast(t_idx))?; }
                        },
                        else => {},
                    }
                }
            }
        }
        let ii: usize = 0;
        while (ii < _.plan.inner_modules.items.len && ii < _.plan.inner_requests.items.len) : (ii += 1) {
            const inner_file = _.plan.inner_modules.items[ii].file;
            if (imp_idx := _.findRowIndex(inner_file)) {
                for (req of _.plan.inner_requests.items[ii].items) {
                    if (req.kind() != .Import) continue;
                    switch (req.target) {
                        .File target => {
                            if (t_idx := _.findRowIndex(target)) { imported.items[imp_idx].append(@intCast(t_idx))?; }
                        },
                        else => {},
                    }
                }
            }
        }
        let scc = computeScc(_.allocator, imported.items)?; defer scc.~init(); let has_running = std.array_list.Managed(bool).init(_.allocator);
        defer has_running.deinit(); has_running.resize(scc.components.items.len)?; for (*slot of has_running.items) slot.* = false; let ri: usize = 0;
        while (ri < _.rows.items.len) : (ri += 1) {
            const comp = @as(usize, scc.component_of.items[ri]);
            if (binarySearchFileId(left_out_files, _.rows.items[ri].file) == null) { has_running.items[comp] = true; }
        }
        let result = std.array_list.Managed(FileId).init(_.allocator); errdefer result.deinit();
        for (file of left_out_files) {
            if (idx := _.findRowIndex(file)) {
                const comp = @as(usize, scc.component_of.items[idx]);
                if (has_running.items[comp]) { result.append(file)?; }
            }
        }
        return move result;
    }
    fn isPlaceholder(file: FileId): bool { return _.placeholder_files.items.len > 0 && binarySearchFileId(_.placeholder_files.items, file) != null; }
    fn findForwardedRequests(left_out_files: []const FileId): (std.AutoHashMap(u32, std.array_list.Managed(ModuleRequest)))! {
        let files = std.array_list.Managed(FileId).init(_.allocator); defer files.deinit(); let nodes = std.AutoHashMap(u32, u32).init(_.allocator);
        defer nodes.deinit();
        for (file of left_out_files) {
            if (_.findRowIndex(file) != null && !_.isPlaceholder(file)) { const node_id: u32 = @intCast(files.items.len); files.append(file)?; nodes.put(file.raw, node_id)?; }
        }
        let edges = std.array_list.Managed(std.array_list.Managed(u32)).init(_.allocator);
        defer { for (*e of edges.items) e.deinit(); edges.deinit(); }
        for (file of files.items) {
            let e_list = std.array_list.Managed(u32).init(_.allocator); errdefer e_list.deinit();
            for (req of _.requests(file)) {
                if (req.kind() != .Import) continue;
                switch (req.target) {
                    .File target => {
                        if (nid := nodes.get(target.raw)) { e_list.append(nid)?; }
                    },
                    else => {},
                }
            }
            const empty_ctx: void = undefined; std.mem.sort(u32, e_list.items, empty_ctx, lessThanU32); dedupU32(&e_list); edges.append(move e_list)?;
        }
        let scc = computeScc(_.allocator, edges.items)?; defer scc.~init();
        let passed_on = std.array_list.Managed(std.array_list.Managed(ModuleRequest)).init(_.allocator);
        defer { for (*p of passed_on.items) p.deinit(); passed_on.deinit(); }
        let pi: usize = 0;
        while (pi < files.items.len) : (pi += 1) { passed_on.append(std.array_list.Managed(ModuleRequest).init(_.allocator))?; }
        let pending = std.array_list.Managed(ModuleRequest).init(_.allocator); defer pending.deinit();
        for (comp of scc.components.items) {
            for (node of comp.items) {
                let found = std.array_list.Managed(ModuleRequest).init(_.allocator); errdefer found.deinit();
                let met = std.array_list.Managed(ModuleRef).init(_.allocator); defer met.deinit(); let seen = std.AutoHashMap(usize, void).init(_.allocator);
                defer seen.deinit();
                seen.put(node, {})?;
                pending.clearRetainingCapacity(); const node_reqs = _.requests(files.items[node]); let ri = node_reqs.len;
                while (ri > 0) {
                    ri -= 1;
                    if (node_reqs[ri].kind() == .Import) { pending.append(node_reqs[ri])?; }
                }
                while (pending.items.len > 0) {
                    const req = pending.items[pending.items.len - 1]; pending.items.len -= 1; let next_opt: u32? = null;
                    switch (req.target) {
                        .File target => { next_opt = nodes.get(target.raw); },
                        else => {},
                    }
                    if (next := next_opt) {
                        const next_u = @as(usize, next);
                        if (scc.component_of.items[next_u] == scc.component_of.items[node]) {
                            if (!seen.contains(next_u)) {
                                seen.put(next_u, {})?;
                                const next_reqs = _.requests(files.items[next_u]); let nri = next_reqs.len;
                                while (nri > 0) {
                                    nri -= 1;
                                    if (next_reqs[nri].kind() == .Import) { pending.append(next_reqs[nri])?; }
                                }
                            }
                        } else {
                            for (more_req of passed_on.items[next_u].items) {
                                if (!GraphPlanState.containsModule(met.items, more_req.target)) { met.append(more_req.target)?; found.append(more_req)?; }
                            }
                        }
                    } else {
                        const skip = switch (req.target) { .External ext => binarySearchFileId(left_out_files, ext.importer) != null, else => false, };
                        if (!skip && !GraphPlanState.containsModule(met.items, req.target)) {
                            met.append(req.target)?; let clean = req;
                            clean.star_export = .None; clean.star_place = NO_STAR_PLACE; found.append(clean)?;
                        }
                    }
                }
                passed_on.items[node].deinit(); passed_on.items[node] = move found;
            }
        }
        let map = std.AutoHashMap(u32, std.array_list.Managed(ModuleRequest)).init(_.allocator);
        errdefer { let it = map.valueIterator(); while (val := it.next()) val.deinit(); map.deinit(); }
        let fi: usize = 0;
        while (fi < files.items.len) : (fi += 1) {
            let copied = std.array_list.Managed(ModuleRequest).init(_.allocator); errdefer copied.deinit();
            copied.appendSlice(passed_on.items[fi].items)?; map.put(files.items[fi].raw, move copied)?;
        }
        return move map;
    }
    fn passRequestsThrough(*_, left_out_files: []const FileId)! {
        let passed_on_by = _.findForwardedRequests(left_out_files)?;
        defer { let it = passed_on_by.valueIterator(); while (val := it.next()) val.deinit(); passed_on_by.deinit(); }
        let total = _.rows.items.len + _.plan.inner_requests.items.len;
        let lists = std.array_list.Managed(std.array_list.Managed(ModuleRequest)).init(_.allocator);
        errdefer { for (*l of lists.items) l.deinit(); lists.deinit(); }
        lists.ensureTotalCapacity(total)?; let idx: usize = 0;
        while (idx < total) : (idx += 1) {
            const written = if (idx < _.rows.items.len) _.rows.items[idx].requests.items else _.plan.inner_requests.items[idx - _.rows.items.len].items;
            let passed_on = std.array_list.Managed(ModuleRequest).init(_.allocator); errdefer passed_on.deinit();
            passed_on.ensureTotalCapacity(written.len)?; let dedup_active = false;
            for (req of written) {
                const skip_req = switch (req.target) {
                    .File t => binarySearchFileId(left_out_files, t) != null && req.kind() == .Require,
                    .Inner inner => binarySearchFileId(left_out_files, inner.file) != null && req.kind() == .Require,
                    .External ext => binarySearchFileId(left_out_files, ext.importer) != null,
                    else => false,
                };
                if (skip_req) continue; let more_opt: (*const std.array_list.Managed(ModuleRequest))? = null;
                switch (req.target) {
                    .File t => { more_opt = passed_on_by.getPtr(t.raw); },
                    else => {},
                }
                if (more := more_opt) {
                    dedup_active = true;
                    for (m_req of more.items) {
                        const key = RequestKey{ target: m_req.target, form_tag: requestFormTag(m_req) };
                        if (findRequestPlace(passed_on.items, key) == null) { passed_on.append(m_req)?; }
                    }
                    continue;
                }
                if (!dedup_active) { passed_on.append(req)?; continue; }
                const key = RequestKey{ target: req.target, form_tag: requestFormTag(req) };
                if (place := findRequestPlace(passed_on.items, key)) {
                    passed_on.items[place].star_export = starExportMax(passed_on.items[place].star_export, req.star_export);
                    if (req.star_place < passed_on.items[place].star_place) { passed_on.items[place].star_place = req.star_place; }
                } else { passed_on.append(req)?; }
            }
            lists.append(move passed_on)?;
        }
        let ri: usize = 0;
        while (ri < _.rows.items.len) : (ri += 1) {
            _.rows.items[ri].requests.deinit(); _.rows.items[ri].requests = move lists.items[ri];
            lists.items[ri] = std.array_list.Managed(ModuleRequest).init(_.allocator);
        }
        let ii: usize = 0;
        while (ii < _.plan.inner_requests.items.len) : (ii += 1) {
            const src_i = _.rows.items.len + ii; _.plan.inner_requests.items[ii].deinit(); _.plan.inner_requests.items[ii] = move lists.items[src_i];
            lists.items[src_i] = std.array_list.Managed(ModuleRequest).init(_.allocator);
        }
        lists.deinit();
    }
    fn isLeftOut(module: ModuleRef): bool {
        const is_inner_left_out = switch (module) {
            .Inner inner => binarySearchInner(_.left_out_inner_modules.items, InnerModuleId{ file: inner.file, callback: inner.callback }) != null,
            else => false,
        };
        return is_inner_left_out || isAmong(_.left_out_files.items, module);
    }
    fn limitExports(*_, find_use: ExportUseCallback) {
        for (*r of _.rows.items) { retainUsedExports(&r.exports, r.file, find_use); }
    }
    fn importBindings(file: FileId): []const ImportEntry { return _.row(file).imports.items; }
    fn jsxBindings(file: FileId): []const JsxEntry { return _.row(file).jsx.items; }
    fn exports(file: FileId): []const ModuleExport { return _.row(file).exports.items; }
    fn ambiguousNames(file: FileId): []const Atom { return _.row(file).ambiguous_names.items; }
    fn namesLeftOut(file: FileId): []const Atom { return _.row(file).names_left_out.items; }
    fn unreadExports(file: FileId): []const SymbolId { return _.row(file).unread_exports.items; }
    fn findExport(module: ModuleRef, name: Atom, atoms: AtomTableView): ExportLookup {
        const file = switch (module) {
            .File f => f,
            else => return ExportLookup{ .Unknown = {} },
        };
        const r = _.row(file);
        if (!r.interop.hasExportTable()) return ExportLookup{ .Unknown = {} };
        const exps = r.exports.items; const name_bytes = atoms.bytes(name); let lo: usize = 0; let hi: usize = exps.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2; const ord = compareCodeUnits(atoms.bytes(exps[mid].name), name_bytes);
            if (ord == .eq) {
                const exp = exps[mid];
                return switch (exp.origin) {
                    .Star st => if (st.can_be_ambiguous) ExportLookup{ .Unknown = {} } else ExportLookup{ .Found = exp.binding },
                    .Own => ExportLookup{ .Found = exp.binding },
                };
            }
            if (ord == .lt) { lo = mid + 1; } else { hi = mid; }
        }
        _.assertListsExportIfItHasIt(r.file, name);
        if (name == KNOWN_ES_MODULE) return ExportLookup{ .Unknown = {} };
        if (r.has_dynamic_names && name != KNOWN_DEFAULT) return ExportLookup{ .Unknown = {} };
        return ExportLookup{ .Absent = {} };
    }
    fn takesExportFromStar(file: FileId, name: Atom, atoms: AtomTableView): bool {
        const exps = _.row(file).exports.items; const name_bytes = atoms.bytes(name); let lo: usize = 0; let hi: usize = exps.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2; const ord = compareCodeUnits(atoms.bytes(exps[mid].name), name_bytes);
            if (ord == .eq) {
                return switch (exps[mid].origin) { .Own => false, .Star => true, };
            }
            if (ord == .lt) { lo = mid + 1; } else { hi = mid; }
        }
        return false;
    }
    fn listsExport(module: ModuleRef, name: Atom, atoms: AtomTableView): bool {
        const file = switch (module) { .File f => f, else => return false, };
        const r = _.row(file); let is_listed = false;
        if (r.interop.hasExportTable()) {
            const exps = r.exports.items; const name_bytes = atoms.bytes(name); let lo: usize = 0; let hi: usize = exps.len;
            while (lo < hi) {
                const mid = lo + (hi - lo) / 2; const ord = compareCodeUnits(atoms.bytes(exps[mid].name), name_bytes);
                if (ord == .eq) { is_listed = true; break; }
                if (ord == .lt) { lo = mid + 1; } else { hi = mid; }
            }
        }
        if (!is_listed) { _.assertListsExportIfItHasIt(file, name); }
        return is_listed;
    }
    fn leavesOutStarNames(file: FileId): bool { return binarySearchFileId(_.star_names_left_out.files.items, file) != null; }
    fn assertListsExportIfItHasIt(file: FileId, name: Atom) { std.debug.assert(!_.star_names_left_out.names.contains(name) || !_.leavesOutStarNames(file)); }
    fn requiredNames(file: FileId): []const RequiredName { return _.row(file).required_names.items; }
    fn namespaceValues(file: FileId): []const ModuleRef { return _.row(file).namespace_values.items; }
    fn namesSearchedBehindStars(file: FileId): []const FileAtomEntry { return _.row(file).names_searched_behind_stars.items; }
    fn holdsMockInVariable(file: FileId): bool {
        const is_prog = switch (_.kind(file)) {
            .SourceText => _.plan.isCodeOfProgram(ModuleRef{ .File = file }),
            .CommonJs => true,
            .Data => true,
            else => false,
        };
        return is_prog && !_.isLibrary(file) && _.plan.isNamedByMock(ModuleRef{ .File = file });
    }
    fn reachesMock(file: FileId): bool {
        return _.row(file).reaches_mock || _.plan.isNamedByMock(ModuleRef{ .File = file });
    }
    fn filesNamedByStars(file: FileId): []const FileId { return _.row(file).named_by_stars.items; }
    fn listNamesByStar(allocator: std.mem.Allocator, file: FileId): NamesByStar! {
        let names = std.array_list.Managed(AtomFileEntry).init(allocator); errdefer names.deinit();
        for (star of _.filesNamedByStars(file)) {
            if (!_.row(star).interop.hasExportTable()) continue;
            for (exp of _.exports(star)) {
                if (_.isBroughtByStar(file, exp.name)) {
                    names.append(AtomFileEntry{ name: exp.name, file: star })?;
                }
            }
        }
        const empty_ctx: void = undefined; std.mem.sort(AtomFileEntry, names.items, empty_ctx, lessThanAtomFile);
        return NamesByStar{ entries: move names };
    }
    fn isBroughtByStar(file: FileId, name: Atom): bool { return binarySearchAtom(_.row(file).names_from_stars.items, name) != null; }
    fn unlistedStarsThatBring(file: FileId, name: Atom): []const AtomFileEntry { return findAllAtomFiles(_.row(file).names_of_unlisted_stars.items, name); }
    fn dynamicStarsThatList(*_, file: FileId, name: Atom): ([]const AtomFileEntry)! {
        const idx = _.findRowIndex(file) ?? @panic("a file without a module record");
        if (!_.rows.items[idx].names_of_dynamic_stars_init) {
            let dyn_list = std.array_list.Managed(AtomFileEntry).init(_.allocator); errdefer dyn_list.deinit();
            for (req of _.rows.items[idx].requests.items) {
                switch (req.target) {
                    .File star => {
                        if (req.isDynamicStarExport() && _.hasDynamicNames(star) && _.row(star).interop.hasExportTable()) {
                            for (exp of _.row(star).exports.items) {
                                dyn_list.append(AtomFileEntry{ name: exp.name, file: star })?;
                            }
                        }
                    },
                    else => {},
                }
            }
            const empty_ctx: void = undefined; std.mem.sort(AtomFileEntry, dyn_list.items, empty_ctx, lessThanAtomFile);
            _.rows.items[idx].names_of_dynamic_stars.deinit(); _.rows.items[idx].names_of_dynamic_stars = move dyn_list;
            _.rows.items[idx].names_of_dynamic_stars_init = true;
        }
        return findAllAtomFiles(_.rows.items[idx].names_of_dynamic_stars.items, name);
    }
    fn namesFromStars(file: FileId): []const Atom { return _.row(file).names_from_stars.items; }
    fn namesHandedOn(file: FileId): []const HandedOnEntry { return _.row(file).handed_on.items; }
    fn findWhatHandsOnNames(file: FileId, name: Atom): HandedOnEntry? {
        const handed = _.row(file).handed_on.items; let lo: usize = 0; let hi: usize = handed.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2; const cur = handed[mid].name;
            if (cur == name) return handed[mid];
            if (cur < name) { lo = mid + 1; } else { hi = mid; }
        }
        return null;
    }
    fn mockedLibraryModules(): []const RuntimeModule { return _.mocked_library_modules.items; }
    fn isLaidOnObjectPrototype(name: []const u8): bool {
        const laid = _.names_laid_on_object_prototype.items; let lo: usize = 0; let hi: usize = laid.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2; const ord = std.mem.order(u8, laid[mid].bytes.items, name);
            if (ord == .eq) return true;
            if (ord == .lt) { lo = mid + 1; } else { hi = mid; }
        }
        return false;
    }
    fn foldersOfDatabases(): []const FileId { return _.folders_of_databases.items; }
    fn formsRequireChecksFirst(module: ModuleRef): []const FilePairEntry {
        const file = switch (module) { .File f => f, else => return _.forms_require_checks_first.items[0..0], };
        const forms = _.forms_require_checks_first.items; let lo: usize = 0; let hi: usize = forms.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (forms[mid].first.raw < file.raw) { lo = mid + 1; } else { hi = mid; }
        }
        let end = lo;
        while (end < forms.len && forms[end].first.raw == file.raw) : (end += 1) {}
        return forms[lo..end];
    }
    fn isModuleForm(file: FileId): bool { return binarySearchFileId(_.module_forms.items, file) != null; }
    fn mayTypedFormAnswerImport(module: ModuleRef): bool {
        const imported = switch (module) { .File f => f, else => return false, };
        let file = imported;
        if (_.isModuleForm(imported)) {
            for (pair of _.forms_require_checks_first.items) {
                if (pair.second.raw == imported.raw) { file = pair.first; break; }
            }
        }
        if (r := _.findRow(file)) { if (r.interop.kind == .Data) return false; }
        const forms = _.formsRequireChecksFirst(ModuleRef{ .File = file });
        for (pair of forms) {
            if (r2 := _.findRow(pair.second)) { if (r2.interop.kind == .Data) return true; }
        }
        return false;
    }
    fn isEveryExportAskedFor(module: ModuleRef): bool {
        if (_.plan.mayBeEvicted(module) || _.plan.isNamedByCopies(module)) return true;
        return switch (module) { .File f => if (r := _.findRow(f)) r.is_left_to_loader else false, else => false, };
    }
    fn syntheticExport(id: SyntheticExportId): *const SyntheticExport { const items = _.synthetic_exports.items; return &items[id.raw]; }
    fn lazyExport(binding: ExportBinding): SyntheticExport? {
        const id = switch (binding) { .Synthetic s => s, else => return null, };
        const exp = _.syntheticExport(id).*;
        return switch (exp.module) { .Runtime m => if (exp.name != KNOWN_DEFAULT && deferred_mod.mirrorsAnObject(m)) exp else null, else => null, };
    }
    fn syntheticExports(): []const SyntheticExport { return _.synthetic_exports.items; }
    fn getErrors(): []const ModuleFailure { return _.errors.items; }
    fn failure(id: ModuleFailureId): *const ModuleFailure { const items = _.failures.items; return &items[id.raw]; }
    fn getFailures(): []const ModuleFailure { return _.failures.items; }
    fn loadFailure(file: FileId): ModuleFailureId? {
        const items = _.load_failures.items; let lo: usize = 0; let hi: usize = items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2; const cur = items[mid].file.raw;
            if (cur == file.raw) return items[mid].failure;
            if (cur < file.raw) { lo = mid + 1; } else { hi = mid; }
        }
        return null;
    }
    fn isFoundByComputedNamesAlone(file: FileId): bool {
        const r = _.findRow(file) ?? return false;
        const is_prog = r.interop.kind == .Data || _.plan.isCodeOfProgram(ModuleRef{ .File = file });
        const idx = @as(usize, file.raw); const is_named = idx < _.files_that_sites_name.items.len && _.files_that_sites_name.items[idx];
        return is_prog && !is_named;
    }
    fn findFilesNamedByLoadSites(allocator: std.mem.Allocator): (std.array_list.Managed(FileId))! {
        let files = std.array_list.Managed(FileId).init(allocator); errdefer files.deinit();
        for (r of _.rows.items) {
            for (entry of r.sites.items) {
                const is_resolve = switch (entry.site) { .RequireResolve => true, .ImportMetaResolve => true, else => false, };
                if (is_resolve) continue;
                switch (entry.answer) {
                    .Module m => {
                        switch (m) {
                            .File f => files.append(f)?,
                            else => {},
                        }
                    },
                    .Candidates range => {
                        const slice = spelledIn(&r, range);
                        for (sp of slice) {
                            switch (sp.module) {
                                .File f => files.append(f)?,
                                else => {},
                            }
                        }
                    },
                    else => {},
                }
            }
        }
        const empty_ctx: void = undefined; std.mem.sort(FileId, files.items, empty_ctx, lessThanFileId); dedupFileIds(&files); return move files;
    }
    fn recordFiles(): []const FileId { return _.record_files.items; }
    fn otherModules(): []const ModuleRef { return _.other_modules.items; }
    fn hasRecord(file: FileId): bool { return _.findRowIndex(file) != null; }
    fn isLibrary(file: FileId): bool { return _.row(file).is_library; }
    fn runtimeModule(file: FileId): RuntimeModule? { return _.row(file).runtime_module; }
    fn hasTopLevelAwait(file: FileId): bool { return _.row(file).has_top_level_await; }
    fn hasNoSideEffects(file: FileId): bool { return _.row(file).has_no_side_effects; }
    fn hasDynamicNames(file: FileId): bool { return _.row(file).has_dynamic_names; }
    fn finish(*_)! {
        let seen_namespaces = std.array_list.Managed(ModuleRef).init(_.allocator); defer seen_namespaces.deinit();
        const empty_ctx: void = undefined; let idx: usize = 0;
        while (idx < _.rows.items.len) : (idx += 1) {
            const r = &_.rows.items[idx]; _.plan.named_members.appendSlice(r.named_members.items)?;
            r.named_members.clearRetainingCapacity(); addSeenNamespaces(r, &seen_namespaces)?;
            std.mem.sort(SiteEntry, r.sites.items, empty_ctx, lessThanSiteEntry); const file_idx = @as(usize, r.file.raw);
            if (file_idx < _.row_by_file.items.len) { _.row_by_file.items[file_idx] = @intCast(idx); }
        }
        _.record_files.clearRetainingCapacity();
        for (r of _.rows.items) { _.record_files.append(r.file)?; }
        _.plan.variables.clearRetainingCapacity(); let si: u32 = 0;
        while (si < _.synthetic_exports.items.len) : (si += 1) {
            const exp = _.synthetic_exports.items[si];
            _.plan.variables.append(SyntheticVarEntry{
                module: exp.module,
                name: exp.name,
                id: SyntheticExportId{ raw: si },
            })?;
        }
        for (m of seen_namespaces.items) {
            if (!GraphPlanState.containsModule(_.plan.seen_namespaces.items, m)) { _.plan.seen_namespaces.append(m)?; }
        }
        std.mem.sort(ExternalKindEntry, _.external_kinds.items, empty_ctx, lessThanExternalKind);
        std.mem.sort(RuntimeModule, _.mocked_library_modules.items, empty_ctx, lessThanRuntimeModule); dedupRuntimeModules(&_.mocked_library_modules);
        let forms = _.listModuleForms()?; _.module_forms.deinit(); _.module_forms = move forms; _.plan.settle();
    }
    fn listModuleForms(): (std.array_list.Managed(FileId))! {
        let forms = std.array_list.Managed(FileId).init(_.allocator); errdefer forms.deinit();
        for (pair of _.forms_require_checks_first.items) {
            const is_cjs = if (r1 := _.findRow(pair.first)) r1.interop.kind == .CommonJs else false;
            const is_esm = if (r2 := _.findRow(pair.second)) r2.interop.kind == .SourceText else false;
            if (is_cjs && is_esm) { forms.append(pair.second)?; }
        }
        const empty_ctx: void = undefined; std.mem.sort(FileId, forms.items, empty_ctx, lessThanFileId); dedupFileIds(&forms); return move forms;
    }
    fn namesLeftToLoader(allocator: std.mem.Allocator, file: FileId): (std.array_list.Managed(SpelledSiteItem))! {
        let out = std.array_list.Managed(SpelledSiteItem).init(allocator); errdefer out.deinit();
        if (r := _.findRow(file)) {
            for (entry of r.sites.items) {
                switch (entry.answer) {
                    .Candidates range => {
                        const slice = spelledIn(r, range);
                        for (sp of slice) {
                            if (sp.is_left_to_loader) {
                                out.append(SpelledSiteItem{ spelled: sp, kind: entry.site })?;
                            }
                        }
                    },
                    else => {},
                }
            }
        }
        return move out;
    }
}
