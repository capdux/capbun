// Source: bun-v1.5.0 src/aot/modules/exports.rs | Eco: decouple
import builtins_id from "../builtins/id.cp";
import load_proj from "../load/project.cp";
import bindings_mod from "./bindings.cp";
import failures_mod from "./failures.cp";
import imports_mod from "./imports.cp";
import interop_mod from "./interop.cp";
import requests_mod from "./requests.cp";

pub const RuntimeModule = builtins_id.RuntimeModule;
pub const FileId = load_proj.FileId;
pub const Atom = bindings_mod.Atom;
pub const SymbolId = bindings_mod.SymbolId;
pub const Sym = bindings_mod.Sym;
pub const ExportBinding = bindings_mod.ExportBinding;
pub const ExportOrigin = bindings_mod.ExportOrigin;
pub const ModuleExport = bindings_mod.ModuleExport;
pub const RequiredName = bindings_mod.RequiredName;
pub const SyntheticExportId = bindings_mod.SyntheticExportId;
pub const NamespaceBindingData = bindings_mod.NamespaceBindingData;
pub const ModuleNameData = bindings_mod.ModuleNameData;
pub const ExportStatement = failures_mod.ExportStatement;
pub const FailureOrder = failures_mod.FailureOrder;
pub const ModuleFailureKind = failures_mod.ModuleFailureKind;
pub const ModuleRef = failures_mod.ModuleRef;
pub const PendingFailure = failures_mod.PendingFailure;
pub const WrittenPart = failures_mod.WrittenPart;
pub const ExportFailureData = failures_mod.ExportFailureData;
pub const ExportMayBeAbsentData = failures_mod.ExportMayBeAbsentData;
pub const ImportPhase = interop_mod.ImportPhase;
pub const RangeU32 = requests_mod.RangeU32;
pub const ScannedSite = imports_mod.ScannedSite;
pub const FileScanView = imports_mod.FileScanView;
pub const MockedModules = imports_mod.MockedModules;
pub const SyntheticExportLookup = imports_mod.SyntheticExportLookup;
pub const ModuleAtomKey = imports_mod.ModuleAtomKey;
pub const KNOWN_DEFAULT: u32 = 1;
pub const NO_TABLE: u32 = 0xFFFF_FFFF;
pub const LEADS_NOWHERE: u32 = 0xFFFF_FFFF;

// ---------------------------------------------------------------------------
// Core Resolution, Requirement, ResolvedName, NodeKey (1:1 with exports.rs)
// ---------------------------------------------------------------------------

pub struct RuntimeMemberRes { module: RuntimeModule, name: Atom }

pub struct DynamicStarRes { module: FileId, name: Atom }

pub struct UnloadableRes { importer: FileId, site: u32 }

pub union(enum) Resolution {
    Variable: Sym,
    Namespace: NamespaceBindingData,
    RuntimeMember: RuntimeMemberRes,
    Synthetic: ModuleNameData,
    LiveName: ModuleNameData,
    DynamicStar: DynamicStarRes,
    Unloadable: UnloadableRes,
    NotFound: void,
    Ambiguous: void,
    fn isBinding(): bool {
        return switch (_) {
            .DynamicStar, .Unloadable, .NotFound, .Ambiguous => false,
            .Variable, .Namespace, .RuntimeMember, .Synthetic, .LiveName => true,
        };
    }
    fn eql(other: Resolution): bool {
        return switch (_) {
            .Variable a => switch (other) { .Variable b => a.eql(b), else => false },
            .Namespace a => switch (other) { .Namespace b => a.module.eql(b.module) && a.phase == b.phase, else => false },
            .RuntimeMember a => switch (other) { .RuntimeMember b => a.module == b.module && a.name == b.name, else => false },
            .Synthetic a => switch (other) { .Synthetic b => a.module.eql(b.module) && a.name == b.name, else => false },
            .LiveName a => switch (other) { .LiveName b => a.module.eql(b.module) && a.name == b.name, else => false },
            .DynamicStar a => switch (other) { .DynamicStar b => a.module.raw == b.module.raw && a.name == b.name, else => false },
            .Unloadable a => switch (other) { .Unloadable b => a.importer.raw == b.importer.raw && a.site == b.site, else => false },
            .NotFound => switch (other) { .NotFound => true, else => false },
            .Ambiguous => switch (other) { .Ambiguous => true, else => false },
        };
    }
}

pub union(enum) Requirement {
    None: void,
    Name: RequiredName,
    NameOfMocks: RequiredName,
    fn eql(other: Requirement): bool {
        return switch (_) {
            .None => switch (other) { .None => true, else => false },
            .Name a => switch (other) { .Name b => reqNameEql(a, b), else => false },
            .NameOfMocks a => switch (other) { .NameOfMocks b => reqNameEql(a, b), else => false },
        };
    }
}

fn reqNameEql(a: RequiredName, b: RequiredName): bool {
    return a.module.eql(b.module) && a.name == b.name && a.is_found_unless_mocked == b.is_found_unless_mocked;
}

pub struct ResolvedName {
    resolution: Resolution, requirement: Requirement,
    static fn new(resolution: Resolution): ResolvedName {
        const req: Requirement = switch (resolution) {
            .DynamicStar ds => Requirement{ .Name = RequiredName.new(ModuleRef{ .File = ds.module }, ds.name) },
            .LiveName ln => Requirement{ .Name = RequiredName.new(ln.module, ln.name) },
            else => Requirement{ .None = undefined },
        };
        return ResolvedName{ resolution: resolution, requirement: req };
    }
    fn requiredName(): RequiredName? {
        return switch (_.requirement) { .None => null, .Name n => n, .NameOfMocks n => n };
    }
    fn canBeAmbiguous(): bool {
        const existence = ResolvedName.new(_.resolution).requiredName();
        const actual = _.requiredName();
        if (existence == null && actual == null) return false;
        if (existence == null || actual == null) return true;
        return !reqNameEql(actual.?, existence.?);
    }
    fn eql(other: ResolvedName): bool { return _.resolution.eql(other.resolution) && _.requirement.eql(other.requirement); }
}

pub struct NodeKey {
    file: FileId, name: Atom,
    fn eql(other: NodeKey): bool { return _.file.raw == other.file.raw && _.name == other.name; }
}

pub struct NodeKeyU64 {
    static fn pack(key: NodeKey): u64 { return ((key.file.raw as u64) << 32) | (key.name as u64); }
}

// ---------------------------------------------------------------------------
// Export entries & CommonJS import descriptors
// ---------------------------------------------------------------------------

pub struct IndirectEntryData { site: u32, name: Atom, written: WrittenPart? }

pub struct ImportedNamespaceEntryData { site: u32, phase: ImportPhase }

pub union(enum) ExportEntry { Local: SymbolId, Indirect: IndirectEntryData, Namespace: u32, ImportedNamespace: ImportedNamespaceEntryData }

pub struct OwnExportEntry { name: Atom, entry: ExportEntry }

pub struct ExportEntries {
    file: FileId, own: std.array_list.Managed(OwnExportEntry), stars: std.array_list.Managed(u32), drops_absent_exports: bool,
    static fn init(alloc: std.mem.Allocator, file: FileId, drops_absent: bool): ExportEntries {
        return ExportEntries{
            file: file, own: std.array_list.Managed(OwnExportEntry).init(alloc), stars: std.array_list.Managed(u32).init(alloc),
            drops_absent_exports: drops_absent,
        };
    }
    ~init() { _.own.deinit(); _.stars.deinit(); }
}

pub struct CommonJsImport { importer: FileId, exporter: FileId, name: Atom }

pub struct WrittenImport { imported: CommonJsImport, written: WrittenPart, asked_by: ExportStatement?, is_dropped_if_absent: bool }

pub struct CollectedEntries {
    tables: std.array_list.Managed(ExportEntries), commonjs_imports: std.array_list.Managed(WrittenImport),
    commonjs_namespace_loads: std.array_list.Managed(FileId),
    static fn init(alloc: std.mem.Allocator): CollectedEntries {
        return CollectedEntries{
            tables: std.array_list.Managed(ExportEntries).init(alloc),
            commonjs_imports: std.array_list.Managed(WrittenImport).init(alloc),
            commonjs_namespace_loads: std.array_list.Managed(FileId).init(alloc),
        };
    }
    ~init() {
        for (*t of _.tables.items) { t.~init(); }
        _.tables.deinit(); _.commonjs_imports.deinit(); _.commonjs_namespace_loads.deinit();
    }
}

// ---------------------------------------------------------------------------
// Decoupled host views (for ModuleSet, CommonJsTexts, CommonJsNames, AskedNames)
// ---------------------------------------------------------------------------

pub struct CommonJsNamesView {
    ctx: *!?, find_fn: *const fn(*!?, ModuleRef, Atom): Resolution?, is_copied_fn: *const fn(*!?, ModuleRef, Atom): bool,
    is_hidden_fn: *const fn(*!?, ModuleRef, Atom): bool, may_lack_fn: *const fn(*!?, ModuleRef, Atom): bool,
    static fn empty(): CommonJsNamesView {
        return CommonJsNamesView{
            ctx: null, find_fn: defaultCjsFind, is_copied_fn: defaultCjsFalse, is_hidden_fn: defaultCjsFalse,
            may_lack_fn: defaultCjsFalse,
        };
    }
    fn find(module: ModuleRef, name: Atom): Resolution? { return _.find_fn(_.ctx, module, name); }
    fn isCopied(module: ModuleRef, name: Atom): bool { return _.is_copied_fn(_.ctx, module, name); }
    fn isHidden(module: ModuleRef, name: Atom): bool { return _.is_hidden_fn(_.ctx, module, name); }
    fn mayLack(module: ModuleRef, name: Atom): bool { return _.may_lack_fn(_.ctx, module, name); }
}

fn defaultCjsFind(_: *!?, _: ModuleRef, _: Atom): Resolution? { return null; }

fn defaultCjsFalse(_: *!?, _: ModuleRef, _: Atom): bool { return false; }

pub struct ExportsHostView {
    ctx: *!?, scan_of_fn: *const fn(*!?, FileId): FileScanView, module_is_uncompiled_code_fn: *const fn(*!?, ModuleRef): bool,
    module_table_file_fn: *const fn(*!?, ModuleRef): FileId?, module_find_commonjs_file_fn: *const fn(*!?, ModuleRef): FileId?,
    runtime_is_es_module_fn: *const fn(*!?, RuntimeModule): bool,
    runtime_has_object_replacing_ns_fn: *const fn(*!?, RuntimeModule): bool,
    commonjs_may_end_without_fn: *const fn(*!?, ModuleRef, Atom): bool,
    resolve_commonjs_names_fn: *const fn(*!?, *const ExportTables): CommonJsNamesView,
    atom_bytes_fn: *const fn(*!?, Atom): []const u8,
    find_asked_names_fn: (*const fn(*!?, std.mem.Allocator, usize, []const FileId, []const DynamicStarTargets): AskedNamesState!std.mem.Allocator.Error)?,
}

// ---------------------------------------------------------------------------
// Identity & binding comparison (1:1 with exports.rs)
// ---------------------------------------------------------------------------

pub fn capturedResolution(host: *const ExportsHostView, module: ModuleRef, name: Atom): Resolution {
    return switch (module) {
        .Runtime rt => if (host.runtime_is_es_module_fn(host.ctx, rt))
            Resolution{ .LiveName = ModuleNameData{ module: module, name: name } }
        else
            Resolution{ .RuntimeMember = RuntimeMemberRes{ module: rt, name: name } },
        .File, .External => if (host.module_is_uncompiled_code_fn(host.ctx, module))
            Resolution{ .LiveName = ModuleNameData{ module: module, name: name } }
        else
            Resolution{ .Synthetic = ModuleNameData{ module: module, name: name } },
        .Inner => Resolution{ .Synthetic = ModuleNameData{ module: module, name: name } },
        .Facade f => Resolution{
            .Synthetic = ModuleNameData{ module: ModuleRef{ .File = f }, name: name },
        },
        .Check => Resolution{ .NotFound = undefined },
    };
}

fn importedNamespaceResolution(host: *const ExportsHostView, module: ModuleRef, phase: ImportPhase): Resolution {
    switch (module) {
        .Runtime rt => {
            if (host.runtime_has_object_replacing_ns_fn(host.ctx, rt)) {
                return Resolution{
                    .RuntimeMember = RuntimeMemberRes{ module: rt, name: KNOWN_DEFAULT },
                };
            }
        },
        else => {},
    }
    return Resolution{
        .Namespace = NamespaceBindingData{ module: module, phase: phase },
    };
}
enum Identity: u8 { Same = 0, Different = 1, Unknown = 2 }

