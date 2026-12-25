// Source: bun-v1.5.0 src/aot/ir/program.rs | Eco: standalone

import gen from "./generated.cp";
import property_keys from "./property_keys.cp";
import strings from "./strings.cp";
import types from "./types.cp";

pub const StringTable = strings.StringTable;
pub const PropertyKeyTable = property_keys.PropertyKeyTable;
pub const TypeTable = types.TypeTable;

pub struct Program {
    strings: StringTable,
    property_keys: PropertyKeyTable,
    types: TypeTable,
    type_sites: std.array_list.Managed(gen.TypeSite),
    expected_results: std.array_list.Managed(gen.ExpectedResult),
    layouts: std.array_list.Managed(gen.Layout),
    variables: std.array_list.Managed(gen.Variable),
    modules: std.array_list.Managed(gen.Module),
    module_failures: std.array_list.Managed(gen.ModuleFailure),
    ambiguous_exports: std.array_list.Managed(gen.AmbiguousExport),
    source_stamps: std.array_list.Managed(gen.SourceStamp),
    declared_records: std.array_list.Managed(gen.DeclaredRecord),
    module_instances: std.array_list.Managed(gen.ModuleInstance),
    module_links: std.array_list.Managed(gen.ModuleLink),
    eval_scopes: std.array_list.Managed(gen.EvalScope),
    functions: std.array_list.Managed(gen.Function),
    data: std.array_list.Managed(gen.Data),
    entries: std.array_list.Managed(gen.Entry),
    runtime_functions: std.array_list.Managed(gen.RuntimeFunctionEntry),
    web_assembly_modules: std.array_list.Managed(gen.WebAssemblyModule),
    replaceable_builtins: std.array_list.Managed(gen.ReplaceableBuiltin),
    opened_names: std.array_list.Managed(gen.OpenedName),
    builtins_used_at_start: std.array_list.Managed(gen.BuiltinUsedAtStart),

    ~init() {
        _.builtins_used_at_start.deinit(); _.opened_names.deinit(); _.replaceable_builtins.deinit();
        _.web_assembly_modules.deinit(); _.runtime_functions.deinit(); _.entries.deinit();
        _.data.deinit(); _.functions.deinit(); _.eval_scopes.deinit(); _.module_links.deinit();
        _.module_instances.deinit(); _.declared_records.deinit(); _.source_stamps.deinit();
        _.ambiguous_exports.deinit(); _.module_failures.deinit(); _.modules.deinit();
        _.variables.deinit(); _.layouts.deinit(); _.expected_results.deinit(); _.type_sites.deinit();
    }

    fn nameTables(*_): NameTables {
        return NameTables{ strings: &_.strings, property_keys: &_.property_keys, types: &_.types };
    }
}

pub struct NameTables {
    strings: *const StringTable,
    property_keys: *const PropertyKeyTable,
    types: *const TypeTable,
}
