// Source: bun-v1.5.0 src/aot/link/move_records.rs | Eco: decouple

import builtins_id from "../builtins/id.cp";
import ir_gen from "../ir/generated.cp";
import ir_ids from "../ir/ids.cp";
import ir_packed_fn from "../ir/packed_function.cp";
import ir_packed_layout from "../ir/packed_layout.cp";
import ir_parallel from "../ir/parallel.cp";
import ir_strings from "../ir/strings.cp";
import beside from "./beside.cp";
import defs from "./definitions.cp";
import merged_keys from "./merged_keys.cp";
import numbering from "./numbering.cp";
import pkeys from "./program_keys.cp";
import state from "./state.cp";
import united_layouts from "./united_layouts.cp";

pub const BuiltinId = builtins_id.BuiltinId;
pub const Data = ir_gen.Data;
pub const DeclaredRecord = ir_gen.DeclaredRecord;
pub const EvalScope = ir_gen.EvalScope;
pub const ExpectedResult = ir_gen.ExpectedResult;
pub const Function = ir_gen.Function;
pub const Layout = ir_gen.Layout;
pub const LayoutFlags = ir_gen.LayoutFlags;
pub const LayoutKind = ir_gen.LayoutKind;
pub const ModuleInstance = ir_gen.ModuleInstance;
pub const ModuleLink = ir_gen.ModuleLink;
pub const Variable = ir_gen.Variable;
pub const VariableFlags = ir_gen.VariableFlags;

pub const DataId = ir_ids.DataId;
pub const EvalScopeId = ir_ids.EvalScopeId;
pub const ExpectedResultId = ir_ids.ExpectedResultId;
pub const FunctionId = ir_ids.FunctionId;
pub const LayoutId = ir_ids.LayoutId;
pub const ModuleId = ir_ids.ModuleId;
pub const PropertyKeyId = ir_ids.PropertyKeyId;
pub const VariableId = ir_ids.VariableId;

pub const PackedFunction = ir_packed_fn.PackedFunction;
pub const PackScratch = ir_packed_layout.PackScratch;
pub const PackedLayout = ir_packed_layout.PackedLayout;
pub const InParallel = ir_parallel.InParallel;
pub const StringTable = ir_strings.StringTable;

pub const Beside = beside.Beside;
pub const StepClockStub = beside.StepClockStub;
pub const MergedKeys = merged_keys.MergedKeys;
pub const IdMapView = numbering.IdMapView;
pub const Numbering = numbering.Numbering;
pub const Atom = pkeys.Atom;
pub const AtomInterner = pkeys.AtomInterner;
pub const ProgramFunctionKey = pkeys.ProgramFunctionKey;
pub const ProgramLayoutKey = pkeys.ProgramLayoutKey;
pub const ProgramVariableKey = pkeys.ProgramVariableKey;
pub const DefinitionSite = state.DefinitionSite;
pub const Definitions = state.Definitions;
pub const ExportWriter = state.ExportWriter;
pub const SupertypeEdges = state.SupertypeEdges;
pub const VariableDefinition = state.VariableDefinition;
pub const OtherLayoutDef = united_layouts.OtherLayoutDef;

const SLOTS_IN_A_LOT: usize = 1 << 10;
const LISTS_IN_A_TASK: usize = 64;

pub struct FunctionsOfUnit {
    tables: u32,
    functions: std.array_list.Managed(Function),

    ~init() {
        for (*f of _.functions.items) f.deinit();
        _.functions.deinit();
    }
}

pub struct ProgramTables {
    functions: std.array_list.Managed(FunctionsOfUnit),
    layouts: std.array_list.Managed(Layout),
    other_layout_definitions: std.array_list.Managed(std.array_list.Managed(OtherLayoutDef)),
    variables: std.array_list.Managed(Variable),
    eval_scopes: std.array_list.Managed(EvalScope),
    data: std.array_list.Managed(Data),
    expected_results: std.array_list.Managed(ExpectedResult),
    declared_records: std.array_list.Managed(DeclaredRecord),
    module_instances: std.array_list.Managed(ModuleInstance),
    module_links: std.array_list.Managed(ModuleLink),

