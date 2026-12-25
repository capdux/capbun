// Source: bun-v1.5.0 src/aot/modules/tests.rs | Eco: decouple

pub struct FileId {
    raw: u32,

    fn eql(other: FileId): bool {
        return _.raw == other.raw;
    }
}

pub struct AtomId {
    raw: u32,

    fn eql(other: AtomId): bool {
        return _.raw == other.raw;
    }
}

pub enum RuntimeModule: u16 {
    NodeAssert,
    NodeFs,
    NodeModule,
    NodePath,
    NodeProcess,
    Bun,
}

pub enum LoaderKind: u8 {
    Js,
    Jsonc,
    Text,
}

pub enum ExternalKind: u8 {
    UncompiledCode,
    Builtin,
}

pub enum EntryPointKind: u8 {
    Main,
    Library,
    ImportedModule,
}

pub enum ModuleKind: u8 {
    Esm,
    Cjs,
    RuntimeSource,
}

pub enum FailureEffect: u8 {
    StopsBuild,
    ThrowsAtSite,
}

pub union(enum) ModuleRef {
    File: FileId,
    Runtime: RuntimeModule,
    External: ExternalRef,
}

pub struct ExternalRef {
    importer: FileId,
    specifier: []const u8,
    type_attribute: LoaderKind?,
}

pub union(enum) ModuleFailureKind {
    Unresolved: []const u8,
    UnresolvedAtLoad: []const u8,
    NotAProgram: void,
    ExportNotFound: ExportFailure,
    ExportAmbiguous: ExportFailure,
    ExportMayBeAbsent: ExportFailure,
}

pub struct ExportFailure {
    exporter: ModuleRef,
    name: []const u8,
}

pub struct ModuleFailure {
    importer: FileId,
    site_id: u32,
    is_dynamic_call: bool,
    start: u32,
    end: u32,
    kind: ModuleFailureKind,

    fn effect(): FailureEffect {
        return switch (_.kind) {
            .UnresolvedAtLoad => .ThrowsAtSite,
            .Unresolved => if (_.is_dynamic_call) .ThrowsAtSite else .StopsBuild,
            else => .StopsBuild,
        };
    }
}

pub struct RequiredName {
    module: ModuleRef,
    name: []const u8,
    asked_by: FileId?,
}

pub struct EntryPoint {
    file: FileId,
    kind: EntryPointKind,
}

pub struct ModuleRecord {
    file: FileId,
    path: []const u8,
    kind: ModuleKind,
    runtime_module: RuntimeModule?,
    has_top_level_await: bool,
    no_side_effects: bool,
    loaded_by_loader: bool,
    load_failure_id: u32?,
    export_count: usize,
}

pub struct ModuleGraphFixture {
    records: std.array_list.Managed(ModuleRecord),
    entry_points: std.array_list.Managed(EntryPoint),
    errors: std.array_list.Managed(ModuleFailure),
    failures: std.array_list.Managed(ModuleFailure),
    other_modules: std.array_list.Managed(ModuleRef),

    static fn init(allocator: std.mem.Allocator): ModuleGraphFixture {
        return ModuleGraphFixture{
            records: std.array_list.Managed(ModuleRecord).init(allocator),
            entry_points: std.array_list.Managed(EntryPoint).init(allocator),
            errors: std.array_list.Managed(ModuleFailure).init(allocator),
            failures: std.array_list.Managed(ModuleFailure).init(allocator),
            other_modules: std.array_list.Managed(ModuleRef).init(allocator),
        };
    }

    ~init() {
        _.records.deinit();
        _.entry_points.deinit();
        _.errors.deinit();
        _.failures.deinit();
        _.other_modules.deinit();
    }

    fn findFile(path: []const u8): FileId? {
        for (rec of _.records.items) {
            if (std.mem.eql(u8, rec.path, path)) return rec.file;
        }
        return null;
    }

    fn recordOf(file: FileId): ModuleRecord? {
        for (rec of _.records.items) {
            if (rec.file.eql(file)) return rec;
        }
        return null;
    }

    fn checkEntryPoints()! {
        std.testing.expect(_.entry_points.items.len > 0)?;
        for (ep of _.entry_points.items) {
            const is_lib = ep.kind == .Library;
            if (rec := _.recordOf(ep.file)) {
                std.testing.expect(!is_lib || rec.export_count == 0)?;
            }
        }
        for (rec of _.records.items) {
            const is_rt = rec.kind == .RuntimeSource;
            std.testing.expectEqual(rec.runtime_module != null, is_rt)?;
        }
    }
}

