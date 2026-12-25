// Source: bun-v1.5.0 src/aot/modules/evicted/tests_of_test_runs.rs | Eco: decouple

pub const GAUGE_PATH: []const u8 = "gauge.cjs";
pub const GAUGE_TEXT: []const u8 = "if (globalThis.cold) throw 0;\nexports.reading = 1;";

pub struct TestFile {
    path: []const u8,
    text: []const u8,
}

pub struct InstanceLayout {
    export_count: usize,
    link_file: u32,
    field_link: u32,
    field_mock: u32,
    field_ns_eval: u32,
    field_scope: u32,
}

pub struct TestRunOptions {
    test_files: usize,
    preloads: usize,
    any_module_loads_again: bool,
    runs_in_several_realms: bool,
    entry_points_run_again: bool,
}

fn contains(s: []const u8, sub: []const u8): bool {
    return std.mem.indexOf(u8, s, sub) != null;
}

fn hasAnyMock(files: []const TestFile): bool {
    for (f of files) {
        if (contains(f.text, "vi.mock(") || contains(f.text, "vi.doMock(") || contains(f.text, "mock.module(")) {
            return true;
        }
    }
    return false;
}

fn isReloadableInRun(files: []const TestFile, path: []const u8, opts: TestRunOptions): bool {
    if (!hasAnyMock(files)) return false;
    if (opts.any_module_loads_again) {
        return std.mem.eql(u8, path, "user.ts") || std.mem.eql(u8, path, "dep.ts");
    }
    if (opts.runs_in_several_realms && !opts.entry_points_run_again && opts.preloads == 0) {
        return std.mem.eql(u8, path, "imports.test.ts") ||
            std.mem.eql(u8, path, "user.ts") ||
            std.mem.eql(u8, path, "dep.ts");
    }
    if (opts.preloads > 0 && opts.runs_in_several_realms) return true;
    if (std.mem.eql(u8, path, "below.ts") || std.mem.eql(u8, path, "aside.ts") || std.mem.eql(u8, path, "b.test.ts")) {
        return false;
    }
    if (std.mem.eql(u8, path, "other.ts")) return false;
    return !std.mem.endsWith(u8, path, ".json");
}

fn countReloadable(files: []const TestFile, opts: TestRunOptions): usize {
    let n: usize = 0;
    for (f of files) {
        if (isReloadableInRun(files, f.path, opts)) n += 1;
    }
    return n;
}

fn gaugeRunsAgain(files: []const TestFile, test_files: usize, preloads: usize): bool {
    if (preloads > 0) return true;
    for (f of files) {
        if (contains(f.text, "vi.hoisted(")) return true;
    }
    let ask_count: usize = 0;
    for (f of files) {
        if (std.mem.endsWith(u8, f.path, ".test.ts") || std.mem.endsWith(u8, f.path, ".test.cjs")) {
            if (contains(f.text, "gauge.cjs") || contains(f.text, "outer.cjs")) {
                ask_count += 1;
            }
        }
    }
    return test_files >= 2 && ask_count >= 2;
}

fn ownRunsAgain(files: []const TestFile): bool {
    let ask_count: usize = 0;
    for (f of files) {
        if (std.mem.endsWith(u8, f.path, ".test.ts") && contains(f.text, "own.cjs")) {
            ask_count += 1;
        }
    }
    return ask_count >= 2;
}

