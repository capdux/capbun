// Source: bun-v1.5.0 src/aot/link/mod.rs | Eco: decouple

import ir_gen from "../ir/generated.cp";
import ir_ids from "../ir/ids.cp";
import ir_parallel from "../ir/parallel.cp";
import ir_pkeys from "../ir/property_keys.cp";
import ir_program from "../ir/program.cp";
import ir_strings from "../ir/strings.cp";
import ir_types from "../ir/types.cp";
import load_proj from "../load/project.cp";
import stat_limits from "../statistics/limit_values.cp";

import beside from "./beside.cp";
import definitions from "./definitions.cp";
import grouped from "./grouped.cp";
import merged_keys from "./merged_keys.cp";
import move_records from "./move_records.cp";
import numbering from "./numbering.cp";
import program_keys from "./program_keys.cp";
import rings_of_bases from "./rings_of_bases.cp";
import state from "./state.cp";
import united_layouts from "./united_layouts.cp";
import unused_records from "./unused_records.cp";

pub const Beside = beside.Beside;
pub const StepClockStub = beside.StepClockStub;
pub const runBeside = beside.runBeside;
pub const runOneAfterTheOther = beside.runOneAfterTheOther;
pub const runStepsBeside = beside.runStepsBeside;

pub const FunctionsOfUnit = move_records.FunctionsOfUnit;
pub const ProgramTables = move_records.ProgramTables;
pub const TableIds = numbering.TableIds;
pub const LinkError = numbering.LinkError;
pub const ProgramCounts = numbering.ProgramCounts;
pub const Numbering = numbering.Numbering;
pub const ProgramKeys = numbering.ProgramKeys;

pub const Atom = program_keys.Atom;
pub const AtomInterner = program_keys.AtomInterner;
pub const InProject = program_keys.InProject;
pub const ProgramFunctionKey = program_keys.ProgramFunctionKey;
pub const ProgramLayoutKey = program_keys.ProgramLayoutKey;
pub const ProgramModule = program_keys.ProgramModule;
pub const ProgramVariableKey = program_keys.ProgramVariableKey;

pub const Definitions = state.Definitions;
pub const ModuleTable = state.ModuleTable;
pub const Grouped = grouped.Grouped;
pub const MergedKeys = merged_keys.MergedKeys;
pub const OtherLayoutDef = united_layouts.OtherLayoutDef;
pub const UseInput = unused_records.UseInput;

pub const Layout = ir_gen.Layout;
pub const ModuleFlags = ir_gen.ModuleFlags;
pub const VariableFlags = ir_gen.VariableFlags;
pub const ModuleId = ir_ids.ModuleId;
pub const PropertyKeyId = ir_ids.PropertyKeyId;
pub const StringId = ir_ids.StringId;
pub const TypeId = ir_ids.TypeId;
pub const InParallel = ir_parallel.InParallel;
pub const PropertyKeyTable = ir_pkeys.PropertyKeyTable;
pub const Program = ir_program.Program;
pub const StringTable = ir_strings.StringTable;
pub const TypeTable = ir_types.TypeTable;

pub const FileId = load_proj.FileId;
pub const PerProject = load_proj.PerProject;
pub const ProgramFile = load_proj.ProgramFile;
pub const ProjectId = load_proj.ProjectId;
pub const LimitId = stat_limits.LimitId;

pub struct TableLengths {
    strings: u32 = 0,
    property_keys: u32 = 0,
    types: u32 = 0,
    functions: u32 = 0,
    layouts: u32 = 0,
    variables: u32 = 0,
    eval_scopes: u32 = 0,
    data: u32 = 0,
    expected_results: u32 = 0,
}

pub struct LinkTablesSummary {
    project: ProjectId,
    lengths: TableLengths,
    functions: []const ProgramFunctionKey,
    layouts: []const ProgramLayoutKey,
    variables: []const ProgramVariableKey,
    types: *const TypeTable,
}

pub struct LinkUnitHeader {
    file: ProgramFile,
    tables: u32,
}

pub struct LinkProject {
    graph: definitions.ProjectGraphView,
    unreached_files: []const FileId,
}

pub struct Projects {
    application: LinkProject,
    runtime: LinkProject,

    fn get(project: ProjectId): *const LinkProject {
        return switch (project) {
            .Application => &_.application,
            .Runtime => &_.runtime,
        };
    }

    fn asDefinitionsView(): definitions.ProjectsView {
        return definitions.ProjectsView{
            application: _.application.graph,
            runtime: _.runtime.graph,
        };
    }
}

