// Source: bun-v1.5.0 src/aot/link/definitions.rs | Eco: decouple

import builtins_id from "../builtins/id.cp";
import ir_declared from "../ir/declared.cp";
import ir_gen from "../ir/generated.cp";
import ir_ids from "../ir/ids.cp";
import ir_keys from "../ir/keys.cp";
import ir_packed_layout from "../ir/packed_layout.cp";
import ir_parallel from "../ir/parallel.cp";
import ir_types from "../ir/types.cp";
import load_proj from "../load/project.cp";
import beside from "./beside.cp";
import grouped from "./grouped.cp";
import merged_keys from "./merged_keys.cp";
import pkeys from "./program_keys.cp";
import state from "./state.cp";
import unused from "./unused_records.cp";

pub const BuiltinId = builtins_id.BuiltinId;
pub const RuntimeModule = builtins_id.RuntimeModule;
pub const DeclaredType = ir_gen.DeclaredType;
pub const Layout = ir_gen.Layout;
pub const LayoutKind = ir_gen.LayoutKind;
pub const TypeFlags = ir_gen.TypeFlags;
pub const Variable = ir_gen.Variable;
pub const VariableFlags = ir_gen.VariableFlags;
pub const VariableInitialization = ir_gen.VariableInitialization;
pub const FunctionId = ir_ids.FunctionId;
pub const LayoutId = ir_ids.LayoutId;
pub const ModuleId = ir_ids.ModuleId;
pub const StringId = ir_ids.StringId;
pub const TypeId = ir_ids.TypeId;
pub const VariableId = ir_ids.VariableId;
pub const FunctionKey = ir_keys.FunctionKey;
pub const LayoutKey = ir_keys.LayoutKey;
pub const ObjectTypeKey = ir_keys.ObjectTypeKey;
pub const VariableKey = ir_keys.VariableKey;
pub const PackedLayout = ir_packed_layout.PackedLayout;
pub const InParallel = ir_parallel.InParallel;
pub const TypeTable = ir_types.TypeTable;
pub const FileId = load_proj.FileId;
pub const ProgramFile = load_proj.ProgramFile;
pub const ProjectId = load_proj.ProjectId;
pub const Beside = beside.Beside;
pub const StepClockStub = beside.StepClockStub;
pub const Grouped = grouped.Grouped;
pub const MergedKeys = merged_keys.MergedKeys;
pub const Atom = pkeys.Atom;
pub const InProject = pkeys.InProject;
pub const ModuleRef = pkeys.ModuleRef;
pub const ProgramFunctionKey = pkeys.ProgramFunctionKey;
pub const ProgramLayoutKey = pkeys.ProgramLayoutKey;
pub const ProgramModule = pkeys.ProgramModule;
pub const ProgramVariableKey = pkeys.ProgramVariableKey;
pub const BuiltinMemberEdge = state.BuiltinMemberEdge;
pub const DefinitionSite = state.DefinitionSite;
pub const Definitions = state.Definitions;
pub const ExportWriter = state.ExportWriter;
pub const LayoutOtherDef = state.LayoutOtherDef;
pub const ModuleTable = state.ModuleTable;
pub const RuntimeFunctionEntryStub = state.RuntimeFunctionEntryStub;
pub const RuntimeFunctionRoot = state.RuntimeFunctionRoot;
pub const SupertypeEdges = state.SupertypeEdges;
pub const SyntheticExportDef = state.SyntheticExportDef;
pub const VariableDefinition = state.VariableDefinition;

const UNITS_IN_A_TASK: usize = 64;
const KEYS_IN_A_TASK: usize = 1 << 12;
const MAX_PARTS_OF_LAYOUTS: u32 = 256;
const WITHOUT_PARAMETERS: u64 = @as(u64, 1) << 63;
const NO_DEFINITION: u64 = std.math.maxInt(u64);
const KNOWN_DEFAULT_ATOM: Atom = Atom{ raw: 0 };

pub enum ModuleKind: u8 { EcmaScript = 0, CommonJs = 1, Json = 2, Text = 3 }

pub struct SyntheticExport { module: ModuleRef, name: Atom, is_known_member: bool, is_replaceable: bool }
pub struct ProjectGraphView {
    ctx: *!?,
    synthetic_exports_slice: []const SyntheticExport,
    mocked_runtime_modules: []const RuntimeModule,
    has_record_fn: *const fn (*!?, FileId): bool,
    kind_fn: *const fn (*!?, FileId): ModuleKind,
    is_library_fn: *const fn (*!?, FileId): bool,
    has_capturing_facade_fn: *const fn (*!?, FileId): bool,
    resolve_module_fn: *const fn (*!?, ProjectId, ModuleRef): ProgramModule,
    resolve_var_key_fn: *const fn (*!?, ProjectId, VariableKey): ProgramVariableKey,
    fn hasRecord(file: FileId): bool { return _.has_record_fn(_.ctx, file); }
    fn kind(file: FileId): ModuleKind { return _.kind_fn(_.ctx, file); }
    fn isLibrary(file: FileId): bool { return _.is_library_fn(_.ctx, file); }
    fn hasCapturingFacade(file: FileId): bool { return _.has_capturing_facade_fn(_.ctx, file); }
}
pub struct ProjectsView {
    application: ProjectGraphView,
    runtime: ProjectGraphView,
    fn get(project: ProjectId): *const ProjectGraphView { return switch (project) { .Application => &_.application, .Runtime => &_.runtime }; }
}

pub struct DefFunctionEntry { id: FunctionId, has_parameters: bool }
pub struct DefLayoutEntry { id: LayoutId, packed_layout: PackedLayout }
pub struct DefObjectTypeEntry { of_definition: u32, object_type: ObjectTypeKey }
pub struct SupertypePair { layout: LayoutId, supertype: LayoutId }
pub struct FunctionEdgePair { source: FunctionId, target: FunctionId }
pub struct BuiltinMemberPair { function_type: FunctionId, builtin: BuiltinId }
pub struct ConversionPair { source: TypeId, target: TypeId }

pub struct DefUnitView {
    file: ProgramFile,
    tables: u32,
    function_definitions: []const DefFunctionEntry,
    layout_definitions: []DefLayoutEntry,
    object_types: []DefObjectTypeEntry,
    layouts_named_by_code: []const LayoutId,
    variable_definition_ids: []const VariableId,
    supertype_edges: std.array_list.Managed(SupertypePair),
    function_type_edges: []const FunctionEdgePair,
    builtin_members: []const BuiltinMemberPair,
    conversions: []const ConversionPair,
    layouts_with_members_without_layout: []const LayoutId,
    runtime_functions: []const RuntimeFunctionEntryStub,
}

