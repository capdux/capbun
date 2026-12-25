// Source: bun-v1.5.0 src/aot/link/numbering.rs | Eco: decouple

import ir_ids from "../ir/ids.cp";
import ir_keys from "../ir/keys.cp";
import ir_parallel from "../ir/parallel.cp";
import ir_refs from "../ir/references.cp";
import load_proj from "../load/project.cp";
import stat_limits from "../statistics/limit_values.cp";
import beside from "./beside.cp";
import merged_keys from "./merged_keys.cp";
import pkeys from "./program_keys.cp";
import state from "./state.cp";

pub const ABSENT_WORD = ir_ids.ABSENT_WORD;
pub const DataId = ir_ids.DataId;
pub const EvalScopeId = ir_ids.EvalScopeId;
pub const ExpectedResultId = ir_ids.ExpectedResultId;
pub const FunctionId = ir_ids.FunctionId;
pub const LayoutId = ir_ids.LayoutId;
pub const ModuleFailureId = ir_ids.ModuleFailureId;
pub const ModuleId = ir_ids.ModuleId;
pub const PropertyKeyId = ir_ids.PropertyKeyId;
pub const StringId = ir_ids.StringId;
pub const TypeId = ir_ids.TypeId;
pub const TypeSiteId = ir_ids.TypeSiteId;
pub const VariableId = ir_ids.VariableId;
pub const InParallel = ir_parallel.InParallel;

pub const FileId = load_proj.FileId;
pub const PerProject = load_proj.PerProject;
pub const ProgramFile = load_proj.ProgramFile;
pub const ProjectId = load_proj.ProjectId;
pub const Architecture = stat_limits.Architecture;
pub const LimitId = stat_limits.LimitId;

pub const Beside = beside.Beside;
pub const StepClockStub = beside.StepClockStub;
pub const MergedKeys = merged_keys.MergedKeys;
pub const ProgramFunctionKey = pkeys.ProgramFunctionKey;
pub const ProgramLayoutKey = pkeys.ProgramLayoutKey;
pub const ProgramModule = pkeys.ProgramModule;
pub const ProgramVariableKey = pkeys.ProgramVariableKey;
pub const DefinitionSite = state.DefinitionSite;
pub const Definitions = state.Definitions;
pub const ExportWriter = state.ExportWriter;
pub const ModuleTable = state.ModuleTable;
pub const VariableDefinition = state.VariableDefinition;

pub struct LinkError { limit: LimitId, count: u64 }

pub struct IdMapView {
    strings: []const StringId?,
    property_keys: []const PropertyKeyId?,
    types: []const TypeId?,
    type_sites: []const TypeSiteId?,
    expected_results: []const ExpectedResultId?,
    layouts: []const LayoutId?,
    variables: []const VariableId?,
    modules: []const ModuleId?,
    module_failures: []const ModuleFailureId?,
    eval_scopes: []const EvalScopeId?,
    functions: []const FunctionId?,
    data: []const DataId?,
}

pub struct TableIds {
    strings: std.array_list.Managed(StringId?),
    property_keys: std.array_list.Managed(PropertyKeyId?),
    types: std.array_list.Managed(TypeId?),
    type_sites: std.array_list.Managed(TypeSiteId?),
    expected_results: std.array_list.Managed(ExpectedResultId?),
    layouts: std.array_list.Managed(LayoutId?),
    variables: std.array_list.Managed(VariableId?),
    modules: std.array_list.Managed(ModuleId?),
    module_failures: std.array_list.Managed(ModuleFailureId?),
    eval_scopes: std.array_list.Managed(EvalScopeId?),
    functions: std.array_list.Managed(FunctionId?),
    data: std.array_list.Managed(DataId?),