    ~init() {
        for (*f of _.functions.items) f.~init();
        _.functions.deinit();
        for (*l of _.layouts.items) l.deinit();
        _.layouts.deinit();
        for (*list of _.other_layout_definitions.items) {
            for (*o of list.items) o.layout.deinit();
            list.deinit();
        }
        _.other_layout_definitions.deinit();
        _.variables.deinit();
        for (*s of _.eval_scopes.items) s.deinit();
        _.eval_scopes.deinit();
        for (*d of _.data.items) d.deinit();
        _.data.deinit();
        for (*e of _.expected_results.items) e.deinit();
        _.expected_results.deinit();
        for (*r of _.declared_records.items) r.deinit();
        _.declared_records.deinit();
        _.module_instances.deinit();
        for (*m of _.module_links.items) m.deinit();
        _.module_links.deinit();
    }
}

pub fn IdValuePair(comptime I: type, comptime T: type): type {
    return struct { id: I, value: T };
}

pub struct MoveUnitView {
    tables: u32,
    function_definitions: std.array_list.Managed(IdValuePair(FunctionId, PackedFunction)),
    layout_definitions: std.array_list.Managed(IdValuePair(LayoutId, PackedLayout)),
    variable_definitions: std.array_list.Managed(IdValuePair(VariableId, Variable)),
    eval_scopes: std.array_list.Managed(IdValuePair(EvalScopeId, EvalScope)),
    data: std.array_list.Managed(IdValuePair(DataId, Data)),
    expected_results: std.array_list.Managed(IdValuePair(ExpectedResultId, ExpectedResult)),
    declared_records: std.array_list.Managed(DeclaredRecord),
    module_instances: std.array_list.Managed(ModuleInstance),
    module_links: std.array_list.Managed(ModuleLink),
}

struct UnitOutput {
    first_function: FunctionId? = null,
    functions: std.array_list.Managed(Function),
    layouts: std.array_list.Managed(OtherLayoutDef),
    other_layout_definitions: std.array_list.Managed(OtherLayoutDef),
    variables: std.array_list.Managed(IdValuePair(VariableId, Variable)),
    eval_scopes: std.array_list.Managed(IdValuePair(EvalScopeId, EvalScope)),
    data: std.array_list.Managed(IdValuePair(DataId, Data)),
    expected_results: std.array_list.Managed(IdValuePair(ExpectedResultId, ExpectedResult)),
    declared_records: std.array_list.Managed(DeclaredRecord),
    module_instances: std.array_list.Managed(ModuleInstance),
    module_links: std.array_list.Managed(ModuleLink),

    static fn init(allocator: std.mem.Allocator): UnitOutput {
        return UnitOutput{
            first_function: null,
            functions: std.array_list.Managed(Function).init(allocator),
            layouts: std.array_list.Managed(OtherLayoutDef).init(allocator),
            other_layout_definitions: std.array_list.Managed(OtherLayoutDef).init(allocator),
            variables: std.array_list.Managed(IdValuePair(VariableId, Variable)).init(allocator),
            eval_scopes: std.array_list.Managed(IdValuePair(EvalScopeId, EvalScope)).init(allocator),
            data: std.array_list.Managed(IdValuePair(DataId, Data)).init(allocator),
            expected_results: std.array_list.Managed(IdValuePair(ExpectedResultId, ExpectedResult)).init(allocator),
            declared_records: std.array_list.Managed(DeclaredRecord).init(allocator),
            module_instances: std.array_list.Managed(ModuleInstance).init(allocator),
            module_links: std.array_list.Managed(ModuleLink).init(allocator),
        };
    }

    ~init() {
        _.functions.deinit(); _.layouts.deinit(); _.other_layout_definitions.deinit();
        _.variables.deinit(); _.eval_scopes.deinit(); _.data.deinit();
        _.expected_results.deinit(); _.declared_records.deinit();
        _.module_instances.deinit(); _.module_links.deinit();
    }
}

pub fn placeOfExportNamed(name: []const u8): u32 {
    let hash: u32 = 0x811c_9dc5;
    for (byte of name) hash = (hash ^ @as(u32, byte)) *% 0x0100_0193;
    return hash;
}

pub fn forgetModuleWithoutRecord(layout: *Layout, modules: []const ModuleId?) {
    let has_record = true;
    if (mod_id := layout.module) has_record = modules[mod_id.index()] != null;
    if (layout.kind == .Record && !has_record) {
        layout.module = null;
        layout.position = 0;
    }
}

fn programId(comptime I: type, ids: []const I?, merged_idx: u32): I {
    return ids[@as(usize, merged_idx)] ?? @panic("a key with a definition has a program id");
}

fn programIdOfRecord(comptime I: type, ids: []const I?, number_in_tables: I): I {
    return ids[number_in_tables.index()] ?? @panic("a record of a unit has a program id");
}