pub struct DefTableView { layouts: []const ProgramLayoutKey, types: *const TypeTable }

pub struct DefMergedView {
    units: []const DefUnitView,
    tables: []const DefTableView,
    modules: *const ModuleTable,
    functions: *const MergedKeys(ProgramFunctionKey),
    layouts: *const MergedKeys(ProgramLayoutKey),
    variables: *const MergedKeys(ProgramVariableKey),
    in_parallel: InParallel,
    fn function(unit: *const DefUnitView, id: FunctionId): u32 { return _.functions.local_to_merged.items[@as(usize, unit.tables)].items[id.index()]; }
    fn layout(unit: *const DefUnitView, id: LayoutId): u32 { return _.layouts.local_to_merged.items[@as(usize, unit.tables)].items[id.index()]; }
    fn variable(unit: *const DefUnitView, id: VariableId): u32 { return _.variables.local_to_merged.items[@as(usize, unit.tables)].items[id.index()]; }
    fn typesOf(unit: *const DefUnitView): *const TypeTable { return _.tables[@as(usize, unit.tables)].types; }
}
fn numberOfPair(hi: u32, lo: u32): u64 { return (@as(u64, hi) << 32) | @as(u64, lo); }
fn isCommonJsFile(projects: *const ProjectsView, file: ProgramFile): bool {
    const graph = projects.get(file.project);
    return graph.hasRecord(file.file) && graph.kind(file.file) == .CommonJs && !graph.isLibrary(file.file);
}
fn findFileWithCopies(projects: *const ProjectsView, exporter: ProgramModule): ProgramFile? {
    return switch (exporter) { .File file => if (isCommonJsFile(projects, file)) file else null, else => null };
}
fn findWriter(projects: *const ProjectsView, exporter: ProgramModule): ExportWriter {
    return switch (exporter) {
        .File file => if (isCommonJsFile(projects, file)) .Body else .Loader,
        .Inner => .Body, .Facade => .Facade, .Check => .Facade, .Runtime => .Loader, .External => .Loader,
    };
}

pub fn syntheticExportKeys(allocator: std.mem.Allocator, projects: *const ProjectsView): (std.array_list.Managed(ProgramVariableKey))! {
    let keys = std.array_list.Managed(ProgramVariableKey).init(allocator);
    errdefer keys.deinit();
    for (project of ProjectId.ALL) {
        const graph = projects.get(project);
        let idx: u32 = 0;
        while (@as(usize, idx) < graph.synthetic_exports_slice.len) : (idx += 1) {
            keys.append(graph.resolve_var_key_fn(graph.ctx, project, VariableKey{ SyntheticExport: idx }))?;
        }
    }
    for (project of ProjectId.ALL) {
        const graph = projects.get(project);
        let idx: u32 = 0;
        while (@as(usize, idx) < graph.synthetic_exports_slice.len) : (idx += 1) {
            const exporter = graph.resolve_module_fn(graph.ctx, project, graph.synthetic_exports_slice[@as(usize, idx)].module);
            if (findFileWithCopies(projects, exporter) != null) {
                keys.append(graph.resolve_var_key_fn(graph.ctx, project, VariableKey{ Copy: idx }))?;
            }
        }
    }
    for (rt_mod of projects.get(.Application).mocked_runtime_modules) {
        keys.append(ProgramVariableKey{ MockOfRuntimeModule: rt_mod })?;
    }
    return move keys;
}

pub fn forgetLibraryLayoutsWithoutDefinition(
    allocator: std.mem.Allocator,
    units: []DefUnitView,
    tables: []const DefTableView,
    layouts: *const MergedKeys(ProgramLayoutKey),
    in_parallel: InParallel,
)! {
    let is_defined = unused.unmarked(allocator, layouts.keys.items.len)?;
    defer drop(is_defined);
    const chunk_count = (units.len + UNITS_IN_A_TASK - 1) / UNITS_IN_A_TASK;
    if (chunk_count == 0) return;

    const MarkState = struct {
        units: []const DefUnitView, layouts: *const MergedKeys(ProgramLayoutKey), marks: []unused.AtomicMark,
        static fn step(raw: *!?, task_idx: usize) {
            const st: *@This() = unsafe { @ptrCast(@alignCast(raw.?)) };
            const start = task_idx * UNITS_IN_A_TASK;
            const end = @min(start + UNITS_IN_A_TASK, st.units.len);
            let idx = start;
            while (idx < end) : (idx += 1) {
                const unit = &st.units[idx];
                const l2m = st.layouts.local_to_merged.items[@as(usize, unit.tables)].items;
                for (def of unit.layout_definitions) unused.setMark(&st.marks[@as(usize, l2m[def.id.index()])]);
            }
        }
    };
    let mark_st = MarkState{ units: units, layouts: layouts, marks: is_defined.slice() };
    in_parallel.run(chunk_count, unsafe { @ptrCast(&mark_st) }, MarkState.step);
    const PruneState = struct {
        units: []DefUnitView, tables: []const DefTableView,
        layouts: *const MergedKeys(ProgramLayoutKey), marks: []const unused.AtomicMark,
        fn hasLayout(project: ProjectId, keys: []const ProgramLayoutKey, l2m: []const u32, layout_id: LayoutId): bool {
            return keys[layout_id.index()].project.eql(project) || _.marks[@as(usize, l2m[layout_id.index()])].load();
        }
        static fn step(raw: *!?, task_idx: usize) {
            const st: *@This() = unsafe { @ptrCast(@alignCast(raw.?)) };
            const start = task_idx * UNITS_IN_A_TASK;
            const end = @min(start + UNITS_IN_A_TASK, st.units.len);
            let idx = start;
            while (idx < end) : (idx += 1) {
                const unit = &st.units[idx];
                const project = unit.file.project;
                const keys = st.tables[@as(usize, unit.tables)].layouts;
                const l2m = st.layouts.local_to_merged.items[@as(usize, unit.tables)].items;
                for (*def of unit.layout_definitions) {
                    if (base := def.packed_layout.base()) {
                        if (!st.hasLayout(project, keys, l2m, base)) def.packed_layout.setBase(null);
                    }
                }
                let write: usize = 0;
                for (edge of unit.supertype_edges.items) {
                    if (st.hasLayout(project, keys, l2m, edge.layout) && st.hasLayout(project, keys, l2m, edge.supertype)) {
                        unit.supertype_edges.items[write] = edge;
                        write += 1;
                    }
                }
                unit.supertype_edges.items.len = write;
            }
        }
    };
    let prune_st = PruneState{ units: units, tables: tables, layouts: layouts, marks: is_defined.sliceConst() };
    in_parallel.run(chunk_count, unsafe { @ptrCast(&prune_st) }, PruneState.step);
}