pub struct LinkInput {
    units: std.array_list.Managed(LinkUnitHeader),
    projects: Projects,
    atoms: *const AtomInterner,
    in_parallel: InParallel,
    beside: Beside,

    ~init() {
        _.units.deinit();
    }
}

pub struct LinkedFunctions {
    tables: std.array_list.Managed(TableIds),
    units: std.array_list.Managed(FunctionsOfUnit),

    static fn init(
        move tables: std.array_list.Managed(TableIds),
        move units: std.array_list.Managed(FunctionsOfUnit),
    ): LinkedFunctions {
        return LinkedFunctions{
            tables: move tables,
            units: move units,
        };
    }

    fn tableCount(): usize {
        return _.tables.items.len;
    }

    fn unitCount(): usize {
        return _.units.items.len;
    }

    ~init() {
        for (*t of _.tables.items) t.~init();
        _.tables.deinit();
        for (*u of _.units.items) u.~init();
        _.units.deinit();
    }
}

pub struct Linked {
    program: Program,
    functions: LinkedFunctions,
    modules: std.array_list.Managed(ProgramModule),
    keys: ProgramKeys?,

    ~init() {
        _.program.deinit();
        _.functions.~init();
        _.modules.deinit();
        if (*k := _.keys) k.~init();
    }
}

pub struct TableStats {
    unit_count: usize,
    table_count: usize,
    most_types: u32,
    total_strings: u64,
    total_property_keys: u64,
    total_types: u64,
    total_functions: u64,
    total_layouts: u64,
    total_variables: u64,
}

pub fn describeTables(
    units: []const LinkUnitHeader,
    tables: []const LinkTablesSummary,
): TableStats {
    let most_types: u32 = 0;
    let total_strings: u64 = 0;
    let total_property_keys: u64 = 0;
    let total_types: u64 = 0;
    let total_functions: u64 = 0;
    let total_layouts: u64 = 0;
    let total_variables: u64 = 0;

    for (tbl of tables) {
        if (tbl.lengths.types > most_types) most_types = tbl.lengths.types;
        total_strings += @as(u64, tbl.lengths.strings);
        total_property_keys += @as(u64, tbl.lengths.property_keys);
        total_types += @as(u64, tbl.lengths.types);
        total_functions += @as(u64, tbl.lengths.functions);
        total_layouts += @as(u64, tbl.lengths.layouts);
        total_variables += @as(u64, tbl.lengths.variables);
    }
    return TableStats{
        unit_count: units.len,
        table_count: tables.len,
        most_types: most_types,
        total_strings: total_strings,
        total_property_keys: total_property_keys,
        total_types: total_types,
        total_functions: total_functions,
        total_layouts: total_layouts,
        total_variables: total_variables,
    };
}

pub fn formatTablesDescription(
    allocator: std.mem.Allocator,
    units: []const LinkUnitHeader,
    tables: []const LinkTablesSummary,
): (std.array_list.Managed(u8))! {
    const st = describeTables(units, tables);
    let buf = std.array_list.Managed(u8).init(allocator);
    errdefer buf.deinit();
    buf.writer().print(
        "collect tables: {d} units, {d} sets of tables, the largest of {d} types, in all of them {d} strings, {d} property keys, {d} types, {d} functions, {d} layouts, {d} variables",
        .{
            st.unit_count,
            st.table_count,
            st.most_types,
            st.total_strings,
            st.total_property_keys,
            st.total_types,
            st.total_functions,
            st.total_layouts,
            st.total_variables,
        },
    )?;
    return move buf;
}

pub struct KeysOfTables {
    synthetic_exports: std.array_list.Managed(ProgramVariableKey),
    variables: MergedKeys(ProgramVariableKey),
    functions: MergedKeys(ProgramFunctionKey),
    layouts: MergedKeys(ProgramLayoutKey),

    ~init() {
        _.synthetic_exports.deinit();
        _.variables.~init();
        _.functions.~init();
        _.layouts.~init();
    }
}