    static fn init(allocator: std.mem.Allocator): TableIds {
        return TableIds{
            strings: std.array_list.Managed(StringId?).init(allocator),
            property_keys: std.array_list.Managed(PropertyKeyId?).init(allocator),
            types: std.array_list.Managed(TypeId?).init(allocator),
            type_sites: std.array_list.Managed(TypeSiteId?).init(allocator),
            expected_results: std.array_list.Managed(ExpectedResultId?).init(allocator),
            layouts: std.array_list.Managed(LayoutId?).init(allocator),
            variables: std.array_list.Managed(VariableId?).init(allocator),
            modules: std.array_list.Managed(ModuleId?).init(allocator),
            module_failures: std.array_list.Managed(ModuleFailureId?).init(allocator),
            eval_scopes: std.array_list.Managed(EvalScopeId?).init(allocator),
            functions: std.array_list.Managed(FunctionId?).init(allocator),
            data: std.array_list.Managed(DataId?).init(allocator),
        };
    }

    fn asMap(): IdMapView {
        return IdMapView{
            strings: _.strings.items, property_keys: _.property_keys.items,
            types: _.types.items, type_sites: _.type_sites.items,
            expected_results: _.expected_results.items, layouts: _.layouts.items,
            variables: _.variables.items, modules: _.modules.items,
            module_failures: _.module_failures.items, eval_scopes: _.eval_scopes.items,
            functions: _.functions.items, data: _.data.items,
        };
    }

    ~init() {
        _.strings.deinit(); _.property_keys.deinit(); _.types.deinit(); _.type_sites.deinit();
        _.expected_results.deinit(); _.layouts.deinit(); _.variables.deinit(); _.modules.deinit();
        _.module_failures.deinit(); _.eval_scopes.deinit(); _.functions.deinit(); _.data.deinit();
    }
}

pub const MAX_PROGRAM_IDS: u64 = LimitId.MaxProgramIds.value(.ARM64);

comptime {
    std.debug.assert(MAX_PROGRAM_IDS == LimitId.MaxProgramIds.value(.X86_64));
    std.debug.assert(MAX_PROGRAM_IDS < @as(u64, ABSENT_WORD));
}

pub fn checkCountOfIds(count: usize): LinkError? {
    const count_u64 = @as(u64, count);
    if (count_u64 > MAX_PROGRAM_IDS) return LinkError{ limit: .MaxProgramIds, count: count_u64 };
    return null;
}

pub struct ProgramCounts {
    functions: usize = 0,
    layouts: usize = 0,
    variables: usize = 0,
    modules: usize = 0,
    module_failures: usize = 0,
    eval_scopes: usize = 0,
    data: usize = 0,
    expected_results: usize = 0,

    fn checkLimit(): LinkError? {
        const counts: [8]usize = [
            _.functions, _.layouts, _.variables, _.modules,
            _.module_failures, _.eval_scopes, _.data, _.expected_results,
        ];
        for (c of counts) {
            if (link_err := checkCountOfIds(c)) return link_err;
        }
        return null;
    }

    fn eql(other: ProgramCounts): bool {
        return _.functions == other.functions && _.layouts == other.layouts &&
            _.variables == other.variables && _.modules == other.modules &&
            _.module_failures == other.module_failures && _.eval_scopes == other.eval_scopes &&
            _.data == other.data && _.expected_results == other.expected_results;
    }
}

pub struct PerProjectFailureIds {
    application: std.array_list.Managed(ModuleFailureId?),
    runtime: std.array_list.Managed(ModuleFailureId?),

    static fn init(allocator: std.mem.Allocator): PerProjectFailureIds {
        return PerProjectFailureIds{
            application: std.array_list.Managed(ModuleFailureId?).init(allocator),
            runtime: std.array_list.Managed(ModuleFailureId?).init(allocator),
        };
    }

    fn get(project: ProjectId): []const ModuleFailureId? {
        return switch (project) {
            .Application => _.application.items,
            .Runtime => _.runtime.items,
        };
    }

    ~init() {
        _.application.deinit();
        _.runtime.deinit();
    }
}

pub struct Numbering {
    functions: std.array_list.Managed(FunctionId?),
    layouts: std.array_list.Managed(LayoutId?),
    variables: std.array_list.Managed(VariableId?),
    modules: std.array_list.Managed(ModuleId?),
    module_failures: PerProjectFailureIds,
    counts: ProgramCounts,
    tables: std.array_list.Managed(TableIds),
    layout_keys: std.array_list.Managed(ProgramLayoutKey),