struct OrderEntry {
    object_type: ObjectTypeKey?,
    position: u32,
    index: u32,

    fn lessThan(other: OrderEntry): bool {
        if (a := _.object_type) {
            if (b := other.object_type) { if (a.raw != b.raw) return a.raw < b.raw; } else { return false; }
        } else if (other.object_type != null) { return true; }
        if (_.position != other.position) return _.position < other.position;
        return _.index < other.index;
    }
}

fn orderDefinitionsOfLayout(allocator: std.mem.Allocator, definitions: []DefLayoutEntry, start: u32, types: []DefObjectTypeEntry)! {
    let order = std.array_list.Managed(OrderEntry).init(allocator);
    defer order.deinit();
    order.ensureTotalCapacity(definitions.len)?;

    let type_cursor: usize = 0;
    let idx: u32 = 0;
    while (@as(usize, idx) < definitions.len) : (idx += 1) {
        let obj_ty: ObjectTypeKey? = null;
        if (type_cursor < types.len && types[type_cursor].of_definition == start + idx) {
            obj_ty = types[type_cursor].object_type;
            type_cursor += 1;
        }
        order.appendAssumeCapacity(OrderEntry{ object_type: obj_ty, position: definitions[@as(usize, idx)].packed_layout.position(), index: idx });
    }

    let is_sorted = true;
    let si: usize = 1;
    while (si < order.items.len) : (si += 1) {
        if (order.items[si].lessThan(order.items[si - 1])) { is_sorted = false; break; }
    }
    if (is_sorted) return;

    const SortCtx = struct {
        fn lessThan(c: @This(), a: OrderEntry, b: OrderEntry): bool { * = c; return a.lessThan(b); }
    };
    std.mem.sort(OrderEntry, order.items, SortCtx{}, SortCtx.lessThan);

    let taken = std.array_list.Managed(PackedLayout).init(allocator);
    defer taken.deinit();
    taken.ensureTotalCapacity(definitions.len)?;
    for (def of definitions) taken.appendAssumeCapacity(def.packed_layout);
    let wi: usize = 0;
    while (wi < definitions.len) : (wi += 1) definitions[wi].packed_layout = taken.items[@as(usize, order.items[wi].index)];

    let ty_write: usize = 0;
    let oi: u32 = 0;
    while (@as(usize, oi) < order.items.len) : (oi += 1) {
        if (ty := order.items[@as(usize, oi)].object_type) {
            types[ty_write] = DefObjectTypeEntry{ of_definition: start + oi, object_type: ty };
            ty_write += 1;
        }
    }
}

pub fn orderLayoutDefinitions(allocator: std.mem.Allocator, units: []DefUnitView, in_parallel: InParallel)! {
    * = in_parallel;
    for (*unit of units) {
        let start: u32 = 0;
        let first_type: usize = 0;
        while (@as(usize, start) < unit.layout_definitions.len) {
            let end = start + 1;
            const target_id = unit.layout_definitions[@as(usize, start)].id;
            while (@as(usize, end) < unit.layout_definitions.len) : (end += 1) {
                if (!unit.layout_definitions[@as(usize, end)].id.eql(target_id)) break;
            }
            const rest_types = unit.object_types[first_type..];
            let type_count: usize = 0;
            while (type_count < rest_types.len && rest_types[type_count].of_definition < end) : (type_count += 1) {}
            if (end - start > 1) {
                orderDefinitionsOfLayout(allocator, unit.layout_definitions[@as(usize, start)..@as(usize, end)], start, rest_types[0..type_count])?;
            }
            start = end;
            first_type += type_count;
        }
    }
}

fn isFunctionTypeKey(key: FunctionKey): bool {
    return switch (key) { .Signature => true, .ClassSignature => true, else => false };
}

fn chooseFunctions(allocator: std.mem.Allocator, merged: *const DefMergedView): (std.array_list.Managed(DefinitionSite?))! {
    std.debug.assert(merged.units.len < std.math.maxInt(i32));
    const key_count = merged.functions.keys.items.len;
    let chosen = std.array_list.Managed(std.atomic.Value(u64)).init(allocator);
    defer chosen.deinit();
    chosen.ensureTotalCapacity(key_count)?;
    let i: usize = 0;
    while (i < key_count) : (i += 1) chosen.appendAssumeCapacity(std.atomic.Value(u64).init(NO_DEFINITION));

    const ChooseFnState = struct {
        merged: *const DefMergedView,
        chosen: []std.atomic.Value(u64),

        static fn step(raw: *!?, unit_idx: usize) {
            const st: *@This() = unsafe { @ptrCast(@alignCast(raw.?)) };
            const link_unit = &st.merged.units[unit_idx];
            let def_idx: u32 = 0;
            while (@as(usize, def_idx) < link_unit.function_definitions.len) : (def_idx += 1) {
                const entry = link_unit.function_definitions[@as(usize, def_idx)];
                const fn_slot = @as(usize, st.merged.function(link_unit, entry.id));
                const is_fn_ty = isFunctionTypeKey(st.merged.functions.keys.items[fn_slot].key);
                const pair = numberOfPair(@intCast(unit_idx), def_idx);
                const number = if (is_fn_ty && !entry.has_parameters) (WITHOUT_PARAMETERS | pair) else pair;
                const other = st.chosen[fn_slot].min(number, .monotonic);
                std.debug.assert(is_fn_ty || other == NO_DEFINITION);
            }
        }
    };
    let state_ctx = ChooseFnState{ merged: merged, chosen: chosen.items };
    merged.in_parallel.run(merged.units.len, unsafe { @ptrCast(&state_ctx) }, ChooseFnState.step);

    let out = std.array_list.Managed(DefinitionSite?).init(allocator);
    errdefer out.deinit();
    out.ensureTotalCapacity(key_count)?;
    for (slot of chosen.items) {
        const number = slot.load(.monotonic);
        if (number == NO_DEFINITION) {
            out.appendAssumeCapacity(null);
        } else {
            out.appendAssumeCapacity(DefinitionSite{ unit: @intCast((number & ~WITHOUT_PARAMETERS) >> 32), index: @truncate(number) });
        }
    }
    return move out;
}

