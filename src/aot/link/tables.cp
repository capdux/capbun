// Source: bun-v1.5.0 src/aot/link/tables.rs | Eco: decouple

import ir_ids from "../ir/ids.cp";
import ir_keys from "../ir/keys.cp";
import ir_parallel from "../ir/parallel.cp";
import ir_pkeys from "../ir/property_keys.cp";
import ir_strings from "../ir/strings.cp";
import ir_types from "../ir/types.cp";
import load_proj from "../load/project.cp";
import pkeys from "./program_keys.cp";
import unit_mod from "./unit.cp";

pub const ModuleFailureId = ir_ids.ModuleFailureId;
pub const FunctionKey = ir_keys.FunctionKey;
pub const LayoutKey = ir_keys.LayoutKey;
pub const VariableKey = ir_keys.VariableKey;
pub const InParallel = ir_parallel.InParallel;
pub const PropertyKeyTable = ir_pkeys.PropertyKeyTable;
pub const StringTable = ir_strings.StringTable;
pub const TypeTable = ir_types.TypeTable;
pub const PerProject = load_proj.PerProject;
pub const ProjectId = load_proj.ProjectId;
pub const KeyContext = pkeys.KeyContext;
pub const ModuleRef = pkeys.ModuleRef;
pub const ProgramFunctionKey = pkeys.ProgramFunctionKey;
pub const ProgramLayoutKey = pkeys.ProgramLayoutKey;
pub const ProgramModule = pkeys.ProgramModule;
pub const ProgramVariableKey = pkeys.ProgramVariableKey;
pub const LinkUnit = unit_mod.LinkUnit;
pub const TableLengths = unit_mod.TableLengths;

pub struct UnitTables {
    strings: StringTable,
    property_keys: PropertyKeyTable,
    types: TypeTable,
    function_keys: std.array_list.Managed(FunctionKey),
    layout_keys: std.array_list.Managed(LayoutKey),
    variable_keys: std.array_list.Managed(VariableKey),
    module_keys: std.array_list.Managed(ModuleRef),
    module_failure_keys: std.array_list.Managed(ModuleFailureId),
    eval_scope_count: u32 = 0,
    data_count: u32 = 0,
    expected_result_count: u32 = 0,

    fn lengths(): TableLengths {
        return TableLengths{
            strings: @as(u32, @intCast(_.strings.len())),
            property_keys: @as(u32, @intCast(_.property_keys.len())),
            types: @as(u32, @intCast(_.types.len())),
            functions: @as(u32, @intCast(_.function_keys.items.len)),
            layouts: @as(u32, @intCast(_.layout_keys.items.len)),
            variables: @as(u32, @intCast(_.variable_keys.items.len)),
            modules: @as(u32, @intCast(_.module_keys.items.len)),
            module_failures: @as(u32, @intCast(_.module_failure_keys.items.len)),
            eval_scopes: _.eval_scope_count,
            data: _.data_count,
            expected_results: _.expected_result_count,
        };
    }

    ~init() {
        _.function_keys.deinit();
        _.layout_keys.deinit();
        _.variable_keys.deinit();
        _.module_keys.deinit();
        _.module_failure_keys.deinit();
    }
}

pub struct LinkTables {
    project: ProjectId,
    strings: StringTable,
    property_keys: PropertyKeyTable,
    types: TypeTable,
    functions: std.array_list.Managed(ProgramFunctionKey),
    layouts: std.array_list.Managed(ProgramLayoutKey),
    variables: std.array_list.Managed(ProgramVariableKey),
    modules: std.array_list.Managed(ProgramModule),
    module_failures: std.array_list.Managed(ModuleFailureId),
    lengths: TableLengths,

    ~init() {
        _.functions.deinit();
        _.layouts.deinit();
        _.variables.deinit();
        _.modules.deinit();
        _.module_failures.deinit();
    }
}

pub struct SharedTablesOps {
    ctx: *!?,
    take_fn: *const fn (*!?, usize): *UnitTables!,
    noted_commits_fn: *const fn (*!?, usize): u32?,
}

struct TaskTables {
    project: ProjectId,
    tables: *UnitTables!,
    lengths: TableLengths,
    unit_count: u32,
    noted_commits: u32?,
}

fn takeTablesOfUnits(
    allocator: std.mem.Allocator,
    units: []LinkUnit,
    shared_ops: SharedTablesOps,
): (std.array_list.Managed(TaskTables))! {
    std.debug.assert(units.len <= std.math.maxInt(u32));
    let numbers = std.AutoHashMap(usize, u32).init(allocator);
    defer numbers.deinit();
    let sets = std.array_list.Managed(TaskTables).init(allocator);
    errdefer sets.deinit();

    for (*u of units) {
        const gop = numbers.getOrPut(u.shared_handle)?;
        let number: u32 = 0;
        if (gop.found_existing) {
            number = gop.value_ptr.*;
        } else {
            const tbl = shared_ops.take_fn(shared_ops.ctx, u.shared_handle);
            const commits = shared_ops.noted_commits_fn(shared_ops.ctx, u.shared_handle);
            sets.append(TaskTables{
                project: u.file.project,
                tables: tbl,
                lengths: TableLengths{},
                unit_count: 0,
                noted_commits: commits,
            })?;
            number = @as(u32, @intCast(sets.items.len - 1));
            gop.value_ptr.* = number;
        }
        const set = &sets.items[@as(usize, number)];
        std.debug.assert(set.project.eql(u.file.project));
        set.lengths = set.lengths.max(u.lengths);
        set.unit_count += 1;
        u.tables = number;
    }
    for (set of sets.items) {
        if (noted := set.noted_commits) {
            std.debug.assert(set.unit_count <= noted);
        }
    }
    return move sets;
}