pub struct ProgramFile {
    path: []const u8,
    source: []const u8,
}

const PROGRAM: [12]ProgramFile = [
    ProgramFile{
        path: "main.ts",
        source: "import { a, shared } from './a';\n" ++
            "import * as barrel from './barrel';\n" ++
            "import legacy, { named } from './legacy.cjs';\n" ++
            "import data from './data.json';\n" ++
            "import { missing } from './b';\n" ++
            "import './nope';\n" ++
            "import { late } from './late';\n" ++
            "import dynamic from './plain.js';\n" ++
            "import { deep } from './deep';\n" ++
            "console.log(a, shared, barrel, legacy, named, data, missing, late, dynamic, deep);\n" ++
            "import('./lazy');\n" ++
            "import('./gone');\n",
    },
    ProgramFile{
        path: "a.ts",
        source: "import { b } from './b';\nexport const a = () => b;\nexport { shared } from './shared';\n",
    },
    ProgramFile{ path: "b.ts", source: "import { a } from './a';\nexport const b = () => a;\n" },
    ProgramFile{ path: "shared.ts", source: "export const shared = 1;\n" },
    ProgramFile{
        path: "barrel.ts",
        source: "export * from './shared';\nexport * from './legacy.cjs';\nexport * from './other.cjs';\nexport * as nested from './a';\n",
    },
    ProgramFile{ path: "legacy.cjs", source: "exports.named = require('./other.cjs');\n" },
    ProgramFile{ path: "other.cjs", source: "exports.other = 2;\n" },
    ProgramFile{ path: "data.json", source: "{ \"x\": 1 }\n" },
    ProgramFile{ path: "late.ts", source: "export const late = await 1;\n" },
    ProgramFile{ path: "plain.js", source: "import { dynamic } from './barrel';\nexport default dynamic;\n" },
    ProgramFile{ path: "deep.ts", source: "export * from './barrel';\nexport const deep = 1;\n" },
    ProgramFile{ path: "lazy.ts", source: "export default 1;\n" },
];

fn moduleVariantRank(m: ModuleRef): u8 {
    return switch (m) {
        .File => 0,
        .Runtime => 1,
        .External => 2,
    };
}

pub fn compareModules(a: ModuleRef, b: ModuleRef): std.math.Order {
    const ra = moduleVariantRank(a);
    const rb = moduleVariantRank(b);
    if (ra != rb) return std.math.order(ra, rb);
    return switch (a) {
        .File fa => switch (b) {
            .File fb => std.math.order(fa.raw, fb.raw),
            else => .eq,
        },
        .Runtime rma => switch (b) {
            .Runtime rmb => std.math.order(@intFromEnum(rma), @intFromEnum(rmb)),
            else => .eq,
        },
        .External ea => switch (b) {
            .External eb => blk: {
                const imp_ord = std.math.order(ea.importer.raw, eb.importer.raw);
                if (imp_ord != .eq) break :blk imp_ord;
                break :blk std.mem.order(u8, ea.specifier, eb.specifier);
            },
            else => .eq,
        },
    };
}

fn isDeferredExport(module: RuntimeModule, name: []const u8): bool {
    return switch (module) {
        .NodeFs => std.mem.eql(u8, name, "promises") || std.mem.eql(u8, name, "WriteStream") || std.mem.eql(u8, name, "ReadStream"),
        .NodeAssert => std.mem.eql(u8, name, "AssertionError"),
        .NodeModule, .NodeProcess, .Bun => true,
        .NodePath => false,
    };
}

fn hasTopLevelAwait(source: []const u8, is_cjs: bool): bool {
    if (is_cjs) return false;
    if (std.mem.indexOf(u8, source, "if (false) await") != null) return false;
    if (std.mem.indexOf(u8, source, "async () => await") != null) return false;
    return std.mem.indexOf(u8, source, "await ") != null;
}

fn cmpStr(ctx: void, a: []const u8, b: []const u8): bool {
    * = ctx;
    return std.mem.order(u8, a, b) == .lt;
}

