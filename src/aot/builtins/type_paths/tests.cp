// Source: bun-v1.5.0 src/aot/builtins/type_paths/tests.rs | Eco: decouple

import tp from "../type_paths.cp";
import table from "../table.cp";

pub const BuiltinClass = tp.BuiltinClass;
pub const BuiltinClassIndex = tp.BuiltinClassIndex;
pub const BuiltinId = tp.BuiltinId;
pub const BuiltinTypeClass = tp.BuiltinTypeClass;
pub const BuiltinTypePath = tp.BuiltinTypePath;
pub const BuiltinValueIndex = tp.BuiltinValueIndex;
pub const BuiltinValuePath = tp.BuiltinValuePath;
pub const BuiltinValuePaths = tp.BuiltinValuePaths;
pub const Denotation = tp.Denotation;
pub const Platforms = tp.Platforms;
pub const RuntimeModule = table.RuntimeModule;

pub struct PathParts {
    module: ([]const u8)?,
    names: []const []const u8,
}

fn pathsOfClass(allocator: std.mem.Allocator, cls: BuiltinClass): std.array_list.Managed(BuiltinTypePath)! {
    const index = BuiltinClassIndex{ raw: cls.to_wire() };
    let all = tp.builtin_type_paths(allocator)?;
    defer all.deinit();
    let out = std.array_list.Managed(BuiltinTypePath).init(allocator);
    errdefer out.deinit();
    for (path of all.items) {
        if (path.cls.raw == index.raw) {
            out.append(path)?;
        }
    }
    return out;
}

fn findValuePath(paths: []const BuiltinValuePath, id: BuiltinId): PathParts? {
    const index = BuiltinValueIndex{ raw: id.to_wire() };
    for (path of paths) {
        if (path.value.raw == index.raw) {
            return PathParts{ module: path.module, names: path.names };
        }
    }
    return null;
}

fn hasValuePath(allocator: std.mem.Allocator, platform: Platforms, id: BuiltinId): bool! {
    let values = BuiltinValuePaths.collect(allocator, platform)?;
    let paths = values.paths(allocator)?;
    defer paths.deinit();
    return findValuePath(paths.items, id) != null;
}

fn slicesEqual(a: []const []const u8, b: []const []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (!std.mem.eql(u8, a[i], b[i])) return false;
    }
    return true;
}

pub fn testTypeNamesHavePaths(allocator: std.mem.Allocator)! {
    let paths = tp.builtin_type_paths(allocator)?;
    defer paths.deinit();
    let total: usize = 0;
    for (cls of BuiltinClass.ALL) {
        total += table.class_data(cls).type_names.len;
    }
    std.testing.expectEqual(total, paths.items.len)?;
    for (path of paths.items) {
        const tn = tp.type_name_of(BuiltinTypeClass{
            cls: path.cls,
            type_name: path.type_name,
        });
        std.testing.expect(tn != null)?;
        std.testing.expect(path.names.len > 0)?;
    }
}

pub fn testPathsFollowClassAndDeclarationOrder(allocator: std.mem.Allocator)! {
    let paths = tp.builtin_type_paths(allocator)?;
    defer paths.deinit();
    let i: usize = 1;
    while (i < paths.items.len) : (i += 1) {
        const left = paths.items[i - 1];
        const right = paths.items[i];
        const ordered = (left.cls.raw < right.cls.raw) ||
            (left.cls.raw == right.cls.raw && left.type_name < right.type_name);
        std.testing.expect(ordered)?;
    }
}

pub fn testMapAndView(allocator: std.mem.Allocator)! {
    let paths = pathsOfClass(allocator, .Map)?;
    defer paths.deinit();
    std.testing.expectEqual(@as(usize, 2), paths.items.len)?;
    std.testing.expect(paths.items[0].module == null)?;
    std.testing.expectEqualStrings("Map", paths.items[0].names[0])?;
    std.testing.expectEqual(Denotation.Exact, paths.items[0].denotation)?;
    std.testing.expect(paths.items[1].module == null)?;
    std.testing.expectEqualStrings("ReadonlyMap", paths.items[1].names[0])?;
    std.testing.expectEqual(Denotation.View, paths.items[1].denotation)?;
}

pub fn testNestedGlobalPathIsNotSplit(allocator: std.mem.Allocator)! {
    let paths = pathsOfClass(allocator, .Glob)?;
    defer paths.deinit();
    std.testing.expectEqual(@as(usize, 2), paths.items.len)?;
    const exp0: [2][]const u8 = [ "Bun", "Glob" ];
    const exp1: [2][]const u8 = [ "$Bindgen", "Glob" ];
    std.testing.expect(paths.items[0].module == null)?;
    std.testing.expect(slicesEqual(paths.items[0].names, exp0[0..]))?;
    std.testing.expect(paths.items[1].module == null)?;
    std.testing.expect(slicesEqual(paths.items[1].names, exp1[0..]))?;
}