    ~init() {
        _.functions.deinit(); _.layouts.deinit(); _.variables.deinit(); _.modules.deinit();
        for (*t of _.tables.items) t.~init();
        _.tables.deinit();
        _.layout_keys.deinit();
    }
}

pub struct RawModuleFailureId { raw: u32 }
pub struct FunctionTypeEdge { source: FunctionId, target: FunctionId }

pub struct NumberingUnitView {
    file: ProgramFile,
    tables: u32,
    function_def_ids: []const FunctionId,
    variable_def_ids: []const VariableId,
    eval_scope_ids: []const EvalScopeId,
    data_ids: []const DataId,
    expected_result_ids: []const ExpectedResultId,
    function_type_edges: []const FunctionTypeEdge,
}

pub struct NumberingTableView {
    project: ProjectId,
    eval_scope_len: u32,
    data_len: u32,
    expected_result_len: u32,
    modules: []const ProgramModule,
    module_failures: []const RawModuleFailureId,
}

pub struct NumberingInput {
    units: []const NumberingUnitView,
    tables: []const NumberingTableView,
    modules: *const ModuleTable,
    functions: *const MergedKeys(ProgramFunctionKey),
    layouts: *const MergedKeys(ProgramLayoutKey),
    variables: *const MergedKeys(ProgramVariableKey),
    in_parallel: InParallel,

    fn function(unit: *const NumberingUnitView, id: FunctionId): u32 {
        return _.functions.local_to_merged.items[@as(usize, unit.tables)].items[id.index()];
    }

    fn variable(unit: *const NumberingUnitView, id: VariableId): u32 {
        return _.variables.local_to_merged.items[@as(usize, unit.tables)].items[id.index()];
    }
}

fn numberInOrder(comptime I: type, allocator: std.mem.Allocator, merged_count: usize, order: []const u32, count: *usize): (std.array_list.Managed(I?))! {
    let ids = std.array_list.Managed(I?).init(allocator);
    errdefer ids.deinit();
    ids.resize(merged_count)?;
    @memset(ids.items, null);
    for (merged_idx of order) {
        const slot = @as(usize, merged_idx);
        std.debug.assert(ids.items[slot] == null);
        ids.items[slot] = I.new(count.*);
        count.* += 1;
    }
    return move ids;
}

fn numberMarked(comptime I: type, allocator: std.mem.Allocator, marks: []const bool, count: *usize): (std.array_list.Managed(I?))! {
    let ids = std.array_list.Managed(I?).init(allocator);
    errdefer ids.deinit();
    ids.ensureTotalCapacity(marks.len)?;
    for (is_marked of marks) {
        if (is_marked) {
            ids.appendAssumeCapacity(I.new(count.*));
            count.* += 1;
        } else {
            ids.appendAssumeCapacity(null);
        }
    }
    return move ids;
}

fn resolveProgramIds(comptime I: type, allocator: std.mem.Allocator, local_to_merged: []const u32, ids: []const I?): (std.array_list.Managed(I?))! {
    let resolved = std.array_list.Managed(I?).init(allocator);
    errdefer resolved.deinit();
    resolved.ensureTotalCapacity(local_to_merged.len)?;
    for (merged_idx of local_to_merged) {
        resolved.appendAssumeCapacity(ids[@as(usize, merged_idx)]);
    }
    return move resolved;
}

fn listChosenFunctions(allocator: std.mem.Allocator, input: *const NumberingInput, chosen: []const DefinitionSite?): (std.array_list.Managed(u32))! {
    let order = std.array_list.Managed(u32).init(allocator);
    errdefer order.deinit();
    let unit_idx: u32 = 0;
    while (@as(usize, unit_idx) < input.units.len) : (unit_idx += 1) {
        const unit = &input.units[@as(usize, unit_idx)];
        let def_idx: u32 = 0;
        while (@as(usize, def_idx) < unit.function_def_ids.len) : (def_idx += 1) {
            const merged_idx = input.function(unit, unit.function_def_ids[@as(usize, def_idx)]);
            const site = DefinitionSite{ unit: unit_idx, index: def_idx };
            if (c := chosen[@as(usize, merged_idx)]) {
                if (c.eql(site)) order.append(merged_idx)?;
            }
        }
    }
    return move order;
}