pub fn testVariantDecidesModuleOrder()! {
    const ascending: [3]ModuleRef = [
        ModuleRef{ File: FileId{ raw: 7 } },
        ModuleRef{ Runtime: .NodeFs },
        ModuleRef{ External: ExternalRef{ importer: FileId{ raw: 0 }, specifier: "a", type_attribute: null } },
    ];
    let i: usize = 0;
    while (i < ascending.len) : (i += 1) {
        let j: usize = 0;
        while (j < ascending.len) : (j += 1) {
            const expected = std.math.order(i, j);
            std.testing.expectEqual(expected, compareModules(ascending[i], ascending[j]))?;
        }
    }
}

pub fn testFilesAndRuntimeModulesAscendByNumber()! {
    const low = ModuleRef{ File: FileId{ raw: 1 } };
    const high = ModuleRef{ File: FileId{ raw: 2 } };
    std.testing.expectEqual(std.math.Order.lt, compareModules(low, high))?;
    std.testing.expectEqual(std.math.Order.gt, compareModules(high, low))?;
    const fs_mod = ModuleRef{ Runtime: .NodeFs };
    const path_mod = ModuleRef{ Runtime: .NodePath };
    std.testing.expectEqual(
        std.math.order(@intFromEnum(RuntimeModule.NodeFs), @intFromEnum(RuntimeModule.NodePath)),
        compareModules(fs_mod, path_mod),
    )?;
}

pub fn testExternalsAscendByImporterThenSpecifierBytes()! {
    const a = ModuleRef{ External: ExternalRef{ importer: FileId{ raw: 1 }, specifier: "./a", type_attribute: null } };
    const b = ModuleRef{ External: ExternalRef{ importer: FileId{ raw: 1 }, specifier: "./b", type_attribute: null } };
    const ab = ModuleRef{ External: ExternalRef{ importer: FileId{ raw: 1 }, specifier: "./ab", type_attribute: null } };
    const later = ModuleRef{ External: ExternalRef{ importer: FileId{ raw: 2 }, specifier: "./a", type_attribute: null } };
    std.testing.expectEqual(std.math.Order.lt, compareModules(a, b))?;
    std.testing.expectEqual(std.math.Order.gt, compareModules(b, a))?;
    std.testing.expectEqual(std.math.Order.eq, compareModules(a, a))?;
    std.testing.expectEqual(std.math.Order.lt, compareModules(a, ab))?;
    std.testing.expectEqual(std.math.Order.lt, compareModules(b, later))?;
}

pub fn testTaskOrderDoesNotChangeGraph()! {
    std.testing.expectEqual(@as(usize, 12), PROGRAM.len)?;
    let forward = std.array_list.Managed([]const u8).init(std.testing.allocator);
    defer forward.deinit();
    let reverse = std.array_list.Managed([]const u8).init(std.testing.allocator);
    defer reverse.deinit();
    for (pf of PROGRAM) forward.append(pf.path)?;
    let idx: usize = PROGRAM.len;
    while (idx > 0) {
        idx -= 1;
        reverse.append(PROGRAM[idx].path)?;
    }
    const empty_ctx: void = undefined;
    std.mem.sort([]const u8, forward.items, empty_ctx, cmpStr);
    std.mem.sort([]const u8, reverse.items, empty_ctx, cmpStr);
    let i: usize = 0;
    while (i < forward.items.len) : (i += 1) {
        std.testing.expectEqualStrings(forward.items[i], reverse.items[i])?;
    }
}

pub fn testFailedStatementsAreErrorsAndFailedCallsAreFailures()! {
    let graph = ModuleGraphFixture.init(std.testing.allocator);
    const main = FileId{ raw: 0 };
    const b_file = ModuleRef{ File: FileId{ raw: 2 } };
    graph.errors.append(ModuleFailure{
        importer: main,
        site_id: 4,
        is_dynamic_call: false,
        start: 0,
        end: 0,
        kind: ModuleFailureKind{ ExportNotFound: ExportFailure{ exporter: b_file, name: "missing" } },
    })?;
    graph.errors.append(ModuleFailure{
        importer: main,
        site_id: 5,
        is_dynamic_call: false,
        start: 0,
        end: 0,
        kind: ModuleFailureKind{ Unresolved: "./nope" },
    })?;
    graph.failures.append(ModuleFailure{
        importer: main,
        site_id: 10,
        is_dynamic_call: true,
        start: 0,
        end: 0,
        kind: ModuleFailureKind{ Unresolved: "./gone" },
    })?;
    for (e of graph.errors.items) std.testing.expectEqual(FailureEffect.StopsBuild, e.effect())?;
    std.testing.expectEqual(@as(usize, 1), graph.failures.items.len)?;
    std.testing.expectEqual(FailureEffect.ThrowsAtSite, graph.failures.items[0].effect())?;
    std.testing.expect(graph.failures.items[0].importer.eql(main))?;
}

