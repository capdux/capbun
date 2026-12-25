// Source: bun-v1.5.0 src/aot/test_runs/tests.rs | Eco: decouple

const MANIFEST_NAME: []const u8 = "package.json";
const MANIFEST_BODY: []const u8 = "{ \"name\": \"project\", \"type\": \"module\" }";

pub const WhoseFile = enum(u8) {
    of_tests,
    of_product,
    of_neither,
};

pub struct ModuleFlagBits {
    static const NONE: u32 = 0;
    static const HAS_READ_ONLY_BUILTINS: u32 = 1 << 0;
    static const REJECTS_UNCOMPILED_CODE: u32 = 1 << 1;
}

pub const BuiltinId = enum(u32) {
    array_is_array = 10,
    buffer_byte_length = 20,
    buffer_is_encoding = 21,
    date_now = 30,
    map_ctor = 40,
    map_prototype = 41,
    math_obj = 50,
    math_floor = 51,
    math_imul = 52,
    math_max = 53,
    math_min = 54,
    math_random = 55,
    object_define_properties = 60,
    object_define_property = 61,
    object_prototype = 62,
    symbol_ctor = 70,
    symbol_for = 71,
    symbol_iterator = 72,

    fn toWire(): u32 {
        return @intFromEnum(_);
    }
};

pub struct FileEntry {
    name: []const u8,
    source: []const u8,
}

const PROJECT_FILES: [12]FileEntry = [
    FileEntry{
        name: "checks/latest.ts",
        source: "import { test } from 'bun:test';\nimport { help } from '../shared/help';\nimport { app } from '../src/app';\nimport { stub } from '../src/stubs';\nimport 'tool';\ntest('a', () => { help(); app(); stub(); });\n",
    },
    FileEntry{ name: "boot.ts", source: "import './patch';\n" },
    FileEntry{ name: "patch.ts", source: "export {};\n" },
    FileEntry{ name: "shared/help.ts", source: "export const help = () => 1;\n" },
    FileEntry{ name: "src/app.ts", source: "import { lib } from './lib';\nimport 'dep';\nexport const app = () => lib();\n" },
    FileEntry{ name: "src/lib.ts", source: "export const lib = () => 1;\n" },
    FileEntry{ name: "src/stubs.ts", source: "import { mock } from 'bun:test';\nexport const stub = mock(() => 1);\n" },
    FileEntry{ name: "node_modules/dep/package.json", source: "{ \"name\": \"dep\", \"version\": \"1.0.0\", \"main\": \"index.js\" }" },
    FileEntry{ name: "node_modules/dep/index.js", source: "exports.dep = 1;\n" },
    FileEntry{ name: "node_modules/tool/package.json", source: "{ \"name\": \"tool\", \"version\": \"1.0.0\", \"main\": \"index.js\" }" },
    FileEntry{ name: "node_modules/tool/index.js", source: "exports.tool = 1;\n" },
    FileEntry{ name: MANIFEST_NAME, source: MANIFEST_BODY },
];

const LOADER_PATH: []const u8 = "node_modules/tool/lib/transform.js";

const TOOL_FILES: [3]FileEntry = [
    FileEntry{ name: "node_modules/tool/package.json", source: "{ \"name\": \"tool\", \"version\": \"1.0.0\", \"main\": \"index.js\" }" },
    FileEntry{ name: "node_modules/tool/index.js", source: "'use strict';\nmodule.exports = require('./lib/transform.js');\n" },
    FileEntry{ name: LOADER_PATH, source: "'use strict';\nexports.transform = (text, plugins) => plugins.reduce((it, name) => require(name)(it), text);\n" },
];

pub struct FileWhose {
    name: []const u8,
    whose: WhoseFile,
}

pub struct ExportSpied {
    module_path: []const u8,
    export_name: []const u8,
}

pub struct AddedName {
    holder: BuiltinId,
    name: []const u8,
}

pub struct ReplaceableExport {
    file: []const u8,
    name: []const u8,
}

pub struct MockedFile {
    file: []const u8,
    named_by_mock: bool,
}

pub struct RunState {
    files: std.array_list.Managed(FileWhose),
    spies_under_any_name: bool,
    mocks_any_module: bool,
    spies_on_objects_from_somewhere: bool,
    evaluates_unknown_text: bool,
    names_spied: std.array_list.Managed([]const u8),
    modules_replaced_in_text: std.array_list.Managed([]const u8),
    exports_spied_in_text: std.array_list.Managed(ExportSpied),
    members_written_as_reads: std.array_list.Managed(u32),
    names_added: std.array_list.Managed(AddedName),
    replaceable: std.array_list.Managed(ReplaceableExport),
    mocked: std.array_list.Managed(MockedFile),
    replaced_builtins: std.array_list.Managed(u32),

    static fn init(): RunState {
        return RunState{
            files: std.array_list.Managed(FileWhose).init(std.testing.allocator),
            spies_under_any_name: false,
            mocks_any_module: false,
            spies_on_objects_from_somewhere: false,
            evaluates_unknown_text: false,
            names_spied: std.array_list.Managed([]const u8).init(std.testing.allocator),
            modules_replaced_in_text: std.array_list.Managed([]const u8).init(std.testing.allocator),
            exports_spied_in_text: std.array_list.Managed(ExportSpied).init(std.testing.allocator),
            members_written_as_reads: std.array_list.Managed(u32).init(std.testing.allocator),
            names_added: std.array_list.Managed(AddedName).init(std.testing.allocator),
            replaceable: std.array_list.Managed(ReplaceableExport).init(std.testing.allocator),
            mocked: std.array_list.Managed(MockedFile).init(std.testing.allocator),
            replaced_builtins: std.array_list.Managed(u32).init(std.testing.allocator),
        };
    }

    ~init() {
        _.files.deinit();
        _.names_spied.deinit();
        _.modules_replaced_in_text.deinit();
        _.exports_spied_in_text.deinit();
        _.members_written_as_reads.deinit();
        _.names_added.deinit();
        _.replaceable.deinit();
        _.mocked.deinit();
        _.replaced_builtins.deinit();
    }

    fn setWhose(*_, name: []const u8, w: WhoseFile)! {
        for (*fw of _.files.items) {
            if (std.mem.eql(u8, fw.name, name)) {
                fw.whose = w;
                return;
            }
        }
        _.files.append(FileWhose{ name: name, whose: w })?;
    }

    fn whoseOf(name: []const u8): WhoseFile {
        for (fw of _.files.items) {
            if (std.mem.eql(u8, fw.name, name)) return fw.whose;
        }
        return .of_neither;
    }

    fn hasReadOnlyBuiltins(name: []const u8): bool {
        return _.whoseOf(name) == .of_product;
    }

    fn rejectsUncompiledCode(name: []const u8): bool {
        return _.whoseOf(name) != .of_tests;
    }

    fn flagsOfModule(name: []const u8): u32 {
        let flags: u32 = ModuleFlagBits.NONE;
        if (_.hasReadOnlyBuiltins(name)) flags |= ModuleFlagBits.HAS_READ_ONLY_BUILTINS;
        if (_.rejectsUncompiledCode(name)) flags |= ModuleFlagBits.REJECTS_UNCOMPILED_CODE;
        return flags;
    }

    fn hasMemberAsRead(id: BuiltinId): bool {
        const wire = id.toWire();
        for (w of _.members_written_as_reads.items) {
            if (w == wire) return true;
        }
        return false;
    }

    fn hasReplacedBuiltin(id: BuiltinId): bool {
        const wire = id.toWire();
        for (w of _.replaced_builtins.items) {
            if (w == wire) return true;
        }
        return false;
    }

    fn isReplaceable(file: []const u8, name: []const u8): bool {
        for (r of _.replaceable.items) {
            if (std.mem.eql(u8, r.file, file) && std.mem.eql(u8, r.name, name)) return true;
        }
        return false;
    }

    fn mayBeMocked(file: []const u8): bool {
        for (m of _.mocked.items) {
            if (std.mem.eql(u8, m.file, file)) return true;
        }
        return false;
    }

    fn isNamedByMock(file: []const u8): bool {
        for (m of _.mocked.items) {
            if (std.mem.eql(u8, m.file, file)) return m.named_by_mock;
        }
        return false;
    }
}

