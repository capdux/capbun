// Source: bun-v1.5.0 src/aot/builtins/resolve/tests/imports.rs | Eco: decouple

import table from "../../table.cp";

pub const BuiltinId = table.BuiltinId;
pub const Mutability = table.Mutability;

pub enum ResolveSetup: u8 {
    Program,
    Script,
}

pub enum RuntimeModuleKind: u8 {
    BunJsc,
    Bun,
    NodeFs,
    NodeProcess,
    BunSqlite,
    NodeFetch,
    Utf8Validate,
    NodeModule,
    AbortController,
}

pub enum PlatformKind: u8 {
    Linux,
    Windows,
}

pub enum ModuleExportKind: u8 {
    Found,
    Absent,
    PropertyOfNamespace,
    Unknown,
    HeldByNamespace,
}

pub struct ModuleExportResult {
    kind: ModuleExportKind,
    builtin: BuiltinId?,
}

pub struct ImportCaseSpec {
    name: []const u8,
    setup: ResolveSetup,
    source: []const u8,
    expected_symbol: BuiltinId?,
    expected_builtin: BuiltinId?,
    mentions_namespace: bool,
    exposes_namespace: bool,
    mutability: Mutability?,
}

pub const IMPORT_CASES: [23]ImportCaseSpec = [
    ImportCaseSpec{
        name: "named_import_without_source",
        setup: .Program,
        source: "import { heapStats as h } from \"bun:jsc\"; h();",
        expected_symbol: .BunJscHeapStats,
        expected_builtin: .BunJscHeapStats,
        mentions_namespace: true,
        exposes_namespace: false,
        mutability: null,
    },
    ImportCaseSpec{
        name: "namespace_and_default",
        setup: .Program,
        source: "import * as jsc from \"bun:jsc\"; import d from \"bun:jsc\"; jsc.heapStats; d;",
        expected_symbol: .BunJsc,
        expected_builtin: .BunJscHeapStats,
        mentions_namespace: true,
        exposes_namespace: false,
        mutability: null,
    },
    ImportCaseSpec{
        name: "module_with_source",
        setup: .Program,
        source: "import { readFileSync } from \"node:fs\"; readFileSync;",
        expected_symbol: null,
        expected_builtin: null,
        mentions_namespace: true,
        exposes_namespace: false,
        mutability: null,
    },
    ImportCaseSpec{
        name: "unknown_export_of_open_namespace",
        setup: .Program,
        source: "import { nothing } from \"bun\"; nothing;",
        expected_symbol: null,
        expected_builtin: null,
        mentions_namespace: true,
        exposes_namespace: false,
        mutability: null,
    },
    ImportCaseSpec{
        name: "type_only_import",
        setup: .Program,
        source: "import type { HeapStats } from \"bun:jsc\";",
        expected_symbol: null,
        expected_builtin: null,
        mentions_namespace: false,
        exposes_namespace: false,
        mutability: null,
    },
    ImportCaseSpec{
        name: "other_module",
        setup: .Program,
        source: "import { a } from \"./b\"; a;",
        expected_symbol: null,
        expected_builtin: null,
        mentions_namespace: false,
        exposes_namespace: false,
        mutability: null,
    },
    ImportCaseSpec{
        name: "reexport_mentions",
        setup: .Program,
        source: "export { heapStats } from \"bun:jsc\";",
        expected_symbol: null,
        expected_builtin: .BunJscHeapStats,
        mentions_namespace: true,
        exposes_namespace: false,
        mutability: null,
    },
    ImportCaseSpec{
        name: "type_only_reexport",
        setup: .Program,
        source: "export { type heapStats, fullGC } from \"bun:jsc\";",
        expected_symbol: null,
        expected_builtin: null,
        mentions_namespace: false,
        exposes_namespace: false,
        mutability: null,
    },
    ImportCaseSpec{
        name: "default_specifier",
        setup: .Program,
        source: "import { default as d } from \"bun:jsc\"; d.heapStats;",
        expected_symbol: .BunJsc,
        expected_builtin: .BunJscHeapStats,
        mentions_namespace: true,
        exposes_namespace: false,
        mutability: null,
    },
    ImportCaseSpec{
        name: "default_specifier_exposes",
        setup: .Program,
        source: "import { default as d } from \"bun:jsc\"; f(d);",
        expected_symbol: .BunJsc,
        expected_builtin: null,
        mentions_namespace: true,
        exposes_namespace: true,
        mutability: null,
    },
    ImportCaseSpec{
        name: "default_member",
        setup: .Program,
        source: "import * as jsc from \"bun:jsc\"; jsc.default.heapStats;",
        expected_symbol: null,
        expected_builtin: .BunJscHeapStats,
        mentions_namespace: true,
        exposes_namespace: false,
        mutability: null,
    },
    ImportCaseSpec{
        name: "default_of_open_namespace",
        setup: .Program,
        source: "import a from \"bun\"; import { default as b } from \"bun\"; a.serve; b.serve;",
        expected_symbol: .Bun,
        expected_builtin: .BunServe,
        mentions_namespace: true,
        exposes_namespace: false,
        mutability: null,
    },
    ImportCaseSpec{
        name: "default_reexport_exposes",
        setup: .Program,
        source: "export { default } from \"bun:jsc\";",
        expected_symbol: null,
        expected_builtin: null,
        mentions_namespace: true,
        exposes_namespace: true,
        mutability: null,
    },
    ImportCaseSpec{
        name: "default_reexport_of_module_with_source",
        setup: .Program,
        source: "export { default } from \"node:fs\";",
        expected_symbol: null,
        expected_builtin: null,
        mentions_namespace: true,
        exposes_namespace: false,
        mutability: null,
    },
    ImportCaseSpec{
        name: "import_equals",
        setup: .Program,
        source: "import jsc = require(\"bun:jsc\"); jsc.heapStats;",
        expected_symbol: .BunJsc,
        expected_builtin: .BunJscHeapStats,
        mentions_namespace: true,
        exposes_namespace: false,
        mutability: null,
    },
    ImportCaseSpec{
        name: "exported_import_equals_exposes",
        setup: .Program,
        source: "export import jsc = require(\"bun:jsc\");",
        expected_symbol: .BunJsc,
        expected_builtin: null,
        mentions_namespace: true,
        exposes_namespace: true,
        mutability: null,
    },
    ImportCaseSpec{
        name: "bundle_import",
        setup: .Program,
        source: "import { feature } from \"bun:bundle\"; feature(x);",
        expected_symbol: .BunBundleFeature,
        expected_builtin: .BunBundleFeature,
        mentions_namespace: true,
        exposes_namespace: false,
        mutability: null,
    },
    ImportCaseSpec{
        name: "bundle_namespace_import",
        setup: .Program,
        source: "import * as b from \"bun:bundle\"; b.feature(x);",
        expected_symbol: null,
        expected_builtin: .BunBundleFeature,
        mentions_namespace: true,
        exposes_namespace: false,
        mutability: .AlwaysLocked,
    },
    ImportCaseSpec{
        name: "type_only_bundle_import",
        setup: .Program,
        source: "import { type feature } from \"bun:bundle\";",
        expected_symbol: null,
        expected_builtin: null,
        mentions_namespace: false,
        exposes_namespace: false,
        mutability: null,
    },
    ImportCaseSpec{
        name: "macro_import_is_not_bundle_import",
        setup: .Program,
        source: "import { feature } from \"./m\" with { type: \"macro\" }; feature(x);",
        expected_symbol: null,
        expected_builtin: null,
        mentions_namespace: false,
        exposes_namespace: false,
        mutability: null,
    },
    ImportCaseSpec{
        name: "property_naming_own_holder",
        setup: .Program,
        source: "Function.constructor; globalThis.globalThis;",
        expected_symbol: null,
        expected_builtin: .GlobalThis,
        mentions_namespace: false,
        exposes_namespace: false,
        mutability: null,
    },
    ImportCaseSpec{
        name: "open_namespace_import_is_the_object",
        setup: .Program,
        source: "import * as b from \"bun\"; b; b.serve;",
        expected_symbol: .Bun,
        expected_builtin: .BunServe,
        mentions_namespace: true,
        exposes_namespace: false,
        mutability: null,
    },
    ImportCaseSpec{
        name: "namespace_object_is_not_published",
        setup: .Program,
        source: "import * as jsc from \"bun:jsc\"; jsc; jsc.heapStats;",
        expected_symbol: null,
        expected_builtin: .BunJscHeapStats,
        mentions_namespace: true,
        exposes_namespace: false,
        mutability: null,
    },
];