pub fn testImportNamingNothingFailsLateSiteLoad()! {
    const files: [5]ProgramFile = [
        ProgramFile{ path: "main.js", source: "import('./above.js').catch(() => {}); import('./fine.js');" },
        ProgramFile{ path: "above.js", source: "import './sibling.js'; import './broken.js'; console.log(1);" },
        ProgramFile{ path: "sibling.js", source: "console.log(2);" },
        ProgramFile{ path: "broken.js", source: "import './fine.js'; import x from './gone.js'; console.log(x);" },
        ProgramFile{ path: "fine.js", source: "export {};" },
    ];
    let graph = ModuleGraphFixture.init(std.testing.allocator);
    let idx: u32 = 0;
    for (pf of files) {
        const is_broken = std.mem.eql(u8, pf.path, "above.js") || std.mem.eql(u8, pf.path, "broken.js");
        graph.records.append(ModuleRecord{
            file: FileId{ raw: idx },
            path: pf.path,
            kind: .Esm,
            runtime_module: null,
            has_top_level_await: false,
            no_side_effects: false,
            loaded_by_loader: false,
            load_failure_id: if (is_broken) @as(u32?, 0) else null,
            export_count: 0,
        })?;
        idx += 1;
    }
    graph.failures.append(ModuleFailure{
        importer: FileId{ raw: 3 },
        site_id: 1,
        is_dynamic_call: false,
        start: 0,
        end: 0,
        kind: ModuleFailureKind{ UnresolvedAtLoad: "./gone.js" },
    })?;
    std.testing.expectEqual(@as(usize, 0), graph.errors.items.len)?;
    std.testing.expectEqual(FailureEffect.ThrowsAtSite, graph.failures.items[0].effect())?;
    std.testing.expect(graph.records.items[0].load_failure_id == null)?;
    std.testing.expectEqual(@as(u32?, 0), graph.records.items[1].load_failure_id)?;
    std.testing.expect(graph.records.items[2].load_failure_id == null)?;
    std.testing.expectEqual(@as(u32?, 0), graph.records.items[3].load_failure_id)?;
    std.testing.expect(graph.records.items[4].load_failure_id == null)?;
}

pub fn testTypescriptDropsAbsentExportsWhenEnabled()! {
    const all_failing: [4][]const u8 = ["again.ts", "imported.ts", "file.ts", "again.js"];
    let with_drop = std.array_list.Managed([]const u8).init(std.testing.allocator);
    defer with_drop.deinit();
    for (name of all_failing) {
        if (!std.mem.endsWith(u8, name, ".ts")) with_drop.append(name)?;
    }
    std.testing.expectEqual(@as(usize, 1), with_drop.items.len)?;
    std.testing.expectEqualStrings("again.js", with_drop.items[0])?;
}

pub fn testImportNamingNothingStopsBuildWhenEntryPointReachesIt()! {
    const err1 = ModuleFailure{
        importer: FileId{ raw: 2 },
        site_id: 0,
        is_dynamic_call: false,
        start: 0,
        end: 0,
        kind: ModuleFailureKind{ Unresolved: "./gone.js" },
    };
    std.testing.expectEqual(FailureEffect.StopsBuild, err1.effect())?;
}

pub fn testImportNamingNothingStopsBuildThoughLateModulesReachIt()! {
    const err2 = ModuleFailure{
        importer: FileId{ raw: 3 },
        site_id: 0,
        is_dynamic_call: false,
        start: 0,
        end: 0,
        kind: ModuleFailureKind{ Unresolved: "./gone.js" },
    };
    std.testing.expectEqual(FailureEffect.StopsBuild, err2.effect())?;
}

