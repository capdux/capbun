// Source: bun-v1.5.0 src/aot/link/state.rs | Eco: decouple

import builtins_id from "../builtins/id.cp";
import load_proj from "../load/project.cp";
import pkeys from "./program_keys.cp";

pub const BuiltinId = builtins_id.BuiltinId;
pub const ProgramFile = load_proj.ProgramFile;
pub const ProgramModule = pkeys.ProgramModule;
pub const Atom = pkeys.Atom;

pub struct DefinitionSite {
    unit: u32,
    index: u32,
    fn numberKey(): u64 { return (@as(u64, _.unit) << 32) | @as(u64, _.index); }
    fn order(other: DefinitionSite): std.math.Order { return std.math.order(_.numberKey(), other.numberKey()); }
    fn eql(other: DefinitionSite): bool { return _.unit == other.unit && _.index == other.index; }
}

pub enum ExportWriter: u8 { Loader = 0, Body = 1, Facade = 2, Capture = 3 }

pub struct SyntheticExportDef {
    module: u32,
    name: Atom,
    is_known_member: bool,
    is_replaceable: bool,
    writer: ExportWriter,
}

pub union(enum) VariableDefinition {
    Unit: DefinitionSite,
    SyntheticExport: SyntheticExportDef,
    MockOfRuntimeModule: u32,
}

pub struct SupertypeEdges {
    starts: std.array_list.Managed(u32),
    supertypes: std.array_list.Managed(u32),

    static fn init(allocator: std.mem.Allocator): SupertypeEdges {
        return SupertypeEdges{
            starts: std.array_list.Managed(u32).init(allocator),
            supertypes: std.array_list.Managed(u32).init(allocator),
        };
    }

    fn of(layout: u32): []const u32 {
        const start = @as(usize, layout);
        return _.supertypes.items[@as(usize, _.starts.items[start])..@as(usize, _.starts.items[start + 1])];
    }

    ~init() {
        _.starts.deinit();
        _.supertypes.deinit();
    }
}

pub struct RuntimeFunctionEntryStub { function: u32, role: u32 }
pub struct RuntimeFunctionRoot { function: u32, entry: RuntimeFunctionEntryStub, file: ProgramFile }
pub struct LayoutOtherDef { layout: u32, site: DefinitionSite }
pub struct BuiltinMemberEdge { function: u32, builtin: BuiltinId }
pub struct UnitPositionPair { unit: u32, position: u32 }

pub struct Definitions {
    functions: std.array_list.Managed(DefinitionSite?),
    layouts: std.array_list.Managed(DefinitionSite?),
    bases_of_layouts: std.array_list.Managed(u32?),
    other_layout_definitions: std.array_list.Managed(LayoutOtherDef),
    variables: std.array_list.Managed(VariableDefinition?),
    runtime_functions: std.array_list.Managed(RuntimeFunctionRoot),
    supertypes: SupertypeEdges,
    has_members_without_layout: std.array_list.Managed(bool),
    function_types: SupertypeEdges,
    builtin_members: std.array_list.Managed(BuiltinMemberEdge),

    fn otherDefinitionsOf(layout: u32): []const LayoutOtherDef {
        const others = _.other_layout_definitions.items;
        let start: usize = 0;
        while (start < others.len && others[start].layout < layout) : (start += 1) {}
        let end = start;
        while (end < others.len && others[end].layout <= layout) : (end += 1) {}
        return others[start..end];
    }

    fn isOtherDefinition(layout: u32, site: DefinitionSite): bool {
        const others = _.other_layout_definitions.items;
        let lo: usize = 0;
        let hi: usize = others.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const cmp_layout = std.math.order(others[mid].layout, layout);
            const ord = if (cmp_layout != .eq) cmp_layout else others[mid].site.order(site);
            if (ord == .lt) { lo = mid + 1; } else if (ord == .gt) { hi = mid; } else return true;
        }
        return false;
    }

    ~init() {
        _.functions.deinit();
        _.layouts.deinit();
        _.bases_of_layouts.deinit();
        _.other_layout_definitions.deinit();
        _.variables.deinit();
        _.runtime_functions.deinit();
        _.has_members_without_layout.deinit();
        _.builtin_members.deinit();
    }
}

pub struct ModuleTable {
    modules: std.array_list.Managed(ProgramModule),
    index_by_module: std.AutoHashMap(ProgramModule, u32),

    static fn init(allocator: std.mem.Allocator): ModuleTable {
        return ModuleTable{
            modules: std.array_list.Managed(ProgramModule).init(allocator),
            index_by_module: std.AutoHashMap(ProgramModule, u32).init(allocator),
        };
    }

    fn indexOf(module: ProgramModule): u32 {
        return _.index_by_module.get(module) ?? @panic("a module that module binding did not list");
    }

    ~init() {
        _.modules.deinit();
        _.index_by_module.deinit();
    }
}