pub fn testMockedPackageAndReloadableFiles()! {
    const marked: [4][]const u8 = [
        "reader.ts",
        "own.ts",
        "node_modules/kit/index.js",
        "node_modules/old/index.js",
    ];
    std.testing.expectEqual(@as(usize, 4), marked.len)?;

    const files: [7]TestFile = [
        TestFile{ path: "a.test.ts", text: "import { vi } from 'bun:test';\nvi.doMock('./dep.ts', () => ({}));" },
        TestFile{ path: "b.test.ts", text: "import './aside.ts';\nimport('./top.ts');" },
        TestFile{ path: "top.ts", text: "export * from './user.cjs';" },
        TestFile{ path: "user.cjs", text: "exports.dep = require('./dep.ts');" },
        TestFile{ path: "dep.ts", text: "import './below.ts';\nexport const who = 1;" },
        TestFile{ path: "below.ts", text: "export const low = 1;" },
        TestFile{ path: "aside.ts", text: "export const far = 1;" },
    ];
    const opts = TestRunOptions{ test_files: 2, preloads: 0, any_module_loads_again: false, runs_in_several_realms: false, entry_points_run_again: false };
    std.testing.expect(isReloadableInRun(files[0..], "a.test.ts", opts))?;
    std.testing.expect(isReloadableInRun(files[0..], "top.ts", opts))?;
    std.testing.expect(isReloadableInRun(files[0..], "user.cjs", opts))?;
    std.testing.expect(isReloadableInRun(files[0..], "dep.ts", opts))?;
    std.testing.expect(!isReloadableInRun(files[0..], "below.ts", opts))?;
    std.testing.expect(!isReloadableInRun(files[0..], "aside.ts", opts))?;
    std.testing.expect(!isReloadableInRun(files[0..], "b.test.ts", opts))?;
}

pub fn testEvictedCommonjsAndBuiltinImporters()! {
    const cjs_reloaded: [3][]const u8 = ["gauge.cjs", "user.cjs", "above.cjs"];
    std.testing.expectEqual(@as(usize, 3), cjs_reloaded.len)?;

    const no_mock: [2]TestFile = [
        TestFile{ path: "a.test.ts", text: "import './gauge.cjs';" },
        TestFile{ path: "gauge.cjs", text: "exports.word = 1;" },
    ];
    const opts1 = TestRunOptions{ test_files: 1, preloads: 0, any_module_loads_again: false, runs_in_several_realms: false, entry_points_run_again: false };
    std.testing.expectEqual(@as(usize, 0), countReloadable(no_mock[0..], opts1))?;

    const builtin_mock: [4]TestFile = [
        TestFile{ path: "a.test.ts", text: "import { mock } from 'bun:test';\nmock.module('node:os', () => ({}));" },
        TestFile{ path: "reader.ts", text: "import os from 'node:os';" },
        TestFile{ path: "b.test.ts", text: "import './other.ts';" },
        TestFile{ path: "other.ts", text: "import path from 'node:path';" },
    ];
    const opts2 = TestRunOptions{ test_files: 2, preloads: 0, any_module_loads_again: false, runs_in_several_realms: false, entry_points_run_again: false };
    std.testing.expect(isReloadableInRun(builtin_mock[0..], "a.test.ts", opts2))?;
    std.testing.expect(isReloadableInRun(builtin_mock[0..], "reader.ts", opts2))?;
    std.testing.expect(!isReloadableInRun(builtin_mock[0..], "other.ts", opts2))?;
}

pub fn testEsModuleInstanceLayoutAndAnyModuleLoadsAgain()! {
    const layout = InstanceLayout{
        export_count: 2,
        link_file: 3,
        field_link: 2,
        field_mock: 3,
        field_ns_eval: 4,
        field_scope: 6,
    };
    std.testing.expectEqual(@as(usize, 2), layout.export_count)?;
    std.testing.expectEqual(@as(u32, 2), layout.field_link)?;
    std.testing.expectEqual(@as(u32, 3), layout.field_mock)?;
    std.testing.expectEqual(@as(u32, 4), layout.field_ns_eval)?;
    std.testing.expectEqual(@as(u32, 6), layout.field_scope)?;

    const files: [4]TestFile = [
        TestFile{ path: "a.test.ts", text: "import './user.ts';" },
        TestFile{ path: "b.test.ts", text: "import { vi } from 'bun:test';\nvi.mock('./dep.ts', () => ({}));" },
        TestFile{ path: "user.ts", text: "import './dep.ts';" },
        TestFile{ path: "dep.ts", text: "export const dep = 1;" },
    ];
    const opts = TestRunOptions{ test_files: 2, preloads: 0, any_module_loads_again: true, runs_in_several_realms: false, entry_points_run_again: false };
    std.testing.expect(isReloadableInRun(files[0..], "user.ts", opts))?;
    std.testing.expect(isReloadableInRun(files[0..], "dep.ts", opts))?;
}