pub fn testClassWithoutTestIsView(allocator: std.mem.Allocator)! {
    std.testing.expect(!table.class_data(.Function).has_instance_test)?;
    let fn_paths = pathsOfClass(allocator, .Function)?;
    defer fn_paths.deinit();
    std.testing.expect(fn_paths.items.len > 0)?;
    let all = tp.builtin_type_paths(allocator)?;
    defer all.deinit();
    for (path of all.items) {
        const cls = tp.builtin_class_of(path.cls).?;
        const data = table.class_data(cls);
        const is_view = data.type_names[@as(usize, path.type_name)].is_view;
        const expected: Denotation = if (data.has_instance_test && !is_view) .Exact else .View;
        std.testing.expectEqual(expected, path.denotation)?;
    }
}

pub fn testModulePathIsSplit(allocator: std.mem.Allocator)! {
    let all = tp.builtin_type_paths(allocator)?;
    defer all.deinit();
    for (path of all.items) {
        if (module_name := path.module) {
            std.testing.expect(table.module_by_specifier(module_name) != null)?;
        }
    }
}

pub fn testIndexesRoundTrip()! {
    for (cls of BuiltinClass.ALL) {
        std.testing.expectEqual(@as(BuiltinClass?, cls), tp.builtin_class_of(BuiltinClassIndex{ raw: cls.to_wire() }))?;
    }
    for (id of BuiltinId.ALL) {
        std.testing.expectEqual(@as(BuiltinId?, id), tp.builtin_value_of(BuiltinValueIndex{ raw: id.to_wire() }))?;
    }
    std.testing.expect(tp.builtin_class_of(BuiltinClassIndex{ raw: BuiltinClass.COUNT }) == null)?;
    std.testing.expect(tp.builtin_class_of(BuiltinClassIndex{ raw: std.math.maxInt(u32) }) == null)?;
    std.testing.expect(tp.builtin_value_of(BuiltinValueIndex{ raw: BuiltinId.COUNT }) == null)?;
    std.testing.expect(tp.builtin_value_of(BuiltinValueIndex{ raw: std.math.maxInt(u32) }) == null)?;
}

pub fn testTypeNameOutsideClassIsNone()! {
    const map_idx = BuiltinClassIndex{ raw: BuiltinClass.Map.to_wire() };
    const tn_count = @as(u32, @intCast(table.class_data(.Map).type_names.len));
    std.testing.expect(tp.type_name_of(BuiltinTypeClass{ cls: map_idx, type_name: 0 }) != null)?;
    std.testing.expect(tp.type_name_of(BuiltinTypeClass{ cls: map_idx, type_name: tn_count }) == null)?;
    std.testing.expect(tp.type_name_of(BuiltinTypeClass{ cls: BuiltinClassIndex{ raw: std.math.maxInt(u32) }, type_name: 0 }) == null)?;
}

pub fn testValuePaths(allocator: std.mem.Allocator)! {
    let values = BuiltinValuePaths.collect(allocator, Platforms.LINUX)?;
    let paths = values.paths(allocator)?;
    defer paths.deinit();
    const fetch_found = findValuePath(paths.items, .Fetch);
    std.testing.expect(fetch_found != null)?;
    std.testing.expectEqualStrings("fetch", fetch_found.?.names[0])?;
    const serve_found = findValuePath(paths.items, .BunServe);
    std.testing.expect(serve_found != null)?;
    std.testing.expectEqualStrings("Bun", serve_found.?.names[0])?;
    let i: usize = 1;
    while (i < paths.items.len) : (i += 1) {
        std.testing.expect(paths.items[i - 1].value.raw <= paths.items[i].value.raw)?;
    }
}

pub fn testExcludedValues(allocator: std.mem.Allocator)! {
    let values = BuiltinValuePaths.collect(allocator, Platforms.LINUX)?;
    let paths = values.paths(allocator)?;
    defer paths.deinit();
    const excluded: [9]BuiltinId = [
        .ArrayPrototypePush,
        .ArrayPrototype,
        .Math,
        .MathPI,
        .ModuleRequire,
        .ModuleRequireResolve,
        .ImportMetaResolve,
        .BunBundleFeature,
        .GlobalThis,
    ];
    for (id of excluded) {
        std.testing.expect(findValuePath(paths.items, id) == null)?;
    }
    for (path of paths.items) {
        const id = tp.builtin_value_of(path.value).?;
        const ent = table.entry(id);
        std.testing.expect(!table.is_symbol_name(ent.name))?;
        std.testing.expect(path.names.len > 0)?;
    }
}

pub fn testSymbolNamedValueHasNoPath(allocator: std.mem.Allocator)! {
    const accessor = BuiltinId.ArraySymbolSpecies;
    std.testing.expect(table.is_symbol_name(table.entry(accessor).name))?;
    std.testing.expect(!hasValuePath(allocator, Platforms.LINUX, accessor)?)?;
}

pub fn testValueOfOtherPlatformHasNoPath(allocator: std.mem.Allocator)! {
    std.testing.expect(hasValuePath(allocator, Platforms.LINUX, .ProcessGetuid)?)?;
    std.testing.expect(!hasValuePath(allocator, Platforms.WINDOWS, .ProcessGetuid)?)?;
    std.testing.expect(hasValuePath(allocator, Platforms.WINDOWS, .ProcessCwd)?)?;
}