fn compareModuleIdentity(a: ModuleRef, b: ModuleRef): Identity {
    if (a.eql(b)) return .Same;
    switch (a) {
        .External ea => switch (b) {
            .External eb => { if (ea.specifier == eb.specifier) return .Unknown; return .Different; },
            else => return .Different,
        },
        else => return .Different,
    }
}

fn compareBindings(a: Resolution, b: Resolution): Identity {
    const a_is_live = switch (a) { .LiveName => true, else => false };
    const b_is_live = switch (b) { .LiveName => true, else => false };
    if (a_is_live && !a.eql(b) && b.isBinding()) return .Unknown;
    if (b_is_live && !a.eql(b) && a.isBinding()) return .Unknown;
    switch (a) {
        .Synthetic sa => switch (b) {
            .Synthetic sb => { if (sa.name == sb.name) return compareModuleIdentity(sa.module, sb.module); return .Different; },
            else => {},
        },
        .Namespace na => switch (b) {
            .Namespace nb => { if (na.phase == nb.phase) return compareModuleIdentity(na.module, nb.module); return .Different; },
            else => {},
        },
        else => {},
    }
    return if (a.eql(b)) .Same else .Different;
}

// ---------------------------------------------------------------------------
// Summary lattice (1:1 with exports.rs)
// ---------------------------------------------------------------------------

struct Summary {
    binding: Resolution, provider: Resolution, has_unresolved_identity: bool, ends_in_file_that_may_be_mocked: bool,
    may_be_settled_by_mock: bool, has_unmocked_provider: bool,
    static fn empty(): Summary {
        return Summary{
            binding: Resolution{ .NotFound = undefined },
            provider: Resolution{ .NotFound = undefined },
            has_unresolved_identity: false, ends_in_file_that_may_be_mocked: false, may_be_settled_by_mock: false,
            has_unmocked_provider: false,
        };
    }
    fn eql(other: Summary): bool {
        return _.binding.eql(other.binding)
            && _.provider.eql(other.provider)
            && _.has_unresolved_identity == other.has_unresolved_identity
            && _.ends_in_file_that_may_be_mocked == other.ends_in_file_that_may_be_mocked
            && _.may_be_settled_by_mock == other.may_be_settled_by_mock
            && _.has_unmocked_provider == other.has_unmocked_provider;
    }
    fn join(other: Summary, key: NodeKey): Summary {
        const not_found = Resolution{ .NotFound = undefined };
        let identity: Identity = if (_.binding.eql(not_found) || other.binding.eql(not_found))
            .Same
        else
            compareBindings(_.binding, other.binding);
        const ends_mocked = _.ends_in_file_that_may_be_mocked || other.ends_in_file_that_may_be_mocked;
        const settled_mock = _.may_be_settled_by_mock || other.may_be_settled_by_mock;
        if (identity == .Different && (ends_mocked || settled_mock) && _.binding.isBinding() && other.binding.isBinding()) {
            identity = .Unknown;
        }
        const binding: Resolution = switch (identity) {
            .Different => Resolution{ .Ambiguous = undefined },
            .Same, .Unknown => if (_.binding.eql(not_found)) other.binding else _.binding,
        };
        const dynamic_star = Resolution{
            .DynamicStar = DynamicStarRes{ module: key.file, name: key.name },
        };
        const provider: Resolution = if (other.provider.eql(not_found) || _.provider.eql(other.provider))
            _.provider
        else if (_.provider.eql(not_found))
            other.provider
        else
            dynamic_star;
        const joined = Summary{
            binding: binding, provider: provider,
            has_unresolved_identity: _.has_unresolved_identity || other.has_unresolved_identity || identity == .Unknown,
            ends_in_file_that_may_be_mocked: ends_mocked, may_be_settled_by_mock: settled_mock,
            has_unmocked_provider: _.has_unmocked_provider || other.has_unmocked_provider,
        };
        let self_cmp = _;
        self_cmp.may_be_settled_by_mock = settled_mock;
        let other_cmp = other;
        other_cmp.may_be_settled_by_mock = settled_mock;
        const adds_no_end = identity != .Unknown && (joined.eql(self_cmp) || joined.eql(other_cmp));
        if (adds_no_end || !joined.isComparedAtRunTime()) { return joined; }
        let with_dyn = joined;
        with_dyn.provider = dynamic_star;
        return with_dyn;
    }
    fn isComparedAtRunTime(): bool {
        const not_found = Resolution{ .NotFound = undefined };
        const has_other_provider = !_.provider.eql(not_found) && !_.provider.eql(_.binding);
        return _.binding.isBinding() && (has_other_provider || _.has_unresolved_identity);
    }
    fn shouldFollowEveryStar(): bool {
        const is_amb = switch (_.binding) { .Ambiguous => true, else => false };
        const has_prov = switch (_.provider) { .NotFound => false, else => true };
        return _.has_unresolved_identity || (is_amb && has_prov);
    }
    fn resolve(): ResolvedName {
        const is_not_found = switch (_.binding) { .NotFound => true, else => false };
        if (is_not_found) { return ResolvedName.new(_.provider); }
        const resolved = ResolvedName.new(_.binding);
        if (!_.binding.isBinding()) { return resolved; }
        const compared_opt = ResolvedName.new(_.provider).requiredName();
        const _opt_compared_name = compared_opt;
        if (_opt_compared_name == null) return resolved; const compared_name = _opt_compared_name.?;
        const is_compared_only_with_mocks = !_.has_unmocked_provider
            && !_.has_unresolved_identity
            && !_.ends_in_file_that_may_be_mocked;
        return ResolvedName{
            resolution: resolved.resolution,
            requirement: if (is_compared_only_with_mocks)
                Requirement{ .NameOfMocks = compared_name }
            else
                Requirement{ .Name = compared_name },
        };
    }
}

// ---------------------------------------------------------------------------
// DynamicStarTargets (1:1 with exports.rs)
// ---------------------------------------------------------------------------

pub union(enum) DynamicStarTargets {
    Empty: void,
    One: ModuleRef,
    Many: void,
    fn join(other: DynamicStarTargets): DynamicStarTargets {
        return switch (_) {
            .Empty => other,
            .One a => switch (other) {
                .Empty => _,
                .One b => if (a.eql(b)) _ else DynamicStarTargets{ .Many = undefined },
                .Many => DynamicStarTargets{ .Many = undefined },
            },
            .Many => switch (other) {
                .Empty => _,
                .One, .Many => DynamicStarTargets{ .Many = undefined },
            },
        };
    }
    fn forName(host: *const ExportsHostView, module: FileId, name: Atom): Resolution {
        return switch (_) {
            .Empty => Resolution{ .NotFound = undefined },
            .One target => capturedResolution(host, target, name),
            .Many => Resolution{ .DynamicStar = DynamicStarRes{ module: module, name: name } },
        };
    }
    fn forNameExportedAgain(host: *const ExportsHostView, module: FileId, name: Atom): Resolution {
        const found = _.forName(host, module, name);
        return switch (found) {
            .DynamicStar ds => Resolution{
                .LiveName = ModuleNameData{ module: ModuleRef{ .File = ds.module }, name: ds.name },
            },
            else => found,
        };
    }
    fn isEmpty(): bool {
        return switch (_) { .Empty => true, else => false };
    }
}

// ---------------------------------------------------------------------------
// Tarjan strongly connected components (reverse topological order)
// ---------------------------------------------------------------------------

struct SccResult {
    component_of: std.array_list.Managed(u32), components: std.array_list.Managed(std.array_list.Managed(usize)),
    static fn init(alloc: std.mem.Allocator): SccResult {
        return SccResult{
            component_of: std.array_list.Managed(u32).init(alloc),
            components: std.array_list.Managed(std.array_list.Managed(usize)).init(alloc),
        };
    }
    ~init() {
        _.component_of.deinit();
        for (*c of _.components.items) { c.deinit(); }
        _.components.deinit();
    }
}

struct SccFrame { node: usize, edge_idx: usize }

fn stronglyConnectedComponents(
    alloc: std.mem.Allocator, edges: []const std.array_list.Managed(u32),
): SccResult! {
    const n = edges.len;
    let res = SccResult.init(alloc);
    errdefer res.~init();
    res.component_of.appendNTimes(0, n)?;
    let disc = std.array_list.Managed(u32).init(alloc);
    defer disc.deinit();
    disc.appendNTimes(0, n)?;
    let low = std.array_list.Managed(u32).init(alloc);
    defer low.deinit();
    low.appendNTimes(0, n)?;
    let on_stack = std.array_list.Managed(bool).init(alloc);
    defer on_stack.deinit();
    on_stack.appendNTimes(false, n)?;
    let tarjan_stack = std.array_list.Managed(usize).init(alloc);
    defer tarjan_stack.deinit();
    let call_stack = std.array_list.Managed(SccFrame).init(alloc);
    defer call_stack.deinit();
    let timer: u32 = 1;
    let root: usize = 0;
    while (root < n) : (root += 1) {
        if (disc.items[root] != 0) continue;
        disc.items[root] = timer;
        low.items[root] = timer;
        timer += 1;
        tarjan_stack.append(root)?;
        on_stack.items[root] = true;
        call_stack.append(SccFrame{ node: root, edge_idx: 0 })?;
        while (call_stack.items.len > 0) {
            const top_idx = call_stack.items.len - 1;
            const u = call_stack.items[top_idx].node;
            const ei = call_stack.items[top_idx].edge_idx;
            if (ei < edges[u].items.len) {
                call_stack.items[top_idx].edge_idx = ei + 1;
                const v = edges[u].items[ei] as usize;
                if (disc.items[v] == 0) {
                    disc.items[v] = timer;
                    low.items[v] = timer;
                    timer += 1;
                    tarjan_stack.append(v)?;
                    on_stack.items[v] = true;
                    call_stack.append(SccFrame{ node: v, edge_idx: 0 })?;
                } else if (on_stack.items[v]) {
                    if (disc.items[v] < low.items[u]) { low.items[u] = disc.items[v]; }
                }
            } else {
                * = call_stack.pop();
                if (low.items[u] == disc.items[u]) {
                    const comp_id = res.components.items.len as u32;
                    let comp = std.array_list.Managed(usize).init(alloc);
                    errdefer comp.deinit();
                    while (tarjan_stack.items.len > 0) {
                        const w = tarjan_stack.pop().?;
                        on_stack.items[w] = false;
                        res.component_of.items[w] = comp_id;
                        comp.append(w)?;
                        if (w == u) break;
                    }
                    res.components.append(comp)?;
                }
                if (call_stack.items.len > 0) {
                    const parent = call_stack.items[call_stack.items.len - 1].node;
                    if (low.items[u] < low.items[parent]) { low.items[parent] = low.items[u]; }
                }
            }
        }
    }
    return res;
}

// ---------------------------------------------------------------------------
// Table lookup, AskedNamesState, StarExports (1:1 with exports.rs)
// ---------------------------------------------------------------------------

fn findTableSlice(table_files: []const FileId, module: ModuleRef): usize? {
    const file = switch (module) { .File f => f, else => return null };
    let lo: usize = 0;
    let hi: usize = table_files.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const cur = table_files[mid].raw;
        if (cur == file.raw) return mid;
        if (cur < file.raw) {
            lo = mid + 1;
        } else { hi = mid; }
    }
    return null;
}

fn numberTablesByFile(alloc: std.mem.Allocator, table_files: []const FileId): std.array_list.Managed(u32)! {
    const file_count: usize = if (table_files.len == 0) 0 else (table_files[table_files.len - 1].raw as usize) + 1;
    let table_by_file = std.array_list.Managed(u32).init(alloc);
    errdefer table_by_file.deinit();
    table_by_file.appendNTimes(NO_TABLE, file_count)?;
    let t: u32 = 0;
    for (file of table_files) { table_by_file.items[file.raw as usize] = t; t += 1; }
    return table_by_file;
}

pub struct AskedNamesState {
    is_whole_flags: std.array_list.Managed(bool), asked_per_comp: std.array_list.Managed(std.AutoHashMap(Atom, void)),
    left_out: std.AutoHashMap(Atom, void),
    static fn everything(alloc: std.mem.Allocator, comp_count: usize): AskedNamesState! {
        let is_whole_flags = std.array_list.Managed(bool).init(alloc);
        errdefer is_whole_flags.deinit();
        is_whole_flags.appendNTimes(true, comp_count)?;
        return AskedNamesState{
            is_whole_flags: is_whole_flags, asked_per_comp: std.array_list.Managed(std.AutoHashMap(Atom, void)).init(alloc),
            left_out: std.AutoHashMap(Atom, void).init(alloc),
        };
    }
    ~init() {
        _.is_whole_flags.deinit();
        for (*m of _.asked_per_comp.items) { m.deinit(); }
        _.asked_per_comp.deinit(); _.left_out.deinit();
    }
    fn isWhole(component: usize): bool { if (component >= _.is_whole_flags.items.len) return true; return _.is_whole_flags.items[component]; }
    fn contains(component: usize, name: Atom): bool {
        if (_.isWhole(component)) return true;
        if (component >= _.asked_per_comp.items.len) return true;
        return _.asked_per_comp.items[component].contains(name);
    }
}