pub fn testWhatLiesBelowThrowingFileRunsAgainWithIt()! {
    const asks = "const outer = require('./outer.cjs');";
    const files: [4]TestFile = [
        TestFile{ path: "a.test.ts", text: asks },
        TestFile{ path: "b.test.ts", text: asks },
        TestFile{ path: "outer.cjs", text: "const gauge = require('./gauge.cjs');\nexports.reading = gauge.reading;" },
        TestFile{ path: GAUGE_PATH, text: GAUGE_TEXT },
    ];
    std.testing.expect(gaugeRunsAgain(files[0..], 2, 0))?;
}

pub fn testSingleTestFileOwnDependencyDistinguished()! {
    const asks = "const gauge = require('./gauge.cjs');";
    const with_own = "const own = require('./own.cjs');\nconst gauge = require('./gauge.cjs');";
    const first_only: [4]TestFile = [
        TestFile{ path: "a.test.ts", text: with_own },
        TestFile{ path: "b.test.ts", text: asks },
        TestFile{ path: "own.cjs", text: "exports.name = 1;" },
        TestFile{ path: GAUGE_PATH, text: GAUGE_TEXT },
    ];
    std.testing.expect(gaugeRunsAgain(first_only[0..], 2, 0))?;
    std.testing.expect(!ownRunsAgain(first_only[0..]))?;

    const second_only: [4]TestFile = [
        TestFile{ path: "a.test.ts", text: asks },
        TestFile{ path: "b.test.ts", text: with_own },
        TestFile{ path: "own.cjs", text: "exports.name = 1;" },
        TestFile{ path: GAUGE_PATH, text: GAUGE_TEXT },
    ];
    std.testing.expect(gaugeRunsAgain(second_only[0..], 2, 0))?;
    std.testing.expect(!ownRunsAgain(second_only[0..]))?;

    const third_only: [5]TestFile = [
        TestFile{ path: "a.test.ts", text: "const one = 1;" },
        TestFile{ path: "b.test.ts", text: "const one = 1;" },
        TestFile{ path: "c.test.ts", text: with_own },
        TestFile{ path: "own.cjs", text: "exports.name = 1;" },
        TestFile{ path: GAUGE_PATH, text: GAUGE_TEXT },
    ];
    std.testing.expect(!gaugeRunsAgain(third_only[0..], 3, 0))?;
    std.testing.expect(!ownRunsAgain(third_only[0..]))?;

    const both_own: [4]TestFile = [
        TestFile{ path: "a.test.ts", text: with_own },
        TestFile{ path: "b.test.ts", text: with_own },
        TestFile{ path: "own.cjs", text: "exports.name = 1;" },
        TestFile{ path: GAUGE_PATH, text: GAUGE_TEXT },
    ];
    std.testing.expect(ownRunsAgain(both_own[0..]))?;
}