fn convertFunctionKeys(
    allocator: std.mem.Allocator,
    context: KeyContext,
    keys: []const FunctionKey,
    length: u32,
): (std.array_list.Managed(ProgramFunctionKey))! {
    const count = @min(keys.len, @as(usize, length));
    let out = std.array_list.Managed(ProgramFunctionKey).init(allocator);
    errdefer out.deinit();
    out.ensureTotalCapacity(count)?;
    for (k of keys[0..count]) out.appendAssumeCapacity(context.functionKey(k));
    return move out;
}

fn convertLayoutKeys(
    allocator: std.mem.Allocator,
    context: KeyContext,
    keys: []const LayoutKey,
    length: u32,
): (std.array_list.Managed(ProgramLayoutKey))! {
    const count = @min(keys.len, @as(usize, length));
    let out = std.array_list.Managed(ProgramLayoutKey).init(allocator);
    errdefer out.deinit();
    out.ensureTotalCapacity(count)?;
    for (k of keys[0..count]) out.appendAssumeCapacity(context.layoutKey(k));
    return move out;
}

fn convertVariableKeys(
    allocator: std.mem.Allocator,
    context: KeyContext,
    keys: []const VariableKey,
    length: u32,
): (std.array_list.Managed(ProgramVariableKey))! {
    const count = @min(keys.len, @as(usize, length));
    let out = std.array_list.Managed(ProgramVariableKey).init(allocator);
    errdefer out.deinit();
    out.ensureTotalCapacity(count)?;
    for (k of keys[0..count]) out.appendAssumeCapacity(context.variableKey(k));
    return move out;
}

fn convertModuleKeys(
    allocator: std.mem.Allocator,
    context: KeyContext,
    keys: []const ModuleRef,
    length: u32,
): (std.array_list.Managed(ProgramModule))! {
    const count = @min(keys.len, @as(usize, length));
    let out = std.array_list.Managed(ProgramModule).init(allocator);
    errdefer out.deinit();
    out.ensureTotalCapacity(count)?;
    for (m of keys[0..count]) out.appendAssumeCapacity(context.module(m));
    return move out;
}

fn createLinkTables(allocator: std.mem.Allocator, context: KeyContext, set: TaskTables): LinkTables! {
    const tbl = unsafe { set.tables };
    const orig_lengths = tbl.lengths();
    std.debug.assert(orig_lengths.max(set.lengths).eql(orig_lengths));

    tbl.strings.truncate(@as(usize, set.lengths.strings));
    tbl.property_keys.truncate(@as(usize, set.lengths.property_keys));
    tbl.types.truncate(@as(usize, set.lengths.types));

    const fail_len = @min(tbl.module_failure_keys.items.len, @as(usize, set.lengths.module_failures));
    let failures = std.array_list.Managed(ModuleFailureId).init(allocator);
    errdefer failures.deinit();
    failures.appendSlice(tbl.module_failure_keys.items[0..fail_len])?;

    let functions = convertFunctionKeys(allocator, context, tbl.function_keys.items, set.lengths.functions)?;
    errdefer functions.deinit();
    let layouts = convertLayoutKeys(allocator, context, tbl.layout_keys.items, set.lengths.layouts)?;
    errdefer layouts.deinit();
    let variables = convertVariableKeys(allocator, context, tbl.variable_keys.items, set.lengths.variables)?;
    errdefer variables.deinit();
    let modules = convertModuleKeys(allocator, context, tbl.module_keys.items, set.lengths.modules)?;
    errdefer modules.deinit();

    return LinkTables{
        project: set.project,
        strings: move tbl.strings,
        property_keys: move tbl.property_keys,
        types: move tbl.types,
        functions: move functions,
        layouts: move layouts,
        variables: move variables,
        modules: move modules,
        module_failures: move failures,
        lengths: set.lengths,
    };
}

struct ConvertTableSlot {
    set: TaskTables,
    out: LinkTables? = null,
    failed: bool = false,
}

struct ConvertTableCtx {
    allocator: std.mem.Allocator,
    contexts: PerProject(KeyContext),
}

fn convertTableSlot(ctx: ConvertTableCtx, slot: *ConvertTableSlot) {
    const key_ctx = ctx.contexts.get(slot.set.project).*;
    if (built := createLinkTables(ctx.allocator, key_ctx, slot.set) catch null) {
        slot.out = move built;
    } else {
        slot.failed = true;
    }
}

pub fn collectTables(
    allocator: std.mem.Allocator,
    units: []LinkUnit,
    contexts: PerProject(KeyContext),
    shared_ops: SharedTablesOps,
    in_parallel: InParallel,
): (std.array_list.Managed(LinkTables))! {
    let sets = takeTablesOfUnits(allocator, units, shared_ops)?;
    defer sets.deinit();

    let slots = std.array_list.Managed(ConvertTableSlot).init(allocator);
    defer slots.deinit();
    slots.ensureTotalCapacity(sets.items.len)?;
    for (s of sets.items) {
        slots.appendAssumeCapacity(ConvertTableSlot{ set: s });
    }
    ir_parallel.forEachMut(
        ConvertTableSlot,
        slots.items,
        in_parallel,
        ConvertTableCtx{ allocator: allocator, contexts: contexts },
        convertTableSlot,
    );

    let results = std.array_list.Managed(LinkTables).init(allocator);
    errdefer {
        for (*r of results.items) r.~init();
        results.deinit();
    }
    results.ensureTotalCapacity(slots.items.len)?;
    for (*slot of slots.items) {
        if (slot.failed) return error.OutOfMemory;
        results.appendAssumeCapacity(move slot.out.?);
    }
    return move results;
}