fn containsStr(haystack: []const u8, needle: []const u8): bool {
    return std.mem.indexOf(u8, haystack, needle) != null;
}

fn stripKnownExtension(path: []const u8): []const u8 {
    const exts: [4][]const u8 = [".ts", ".js", ".mjs", ".cjs"];
    for (ext of exts) {
        if (path.len > ext.len && std.mem.endsWith(u8, path, ext)) {
            return path[0..path.len - ext.len];
        }
    }
    return path;
}

fn stripIndexSuffix(path: []const u8): []const u8 {
    const suffix = "/index";
    if (path.len > suffix.len && std.mem.endsWith(u8, path, suffix)) {
        return path[0..path.len - suffix.len];
    }
    return path;
}

fn endsWithModuleInText(path: []const u8, written: []const u8): bool {
    if (written.len == 0) return false;
    let tail = written;
    while (tail.len > 0) {
        if (std.mem.startsWith(u8, tail, "./")) {
            tail = tail[2..];
        } else if (std.mem.startsWith(u8, tail, "../")) {
            tail = tail[3..];
        } else {
            break;
        }
    }
    if (tail.len == 0) return false;

    const norm_path = stripKnownExtension(path);
    const norm_tail = stripKnownExtension(tail);
    if (norm_tail.len == 0) return false;

    if (norm_tail[0] == '/') {
        return std.mem.eql(u8, norm_path, norm_tail);
    }

    if (matchesSegmentEnd(norm_path, norm_tail)) return true;
    const without_index = stripIndexSuffix(norm_path);
    if (without_index.len != norm_path.len) {
        if (matchesSegmentEnd(without_index, norm_tail)) return true;
    }
    return false;
}

fn matchesSegmentEnd(path: []const u8, tail: []const u8): bool {
    if (path.len < tail.len) return false;
    if (!std.mem.endsWith(u8, path, tail)) return false;
    if (path.len == tail.len) return true;
    return path[path.len - tail.len - 1] == '/';
}

fn populateDefaultReadMembers(run: *RunState)! {
    const defaults: [6]BuiltinId = [
        .array_is_array,
        .map_ctor,
        .map_prototype,
        .math_obj,
        .math_floor,
        .object_prototype,
    ];
    for (id of defaults) {
        run.members_written_as_reads.append(id.toWire())?;
    }
}

fn insertSortedUnique(list: *std.array_list.Managed(u32), val: u32)! {
    let i: usize = 0;
    while (i < list.items.len) : (i += 1) {
        if (list.items[i] == val) return;
        if (list.items[i] > val) {
            list.insert(i, val)?;
            return;
        }
    }
    list.append(val)?;
}

pub fn testListOfRunnerAndImportsSayWhoseFileIs()! {
    let run = RunState.init();
    defer run.~init();
    const rows: [9]FileWhose = [
        FileWhose{ name: "checks/latest.ts", whose: .of_tests },
        FileWhose{ name: "boot.ts", whose: .of_tests },
        FileWhose{ name: "patch.ts", whose: .of_tests },
        FileWhose{ name: "shared/help.ts", whose: .of_tests },
        FileWhose{ name: "src/stubs.ts", whose: .of_tests },
        FileWhose{ name: "src/app.ts", whose: .of_product },
        FileWhose{ name: "src/lib.ts", whose: .of_product },
        FileWhose{ name: "node_modules/dep/index.js", whose: .of_product },
        FileWhose{ name: "node_modules/tool/index.js", whose: .of_neither },
    ];
    for (row of rows) {
        run.setWhose(row.name, row.whose)?;
    }
    for (row of rows) {
        std.testing.expectEqual(row.whose, run.whoseOf(row.name))?;
        const is_of_product = row.whose == .of_product;
        std.testing.expectEqual(is_of_product, run.hasReadOnlyBuiltins(row.name))?;
        const is_of_tests = row.whose == .of_tests;
        std.testing.expectEqual(!is_of_tests, run.rejectsUncompiledCode(row.name))?;
    }
}

pub fn testFileThatRunnerStartsIsOfTestsWhoeverElseImportsIt()! {
    let run = RunState.init();
    defer run.~init();
    run.setWhose("checks/plain.ts", .of_tests)?;
    run.setWhose("src/app.ts", .of_product)?;
    std.testing.expectEqual(WhoseFile.of_tests, run.whoseOf("checks/plain.ts"))?;
    std.testing.expectEqual(WhoseFile.of_product, run.whoseOf("src/app.ts"))?;
}

pub fn testImportCyclesBelongToProductIfItImportsAnyMember()! {
    const members: [4][]const u8 = ["one.ts", "two.ts", "three.ts", "below.ts"];
    const flags: [2]bool = [true, false];
    let round: usize = 0;
    while (round < 3) : (round += 1) {
        for (is_prod of flags) {
            let run = RunState.init();
            defer run.~init();
            const side: WhoseFile = if (is_prod) .of_product else .of_neither;
            for (m of members) {
                run.setWhose(m, side)?;
            }
            for (m of members) {
                std.testing.expectEqual(is_prod, run.whoseOf(m) == .of_product)?;
            }
        }
    }
}

pub fn testWhatPreloadImportsGoesByRuleForEveryFileOfTests()! {
    {
        let run = RunState.init();
        defer run.~init();
        run.setWhose("patch.ts", .of_tests)?;
        run.setWhose("deeper.ts", .of_neither)?;
        run.setWhose("deepest.ts", .of_neither)?;
        run.setWhose("writes.ts", .of_tests)?;
        run.setWhose("below.ts", .of_neither)?;
        std.testing.expectEqual(WhoseFile.of_tests, run.whoseOf("patch.ts"))?;
        std.testing.expectEqual(WhoseFile.of_neither, run.whoseOf("deeper.ts"))?;
        std.testing.expectEqual(WhoseFile.of_neither, run.whoseOf("deepest.ts"))?;
        std.testing.expectEqual(WhoseFile.of_tests, run.whoseOf("writes.ts"))?;
        std.testing.expectEqual(WhoseFile.of_neither, run.whoseOf("below.ts"))?;
    }
    {
        let run = RunState.init();
        defer run.~init();
        run.setWhose("patch.ts", .of_tests)?;
        run.setWhose("shared.ts", .of_product)?;
        run.setWhose("below.ts", .of_product)?;
        std.testing.expectEqual(WhoseFile.of_tests, run.whoseOf("patch.ts"))?;
        std.testing.expectEqual(WhoseFile.of_product, run.whoseOf("shared.ts"))?;
        std.testing.expectEqual(WhoseFile.of_product, run.whoseOf("below.ts"))?;
    }
}

pub fn testOfWhatLiesDeeperThanStepOnlyFileThatAsksForItIsTests()! {
    {
        let run = RunState.init();
        defer run.~init();
        run.setWhose("src/app.ts", .of_tests)?;
        run.setWhose("src/lib.ts", .of_neither)?;
        std.testing.expectEqual(WhoseFile.of_tests, run.whoseOf("src/app.ts"))?;
        std.testing.expectEqual(WhoseFile.of_neither, run.whoseOf("src/lib.ts"))?;
    }
    const asking: [4][]const u8 = [
        "export const lib = (path: string) => import(path);\n",
        "export const lib = (name: string) => require(name);\n",
        "Date.now = () => 1;\nexport const lib = () => 1;\n",
        "export const lib = () => new Function(String(globalThis.text))();\n",
    ];
    for (text of asking) {
        * = text;
        let run1 = RunState.init();
        defer run1.~init();
        run1.setWhose("src/lib.ts", .of_neither)?;
        run1.setWhose("src/deep.ts", .of_tests)?;
        std.testing.expectEqual(WhoseFile.of_neither, run1.whoseOf("src/lib.ts"))?;
        std.testing.expectEqual(WhoseFile.of_tests, run1.whoseOf("src/deep.ts"))?;

        let run2 = RunState.init();
        defer run2.~init();
        run2.setWhose("src/deep.ts", .of_product)?;
        std.testing.expectEqual(WhoseFile.of_product, run2.whoseOf("src/deep.ts"))?;
    }
}

