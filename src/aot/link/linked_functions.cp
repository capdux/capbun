// Source: bun-v1.5.0 src/aot/link/linked_functions.rs | Eco: decouple

import builtins_id from "../builtins/id.cp";
import ir_ids from "../ir/ids.cp";
import ir_parallel from "../ir/parallel.cp";
import ir_refs from "../ir/references.cp";

pub const BuiltinId = builtins_id.BuiltinId;
pub const FunctionId = ir_ids.FunctionId;
pub const ModuleId = ir_ids.ModuleId;
pub const StringId = ir_ids.StringId;
pub const TypeId = ir_ids.TypeId;
pub const VariableId = ir_ids.VariableId;
pub const InParallel = ir_parallel.InParallel;
pub const IdMap = ir_refs.IdMap;

pub enum FunctionKindTag: u8 {
    Plain = 0,
    Arrow = 1,
    Module = 2,
    CommonJsModule = 3,
}

pub const FUNCTION_SYNTAX_IS_WRAPPED_MODULE_BODY: u32 = 1 << 0;

pub struct TableIds {
    strings: std.array_list.Managed(StringId?),
    types: std.array_list.Managed(TypeId?),
    variables: std.array_list.Managed(VariableId?),
    modules: std.array_list.Managed(ModuleId?),

    static fn init(allocator: std.mem.Allocator): TableIds {
        return TableIds{
            strings: std.array_list.Managed(StringId?).init(allocator),
            types: std.array_list.Managed(TypeId?).init(allocator),
            variables: std.array_list.Managed(VariableId?).init(allocator),
            modules: std.array_list.Managed(ModuleId?).init(allocator),
        };
    }

    fn mapString(id: StringId): StringId {
        return _.strings.items[id.index()] ?? id;
    }

    fn mapModule(id: ModuleId): ModuleId {
        return _.modules.items[id.index()] ?? id;
    }

    fn mapVariable(id: VariableId): VariableId {
        return _.variables.items[id.index()] ?? id;
    }

    ~init() {
        _.strings.deinit();
        _.types.deinit();
        _.variables.deinit();
        _.modules.deinit();
    }
}

pub struct LinkedFunctionRecord {
    kind: FunctionKindTag = .Plain,
    syntax: u32 = 0,
    position: u32 = 0,
    name: StringId? = null,
    module: ModuleId = ModuleId.new(0),
    is_packed: bool = false,
    function_types: std.array_list.Managed(FunctionId),
    builtin_members: std.array_list.Managed(BuiltinId),
    referenced_variables: std.array_list.Managed(VariableId),

    static fn init(allocator: std.mem.Allocator): LinkedFunctionRecord {
        return LinkedFunctionRecord{
            function_types: std.array_list.Managed(FunctionId).init(allocator),
            builtin_members: std.array_list.Managed(BuiltinId).init(allocator),
            referenced_variables: std.array_list.Managed(VariableId).init(allocator),
        };
    }

    fn unpackBody(*_) {
        _.is_packed = false;
    }

    fn remapIds(*_, ids: *const TableIds) {
        if (name := _.name) {
            _.name = ids.mapString(name);
        }
        _.module = ids.mapModule(_.module);
        for (*v of _.referenced_variables.items) {
            v.* = ids.mapVariable(v.*);
        }
    }

    fn cloneRecord(allocator: std.mem.Allocator): LinkedFunctionRecord! {
        let copy = LinkedFunctionRecord.init(allocator);
        errdefer copy.~init();
        copy.kind = _.kind;
        copy.syntax = _.syntax;
        copy.position = _.position;
        copy.name = _.name;
        copy.module = _.module;
        copy.is_packed = _.is_packed;
        copy.function_types.appendSlice(_.function_types.items)?;
        copy.builtin_members.appendSlice(_.builtin_members.items)?;
        copy.referenced_variables.appendSlice(_.referenced_variables.items)?;
        return move copy;
    }

    ~init() {
        _.function_types.deinit();
        _.builtin_members.deinit();
        _.referenced_variables.deinit();
    }
}

pub struct FunctionsOfUnit {
    tables: u32,
    functions: std.array_list.Managed(LinkedFunctionRecord),

    static fn init(allocator: std.mem.Allocator, tables_idx: u32): FunctionsOfUnit {
        return FunctionsOfUnit{
            tables: tables_idx,
            functions: std.array_list.Managed(LinkedFunctionRecord).init(allocator),
        };
    }

    ~init() {
        for (*f of _.functions.items) f.~init();
        _.functions.deinit();
    }
}

fn idsOf(tables: []const TableIds, list: *const FunctionsOfUnit): (*const TableIds)? {
    const idx = @as(usize, list.tables);
    if (idx >= tables.len) return null;
    return &tables[idx];
}