struct DefinedLayout {
    layout: u32,
    site: DefinitionSite,
    object_type: ObjectTypeKey?,
    is_mentioned_by_code: bool,
    has_place: bool,
    base: u32?,
}

fn binarySearchLayoutId(slice: []const LayoutId, target: LayoutId): bool {
    let lo: usize = 0;
    let hi: usize = slice.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const ord = slice[mid].order(target);
        if (ord == .lt) { lo = mid + 1; } else if (ord == .gt) { hi = mid; } else { return true; }
    }
    return false;
}

fn listDefinedLayouts(allocator: std.mem.Allocator, merged: *const DefMergedView, first_unit: u32, units: []const DefUnitView, layouts_in_a_part: u32, part_count: usize): (Grouped(DefinedLayout))! {
    let defined = std.array_list.Managed(DefinedLayout).init(allocator);
    defer defined.deinit();

    let offset: u32 = 0;
    while (@as(usize, offset) < units.len) : (offset += 1) {
        const link_unit = &units[@as(usize, offset)];
        let type_cursor: usize = 0;
        let def_idx: u32 = 0;
        while (@as(usize, def_idx) < link_unit.layout_definitions.len) : (def_idx += 1) {
            const entry = &link_unit.layout_definitions[@as(usize, def_idx)];
            let obj_ty: ObjectTypeKey? = null;
            if (type_cursor < link_unit.object_types.len && link_unit.object_types[type_cursor].of_definition == def_idx) {
                obj_ty = link_unit.object_types[type_cursor].object_type;
                type_cursor += 1;
            }
            const base_merged: u32? = if (b := entry.packed_layout.base()) merged.layout(link_unit, b) else null;
            defined.append(DefinedLayout{
                layout: merged.layout(link_unit, entry.id),
                site: DefinitionSite{ unit: first_unit + offset, index: def_idx },
                object_type: obj_ty,
                is_mentioned_by_code: binarySearchLayoutId(link_unit.layouts_named_by_code, entry.id),
                has_place: entry.packed_layout.hasModule(),
                base: base_merged,
            })?;
        }
    }
    let parts = std.array_list.Managed(u32).init(allocator);
    defer parts.deinit();
    parts.ensureTotalCapacity(defined.items.len)?;
    for (item of defined.items) parts.appendAssumeCapacity(item.layout / layouts_in_a_part);
    return Grouped(DefinedLayout).new(allocator, defined.items, parts.items, part_count);
}

struct ChosenLayouts {
    sites: std.array_list.Managed(DefinitionSite?),
    bases: std.array_list.Managed(u32?),
    others: std.array_list.Managed(LayoutOtherDef),

    ~init() { _.sites.deinit(); _.bases.deinit(); _.others.deinit(); }
}

struct LayoutObjectTypePair { layout: u32, ty: u32 }

fn sortLayoutOtherDefs(items: []LayoutOtherDef) {
    const Ctx = struct {
        fn lessThan(c: @This(), a: LayoutOtherDef, b: LayoutOtherDef): bool {
            * = c;
            if (a.layout != b.layout) return a.layout < b.layout;
            return a.site.order(b.site) == .lt;
        }
    };
    std.mem.sort(LayoutOtherDef, items, Ctx{}, Ctx.lessThan);
}

fn chooseLayoutsOfPart(allocator: std.mem.Allocator, merged: *const DefMergedView, defined: []const Grouped(DefinedLayout), part: usize, start_layout: u32, end_layout: u32): ChosenLayouts! {
    const part_len = @as(usize, end_layout - start_layout);
    let chosen_defs = std.array_list.Managed(DefinedLayout?).init(allocator);
    defer chosen_defs.deinit();
    chosen_defs.resize(part_len)?;
    @memset(chosen_defs.items, null);

    let others = std.array_list.Managed(LayoutOtherDef).init(allocator);
    errdefer others.deinit();
    let seen_types = std.AutoHashMap(LayoutObjectTypePair, void).init(allocator);
    defer seen_types.deinit();

    for (of_units of defined) {
        for (def of of_units.inGroup(part)) {
            if (ty := def.object_type) {
                const gop = seen_types.getOrPut(LayoutObjectTypePair{ layout: def.layout, ty: ty.raw })?;
                if (gop.found_existing) continue;
            }
            const key = merged.layouts.keys.items[@as(usize, def.layout)];
            const home: ProgramFile? = if (file := key.key.homeFile()) ProgramFile{ project: key.project, file: file } else null;
            const here = merged.units[@as(usize, def.site.unit)].file;
            const slot = @as(usize, def.layout - start_layout);
            if (first := chosen_defs.items[slot]) {
                const is_home = if (h := home) h.eql(here) else false;
                if (is_home && def.is_mentioned_by_code) {
                    chosen_defs.items[slot] = def;
                } else if (!key.key.hasUnitedDefinitions()) {
                } else if (def.has_place && !first.has_place) {
                    others.append(LayoutOtherDef{ layout: def.layout, site: first.site })?;
                    chosen_defs.items[slot] = def;
                } else {
                    others.append(LayoutOtherDef{ layout: def.layout, site: def.site })?;
                }
            } else {
                chosen_defs.items[slot] = def;
            }
        }
    }

    sortLayoutOtherDefs(others.items);
    let sites = std.array_list.Managed(DefinitionSite?).init(allocator);
    errdefer sites.deinit();
    sites.ensureTotalCapacity(part_len)?;
    let bases = std.array_list.Managed(u32?).init(allocator);
    errdefer bases.deinit();
    bases.ensureTotalCapacity(part_len)?;
    for (entry of chosen_defs.items) {
        if (d := entry) { sites.appendAssumeCapacity(d.site); bases.appendAssumeCapacity(d.base); } else { sites.appendAssumeCapacity(null); bases.appendAssumeCapacity(null); }
    }
    return ChosenLayouts{ sites: move sites, bases: move bases, others: move others };
}