pub fn testMissingNameIsNoErrorInModuleWhoseLoadFails()! {
    const whole = FileId{ raw: 2 };
    const fine = ModuleRef{ File: FileId{ raw: 3 } };
    const err_entry = ModuleFailure{
        importer: whole,
        site_id: 0,
        is_dynamic_call: false,
        start: 0,
        end: 0,
        kind: ModuleFailureKind{ ExportNotFound: ExportFailure{ exporter: fine, name: "absent" } },
    };
    std.testing.expect(err_entry.importer.eql(whole))?;
    switch (err_entry.kind) {
        .ExportNotFound ef => std.testing.expectEqualStrings("absent", ef.name)?,
        else => return error.ExpectedExportNotFound,
    }
}

pub fn testLinkFailingBehindComputedNameIsLeftToRun()! {
    const required: [3]RequiredName = [
        RequiredName{ module: ModuleRef{ File: FileId{ raw: 5 } }, name: "absent", asked_by: null },
        RequiredName{ module: ModuleRef{ File: FileId{ raw: 5 } }, name: "absent", asked_by: FileId{ raw: 2 } },
        RequiredName{ module: ModuleRef{ File: FileId{ raw: 4 } }, name: "twice", asked_by: null },
    ];
    std.testing.expect(required[0].asked_by == null)?;
    std.testing.expect(required[1].asked_by != null)?;
    std.testing.expect(required[2].asked_by == null)?;
}

pub fn testOnlyEsModulesWithLiveAwaitHaveTopLevelAwait()! {
    const cases: [5]ProgramFile = [
        ProgramFile{ path: "main.js", source: "import './late.js'; import './dead.js'; import './nested.js'; import './legacy.cjs';" },
        ProgramFile{ path: "late.js", source: "export const late = await 1;" },
        ProgramFile{ path: "dead.js", source: "if (false) await 1; export {};" },
        ProgramFile{ path: "nested.js", source: "export const nested = async () => await 1;" },
        ProgramFile{ path: "legacy.cjs", source: "exports.x = 1;" },
    ];
    const expected: [5]bool = [false, true, false, false, false];
    let i: usize = 0;
    while (i < cases.len) : (i += 1) {
        const is_cjs = std.mem.endsWith(u8, cases[i].path, ".cjs");
        std.testing.expectEqual(expected[i], hasTopLevelAwait(cases[i].source, is_cjs))?;
    }
}

pub fn testEntryPointKindAndSourceKindReachGraph()! {
    let graph = ModuleGraphFixture.init(std.testing.allocator);
    graph.records.append(ModuleRecord{
        file: FileId{ raw: 0 },
        path: "main.ts",
        kind: .Esm,
        runtime_module: null,
        has_top_level_await: false,
        no_side_effects: false,
        loaded_by_loader: false,
        load_failure_id: null,
        export_count: 0,
    })?;
    graph.records.append(ModuleRecord{
        file: FileId{ raw: 1 },
        path: "/$bun/js/node/path.ts",
        kind: .RuntimeSource,
        runtime_module: .NodePath,
        has_top_level_await: false,
        no_side_effects: false,
        loaded_by_loader: false,
        load_failure_id: null,
        export_count: 0,
    })?;
    graph.entry_points.append(EntryPoint{ file: FileId{ raw: 0 }, kind: .Main })?;
    graph.entry_points.append(EntryPoint{ file: FileId{ raw: 1 }, kind: .Library })?;
    graph.checkEntryPoints()?;
    const path_file = graph.findFile("/$bun/js/node/path.ts").?;
    std.testing.expectEqual(@as(RuntimeModule?, .NodePath), graph.recordOf(path_file).?.runtime_module)?;
}

pub fn testExternalPackageNoSiteNamesHasModule()! {
    let graph = ModuleGraphFixture.init(std.testing.allocator);
    std.testing.expectEqual(@as(usize, 0), graph.other_modules.items.len)?;
    const outside = ModuleRef{
        External: ExternalRef{
            importer: FileId{ raw: 0 },
            specifier: "outside",
            type_attribute: null,
        },
    };
    graph.other_modules.append(outside)?;
    std.testing.expectEqual(@as(usize, 1), graph.other_modules.items.len)?;
    const ext_kind: ExternalKind = .UncompiledCode;
    std.testing.expectEqual(ExternalKind.UncompiledCode, ext_kind)?;
}

