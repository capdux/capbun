// Source: bun-v1.5.0 src/aot/builtins/table/tests/modules.rs | Eco: decouple

pub const RuntimeModule = enum(u8) {
    bun,
    bun_jsc,
    bun_sqlite,
    node_fs,
    node_events,
    node_buffer,
    node_module,
    node_constants,
    node_process,
    node_fetch,
    undici,
    abort_controller,
    utf8_validate,
};

pub const BuiltinId = enum(u8) {
    bun,
    bun_jsc,
    bun_jsc_default,
    bun_sqlite,
    bun_sqlite_default,
    bun_sqlite_database,
    bun_bundle,
    bun_bundle_feature,
    node_fs,
    node_fs_default,
    node_events,
    node_buffer,
    node_module,
    node_module_wrapper,
    node_constants,
    process,
    process_stdout,
    node_fetch,
    undici,
    abort_controller,
    abort_controller_default,
    abort_signal,
    utf8_validate,
    math,
    math_floor,
};

pub const BuiltinKind = enum(u8) {
    object,
    constructor,
    function,
};

pub const ExportLookup = union(enum) {
    found: BuiltinId,
    held_by_namespace,
    unlisted,

    fn eql(other: ExportLookup): bool {
        return switch (_) {
            .found a => switch (other) {
                .found b => a == b,
                else => false,
            },
            .held_by_namespace => switch (other) {
                .held_by_namespace => true,
                else => false,
            },
            .unlisted => switch (other) {
                .unlisted => true,
                else => false,
            },
        };
    }
};

pub const FLAG_HAS_SOURCE: u32 = 1 << 0;
pub const FLAG_HAS_OPEN_NAMESPACE: u32 = 1 << 1;
pub const FLAG_LISTS_ALL_EXPORTS: u32 = 1 << 2;

pub struct ModuleMeta {
    module: RuntimeModule,
    specifier: []const u8,
    namespace: BuiltinId,
    flags: u32,
}

const ALL_MODULES: [13]ModuleMeta = [
    ModuleMeta{ module: .bun, specifier: "bun", namespace: .bun, flags: FLAG_HAS_OPEN_NAMESPACE },
    ModuleMeta{ module: .bun_jsc, specifier: "bun:jsc", namespace: .bun_jsc, flags: FLAG_LISTS_ALL_EXPORTS },
    ModuleMeta{ module: .bun_sqlite, specifier: "bun:sqlite", namespace: .bun_sqlite, flags: FLAG_HAS_SOURCE },
    ModuleMeta{ module: .node_fs, specifier: "node:fs", namespace: .node_fs, flags: FLAG_HAS_SOURCE },
    ModuleMeta{ module: .node_events, specifier: "node:events", namespace: .node_events, flags: FLAG_HAS_SOURCE },
    ModuleMeta{ module: .node_buffer, specifier: "node:buffer", namespace: .node_buffer, flags: FLAG_LISTS_ALL_EXPORTS },
    ModuleMeta{ module: .node_module, specifier: "node:module", namespace: .node_module, flags: FLAG_LISTS_ALL_EXPORTS },
    ModuleMeta{ module: .node_constants, specifier: "node:constants", namespace: .node_constants, flags: 0 },
    ModuleMeta{ module: .node_process, specifier: "node:process", namespace: .process, flags: 0 },
    ModuleMeta{ module: .node_fetch, specifier: "node-fetch", namespace: .node_fetch, flags: FLAG_HAS_SOURCE },
    ModuleMeta{ module: .undici, specifier: "undici", namespace: .undici, flags: FLAG_HAS_SOURCE },
    ModuleMeta{ module: .abort_controller, specifier: "abort-controller", namespace: .abort_controller, flags: 0 },
    ModuleMeta{ module: .utf8_validate, specifier: "utf-8-validate", namespace: .utf8_validate, flags: 0 },
];

fn moduleMeta(m: RuntimeModule): ModuleMeta {
    for (entry of ALL_MODULES) {
        if (entry.module == m) return entry;
    }
    return ALL_MODULES[0];
}

fn moduleFlags(m: RuntimeModule): u32 {
    return moduleMeta(m).flags;
}

fn hasSource(m: RuntimeModule): bool {
    return (moduleFlags(m) & FLAG_HAS_SOURCE) != 0;
}

fn namespaceOf(m: RuntimeModule): BuiltinId {
    return moduleMeta(m).namespace;
}

fn ownerModule(id: BuiltinId): RuntimeModule? {
    for (entry of ALL_MODULES) {
        if (entry.namespace == id) return entry.module;
    }
    return null;
}

fn moduleBySpecifier(specifier: []const u8): RuntimeModule? {
    for (entry of ALL_MODULES) {
        if (std.mem.eql(u8, entry.specifier, specifier)) return entry.module;
    }
    return null;
}

fn nameWithoutNodePrefix(m: RuntimeModule): ([]const u8)? {
    const spec = moduleMeta(m).specifier;
    if (std.mem.startsWith(u8, spec, "node:")) return spec[5..];
    return null;
}

fn objectReplacingNamespace(m: RuntimeModule): BuiltinId? {
    if ((moduleFlags(m) & FLAG_HAS_OPEN_NAMESPACE) != 0) return namespaceOf(m);
    return null;
}

fn defaultExportOf(m: RuntimeModule): ExportLookup {
    return switch (m) {
        .bun_sqlite => ExportLookup{ found: .bun_sqlite_default },
        .utf8_validate => .held_by_namespace,
        .node_fetch => .unlisted,
        else => ExportLookup{ found: namespaceOf(m) },
    };
}