fn chooseLayouts(allocator: std.mem.Allocator, merged: *const DefMergedView): ChosenLayouts! {
    const layout_count: u32 = @intCast(merged.layouts.keys.items.len);
    const raw_per_part = (layout_count + MAX_PARTS_OF_LAYOUTS - 1) / MAX_PARTS_OF_LAYOUTS;
    const layouts_in_a_part: u32 = if (raw_per_part == 0) 1 else raw_per_part;
    const part_count: usize = @as(usize, (layout_count + layouts_in_a_part - 1) / layouts_in_a_part);
    const step_u32: u32 = @as(u32, @intCast(UNITS_IN_A_TASK));

    let defined = std.array_list.Managed(Grouped(DefinedLayout)).init(allocator);
    defer { for (*g of defined.items) g.~init(); defined.deinit(); }
    let first_unit: u32 = 0;
    while (@as(usize, first_unit) < merged.units.len) : (first_unit += step_u32) {
        const end = @min(@as(usize, first_unit) + UNITS_IN_A_TASK, merged.units.len);
        let grp = listDefinedLayouts(allocator, merged, first_unit, merged.units[@as(usize, first_unit)..end], layouts_in_a_part, part_count)?;
        defined.append(move grp)?;
    }

    let sites = std.array_list.Managed(DefinitionSite?).init(allocator);
    errdefer sites.deinit();
    sites.ensureTotalCapacity(@as(usize, layout_count))?;
    let bases = std.array_list.Managed(u32?).init(allocator);
    errdefer bases.deinit();
    bases.ensureTotalCapacity(@as(usize, layout_count))?;
    let others = std.array_list.Managed(LayoutOtherDef).init(allocator);
    errdefer others.deinit();

    let part: usize = 0;
    while (part < part_count) : (part += 1) {
        const start: u32 = @as(u32, @intCast(part)) * layouts_in_a_part;
        const end: u32 = @min(layout_count, start + layouts_in_a_part);
        let part_res = chooseLayoutsOfPart(allocator, merged, defined.items, part, start, end)?;
        defer drop(part_res);
        sites.appendSliceAssumeCapacity(part_res.sites.items);
        bases.appendSliceAssumeCapacity(part_res.bases.items);
        others.appendSlice(part_res.others.items)?;
    }
    return ChosenLayouts{ sites: move sites, bases: move bases, others: move others };
}

fn chooseVariables(merged: *const DefMergedView, unit: u32, sites: []DefinitionSite?) {
    const link_unit = &merged.units[@as(usize, unit)];
    let def_idx: u32 = 0;
    while (@as(usize, def_idx) < link_unit.variable_definition_ids.len) : (def_idx += 1) {
        const variable = @as(usize, merged.variable(link_unit, link_unit.variable_definition_ids[@as(usize, def_idx)]));
        std.debug.assert(sites[variable] == null);
        sites[variable] = DefinitionSite{ unit: unit, index: def_idx };
    }
}

fn defineSyntheticExport(variables: []VariableDefinition?, variable: u32, module_idx: u32, export_item: SyntheticExport, writer: ExportWriter) {
    const slot = @as(usize, variable);
    let is_known_elsewhere = true;
    let is_replaceable_elsewhere = false;
    if (existing := variables[slot]) {
        switch (existing) {
            .SyntheticExport prev => {
                is_known_elsewhere = prev.is_known_member;
                is_replaceable_elsewhere = prev.is_replaceable;
            },
            else => {},
        }
    }
    variables[slot] = VariableDefinition{
        SyntheticExport: SyntheticExportDef{
            module: module_idx, name: export_item.name,
            is_known_member: export_item.is_known_member && is_known_elsewhere,
            is_replaceable: export_item.is_replaceable || is_replaceable_elsewhere,
            writer: writer,
        },
    };
}

fn addSyntheticExports(allocator: std.mem.Allocator, merged: *const DefMergedView, projects: *const ProjectsView, sites: []const DefinitionSite?): (std.array_list.Managed(VariableDefinition?))! {
    let variables = std.array_list.Managed(VariableDefinition?).init(allocator);
    errdefer variables.deinit();
    variables.ensureTotalCapacity(sites.len)?;
    for (site_opt of sites) {
        if (s := site_opt) { variables.appendAssumeCapacity(VariableDefinition{ Unit: s }); } else { variables.appendAssumeCapacity(null); }
    }

    const listed = merged.variables.local_to_merged.items[merged.tables.len].items;
    let next_export: usize = 0;
    let next_copy: usize = projects.application.synthetic_exports_slice.len + projects.runtime.synthetic_exports_slice.len;

    for (project of ProjectId.ALL) {
        const graph = projects.get(project);
        let idx: usize = 0;
        while (idx < graph.synthetic_exports_slice.len) : (idx += 1) {
            const export_item = graph.synthetic_exports_slice[idx];
            const exporter = graph.resolve_module_fn(graph.ctx, project, export_item.module);
            const variable = listed[next_export];
            next_export += 1;

            let copy_file: ProgramFile? = null;
            let copy_var: u32 = 0;
            if (file := findFileWithCopies(projects, exporter)) {
                copy_file = file;
                copy_var = listed[next_copy];
                next_copy += 1;
            }
            const mod_idx = merged.modules.index_by_module.get(exporter) ?? continue;
            defineSyntheticExport(variables.items, variable, mod_idx, export_item, findWriter(projects, exporter));

            const file = copy_file ?? continue;
            const facade_idx = merged.modules.index_by_module.get(ProgramModule{ Facade: file }) ?? continue;
            const captures = projects.get(file.project).hasCapturingFacade(file.file);
            const copy_writer: ExportWriter = if (captures && !export_item.name.eql(KNOWN_DEFAULT_ATOM)) .Capture else .Facade;
            defineSyntheticExport(variables.items, copy_var, facade_idx, export_item, copy_writer);
        }
    }

    const app_graph = projects.get(.Application);
    std.debug.assert(listed.len == next_copy + app_graph.mocked_runtime_modules.len);
    let mi: usize = 0;
    while (mi < app_graph.mocked_runtime_modules.len) : (mi += 1) {
        const named = app_graph.mocked_runtime_modules[mi];
        const variable = listed[next_copy + mi];
        const exporter = app_graph.resolve_module_fn(app_graph.ctx, .Application, ModuleRef{ Runtime: named });
        if (mod_idx := merged.modules.index_by_module.get(exporter)) {
            variables.items[@as(usize, variable)] = VariableDefinition{ MockOfRuntimeModule: mod_idx };
        }
    }
    return move variables;
}

pub fn variableThatHoldsMock(module: ModuleId): Variable {
    let declared = ir_declared.declaredTypeUntyped();
    declared.ty = TypeTable.ANYTHING_OR_ABSENT;
    let v = Variable.default();
    v.name = null; v.module = module; v.declared = declared; v.initialization = .Uninitialized;
    v.flags = VariableFlags{ bits: VariableFlags.IS_REPLACEABLE.bits | VariableFlags.HOLDS_MOCK.bits };
    v.place = 0;
    return v;
}
struct EdgeU32 { from_node: u32, to_node: u32 }
fn sortAndDedupEdges(list: *std.array_list.Managed(EdgeU32)) {
    const Ctx = struct {
        fn lessThan(c: @This(), a: EdgeU32, b: EdgeU32): bool {
            * = c;
            return if (a.from_node != b.from_node) a.from_node < b.from_node else a.to_node < b.to_node;
        }
    };
    std.mem.sort(EdgeU32, list.items, Ctx{}, Ctx.lessThan);
    if (list.items.len <= 1) return;
    let write: usize = 1;
    let read: usize = 1;
    while (read < list.items.len) : (read += 1) {
        const prev = list.items[write - 1];
        const cur = list.items[read];
        if (prev.from_node != cur.from_node || prev.to_node != cur.to_node) { list.items[write] = cur; write += 1; }
    }
    list.items.len = write;
}