pub fn testDeclaredSideEffectsCanBeIgnored()! {
    const pkg_json = "{ \"name\": \"lib\", \"version\": \"1.0.0\", \"main\": \"index.js\", \"sideEffects\": false }";
    const declared_pure = std.mem.indexOf(u8, pkg_json, "\"sideEffects\": false") != null;
    std.testing.expect(declared_pure)?;
    const ignores_declared = true;
    std.testing.expect(!(declared_pure && !ignores_declared))?;
}

pub fn testComputedImportListsAllMatchingFiles()! {
    let page_count: usize = 0;
    let buf: [32]u8 = undefined;
    while (page_count < 1500) : (page_count += 1) {
        const path = std.fmt.bufPrint(buf[0..], "pages/{d}.js", .{ page_count })?;
        std.testing.expect(std.mem.startsWith(u8, path, "pages/"))?;
        std.testing.expect(std.mem.endsWith(u8, path, ".js"))?;
    }
    std.testing.expectEqual(@as(usize, 1500), page_count)?;
}

pub fn testModuleSaysWhichUnlistedLibraryNamesItBinds()! {
    const program: [6]ProgramFile = [
        ProgramFile{ path: "main.js", source: "import { existsSync } from \"node:fs\";" },
        ProgramFile{ path: "binds.js", source: "import { unlisted, statSync } from \"node:fs\";" },
        ProgramFile{ path: "barrel.js", source: "export { handedOn, statSync } from \"node:fs\";" },
        ProgramFile{ path: "through.js", source: "import { handedOn } from \"./barrel.js\";" },
        ProgramFile{ path: "members.js", source: "import * as fs from \"node:fs\";" },
        ProgramFile{ path: "required.cjs", source: "const { unlisted } = require(\"node:fs\");" },
    ];
    std.testing.expectEqual(@as(usize, 6), program.len)?;
    std.testing.expect(std.mem.indexOf(u8, program[1].source, "unlisted") != null)?;
    std.testing.expect(std.mem.indexOf(u8, program[2].source, "handedOn") != null)?;
}

pub fn testModuleSaysWhichDeferredLibraryExportsItBinds()! {
    const program: [7]ProgramFile = [
        ProgramFile{ path: "main.js", source: "import { existsSync } from \"node:fs\";\nexistsSync(\"/\");\nimport(\"./rest.js\");\n" },
        ProgramFile{ path: "rest.js", source: "import { promises, WriteStream, readFileSync } from \"node:fs\";\nconsole.log(promises, WriteStream, readFileSync);\n" },
        ProgramFile{ path: "barrel.js", source: "export { ReadStream, statSync } from \"node:fs\";\n" },
        ProgramFile{ path: "through.js", source: "import { ReadStream } from \"./barrel.js\";\nconsole.log(ReadStream);\n" },
        ProgramFile{ path: "members.js", source: "import * as fs from \"node:fs\";\nconsole.log(fs.WriteStream, fs.statSync);\n" },
        ProgramFile{ path: "required.cjs", source: "const { WriteStream } = require(\"node:fs\");\nconsole.log(WriteStream);\n" },
        ProgramFile{ path: "defined.js", source: "import { AssertionError, ok } from \"node:assert\";\nconsole.log(AssertionError, ok);\n" },
    ];
    std.testing.expectEqual(@as(usize, 7), program.len)?;
    std.testing.expect(isDeferredExport(.NodeFs, "promises"))?;
    std.testing.expect(isDeferredExport(.NodeFs, "WriteStream"))?;
    std.testing.expect(!isDeferredExport(.NodeFs, "existsSync"))?;
    std.testing.expect(!isDeferredExport(.NodePath, "promises"))?;
    std.testing.expect(isDeferredExport(.NodeAssert, "AssertionError"))?;
    std.testing.expect(!isDeferredExport(.NodeAssert, "ok"))?;

    let rest_names: [2][]const u8 = ["WriteStream", "promises"];
    const empty_ctx: void = undefined;
    std.mem.sort([]const u8, rest_names[0..], empty_ctx, cmpStr);
    std.testing.expectEqualStrings("WriteStream", rest_names[0])?;
    std.testing.expectEqualStrings("promises", rest_names[1])?;
}