fn sortIds(comptime I: type, items: []I) {
    const Ctx = struct {
        fn lessThan(c: @This(), a: I, b: I): bool { * = c; return a.toWord() < b.toWord(); }
    };
    std.mem.sort(I, items, Ctx{}, Ctx.lessThan);
}

pub fn programIdsAbove(comptime I: type, allocator: std.mem.Allocator, edges: *const SupertypeEdges, merged_idx: u32, ids: []const I?): (std.array_list.Managed(I))! {
    let out = std.array_list.Managed(I).init(allocator);
    errdefer out.deinit();
    for (above of edges.of(merged_idx)) {
        if (prog_id := ids[@as(usize, above)]) out.append(prog_id)?;
    }
    sortIds(I, out.items);
    return move out;
}

struct RecordMover {
    allocator: std.mem.Allocator,
    merged_functions: []const std.array_list.Managed(u32),
    merged_layouts: []const std.array_list.Managed(u32),
    merged_variables: []const std.array_list.Managed(u32),
    layout_keys: []const ProgramLayoutKey,
    definitions: *const Definitions,
    numbering: *const Numbering,

    fn addFamily(merged_idx: u32, layout: *Layout)! {
        layout.supertypes.deinit();
        layout.supertypes = programIdsAbove(LayoutId, _.allocator, &_.definitions.supertypes, merged_idx, _.numbering.layouts.items)?;
        if (_.definitions.has_members_without_layout.items[@as(usize, merged_idx)]) {
            layout.flags.bits |= LayoutFlags.HAS_MEMBERS_WITHOUT_LAYOUT.bits;
        }
    }