fn createSupertypeEdges(allocator: std.mem.Allocator, layout_count: usize, sorted_edges: []const EdgeU32): SupertypeEdges! {
    std.debug.assert(sorted_edges.len <= std.math.maxInt(u32));
    let edges = SupertypeEdges.init(allocator);
    errdefer drop(edges);
    edges.starts.resize(layout_count + 1)?;
    @memset(edges.starts.items, 0);
    for (edge of sorted_edges) edges.starts.items[@as(usize, edge.from_node) + 1] += 1;
    let idx: usize = 0;
    while (idx < layout_count) : (idx += 1) edges.starts.items[idx + 1] += edges.starts.items[idx];
    edges.supertypes.ensureTotalCapacity(sorted_edges.len)?;
    for (edge of sorted_edges) edges.supertypes.appendAssumeCapacity(edge.to_node);
    return move edges;
}

fn mergeSupertypeEdges(allocator: std.mem.Allocator, merged: *const DefMergedView): (std.array_list.Managed(EdgeU32))! {
    let edges = std.array_list.Managed(EdgeU32).init(allocator);
    errdefer edges.deinit();
    for (unit of merged.units) {
        for (pair of unit.supertype_edges.items) {
            const lhs = merged.layout(&unit, pair.layout);
            const rhs = merged.layout(&unit, pair.supertype);
            if (lhs != rhs) edges.append(EdgeU32{ from_node: lhs, to_node: rhs })?;
        }
    }
    sortAndDedupEdges(&edges);
    return move edges;
}

fn mergeFunctionTypeEdges(allocator: std.mem.Allocator, merged: *const DefMergedView): (std.array_list.Managed(EdgeU32))! {
    let edges = std.array_list.Managed(EdgeU32).init(allocator);
    errdefer edges.deinit();
    for (unit of merged.units) {
        for (pair of unit.function_type_edges) {
            edges.append(EdgeU32{ from_node: merged.function(&unit, pair.source), to_node: merged.function(&unit, pair.target) })?;
        }
    }
    let sig_idx: u32 = 0;
    while (@as(usize, sig_idx) < merged.functions.keys.items.len) : (sig_idx += 1) {
        const key = merged.functions.keys.items[@as(usize, sig_idx)];
        let def_key: FunctionKey? = null;
        switch (key.key) {
            .Signature decl => { def_key = FunctionKey{ Source: decl }; },
            .ClassSignature cls => { def_key = FunctionKey{ ImplicitConstructor: cls }; },
            else => {},
        }
        if (dk := def_key) {
            if (def_idx := merged.functions.find(ProgramFunctionKey{ project: key.project, key: dk })) {
                edges.append(EdgeU32{ from_node: def_idx, to_node: sig_idx })?;
            }
        }
    }
    sortAndDedupEdges(&edges);
    return move edges;
}

fn mergeBuiltinMembers(allocator: std.mem.Allocator, merged: *const DefMergedView): (std.array_list.Managed(BuiltinMemberEdge))! {
    let members = std.array_list.Managed(BuiltinMemberEdge).init(allocator);
    errdefer members.deinit();
    for (unit of merged.units) {
        for (pair of unit.builtin_members) {
            members.append(BuiltinMemberEdge{ function: merged.function(&unit, pair.function_type), builtin: pair.builtin })?;
        }
    }
    const Ctx = struct {
        fn lessThan(c: @This(), a: BuiltinMemberEdge, b: BuiltinMemberEdge): bool {
            * = c;
            if (a.function != b.function) return a.function < b.function;
            return a.builtin.toWire() < b.builtin.toWire();
        }
    };
    std.mem.sort(BuiltinMemberEdge, members.items, Ctx{}, Ctx.lessThan);
    if (members.items.len > 1) {
        let write: usize = 1;
        let read: usize = 1;
        while (read < members.items.len) : (read += 1) {
            const prev = members.items[write - 1];
            const cur = members.items[read];
            if (prev.function != cur.function || prev.builtin.toWire() != cur.builtin.toWire()) { members.items[write] = cur; write += 1; }
        }
        members.items.len = write;
    }
    return move members;
}

fn sortU32Slice(items: []u32) {
    const Ctx = struct { fn lessThan(c: @This(), a: u32, b: u32): bool { * = c; return a < b; } };
    std.mem.sort(u32, items, Ctx{}, Ctx.lessThan);
}

fn collectMergedLayouts(allocator: std.mem.Allocator, merged: *const DefMergedView, unit: *const DefUnitView, layouts: []const LayoutId): (std.array_list.Managed(u32))! {
    let out = std.array_list.Managed(u32).init(allocator);
    errdefer out.deinit();
    out.ensureTotalCapacity(layouts.len)?;
    for (lay_id of layouts) out.appendAssumeCapacity(merged.layout(unit, lay_id));
    sortU32Slice(out.items);
    return move out;
}

struct Conversion {
    sources: std.array_list.Managed(u32),
    targets: std.array_list.Managed(u32),
    ~init() { _.sources.deinit(); _.targets.deinit(); }
}

fn u32SlicesEqual(a: []const u32, b: []const u32): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) if (a[i] != b[i]) return false;
    return true;
}

fn u32SliceContains(slice: []const u32, value: u32): bool {
    for (item of slice) if (item == value) return true;
    return false;
}