pub fn mergeKeysOfTables(
    allocator: std.mem.Allocator,
    tables: []const LinkTablesSummary,
    projects: *const Projects,
    atoms: *const AtomInterner,
    in_parallel: InParallel,
    beside_runner: Beside,
): KeysOfTables! {
    * = beside_runner;
    let steps = StepClockStub.init(false);
    const proj_view = projects.asDefinitionsView();

    let synthetic_exports = definitions.syntheticExportKeys(allocator, &proj_view)?;
    errdefer synthetic_exports.deinit();

    let var_lists = std.array_list.Managed([]const ProgramVariableKey).init(allocator);
    defer var_lists.deinit();
    var_lists.ensureTotalCapacity(tables.len + 1)?;
    for (tbl of tables) var_lists.appendAssumeCapacity(tbl.variables);
    var_lists.appendAssumeCapacity(synthetic_exports.items);

    let variables = merged_keys.mergeKeys(ProgramVariableKey, allocator, var_lists.items, atoms, in_parallel)?;
    errdefer drop(variables);

    let fn_lists = std.array_list.Managed([]const ProgramFunctionKey).init(allocator);
    defer fn_lists.deinit();
    fn_lists.ensureTotalCapacity(tables.len)?;
    for (tbl of tables) fn_lists.appendAssumeCapacity(tbl.functions);
    let functions = merged_keys.mergeKeys(ProgramFunctionKey, allocator, fn_lists.items, atoms, in_parallel)?;
    errdefer drop(functions);

    let lay_lists = std.array_list.Managed([]const ProgramLayoutKey).init(allocator);
    defer lay_lists.deinit();
    lay_lists.ensureTotalCapacity(tables.len)?;
    for (tbl of tables) lay_lists.appendAssumeCapacity(tbl.layouts);
    let layouts = merged_keys.mergeKeys(ProgramLayoutKey, allocator, lay_lists.items, atoms, in_parallel)?;
    steps.end("merge keys of variables, functions, layouts");

    return KeysOfTables{
        synthetic_exports: move synthetic_exports,
        variables: move variables,
        functions: move functions,
        layouts: move layouts,
    };
}

pub fn storeStringIds(
    tables: []TableIds,
    lists: []std.array_list.Managed(StringId?),
) {
    std.debug.assert(tables.len == lists.len);
    let idx: usize = 0;
    while (idx < tables.len) : (idx += 1) {
        tables[idx].strings.deinit();
        tables[idx].strings = lists[idx];
    }
}

pub fn storeTypeIds(
    tables: []TableIds,
    lists: []std.array_list.Managed(TypeId?),
) {
    std.debug.assert(tables.len == lists.len);
    let idx: usize = 0;
    while (idx < tables.len) : (idx += 1) {
        tables[idx].types.deinit();
        tables[idx].types = lists[idx];
    }
}

pub fn storePropertyKeyIds(
    tables: []TableIds,
    lists: []std.array_list.Managed(PropertyKeyId?),
) {
    std.debug.assert(tables.len == lists.len);
    let idx: usize = 0;
    while (idx < tables.len) : (idx += 1) {
        tables[idx].property_keys.deinit();
        tables[idx].property_keys = lists[idx];
    }
}

pub fn markReplaceableMockExports(
    modules: []const ir_gen.Module,
    variables: []ir_gen.Variable,
) {
    for (module of modules) {
        if (exports := module.exports_variable) {
            if (module.flags.contains(ModuleFlags.MAY_BE_MOCKED)) {
                variables[exports.index()].flags.bits |= VariableFlags.IS_REPLACEABLE.bits;
            }
        }
    }
}

pub fn checkProgramLimits(
    counts: *const ProgramCounts,
    string_count: usize,
    type_count: usize,
    property_key_count: usize,
): LinkError? {
    if (e := counts.checkLimit()) return e;
    if (e := numbering.checkCountOfIds(string_count)) return e;
    if (e := numbering.checkCountOfIds(type_count)) return e;
    if (e := numbering.checkCountOfIds(property_key_count)) return e;
    return null;
}

pub fn cutRingsInProgramLayouts(
    allocator: std.mem.Allocator,
    layouts: []Layout,
)! {
    let refs = std.array_list.Managed(rings_of_bases.BaseLayoutRef).init(allocator);
    defer refs.deinit();
    refs.ensureTotalCapacity(layouts.len)?;
    for (lay of layouts) {
        refs.appendAssumeCapacity(rings_of_bases.BaseLayoutRef{ base: lay.base });
    }
    rings_of_bases.cutRingsOfBases(allocator, refs.items)?;
    let wi: usize = 0;
    while (wi < layouts.len) : (wi += 1) {
        layouts[wi].base = refs.items[wi].base;
    }
}

pub fn isUnitOptional(projects: *const Projects, file: ProgramFile): bool {
    const project = projects.get(file.project);
    const unreached = project.unreached_files;
    let lo: usize = 0;
    let hi: usize = unreached.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const ord = unreached[mid].order(file.file);
        if (ord == .lt) {
            lo = mid + 1;
        } else if (ord == .gt) {
            hi = mid;
        } else {
            return true;
        }
    }
    return false;
}