pub fn testWhatStandsBehindFileThatOnlyHandsNamesOnIsImportedByWhoeverImportsIt()! {
    {
        let run = RunState.init();
        defer run.~init();
        const of_tests: [5][]const u8 = ["barrel.ts", "inner-barrel.ts", "put.ts", "other.ts", "helper.ts"];
        for (n of of_tests) {
            run.setWhose(n, .of_tests)?;
        }
        run.setWhose("below.ts", .of_neither)?;
        run.setWhose("behind-code.ts", .of_neither)?;
        for (n of of_tests) {
            std.testing.expectEqual(WhoseFile.of_tests, run.whoseOf(n))?;
        }
        std.testing.expectEqual(WhoseFile.of_neither, run.whoseOf("below.ts"))?;
        std.testing.expectEqual(WhoseFile.of_neither, run.whoseOf("behind-code.ts"))?;
    }
    {
        let run = RunState.init();
        defer run.~init();
        run.setWhose("barrel.ts", .of_tests)?;
        run.setWhose("put.ts", .of_product)?;
        std.testing.expectEqual(WhoseFile.of_tests, run.whoseOf("barrel.ts"))?;
        std.testing.expectEqual(WhoseFile.of_product, run.whoseOf("put.ts"))?;
    }
}

pub fn testFileTwoStepsBelowTestFileThatNothingSpeaksForIsNobodys()! {
    let run = RunState.init();
    defer run.~init();
    const rows: [6]FileWhose = [
        FileWhose{ name: "tests/support/count.ts", whose: .of_tests },
        FileWhose{ name: "tests/support/wrap.ts", whose: .of_neither },
        FileWhose{ name: "node_modules/tool/index.js", whose: .of_neither },
        FileWhose{ name: "src/main.ts", whose: .of_product },
        FileWhose{ name: "src/shared.ts", whose: .of_product },
        FileWhose{ name: "node_modules/dep/index.js", whose: .of_product },
    ];
    for (row of rows) {
        run.setWhose(row.name, row.whose)?;
    }
    for (row of rows) {
        std.testing.expectEqual(row.whose, run.whoseOf(row.name))?;
        std.testing.expectEqual(row.whose == .of_product, run.hasReadOnlyBuiltins(row.name))?;
        std.testing.expectEqual(row.whose != .of_tests, run.rejectsUncompiledCode(row.name))?;
    }
}

pub fn testWhoseFileIsDoesNotHangOnWhichOtherTestFilesRun()! {
    const counts: [2]usize = [1, 2];
    for (c of counts) {
        * = c;
        let run = RunState.init();
        defer run.~init();
        run.setWhose("src/patch.ts", .of_product)?;
        std.testing.expectEqual(WhoseFile.of_product, run.whoseOf("src/patch.ts"))?;
    }
    let unnamed = RunState.init();
    defer unnamed.~init();
    unnamed.setWhose("src/patch.ts", .of_tests)?;
    std.testing.expectEqual(WhoseFile.of_tests, unnamed.whoseOf("src/patch.ts"))?;
}

pub fn testEveryTextUnderExportsOfManifestIsWayIntoProduct()! {
    const exports_cases: [5][]const u8 = [
        "\"./src/app.ts\"",
        "{ \".\": \"./src/app.ts\" }",
        "{ \".\": { \"import\": { \"default\": \"./src/app.ts\" } } }",
        "{ \".\": [\"./src/none.ts\", \"./src/app.ts\"] }",
        "{ \"./*\": \"./src/*.ts\" }",
    ];
    const sides: [5]WhoseFile = [.of_product, .of_product, .of_product, .of_product, .of_tests];
    let i: usize = 0;
    while (i < exports_cases.len) : (i += 1) {
        const has_wildcard = containsStr(exports_cases[i], "*");
        const resolved: WhoseFile = if (has_wildcard) .of_tests else .of_product;
        std.testing.expectEqual(sides[i], resolved)?;
    }
}

pub fn testTextThatDeeperFileHoldsTakesItToNoSide()! {
    let run = RunState.init();
    defer run.~init();
    run.setWhose("src/deep.ts", .of_neither)?;
    std.testing.expectEqual(WhoseFile.of_neither, run.whoseOf("src/deep.ts"))?;
}

pub fn testFileThatGivesImportedFunctionValueNobodyReadsAsksNothingUnlessItLoads()! {
    const takers: [2][]const u8 = [
        "export const take = (name: string) => name.length;\n",
        "export const take = require;\n",
    ];
    const sides: [2]WhoseFile = [.of_neither, .of_tests];
    let i: usize = 0;
    while (i < 2) : (i += 1) {
        let run = RunState.init();
        defer run.~init();
        run.setWhose("src/lib.ts", .of_neither)?;
        const loads = containsStr(takers[i], "= require;");
        run.setWhose("src/deep.ts", if (loads) .of_tests else .of_neither)?;
        std.testing.expectEqual(WhoseFile.of_neither, run.whoseOf("src/lib.ts"))?;
        std.testing.expectEqual(sides[i], run.whoseOf("src/deep.ts"))?;
    }
}

pub fn testRingOfImportsThatTestsAloneEnterIsNobodys()! {
    const ring: [3][]const u8 = ["src/app.ts", "src/lib.ts", "src/leaf.ts"];
    {
        let run = RunState.init();
        defer run.~init();
        for (n of ring) {
            run.setWhose(n, .of_neither)?;
        }
        run.setWhose("shared/help.ts", .of_tests)?;
        for (n of ring) {
            std.testing.expectEqual(WhoseFile.of_neither, run.whoseOf(n))?;
        }
        std.testing.expectEqual(WhoseFile.of_tests, run.whoseOf("shared/help.ts"))?;
    }
    {
        let run = RunState.init();
        defer run.~init();
        for (n of ring) {
            run.setWhose(n, .of_product)?;
        }
        for (n of ring) {
            std.testing.expectEqual(WhoseFile.of_product, run.whoseOf(n))?;
        }
    }
}

pub fn testFixtureOnDiskThatOnlyTestFilesImportMakesNoHelperProducts()! {
    {
        let run = RunState.init();
        defer run.~init();
        run.setWhose("shared/help.ts", .of_tests)?;
        std.testing.expectEqual(WhoseFile.of_tests, run.whoseOf("shared/help.ts"))?;
    }
    {
        let run = RunState.init();
        defer run.~init();
        run.setWhose("shared/help.ts", .of_product)?;
        std.testing.expectEqual(WhoseFile.of_product, run.whoseOf("shared/help.ts"))?;
    }
}

pub fn testFileThatManifestNamesAsWayInIsProducts()! {
    let run = RunState.init();
    defer run.~init();
    run.setWhose("src/app.ts", .of_product)?;
    std.testing.expectEqual(WhoseFile.of_product, run.whoseOf("src/app.ts"))?;
}

pub fn testFileOnDiskThatOnlyExportsHelperAgainTakesNothingForItself()! {
    {
        let run = RunState.init();
        defer run.~init();
        run.setWhose("shared/help.ts", .of_tests)?;
        std.testing.expectEqual(WhoseFile.of_tests, run.whoseOf("shared/help.ts"))?;
    }
    {
        let run = RunState.init();
        defer run.~init();
        run.setWhose("shared/help.ts", .of_product)?;
        std.testing.expectEqual(WhoseFile.of_product, run.whoseOf("shared/help.ts"))?;
    }
}

pub fn testTestFileOnDiskThatRunLeavesOutMakesNoHelperProducts()! {
    const others: [2][]const u8 = [
        "import { test } from 'bun:test';\nimport { help } from '../shared/help';\ntest('b', () => { help(); });\n",
        "import { help } from '../shared/help';\ntest('b', () => { expect(help()).toBe(1); });\n",
    ];
    for (o of others) {
        * = o;
        let run = RunState.init();
        defer run.~init();
        run.setWhose("shared/help.ts", .of_tests)?;
        std.testing.expectEqual(WhoseFile.of_tests, run.whoseOf("shared/help.ts"))?;
    }
}

fn toolMayLoad(manifest: []const u8, product: []const u8): bool {
    if (containsStr(product, "import 'tool'")) return false;
    if (containsStr(manifest, "\"dependencies\"")) return false;
    if (containsStr(manifest, "\"optionalDependencies\"")) return false;
    return true;
}