fn listChosenUnitVariables(allocator: std.mem.Allocator, input: *const NumberingInput, chosen: []const VariableDefinition?): (std.array_list.Managed(u32))! {
    let order = std.array_list.Managed(u32).init(allocator);
    errdefer order.deinit();
    let unit_idx: u32 = 0;
    while (@as(usize, unit_idx) < input.units.len) : (unit_idx += 1) {
        const unit = &input.units[@as(usize, unit_idx)];
        let def_idx: u32 = 0;
        while (@as(usize, def_idx) < unit.variable_def_ids.len) : (def_idx += 1) {
            const merged_idx = input.variable(unit, unit.variable_def_ids[@as(usize, def_idx)]);
            const site = DefinitionSite{ unit: unit_idx, index: def_idx };
            if (def := chosen[@as(usize, merged_idx)]) {
                switch (def) {
                    .Unit s => { if (s.eql(site)) order.append(merged_idx)?; },
                    else => {},
                }
            }
        }
    }
    return move order;
}

fn findVariablesThatAreRead(allocator: std.mem.Allocator, input: *const NumberingInput, shown_by_export_tables: []const ProgramVariableKey): (std.array_list.Managed(bool))! {
    let is_read = std.array_list.Managed(bool).init(allocator);
    errdefer is_read.deinit();
    is_read.resize(input.variables.keys.items.len)?;
    @memset(is_read.items, false);
    let tbl_idx: usize = 0;
    while (tbl_idx < input.tables.len) : (tbl_idx += 1) {
        for (variable of input.variables.local_to_merged.items[tbl_idx].items) {
            is_read.items[@as(usize, variable)] = true;
        }
    }
    for (key of shown_by_export_tables) {
        if (found := input.variables.find(key)) {
            is_read.items[@as(usize, found)] = true;
        }
    }
    return move is_read;
}

fn numberVariablesThatLinkDefines(listed: []const u32, definitions: []const VariableDefinition?, is_read: []const bool, ids: []VariableId?, count: *usize) {
    for (variable_u32 of listed) {
        const variable = @as(usize, variable_u32);
        let is_in_program = false;
        if (def := definitions[variable]) {
            switch (def) {
                .SyntheticExport => { is_in_program = is_read[variable]; },
                .MockOfRuntimeModule => { is_in_program = true; },
                .Unit => { is_in_program = false; },
            }
        }
        if (is_in_program && ids[variable] == null) {
            ids[variable] = VariableId.new(count.*);
            count.* += 1;
        }
    }
}

struct DefinedLayoutOrderItem { site: DefinitionSite, layout: u32 }

fn sortDefinedByUnitAndLayout(items: []DefinedLayoutOrderItem) {
    const Ctx = struct {
        fn lessThan(c: @This(), a: DefinedLayoutOrderItem, b: DefinedLayoutOrderItem): bool {
            * = c;
            if (a.site.unit != b.site.unit) return a.site.unit < b.site.unit;
            return a.layout < b.layout;
        }
    };
    std.mem.sort(DefinedLayoutOrderItem, items, Ctx{}, Ctx.lessThan);
}

fn sortDefinedBySiteIndex(items: []DefinedLayoutOrderItem) {
    const Ctx = struct {
        fn lessThan(c: @This(), a: DefinedLayoutOrderItem, b: DefinedLayoutOrderItem): bool {
            * = c;
            return a.site.index < b.site.index;
        }
    };
    std.mem.sort(DefinedLayoutOrderItem, items, Ctx{}, Ctx.lessThan);
}

fn orderLayouts(allocator: std.mem.Allocator, layout_count: usize, roots: []const u32, bases: []const u32?): (std.array_list.Managed(u32))! {
    let is_visited = std.array_list.Managed(bool).init(allocator);
    defer is_visited.deinit();
    is_visited.resize(layout_count)?;
    @memset(is_visited.items, false);

    let order = std.array_list.Managed(u32).init(allocator);
    errdefer order.deinit();
    order.ensureTotalCapacity(roots.len)?;

    let chain = std.array_list.Managed(u32).init(allocator);
    defer chain.deinit();

    for (root of roots) {
        let next: u32? = root;
        while (layout := next) {
            const slot = @as(usize, layout);
            if (is_visited.items[slot]) break;
            is_visited.items[slot] = true;
            chain.append(layout)?;
            next = bases[slot];
        }
        while (chain.items.len > 0) {
            const item = chain.items[chain.items.len - 1];
            chain.items.len -= 1;
            order.appendAssumeCapacity(item);
        }
    }
    return move order;
}

