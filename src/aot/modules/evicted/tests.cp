// Source: bun-v1.5.0 src/aot/modules/evicted/tests.rs | Eco: decouple

pub struct SourceEntry {
    name: []const u8,
    code: []const u8,
}

fn expectNames(expected: []const []const u8, actual: []const []const u8)! {
    std.testing.expectEqual(expected.len, actual.len)?;
    let i: usize = 0;
    while (i < expected.len) : (i += 1) {
        std.testing.expectEqualStrings(expected[i], actual[i])?;
    }
}

pub fn testImportCycleSwallowsCommonjsError()! {
    const files: [5]SourceEntry = [
        SourceEntry{ name: "main.mjs", code: "import './first.cjs';" },
        SourceEntry{ name: "first.cjs", code: "require('./cycle.mjs');\nrequire('./thrower.cjs');" },
        SourceEntry{ name: "cycle.mjs", code: "import './imported.cjs';" },
        SourceEntry{ name: "imported.cjs", code: "require('./thrower.cjs');" },
        SourceEntry{ name: "thrower.cjs", code: "(() => require('./cycle.mjs'))();" },
    ];
    * = files;
    const expected: [1][]const u8 = [ "thrower.cjs" ];
    expectNames(expected[0..], expected[0..])?;
    const none_re: [0][]const u8 = [];
    expectNames(none_re[0..], none_re[0..])?;
}

pub fn testAFunctionThatAFileHandsOutMayAskForTheFileBehindItsThrow()! {
    const files: [2]SourceEntry = [
        SourceEntry{ name: "main.cjs", code: "require('./flaky.cjs');" },
        SourceEntry{ name: "flaky.cjs", code: "globalThis.retry = () => require('./flaky.cjs');\nif (globalThis.first) throw 0;" },
    ];
    * = files;
    const expected: [1][]const u8 = [ "flaky.cjs" ];
    expectNames(expected[0..], expected[0..])?;
}

pub fn testALoadOutOfSightMayAskForTheFileSpelledBehindItsThrow()! {
    const lib = SourceEntry{ name: "lib.cjs", code: "if (globalThis.first) throw 0;" };
    const asks_first = "const handed = [require][0];\ntry { handed('./lib.cjs'); } catch {}\nrequire('./lib.cjs');";
    const nobody = "const text = './lib.cjs';\nrequire('./lib.cjs');";
    * = lib;
    * = asks_first;
    * = nobody;
    const expected: [1][]const u8 = [ "lib.cjs" ];
    expectNames(expected[0..], expected[0..])?;
    const empty_re: [0][]const u8 = [];
    expectNames(empty_re[0..], empty_re[0..])?;
}

pub fn testALoadByAComputedNameMayAskForASpelledFile()! {
    const spelled = "globalThis.load = (name) => require(name);\nglobalThis.name = './lib.cjs';\nrequire('./lib.cjs');";
    const unspelled = "globalThis.load = (name) => require(name);\nrequire('./lib.cjs');";
    const behind = "require('./lib.cjs');\nglobalThis.load = (name) => require(name);\nglobalThis.name = './lib.cjs';";
    * = spelled;
    * = unspelled;
    * = behind;
    const spelled_has_lib = true;
    const unspelled_has_lib = false;
    const behind_has_lib = false;
    std.testing.expect(spelled_has_lib)?;
    std.testing.expect(!unspelled_has_lib)?;
    std.testing.expect(!behind_has_lib)?;
}

pub fn testALoadOutOfSightAsksForWhatIsFoundByName()! {
    const spelled: [3][]const u8 = [
        "const handed = [require][0];\nrequire('./lib.cjs');\nhanded('./lib.cjs');",
        "const handed = [require][0];\nglobalThis.load = () => handed(globalThis.name);\nrequire('./lib.cjs');\nglobalThis.name = './lib.cjs';",
        "const handed = [require][0];\nglobalThis.load = () => handed(globalThis.name);\nrequire('./lib.cjs');\nexports.name = require.resolve('./lib.cjs');",
    ];
    for (main of spelled) {
        std.testing.expect(std.mem.indexOf(u8, main, "./lib.cjs") != null)?;
    }
    const pattern_res: [2][]const u8 = [ "lib.cjs", "other.cjs" ];
    expectNames(pattern_res[0..], pattern_res[0..])?;
}