fn listConversions(allocator: std.mem.Allocator, merged: *const DefMergedView): (std.array_list.Managed(Conversion))! {
    let conversions = std.array_list.Managed(Conversion).init(allocator);
    errdefer { for (*c of conversions.items) c.~init(); conversions.deinit(); }
    for (unit of merged.units) {
        const types = merged.typesOf(&unit);
        for (pair of unit.conversions) {
            const src_ty = types.get(pair.source);
            const dst_ty = types.get(pair.target);
            if (src_ty.layouts.items.len == 0 || dst_ty.layouts.items.len == 0 || dst_ty.flags.contains(TypeFlags.ANY_OBJECT)) continue;
            let sources = collectMergedLayouts(allocator, merged, &unit, src_ty.layouts.items)?;
            errdefer sources.deinit();
            let targets = collectMergedLayouts(allocator, merged, &unit, dst_ty.layouts.items)?;
            errdefer targets.deinit();
            let duplicate = false;
            for (existing of conversions.items) {
                if (u32SlicesEqual(existing.sources.items, sources.items) && u32SlicesEqual(existing.targets.items, targets.items)) {
                    duplicate = true;
                    break;
                }
            }
            if (duplicate) {
                sources.deinit();
                targets.deinit();
            } else {
                conversions.append(Conversion{ sources: move sources, targets: move targets })?;
            }
        }
    }
    return move conversions;
}

struct FamilyCloser {
    allocator: std.mem.Allocator,
    above: std.array_list.Managed(std.array_list.Managed(u32)),
    added_supertypes: std.array_list.Managed(EdgeU32),
    has_members_without_layout: std.array_list.Managed(bool),
    visit_of: std.array_list.Managed(u32),
    visit: u32,

    static fn init(allocator: std.mem.Allocator, layout_count: usize): FamilyCloser! {
        let above = std.array_list.Managed(std.array_list.Managed(u32)).init(allocator);
        errdefer { for (*list of above.items) list.deinit(); above.deinit(); }
        above.ensureTotalCapacity(layout_count)?;
        let idx: usize = 0;
        while (idx < layout_count) : (idx += 1) above.appendAssumeCapacity(std.array_list.Managed(u32).init(allocator));
        let has_members = std.array_list.Managed(bool).init(allocator);
        errdefer has_members.deinit();
        has_members.resize(layout_count)?;
        @memset(has_members.items, false);
        let visit_of = std.array_list.Managed(u32).init(allocator);
        errdefer visit_of.deinit();
        visit_of.resize(layout_count)?;
        @memset(visit_of.items, 0);
        return FamilyCloser{
            allocator: allocator, above: move above,
            added_supertypes: std.array_list.Managed(EdgeU32).init(allocator),
            has_members_without_layout: move has_members, visit_of: move visit_of, visit: 0,
        };
    }

    fn connect(*_, layout: u32, supertype: u32): bool! {
        if (layout == supertype) return false;
        const list = &_.above.items[@as(usize, layout)];
        if (u32SliceContains(list.items, supertype)) return false;
        list.append(supertype)?;
        return true;
    }

    fn addSupertype(*_, layout: u32, supertype: u32)! {
        if (_.connect(layout, supertype)?) _.added_supertypes.append(EdgeU32{ from_node: layout, to_node: supertype })?;
    }

    fn reachesAny(*_, layout: u32, targets: []const u32): bool! {
        if (u32SliceContains(targets, layout)) return true;
        _.visit += 1;
        let pending = std.array_list.Managed(u32).init(_.allocator);
        defer pending.deinit();
        pending.append(layout)?;
        _.visit_of.items[@as(usize, layout)] = _.visit;
        while (pending.items.len > 0) {
            const reached = pending.items[pending.items.len - 1];
            pending.items.len -= 1;
            for (supertype of _.above.items[@as(usize, reached)].items) {
                const slot = @as(usize, supertype);
                if (_.visit_of.items[slot] != _.visit) {
                    _.visit_of.items[slot] = _.visit;
                    if (u32SliceContains(targets, supertype)) return true;
                    pending.append(supertype)?;
                }
            }
        }
        return false;
    }

    fn widenFamilies(*_, conversions: []const Conversion)! {
        for (conv of conversions) {
            for (layout of conv.sources.items) {
                if (_.reachesAny(layout, conv.targets.items)?) continue;
                for (supertype of conv.targets.items) _.addSupertype(layout, supertype)?;
            }
        }
    }

    fn spreadMembersWithoutLayout(*_)! {
        let pending = std.array_list.Managed(u32).init(_.allocator);
        defer pending.deinit();
        let layout: u32 = 0;
        while (@as(usize, layout) < _.has_members_without_layout.items.len) : (layout += 1) {
            if (_.has_members_without_layout.items[@as(usize, layout)]) pending.append(layout)?;
        }
        while (pending.items.len > 0) {
            const cur = pending.items[pending.items.len - 1];
            pending.items.len -= 1;
            for (supertype of _.above.items[@as(usize, cur)].items) {
                const slot = @as(usize, supertype);
                if (!_.has_members_without_layout.items[slot]) {
                    _.has_members_without_layout.items[slot] = true;
                    pending.append(supertype)?;
                }
            }
        }
    }

    ~init() {
        for (*list of _.above.items) list.deinit();
        _.above.deinit(); _.added_supertypes.deinit();
        _.has_members_without_layout.deinit(); _.visit_of.deinit();
    }
}

pub struct RelatedLayouts {
    supertypes: SupertypeEdges,
    has_members_without_layout: std.array_list.Managed(bool),
    ~init() { _.supertypes.~init(); _.has_members_without_layout.deinit(); }
}

pub struct RelatedFunctions {
    function_types: SupertypeEdges,
    builtin_members: std.array_list.Managed(BuiltinMemberEdge),
    ~init() { _.function_types.~init(); _.builtin_members.deinit(); }
}

pub fn relateLayouts(allocator: std.mem.Allocator, merged: *const DefMergedView, bases_of_layouts: []const u32?): RelatedLayouts! {
    let steps = StepClockStub.init(false);
    let supertypes = mergeSupertypeEdges(allocator, merged)?;
    defer supertypes.deinit();
    steps.end("families: supertype edges of the units");

    const layout_count = bases_of_layouts.len;
    let closer = FamilyCloser.init(allocator, layout_count)?;
    defer drop(closer);
    for (edge of supertypes.items) * = closer.connect(edge.from_node, edge.to_node)?;
    let lay_idx: u32 = 0;
    while (@as(usize, lay_idx) < bases_of_layouts.len) : (lay_idx += 1) {
        if (base := bases_of_layouts[@as(usize, lay_idx)]) * = closer.connect(lay_idx, base)?;
    }
    for (unit of merged.units) {
        for (lay_id of unit.layouts_with_members_without_layout) {
            closer.has_members_without_layout.items[@as(usize, merged.layout(&unit, lay_id))] = true;
        }
    }
    steps.end("families: bases, members without layout");

    let conversions = listConversions(allocator, merged)?;
    defer { for (*c of conversions.items) c.~init(); conversions.deinit(); }
    closer.widenFamilies(conversions.items)?;
    closer.spreadMembersWithoutLayout()?;

    supertypes.appendSlice(closer.added_supertypes.items)?;
    sortAndDedupEdges(&supertypes);
    let edges = createSupertypeEdges(allocator, layout_count, supertypes.items)?;
    errdefer drop(edges);
    let members_flags = std.array_list.Managed(bool).init(allocator);
    errdefer members_flags.deinit();
    members_flags.appendSlice(closer.has_members_without_layout.items)?;
    return RelatedLayouts{ supertypes: move edges, has_members_without_layout: move members_flags };
}