struct StarExports {
    names: std.array_list.Managed(Atom), dynamic_targets: DynamicStarTargets, has_unmocked_dynamic_names: bool,
    lead_to_mocked_file: bool,
    static fn init(
        alloc: std.mem.Allocator, dyn_targets: DynamicStarTargets, unmocked_dyn: bool, leads_mock: bool,
    ): StarExports {
        return StarExports{
            names: std.array_list.Managed(Atom).init(alloc), dynamic_targets: dyn_targets,
            has_unmocked_dynamic_names: unmocked_dyn, lead_to_mocked_file: leads_mock,
        };
    }
    ~init() { _.names.deinit(); }
}

struct ComputedStarExports {
    component_of: std.array_list.Managed(u32), star_exports: std.array_list.Managed(StarExports),
    edges: std.array_list.Managed(std.array_list.Managed(u32)), asked: AskedNamesState,
    ~init() {
        _.component_of.deinit();
        for (*se of _.star_exports.items) { se.names.deinit(); }
        _.star_exports.deinit();
        for (*e of _.edges.items) { e.deinit(); }
        _.edges.deinit();
        _.asked.~init();
    }
}

fn mockedHasKnownNames(mocked: *const MockedModules, file: FileId): bool {
    for (entry of mocked.names.items) { if (entry.file.raw == file.raw) return true; }
    return false;
}

fn computeStarExports(
    alloc: std.mem.Allocator, host: *const ExportsHostView, entries: []const ExportEntries, files: []const FileId,
    mocked: *const MockedModules, use_askers: bool,
): ComputedStarExports! {
    let edges = std.array_list.Managed(std.array_list.Managed(u32)).init(alloc);
    errdefer { for (*e of edges.items) e.deinit(); edges.deinit(); }
    edges.ensureTotalCapacity(entries.len)?;
    let is_taken_by_star = std.array_list.Managed(bool).init(alloc);
    defer is_taken_by_star.deinit();
    is_taken_by_star.appendNTimes(false, entries.len)?;
    for (module of entries) {
        let mod_edges = std.array_list.Managed(u32).init(alloc);
        errdefer mod_edges.deinit();
        const scan = host.scan_of_fn(host.ctx, module.file);
        for (site of module.stars.items) {
            switch (scan.sites[site]) {
                .Module target => {
                    if (table_idx := findTableSlice(files, target)) {
                        mod_edges.append(table_idx as u32)?;
                        is_taken_by_star.items[table_idx] = true;
                    }
                },
                else => {},
            }
        }
        edges.appendAssumeCapacity(mod_edges);
    }
    let scc = stronglyConnectedComponents(alloc, edges.items)?;
    defer scc.~init();
    const comp_count = scc.components.items.len;
    let dynamic_targets = std.array_list.Managed(DynamicStarTargets).init(alloc);
    defer dynamic_targets.deinit();
    dynamic_targets.ensureTotalCapacity(comp_count)?;
    let dynamic_without_mocks = std.array_list.Managed(bool).init(alloc);
    defer dynamic_without_mocks.deinit();
    dynamic_without_mocks.ensureTotalCapacity(comp_count)?;
    let leads_to_mocked_file = std.array_list.Managed(bool).init(alloc);
    defer leads_to_mocked_file.deinit();
    leads_to_mocked_file.ensureTotalCapacity(comp_count)?;
    let comp_idx: usize = 0;
    while (comp_idx < comp_count) : (comp_idx += 1) {
        const members = scc.components.items[comp_idx].items;
        let targets = DynamicStarTargets{ .Empty = undefined };
        let is_dynamic_without_mocks = false;
        let leads_to_mock = false;
        for (member_idx of members) {
            const module = &entries[member_idx];
            const is_mocked = mocked.contains(ModuleRef{ .File = module.file });
            if (is_mocked) {
                targets = targets.join(DynamicStarTargets{ .Many = undefined });
                leads_to_mock = true;
                if (!mockedHasKnownNames(mocked, module.file)) { is_dynamic_without_mocks = true; }
            }
        }
        for (member_idx of members) {
            const module = &entries[member_idx];
            const scan = host.scan_of_fn(host.ctx, module.file);
            for (site of module.stars.items) {
                const target = switch (scan.sites[site]) { .Module t => t, else => continue };
                if (table_idx := findTableSlice(files, target)) {
                    const target_comp = scc.component_of.items[table_idx] as usize;
                    if (target_comp == comp_idx) continue;
                    if (leads_to_mocked_file.items[target_comp]) leads_to_mock = true;
                    targets = targets.join(dynamic_targets.items[target_comp]);
                    if (dynamic_without_mocks.items[target_comp]) is_dynamic_without_mocks = true;
                } else {
                    targets = targets.join(DynamicStarTargets{ .One = target });
                    is_dynamic_without_mocks = true;
                }
            }
        }
        dynamic_targets.appendAssumeCapacity(targets);
        dynamic_without_mocks.appendAssumeCapacity(is_dynamic_without_mocks);
        leads_to_mocked_file.appendAssumeCapacity(leads_to_mock);
    }
    let asked = if (use_askers && host.find_asked_names_fn != null)
        host.find_asked_names_fn.?(host.ctx, alloc, comp_count, files, dynamic_targets.items)?
    else
        AskedNamesState.everything(alloc, comp_count)?;
    errdefer asked.~init();
    let star_exports = std.array_list.Managed(StarExports).init(alloc);
    errdefer { for (*se of star_exports.items) se.names.deinit(); star_exports.deinit(); }
    star_exports.ensureTotalCapacity(comp_count)?;
    comp_idx = 0;
    while (comp_idx < comp_count) : (comp_idx += 1) {
        const members = scc.components.items[comp_idx].items;
        if (members.len == 1 && entries[members[0]].stars.items.len == 0 && !is_taken_by_star.items[members[0]]) {
            star_exports.appendAssumeCapacity(StarExports.init(
                alloc,
                dynamic_targets.items[comp_idx],
                dynamic_without_mocks.items[comp_idx],
                leads_to_mocked_file.items[comp_idx],
            ));
            continue;
        }
        let se = StarExports.init(
            alloc,
            dynamic_targets.items[comp_idx],
            dynamic_without_mocks.items[comp_idx],
            leads_to_mocked_file.items[comp_idx],
        );
        errdefer se.names.deinit();
        let seen = std.AutoHashMap(Atom, void).init(alloc);
        defer seen.deinit();
        for (member_idx of members) {
            const module = &entries[member_idx];
            for (own_entry of module.own.items) {
                const name = own_entry.name;
                if (name != KNOWN_DEFAULT && asked.contains(comp_idx, name) && !seen.contains(name)) {
                    seen.put(name, undefined)?;
                    se.names.append(name)?;
                }
            }
        }
        for (member_idx of members) {
            const module = &entries[member_idx];
            const scan = host.scan_of_fn(host.ctx, module.file);
            for (site of module.stars.items) {
                const target = switch (scan.sites[site]) { .Module t => t, else => continue };
                const _opt_table_idx = findTableSlice(files, target);
                if (_opt_table_idx == null) continue; const table_idx = _opt_table_idx.?;
                const target_comp = scc.component_of.items[table_idx] as usize;
                if (target_comp != comp_idx) {
                    for (passed of star_exports.items[target_comp].names.items) {
                        if (asked.contains(comp_idx, passed) && !seen.contains(passed)) {
                            seen.put(passed, undefined)?;
                            se.names.append(passed)?;
                        }
                    }
                }
            }
        }
        star_exports.appendAssumeCapacity(se);
    }
    let comp_of_out = std.array_list.Managed(u32).init(alloc);
    errdefer comp_of_out.deinit();
    comp_of_out.appendSlice(scc.component_of.items)?;
    return ComputedStarExports{ component_of: comp_of_out, star_exports: star_exports, edges: edges, asked: move asked };
}

// ---------------------------------------------------------------------------
// FileTable & NameNodes (1:1 with exports.rs)
// ---------------------------------------------------------------------------

struct FileTable {
    nodes: RangeU32, own_count: u32, dynamic_targets: DynamicStarTargets, has_unmocked_dynamic_names: bool,
    follows_every_star: bool, may_be_mocked: bool, stars_lead_to_mocked_file: bool, leaves_out_names: bool,
    fn starNodes(): RangeU32 {
        return RangeU32{ start: _.nodes.start + _.own_count, end: _.nodes.end };
    }
    fn isStarNode(node: u32): bool { const sn = _.starNodes(); return node >= sn.start && node < sn.end; }
    fn mayBeSettledByMock(node: u32): bool { return _.stars_lead_to_mocked_file && _.isStarNode(node); }
}

struct NameNodes {
    keys: std.array_list.Managed(NodeKey), index: std.AutoHashMap(u64, u32), tables: std.array_list.Managed(FileTable),
    static fn init(alloc: std.mem.Allocator): NameNodes {
        return NameNodes{
            keys: std.array_list.Managed(NodeKey).init(alloc), index: std.AutoHashMap(u64, u32).init(alloc),
            tables: std.array_list.Managed(FileTable).init(alloc),
        };
    }
    ~init() {
        _.keys.deinit(); _.index.deinit(); _.tables.deinit();
    }
    fn addFile(
        *_,
        module: *const ExportEntries, star_exports: *const StarExports, may_be_mocked: bool, leaves_out_names: bool,
    ): void! {
        const start = _.keys.items.len as u32;
        for (own_entry of module.own.items) {
            const key = NodeKey{ file: module.file, name: own_entry.name };
            const packed_key = NodeKeyU64.pack(key);
            if (!_.index.contains(packed_key)) {
                const node_id = _.keys.items.len as u32;
                _.index.put(packed_key, node_id)?;
                _.keys.append(key)?;
            }
        }
        if (module.stars.items.len > 0) {
            for (name of star_exports.names.items) {
                const key = NodeKey{ file: module.file, name: name };
                const packed_key = NodeKeyU64.pack(key);
                if (!_.index.contains(packed_key)) {
                    const node_id = _.keys.items.len as u32;
                    _.index.put(packed_key, node_id)?;
                    _.keys.append(key)?;
                }
            }
        }
        _.tables.append(FileTable{
            nodes: RangeU32{ start: start, end: _.keys.items.len as u32 },
            own_count: module.own.items.len as u32, dynamic_targets: star_exports.dynamic_targets,
            has_unmocked_dynamic_names: star_exports.has_unmocked_dynamic_names, follows_every_star: false,
            may_be_mocked: may_be_mocked, stars_lead_to_mocked_file: star_exports.lead_to_mocked_file,
            leaves_out_names: leaves_out_names,
        })?;
    }
    fn partitionTable(node: u32): usize {
        let lo: usize = 0;
        let hi: usize = _.tables.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (_.tables.items[mid].nodes.end <= node) {
                lo = mid + 1;
            } else { hi = mid; }
        }
        return lo;
    }
    fn findStarTable(node: u32): usize? {
        const table = _.partitionTable(node);
        if (table >= _.tables.items.len) return null;
        if (_.tables.items[table].isStarNode(node)) return table;
        return null;
    }
    fn isInFileWithoutDynamicStars(node: u32): bool {
        const table = _.partitionTable(node);
        if (table >= _.tables.items.len) return true;
        return _.tables.items[table].dynamic_targets.isEmpty();
    }
}

// ---------------------------------------------------------------------------
// ResolutionGraph (1:1 with exports.rs)
// ---------------------------------------------------------------------------
enum NodeKind: u8 { Indirect = 0, Star = 1 }

pub struct AtomResolvedPair { name: Atom, resolved: ResolvedName }

pub struct StatementAheadEntry { key: NodeKey, resolution: Resolution }

pub struct IndirectSiteEntry { node: u32, site: u32, name: Atom }

pub struct MockSettledEntry { key: NodeKey, target: ModuleAtomKey }

struct SolveOutput {
    results: std.array_list.Managed(AtomResolvedPair), followed_tables: std.array_list.Managed(usize),
    statements_ahead_of_stars: std.array_list.Managed(StatementAheadEntry),
    ~init() {
        _.results.deinit(); _.followed_tables.deinit(); _.statements_ahead_of_stars.deinit();
    }
}