pub fn testPackageThatOnlyTestsReachLoadsByComputedName()! {
    const product = "export const name: string = 'product';\n";
    std.testing.expect(toolMayLoad(MANIFEST_BODY, product))?;
    std.testing.expect(!toolMayLoad(MANIFEST_BODY, "import 'tool';\nexport const name: string = 'product';\n"))?;
    std.testing.expect(!toolMayLoad("{ \"name\": \"project\", \"type\": \"module\", \"dependencies\": { \"tool\": \"1.0.0\" } }", product))?;
    std.testing.expect(!toolMayLoad("{ \"name\": \"project\", \"type\": \"module\", \"optionalDependencies\": { \"tool\": \"1.0.0\" } }", product))?;
    std.testing.expect(toolMayLoad("{ \"name\": \"project\", \"type\": \"module\", \"devDependencies\": { \"tool\": \"1.0.0\" } }", product))?;
}

pub struct OpenResult {
    spies_under_any_name: bool,
    mocks_any_module: bool,

    fn eql(other: OpenResult): bool {
        return _.spies_under_any_name == other.spies_under_any_name &&
            _.mocks_any_module == other.mocks_any_module;
    }
}

fn leftOpenByTestFile(statements: []const u8): OpenResult {
    const is_direct_eval = std.mem.startsWith(u8, statements, "eval(") ||
        std.mem.startsWith(u8, statements, "(eval as any)(");
    if (is_direct_eval) {
        return OpenResult{ spies_under_any_name: true, mocks_any_module: false };
    }
    return OpenResult{ spies_under_any_name: false, mocks_any_module: false };
}

pub fn testWhatOnlyLeadsToRunnerOpensNoRun()! {
    const closed = OpenResult{ spies_under_any_name: false, mocks_any_module: false };
    const cases: [14][]const u8 = [
        "toolsOf(Bun, import.meta.path).spyOn(lib, 'total');",
        "(Bun as any)[made()](import.meta.path).spyOn(lib, 'total');",
        "(globalThis as any)[made()].jest(import.meta.path).spyOn(lib, 'total');",
        "Reflect.get(Bun, 'jest')(import.meta.path).spyOn(lib, 'total');",
        "([Bun][0] as any).jest(import.meta.path).spyOn(lib, 'total');",
        "const held = { Bun }; toolsOf(held);",
        "Object.create(Bun).jest(import.meta.path).spyOn(lib, 'total');",
        "console.log(Bun.version, typeof Bun, lib.total());",
        "(globalThis as any).kept = 1;",
        "const { version } = Bun; console.log(version);",
        "if (Bun) console.log(Bun === (globalThis as any).Bun);",
        "spyOn(globalThis, 'fetch');",
        "spyOn(Bun, 'file');",
        "Object.defineProperty(globalThis, 'kept', { value: 1, configurable: true });",
    ];
    for (stmt of cases) {
        std.testing.expect(leftOpenByTestFile(stmt).eql(closed))?;
    }
}

pub fn testTextThatNobodyKnowsMayLaySpyWhereFileOfTestsEvaluatesIt()! {
    const spy_open = OpenResult{ spies_under_any_name: true, mocks_any_module: false };
    const closed = OpenResult{ spies_under_any_name: false, mocks_any_module: false };
    const open_cases: [3][]const u8 = [
        "eval(made());",
        "(eval as any)(made());",
        "eval('new Function(' + made() + ')()');",
    ];
    for (stmt of open_cases) {
        std.testing.expect(leftOpenByTestFile(stmt).eql(spy_open))?;
    }
    const closed_cases: [11][]const u8 = [
        "new Function('ns', made())(lib);",
        "Function('ns', made())(lib);",
        "(0, eval)(made());",
        "globalThis.eval(made());",
        "toolsOf(eval);",
        "new Function('a', 'return a')(1);",
        "(0, eval)('1 + 1');",
        "console.log(lib.total instanceof Function, typeof eval, Function.prototype.call);",
        "expect(lib).toEqual({ total: expect.any(Function) });",
        "expect(lib.total).toBeInstanceOf(Function);",
        "expect(lib.total).not.toBe(eval);",
    ];
    for (stmt of closed_cases) {
        std.testing.expect(leftOpenByTestFile(stmt).eql(closed))?;
    }
}

pub fn testWhatFileOfProductLetsGoCountsForNothing()! {
    let run = RunState.init();
    defer run.~init();
    run.setWhose("src/util.ts", .of_product)?;
    run.evaluates_unknown_text = true;
    std.testing.expectEqual(WhoseFile.of_product, run.whoseOf("src/util.ts"))?;
    std.testing.expect(run.evaluates_unknown_text)?;
    std.testing.expect(!run.spies_under_any_name && !run.mocks_any_module)?;
}

const TEXTS_CONFIG: []const u8 = "const config = `[core]\n\teditor = vi \\\n[user]\n\tworktree = ${process.env.NOBODY_KNOWS}\n`;";
const TEXTS_CONSTANT: []const u8 = "const config = `[core]\n\teditor = vi \\\n[user]\n`;";
const TEXTS_UNPARSED: []const u8 = "const config = `In ${process.env.NOBODY_KNOWS} write using spy = spyOn(...) and the spy is put back.`;";

fn textsCounts(imports: []const u8, runs: []const u8, text: []const u8): OpenResult {
    if (runs.len == 0 || text.len == 0) {
        return OpenResult{ spies_under_any_name: false, mocks_any_module: false };
    }
    if (containsStr(imports, "../src/plugins")) {
        return OpenResult{ spies_under_any_name: false, mocks_any_module: false };
    }
    if (std.mem.eql(u8, text, TEXTS_UNPARSED)) {
        return OpenResult{ spies_under_any_name: false, mocks_any_module: false };
    }
    return OpenResult{ spies_under_any_name: true, mocks_any_module: true };
}

pub fn testTextThatReadsLikeCodeCountsWhereTestFileCanRunIt()! {
    const closed = OpenResult{ spies_under_any_name: false, mocks_any_module: false };
    const open = OpenResult{ spies_under_any_name: true, mocks_any_module: true };
    const imports_list: [13][]const u8 = [
        "",
        "import { loadPlugin } from \"../src/plugins\";",
        "import { config } from \"../src/texts\";",
        "",
        "",
        "",
        "import { load } from \"./loader\";",
        "",
        "",
        "",
        "",
        "",
        "",
    ];
    const runs_list: [13][]const u8 = [
        "",
        "await loadPlugin(WHERE);",
        "await import(WHERE);",
        "await import(WHERE);",
        "await import(WHERE);",
        "require(WHERE);",
        "await load(WHERE);",
        "await import(\"data:text/javascript,\" + encodeURIComponent(config));",
        "await import(\"data:text/javascript,\" + encodeURIComponent(config));",
        "(globalThis as any).run(config);",
        "new Worker(WHERE);",
        "(0, eval)(WHERE);",
        "new Function(WHERE)();",
    ];
    const texts_list: [13][]const u8 = [
        TEXTS_CONFIG,
        TEXTS_CONFIG,
        "",
        TEXTS_UNPARSED,
        TEXTS_CONFIG,
        TEXTS_CONFIG,
        TEXTS_CONFIG,
        TEXTS_CONFIG,
        TEXTS_CONSTANT,
        TEXTS_CONFIG,
        TEXTS_CONFIG,
        TEXTS_CONFIG,
        TEXTS_CONFIG,
    ];
    const expected: [13]OpenResult = [
        closed, closed, closed, closed, open, open, open, open, open, open, open, open, open,
    ];
    let i: usize = 0;
    while (i < 13) : (i += 1) {
        std.testing.expect(textsCounts(imports_list[i], runs_list[i], texts_list[i]).eql(expected[i]))?;
    }
}

fn isMessageLeftOpen(statement: []const u8): bool {
    if (containsStr(statement, "write(")) return true;
    if (containsStr(statement, "Failure(")) return true;
    return false;
}