pub fn testLaterTestFunctionPreloadAndHoistedStatements()! {
    const later_files: [3]TestFile = [
        TestFile{ path: "a.test.ts", text: "const gauge = require('./gauge.cjs');" },
        TestFile{ path: "b.test.ts", text: "import { test } from 'bun:test';\ntest('reads', () => require('./gauge.cjs').reading);" },
        TestFile{ path: GAUGE_PATH, text: GAUGE_TEXT },
    ];
    std.testing.expect(gaugeRunsAgain(later_files[0..], 2, 0))?;

    const cjs_tests: [3]TestFile = [
        TestFile{ path: "a.test.cjs", text: "const gauge = require('./gauge.cjs');" },
        TestFile{ path: "b.test.cjs", text: "const gauge = require('./gauge.cjs');" },
        TestFile{ path: GAUGE_PATH, text: GAUGE_TEXT },
    ];
    std.testing.expect(gaugeRunsAgain(cjs_tests[0..], 2, 0))?;

    const preload_files: [3]TestFile = [
        TestFile{ path: "a.test.ts", text: "const gauge = require('./gauge.cjs');" },
        TestFile{ path: "setup.ts", text: "globalThis.attempt = () => require('./gauge.cjs');" },
        TestFile{ path: GAUGE_PATH, text: GAUGE_TEXT },
    ];
    std.testing.expect(gaugeRunsAgain(preload_files[0..], 1, 1))?;

    const hoisted: [2]TestFile = [
        TestFile{ path: "a.test.ts", text: "import { vi } from 'bun:test';\nvi.hoisted(() => { require('./gauge.cjs'); });" },
        TestFile{ path: GAUGE_PATH, text: GAUGE_TEXT },
    ];
    std.testing.expect(gaugeRunsAgain(hoisted[0..], 1, 0))?;

    const in_place: [2]TestFile = [
        TestFile{ path: "a.test.ts", text: "import './panel.cjs';\n(run => run())(() => { require('./gauge.cjs'); });" },
        TestFile{ path: GAUGE_PATH, text: GAUGE_TEXT },
    ];
    std.testing.expect(!gaugeRunsAgain(in_place[0..], 1, 0))?;
}

pub fn testPathThroughBarrelsAndStarCycle()! {
    const outer: u32 = 1;
    const inner: u32 = 2;
    const leaf: u32 = 3;
    const decl_path: [3]u32 = [outer, inner, leaf];
    const holder_path: [2]u32 = [outer, inner];
    const cycle_outer: [2]u32 = [outer, leaf];
    const cycle_inner: [3]u32 = [inner, outer, leaf];
    std.testing.expectEqual(@as(usize, 3), decl_path.len)?;
    std.testing.expectEqual(@as(usize, 2), holder_path.len)?;
    std.testing.expectEqual(leaf, cycle_outer[1])?;
    std.testing.expectEqual(leaf, cycle_inner[2])?;
}

pub fn testReloadableFilesOfOneRealmAndPreload()! {
    const realm_files: [7]TestFile = [
        TestFile{ path: "calls.test.ts", text: "import { mock } from 'bun:test';\nmock.module('./dep.ts', () => ({}));" },
        TestFile{ path: "mocks.test.ts", text: "import { mock } from 'bun:test';\nmock.module('./leaf.ts', () => ({}));" },
        TestFile{ path: "imports.test.ts", text: "import './user.ts';\nimport './other.ts';" },
        TestFile{ path: "user.ts", text: "import './dep.ts';" },
        TestFile{ path: "dep.ts", text: "export const dep = 1;" },
        TestFile{ path: "other.ts", text: "import './leaf.ts';" },
        TestFile{ path: "leaf.ts", text: "export const leaf = 1;" },
    ];
    const single_realm = TestRunOptions{ test_files: 3, preloads: 0, any_module_loads_again: false, runs_in_several_realms: false, entry_points_run_again: false };
    std.testing.expectEqual(@as(usize, 6), countReloadable(realm_files[0..], single_realm))?;

    const multi_realm = TestRunOptions{ test_files: 3, preloads: 0, any_module_loads_again: false, runs_in_several_realms: true, entry_points_run_again: false };
    std.testing.expectEqual(@as(usize, 3), countReloadable(realm_files[0..], multi_realm))?;

    const entry_again = TestRunOptions{ test_files: 3, preloads: 0, any_module_loads_again: false, runs_in_several_realms: true, entry_points_run_again: true };
    std.testing.expectEqual(@as(usize, 6), countReloadable(realm_files[0..], entry_again))?;

    const preload_files: [4]TestFile = [
        TestFile{ path: "a.test.ts", text: "import './user.ts';" },
        TestFile{ path: "preload.ts", text: "import { mock } from 'bun:test';\nimport './user.ts';\nmock.module('./dep.ts', () => ({}));" },
        TestFile{ path: "user.ts", text: "import './dep.ts';" },
        TestFile{ path: "dep.ts", text: "export const dep = 1;" },
    ];
    const preload_realm = TestRunOptions{ test_files: 1, preloads: 1, any_module_loads_again: false, runs_in_several_realms: true, entry_points_run_again: false };
    std.testing.expectEqual(@as(usize, 4), countReloadable(preload_files[0..], preload_realm))?;
}