struct ResolutionGraph {
    alloc: std.mem.Allocator, host: *const ExportsHostView, files: []const FileId, nodes: *const NameNodes,
    resolved_by_mocks: *const std.AutoHashMap(u32, void), mocked: *const MockedModules, starts: std.array_list.Managed(Summary),
    edges: std.array_list.Managed(std.array_list.Managed(u32)),
    statements_ahead_of_stars: std.array_list.Managed(StatementAheadEntry),
    static fn init(
        alloc: std.mem.Allocator, host: *const ExportsHostView, files: []const FileId, nodes: *const NameNodes,
        resolved_by_mocks: *const std.AutoHashMap(u32, void), mocked: *const MockedModules,
    ): ResolutionGraph! {
        const count = nodes.keys.items.len;
        let starts = std.array_list.Managed(Summary).init(alloc);
        errdefer starts.deinit();
        starts.appendNTimes(Summary.empty(), count)?;
        let edges = std.array_list.Managed(std.array_list.Managed(u32)).init(alloc);
        errdefer { for (*e of edges.items) e.deinit(); edges.deinit(); }
        edges.ensureTotalCapacity(count)?;
        let i: usize = 0;
        while (i < count) : (i += 1) { edges.appendAssumeCapacity(std.array_list.Managed(u32).init(alloc)); }
        return ResolutionGraph{
            alloc: alloc, host: host, files: files, nodes: nodes, resolved_by_mocks: resolved_by_mocks, mocked: mocked,
            starts: starts, edges: edges, statements_ahead_of_stars: std.array_list.Managed(StatementAheadEntry).init(alloc),
        };
    }
    ~init() {
        _.starts.deinit();
        for (*e of _.edges.items) { e.deinit(); }
        _.edges.deinit(); _.statements_ahead_of_stars.deinit();
    }
    fn addFile(*_, table: *const FileTable, module: *const ExportEntries): void! {
        const has_stars = module.stars.items.len > 0;
        let node: u32 = table.nodes.start;
        for (own_entry of module.own.items) { _.addOwnName(node, own_entry.entry, has_stars)?; node += 1; }
        const star_nodes = table.starNodes();
        const scan = _.host.scan_of_fn(_.host.ctx, module.file);
        for (site of module.stars.items) {
            const target = switch (scan.sites[site]) { .Module t => t, else => continue };
            if (target_table_idx := findTableSlice(_.files, target)) {
                const target_table = &_.nodes.tables.items[target_table_idx];
                if (target_table.dynamic_targets.isEmpty()) {
                    let target_node: u32 = target_table.nodes.start;
                    while (target_node < target_table.nodes.end) : (target_node += 1) {
                        const name = _.nodes.keys.items[target_node].name;
                        const key = NodeKeyU64.pack(NodeKey{ file: module.file, name: name });
                        if (star_node := _.nodes.index.get(key)) {
                            if (star_node >= star_nodes.start && star_node < star_nodes.end) { _.edges.items[star_node].append(target_node)?; }
                        }
                    }
                    continue;
                }
            }
            let star_node: u32 = star_nodes.start;
            while (star_node < star_nodes.end) : (star_node += 1) {
                const name = _.nodes.keys.items[star_node].name;
                _.follow(star_node, .Star, target, name)?;
            }
        }
    }
    fn addOwnName(*_, node: u32, entry: ExportEntry, has_stars: bool): void! {
        const key = _.nodes.keys.items[node];
        const importer = key.file;
        const export_name = key.name;
        const site: u32 = switch (entry) {
            .Local id => {
                _.starts.items[node].binding = Resolution{
                    .Variable = Sym{ file: importer, id: id },
                };
                return;
            },
            .Namespace s => s,
            .ImportedNamespace ins => ins.site,
            .Indirect ind => ind.site,
        };
        const scan = _.host.scan_of_fn(_.host.ctx, importer);
        const scanned = scan.sites[site];
        switch (scanned) {
            .Module target => {
                switch (entry) {
                    .Indirect ind => {
                        if (ind.written != null
                            && has_stars
                            && export_name != KNOWN_DEFAULT
                            && ind.name != KNOWN_DEFAULT
                            && _.mayEndWithout(target, ind.name))
                        {
                            const named = _.resolutionNamedAheadOfStars(target, ind.name);
                            _.statements_ahead_of_stars.append(StatementAheadEntry{
                                key: NodeKey{ file: importer, name: export_name },
                                resolution: named,
                            })?;
                            _.starts.items[node].binding = Resolution{
                                .LiveName = ModuleNameData{
                                    module: ModuleRef{ .File = importer },
                                    name: export_name,
                                },
                            };
                            return;
                        }
                        const is_explicit_among_stars = has_stars && ind.written != null;
                        if (is_explicit_among_stars && _.isResolvedByMocks(target, ind.name)) { return; }
                        _.follow(node, .Indirect, target, ind.name)?;
                        return;
                    },
                    .Namespace => {
                        _.starts.items[node].binding = Resolution{
                            .Namespace = NamespaceBindingData{ module: target, phase: .Evaluation },
                        };
                    },
                    .ImportedNamespace ins => { _.starts.items[node].binding = importedNamespaceResolution(_.host, target, ins.phase); },
                    .Local => unreachable,
                }
            },
            .Unresolved => {
                _.starts.items[node].binding = Resolution{
                    .Unloadable = UnloadableRes{ importer: importer, site: site },
                };
            },
            .AllModules, .Candidates, .Erased => {
                _.starts.items[node].binding = Resolution{ .NotFound = undefined };
            },
        }
    }
    fn dynamicTargetsBehind(target: ModuleRef, name: Atom): DynamicStarTargets? {
        const _opt_table_idx = findTableSlice(_.files, target);
        if (_opt_table_idx == null) return null; const table_idx = _opt_table_idx.?;
        const file = switch (target) { .File f => f, else => return null };
        const table = &_.nodes.tables.items[table_idx];
        const has_name = _.nodes.index.contains(NodeKeyU64.pack(NodeKey{ file: file, name: name }));
        if (has_name || table.may_be_mocked || table.stars_lead_to_mocked_file) return null;
        return table.dynamic_targets;
    }
    fn mayEndWithout(target: ModuleRef, name: Atom): bool {
        if (_.host.commonjs_may_end_without_fn(_.host.ctx, target, name)) return true;
        if (targets := _.dynamicTargetsBehind(target, name)) {
            return switch (targets) { .One m => _.host.commonjs_may_end_without_fn(_.host.ctx, m, name), .Many => true, .Empty => false };
        }
        return false;
    }
    fn resolutionNamedAheadOfStars(target: ModuleRef, name: Atom): Resolution {
        switch (target) {
            .File f => {
                if (targets := _.dynamicTargetsBehind(target, name)) { return targets.forNameExportedAgain(_.host, f, name); }
            },
            else => {},
        }
        return capturedResolution(_.host, target, name);
    }
    fn isResolvedByMocks(target: ModuleRef, name: Atom): bool {
        const file = switch (target) { .File f => f, else => return false };
        if (node := _.nodes.index.get(NodeKeyU64.pack(NodeKey{ file: file, name: name }))) { return _.resolved_by_mocks.contains(node); }
        return false;
    }
    fn follow(*_, node: u32, kind: NodeKind, target: ModuleRef, name: Atom): void! {
        let end = Summary.empty();
        if (table_idx := findTableSlice(_.files, target)) {
            const file = _.files[table_idx];
            const target_node_opt = _.nodes.index.get(NodeKeyU64.pack(NodeKey{ file: file, name: name }));
            if (target_node_opt != null && !_.resolved_by_mocks.contains(target_node_opt.?)) {
                const target_node = target_node_opt.?;
                _.edges.items[node].append(target_node)?;
                end.ends_in_file_that_may_be_mocked = kind == .Indirect && _.nodes.tables.items[table_idx].may_be_mocked;
                end.may_be_settled_by_mock = kind == .Indirect && _.nodes.tables.items[table_idx].mayBeSettledByMock(target_node);
            } else if (name != KNOWN_DEFAULT) {
                const targets = _.nodes.tables.items[table_idx].dynamic_targets;
                switch (kind) {
                    .Indirect => { end.binding = targets.forNameExportedAgain(_.host, file, name); },
                    .Star => {
                        end.provider = targets.forName(_.host, file, name);
                        end.has_unmocked_provider = target_node_opt != null
                            || _.nodes.tables.items[table_idx].has_unmocked_dynamic_names;
                    },
                }
            }
        } else {
            switch (kind) {
                .Indirect => {
                    end.binding = capturedResolution(_.host, target, name);
                    end.ends_in_file_that_may_be_mocked = _.mocked.contains(target);
                },
                .Star => { end.provider = capturedResolution(_.host, target, name); end.has_unmocked_provider = true; },
            }
        }
        _.starts.items[node] = _.starts.items[node].join(end, _.nodes.keys.items[node]);
    }
    fn solve(*_): SolveOutput! {
        const total = _.edges.items.len;
        let nodes_that_lead_on = std.array_list.Managed(usize).init(_.alloc);
        defer nodes_that_lead_on.deinit();
        let place_of = std.array_list.Managed(u32).init(_.alloc);
        defer place_of.deinit();
        place_of.appendNTimes(LEADS_NOWHERE, total)?;
        let idx: usize = 0;
        while (idx < total) : (idx += 1) {
            if (_.edges.items[idx].items.len > 0) { place_of.items[idx] = nodes_that_lead_on.items.len as u32; nodes_that_lead_on.append(idx)?; }
        }
        let compact_edges = std.array_list.Managed(std.array_list.Managed(u32)).init(_.alloc);
        defer { for (*e of compact_edges.items) e.deinit(); compact_edges.deinit(); }
        compact_edges.ensureTotalCapacity(nodes_that_lead_on.items.len)?;
        for (node of nodes_that_lead_on.items) {
            let e = std.array_list.Managed(u32).init(_.alloc);
            errdefer e.deinit();
            for (target of _.edges.items[node].items) { const pl = place_of.items[target]; if (pl != LEADS_NOWHERE) e.append(pl)?; }
            compact_edges.appendAssumeCapacity(e);
        }
        let scc = stronglyConnectedComponents(_.alloc, compact_edges.items)?;
        defer scc.~init();
        let summaries = std.array_list.Managed(Summary).init(_.alloc);
        defer summaries.deinit();
        summaries.ensureTotalCapacity(scc.components.items.len)?;
        let comp_idx: usize = 0;
        while (comp_idx < scc.components.items.len) : (comp_idx += 1) {
            const places = scc.components.items[comp_idx].items;
            const first = nodes_that_lead_on.items[places[0]];
            let representative = first;
            if (places.len > 1) {
                let found_dyn = false;
                for (pl of places) {
                    const m = nodes_that_lead_on.items[pl];
                    if (_.nodes.findStarTable(m as u32) != null && !_.nodes.isInFileWithoutDynamicStars(m as u32)) {
                        representative = m;
                        found_dyn = true;
                        break;
                    }
                }
                if (!found_dyn) {
                    for (pl of places) {
                        const m = nodes_that_lead_on.items[pl];
                        if (_.nodes.findStarTable(m as u32) != null) { representative = m; break; }
                    }
                }
            }
            const key = _.nodes.keys.items[representative];
            let summary = Summary.empty();
            for (pl of places) {
                const member = nodes_that_lead_on.items[pl];
                summary = summary.join(_.starts.items[member], key);
                for (target of _.edges.items[member].items) {
                    const tpl = place_of.items[target];
                    if (tpl == LEADS_NOWHERE) { summary = summary.join(_.starts.items[target], key); continue; }
                    const target_comp = scc.component_of.items[tpl] as usize;
                    if (target_comp != comp_idx) { summary = summary.join(summaries.items[target_comp], key); }
                }
            }
            summaries.appendAssumeCapacity(summary);
        }
        let results = std.array_list.Managed(AtomResolvedPair).init(_.alloc);
        errdefer results.deinit();
        results.ensureTotalCapacity(total)?;
        let pending_followed = std.array_list.Managed(u32).init(_.alloc);
        defer pending_followed.deinit();
        idx = 0;
        while (idx < total) : (idx += 1) {
            const pl = place_of.items[idx];
            const summary = if (pl == LEADS_NOWHERE)
                _.starts.items[idx]
            else
                summaries.items[scc.component_of.items[pl] as usize];
            results.appendAssumeCapacity(AtomResolvedPair{ name: _.nodes.keys.items[idx].name, resolved: summary.resolve() });
            let follow_node = summary.shouldFollowEveryStar();
            if (!follow_node) {
                const is_compared = summary.isComparedAtRunTime();
                const is_left_to_run = switch (summary.binding) {
                    .NotFound => switch (summary.provider) { .DynamicStar => true, else => false },
                    else => false,
                };
                if (is_left_to_run || is_compared) {
                    for (target of _.edges.items[idx].items) {
                        if (!_.nodes.isInFileWithoutDynamicStars(target)) continue;
                        if (!is_compared) { follow_node = true; break; }
                        const tpl = place_of.items[target];
                        const behind = if (tpl == LEADS_NOWHERE)
                            _.starts.items[target]
                        else
                            summaries.items[scc.component_of.items[tpl] as usize];
                        const may_be_found_at_run = switch (behind.binding) {
                            .NotFound => switch (behind.provider) { .NotFound => false, else => true },
                            else => false,
                        };
                        if (may_be_found_at_run || behind.isComparedAtRunTime()) { follow_node = true; break; }
                    }
                }
            }
            if (follow_node) { pending_followed.append(idx as u32)?; }
        }
        const followed_tables = _.findStarTables(&pending_followed)?;
        const stmts = _.statements_ahead_of_stars;
        _.statements_ahead_of_stars = std.array_list.Managed(StatementAheadEntry).init(_.alloc);
        return SolveOutput{ results: results, followed_tables: followed_tables, statements_ahead_of_stars: stmts };
    }
    fn findStarTables(pending_nodes: *std.array_list.Managed(u32)): std.array_list.Managed(usize)! {
        let is_visited = std.array_list.Managed(bool).init(_.alloc);
        defer is_visited.deinit();
        is_visited.appendNTimes(false, _.edges.items.len)?;
        for (node of pending_nodes.items) { is_visited.items[node] = true; }
        let tables = std.array_list.Managed(usize).init(_.alloc);
        errdefer tables.deinit();
        while (pending_nodes.items.len > 0) {
            const node = pending_nodes.pop().?;
            const _opt_table = _.nodes.findStarTable(node);
            if (_opt_table == null) continue; const table = _opt_table.?;
            tables.append(table)?;
            for (target of _.edges.items[node].items) {
                if (!is_visited.items[target]) { is_visited.items[target] = true; pending_nodes.append(target)?; }
            }
        }
        return tables;
    }
}