pub fn relateFunctions(allocator: std.mem.Allocator, merged: *const DefMergedView): RelatedFunctions! {
    let fn_edges = mergeFunctionTypeEdges(allocator, merged)?;
    defer fn_edges.deinit();
    let fn_types = createSupertypeEdges(allocator, merged.functions.keys.items.len, fn_edges.items)?;
    errdefer drop(fn_types);
    let members = mergeBuiltinMembers(allocator, merged)?;
    return RelatedFunctions{ function_types: move fn_types, builtin_members: move members };
}

fn collectRuntimeFunctions(allocator: std.mem.Allocator, merged: *const DefMergedView): (std.array_list.Managed(RuntimeFunctionRoot))! {
    let roots = std.array_list.Managed(RuntimeFunctionRoot).init(allocator);
    errdefer roots.deinit();
    for (unit of merged.units) {
        for (entry of unit.runtime_functions) {
            roots.append(RuntimeFunctionRoot{ function: merged.function(&unit, FunctionId.fromWord(entry.function)), entry: entry, file: unit.file })?;
        }
    }
    const Ctx = struct {
        fn lessThan(c: @This(), a: RuntimeFunctionRoot, b: RuntimeFunctionRoot): bool {
            * = c;
            if (a.entry.role != b.entry.role) return a.entry.role < b.entry.role;
            return a.file.less_than(b.file);
        }
    };
    std.mem.sort(RuntimeFunctionRoot, roots.items, Ctx{}, Ctx.lessThan);
    return move roots;
}

pub fn chooseDefinitions(allocator: std.mem.Allocator, merged: *const DefMergedView, projects: *const ProjectsView, beside_runner: Beside): Definitions! {
    * = beside_runner;
    let steps = StepClockStub.init(false);
    let functions = chooseFunctions(allocator, merged)?;
    errdefer functions.deinit();
    let var_sites = std.array_list.Managed(DefinitionSite?).init(allocator);
    defer var_sites.deinit();
    var_sites.resize(merged.variables.keys.items.len)?;
    @memset(var_sites.items, null);
    let unit_idx: u32 = 0;
    while (@as(usize, unit_idx) < merged.units.len) : (unit_idx += 1) chooseVariables(merged, unit_idx, var_sites.items);
    let variables = addSyntheticExports(allocator, merged, projects, var_sites.items)?;
    errdefer variables.deinit();
    let chosen_layouts = chooseLayouts(allocator, merged)?;
    errdefer drop(chosen_layouts);
    let rt_fns = collectRuntimeFunctions(allocator, merged)?;
    errdefer rt_fns.deinit();
    steps.end("choose definitions");
    let sites_out = std.array_list.Managed(DefinitionSite?).init(allocator);
    errdefer sites_out.deinit();
    sites_out.appendSlice(chosen_layouts.sites.items)?;
    let bases_out = std.array_list.Managed(u32?).init(allocator);
    errdefer bases_out.deinit();
    bases_out.appendSlice(chosen_layouts.bases.items)?;
    let others_out = std.array_list.Managed(LayoutOtherDef).init(allocator);
    errdefer others_out.deinit();
    others_out.appendSlice(chosen_layouts.others.items)?;
    drop(chosen_layouts);
    return Definitions{
        functions: move functions, layouts: move sites_out, bases_of_layouts: move bases_out,
        other_layout_definitions: move others_out, variables: move variables, runtime_functions: move rt_fns,
        supertypes: SupertypeEdges.init(allocator), has_members_without_layout: std.array_list.Managed(bool).init(allocator),
        function_types: SupertypeEdges.init(allocator), builtin_members: std.array_list.Managed(BuiltinMemberEdge).init(allocator),
    };
}
pub fn applyRelatedLayouts(definitions: *Definitions, related: *RelatedLayouts)! {
    definitions.supertypes.starts.clearRetainingCapacity(); definitions.supertypes.starts.appendSlice(related.supertypes.starts.items)?;
    definitions.supertypes.supertypes.clearRetainingCapacity(); definitions.supertypes.supertypes.appendSlice(related.supertypes.supertypes.items)?;
    definitions.has_members_without_layout.clearRetainingCapacity(); definitions.has_members_without_layout.appendSlice(related.has_members_without_layout.items)?;
}
pub fn applyRelatedFunctions(definitions: *Definitions, related: *RelatedFunctions)! {
    definitions.function_types.starts.clearRetainingCapacity(); definitions.function_types.starts.appendSlice(related.function_types.starts.items)?;
    definitions.function_types.supertypes.clearRetainingCapacity(); definitions.function_types.supertypes.appendSlice(related.function_types.supertypes.items)?;
    definitions.builtin_members.clearRetainingCapacity(); definitions.builtin_members.appendSlice(related.builtin_members.items)?;
}

pub fn emptyLayout(allocator: std.mem.Allocator, key: LayoutKey): Layout {
    const kind: LayoutKind = switch (key) {
        .Container => .Container,
        .Class => .Instance, .ConstructorFunction => .Instance, .Library => .Instance,
        .CreatedObject => .Instance, .PrototypeMaker => .Instance, .MorePrivateNames => .Instance,
        .Environment => .Environment, .ModuleInstance => .Environment,
        else => .Record,
    };
    let layout = Layout.default(allocator);
    layout.kind = kind;
    return layout;
}
pub fn syntheticExportVariable(name: StringId, module: ModuleId, writer: ExportWriter, is_known_member: bool): Variable {
    const initialization: VariableInitialization = switch (writer) {
        .Loader => .Uninitialized, .Facade => .Uninitialized, .Capture => .Uninitialized, .Body => .Undefined,
    };
    let declared = ir_declared.declaredTypeUntyped();
    const may_stay_empty = switch (writer) { .Capture => true, .Facade => true, .Loader => !is_known_member, .Body => false };
    if (may_stay_empty) declared.ty = TypeTable.ANYTHING_OR_ABSENT;
    let v = Variable.default();
    v.name = name; v.module = module; v.declared = declared; v.initialization = initialization;
    return v;
}