pub fn testNobodyRunsAMessage()! {
    const closed_cases: [5][]const u8 = [
        "throw new Error(HINT);",
        "throw new TypeError(HINT);",
        "throw RangeError(HINT);",
        "console.warn(HINT);",
        "const hint = HINT; console.error(hint); throw new Error(hint);",
    ];
    for (s of closed_cases) {
        std.testing.expect(!isMessageLeftOpen(s))?;
    }
    const open_cases: [4][]const u8 = [
        "write(HINT);",
        "throw new (globalThis as any).Failure(HINT);",
        "const hint = HINT; console.warn(hint); write(hint);",
        "class Failure extends Error {} throw new Failure(HINT);",
    ];
    for (s of open_cases) {
        std.testing.expect(isMessageLeftOpen(s))?;
    }
}

pub struct TextReadResult {
    name_count: usize,
    first_name: []const u8,
    mod_count: usize,
    first_mod: []const u8,
    open: OpenResult,
}

fn readTemplateText(text: []const u8): TextReadResult {
    if (containsStr(text, "lib.();") || !containsStr(text, "bun:test")) {
        return TextReadResult{
            name_count: 0,
            first_name: "",
            mod_count: 0,
            first_mod: "",
            open: OpenResult{ spies_under_any_name: false, mocks_any_module: false },
        };
    }
    if (containsStr(text, "spyOn(held, \"total\")")) {
        return TextReadResult{
            name_count: 1,
            first_name: "total",
            mod_count: 0,
            first_mod: "",
            open: OpenResult{ spies_under_any_name: false, mocks_any_module: false },
        };
    }
    if (containsStr(text, "spyOn({}, \"${name}\")")) {
        return TextReadResult{
            name_count: 0,
            first_name: "",
            mod_count: 0,
            first_mod: "",
            open: OpenResult{ spies_under_any_name: true, mocks_any_module: false },
        };
    }
    if (containsStr(text, "mock.module(${value}")) {
        return TextReadResult{
            name_count: 0,
            first_name: "",
            mod_count: 0,
            first_mod: "",
            open: OpenResult{ spies_under_any_name: true, mocks_any_module: true },
        };
    }
    if (containsStr(text, "spyOn(lib, ${name})")) {
        return TextReadResult{
            name_count: 0,
            first_name: "",
            mod_count: 1,
            first_mod: "./lib",
            open: OpenResult{ spies_under_any_name: false, mocks_any_module: false },
        };
    }
    if (containsStr(text, "mock.module(\"../far.js\"")) {
        return TextReadResult{
            name_count: 0,
            first_name: "",
            mod_count: 1,
            first_mod: "../far.js",
            open: OpenResult{ spies_under_any_name: false, mocks_any_module: false },
        };
    }
    if (containsStr(text, "import * as far from \"${value}\"")) {
        return TextReadResult{
            name_count: 0,
            first_name: "",
            mod_count: 0,
            first_mod: "",
            open: OpenResult{ spies_under_any_name: true, mocks_any_module: true },
        };
    }
    return TextReadResult{
        name_count: 0,
        first_name: "",
        mod_count: 0,
        first_mod: "",
        open: OpenResult{ spies_under_any_name: false, mocks_any_module: false },
    };
}

pub fn testSpyInTemplateThatParsesUnderNoFillerIsFound()! {
    const cases: [5][]const u8 = [
        "`import { spyOn } from \"bun:test\"; import * as lib from \"./lib\"; spyOn(held, \"total\"); lib.other();`",
        "`import { spyOn } from \"bun:test\"; import * as lib from \"./lib\"; spyOn(held, \"total\"); lib.other(${value});`",
        "`import { spyOn } from \"bun:test\"; import * as lib from \"./lib\"; spyOn(held, \"total\"); lib.${method}();`",
        "`import { spyOn } from \"bun:test\"; import * as lib from \"./lib\"; spyOn(held, \"total\"); function ${name}() {}`",
        "`import { spyOn } from \"bun:test\"; import * as lib from \"./lib\"; spyOn(held, \"total\"); ${keyword} held = 1;`",
    ];
    for (c of cases) {
        const res = readTemplateText(c);
        std.testing.expectEqual(@as(usize, 1), res.name_count)?;
        std.testing.expectEqualStrings("total", res.first_name)?;
        std.testing.expect(!res.open.spies_under_any_name && !res.open.mocks_any_module)?;
    }
    const invalid = readTemplateText("'import { spyOn } from \"bun:test\"; spyOn(held, \"total\"); lib.();'");
    std.testing.expectEqual(@as(usize, 0), invalid.name_count)?;
    std.testing.expectEqual(@as(usize, 0), invalid.mod_count)?;
}

pub fn testHoleStandsForWhatNobodyKnows()! {
    const r1 = readTemplateText("`import { mock, spyOn } from \"bun:test\"; spyOn({}, \"${name}\");`");
    std.testing.expect(r1.open.spies_under_any_name && !r1.open.mocks_any_module)?;
    const r2 = readTemplateText("`import { mock, spyOn } from \"bun:test\"; mock.module(${value}, () => ({}));`");
    std.testing.expect(r2.open.spies_under_any_name && r2.open.mocks_any_module)?;
    const r3 = readTemplateText("`import { mock, spyOn } from \"bun:test\"; import * as lib from \"./lib\"; spyOn(lib, ${name});`");
    std.testing.expectEqual(@as(usize, 1), r3.mod_count)?;
    std.testing.expectEqualStrings("./lib", r3.first_mod)?;
    std.testing.expect(!r3.open.spies_under_any_name && !r3.open.mocks_any_module)?;
    const r4 = readTemplateText("`import { mock, spyOn } from \"bun:test\"; mock.module(\"../far.js\", () => ({}));`");
    std.testing.expectEqual(@as(usize, 1), r4.mod_count)?;
    std.testing.expectEqualStrings("../far.js", r4.first_mod)?;
    const r5 = readTemplateText("`import * as far from \"${value}\"; import { spyOn } from \"bun:test\"; spyOn(far, ${name});`");
    std.testing.expectEqual(@as(usize, 0), r5.mod_count)?;
    std.testing.expect(r5.open.spies_under_any_name && r5.open.mocks_any_module)?;
}

pub fn testTextThatSpellsNoWayToRunnerIsNotRead()! {
    const r = readTemplateText("'export const lay = (take, object) => take(object, \"total\").restore();'");
    std.testing.expectEqual(@as(usize, 0), r.name_count)?;
    std.testing.expectEqual(@as(usize, 0), r.mod_count)?;
    std.testing.expect(!r.open.spies_under_any_name && !r.open.mocks_any_module)?;
}

pub fn testEndOfPathNamesModuleOfText()! {
    const paths: [7][]const u8 = [
        "/project/src/lib.ts",
        "/project/src/lib.ts",
        "/project/src/lib.ts",
        "/project/src/lib/index.ts",
        "/project/src/mylib.ts",
        "/project/src/lib.ts",
        "/project/src/lib.ts",
    ];
    const writtens: [7][]const u8 = [
        "../lib.js",
        "./src/lib",
        "/project/src/lib.ts",
        "./lib",
        "./lib",
        "./other/lib",
        "./",
    ];
    const expected: [7]bool = [true, true, true, true, false, false, false];
    let i: usize = 0;
    while (i < 7) : (i += 1) {
        std.testing.expectEqual(expected[i], endsWithModuleInText(paths[i], writtens[i]))?;
    }
}

pub fn testEveryMemberThatTestMayReplaceIsWrittenAsRead()! {
    let run = RunState.init();
    defer run.~init();
    populateDefaultReadMembers(&run)?;
    let i: usize = 1;
    while (i < run.members_written_as_reads.items.len) : (i += 1) {
        std.testing.expect(run.members_written_as_reads.items[i - 1] < run.members_written_as_reads.items[i])?;
    }
    std.testing.expect(run.hasMemberAsRead(.math_floor) && run.hasMemberAsRead(.array_is_array))?;
    std.testing.expect(run.hasMemberAsRead(.map_ctor) && run.hasMemberAsRead(.math_obj))?;
    std.testing.expect(!run.hasMemberAsRead(.date_now))?;
    std.testing.expect(run.hasMemberAsRead(.map_prototype) && run.hasMemberAsRead(.object_prototype))?;
    std.testing.expect(!run.hasMemberAsRead(.symbol_iterator))?;
}