// ---------------------------------------------------------------------------
// Mocked failing names, star propagation, link failures, absent names
// ---------------------------------------------------------------------------

fn findFailingMockedNames(
    alloc: std.mem.Allocator, nodes: *const NameNodes, entries: []const ExportEntries, results: []const AtomResolvedPair,
): std.array_list.Managed(u32)! {
    let failing = std.array_list.Managed(u32).init(alloc);
    errdefer failing.deinit();
    let idx: usize = 0;
    while (idx < nodes.tables.items.len && idx < entries.len) : (idx += 1) {
        const table = &nodes.tables.items[idx];
        if (!table.may_be_mocked) continue;
        const module = &entries[idx];
        let node: u32 = table.nodes.start;
        for (own_entry of module.own.items) {
            const is_indirect = switch (own_entry.entry) { .Indirect => true, else => false };
            if (is_indirect && own_entry.name != KNOWN_DEFAULT) {
                const fails = switch (results[node].resolved.resolution) { .NotFound => !module.drops_absent_exports, .Ambiguous => true, else => false };
                if (fails) failing.append(node)?;
            }
            node += 1;
        }
    }
    return failing;
}

fn extendToStarsAbove(
    alloc: std.mem.Allocator, host: *const ExportsHostView, nodes: *const NameNodes, entries: []const ExportEntries,
    resolved_by_mocks: *std.AutoHashMap(u32, void),
): void! {
    let names = std.AutoHashMap(Atom, void).init(alloc);
    defer names.deinit();
    let pending = std.array_list.Managed(u32).init(alloc);
    defer pending.deinit();
    let it = resolved_by_mocks.keyIterator();
    while (node_ptr := it.next()) {
        const node = node_ptr.*;
        names.put(nodes.keys.items[node].name, undefined)?;
        pending.append(node)?;
    }
    let users = std.AutoHashMap(u32, std.array_list.Managed(u32)).init(alloc);
    defer {
        let vit = users.valueIterator();
        while (list_ptr := vit.next()) { list_ptr.deinit(); }
        users.deinit();
    }
    let waits = std.AutoHashMap(u32, usize).init(alloc);
    defer waits.deinit();
    let idx: usize = 0;
    while (idx < nodes.tables.items.len && idx < entries.len) : (idx += 1) {
        const table = &nodes.tables.items[idx];
        const module = &entries[idx];
        const star_nodes = table.starNodes();
        const scan = host.scan_of_fn(host.ctx, module.file);
        let node: u32 = star_nodes.start;
        while (node < star_nodes.end) : (node += 1) {
            const name = nodes.keys.items[node].name;
            if (!names.contains(name)) continue;
            for (site of module.stars.items) {
                const file = switch (scan.sites[site]) {
                    .Module m => switch (m) { .File f => f, else => continue },
                    else => continue,
                };
                const _opt_target_node = nodes.index.get(NodeKeyU64.pack(NodeKey{ file: file, name: name }));
                if (_opt_target_node == null) continue; const target_node = _opt_target_node.?;
                const gop = users.getOrPut(target_node)?;
                if (!gop.found_existing) { gop.value_ptr.* = std.array_list.Managed(u32).init(alloc); }
                gop.value_ptr.append(node)?;
                const wgop = waits.getOrPut(node)?;
                if (!wgop.found_existing) { wgop.value_ptr.* = 0; }
                wgop.value_ptr.* += 1;
            }
        }
    }
    while (pending.items.len > 0) {
        const target = pending.pop().?;
        if (kv := users.fetchRemove(target)) {
            let list = kv.value;
            defer list.deinit();
            for (user of list.items) {
                if (wptr := waits.getPtr(user)) {
                    wptr.* -= 1;
                    if (wptr.* == 0 && !resolved_by_mocks.contains(user)) { resolved_by_mocks.put(user, undefined)?; pending.append(user)?; }
                }
            }
        }
    }
}

fn findLinkFailure(
    host: *const ExportsHostView, importer: FileId, drops_absent_exports: bool, entry: ExportEntry, resolution: Resolution,
): PendingFailure? {
    const ind = switch (entry) { .Indirect d => d, else => return null };
    const _opt_written = ind.written;
    if (_opt_written == null) return null; const written = _opt_written.?;
    const scan = host.scan_of_fn(host.ctx, importer);
    const exporter = switch (scan.sites[ind.site]) { .Module m => m, else => return null };
    const kind: ModuleFailureKind = switch (resolution) {
        .NotFound => {
            if (drops_absent_exports && ind.name != KNOWN_DEFAULT) return null;
            return written.fail(importer, ModuleFailureKind{
                .ExportNotFound = ExportFailureData{ exporter: exporter, name: ind.name },
            });
        },
        .Ambiguous => ModuleFailureKind{
            .ExportAmbiguous = ExportFailureData{ exporter: exporter, name: ind.name },
        },
        else => return null,
    };
    return written.fail(importer, kind);
}

struct AbsentNameResult { failure: PendingFailure, imported: CommonJsImport }

fn findAbsentName(
    tables: *const ExportTables, host: *const ExportsHostView, written: *const WrittenImport,
): AbsentNameResult? {
    const importer = written.imported.importer;
    const exporter = ModuleRef{ .File = written.imported.exporter };
    const name = written.imported.name;
    let resolved = tables.resolveIn(host, exporter, name);
    switch (resolved.resolution) {
        .Synthetic s => {
            if (tables.commonjs.isHidden(s.module, s.name)) { resolved = tables.followGetter(resolved); }
        },
        else => {},
    }
    const owner_data = switch (resolved.resolution) { .Synthetic s => s, else => return null };
    if (owner_data.name == KNOWN_DEFAULT || !tables.commonjs.mayLack(owner_data.module, owner_data.name)) { return null; }
    let imported = written.imported;
    if (host.module_find_commonjs_file_fn(host.ctx, exporter) == null) {
        const _opt_owner_file = host.module_find_commonjs_file_fn(host.ctx, owner_data.module);
        if (_opt_owner_file == null) return null; const owner_file = _opt_owner_file.?;
        imported = CommonJsImport{ importer: importer, exporter: owner_file, name: owner_data.name };
    }
    const kind = ModuleFailureKind{
        .ExportMayBeAbsent = ExportMayBeAbsentData{ exporter: exporter, name: name, asked_by: written.asked_by },
    };
    return AbsentNameResult{ failure: written.written.fail(importer, kind), imported: imported };
}

// ---------------------------------------------------------------------------
// BegunExports, ImportsFromCommonJs, ImportsFoundInCommonJs
// ---------------------------------------------------------------------------

pub struct BegunExports {
    entries: std.array_list.Managed(ExportEntries), commonjs_imports: std.array_list.Managed(WrittenImport),
    commonjs_namespace_loads: std.array_list.Managed(FileId), table_files: std.array_list.Managed(FileId),
    star_tables: std.array_list.Managed(std.array_list.Managed(u32)), names_left_out: std.AutoHashMap(Atom, void),
    nodes: NameNodes,
    ~init() {
        for (*e of _.entries.items) e.~init();
        _.entries.deinit(); _.commonjs_imports.deinit(); _.commonjs_namespace_loads.deinit(); _.table_files.deinit();
        for (*st of _.star_tables.items) st.deinit();
        _.star_tables.deinit(); _.names_left_out.deinit();
        _.nodes.~init();
    }
}

pub struct AbsentCommonJsEntry { imported: CommonJsImport, order: FailureOrder }

pub struct ImportsFromCommonJs {
    written: std.array_list.Managed(WrittenImport), namespace_loads: std.array_list.Managed(FileId),
    ~init() { _.written.deinit(); _.namespace_loads.deinit(); }
}

pub struct ImportsFoundInCommonJs {
    failures: std.array_list.Managed(PendingFailure), dropped_names: std.array_list.Managed(CommonJsImport),
    absent_names: std.array_list.Managed(AbsentCommonJsEntry), imports: std.array_list.Managed(CommonJsImport),
    namespace_loads: std.array_list.Managed(FileId),
    ~init() {
        _.failures.deinit(); _.dropped_names.deinit(); _.absent_names.deinit(); _.imports.deinit(); _.namespace_loads.deinit();
    }
}

pub fn beginExports(
    alloc: std.mem.Allocator, host: *const ExportsHostView, entries: *CollectedEntries, mocked: *const MockedModules,
    use_askers: bool,
): BegunExports! {
    let table_files = std.array_list.Managed(FileId).init(alloc);
    errdefer table_files.deinit();
    table_files.ensureTotalCapacity(entries.tables.items.len)?;
    for (module of entries.tables.items) { table_files.appendAssumeCapacity(module.file); }
    let computed = computeStarExports(alloc, host, entries.tables.items, table_files.items, mocked, use_askers)?;
    defer {
        computed.component_of.deinit();
        for (*se of computed.star_exports.items) se.names.deinit();
        computed.star_exports.deinit();
        computed.asked.is_whole_flags.deinit();
        for (*m of computed.asked.asked_per_comp.items) m.deinit();
        computed.asked.asked_per_comp.deinit();
    }
    let nodes = NameNodes.init(alloc);
    errdefer nodes.~init();
    let idx: usize = 0;
    while (idx < entries.tables.items.len) : (idx += 1) {
        const module = &entries.tables.items[idx];
        const comp = computed.component_of.items[idx] as usize;
        const may_be_mocked = mocked.contains(ModuleRef{ .File = module.file });
        const leaves_out_names = module.stars.items.len > 0 && !computed.asked.isWhole(comp);
        nodes.addFile(module, &computed.star_exports.items[comp], may_be_mocked, leaves_out_names)?;
    }
    const owned_entries = entries.tables;
    entries.tables = std.array_list.Managed(ExportEntries).init(alloc);
    const owned_cjs_imports = entries.commonjs_imports;
    entries.commonjs_imports = std.array_list.Managed(WrittenImport).init(alloc);
    const owned_cjs_ns = entries.commonjs_namespace_loads;
    entries.commonjs_namespace_loads = std.array_list.Managed(FileId).init(alloc);
    return BegunExports{
        entries: owned_entries, commonjs_imports: owned_cjs_imports, commonjs_namespace_loads: owned_cjs_ns,
        table_files: table_files, star_tables: computed.edges, names_left_out: computed.asked.left_out, nodes: move nodes,
    };
}

pub struct ResolvedBegunExports {
    tables: ExportTables, imports: ImportsFromCommonJs,
    ~init() { _.tables.~init(); _.imports.~init(); }
}

fn lessThanStatementAhead(_: void, a: StatementAheadEntry, b: StatementAheadEntry): bool {
    if (a.key.file.raw != b.key.file.raw) return a.key.file.raw < b.key.file.raw;
    return a.key.name < b.key.name;
}

fn lessThanMockSettled(_: void, a: MockSettledEntry, b: MockSettledEntry): bool {
    if (a.key.file.raw != b.key.file.raw) return a.key.file.raw < b.key.file.raw;
    return a.key.name < b.key.name;
}

fn lessThanFileId(_: void, a: FileId, b: FileId): bool { return a.raw < b.raw; }

fn orderSitePart(a: failures_mod.SitePart, b: failures_mod.SitePart): std.math.Order {
    const tag_a: u8 = switch (a) { .Specifier => 0, .Name => 1, .Default => 2 };
    const tag_b: u8 = switch (b) { .Specifier => 0, .Name => 1, .Default => 2 };
    if (tag_a != tag_b) return std.math.order(tag_a, tag_b);
    return switch (a) {
        .Name na => switch (b) { .Name nb => std.math.order(na, nb), else => .eq },
        else => .eq,
    };
}