fn orderProgramLayouts(allocator: std.mem.Allocator, input: *const NumberingInput, definitions: *const Definitions): (std.array_list.Managed(u32))! {
    std.debug.assert(definitions.layouts.items.len == input.layouts.keys.items.len);
    let defined = std.array_list.Managed(DefinedLayoutOrderItem).init(allocator);
    defer defined.deinit();

    let layout_idx: u32 = 0;
    while (@as(usize, layout_idx) < definitions.layouts.items.len) : (layout_idx += 1) {
        if (site := definitions.layouts.items[@as(usize, layout_idx)]) {
            defined.append(DefinedLayoutOrderItem{ site: site, layout: layout_idx })?;
        }
    }
    sortDefinedByUnitAndLayout(defined.items);

    let run_start: usize = 0;
    while (run_start < defined.items.len) {
        let run_end = run_start + 1;
        const first_item = defined.items[run_start];
        const first_key = input.layouts.keys.items[@as(usize, first_item.layout)].key;
        while (run_end < defined.items.len) : (run_end += 1) {
            const cur = defined.items[run_end];
            if (cur.site.unit != first_item.site.unit) break;
            const cur_key = input.layouts.keys.items[@as(usize, cur.layout)].key;
            if (!first_key.differsInFilesAlone(cur_key)) break;
        }
        if (run_end - run_start > 1) sortDefinedBySiteIndex(defined.items[run_start..run_end]);
        run_start = run_end;
    }

    let roots = std.array_list.Managed(u32).init(allocator);
    defer roots.deinit();
    roots.ensureTotalCapacity(definitions.layouts.items.len)?;
    for (item of defined.items) roots.appendAssumeCapacity(item.layout);
    let idx: u32 = 0;
    while (@as(usize, idx) < definitions.layouts.items.len) : (idx += 1) {
        if (definitions.layouts.items[@as(usize, idx)] == null) roots.appendAssumeCapacity(idx);
    }
    return orderLayouts(allocator, input.layouts.keys.items.len, roots.items, definitions.bases_of_layouts.items);
}

struct ProjectFailureSlice { project: ProjectId, failures: []const RawModuleFailureId }

fn numberNamedFailures(allocator: std.mem.Allocator, named: []const ProjectFailureSlice, count: *usize): PerProjectFailureIds! {
    let app_marks = std.array_list.Managed(bool).init(allocator);
    defer app_marks.deinit();
    let rt_marks = std.array_list.Managed(bool).init(allocator);
    defer rt_marks.deinit();

    for (entry of named) {
        const marks = if (entry.project == .Application) &app_marks else &rt_marks;
        for (failure of entry.failures) {
            const idx = @as(usize, failure.raw);
            if (marks.items.len <= idx) {
                const old_len = marks.items.len;
                marks.resize(idx + 1)?;
                @memset(marks.items[old_len..], false);
            }
            marks.items[idx] = true;
        }
    }
    let app_ids = numberMarked(ModuleFailureId, allocator, app_marks.items, count)?;
    errdefer app_ids.deinit();
    let rt_ids = numberMarked(ModuleFailureId, allocator, rt_marks.items, count)?;
    return PerProjectFailureIds{ application: move app_ids, runtime: move rt_ids };
}

fn numberRecordIds(comptime I: type, records: []const I, ids: []I?, count: *usize) {
    for (num of records) {
        const slot = num.index();
        std.debug.assert(ids[slot] == null);
        ids[slot] = I.new(count.*);
        count.* += 1;
    }
}