    fn builtinMembersOf(function_type: u32): (std.array_list.Managed(BuiltinId))! {
        const members = _.definitions.builtin_members.items;
        let lo: usize = 0;
        let hi: usize = members.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (members[mid].function < function_type) { lo = mid + 1; } else { hi = mid; }
        }
        let out = std.array_list.Managed(BuiltinId).init(_.allocator);
        errdefer out.deinit();
        let idx = lo;
        while (idx < members.len && members[idx].function == function_type) : (idx += 1) {
            out.append(members[idx].builtin)?;
        }
        return move out;
    }

    fn moveFunctions(unit_idx: u32, unit: *MoveUnitView, output: *UnitOutput)! {
        const l2m = _.merged_functions[@as(usize, unit.tables)].items;
        let scratch = PackScratch.init(_.allocator);
        defer drop(scratch);
        output.functions.ensureTotalCapacity(unit.function_definitions.items.len)?;
        let def_idx: u32 = 0;
        while (@as(usize, def_idx) < unit.function_definitions.items.len) : (def_idx += 1) {
            const entry = &unit.function_definitions.items[@as(usize, def_idx)];
            const merged_idx = l2m[entry.id.index()];
            const site = DefinitionSite{ unit: unit_idx, index: def_idx };
            const chosen = _.definitions.functions.items[@as(usize, merged_idx)] ?? continue;
            if (!chosen.eql(site)) continue;

            const prog_id = programId(FunctionId, _.numbering.functions.items, merged_idx);
            const first = output.first_function ?? prog_id;
            output.first_function = first;
            std.debug.assert(prog_id.index() == first.index() + output.functions.items.len);

            let unpacked = entry.value.unpack(_.allocator, &scratch)?;
            errdefer unpacked.deinit();
            unpacked.function_types.deinit();
            unpacked.function_types = programIdsAbove(FunctionId, _.allocator, &_.definitions.function_types, merged_idx, _.numbering.functions.items)?;
            unpacked.builtin_members.deinit();
            unpacked.builtin_members = _.builtinMembersOf(merged_idx)?;
            output.functions.appendAssumeCapacity(move unpacked);
        }
        unit.function_definitions.clearRetainingCapacity();
    }

    fn moveLayouts(unit_idx: u32, unit: *MoveUnitView, output: *UnitOutput)! {
        const ids = &_.numbering.tables.items[@as(usize, unit.tables)];
        const map = ids.asMap();
        const l2m = _.merged_layouts[@as(usize, unit.tables)].items;
        let scratch = PackScratch.init(_.allocator);
        defer drop(scratch);

        let def_idx: u32 = 0;
        while (@as(usize, def_idx) < unit.layout_definitions.items.len) : (def_idx += 1) {
            const entry = &unit.layout_definitions.items[@as(usize, def_idx)];
            const merged_idx = l2m[entry.id.index()];
            const site = DefinitionSite{ unit: unit_idx, index: def_idx };
            const is_chosen = if (c := _.definitions.layouts.items[@as(usize, merged_idx)]) c.eql(site) else false;
            if (!is_chosen && !_.definitions.isOtherDefinition(merged_idx, site)) continue;

            const prog_id = programId(LayoutId, _.numbering.layouts.items, merged_idx);
            let layout = entry.value.unpack(_.allocator, &scratch)?;
            errdefer layout.deinit();
            forgetModuleWithoutRecord(&layout, ids.modules.items);
            if (layout.module != null && layout.place == null) layout.place = layout.position;
            if (is_chosen) {
                layout.remapIds(map);
                _.addFamily(merged_idx, &layout)?;
                output.layouts.append(OtherLayoutDef{ id: prog_id, layout: move layout })?;
            } else {
                layout.name = null;
                layout.remapIds(map);
                output.other_layout_definitions.append(OtherLayoutDef{ id: prog_id, layout: move layout })?;
            }
        }
        unit.layout_definitions.clearRetainingCapacity();
    }

    fn moveVariables(unit_idx: u32, unit: *MoveUnitView, output: *UnitOutput)! {
        const map = _.numbering.tables.items[@as(usize, unit.tables)].asMap();
        const l2m = _.merged_variables[@as(usize, unit.tables)].items;
        output.variables.ensureTotalCapacity(unit.variable_definitions.items.len)?;
        let def_idx: u32 = 0;
        while (@as(usize, def_idx) < unit.variable_definitions.items.len) : (def_idx += 1) {
            let entry = unit.variable_definitions.items[@as(usize, def_idx)];
            const merged_idx = l2m[entry.id.index()];
            const site = DefinitionSite{ unit: unit_idx, index: def_idx };
            const chosen = _.definitions.variables.items[@as(usize, merged_idx)] ?? continue;
            let matches = false;
            switch (chosen) {
                .Unit s => { matches = s.eql(site); },
                else => {},
            }
            if (!matches) continue;
            entry.value.remapIds(map);
            const prog_id = programId(VariableId, _.numbering.variables.items, merged_idx);
            output.variables.appendAssumeCapacity(IdValuePair(VariableId, Variable){ id: prog_id, value: entry.value });
        }
        unit.variable_definitions.clearRetainingCapacity();
    }

    fn moveRecordsWithoutKey(unit: *MoveUnitView, output: *UnitOutput)! {
        const ids = &_.numbering.tables.items[@as(usize, unit.tables)];
        const map = ids.asMap();

        for (entry of unit.eval_scopes.items) {
            let item = entry;
            item.value.remapIds(map);
            item.id = programIdOfRecord(EvalScopeId, ids.eval_scopes.items, item.id);
            output.eval_scopes.append(move item)?;
        }
        unit.eval_scopes.items.len = 0;

        for (entry of unit.data.items) {
            let item = entry;
            item.value.remapIds(map);
            item.id = programIdOfRecord(DataId, ids.data.items, item.id);
            output.data.append(move item)?;
        }
        unit.data.items.len = 0;

        for (entry of unit.expected_results.items) {
            let item = entry;
            item.value.remapIds(map);
            sortIds(LayoutId, item.value.layouts.items);
            item.id = programIdOfRecord(ExpectedResultId, ids.expected_results.items, item.id);
            output.expected_results.append(move item)?;
        }
        unit.expected_results.items.len = 0;

        for (entry of unit.declared_records.items) {
            let declared = entry;
            if (declared.module.index() >= map.modules.len) { declared.deinit(); continue; }
            let mod_id: ModuleId = undefined;
            if (m := map.modules[declared.module.index()]) { mod_id = m; } else { declared.deinit(); continue; }
            declared.module = mod_id;
            let has_every_name = true;
            for (*name of declared.names.items) {
                if (name.index() < map.property_keys.len) {
                    if (mapped := map.property_keys[name.index()]) { name.* = mapped; } else { has_every_name = false; break; }
                } else { has_every_name = false; break; }
            }
            if (has_every_name) {
                sortIds(PropertyKeyId, declared.names.items);
                output.declared_records.append(move declared)?;
            } else { declared.deinit(); }
        }
        unit.declared_records.items.len = 0;

        for (entry of unit.module_instances.items) {
            let inst = entry;
            inst.remapIds(map);
            output.module_instances.append(inst)?;
        }
        unit.module_instances.items.len = 0;

        for (entry of unit.module_links.items) {
            let link = entry;
            let is_in_program = link.target.index() < map.modules.len && map.modules[link.target.index()] != null;
            if (is_in_program) {
                for (m of link.path.items) {
                    if (m.index() >= map.modules.len || map.modules[m.index()] == null) { is_in_program = false; break; }
                }
            }
            if (is_in_program) {
                link.remapIds(map);
                output.module_links.append(move link)?;
            } else { link.deinit(); }
        }
        unit.module_links.items.len = 0;
    }

    fn moveUnit(unit_idx: u32, unit: *MoveUnitView): UnitOutput! {
        let output = UnitOutput.init(_.allocator);
        errdefer drop(output);
        _.moveFunctions(unit_idx, unit, &output)?;
        _.moveLayouts(unit_idx, unit, &output)?;
        _.moveVariables(unit_idx, unit, &output)?;
        _.moveRecordsWithoutKey(unit, &output)?;
        return move output;
    }

    fn addLayoutsWithoutDefinition(layouts: *RecordsById(Layout))! {
        let merged_idx: u32 = 0;
        while (@as(usize, merged_idx) < _.definitions.layouts.items.len) : (merged_idx += 1) {
            const slot = @as(usize, merged_idx);
            if (_.definitions.layouts.items[slot] == null) {
                if (prog_id := _.numbering.layouts.items[slot]) {
                    let record = defs.emptyLayout(_.allocator, _.layout_keys[slot].key);
                    errdefer record.deinit();
                    _.addFamily(merged_idx, &record)?;
                    layouts.insert(LayoutId, prog_id, move record);
                }
            }
        }
    }

    fn addVariablesWithoutUnit(variables: *RecordsById(Variable), synthetic_exports: []const IdValuePair(VariableId, Variable)) {
        let idx: usize = 0;
        while (idx < _.definitions.variables.items.len) : (idx += 1) {
            const def = _.definitions.variables.items[idx] ?? continue;
            const prog_id = _.numbering.variables.items[idx] ?? continue;
            switch (def) {
                .MockOfRuntimeModule mod_idx => {
                    variables.insert(VariableId, prog_id, defs.variableThatHoldsMock(moduleId(_.numbering, mod_idx)));
                },
                else => {},
            }
        }
        for (pair of synthetic_exports) variables.insert(VariableId, pair.id, pair.value);
    }
}