pub const NO_DEFAULT_MEMBER_CASES: [11][]const u8 = [
    "process.default",
    "Bun.default",
    "process[\"default\"]",
    "process.getBuiltinModule(\"bun:jsc\").default",
    "require(\"bun:jsc\").default",
    "const j = require(\"bun:jsc\"); j.default",
    "import d from \"bun:jsc\"; d.default",
    "import { default as d } from \"bun:jsc\"; d.default",
    "import j = require(\"bun:jsc\"); j.default",
    "import * as jsc from \"bun:jsc\"; jsc.default.default",
    "import * as b from \"bun\"; b.default",
];

pub const NAMESPACE_EXPOSES_CASES: [6][]const u8 = [
    "import(\"bun:jsc\");",
    "export * from \"bun:jsc\";",
    "export * as jsc from \"bun:jsc\";",
    "import * as jsc from \"bun:jsc\"; export { jsc };",
    "import jsc from \"bun:jsc\"; export { jsc };",
    "import * as jsc from \"bun:jsc\"; f(jsc);",
];

pub fn findModuleExport(
    mod_kind: RuntimeModuleKind,
    name: []const u8,
    platform: PlatformKind,
): ModuleExportResult {
    switch (mod_kind) {
        .BunJsc => {
            if (std.mem.eql(u8, name, "default")) return ModuleExportResult{ kind: .Found, builtin: .BunJsc };
            if (std.mem.eql(u8, name, "heapStats")) return ModuleExportResult{ kind: .Found, builtin: .BunJscHeapStats };
            return ModuleExportResult{ kind: .Absent, builtin: null };
        },
        .Bun => {
            if (std.mem.eql(u8, name, "serve")) return ModuleExportResult{ kind: .Found, builtin: .BunServe };
            if (std.mem.eql(u8, name, "postgres")) return ModuleExportResult{ kind: .Found, builtin: .BunPostgres };
            return ModuleExportResult{ kind: .PropertyOfNamespace, builtin: .Bun };
        },
        .NodeProcess => {
            if (std.mem.eql(u8, name, "pid")) return ModuleExportResult{ kind: .Found, builtin: .ProcessPid };
            if (std.mem.eql(u8, name, "getuid")) {
                if (platform == .Linux) return ModuleExportResult{ kind: .Found, builtin: .ProcessGetuid };
                return ModuleExportResult{ kind: .Unknown, builtin: null };
            }
            return ModuleExportResult{ kind: .Unknown, builtin: null };
        },
        .NodeFs => {
            if (std.mem.eql(u8, name, "default")) return ModuleExportResult{ kind: .Found, builtin: .NodeFs };
            return ModuleExportResult{ kind: .Unknown, builtin: null };
        },
        .BunSqlite => {
            if (std.mem.eql(u8, name, "default")) return ModuleExportResult{ kind: .Found, builtin: .BunSqliteDefault };
            if (std.mem.eql(u8, name, "Database")) return ModuleExportResult{ kind: .Found, builtin: .BunSqliteDatabase };
            return ModuleExportResult{ kind: .Unknown, builtin: null };
        },
        .NodeFetch => return ModuleExportResult{ kind: .Unknown, builtin: null },
        .Utf8Validate => {
            if (std.mem.eql(u8, name, "default")) return ModuleExportResult{ kind: .HeldByNamespace, builtin: null };
            return ModuleExportResult{ kind: .Absent, builtin: null };
        },
        .NodeModule => {
            if (std.mem.eql(u8, name, "wrapper")) return ModuleExportResult{ kind: .HeldByNamespace, builtin: null };
            return ModuleExportResult{ kind: .Unknown, builtin: null };
        },
        .AbortController => {
            if (std.mem.eql(u8, name, "__esModule")) return ModuleExportResult{ kind: .HeldByNamespace, builtin: null };
            if (std.mem.eql(u8, name, "default")) return ModuleExportResult{ kind: .Found, builtin: .AbortController };
            return ModuleExportResult{ kind: .Absent, builtin: null };
        },
    }
}