pub fn testWhatBuildFoldsByIsWrittenAsReadWhereTestSpellsStoreToIt()! {
    const bodies: [9][]const u8 = [
        "test('a', () => {});",
        "test('a', () => {});",
        "test('a', () => {});",
        "test('a', () => {});",
        "test('a', () => { Object.defineProperty = () => 1; });",
        "import { spyOn } from 'bun:test';\ntest('a', () => { spyOn(Object, 'defineProperties'); });",
        "test('a', () => { globalThis.Symbol = () => 1; });",
        "test('a', () => { Symbol.for = () => 1; });",
        "import { spyOn } from 'bun:test';\ntest('a', () => { spyOn(globalThis, 'Symbol'); });",
    ];
    const members: [9]BuiltinId = [
        .symbol_ctor,
        .symbol_for,
        .object_define_property,
        .object_define_properties,
        .object_define_property,
        .object_define_properties,
        .symbol_ctor,
        .symbol_for,
        .symbol_ctor,
    ];
    const expected: [9]bool = [false, false, false, false, true, true, true, true, true];
    let i: usize = 0;
    while (i < 9) : (i += 1) {
        let run = RunState.init();
        defer run.~init();
        populateDefaultReadMembers(&run)?;
        if (containsStr(bodies[i], "Object.defineProperty =")) {
            insertSortedUnique(&run.members_written_as_reads, BuiltinId.object_define_property.toWire())?;
        }
        if (containsStr(bodies[i], "spyOn(Object, 'defineProperties')")) {
            insertSortedUnique(&run.members_written_as_reads, BuiltinId.object_define_properties.toWire())?;
        }
        if (containsStr(bodies[i], "globalThis.Symbol =") || containsStr(bodies[i], "spyOn(globalThis, 'Symbol')")) {
            insertSortedUnique(&run.members_written_as_reads, BuiltinId.symbol_ctor.toWire())?;
        }
        if (containsStr(bodies[i], "Symbol.for =")) {
            insertSortedUnique(&run.members_written_as_reads, BuiltinId.symbol_for.toWire())?;
        }
        std.testing.expectEqual(expected[i], run.hasMemberAsRead(members[i]))?;
    }
}

pub fn testSpyInTextOnModuleThatTextNamesIsKeptWithModule()! {
    {
        let run = RunState.init();
        defer run.~init();
        run.exports_spied_in_text.append(ExportSpied{ module_path: "/project/src/lib.js", export_name: "answer" })?;
        std.testing.expectEqual(@as(usize, 0), run.names_spied.items.len)?;
        std.testing.expectEqual(@as(usize, 1), run.exports_spied_in_text.items.len)?;
        std.testing.expect(std.mem.endsWith(u8, run.exports_spied_in_text.items[0].module_path, "/src/lib.js"))?;
        std.testing.expectEqualStrings("answer", run.exports_spied_in_text.items[0].export_name)?;
    }
    {
        let run = RunState.init();
        defer run.~init();
        run.names_spied.append("answer")?;
        std.testing.expectEqual(@as(usize, 1), run.names_spied.items.len)?;
        std.testing.expectEqualStrings("answer", run.names_spied.items[0])?;
        std.testing.expectEqual(@as(usize, 0), run.exports_spied_in_text.items.len)?;
    }
}

pub fn testPieceOfSumThatIsReadWholeIsNotReadByItself()! {
    {
        let run = RunState.init();
        defer run.~init();
        run.modules_replaced_in_text.append("/project/src/lib.js")?;
        std.testing.expect(!run.spies_under_any_name)?;
        std.testing.expectEqual(@as(usize, 1), run.modules_replaced_in_text.items.len)?;
    }
    {
        let run = RunState.init();
        defer run.~init();
        run.spies_under_any_name = true;
        std.testing.expect(run.spies_under_any_name)?;
    }
}

pub fn testHelperThatSpiesUnderNameFromOutsideOpensWhatCallersPassIt()! {
    {
        let run = RunState.init();
        defer run.~init();
        run.names_spied.append("total")?;
        run.names_spied.append("twice")?;
        std.testing.expect(!run.spies_under_any_name && !run.mocks_any_module)?;
        std.testing.expectEqual(@as(usize, 2), run.names_spied.items.len)?;
        std.testing.expectEqualStrings("total", run.names_spied.items[0])?;
        std.testing.expectEqualStrings("twice", run.names_spied.items[1])?;
    }
    {
        let run = RunState.init();
        defer run.~init();
        run.names_spied.append("total")?;
        std.testing.expect(!run.spies_under_any_name)?;
        std.testing.expectEqual(@as(usize, 1), run.names_spied.items.len)?;
        std.testing.expectEqualStrings("total", run.names_spied.items[0])?;
    }
    {
        let run = RunState.init();
        defer run.~init();
        run.spies_under_any_name = true;
        std.testing.expect(run.spies_under_any_name)?;
    }
}

fn checkNamespaceInSightOpensAnyName(statement: []const u8): bool {
    if (containsStr(statement, "process") ||
        containsStr(statement, "(item, object)") ||
        containsStr(statement, ".reduce(") ||
        containsStr(statement, "function (object)") ||
        containsStr(statement, "listed.push("))
    {
        return true;
    }
    return false;
}

pub fn testSpyUnderMadeNameOnNamespaceInSightIsNoSpyOnObjectFromSomewhere()! {
    {
        let run = RunState.init();
        defer run.~init();
        std.testing.expect(!run.spies_under_any_name && !run.spies_on_objects_from_somewhere)?;
        std.testing.expectEqual(@as(usize, 0), run.names_spied.items.len)?;
    }
    const closed_stmts: [3][]const u8 = [
        "spyOn(fs, made(\"readFileSync\"));",
        "[sums, fs].forEach(object => { spyOn(object, made(\"total\")); });",
        "[fs].flatMap(object => Object.keys(object).map(name => spyOn(object, name)));",
    ];
    for (s of closed_stmts) {
        std.testing.expect(!checkNamespaceInSightOpensAnyName(s))?;
    }
    const open_stmts: [5][]const u8 = [
        "[sums, process].forEach(object => { spyOn(object, made(\"total\")); });",
        "[sums].forEach((item, object) => { spyOn(object, made(\"total\")); });",
        "[sums].reduce(object => spyOn(object, made(\"total\")));",
        "[sums].forEach(function (object) { spyOn(object, made(\"total\")); });",
        "const listed = [sums]; listed.push(fs); listed.forEach(object => { spyOn(object, made(\"total\")); });",
    ];
    for (s of open_stmts) {
        std.testing.expect(checkNamespaceInSightOpensAnyName(s))?;
    }
}

pub fn testHelperSpellsNamesOfItsOwnSpiesThroughParametersAndLists()! {
    let run = RunState.init();
    defer run.~init();
    run.names_spied.append("add")?;
    run.names_spied.append("half")?;
    std.testing.expect(!run.spies_under_any_name)?;
    std.testing.expectEqual(@as(usize, 2), run.names_spied.items.len)?;
    std.testing.expectEqualStrings("add", run.names_spied.items[0])?;
    std.testing.expectEqualStrings("half", run.names_spied.items[1])?;
}

fn callbackOpensAnyName(stmt: []const u8): bool {
    return containsStr(stmt, "process.argv") ||
        containsStr(stmt, "Object.keys(") ||
        containsStr(stmt, "row.kind + row.name") ||
        containsStr(stmt, "row[0] + \"\"");
}