fn remapToProgramIds(function: *LinkedFunctionRecord, ids: *const TableIds) {
    const saved_types = function.function_types;
    const saved_builtins = function.builtin_members;
    const alloc = function.function_types.allocator;
    function.function_types = std.array_list.Managed(FunctionId).init(alloc);
    function.builtin_members = std.array_list.Managed(BuiltinId).init(alloc);
    function.remapIds(ids);
    function.function_types.deinit();
    function.builtin_members.deinit();
    function.function_types = saved_types;
    function.builtin_members = saved_builtins;
}

struct RemapUnitCtx {
    tables: []const TableIds,
}

fn remapUnitFunctions(ctx: RemapUnitCtx, list: *FunctionsOfUnit) {
    const ids_opt = idsOf(ctx.tables, list);
    for (*func of list.functions.items) {
        func.unpackBody();
        if (ids := ids_opt) {
            remapToProgramIds(func, ids);
        }
    }
}

pub struct LinkedFunctions {
    allocator: std.mem.Allocator,
    tables: std.array_list.Managed(TableIds),
    lists: std.array_list.Managed(FunctionsOfUnit),

    static fn initEmpty(allocator: std.mem.Allocator): LinkedFunctions {
        return LinkedFunctions{
            allocator: allocator,
            tables: std.array_list.Managed(TableIds).init(allocator),
            lists: std.array_list.Managed(FunctionsOfUnit).init(allocator),
        };
    }

    static fn new(
        allocator: std.mem.Allocator,
        move tables: std.array_list.Managed(TableIds),
        move lists: std.array_list.Managed(FunctionsOfUnit),
    ): LinkedFunctions {
        for (*list of lists.items) {
            std.debug.assert(idsOf(tables.items, list) != null);
        }
        return LinkedFunctions{
            allocator: allocator,
            tables: move tables,
            lists: move lists,
        };
    }

    static fn ofProgramFunctions(
        allocator: std.mem.Allocator,
        move functions: std.array_list.Managed(LinkedFunctionRecord),
    ): LinkedFunctions! {
        let lists = std.array_list.Managed(FunctionsOfUnit).init(allocator);
        errdefer {
            for (*l of lists.items) l.~init();
            lists.deinit();
        }
        lists.append(FunctionsOfUnit{ tables: 0, functions: move functions })?;
        return LinkedFunctions{
            allocator: allocator,
            tables: std.array_list.Managed(TableIds).init(allocator),
            lists: move lists,
        };
    }

    fn functionCount(): usize {
        let total: usize = 0;
        for (list of _.lists.items) {
            total += list.functions.items.len;
        }
        return total;
    }

    /// The functions that hold the top-level code of a file, or of a module inside a bundle, in ascending order.
    fn moduleBodies(allocator: std.mem.Allocator): (std.array_list.Managed(FunctionId))! {
        let bodies = std.array_list.Managed(FunctionId).init(allocator);
        errdefer bodies.deinit();
        let index: usize = 0;
        for (list of _.lists.items) {
            for (func of list.functions.items) {
                const is_mod = func.kind == .Module
                    || func.kind == .CommonJsModule
                    || (func.syntax & FUNCTION_SYNTAX_IS_WRAPPED_MODULE_BODY) != 0;
                if (is_mod) {
                    bodies.append(FunctionId.new(index))?;
                }
                index += 1;
            }
        }
        return move bodies;
    }

    fn getTables(): []const TableIds {
        return _.tables.items;
    }

    fn takeLists(*_): std.array_list.Managed(FunctionsOfUnit) {
        const taken = _.lists;
        _.lists = std.array_list.Managed(FunctionsOfUnit).init(_.allocator);
        return move taken;
    }

    fn intoProgramFunctions(move _, in_parallel: InParallel): (std.array_list.Managed(LinkedFunctionRecord))! {
        let out = std.array_list.Managed(LinkedFunctionRecord).init(_.allocator);
        errdefer {
            for (*f of out.items) f.~init();
            out.deinit();
        }
        out.ensureTotalCapacity(_.functionCount())?;

        ir_parallel.forEachMut(
            FunctionsOfUnit,
            _.lists.items,
            in_parallel,
            RemapUnitCtx{ tables: _.tables.items },
            remapUnitFunctions,
        );
        for (*list of _.lists.items) {
            for (*func of list.functions.items) {
                out.appendAssumeCapacity(move func.*);
            }
            list.functions.items.len = 0;
        }
        for (*l of _.lists.items) l.~init();
        _.lists.deinit();
        for (*t of _.tables.items) t.~init();
        _.tables.deinit();
        return move out;
    }

    ~init() {
        for (*l of _.lists.items) l.~init();
        _.lists.deinit();
        for (*t of _.tables.items) t.~init();
        _.tables.deinit();
    }
}