fn orderFailureOrder(a: FailureOrder, b: FailureOrder): std.math.Order {
    if (a.site != b.site) return std.math.order(a.site, b.site);
    return orderSitePart(a.part, b.part);
}

fn lessThanPendingFailure(_: void, a: PendingFailure, b: PendingFailure): bool {
    if (a.failure.importer.raw != b.failure.importer.raw) { return a.failure.importer.raw < b.failure.importer.raw; }
    return orderFailureOrder(a.order, b.order) == .lt;
}

struct SortableAbsentEntry { imported: CommonJsImport, asked_none: bool, order: FailureOrder }

fn lessThanSortableAbsent(_: void, a: SortableAbsentEntry, b: SortableAbsentEntry): bool {
    if (a.imported.importer.raw != b.imported.importer.raw) { return a.imported.importer.raw < b.imported.importer.raw; }
    if (a.asked_none != b.asked_none) { return !a.asked_none && b.asked_none; }
    return orderFailureOrder(a.order, b.order) == .lt;
}

pub fn resolveBegunExports(
    alloc: std.mem.Allocator, host: *const ExportsHostView, begun: *BegunExports, mocked: *const MockedModules,
): ResolvedBegunExports! {
    let empty_mock_set = std.AutoHashMap(u32, void).init(alloc);
    defer empty_mock_set.deinit();
    let solved = runResolutionSolve(alloc, host, begun.table_files.items, &begun.nodes, begun.entries.items, &empty_mock_set, mocked)?;
    let failing = findFailingMockedNames(alloc, &begun.nodes, begun.entries.items, solved.results.items)?;
    defer failing.deinit();
    if (failing.items.len > 0) {
        let resolved_by_mocks = std.AutoHashMap(u32, void).init(alloc);
        defer resolved_by_mocks.deinit();
        for (node of failing.items) { resolved_by_mocks.put(node, undefined)?; }
        extendToStarsAbove(alloc, host, &begun.nodes, begun.entries.items, &resolved_by_mocks)?;
        let solved2 = runResolutionSolve(alloc, host, begun.table_files.items, &begun.nodes, begun.entries.items, &resolved_by_mocks, mocked)?;
        for (node of failing.items) { solved2.results.items[node] = solved.results.items[node]; }
        solved.~init();
        solved = move solved2;
    }
    const empty_ctx: void = undefined;
    std.mem.sort(StatementAheadEntry, solved.statements_ahead_of_stars.items, empty_ctx, lessThanStatementAhead);
    for (table_idx of solved.followed_tables.items) { begun.nodes.tables.items[table_idx].follows_every_star = true; }
    for (stmt of solved.statements_ahead_of_stars.items) {
        if (ti := findTableSlice(begun.table_files.items, ModuleRef{ .File = stmt.key.file })) {
            begun.nodes.tables.items[ti].follows_every_star = true;
        }
    }
    let failures = std.array_list.Managed(PendingFailure).init(alloc);
    errdefer failures.deinit();
    let indirect_sites = std.array_list.Managed(IndirectSiteEntry).init(alloc);
    errdefer indirect_sites.deinit();
    let some_file_may_be_mocked = false;
    let idx: usize = 0;
    while (idx < begun.nodes.tables.items.len && idx < begun.entries.items.len) : (idx += 1) {
        const table = &begun.nodes.tables.items[idx];
        if (table.may_be_mocked) some_file_may_be_mocked = true;
        const module = &begun.entries.items[idx];
        let node: u32 = table.nodes.start;
        for (own_entry of module.own.items) {
            const resolved = solved.results.items[node].resolved;
            if (fail := findLinkFailure(host, module.file, module.drops_absent_exports, own_entry.entry, resolved.resolution)) {
                failures.append(fail)?;
            }
            switch (own_entry.entry) {
                .Indirect ind => {
                    indirect_sites.append(IndirectSiteEntry{ node: node, site: ind.site, name: ind.name })?;
                },
                else => {},
            }
            node += 1;
        }
    }
    const table_by_file = numberTablesByFile(alloc, begun.table_files.items)?;
    const owned_files = begun.table_files;
    begun.table_files = std.array_list.Managed(FileId).init(alloc);
    const owned_tables = begun.nodes.tables;
    begun.nodes.tables = std.array_list.Managed(FileTable).init(alloc);
    const owned_star_tables = begun.star_tables;
    begun.star_tables = std.array_list.Managed(std.array_list.Managed(u32)).init(alloc);
    const owned_index = begun.nodes.index;
    begun.nodes.index = std.AutoHashMap(u64, u32).init(alloc);
    const owned_left_out = begun.names_left_out;
    begun.names_left_out = std.AutoHashMap(Atom, void).init(alloc);
    const owned_results = solved.results;
    solved.results = std.array_list.Managed(AtomResolvedPair).init(alloc);
    const owned_stmts = solved.statements_ahead_of_stars;
    solved.statements_ahead_of_stars = std.array_list.Managed(StatementAheadEntry).init(alloc);
    solved.followed_tables.deinit();
    let cjs_ns_loads = begun.commonjs_namespace_loads;
    begun.commonjs_namespace_loads = std.array_list.Managed(FileId).init(alloc);
    const cjs_written = begun.commonjs_imports;
    begun.commonjs_imports = std.array_list.Managed(WrittenImport).init(alloc);
    let tables = ExportTables{
        alloc: alloc, files: owned_files, table_by_file: table_by_file, tables: owned_tables, star_tables: owned_star_tables,
        results: owned_results, indirect_sites: indirect_sites, index: owned_index, names_left_out: owned_left_out,
        statements_ahead_of_stars: owned_stmts, names_that_mocks_may_settle: std.array_list.Managed(MockSettledEntry).init(alloc),
        some_file_may_be_mocked: some_file_may_be_mocked, failures: failures, commonjs: CommonJsNamesView.empty(),
        commonjs_imports: std.array_list.Managed(CommonJsImport).init(alloc),
        absent_commonjs_names: std.array_list.Managed(AbsentCommonJsEntry).init(alloc),
        dropped_commonjs_names: std.array_list.Managed(CommonJsImport).init(alloc),
        commonjs_namespace_loads: std.array_list.Managed(FileId).init(alloc),
    };
    errdefer tables.~init();
    tables.commonjs = host.resolve_commonjs_names_fn(host.ctx, &tables);
    for (*stmt of tables.statements_ahead_of_stars.items) {
        const named = ResolvedName.new(stmt.resolution);
        stmt.resolution = tables.follow(named).resolution;
    }
    for (*res_pair of tables.results.items) {
        const resolved = tables.follow(res_pair.resolved);
        res_pair.resolved = resolved;
        switch (resolved.resolution) {
            .Namespace ns => {
                if (cjs_file := host.module_find_commonjs_file_fn(host.ctx, ns.module)) { cjs_ns_loads.append(cjs_file)?; }
            },
            else => {},
        }
    }
    tables.keepNamesThatMocksMaySettle(host)?;
    return ResolvedBegunExports{
        tables: move tables,
        imports: ImportsFromCommonJs{ written: cjs_written, namespace_loads: cjs_ns_loads },
    };
}

fn runResolutionSolve(
    alloc: std.mem.Allocator, host: *const ExportsHostView, files: []const FileId, nodes: *const NameNodes,
    entries: []const ExportEntries, resolved_by_mocks: *const std.AutoHashMap(u32, void), mocked: *const MockedModules,
): SolveOutput! {
    let graph = ResolutionGraph.init(alloc, host, files, nodes, resolved_by_mocks, mocked)?;
    defer graph.~init();
    let idx: usize = 0;
    while (idx < nodes.tables.items.len && idx < entries.len) : (idx += 1) { graph.addFile(&nodes.tables.items[idx], &entries[idx])?; }
    return graph.solve();
}

// ---------------------------------------------------------------------------
// ExportTables (1:1 with exports.rs)
// ---------------------------------------------------------------------------