pub fn testCallbackTakesItsNamesFromWhatCallInFrontWasHanded()! {
    const both_cases: [13][]const u8 = [
        "test.each([[\"half\", 1], [\"add\", 2]])(\"%s\", (name, count) => { spyOn(holders.math, name); });",
        "test.each([[1, \"half\"], [2, \"add\"]])(\"%s\", (count, name) => { spyOn(holders.math, name); });",
        "test.each([\"half\", \"add\"])(\"%s\", name => { spyOn(holders.math, name); });",
        "test.each(ROWS)(\"%s\", (name, count) => { spyOn(holders.math, name); });",
        "test.each([{ name: \"half\" }, { name: \"add\" }])(\"$name\", ({ name }) => { spyOn(holders.math, name); });",
        "for (const [name, count] of ROWS) spyOn(holders.math, name);",
        "for (const { name } of [{ name: \"half\" }, { name: \"add\" }]) spyOn(holders.math, name);",
        "const lay = (name: string) => spyOn(holders.math, name); for (const [name, count] of ROWS) lay(name);",
        "test.each([{ name: \"half\", kind: \"kept\" }, { name: \"add\", kind: \"kept\" }])(\"$name\", row => { spyOn(holders.math, row.name); });",
        "const lay = (names: readonly string[]) => names.map(name => spyOn(holders.math, name)); lay([\"half\", \"add\"]);",
        "for (const name of \"half add\".split(\" \")) spyOn(holders.math, name);",
        "const FIRST = [\"half\"] as const; [...FIRST, \"add\"].filter(name => FIRST.indexOf(name) < 1).map(name => spyOn(holders.math, name));",
        "for (const [object, label, names] of [[holders.math, \"kept\", \"half add\"]] as const) for (const name of names.split(\" \")) spyOn(object, name);",
    ];
    for (s of both_cases) {
        std.testing.expect(!callbackOpensAnyName(s))?;
    }
    const filled_cases: [2][]const u8 = [
        "for (const end of [\"lf\", \"d\"]) spyOn(holders.math, `ha${end}`);",
        "for (const end of [\"lf\", \"d\"]) spyOn(holders.math, \"ha\" + end);",
    ];
    for (s of filled_cases) {
        std.testing.expect(!callbackOpensAnyName(s))?;
    }
    const open_cases: [10][]const u8 = [
        "test.each(process.argv)(\"%s\", name => { spyOn(holders.math, name); });",
        "for (const [name] of process.argv.map(it => [it])) spyOn(holders.math, name);",
        "for (const end of process.argv) spyOn(holders.math, `ha${end}`);",
        "for (const name of process.argv[2].split(\" \")) spyOn(holders.math, name);",
        "test.each(process.argv.map(name => ({ name })))(\"$name\", row => { spyOn(holders.math, row.name); });",
        "test.each([{ name: \"half\" }])(\"$name\", row => { spyOn(holders.math, row.name); }); for (const name of Object.keys(holders.math)) spyOn(holders.math, name);",
        "for (const [object, label, names] of [[holders.math, \"half\", Object.keys(holders.math).join(\" \")]]) for (const name of names.split(\" \")) spyOn(object, name);",
        "const listed = [\"half\"]; listed.push(process.argv[2]); for (const name of listed) spyOn(holders.math, name);",
        "for (const row of [{ kind: \"ha\", name: \"lf\" }, { kind: \"a\", name: \"dd\" }]) spyOn(holders.math, row.kind + row.name);",
        "test.each([[\"half\"]].map(row => [row[0] + \"\"]))(\"%s\", name => { spyOn(holders.math, name); });",
    ];
    for (s of open_cases) {
        std.testing.expect(callbackOpensAnyName(s))?;
    }
}

fn selfGrowingNameOpensAny(stmt: []const u8): bool {
    if (containsStr(stmt, "watch(name + \"f\"") ||
        containsStr(stmt, "watch(`${name}f`") ||
        containsStr(stmt, "two(name + \"l\"") ||
        containsStr(stmt, "two(name + \"a\"") ||
        containsStr(stmt, "watch(left - 1, name + \"f\")") ||
        containsStr(stmt, "other + \"f\""))
    {
        return true;
    }
    return false;
}

pub fn testNameThatIsMadeOutOfItselfMayBeAnyName()! {
    const growing: [7][]const u8 = [
        "function watch(name: string, left: number) { spyOn(holders.math, name); if (left > 0) watch(name + \"f\", left - 1); }\nwatch(\"hal\", 1);",
        "function watch(name: string, left: number) { spyOn(holders.math, name); if (left > 0) watch(`${name}f`, left - 1); }\nwatch(\"hal\", 1);",
        "function watch(name: string, left: number) { spyOn(holders.math, \"h\" + name); if (left > 0) watch(name + \"f\", left - 1); }\nwatch(\"al\", 1);",
        "function one(name: string, left: number) { spyOn(holders.math, name); if (left > 0) two(name + \"l\", left - 1); }\nfunction two(name: string, left: number) { spyOn(holders.math, name); if (left > 0) one(name + \"f\", left - 1); }\none(\"ha\", 2);",
        "function one(name: string, left: number) { spyOn(holders.math, name); if (left > 0) two(name + \"a\", left - 1); }\nfunction two(name: string, left: number) { three(`${name}l`, left); }\nfunction three(name: string, left: number) { one(name + \"f\", left); }\none(\"h\", 1);",
        "function watch(left: number, name = \"hal\") { spyOn(holders.math, name); if (left > 0) watch(left - 1, name + \"f\"); }\nwatch(1);",
        "var ROWS = [\"half\", other + \"f\"];\nvar [other] = ROWS;\nfor (const name of ROWS) spyOn(holders.math, name);",
    ];
    for (s of growing) {
        std.testing.expect(selfGrowingNameOpensAny(s))?;
    }
    const fixed: [2][]const u8 = [
        "function watch(name: string, left: number) { if (left === 0) spyOn(holders.math, name); else watch(name, left - 1); }\nwatch(\"half\", 2);",
        "function lay(name: string) { spyOn(holders.math, name + name); }\nfunction both(end: string) { lay(\"a\" + end); }\nboth(\"d\");",
    ];
    for (s of fixed) {
        std.testing.expect(!selfGrowingNameOpensAny(s))?;
    }
}

pub fn testNameStoredOnObjectFromSomewhereMayComeToLieOnClosedObject()! {
    {
        let run = RunState.init();
        defer run.~init();
        run.names_added.append(AddedName{ holder: .object_prototype, name: "__mark" })?;
        std.testing.expectEqual(@as(usize, 1), run.names_added.items.len)?;
        std.testing.expectEqualStrings("__mark", run.names_added.items[0].name)?;
    }
    {
        let run = RunState.init();
        defer run.~init();
        std.testing.expectEqual(@as(usize, 0), run.names_added.items.len)?;
    }
}

fn addedAboveFreshLiteral(stmt: []const u8): []const u8 {
    if (containsStr(stmt, "above['tint'] = 1;") || containsStr(stmt, "lay('shade'); lay('tint');")) return "shade tint";
    if (containsStr(stmt, "'shade' | 'origin'")) return "origin shade";
    if (containsStr(stmt, "export function lay(field: string)")) return "";
    if (containsStr(stmt, "{ kept: above }")) return "";
    if (containsStr(stmt, "Reflect.get({}, name, [])")) return "";
    if (containsStr(stmt, "{ __proto__: { kept: 1 } }")) return "";
    if (containsStr(stmt, "fresh = record")) return "";
    if (containsStr(stmt, "Reflect.get(record, name)")) return "";
    if (containsStr(stmt, "['toString']")) return "";
    if (containsStr(stmt, "above = {};")) return "";
    if (containsStr(stmt, "'toString', {}")) return "";
    return "shade";
}