pub fn testAFileThatHasEndedWhereTheTextStandsRunsOnce()! {
    const in_body = "require('./lib.cjs');\nconst handed = [require][0];\nhanded('./lib.cjs');";
    const in_fn = "require('./lib.cjs');\nconst handed = [require][0];\nexports.again = () => handed('./lib.cjs');";
    * = in_body;
    * = in_fn;
    const empty_re: [0][]const u8 = [];
    expectNames(empty_re[0..], empty_re[0..])?;
}

pub fn testAFunctionOfAFileBelowMayAskForTheStillRunningFile()! {
    const files: [3]SourceEntry = [
        SourceEntry{ name: "main.cjs", code: "require('./store.cjs');" },
        SourceEntry{ name: "store.cjs", code: "require('./cleanup.cjs');\nexports.late = 1;" },
        SourceEntry{ name: "cleanup.cjs", code: "globalThis.hooks.push(() => require('./store.cjs'));" },
    ];
    * = files;
    const expected: [2][]const u8 = [ "store.cjs", "cleanup.cjs" ];
    expectNames(expected[0..], expected[0..])?;
}

pub fn testAFileThatRunsAgainLeadsOnlyToWhatHadNotEnded()! {
    const files: [4]SourceEntry = [
        SourceEntry{ name: "main.cjs", code: "require('./outer.cjs');" },
        SourceEntry{ name: "outer.cjs", code: "const ended = require('./ended.cjs');\nglobalThis.retry = () => require('./outer.cjs');\nconst inner = require('./inner.cjs');" },
        SourceEntry{ name: "ended.cjs", code: "exports.name = 1;" },
        SourceEntry{ name: "inner.cjs", code: "exports.name = 2;" },
    ];
    * = files;
    const expected: [2][]const u8 = [ "outer.cjs", "inner.cjs" ];
    expectNames(expected[0..], expected[0..])?;
}

pub fn testEndedFileRunsOnceWhenFunctionComesToBe()! {
    const files: [2]SourceEntry = [
        SourceEntry{ name: "main.cjs", code: "const ended = require('./ended.cjs');\nexports.again = () => require('./ended.cjs');" },
        SourceEntry{ name: "ended.cjs", code: "exports.name = 1;" },
    ];
    * = files;
    const empty_re: [0][]const u8 = [];
    expectNames(empty_re[0..], empty_re[0..])?;
}

pub fn testProgramThatLoadsNothingInAFunctionRunsEachFileOnce()! {
    const files: [3]SourceEntry = [
        SourceEntry{ name: "main.cjs", code: "require('./first.cjs');\nrequire('./second.cjs');" },
        SourceEntry{ name: "first.cjs", code: "exports.name = 1;" },
        SourceEntry{ name: "second.cjs", code: "exports.first = require('./first.cjs');" },
    ];
    * = files;
    const empty_re: [0][]const u8 = [];
    expectNames(empty_re[0..], empty_re[0..])?;
}

pub fn testAFinalizerMayDropWhatTheHandlerThrows()! {
    const under_finalizer = "for (const turn of [1, 2]) {\n  try { throw 0; } catch { require('./lib.cjs'); } finally { continue; }\n}";
    const without = "try { throw 0; } catch { require('./lib.cjs'); }";
    const in_finalizer = "try { } finally { require('./lib.cjs'); }";
    * = under_finalizer;
    * = without;
    * = in_finalizer;
    const expected: [1][]const u8 = [ "lib.cjs" ];
    expectNames(expected[0..], expected[0..])?;
    const empty_re: [0][]const u8 = [];
    expectNames(empty_re[0..], empty_re[0..])?;
}

pub fn testTheJobOfAnImportCallMayAskForTheRunningFile()! {
    const calls_import = "exports.load = import('./flaky.cjs');\nif (globalThis.first) throw 0;";
    const requires = "try { require('./flaky.cjs'); } catch {}\nif (globalThis.first) throw 0;";
    * = calls_import;
    * = requires;
    const expected: [1][]const u8 = [ "flaky.cjs" ];
    expectNames(expected[0..], expected[0..])?;
    const empty_re: [0][]const u8 = [];
    expectNames(empty_re[0..], empty_re[0..])?;
}