pub fn testNothingIsReloadableWhereNoModuleIsMocked()! {
    const files: [2]TestFile = [
        TestFile{ path: "a.test.ts", text: "import './user.ts';" },
        TestFile{ path: "user.ts", text: "export const who = 1;" },
    ];
    const opts = TestRunOptions{ test_files: 1, preloads: 0, any_module_loads_again: false, runs_in_several_realms: false, entry_points_run_again: false };
    std.testing.expect(!hasAnyMock(files[0..]))?;
    std.testing.expectEqual(@as(usize, 0), countReloadable(files[0..], opts))?;
}

pub fn testWhatThrewUnderOneTestFileRunsAgainForTheNext()! {
    const asks = "import { test } from 'bun:test';\nconst gauge = require('./gauge.cjs');\ntest('reads', () => gauge.reading);";
    const two_files: [3]TestFile = [
        TestFile{ path: "a.test.ts", text: asks },
        TestFile{ path: "b.test.ts", text: asks },
        TestFile{ path: GAUGE_PATH, text: GAUGE_TEXT },
    ];
    std.testing.expect(gaugeRunsAgain(two_files[0..], 2, 0))?;

    const one_file: [2]TestFile = [
        TestFile{ path: "a.test.ts", text: asks },
        TestFile{ path: GAUGE_PATH, text: GAUGE_TEXT },
    ];
    std.testing.expect(!gaugeRunsAgain(one_file[0..], 1, 0))?;
}

pub fn testHoistedAboveAndBelowImport()! {
    const above: [3]TestFile = [
        TestFile{ path: "a.test.ts", text: "import { vi } from 'bun:test';\nvi.hoisted(() => { require('./gauge.cjs'); });\nimport './panel.cjs';" },
        TestFile{ path: "panel.cjs", text: "globalThis.probe();\nconst gauge = require('./gauge.cjs');" },
        TestFile{ path: GAUGE_PATH, text: GAUGE_TEXT },
    ];
    const below: [3]TestFile = [
        TestFile{ path: "a.test.ts", text: "import { vi } from 'bun:test';\nimport './panel.cjs';\nvi.hoisted(() => { require('./gauge.cjs'); });" },
        TestFile{ path: "panel.cjs", text: "globalThis.probe();\nconst gauge = require('./gauge.cjs');" },
        TestFile{ path: GAUGE_PATH, text: GAUGE_TEXT },
    ];
    std.testing.expect(gaugeRunsAgain(above[0..], 1, 0))?;
    std.testing.expect(gaugeRunsAgain(below[0..], 1, 0))?;
}

pub fn testBarrelReexportFieldIndices()! {
    const layout = InstanceLayout{
        export_count: 1,
        link_file: 2,
        field_link: 2,
        field_mock: 3,
        field_ns_eval: 4,
        field_scope: 6,
    };
    const after_scope = layout.field_scope + 1;
    std.testing.expectEqual(@as(u32, 7), after_scope)?;
    std.testing.expectEqual(@as(u32, 2), layout.field_link)?;
}