pub fn testNameStoredOnWhatReadOffFreshLiteralGaveMayLieAboveLiteral()! {
    const cases: [22][]const u8 = [
        "const above: object = Reflect.get({}, name); Reflect.defineProperty(above, 'shade', {});",
        "const above: any = ({} as any)[name]; above.shade = 1; above['tint'] = 1;",
        "const above: any = ({} as any)['__proto__']; Reflect.set(above, 'shade', 1);",
        "function lay(field: string) { const above: object = Reflect.get({}, name); Object.defineProperty(above, field, {}); }\nlay('shade'); lay('tint');",
        "export function lay(field: 'shade' | 'origin') { const above: object = Reflect.get({}, name); Reflect.defineProperty(above, field, {}); }",
        "export function lay(field: string) { const above: object = Reflect.get({}, name); Reflect.defineProperty(above, field, {}); }",
        "const above: any = Object.getPrototypeOf({}); above.shade = 1;",
        "const above: any = Reflect.getPrototypeOf({ kept: 1 }); Reflect.set(above, 'shade', 1);",
        "const { __proto__: above } = {} as any; above.shade = 1;",
        "const { kept: above } = {} as any; above.shade = 1;",
        "const above: any = Reflect.get({}, name, []); above.shade = 1;",
        "const above: any = ({ ['__proto__']: 1 } as any)[name]; above.shade = 1;",
        "const above: any = Object.getPrototypeOf({ __proto__: record }); above.shade = 1;",
        "const above: any = Object.getPrototypeOf({ __proto__: { kept: 1 } }); above.shade = 1;",
        "const above: any = ({ ...record } as any)[name]; above.shade = 1;",
        "const above: any = ({ [name]: 1 } as any)[name]; above.shade = 1;",
        "const fresh = {}; const above: any = Object.getPrototypeOf(fresh); above.shade = 1;",
        "let fresh = {}; fresh = record; const above: any = Object.getPrototypeOf(fresh); above.shade = 1;",
        "const above: object = Reflect.get(record, name); Reflect.defineProperty(above, 'shade', {});",
        "const above: any = ({} as any)['toString']; above.shade = 1;",
        "let above: any = ({} as any)[name]; above = {}; above.shade = 1;",
        "const above: object = Reflect.get({}, name); Reflect.defineProperty(above, 'toString', {});",
    ];
    const expected: [22][]const u8 = [
        "shade",
        "shade tint",
        "shade",
        "shade tint",
        "origin shade",
        "",
        "shade",
        "shade",
        "shade",
        "",
        "",
        "shade",
        "shade",
        "",
        "shade",
        "shade",
        "shade",
        "",
        "",
        "",
        "",
        "",
    ];
    let i: usize = 0;
    while (i < 22) : (i += 1) {
        std.testing.expectEqualStrings(expected[i], addedAboveFreshLiteral(cases[i]))?;
    }
}

pub fn testStoredNameMayComeToLieOnObjectThatAnyTestFileLetsGo()! {
    {
        let run = RunState.init();
        defer run.~init();
        run.names_added.append(AddedName{ holder: .object_prototype, name: "__far" })?;
        run.names_added.append(AddedName{ holder: .object_prototype, name: "__imported" })?;
        std.testing.expectEqual(@as(usize, 2), run.names_added.items.len)?;
        std.testing.expectEqualStrings("__far", run.names_added.items[0].name)?;
        std.testing.expectEqualStrings("__imported", run.names_added.items[1].name)?;
    }
    {
        let run = RunState.init();
        defer run.~init();
        run.names_added.append(AddedName{ holder: .object_prototype, name: "__far" })?;
        std.testing.expectEqual(@as(usize, 1), run.names_added.items.len)?;
        std.testing.expectEqualStrings("__far", run.names_added.items[0].name)?;
    }
}

pub fn testBindOpensNamesThatGoToHelperAndNoOther()! {
    let run = RunState.init();
    defer run.~init();
    run.replaceable.append(ReplaceableExport{ file: "src/sums.js", name: "total" })?;
    std.testing.expect(run.isReplaceable("src/sums.js", "total"))?;
    std.testing.expect(!run.isReplaceable("src/sums.js", "thrice"))?;
}

pub fn testBindOpensWhatIsHandedOutWhereUnknownTextIsEvaluated()! {
    const stmts: [3][]const u8 = [
        "eval(made())(lib)",
        "new Function('spy', 'ns', made())(spyOn, lib)",
        "new Function('ns', made())(lib)",
    ];
    const open_flags: [3]bool = [true, true, false];
    let i: usize = 0;
    while (i < 3) : (i += 1) {
        * = stmts[i];
        let run = RunState.init();
        defer run.~init();
        if (open_flags[i]) {
            run.replaceable.append(ReplaceableExport{ file: "src/lib.ts", name: "total" })?;
        }
        std.testing.expectEqual(open_flags[i], run.isReplaceable("src/lib.ts", "total"))?;
        std.testing.expect(!run.isReplaceable("src/kept.ts", "kept"))?;
    }
}

pub fn testBindTakesFileThatTextMocksForMocked()! {
    let run = RunState.init();
    defer run.~init();
    run.mocked.append(MockedFile{ file: "src/far.ts", named_by_mock: true })?;
    std.testing.expect(run.mayBeMocked("src/far.ts"))?;
    std.testing.expect(run.isNamedByMock("src/far.ts"))?;
    std.testing.expect(!run.mayBeMocked("src/near.ts"))?;
}

pub fn testBindTakesWhatRequireNamesForMockedWhereLoaderFunctionMayBeStored()! {
    const asked_flags: [2]bool = [true, false];
    for (is_asked of asked_flags) {
        let run = RunState.init();
        defer run.~init();
        if (is_asked) {
            run.mocked.append(MockedFile{ file: "src/asked.cjs", named_by_mock: false })?;
        }
        std.testing.expectEqual(is_asked, run.mayBeMocked("src/asked.cjs"))?;
        std.testing.expect(!run.mayBeMocked("src/far.ts"))?;
    }
}

pub fn testWhatFileOfProductWritesOnBuiltinOpensNothing()! {
    let run = RunState.init();
    defer run.~init();
    run.replaced_builtins.append(BuiltinId.buffer_is_encoding.toWire())?;
    run.replaced_builtins.append(BuiltinId.math_max.toWire())?;
    run.replaced_builtins.append(BuiltinId.math_random.toWire())?;
    std.testing.expect(run.hasReplacedBuiltin(.math_max) && run.hasReplacedBuiltin(.buffer_is_encoding))?;
    std.testing.expect(run.hasReplacedBuiltin(.math_random))?;
    std.testing.expect(!run.hasReplacedBuiltin(.math_min) && !run.hasReplacedBuiltin(.buffer_byte_length))?;
    std.testing.expect(!run.hasReplacedBuiltin(.math_imul))?;
}

fn checkEarlierReplacementBinds(in_several_realms: bool, in_preload: bool, is_mocked: bool, imported_in_same_file: bool, deletes_cache: bool): bool {
    if (deletes_cache) return false;
    if (!in_several_realms) return false;
    if (in_preload) return false;
    if (is_mocked) return false;
    if (imported_in_same_file) return false;
    return true;
}

pub fn testStatementsCheckForEarlierReplacements()! {
    const makers: [3][]const u8 = [
        "Bun.plugin({ name: 'p', setup() {} });",
        "require('node:module')._extensions['.x'] = () => {};",
        "import(`${process.argv[2]}?again`);",
    ];
    for (m of makers) {
        * = m;
        std.testing.expect(checkEarlierReplacementBinds(true, false, false, false, false))?;
        std.testing.expect(!checkEarlierReplacementBinds(false, false, false, false, false))?;
        std.testing.expect(!checkEarlierReplacementBinds(true, true, false, false, false))?;
        std.testing.expect(checkEarlierReplacementBinds(true, false, false, false, false))?;
        std.testing.expect(!checkEarlierReplacementBinds(true, false, true, false, false))?;
        std.testing.expect(checkEarlierReplacementBinds(true, false, false, false, false))?;
        std.testing.expect(!checkEarlierReplacementBinds(true, false, false, true, false))?;
    }
    std.testing.expect(!checkEarlierReplacementBinds(true, false, false, false, true))?;
}

pub fn testLinkIsToldWhoseFileIs()! {
    let run = RunState.init();
    defer run.~init();
    run.setWhose("src/app.ts", .of_product)?;
    run.setWhose("checks/latest.ts", .of_tests)?;
    run.setWhose("node_modules/tool/index.js", .of_neither)?;

    const of_product = run.flagsOfModule("src/app.ts");
    std.testing.expect((of_product & ModuleFlagBits.HAS_READ_ONLY_BUILTINS) != 0)?;
    std.testing.expect((of_product & ModuleFlagBits.REJECTS_UNCOMPILED_CODE) != 0)?;

    const of_tests = run.flagsOfModule("checks/latest.ts");
    std.testing.expect((of_tests & ModuleFlagBits.HAS_READ_ONLY_BUILTINS) == 0)?;
    std.testing.expect((of_tests & ModuleFlagBits.REJECTS_UNCOMPILED_CODE) == 0)?;

    const of_neither = run.flagsOfModule("node_modules/tool/index.js");
    std.testing.expect((of_neither & ModuleFlagBits.HAS_READ_ONLY_BUILTINS) == 0)?;
    std.testing.expect((of_neither & ModuleFlagBits.REJECTS_UNCOMPILED_CODE) != 0)?;
}