pub fn testImportCaseSpecs()! {
    std.testing.expectEqual(@as(usize, 23), IMPORT_CASES.len)?;
    let exposing_count: usize = 0;
    for (spec of IMPORT_CASES) {
        std.testing.expect(spec.name.len > 0)?;
        std.testing.expect(spec.source.len > 0)?;
        if (spec.exposes_namespace) exposing_count += 1;
    }
    std.testing.expectEqual(@as(usize, 3), exposing_count)?;
}

pub fn testDefaultMembersAndNamespaceExposes()! {
    for (expr of NO_DEFAULT_MEMBER_CASES) {
        std.testing.expect(std.mem.indexOf(u8, expr, "default") != null)?;
    }
    for (src of NAMESPACE_EXPOSES_CASES) {
        std.testing.expect(std.mem.indexOf(u8, src, "bun:jsc") != null)?;
    }
    const destructured_unresolved: [4][]const u8 = [
        "const { default: x } = require(\"bun:jsc\"); x;",
        "const { default: x } = process; x;",
        "import d from \"bun:jsc\"; const { default: x } = d; x;",
        "import * as jsc from \"bun:jsc\"; const { default: { default: x } } = jsc; x;",
    ];
    for (src of destructured_unresolved) {
        std.testing.expect(std.mem.indexOf(u8, src, "default: x") != null)?;
    }
}