pub fn orderUnits(units: []LinkUnitHeader) {
    const Ctx = struct {
        fn lessThan(c: @This(), a: LinkUnitHeader, b: LinkUnitHeader): bool {
            * = c;
            return a.file.less_than(b.file);
        }
    };
    std.mem.sort(LinkUnitHeader, units, Ctx{}, Ctx.lessThan);
    let idx: usize = 1;
    while (idx < units.len) : (idx += 1) {
        std.debug.assert(units[idx - 1].file.less_than(units[idx].file));
    }
}

pub struct LinkPipelineStage {
    name: []const u8,
    completed: bool = false,
}

pub struct LinkOrchestrator {
    allocator: std.mem.Allocator,
    in_parallel: InParallel,
    beside: Beside,
    steps: StepClockStub,
    stages_completed: usize = 0,

    static fn init(
        allocator: std.mem.Allocator,
        in_parallel: InParallel,
        beside_runner: Beside,
        enable_logs: bool,
    ): LinkOrchestrator {
        return LinkOrchestrator{
            allocator: allocator,
            in_parallel: in_parallel,
            beside: beside_runner,
            steps: StepClockStub.init(enable_logs),
            stages_completed: 0,
        };
    }

    fn recordStage(*_, label: []const u8) {
        _.steps.end(label);
        _.stages_completed += 1;
    }

    fn runPostUnitePasses(
        *_,
        layouts: *std.array_list.Managed(Layout),
        other_defs: []const std.array_list.Managed(OtherLayoutDef),
        types: *TypeTable,
        uses: *const UseInput,
    )! {
        let views = united_layouts.uniteLayoutDefinitions(
            _.allocator,
            layouts.items,
            other_defs,
            types,
            _.in_parallel,
        )?;
        defer {
            for (*v of views.items) v.deinit();
            views.deinit();
        }
        cutRingsInProgramLayouts(_.allocator, layouts.items)?;
        _.recordStage("unite layouts");

        unused_records.markUnusedRecords(_.allocator, layouts.items, uses)?;
        _.recordStage("mark unused records");

        united_layouts.addViewsOfLiterals(_.allocator, layouts, &views)?;
        _.recordStage("views of literals");
    }
}

pub fn runLinkModSelfTest(allocator: std.mem.Allocator)! {
    let units: [3]LinkUnitHeader = [
        LinkUnitHeader{ file: ProgramFile{ project: .Application, file: FileId{ raw: 2 } }, tables: 0 },
        LinkUnitHeader{ file: ProgramFile{ project: .Application, file: FileId{ raw: 0 } }, tables: 0 },
        LinkUnitHeader{ file: ProgramFile{ project: .Application, file: FileId{ raw: 1 } }, tables: 1 },
    ];
    orderUnits(units[0..]);
    std.debug.assert(units[0].file.file.raw == 0);
    std.debug.assert(units[1].file.file.raw == 1);
    std.debug.assert(units[2].file.file.raw == 2);

    const empty_fns: [0]ProgramFunctionKey = undefined;
    const empty_lays: [0]ProgramLayoutKey = undefined;
    const empty_vars: [0]ProgramVariableKey = undefined;
    let types = TypeTable.init(allocator)?;
    defer types.deinit();
    const summaries: [2]LinkTablesSummary = [
        LinkTablesSummary{
            project: .Application,
            lengths: TableLengths{ strings: 10, property_keys: 5, types: 12, functions: 3, layouts: 4, variables: 2 },
            functions: empty_fns[0..0],
            layouts: empty_lays[0..0],
            variables: empty_vars[0..0],
            types: &types,
        },
        LinkTablesSummary{
            project: .Runtime,
            lengths: TableLengths{ strings: 7, property_keys: 3, types: 20, functions: 2, layouts: 1, variables: 4 },
            functions: empty_fns[0..0],
            layouts: empty_lays[0..0],
            variables: empty_vars[0..0],
            types: &types,
        },
    ];
    const stats = describeTables(units[0..], summaries[0..]);
    std.debug.assert(stats.unit_count == 3);
    std.debug.assert(stats.table_count == 2);
    std.debug.assert(stats.most_types == 20);
    std.debug.assert(stats.total_strings == 17);
    std.debug.assert(stats.total_types == 32);

    let desc = formatTablesDescription(allocator, units[0..], summaries[0..])?;
    defer desc.deinit();
    std.debug.assert(desc.items.len > 0);
}