fn moduleId(num: *const Numbering, mod_idx: u32): ModuleId {
    return num.modules.items[@as(usize, mod_idx)] ?? @panic("every module of the table has a record");
}

struct SyntheticExportVariable {
    id: VariableId,
    module: ModuleId,
    name: Atom,
    is_known_member: bool,
    is_replaceable: bool,
    writer: ExportWriter,
}

pub fn RecordsById(comptime T: type): type {
    return struct {
        allocator: std.mem.Allocator,
        slots: std.array_list.Managed(T?),

        static fn new(allocator: std.mem.Allocator, count: usize): (@This())! {
            let slots = std.array_list.Managed(T?).init(allocator);
            errdefer slots.deinit();
            slots.resize(count)?;
            @memset(slots.items, null);
            return @This(){ allocator: allocator, slots: move slots };
        }

        fn insert(*_, comptime I: type, id: I, record: T) {
            const idx = id.index();
            if (_.slots.items[idx] != null) @panic("two records have one program id");
            _.slots.items[idx] = record;
        }

        fn intoRecords(*_): (std.array_list.Managed(T))! {
            let out = std.array_list.Managed(T).init(_.allocator);
            errdefer out.deinit();
            const count = _.slots.items.len;
            out.ensureTotalCapacity(count + count / 8)?;
            for (slot of _.slots.items) out.appendAssumeCapacity(slot ?? @panic("every program id has a record"));
            _.slots.items.len = 0;
            return move out;
        }

        ~init() { _.slots.deinit(); }
    };
}

fn joinRecords(comptime I: type, comptime T: type, allocator: std.mem.Allocator, lists: []const std.array_list.Managed(IdValuePair(I, T)), count: usize): (std.array_list.Managed(T))! {
    let records = std.array_list.Managed(T).init(allocator);
    errdefer records.deinit();
    records.ensureTotalCapacity(count)?;
    for (list of lists) {
        for (pair of list.items) {
            if (pair.id.index() != records.items.len) @panic("program ids follow the order of the units");
            records.appendAssumeCapacity(pair.value);
        }
    }
    if (records.items.len != count) @panic("every program id has a record");
    return move records;
}