fn numberRecordsOfUnits(
    allocator: std.mem.Allocator,
    units: []const NumberingUnitView,
    tables: []const NumberingTableView,
    eval_scope_count: *usize,
    data_count: *usize,
    expected_result_count: *usize,
): (std.array_list.Managed(TableIds))! {
    let table_ids = std.array_list.Managed(TableIds).init(allocator);
    errdefer {
        for (*t of table_ids.items) t.~init();
        table_ids.deinit();
    }
    table_ids.ensureTotalCapacity(tables.len)?;
    for (tbl of tables) {
        let ids = TableIds.init(allocator);
        errdefer drop(ids);
        ids.eval_scopes.resize(@as(usize, tbl.eval_scope_len))?;
        @memset(ids.eval_scopes.items, null);
        ids.data.resize(@as(usize, tbl.data_len))?;
        @memset(ids.data.items, null);
        ids.expected_results.resize(@as(usize, tbl.expected_result_len))?;
        @memset(ids.expected_results.items, null);
        table_ids.appendAssumeCapacity(move ids);
    }
    for (unit of units) {
        const ids = &table_ids.items[@as(usize, unit.tables)];
        numberRecordIds(EvalScopeId, unit.eval_scope_ids, ids.eval_scopes.items, eval_scope_count);
        numberRecordIds(DataId, unit.data_ids, ids.data.items, data_count);
        numberRecordIds(ExpectedResultId, unit.expected_result_ids, ids.expected_results.items, expected_result_count);
    }
    return move table_ids;
}

fn hasUnit(units: []const NumberingUnitView, file: ProgramFile): bool {
    let lo: usize = 0;
    let hi: usize = units.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const ord = units[mid].file.order(file);
        if (ord == .lt) { lo = mid + 1; } else if (ord == .gt) { hi = mid; } else { return true; }
    }
    return false;
}

fn markSourcesOfFunctionTypeEdges(allocator: std.mem.Allocator, input: *const NumberingInput): (std.array_list.Managed(bool))! {
    let is_source = std.array_list.Managed(bool).init(allocator);
    errdefer is_source.deinit();
    is_source.resize(input.functions.keys.items.len)?;
    @memset(is_source.items, false);
    for (unit of input.units) {
        for (edge of unit.function_type_edges) {
            is_source.items[@as(usize, input.function(&unit, edge.source))] = true;
        }
    }
    return move is_source;
}

pub fn findFunctionWithoutDefinition(allocator: std.mem.Allocator, input: *const NumberingInput, definitions: *const Definitions): u32?! {
    let is_source = markSourcesOfFunctionTypeEdges(allocator, input)?;
    defer is_source.deinit();
    let fn_idx: u32 = 0;
    while (@as(usize, fn_idx) < input.functions.keys.items.len) : (fn_idx += 1) {
        const key = input.functions.keys.items[@as(usize, fn_idx)];
        const home = ProgramFile{ project: key.project, file: key.key.homeFile() };
        if (definitions.functions.items[@as(usize, fn_idx)] == null &&
            !is_source.items[@as(usize, fn_idx)] &&
            hasUnit(input.units, home))
        {
            return fn_idx;
        }
    }
    return null;
}

fn stopAtKeyWithoutDefinition(allocator: std.mem.Allocator, input: *const NumberingInput, definitions: *const Definitions)! {
    const missing_fn = findFunctionWithoutDefinition(allocator, input, definitions)?;
    if (missing_fn != null) @panic("nothing defines a function that the tables name");
    let var_idx: u32 = 0;
    while (@as(usize, var_idx) < input.variables.keys.items.len) : (var_idx += 1) {
        switch (input.variables.keys.items[@as(usize, var_idx)]) {
            .Declared declared => {
                const file = declared.key.homeFile() ?? continue;
                const home = ProgramFile{ project: declared.project, file: file };
                if (definitions.variables.items[@as(usize, var_idx)] == null && hasUnit(input.units, home)) {
                    @panic("nothing defines a variable that the tables name");
                }
            },
            else => {},
        }
    }
}