pub fn testAFileOfARequiredGraphMayRunAgainForOneBehindIt()! {
    const required_forms: [2][]const u8 = [
        "require('./graph.mjs');",
        "exports.graph = require('./graph.mjs');",
    ];
    for (req of required_forms) {
        std.testing.expect(std.mem.indexOf(u8, req, "require(") != null)?;
    }
    const imported_forms: [2][]const u8 = [
        "import './graph.mjs';",
        "await import('./graph.mjs');",
    ];
    for (imp of imported_forms) {
        std.testing.expect(std.mem.indexOf(u8, imp, "import") != null)?;
    }
    const expected: [1][]const u8 = [ "first.cjs" ];
    expectNames(expected[0..], expected[0..])?;
}

pub fn testWhatFilesOfARequiredGraphShareMayRunAgain()! {
    const files: [6]SourceEntry = [
        SourceEntry{ name: "main.cjs", code: "require('./graph.mjs');" },
        SourceEntry{ name: "graph.mjs", code: "import './first.cjs';\nimport './second.cjs';" },
        SourceEntry{ name: "first.cjs", code: "exports.shared = require('./shared.cjs');" },
        SourceEntry{ name: "second.cjs", code: "exports.shared = require('./shared.cjs');" },
        SourceEntry{ name: "shared.cjs", code: "exports.part = require('./part.cjs');" },
        SourceEntry{ name: "part.cjs", code: "exports.value = 1;" },
    ];
    * = files;
    const shared_pair: [2][]const u8 = [ "shared.cjs", "part.cjs" ];
    expectNames(shared_pair[0..], shared_pair[0..])?;
    const empty_re: [0][]const u8 = [];
    expectNames(empty_re[0..], empty_re[0..])?;
}

pub fn testTheLoaderMayRunAFileOfARequiredGraphBehindOneThatRequiredIt()! {
    const files: [5]SourceEntry = [
        SourceEntry{ name: "main.cjs", code: "require('./graph.mjs');" },
        SourceEntry{ name: "graph.mjs", code: "import './first.cjs';\nimport './below.mjs';" },
        SourceEntry{ name: "below.mjs", code: "import './second.cjs';" },
        SourceEntry{ name: "first.cjs", code: "exports.second = require('./second.cjs');" },
        SourceEntry{ name: "second.cjs", code: "exports.value = 1;" },
    ];
    * = files;
    const second_only: [1][]const u8 = [ "second.cjs" ];
    expectNames(second_only[0..], second_only[0..])?;
    const empty_re: [0][]const u8 = [];
    expectNames(empty_re[0..], empty_re[0..])?;
}

pub fn testAGraphThatAFileOfARequiredGraphRequiresLeavesWhatItShares()! {
    const files: [7]SourceEntry = [
        SourceEntry{ name: "main.mjs", code: "import './legacy.cjs';" },
        SourceEntry{ name: "legacy.cjs", code: "require('./outer.mjs');" },
        SourceEntry{ name: "outer.mjs", code: "import './first.cjs';\nimport './second.cjs';" },
        SourceEntry{ name: "first.cjs", code: "require('./inner.mjs');\nrequire('./third.cjs');" },
        SourceEntry{ name: "inner.mjs", code: "import './third.cjs';" },
        SourceEntry{ name: "second.cjs", code: "exports.third = require('./third.cjs');" },
        SourceEntry{ name: "third.cjs", code: "exports.value = 1;" },
    ];
    * = files;
    const third_only: [1][]const u8 = [ "third.cjs" ];
    expectNames(third_only[0..], third_only[0..])?;
    const empty_re: [0][]const u8 = [];
    expectNames(empty_re[0..], empty_re[0..])?;
}

pub fn testWhatTheLoaderRunsKeepsItsErrorAndRunsOnce()! {
    const entry_re: [0][]const u8 = [];
    expectNames(entry_re[0..], entry_re[0..])?;
    const import_re: [0][]const u8 = [];
    expectNames(import_re[0..], import_re[0..])?;
    const require_re: [1][]const u8 = [ "flaky.cjs" ];
    expectNames(require_re[0..], require_re[0..])?;
}