pub fn makeSyntheticExportVariables(
    allocator: std.mem.Allocator,
    definitions: *const Definitions,
    num: *const Numbering,
    atoms: *const AtomInterner,
    strings: *StringTable,
): (std.array_list.Managed(IdValuePair(VariableId, Variable)))! {
    let exports = std.array_list.Managed(SyntheticExportVariable).init(allocator);
    defer exports.deinit();

    let idx: usize = 0;
    while (idx < definitions.variables.items.len) : (idx += 1) {
        const def = definitions.variables.items[idx] ?? continue;
        const var_id = num.variables.items[idx] ?? continue;
        switch (def) {
            .SyntheticExport se => {
                exports.append(SyntheticExportVariable{
                    id: var_id, module: moduleId(num, se.module), name: se.name,
                    is_known_member: se.is_known_member, is_replaceable: se.is_replaceable, writer: se.writer,
                })?;
            },
            else => {},
        }
    }

    const SortCtx = struct {
        fn lessThan(c: @This(), a: SyntheticExportVariable, b: SyntheticExportVariable): bool {
            * = c;
            return a.id.toWord() < b.id.toWord();
        }
    };
    std.mem.sort(SyntheticExportVariable, exports.items, SortCtx{}, SortCtx.lessThan);

    let out = std.array_list.Managed(IdValuePair(VariableId, Variable)).init(allocator);
    errdefer out.deinit();
    out.ensureTotalCapacity(exports.items.len)?;
    for (exp of exports.items) {
        const name_bytes = atoms.bytes(exp.name);
        const name_id = strings.intern(name_bytes)?;
        let variable = defs.syntheticExportVariable(name_id, exp.module, exp.writer, exp.is_known_member);
        variable.place = placeOfExportNamed(name_bytes);
        if (exp.is_replaceable) variable.flags.bits |= VariableFlags.IS_REPLACEABLE.bits;
        out.appendAssumeCapacity(IdValuePair(VariableId, Variable){ id: exp.id, value: variable });
    }
    return move out;
}

struct ModuleLinkKey { module: u32, link: u32 }

fn retainLinksWithRest(allocator: std.mem.Allocator, links: *std.array_list.Managed(ModuleLink))! {
    while (true) {
        let resolved = std.AutoHashMap(ModuleLinkKey, void).init(allocator);
        defer resolved.deinit();
        for (link of links.items) {
            if (link.path.items.len > 0) {
                const link_word: u32 = if (l := link.link) l.toWord() else ir_ids.ABSENT_WORD;
                resolved.put(ModuleLinkKey{ module: link.module.toWord(), link: link_word }, {})?;
            }
        }
        const before = links.items.len;
        let write: usize = 0;
        let read: usize = 0;
        while (read < links.items.len) : (read += 1) {
            const link = &links.items[read];
            let keep = true;
            if (rest := link.rest) {
                if (link.path.items.len == 0) {
                    keep = false;
                } else {
                    const last = link.path.items[link.path.items.len - 1];
                    keep = resolved.contains(ModuleLinkKey{ module: last.toWord(), link: rest.toWord() });
                }
            }
            if (keep) {
                if (write != read) links.items[write] = links.items[read];
                write += 1;
            } else { links.items[read].deinit(); }
        }
        links.items.len = write;
        if (links.items.len == before) return;
    }
}

fn declaredRecordOrder(a: *const DeclaredRecord, b: *const DeclaredRecord): std.math.Order {
    const m = a.module.order(b.module);
    if (m != .eq) return m;
    const p = std.math.order(a.position, b.position);
    if (p != .eq) return p;
    const pa = std.math.order(a.parameter, b.parameter);
    if (pa != .eq) return pa;
    const min_len = @min(a.names.items.len, b.names.items.len);
    let idx: usize = 0;
    while (idx < min_len) : (idx += 1) {
        const k = a.names.items[idx].order(b.names.items[idx]);
        if (k != .eq) return k;
    }
    return std.math.order(a.names.items.len, b.names.items.len);
}