pub struct ExportTables {
    alloc: std.mem.Allocator, files: std.array_list.Managed(FileId), table_by_file: std.array_list.Managed(u32),
    tables: std.array_list.Managed(FileTable), star_tables: std.array_list.Managed(std.array_list.Managed(u32)),
    results: std.array_list.Managed(AtomResolvedPair), indirect_sites: std.array_list.Managed(IndirectSiteEntry),
    index: std.AutoHashMap(u64, u32), names_left_out: std.AutoHashMap(Atom, void),
    statements_ahead_of_stars: std.array_list.Managed(StatementAheadEntry),
    names_that_mocks_may_settle: std.array_list.Managed(MockSettledEntry), some_file_may_be_mocked: bool,
    failures: std.array_list.Managed(PendingFailure), commonjs: CommonJsNamesView,
    commonjs_imports: std.array_list.Managed(CommonJsImport), absent_commonjs_names: std.array_list.Managed(AbsentCommonJsEntry),
    dropped_commonjs_names: std.array_list.Managed(CommonJsImport), commonjs_namespace_loads: std.array_list.Managed(FileId),
    ~init() {
        _.files.deinit(); _.table_by_file.deinit(); _.tables.deinit();
        for (*st of _.star_tables.items) { st.deinit(); }
        _.star_tables.deinit(); _.results.deinit(); _.indirect_sites.deinit(); _.index.deinit(); _.names_left_out.deinit();
        _.statements_ahead_of_stars.deinit(); _.names_that_mocks_may_settle.deinit(); _.failures.deinit();
        _.commonjs_imports.deinit(); _.absent_commonjs_names.deinit(); _.dropped_commonjs_names.deinit();
        _.commonjs_namespace_loads.deinit();
    }
    fn findImportsFromCommonJsModules(host: *const ExportsHostView, asked: *ImportsFromCommonJs): ImportsFoundInCommonJs! {
        let failures = std.array_list.Managed(PendingFailure).init(_.alloc);
        errdefer failures.deinit();
        let dropped_names = std.array_list.Managed(CommonJsImport).init(_.alloc);
        errdefer dropped_names.deinit();
        let sortable_absent = std.array_list.Managed(SortableAbsentEntry).init(_.alloc);
        defer sortable_absent.deinit();
        for (written of asked.written.items) {
            if (absent := findAbsentName(_, host, &written)) {
                if (written.is_dropped_if_absent) { dropped_names.append(absent.imported)?; continue; }
                failures.append(absent.failure)?;
                sortable_absent.append(SortableAbsentEntry{
                    imported: absent.imported, asked_none: written.asked_by == null, order: written.written.order,
                })?;
            }
        }
        const empty_ctx: void = undefined;
        std.mem.sort(SortableAbsentEntry, sortable_absent.items, empty_ctx, lessThanSortableAbsent);
        let absent_names = std.array_list.Managed(AbsentCommonJsEntry).init(_.alloc);
        errdefer absent_names.deinit();
        absent_names.ensureTotalCapacity(sortable_absent.items.len)?;
        for (item of sortable_absent.items) {
            absent_names.appendAssumeCapacity(AbsentCommonJsEntry{ imported: item.imported, order: item.order });
        }
        let imports = std.array_list.Managed(CommonJsImport).init(_.alloc);
        errdefer imports.deinit();
        for (written of asked.written.items) {
            const named = ModuleRef{ .File = written.imported.exporter };
            if (exp := _.findCommonJsExporter(host, named, written.imported.name)) {
                imports.append(CommonJsImport{ importer: written.imported.importer, exporter: exp, name: written.imported.name })?;
            }
        }
        let namespace_loads = asked.namespace_loads;
        asked.namespace_loads = std.array_list.Managed(FileId).init(_.alloc);
        std.mem.sort(FileId, namespace_loads.items, empty_ctx, lessThanFileId);
        if (namespace_loads.items.len > 1) {
            let w: usize = 1;
            let r: usize = 1;
            while (r < namespace_loads.items.len) : (r += 1) {
                if (namespace_loads.items[r].raw != namespace_loads.items[w - 1].raw) {
                    namespace_loads.items[w] = namespace_loads.items[r];
                    w += 1;
                }
            }
            namespace_loads.shrinkRetainingCapacity(w);
        }
        return ImportsFoundInCommonJs{
            failures: failures, dropped_names: dropped_names, absent_names: absent_names, imports: imports,
            namespace_loads: namespace_loads,
        };
    }
    fn keepImportsFromCommonJsModules(*_, found: *ImportsFoundInCommonJs): void! {
        _.failures.appendSlice(found.failures.items)?;
        const empty_ctx: void = undefined;
        std.mem.sort(PendingFailure, _.failures.items, empty_ctx, lessThanPendingFailure);
        _.dropped_commonjs_names.deinit();
        _.dropped_commonjs_names = found.dropped_names;
        found.dropped_names = std.array_list.Managed(CommonJsImport).init(_.alloc);
        _.absent_commonjs_names.deinit();
        _.absent_commonjs_names = found.absent_names;
        found.absent_names = std.array_list.Managed(AbsentCommonJsEntry).init(_.alloc);
        _.commonjs_imports.deinit();
        _.commonjs_imports = found.imports;
        found.imports = std.array_list.Managed(CommonJsImport).init(_.alloc);
        _.commonjs_namespace_loads.deinit();
        _.commonjs_namespace_loads = found.namespace_loads;
        found.namespace_loads = std.array_list.Managed(FileId).init(_.alloc);
    }
    fn findTable(module: ModuleRef): usize? {
        const file = switch (module) { .File f => f, else => return null };
        const idx = file.raw as usize;
        if (idx >= _.table_by_file.items.len) return null;
        const table = _.table_by_file.items[idx];
        if (table == NO_TABLE) return null;
        return table as usize;
    }
    fn tableOf(file: FileId): FileTable? {
        const idx_opt = _.findTable(ModuleRef{ .File = file });
        if (idx_opt == null) return null;
        return _.tables.items[idx_opt.?];
    }
    fn followGetter(resolved: ResolvedName): ResolvedName {
        const s = switch (resolved.resolution) { .Synthetic d => d, else => return resolved };
        if (res := _.commonjs.find(s.module, s.name)) {
            return ResolvedName{ resolution: res, requirement: resolved.requirement };
        }
        return resolved;
    }
    fn follow(resolved: ResolvedName): ResolvedName {
        switch (resolved.resolution) {
            .Synthetic s => { if (_.commonjs.isCopied(s.module, s.name)) return resolved; },
            else => {},
        }
        return _.followGetter(resolved);
    }
    fn resolve(host: *const ExportsHostView, module: FileId, name: Atom): ResolvedName {
        if (node := _.index.get(NodeKeyU64.pack(NodeKey{ file: module, name: name }))) { return _.results.items[node].resolved; }
        const res: Resolution = if (table := _.tableOf(module))
            (if (name == KNOWN_DEFAULT && !table.may_be_mocked)
                Resolution{ .NotFound = undefined }
            else
                table.dynamic_targets.forName(host, module, name))
        else
            capturedResolution(host, ModuleRef{ .File = module }, name);
        return _.follow(ResolvedName.new(res));
    }
    fn resolveIn(host: *const ExportsHostView, target: ModuleRef, name: Atom): ResolvedName {
        if (file := host.module_table_file_fn(host.ctx, target)) { return _.resolve(host, file, name); }
        return _.follow(ResolvedName.new(capturedResolution(host, target, name)));
    }
    fn resolveRequired(host: *const ExportsHostView, target: ModuleRef, name: Atom): ResolvedName {
        const resolved = _.resolveIn(host, target, name);
        if (host.module_table_file_fn(host.ctx, target) != null) { return resolved; }
        return _.followGetter(resolved);
    }
    fn findCommonJsExporter(host: *const ExportsHostView, named: ModuleRef, name: Atom): FileId? {
        const file_opt = host.module_table_file_fn(host.ctx, named);
        const _opt_file = file_opt;
        if (_opt_file == null) return host.module_find_commonjs_file_fn(host.ctx, named); const file = _opt_file.?;
        if (name == KNOWN_DEFAULT) return null;
        const _opt_table = _.tableOf(file);
        if (_opt_table == null) return null; const table = _opt_table.?;
        const target = switch (table.dynamic_targets) { .One t => t, .Empty, .Many => return null };
        if (node := _.index.get(NodeKeyU64.pack(NodeKey{ file: file, name: name }))) {
            const is_left_to_target = table.isStarNode(node) && switch (_.resolve(host, file, name).resolution) { .Synthetic s => s.module.eql(target), else => false };
            if (!is_left_to_target) return null;
        }
        return host.module_find_commonjs_file_fn(host.ctx, target);
    }
    fn isHiddenFromNamespace(host: *const ExportsHostView, named: ModuleRef, name: Atom): bool {
        if (exporter := _.findCommonJsExporter(host, named, name)) {
            return _.commonjs.isHidden(ModuleRef{ .File = exporter }, name);
        }
        return false;
    }
    fn leavesOutNames(file: FileId): bool { if (table := _.tableOf(file)) return table.leaves_out_names; return false; }
    fn names(module: FileId): []const AtomResolvedPair {
        if (table := _.tableOf(module)) { return _.results.items[table.nodes.start..table.nodes.end]; }
        return _.results.items[0..0];
    }
    fn ownNames(module: FileId): []const AtomResolvedPair {
        if (table := _.tableOf(module)) { const slice = _.results.items[table.nodes.start..table.nodes.end]; return slice[0..table.own_count]; }
        return _.results.items[0..0];
    }
    fn findIndirectName(module: FileId, position: usize): IndirectSiteEntry? {
        const _opt_table = _.tableOf(module);
        if (_opt_table == null) return null; const table = _opt_table.?;
        const target_node = table.nodes.start + (position as u32);
        let lo: usize = 0;
        let hi: usize = _.indirect_sites.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const cur = _.indirect_sites.items[mid].node;
            if (cur == target_node) return _.indirect_sites.items[mid];
            if (cur < target_node) {
                lo = mid + 1;
            } else { hi = mid; }
        }
        return null;
    }
    fn findIndirectSite(module: FileId, position: usize): u32? { if (ind := _.findIndirectName(module, position)) return ind.site; return null; }
    fn exportsImportedName(module: FileId, site: u32, name: Atom): bool {
        const count = _.ownNames(module).len;
        let pos: usize = 0;
        while (pos < count) : (pos += 1) {
            if (ind := _.findIndirectName(module, pos)) { if (ind.site == site && ind.name == name) return true; }
        }
        return false;
    }
    fn filesSearchedFor(alloc: std.mem.Allocator, module: FileId, name: Atom): std.array_list.Managed(FileId)! {
        let searched = std.array_list.Managed(u32).init(alloc);
        defer searched.deinit();
        if (start := _.findTable(ModuleRef{ .File = module })) { searched.append(start as u32)?; }
        let next: usize = 0;
        while (next < searched.items.len) : (next += 1) {
            const table = searched.items[next] as usize;
            const file = _.files.items[table];
            const node_opt = _.index.get(NodeKeyU64.pack(NodeKey{ file: file, name: name }));
            const _opt_is_star = node_opt;
            const is_star = if (_opt_is_star != null) _.tables.items[table].isStarNode(_opt_is_star.?) else false;
            if (!is_star && _.findStatementAheadOfStars(file, name) == null) continue;
            for (target of _.star_tables.items[table].items) {
                const key = NodeKeyU64.pack(NodeKey{ file: _.files.items[target], name: name });
                if (!_.index.contains(key)) continue;
                let already = false;
                for (existing of searched.items) {
                    if (existing == target) { already = true; break; }
                }
                if (!already) searched.append(target)?;
            }
        }
        let out = std.array_list.Managed(FileId).init(alloc);
        errdefer out.deinit();
        out.ensureTotalCapacity(searched.items.len)?;
        for (t of searched.items) { out.appendAssumeCapacity(_.files.items[t]); }
        return out;
    }
    fn namesBehind(
        alloc: std.mem.Allocator, host: *const ExportsHostView, file: FileId, name: Atom,
    ): std.array_list.Managed(NodeKey)! {
        let found = std.array_list.Managed(NodeKey).init(alloc);
        errdefer found.deinit();
        let seen = std.AutoHashMap(u64, void).init(alloc);
        defer seen.deinit();
        const start_key = NodeKey{ file: file, name: name };
        found.append(start_key)?;
        seen.put(NodeKeyU64.pack(start_key), undefined)?;
        let next: usize = 0;
        while (next < found.items.len) : (next += 1) {
            const cur = found.items[next];
            const _opt_table = _.findTable(ModuleRef{ .File = cur.file });
            if (_opt_table == null) continue; const table = _opt_table.?;
            const _opt_node = _.index.get(NodeKeyU64.pack(cur));
            if (_opt_node == null) continue; const node = _opt_node.?;
            const is_star = _.tables.items[table].isStarNode(node);
            if (!is_star) {
                const own_pos = (node - _.tables.items[table].nodes.start) as usize;
                if (ind := _.findIndirectName(cur.file, own_pos)) {
                    const scan = host.scan_of_fn(host.ctx, cur.file);
                    switch (scan.sites[ind.site]) {
                        .Module m => switch (m) {
                            .File target => {
                                const nk = NodeKey{ file: target, name: ind.name };
                                const pk = NodeKeyU64.pack(nk);
                                if (!seen.contains(pk)) { seen.put(pk, undefined)?; found.append(nk)?; }
                            },
                            else => {},
                        },
                        else => {},
                    }
                }
                if (_.findStatementAheadOfStars(cur.file, cur.name) == null) continue;
            }
            for (target of _.star_tables.items[table].items) {
                const nk = NodeKey{ file: _.files.items[target], name: cur.name };
                const pk = NodeKeyU64.pack(nk);
                if (_.index.contains(pk) && !seen.contains(pk)) { seen.put(pk, undefined)?; found.append(nk)?; }
            }
        }
        return found;
    }
    fn hasDynamicNames(module: ModuleRef): bool {
        const _opt_table = _.findTable(module);
        if (_opt_table == null) return true; const table = _opt_table.?;
        return !_.tables.items[table].dynamic_targets.isEmpty();
    }
    fn findStatementAheadOfStars(module: FileId, name: Atom): Resolution? {
        let lo: usize = 0;
        let hi: usize = _.statements_ahead_of_stars.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const cur = _.statements_ahead_of_stars.items[mid].key;
            if (cur.file.raw == module.raw && cur.name == name) { return _.statements_ahead_of_stars.items[mid].resolution; }
            if (cur.file.raw < module.raw || (cur.file.raw == module.raw && cur.name < name)) {
                lo = mid + 1;
            } else { hi = mid; }
        }
        return null;
    }
    fn findStatementOrResult(module: FileId, name: Atom): Resolution? {
        if (stmt := _.findStatementAheadOfStars(module, name)) return stmt;
        if (node := _.index.get(NodeKeyU64.pack(NodeKey{ file: module, name: name }))) { return _.results.items[node].resolved.resolution; }
        return null;
    }
    fn keepNamesThatMocksMaySettle(*_, host: *const ExportsHostView): void! {
        if (!_.some_file_may_be_mocked) return;
        let statements = std.array_list.Managed(MockSettledEntry).init(_.alloc);
        defer statements.deinit();
        let waiting = std.array_list.Managed(MockSettledEntry).init(_.alloc);
        defer waiting.deinit();
        for (file of _.files.items) {
            const own_count = _.ownNames(file).len;
            const all_names = _.names(file);
            let pos: usize = 0;
            for (entry of all_names) {
                const is_amb = switch (entry.resolved.resolution) { .Ambiguous => true, else => false };
                if (!is_amb) { pos += 1; continue; }
                if (pos >= own_count) {
                    let single_source: FileId? = null;
                    let count: usize = 0;
                    if (ti := _.findTable(ModuleRef{ .File = file })) {
                        for (t of _.star_tables.items[ti].items) {
                            const named = _.files.items[t];
                            if (_.index.contains(NodeKeyU64.pack(NodeKey{ file: named, name: entry.name }))) {
                                single_source = named;
                                count += 1;
                                if (count > 1) break;
                            }
                        }
                    }
                    if (count == 1) {
                        waiting.append(MockSettledEntry{
                            key: NodeKey{ file: file, name: entry.name },
                            target: ModuleAtomKey{ module: ModuleRef{ .File = single_source.? }, name: entry.name },
                        })?;
                    }
                    pos += 1;
                    continue;
                }
                if (ind := _.findIndirectName(file, pos)) {
                    const scan = host.scan_of_fn(host.ctx, file);
                    switch (scan.sites[ind.site]) {
                        .Module exporter => {
                            statements.append(MockSettledEntry{
                                key: NodeKey{ file: file, name: entry.name },
                                target: ModuleAtomKey{ module: exporter, name: ind.name },
                            })?;
                        },
                        else => {},
                    }
                }
                pos += 1;
            }
        }
        let found = std.array_list.Managed(MockSettledEntry).init(_.alloc);
        defer found.deinit();
        for (st of statements.items) {
            let searched_in_mock = false;
            switch (st.target.module) {
                .File f => {
                    let searched = _.filesSearchedFor(_.alloc, f, st.target.name)?;
                    defer searched.deinit();
                    for (sf of searched.items) {
                        if (t := _.tableOf(sf)) {
                            if (t.may_be_mocked) { searched_in_mock = true; break; }
                        }
                    }
                },
                else => {},
            }
            if (searched_in_mock) {
                found.append(st)?;
            } else { waiting.append(st)?; }
        }
        const empty_ctx: void = undefined;
        while (found.items.len > 0) {
            _.names_that_mocks_may_settle.appendSlice(found.items)?;
            found.clearRetainingCapacity();
            std.mem.sort(MockSettledEntry, _.names_that_mocks_may_settle.items, empty_ctx, lessThanMockSettled);
            let next_waiting = std.array_list.Managed(MockSettledEntry).init(_.alloc);
            errdefer next_waiting.deinit();
            for (w of waiting.items) {
                const comes_from_kept = switch (w.target.module) { .File f => _.findNameThatMockMaySettle(f, w.target.name) != null, else => false };
                if (comes_from_kept) {
                    found.append(w)?;
                } else { next_waiting.append(w)?; }
            }
            waiting.deinit();
            waiting = next_waiting;
        }
        // Retain failures not settled by mocks
        let write_idx: usize = 0;
        let read_idx: usize = 0;
        while (read_idx < _.failures.items.len) : (read_idx += 1) {
            const pending = _.failures.items[read_idx];
            let keep = true;
            switch (pending.failure.kind) {
                .ExportAmbiguous d => {
                    for (k of _.names_that_mocks_may_settle.items) {
                        if (k.key.file.raw == pending.failure.importer.raw
                            && k.target.module.eql(d.exporter)
                            && k.target.name == d.name)
                        { keep = false; break; }
                    }
                },
                else => {},
            }
            if (keep) { _.failures.items[write_idx] = pending; write_idx += 1; }
        }
        _.failures.shrinkRetainingCapacity(write_idx);
    }
    fn findNameThatMockMaySettle(file: FileId, name: Atom): ModuleAtomKey? {
        let lo: usize = 0;
        let hi: usize = _.names_that_mocks_may_settle.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const cur = _.names_that_mocks_may_settle.items[mid].key;
            if (cur.file.raw == file.raw && cur.name == name) { return _.names_that_mocks_may_settle.items[mid].target; }
            if (cur.file.raw < file.raw || (cur.file.raw == file.raw && cur.name < name)) {
                lo = mid + 1;
            } else { hi = mid; }
        }
        return null;
    }
    fn findWhereNamesLead(start_module: ModuleRef, start_name: Atom): ModuleAtomKey {
        let module = start_module;
        let name = start_name;
        const limit = _.names_that_mocks_may_settle.items.len + 1;
        let step: usize = 0;
        while (step < limit) : (step += 1) {
            const file = switch (module) { .File f => f, else => break };
            if (next := _.findNameThatMockMaySettle(file, name)) {
                module = next.module;
                name = next.name;
            } else { break; }
        }
        return ModuleAtomKey{ module: module, name: name };
    }
    fn isBarrelWhereNothingIsMocked(exporter: ModuleRef): bool { return !_.some_file_may_be_mocked && _.hasDynamicNames(exporter); }
    fn isBarrelWhereAFileMayBeMocked(exporter: ModuleRef): bool {
        if (!_.some_file_may_be_mocked) return false;
        const _opt_table_idx = _.findTable(exporter);
        if (_opt_table_idx == null) return false; const table_idx = _opt_table_idx.?;
        const table = &_.tables.items[table_idx];
        return !table.may_be_mocked && !table.dynamic_targets.isEmpty();
    }
    fn followsEveryStar(module: FileId): bool { if (table := _.tableOf(module)) return table.follows_every_star; return false; }
    fn failuresOf(file: FileId): []const PendingFailure {
        const items = _.failures.items;
        let lo: usize = 0;
        let hi: usize = items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (items[mid].failure.importer.raw < file.raw) {
                lo = mid + 1;
            } else { hi = mid; }
        }
        const start = lo;
        hi = items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (items[mid].failure.importer.raw <= file.raw) {
                lo = mid + 1;
            } else { hi = mid; }
        }
        return items[start..lo];
    }
    fn filesThatStarsBringNameFrom(alloc: std.mem.Allocator, file: FileId, name: Atom): std.array_list.Managed(FileId)! {
        let out = std.array_list.Managed(FileId).init(alloc);
        errdefer out.deinit();
        const _opt_table_idx = _.findTable(ModuleRef{ .File = file });
        if (_opt_table_idx == null) return out; const table_idx = _opt_table_idx.?;
        for (target of _.star_tables.items[table_idx].items) {
            const named = _.files.items[target];
            if (_.index.contains(NodeKeyU64.pack(NodeKey{ file: named, name: name }))) { out.append(named)?; }
        }
        return out;
    }
}