pub fn numberProgram(
    allocator: std.mem.Allocator,
    input: *const NumberingInput,
    definitions: *const Definitions,
    synthetic_exports: []const ProgramVariableKey,
    shown_by_export_tables: []const ProgramVariableKey,
    beside_runner: Beside,
): Numbering! {
    * = beside_runner;
    let counts = ProgramCounts{};
    let steps = StepClockStub.init(false);
    stopAtKeyWithoutDefinition(allocator, input, definitions)?;
    steps.end("number: what is named is defined");

    let function_order = listChosenFunctions(allocator, input, definitions.functions.items)?;
    defer function_order.deinit();
    let function_ids = numberInOrder(FunctionId, allocator, input.functions.keys.items.len, function_order.items, &counts.functions)?;
    errdefer function_ids.deinit();

    let table_ids = numberRecordsOfUnits(allocator, input.units, input.tables, &counts.eval_scopes, &counts.data, &counts.expected_results)?;
    errdefer {
        for (*t of table_ids.items) t.~init();
        table_ids.deinit();
    }

    let variable_order = listChosenUnitVariables(allocator, input, definitions.variables.items)?;
    defer variable_order.deinit();
    let variable_ids = numberInOrder(VariableId, allocator, input.variables.keys.items.len, variable_order.items, &counts.variables)?;
    errdefer variable_ids.deinit();

    let is_read = findVariablesThatAreRead(allocator, input, shown_by_export_tables)?;
    defer is_read.deinit();
    const listed = input.variables.local_to_merged.items[input.tables.len].items;
    std.debug.assert(listed.len == synthetic_exports.len);
    numberVariablesThatLinkDefines(listed, definitions.variables.items, is_read.items, variable_ids.items, &counts.variables);

    let layout_order = orderProgramLayouts(allocator, input, definitions)?;
    defer layout_order.deinit();
    let layout_keys = std.array_list.Managed(ProgramLayoutKey).init(allocator);
    errdefer layout_keys.deinit();
    layout_keys.ensureTotalCapacity(layout_order.items.len)?;
    for (layout_idx of layout_order.items) layout_keys.appendAssumeCapacity(input.layouts.keys.items[@as(usize, layout_idx)]);
    let layout_ids = numberInOrder(LayoutId, allocator, input.layouts.keys.items.len, layout_order.items, &counts.layouts)?;
    errdefer layout_ids.deinit();

    counts.modules = input.modules.modules.items.len;
    let module_ids = std.array_list.Managed(ModuleId?).init(allocator);
    errdefer module_ids.deinit();
    module_ids.ensureTotalCapacity(counts.modules)?;
    let mod_idx: usize = 0;
    while (mod_idx < counts.modules) : (mod_idx += 1) module_ids.appendAssumeCapacity(ModuleId.new(mod_idx));

    let named_failures = std.array_list.Managed(ProjectFailureSlice).init(allocator);
    defer named_failures.deinit();
    named_failures.ensureTotalCapacity(input.tables.len)?;
    for (tbl of input.tables) named_failures.appendAssumeCapacity(ProjectFailureSlice{ project: tbl.project, failures: tbl.module_failures });
    let module_failure_ids = numberNamedFailures(allocator, named_failures.items, &counts.module_failures)?;
    errdefer drop(module_failure_ids);

    let tbl_idx: usize = 0;
    while (tbl_idx < table_ids.items.len) : (tbl_idx += 1) {
        const ids = &table_ids.items[tbl_idx];
        const named = &input.tables[tbl_idx];
        ids.functions.deinit();
        ids.functions = resolveProgramIds(FunctionId, allocator, input.functions.local_to_merged.items[tbl_idx].items, function_ids.items)?;
        ids.layouts.deinit();
        ids.layouts = resolveProgramIds(LayoutId, allocator, input.layouts.local_to_merged.items[tbl_idx].items, layout_ids.items)?;
        ids.variables.deinit();
        ids.variables = resolveProgramIds(VariableId, allocator, input.variables.local_to_merged.items[tbl_idx].items, variable_ids.items)?;

        ids.modules.ensureTotalCapacity(named.modules.len)?;
        for (mod_ref of named.modules) {
            if (idx := input.modules.index_by_module.get(mod_ref)) {
                ids.modules.appendAssumeCapacity(module_ids.items[@as(usize, idx)]);
            } else {
                ids.modules.appendAssumeCapacity(null);
            }
        }
        const failure_ids = module_failure_ids.get(named.project);
        ids.module_failures.ensureTotalCapacity(named.module_failures.len)?;
        for (fail_id of named.module_failures) ids.module_failures.appendAssumeCapacity(failure_ids[@as(usize, fail_id.raw)]);
    }
    steps.end("number: ids of the tables");

    return Numbering{
        functions: move function_ids, layouts: move layout_ids,
        variables: move variable_ids, modules: move module_ids,
        module_failures: move module_failure_ids, counts: counts,
        tables: move table_ids, layout_keys: move layout_keys,
    };
}