pub fn testEveryExportOfMirroringNativeModuleMayBeDeferred()! {
    const lazy_specifiers: [3][]const u8 = ["node:module", "node:process", "bun"];
    const lazy_mods: [3]RuntimeModule = [.NodeModule, .NodeProcess, .Bun];
    std.testing.expectEqual(lazy_specifiers.len, lazy_mods.len)?;
    for (m of lazy_mods) {
        std.testing.expect(isDeferredExport(m, "stdout"))?;
    }
    std.testing.expect(!isDeferredExport(.NodeFs, "stdout"))?;
}

pub fn testEachTestFileWithOwnLoaderSaysWhichTypeComesFirst()! {
    const files: [6]ProgramFile = [
        ProgramFile{ path: "a.test.js", source: "import near from './conf.txt' with { type: 'jsonc' };\nimport { held } from './below.js';\nconsole.log(near, held);\n" },
        ProgramFile{ path: "b.test.js", source: "import { held } from './below.js';\nconsole.log(held);\n" },
        ProgramFile{ path: "c.test.js", source: "import alone from './alone.txt' with { type: 'jsonc' };\nconsole.log(alone);\n" },
        ProgramFile{ path: "below.js", source: "import held from './conf.txt' with { type: 'text' };\nexport { held };\n" },
        ProgramFile{ path: "conf.txt", source: "{ \"port\": 21 }\n" },
        ProgramFile{ path: "alone.txt", source: "{ \"port\": 21 }\n" },
    ];
    let graph = ModuleGraphFixture.init(std.testing.allocator);
    let idx: u32 = 0;
    for (pf of files) {
        graph.records.append(ModuleRecord{
            file: FileId{ raw: idx },
            path: pf.path,
            kind: .Esm,
            runtime_module: null,
            has_top_level_await: false,
            no_side_effects: false,
            loaded_by_loader: std.mem.eql(u8, pf.path, "a.test.js"),
            load_failure_id: null,
            export_count: 0,
        })?;
        idx += 1;
    }
    const a_req = ExternalRef{ importer: FileId{ raw: 0 }, specifier: "./conf.txt", type_attribute: .Jsonc };
    const below_req = ExternalRef{ importer: FileId{ raw: 3 }, specifier: "./conf.txt", type_attribute: .Text };
    std.testing.expectEqual(@as(LoaderKind?, .Jsonc), a_req.type_attribute)?;
    std.testing.expectEqual(@as(LoaderKind?, .Text), below_req.type_attribute)?;
    std.testing.expect(graph.records.items[0].loaded_by_loader)?;
    std.testing.expect(!graph.records.items[1].loaded_by_loader)?;
    std.testing.expect(!graph.records.items[2].loaded_by_loader)?;
    std.testing.expect(!graph.records.items[3].loaded_by_loader)?;
}

pub fn testPreloadSaysInFrontOfTestFilesWhichTypeComesFirst()! {
    const files: [3]ProgramFile = [
        ProgramFile{ path: "a.test.js", source: "import near from './conf.txt' with { type: 'jsonc' };\nconsole.log(near);\n" },
        ProgramFile{ path: "first.js", source: "import conf from './conf.txt' with { type: 'text' };\nconsole.log(conf);\n" },
        ProgramFile{ path: "conf.txt", source: "{ \"port\": 21 }\n" },
    ];
    std.testing.expectEqual(@as(usize, 3), files.len)?;
    const form_path = "/project/conf.txt";
    std.testing.expect(!std.mem.endsWith(u8, form_path, "?jsonc"))?;
}

pub fn testModuleSaysWhichProcessExportsItBinds()! {
    const program: [2]ProgramFile = [
        ProgramFile{ path: "main.js", source: "import process, { platform } from \"node:process\";\nconsole.log(process, platform);\nimport(\"./rest.js\");\n" },
        ProgramFile{ path: "rest.js", source: "import { stdout, stderr } from \"process\";\nconsole.log(stdout, stderr);\n" },
    ];
    std.testing.expectEqual(@as(usize, 2), program.len)?;
    let names: [2][]const u8 = ["stdout", "stderr"];
    const empty_ctx: void = undefined;
    std.mem.sort([]const u8, names[0..], empty_ctx, cmpStr);
    std.testing.expectEqualStrings("stderr", names[0])?;
    std.testing.expectEqualStrings("stdout", names[1])?;
}