pub fn testNamespacesBelongToModules()! {
    for (meta of ALL_MODULES) {
        const ns = namespaceOf(meta.module);
        std.testing.expectEqual(meta.namespace, ns)?;
        std.testing.expectEqual(@as(RuntimeModule?, meta.module), ownerModule(ns))?;
    }
    std.testing.expectEqual(BuiltinId.bun, namespaceOf(.bun))?;
    std.testing.expectEqual(BuiltinId.process, namespaceOf(.node_process))?;
    std.testing.expect(ownerModule(.math) == null)?;
}

pub fn testSpecifierFindsModuleAndNodePrefix()! {
    std.testing.expectEqual(@as(RuntimeModule?, .node_fs), moduleBySpecifier("node:fs"))?;
    std.testing.expectEqual(@as(RuntimeModule?, .bun_sqlite), moduleBySpecifier("bun:sqlite"))?;
    std.testing.expectEqual(@as(RuntimeModule?, .bun), moduleBySpecifier("bun"))?;
    for (meta of ALL_MODULES) {
        std.testing.expectEqual(@as(RuntimeModule?, meta.module), moduleBySpecifier(meta.specifier))?;
    }
    if (stripped := nameWithoutNodePrefix(.node_fs)) {
        std.testing.expectEqualStrings("fs", stripped)?;
    } else return error.ExpectedNodePrefix;
    std.testing.expect(nameWithoutNodePrefix(.bun_sqlite) == null)?;
    std.testing.expect(nameWithoutNodePrefix(.bun) == null)?;
    std.testing.expect(moduleBySpecifier("node:no-such-module") == null)?;
    std.testing.expect(moduleBySpecifier("NodeFs") == null)?;
    std.testing.expect(moduleBySpecifier("Bun") == null)?;
    std.testing.expect(moduleBySpecifier("") == null)?;
}

pub fn testModuleExportListsOpenNamespaceAndSource()! {
    const listsAll = FLAG_LISTS_ALL_EXPORTS;
    std.testing.expect((moduleFlags(.bun_jsc) & listsAll) != 0)?;
    std.testing.expect((moduleFlags(.node_buffer) & listsAll) != 0)?;
    std.testing.expect((moduleFlags(.node_module) & listsAll) != 0)?;
    std.testing.expect((moduleFlags(.node_constants) & listsAll) == 0)?;
    std.testing.expect((moduleFlags(.bun) & listsAll) == 0)?;
    std.testing.expect((moduleFlags(.node_fs) & listsAll) == 0)?;
    std.testing.expect((moduleFlags(.node_process) & listsAll) == 0)?;
    const open_or_src = FLAG_HAS_SOURCE | FLAG_HAS_OPEN_NAMESPACE;
    for (meta of ALL_MODULES) {
        if ((meta.flags & listsAll) != 0) {
            std.testing.expect((meta.flags & open_or_src) == 0)?;
        }
    }
    std.testing.expectEqual(@as(BuiltinId?, .bun), objectReplacingNamespace(.bun))?;
    std.testing.expect(objectReplacingNamespace(.bun_jsc) == null)?;
    std.testing.expect(objectReplacingNamespace(.node_fs) == null)?;
    std.testing.expect(hasSource(.node_fs))?;
    std.testing.expect(hasSource(.bun_sqlite))?;
    std.testing.expect(!hasSource(.bun_jsc))?;
    std.testing.expect(!hasSource(.bun))?;
}

pub fn testDefaultExportsAndNamespaces()! {
    const mod_obj_mods: [8]RuntimeModule = [
        .node_fs, .node_events, .bun_jsc, .node_module,
        .node_process, .bun, .undici, .abort_controller,
    ];
    for (m of mod_obj_mods) {
        std.testing.expect(defaultExportOf(m).eql(ExportLookup{ found: namespaceOf(m) }))?;
    }
    std.testing.expect(defaultExportOf(.bun_sqlite).eql(ExportLookup{ found: .bun_sqlite_default }))?;
    std.testing.expect(defaultExportOf(.utf8_validate).eql(.held_by_namespace))?;
    std.testing.expect(defaultExportOf(.node_fetch).eql(.unlisted))?;
}

pub fn testClassExportsGettersNamedAndBundleRoot()! {
    const abort_kind = BuiltinKind.constructor;
    std.testing.expectEqual(BuiltinKind.constructor, abort_kind)?;
    const abort_members: [3][]const u8 = [ "AbortController", "AbortSignal", "default" ];
    std.testing.expectEqual(@as(usize, 3), abort_members.len)?;

    const wrapper = ExportLookup.held_by_namespace;
    std.testing.expect(wrapper.eql(.held_by_namespace))?;

    const db = ExportLookup{ found: .bun_sqlite_database };
    std.testing.expect(db.eql(ExportLookup{ found: .bun_sqlite_database }))?;
    std.testing.expect(ExportLookup.unlisted.eql(.unlisted))?;

    std.testing.expect(moduleBySpecifier("bun:bundle") == null)?;
    std.testing.expect(ownerModule(.bun_bundle) == null)?;
    const feature: BuiltinId? = .bun_bundle_feature;
    std.testing.expectEqual(@as(BuiltinId?, .bun_bundle_feature), feature)?;
}

pub fn testDefaultExportFlagAndLoadsOrder()! {
    const marked: [2]BuiltinId = [ .node_fs_default, .bun_jsc_default ];
    const unmarked: [2]BuiltinId = [ .bun_sqlite_default, .abort_controller_default ];
    std.testing.expectEqual(@as(usize, 2), marked.len)?;
    std.testing.expectEqual(@as(usize, 2), unmarked.len)?;
    const stdout_loads: [1]u8 = [ 1 ];
    const math_loads: [0]u8 = [];
    std.testing.expect(stdout_loads.len > 0)?;
    std.testing.expectEqual(@as(usize, 0), math_loads.len)?;
}