pub struct ProgramKeys {
    functions: std.array_list.Managed(ProgramFunctionKey),
    layouts: std.array_list.Managed(ProgramLayoutKey),

    static fn new(allocator: std.mem.Allocator, functions: *const MergedKeys(ProgramFunctionKey), layouts: *const MergedKeys(ProgramLayoutKey), numbering: *const Numbering): ProgramKeys! {
        let fn_keys = keysById(ProgramFunctionKey, FunctionId, allocator, functions.keys.items, numbering.functions.items, numbering.counts.functions)?;
        errdefer fn_keys.deinit();
        let lay_keys = keysById(ProgramLayoutKey, LayoutId, allocator, layouts.keys.items, numbering.layouts.items, numbering.counts.layouts)?;
        return ProgramKeys{ functions: move fn_keys, layouts: move lay_keys };
    }

    ~init() { _.functions.deinit(); _.layouts.deinit(); }
}

fn keysById(comptime K: type, comptime I: type, allocator: std.mem.Allocator, keys: []const K, ids: []const I?, count: usize): (std.array_list.Managed(K))! {
    std.debug.assert(keys.len == ids.len);
    let slots = std.array_list.Managed(K?).init(allocator);
    defer slots.deinit();
    slots.resize(count)?;
    @memset(slots.items, null);
    let idx: usize = 0;
    while (idx < keys.len) : (idx += 1) {
        if (id := ids[idx]) slots.items[id.index()] = keys[idx];
    }
    let out = std.array_list.Managed(K).init(allocator);
    errdefer out.deinit();
    out.ensureTotalCapacity(count)?;
    for (slot of slots.items) out.appendAssumeCapacity(slot ?? @panic("program ids are dense"));
    return move out;
}

pub fn runNumberingSelfTest(allocator: std.mem.Allocator)! {
    const roots1: [3]u32 = [ 0, 1, 2 ];
    const bases1: [3]u32? = [ 2, 2, null ];
    let ord1 = orderLayouts(allocator, 3, roots1[0..], bases1[0..])?;
    defer ord1.deinit();
    std.debug.assert(ord1.items.len == 3 && ord1.items[0] == 2 && ord1.items[1] == 0 && ord1.items[2] == 1);

    const roots_cyc: [2]u32 = [ 0, 1 ];
    const bases_cyc: [2]u32? = [ 1, 0 ];
    let ord_cyc = orderLayouts(allocator, 2, roots_cyc[0..], bases_cyc[0..])?;
    defer ord_cyc.deinit();
    std.debug.assert(ord_cyc.items.len == 2 && ord_cyc.items[0] == 1 && ord_cyc.items[1] == 0);

    let cnt: usize = 5;
    const fn_ord: [2]u32 = [ 2, 0 ];
    let fn_ids = numberInOrder(FunctionId, allocator, 4, fn_ord[0..], &cnt)?;
    defer fn_ids.deinit();
    std.debug.assert(cnt == 7 && fn_ids.items[0].?.index() == 6 && fn_ids.items[1] == null && fn_ids.items[2].?.index() == 5);

    const ok_counts = ProgramCounts{ data: @intCast(MAX_PROGRAM_IDS) };
    std.debug.assert(ok_counts.checkLimit() == null);
    const bad_counts = ProgramCounts{ data: @intCast(MAX_PROGRAM_IDS + 1) };
    const link_err = bad_counts.checkLimit() ?? @panic("expected limit exceeded");
    std.debug.assert(link_err.limit == .MaxProgramIds && link_err.count == MAX_PROGRAM_IDS + 1);
}