pub fn moveRecords(
    allocator: std.mem.Allocator,
    units: []MoveUnitView,
    functions: *const MergedKeys(ProgramFunctionKey),
    layouts: *const MergedKeys(ProgramLayoutKey),
    variables: *const MergedKeys(ProgramVariableKey),
    definitions: *const Definitions,
    num: *const Numbering,
    synthetic_exports: []const IdValuePair(VariableId, Variable),
    in_parallel: InParallel,
    beside_runner: Beside,
): ProgramTables! {
    * = in_parallel;
    * = beside_runner;
    std.debug.assert(definitions.functions.items.len == num.functions.items.len);
    std.debug.assert(definitions.layouts.items.len == num.layouts.items.len);
    std.debug.assert(definitions.layouts.items.len == layouts.keys.items.len);
    std.debug.assert(definitions.variables.items.len == num.variables.items.len);

    const mover = RecordMover{
        allocator: allocator,
        merged_functions: functions.local_to_merged.items,
        merged_layouts: layouts.local_to_merged.items,
        merged_variables: variables.local_to_merged.items,
        layout_keys: layouts.keys.items,
        definitions: definitions,
        numbering: num,
    };

    let steps = StepClockStub.init(false);
    let function_lists = std.array_list.Managed(FunctionsOfUnit).init(allocator);
    errdefer { for (*f of function_lists.items) f.~init(); function_lists.deinit(); }
    let layouts_by_id = RecordsById(Layout).new(allocator, num.counts.layouts)?;
    defer drop(layouts_by_id);
    let other_layout_lists = std.array_list.Managed(std.array_list.Managed(OtherLayoutDef)).init(allocator);
    errdefer {
        for (*list of other_layout_lists.items) { for (*o of list.items) o.layout.deinit(); list.deinit(); }
        other_layout_lists.deinit();
    }
    let variables_by_id = RecordsById(Variable).new(allocator, num.counts.variables)?;
    defer drop(variables_by_id);

    let eval_scope_lists = std.array_list.Managed(std.array_list.Managed(IdValuePair(EvalScopeId, EvalScope))).init(allocator);
    defer { for (*l of eval_scope_lists.items) l.deinit(); eval_scope_lists.deinit(); }
    let data_lists = std.array_list.Managed(std.array_list.Managed(IdValuePair(DataId, Data))).init(allocator);
    defer { for (*l of data_lists.items) l.deinit(); data_lists.deinit(); }
    let expected_lists = std.array_list.Managed(std.array_list.Managed(IdValuePair(ExpectedResultId, ExpectedResult))).init(allocator);
    defer { for (*l of expected_lists.items) l.deinit(); expected_lists.deinit(); }
    let declared_records = std.array_list.Managed(DeclaredRecord).init(allocator);
    errdefer { for (*r of declared_records.items) r.deinit(); declared_records.deinit(); }
    let module_instances = std.array_list.Managed(ModuleInstance).init(allocator);
    errdefer module_instances.deinit();
    let module_links = std.array_list.Managed(ModuleLink).init(allocator);
    errdefer { for (*m of module_links.items) m.deinit(); module_links.deinit(); }

    let function_count: usize = 0;
    let unit_idx: u32 = 0;
    while (@as(usize, unit_idx) < units.len) : (unit_idx += 1) {
        const unit = &units[@as(usize, unit_idx)];
        let output = mover.moveUnit(unit_idx, unit)?;
        defer drop(output);

        if (first := output.first_function) std.debug.assert(first.index() == function_count);
        function_count += output.functions.items.len;
        let fns_copy = std.array_list.Managed(Function).init(allocator);
        errdefer fns_copy.deinit();
        fns_copy.appendSlice(output.functions.items)?;
        output.functions.items.len = 0;
        function_lists.append(FunctionsOfUnit{ tables: unit.tables, functions: move fns_copy })?;

        for (pair of output.layouts.items) layouts_by_id.insert(LayoutId, pair.id, pair.layout);
        output.layouts.items.len = 0;

        if (output.other_layout_definitions.items.len > 0) {
            let others_copy = std.array_list.Managed(OtherLayoutDef).init(allocator);
            errdefer others_copy.deinit();
            others_copy.appendSlice(output.other_layout_definitions.items)?;
            output.other_layout_definitions.items.len = 0;
            other_layout_lists.append(move others_copy)?;
        }

        for (pair of output.variables.items) variables_by_id.insert(VariableId, pair.id, pair.value);
        output.variables.items.len = 0;

        let es_copy = std.array_list.Managed(IdValuePair(EvalScopeId, EvalScope)).init(allocator);
        es_copy.appendSlice(output.eval_scopes.items)?;
        output.eval_scopes.items.len = 0;
        eval_scope_lists.append(move es_copy)?;

        let data_copy = std.array_list.Managed(IdValuePair(DataId, Data)).init(allocator);
        data_copy.appendSlice(output.data.items)?;
        output.data.items.len = 0;
        data_lists.append(move data_copy)?;

        let exp_copy = std.array_list.Managed(IdValuePair(ExpectedResultId, ExpectedResult)).init(allocator);
        exp_copy.appendSlice(output.expected_results.items)?;
        output.expected_results.items.len = 0;
        expected_lists.append(move exp_copy)?;

        declared_records.appendSlice(output.declared_records.items)?;
        output.declared_records.items.len = 0;
        module_instances.appendSlice(output.module_instances.items)?;
        output.module_instances.items.len = 0;
        module_links.appendSlice(output.module_links.items)?;
        output.module_links.items.len = 0;
    }
    std.debug.assert(function_count == num.counts.functions);
    steps.end("take records out of the units");

    mover.addLayoutsWithoutDefinition(&layouts_by_id)?;
    let layouts_out = layouts_by_id.intoRecords()?;
    errdefer { for (*l of layouts_out.items) l.deinit(); layouts_out.deinit(); }
    mover.addVariablesWithoutUnit(&variables_by_id, synthetic_exports);
    let variables_out = variables_by_id.intoRecords()?;
    errdefer variables_out.deinit();

    let eval_scopes_out = joinRecords(EvalScopeId, EvalScope, allocator, eval_scope_lists.items, num.counts.eval_scopes)?;
    errdefer eval_scopes_out.deinit();
    let data_out = joinRecords(DataId, Data, allocator, data_lists.items, num.counts.data)?;
    errdefer data_out.deinit();
    let expected_out = joinRecords(ExpectedResultId, ExpectedResult, allocator, expected_lists.items, num.counts.expected_results)?;
    errdefer expected_out.deinit();

    const DeclCtx = struct {
        fn lessThan(c: @This(), a: DeclaredRecord, b: DeclaredRecord): bool { * = c; return declaredRecordOrder(&a, &b) == .lt; }
    };
    std.mem.sort(DeclaredRecord, declared_records.items, DeclCtx{}, DeclCtx.lessThan);
    if (declared_records.items.len > 1) {
        let write: usize = 1;
        let read: usize = 1;
        while (read < declared_records.items.len) : (read += 1) {
            if (declaredRecordOrder(&declared_records.items[write - 1], &declared_records.items[read]) != .eq) {
                declared_records.items[write] = declared_records.items[read];
                write += 1;
            } else { declared_records.items[read].deinit(); }
        }
        declared_records.items.len = write;
    }

    const InstCtx = struct {
        fn lessThan(c: @This(), a: ModuleInstance, b: ModuleInstance): bool { * = c; return a.module.toWord() < b.module.toWord(); }
    };
    std.mem.sort(ModuleInstance, module_instances.items, InstCtx{}, InstCtx.lessThan);

    const LinkCtx = struct {
        fn lessThan(c: @This(), a: ModuleLink, b: ModuleLink): bool { * = c; return a.module.toWord() < b.module.toWord(); }
    };
    std.mem.sort(ModuleLink, module_links.items, LinkCtx{}, LinkCtx.lessThan);
    retainLinksWithRest(allocator, &module_links)?;

    return ProgramTables{
        functions: move function_lists, layouts: move layouts_out,
        other_layout_definitions: move other_layout_lists, variables: move variables_out,
        eval_scopes: move eval_scopes_out, data: move data_out, expected_results: move expected_out,
        declared_records: move declared_records, module_instances: move module_instances, module_links: move module_links,
    };
}