// ---------------------------------------------------------------------------
// UTF-16 code unit ordering & final export assembly (1:1 with exports.rs)
// ---------------------------------------------------------------------------

pub fn compareCodeUnits(a: []const u8, b: []const u8): std.math.Order {
    let ia: usize = 0;
    let ib: usize = 0;
    while (ia < a.len && ib < b.len) {
        const ba = a[ia];
        const bb = b[ib];
        if (ba < 0x80 && bb < 0x80) {
            if (ba != bb) return std.math.order(ba, bb);
            ia += 1;
            ib += 1;
            continue;
        }
        const cp_a = decodeUtf8Codepoint(a, &ia);
        const cp_b = decodeUtf8Codepoint(b, &ib);
        if (cp_a != cp_b) {
            const u16_a: u32 = if (cp_a > 0xFFFF) 0xD800 + ((cp_a - 0x10000) >> 10) else cp_a;
            const u16_b: u32 = if (cp_b > 0xFFFF) 0xD800 + ((cp_b - 0x10000) >> 10) else cp_b;
            if (u16_a != u16_b) return std.math.order(u16_a, u16_b);
            return std.math.order(cp_a, cp_b);
        }
    }
    return std.math.order(a.len - ia, b.len - ib);
}

fn decodeUtf8Codepoint(bytes: []const u8, idx: *usize): u32 {
    const first = bytes[idx.*];
    if (first < 0x80) { idx.* += 1; return first; }
    if ((first & 0xE0) == 0xC0 && idx.* + 1 < bytes.len) {
        const cp: u32 = (((first & 0x1F) as u32) << 6) | ((bytes[idx.* + 1] & 0x3F) as u32);
        idx.* += 2;
        return cp;
    }
    if ((first & 0xF0) == 0xE0 && idx.* + 2 < bytes.len) {
        const cp: u32 = (((first & 0x0F) as u32) << 12)
            | (((bytes[idx.* + 1] & 0x3F) as u32) << 6)
            | ((bytes[idx.* + 2] & 0x3F) as u32);
        idx.* += 3;
        return cp;
    }
    if ((first & 0xF8) == 0xF0 && idx.* + 3 < bytes.len) {
        const cp: u32 = (((first & 0x07) as u32) << 18)
            | (((bytes[idx.* + 1] & 0x3F) as u32) << 12)
            | (((bytes[idx.* + 2] & 0x3F) as u32) << 6)
            | ((bytes[idx.* + 3] & 0x3F) as u32);
        idx.* += 4;
        return cp;
    }
    idx.* += 1;
    return first;
}

struct AtomSortCtx { host: *const ExportsHostView }

fn lessThanAtomByCodeUnits(ctx: AtomSortCtx, a: Atom, b: Atom): bool {
    const ba = ctx.host.atom_bytes_fn(ctx.host.ctx, a);
    const bb = ctx.host.atom_bytes_fn(ctx.host.ctx, b);
    return compareCodeUnits(ba, bb) == .lt;
}

fn lessThanExportByCodeUnits(ctx: AtomSortCtx, a: ModuleExport, b: ModuleExport): bool {
    const ba = ctx.host.atom_bytes_fn(ctx.host.ctx, a.name);
    const bb = ctx.host.atom_bytes_fn(ctx.host.ctx, b.name);
    return compareCodeUnits(ba, bb) == .lt;
}

pub fn findAmbiguousNames(
    alloc: std.mem.Allocator, host: *const ExportsHostView, tables: *const ExportTables, file: FileId,
): std.array_list.Managed(Atom)! {
    let ambiguous = std.array_list.Managed(Atom).init(alloc);
    errdefer ambiguous.deinit();
    for (entry of tables.names(file)) {
        const is_amb = switch (entry.resolved.resolution) { .Ambiguous => true, else => false };
        if (is_amb && tables.findNameThatMockMaySettle(file, entry.name) == null) { ambiguous.append(entry.name)?; }
    }
    std.mem.sort(Atom, ambiguous.items, AtomSortCtx{ host: host }, lessThanAtomByCodeUnits);
    return ambiguous;
}

pub fn finishExports(
    alloc: std.mem.Allocator, host: *const ExportsHostView, tables: *const ExportTables, synthetic: SyntheticExportLookup,
    file: FileId,
): std.array_list.Managed(ModuleExport)! {
    const own_count = tables.ownNames(file).len;
    const scan = host.scan_of_fn(host.ctx, file);
    const all_names = tables.names(file);
    let exports = std.array_list.Managed(ModuleExport).init(alloc);
    errdefer exports.deinit();
    let position: usize = 0;
    for (entry of all_names) {
        const exported_name = entry.name;
        const resolved = entry.resolved;
        const is_own = position < own_count;
        const own_stmt = if (is_own) tables.findStatementAheadOfStars(file, exported_name) else null;
        const _opt_active_res = own_stmt;
        const active_res = if (_opt_active_res != null) _opt_active_res.? else resolved.resolution;
        let binding_opt: ExportBinding? = null;
        switch (active_res) {
            .Variable sym => {
                let searched_here: ModuleAtomKey? = null;
                if (is_own) {
                    if (ind := tables.findIndirectName(file, position)) {
                        switch (scan.sites[ind.site]) {
                            .Module exporter => {
                                if (tables.isBarrelWhereAFileMayBeMocked(exporter)) {
                                    switch (exporter) {
                                        .File barrel => {
                                            let searched = tables.filesSearchedFor(alloc, barrel, ind.name)?;
                                            defer searched.deinit();
                                            for (sf of searched.items) {
                                                if (sf.raw == file.raw) {
                                                    searched_here = ModuleAtomKey{ module: exporter, name: ind.name };
                                                    break;
                                                }
                                            }
                                        },
                                        else => {},
                                    }
                                }
                            },
                            else => {},
                        }
                    }
                }
                if (sh := searched_here) {
                    binding_opt = ExportBinding{
                        .Indirect = ModuleNameData{ module: sh.module, name: sh.name },
                    };
                } else {
                    binding_opt = ExportBinding{ .Variable = sym };
                }
            },
            .Namespace ns => {
                binding_opt = ExportBinding{ .Namespace = ns };
            },
            .Synthetic s => {
                binding_opt = ExportBinding{ .Synthetic = synthetic.idOf(s.module, s.name) };
            },
            .RuntimeMember rm => {
                binding_opt = ExportBinding{
                    .Synthetic = synthetic.idOf(ModuleRef{ .Runtime = rm.module }, rm.name),
                };
            },
            .LiveName ln => {
                let target_mod = ln.module;
                let target_name = ln.name;
                if (is_own && resolved.canBeAmbiguous()) {
                    if (ind := tables.findIndirectName(file, position)) {
                        switch (scan.sites[ind.site]) {
                            .Module exporter => switch (exporter) {
                                .File barrel => {
                                    if (tables.followsEveryStar(barrel)) { target_mod = exporter; target_name = ind.name; }
                                },
                                else => {},
                            },
                            else => {},
                        }
                    }
                }
                binding_opt = ExportBinding{
                    .Indirect = ModuleNameData{ module: target_mod, name: target_name },
                };
            },
            .DynamicStar ds => {
                if (is_own) {
                    let target_mod = ModuleRef{ .File = ds.module };
                    let target_name = ds.name;
                    if (ind := tables.findIndirectName(file, position)) {
                        switch (scan.sites[ind.site]) {
                            .Module exporter => {
                                if (tables.isBarrelWhereNothingIsMocked(exporter)
                                    || tables.isBarrelWhereAFileMayBeMocked(exporter))
                                { target_mod = exporter; target_name = ind.name; }
                            },
                            else => {},
                        }
                    }
                    binding_opt = ExportBinding{
                        .Indirect = ModuleNameData{ module: target_mod, name: target_name },
                    };
                }
            },
            .Ambiguous => {
                if (settled := tables.findNameThatMockMaySettle(file, exported_name)) {
                    binding_opt = ExportBinding{
                        .Indirect = ModuleNameData{ module: settled.module, name: settled.name },
                    };
                }
            },
            .Unloadable, .NotFound => {},
        }
        if (binding := binding_opt) {
            const origin: ExportOrigin = if (is_own)
                ExportOrigin{ .Own = undefined }
            else
                ExportOrigin{ .Star = resolved.canBeAmbiguous() };
            exports.append(ModuleExport{ name: exported_name, binding: binding, origin: origin, is_read_from_object: true })?;
        }
        position += 1;
    }
    std.mem.sort(ModuleExport, exports.items, AtomSortCtx{ host: host }, lessThanExportByCodeUnits);
    return exports;
}