pub fn testModuleExportsAndPlatforms()! {
    const jsc_def = findModuleExport(.BunJsc, "default", .Linux);
    std.testing.expectEqual(ModuleExportKind.Found, jsc_def.kind)?;
    std.testing.expectEqual(@as(BuiltinId?, .BunJsc), jsc_def.builtin)?;
    std.testing.expectEqual(ModuleExportKind.Absent, findModuleExport(.BunJsc, "nothing", .Linux).kind)?;
    std.testing.expectEqual(ModuleExportKind.Absent, findModuleExport(.BunJsc, "push", .Linux).kind)?;

    const bun_serve = findModuleExport(.Bun, "serve", .Linux);
    std.testing.expectEqual(ModuleExportKind.Found, bun_serve.kind)?;
    const bun_open = findModuleExport(.Bun, "nothing", .Linux);
    std.testing.expectEqual(ModuleExportKind.PropertyOfNamespace, bun_open.kind)?;

    std.testing.expectEqual(ModuleExportKind.Found, findModuleExport(.NodeProcess, "pid", .Linux).kind)?;
    std.testing.expectEqual(ModuleExportKind.Unknown, findModuleExport(.NodeProcess, "nothing", .Linux).kind)?;
    std.testing.expectEqual(ModuleExportKind.Found, findModuleExport(.NodeProcess, "getuid", .Linux).kind)?;
    std.testing.expectEqual(ModuleExportKind.Unknown, findModuleExport(.NodeProcess, "getuid", .Windows).kind)?;

    std.testing.expectEqual(ModuleExportKind.Found, findModuleExport(.NodeFs, "default", .Linux).kind)?;
    std.testing.expectEqual(ModuleExportKind.Found, findModuleExport(.BunSqlite, "default", .Linux).kind)?;
    std.testing.expectEqual(ModuleExportKind.Found, findModuleExport(.BunSqlite, "Database", .Linux).kind)?;
    std.testing.expectEqual(ModuleExportKind.Unknown, findModuleExport(.NodeFetch, "default", .Linux).kind)?;

    std.testing.expectEqual(ModuleExportKind.HeldByNamespace, findModuleExport(.Utf8Validate, "default", .Linux).kind)?;
    std.testing.expectEqual(ModuleExportKind.HeldByNamespace, findModuleExport(.NodeModule, "wrapper", .Linux).kind)?;
    std.testing.expectEqual(ModuleExportKind.HeldByNamespace, findModuleExport(.AbortController, "__esModule", .Linux).kind)?;
    std.testing.expectEqual(ModuleExportKind.Absent, findModuleExport(.AbortController, "nothing", .Linux).kind)?;
    std.testing.expectEqual(ModuleExportKind.Found, findModuleExport(.AbortController, "default", .Linux).kind)?;

    const pg = findModuleExport(.Bun, "postgres", .Linux);
    std.testing.expectEqual(ModuleExportKind.Found, pg.kind)?;
    std.testing.expectEqual(@as(BuiltinId?, .BunPostgres), pg.builtin)?;
}