pub fn runMoveRecordsSelfTest(allocator: std.mem.Allocator)! {
    let layout = Layout.default(allocator);
    defer layout.deinit();
    layout.kind = .Record;
    layout.module = ModuleId.new(1);
    layout.position = 9;
    const mods: [2]ModuleId? = [ ModuleId.new(4), null ];
    forgetModuleWithoutRecord(&layout, mods[0..]);
    std.debug.assert(layout.module == null && layout.position == 0);

    let edges = SupertypeEdges.init(allocator);
    defer drop(edges);
    const starts: [3]u32 = [ 0, 3, 3 ];
    const supers: [3]u32 = [ 1, 2, 3 ];
    edges.starts.appendSlice(starts[0..])?;
    edges.supertypes.appendSlice(supers[0..])?;
    const lay_ids: [4]LayoutId? = [ null, LayoutId.new(7), null, LayoutId.new(2) ];
    let above = programIdsAbove(LayoutId, allocator, &edges, 0, lay_ids[0..])?;
    defer above.deinit();
    std.debug.assert(above.items.len == 2 && above.items[0].index() == 2 && above.items[1].index() == 7);

    let by_id = RecordsById(u8).new(allocator, 3)?;
    defer drop(by_id);
    by_id.insert(VariableId, VariableId.new(2), 'c');
    by_id.insert(VariableId, VariableId.new(0), 'a');
    by_id.insert(VariableId, VariableId.new(1), 'b');
    let recs = by_id.intoRecords()?;
    defer recs.deinit();
    std.debug.assert(recs.items[0] == 'a' && recs.items[1] == 'b' && recs.items[2] == 'c');
}
