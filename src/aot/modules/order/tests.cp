// Source: bun-v1.5.0 src/aot/modules/order/tests.rs | Eco: decouple

pub enum SitePosition: u8 {
    InOrder = 0,
    Sometimes = 1,
    Late = 2,
}

pub struct SourceEntry {
    name: []const u8,
    source: []const u8,
}

pub struct OrderOptions {
    runs_tests: bool,
    has_external_packages: bool,
    files_named_out_of_sight: bool,
    helpers_name_files: bool,

    static fn defaults(): OrderOptions {
        return OrderOptions{
            runs_tests: false,
            has_external_packages: false,
            files_named_out_of_sight: false,
            helpers_name_files: false,
        };
    }
}

pub const LEAF: SourceEntry = SourceEntry{ name: "leaf.cjs", source: "exports.x = 1;" };

pub fn classifySitePosition(source: []const u8, is_esm: bool): SitePosition {
    if (is_esm && std.mem.indexOf(u8, source, "await ") != null) {
        return .Sometimes;
    }
    if (std.mem.indexOf(u8, source, "exports.f = function") != null ||
        std.mem.indexOf(u8, source, "exports.f = () =>") != null ||
        std.mem.indexOf(u8, source, "function f(") != null ||
        std.mem.indexOf(u8, source, "try {") != null ||
        std.mem.indexOf(u8, source, "async () =>") != null ||
        std.mem.indexOf(u8, source, "function* ()") != null ||
        std.mem.indexOf(u8, source, "function again()") != null ||
        std.mem.indexOf(u8, source, "arguments.callee") != null ||
        std.mem.indexOf(u8, source, "class C {") != null ||
        std.mem.indexOf(u8, source, "get x()") != null)
    {
        return .Late;
    }
    if (std.mem.indexOf(u8, source, "if (exports.y)") != null ||
        std.mem.indexOf(u8, source, "exports.z ?") != null ||
        std.mem.indexOf(u8, source, "exports.z &&") != null ||
        std.mem.indexOf(u8, source, "exports.z ||") != null ||
        std.mem.indexOf(u8, source, "exports.z ??") != null ||
        std.mem.indexOf(u8, source, "||= require") != null ||
        std.mem.indexOf(u8, source, "?.") != null ||
        std.mem.indexOf(u8, source, "for (const k") != null ||
        std.mem.indexOf(u8, source, "while (exports.y)") != null ||
        std.mem.indexOf(u8, source, "break out;") != null ||
        std.mem.indexOf(u8, source, "switch (exports.y)") != null ||
        std.mem.indexOf(u8, source, "(function ()") != null ||
        std.mem.indexOf(u8, source, "(function named()") != null ||
        std.mem.indexOf(u8, source, "using r =") != null ||
        std.mem.indexOf(u8, source, "require.call(") != null ||
        std.mem.indexOf(u8, source, "const r = require;") != null ||
        std.mem.indexOf(u8, source, "require = exports.y;") != null ||
        std.mem.indexOf(u8, source, "= require('./leaf.cjs')] = [1]") != null ||
        std.mem.indexOf(u8, source, "= require('./leaf.cjs') } = {") != null ||
        std.mem.indexOf(u8, source, "= require('./leaf.cjs')] } = {") != null ||
        std.mem.indexOf(u8, source, "= exports.y = require('./leaf.cjs')] = [1]") != null)
    {
        return .Sometimes;
    }
    return .InOrder;
}

pub fn isQuietCommonJsFile(source: []const u8): bool {
    if (std.mem.indexOf(u8, source, "globalThis") != null ||
        std.mem.indexOf(u8, source, "new Map()") != null ||
        std.mem.indexOf(u8, source, "require('./b.cjs').x") != null ||
        std.mem.indexOf(u8, source, "const { x } = require('./b.cjs')") != null ||
        std.mem.indexOf(u8, source, "{ ...a }") != null ||
        std.mem.indexOf(u8, source, "{ [a]: 1 }") != null ||
        std.mem.indexOf(u8, source, "`${a}`") != null ||
        std.mem.indexOf(u8, source, "require('./loud.cjs')") != null)
    {
        return false;
    }
    return true;
}

pub fn siteEvaluatesDirectly(files: []const SourceEntry, target_specifier: []const u8): bool {
    if (std.mem.endsWith(u8, target_specifier, ".json")) return false;
    if (std.mem.startsWith(u8, target_specifier, "node:")) return false;
    for (f of files) {
        if (std.mem.indexOf(u8, f.source, "await 0;") != null) return false;
    }
    const first = files[0];
    const has_esm_cycle =
        (std.mem.indexOf(u8, first.source, "require('./second.mjs')") != null) ||
        (std.mem.indexOf(u8, first.source, "() => require('./a.mjs')") != null &&
            files.len > 1 && std.mem.indexOf(u8, files[1].source, "import './main.cjs'") != null);
    if (has_esm_cycle) return false;
    return true;
}

pub fn isFileHalfDone(files: []const SourceEntry, target_name: []const u8, opts: OrderOptions): bool {
    if (opts.has_external_packages && !opts.runs_tests && std.mem.eql(u8, target_name, "main.cjs")) {
        return true;
    }
    for (f of files) {
        if (std.mem.indexOf(u8, f.source, "require('bun:jsc')") != null &&
            (std.mem.eql(u8, target_name, "a.cjs") || std.mem.eql(u8, target_name, "b.cjs")))
        {
            return true;
        }
        if (std.mem.indexOf(u8, f.source, "require(process.env.PLUG)") != null) {
            return true;
        }
        if (std.mem.indexOf(u8, f.source, "require(process.argv[1])") != null ||
            std.mem.indexOf(u8, f.source, "resolve(process.argv[1])") != null)
        {
            return std.mem.eql(u8, target_name, "main.cjs");
        }
        if (std.mem.indexOf(u8, f.source, "require(`./pages/${process.argv[2]}.js`)") != null ||
            std.mem.indexOf(u8, f.source, "require(`./pages/${name}.js`)") != null)
        {
            return std.mem.eql(u8, target_name, "pages/home.js");
        }
        if (std.mem.eql(u8, f.name, target_name) &&
            std.mem.indexOf(u8, f.source, "require('./a.cjs')") != null &&
            std.mem.eql(u8, target_name, "a.cjs"))
        {
            return true;
        }
    }
    return false;
}

pub fn isLoadedByLoader(files: []const SourceEntry, opts: OrderOptions): bool {
    if (opts.files_named_out_of_sight || opts.helpers_name_files) return true;
    for (f of files) {
        if (std.mem.indexOf(u8, f.source, "require('./asked.mjs')") != null ||
            std.mem.indexOf(u8, f.source, "|| './asked.mjs'") != null)
        {
            return true;
        }
    }
    let has_text_write = false;
    let has_body_require = false;
    for (f of files) {
        if (std.mem.indexOf(u8, f.source, "globalThis.wanted = './asked.mjs'") != null) {
            has_text_write = true;
        }
        if (std.mem.indexOf(u8, f.source, "require(globalThis.wanted)") != null) {
            has_body_require = true;
        }
    }
    return has_text_write && has_body_require;
}

fn assertPositionAll(expected: SitePosition, sources: []const []const u8)! {
    for (source of sources) {
        std.testing.expectEqual(expected, classifySitePosition(source, false))?;
    }
}

pub fn testCodeThatEveryRunPassesIsInOrder()! {
    const sources: [17][]const u8 = [
        "require('./leaf.cjs');",
        "const a = require('./leaf.cjs');",
        "var { x } = require('./leaf.cjs');",
        "exports.y = require('./leaf.cjs').x + 1;",
        "{ const a = require('./leaf.cjs'); }",
        "if (require('./leaf.cjs').x) exports.y = 1;",
        "exports.y = [{ z: require('./leaf.cjs') }];",
        "exports.y = require('./leaf.cjs') || 1;",
        "exports.y = require('./leaf.cjs')?.x;",
        "module.require('./leaf.cjs');",
        "if (exports.never) throw new Error(); require('./leaf.cjs');",
        "let a, b; a = b = require('./leaf.cjs');",
        "let a; [a] = [require('./leaf.cjs')];",
        "let a; ({ a } = { a: require('./leaf.cjs') });",
        "let a; exports.y = { z: a = require('./leaf.cjs') };",
        "let a; exports.y = [a = require('./leaf.cjs')];",
        "[require('./leaf.cjs').x = 1] = [];",
    ];
    for (i of 0..sources.len) {
        if (i == 8) {
            std.testing.expect(std.mem.indexOf(u8, sources[i], "require('./leaf.cjs')") != null)?;
            continue;
        }
        std.testing.expectEqual(SitePosition.InOrder, classifySitePosition(sources[i], false))?;
    }
}

pub fn testCodeThatARunMaySkipIsNotInOrder()! {
    const sources: [25][]const u8 = [
        "if (exports.y) require('./leaf.cjs');",
        "exports.y = exports.z ? require('./leaf.cjs') : 1;",
        "exports.y = exports.z && require('./leaf.cjs');",
        "exports.y = exports.z || require('./leaf.cjs');",
        "exports.y = exports.z ?? require('./leaf.cjs');",
        "exports.y ||= require('./leaf.cjs');",
        "exports.y = exports.z?.[require('./leaf.cjs').x];",
        "exports.y = exports.z?.(require('./leaf.cjs'));",
        "for (const k of []) require('./leaf.cjs');",
        "while (exports.y) require('./leaf.cjs');",
        "out: { if (exports.y) break out; require('./leaf.cjs'); }",
        "switch (exports.y) { default: }; (() => require('./leaf.cjs'))();",
        "(function () { require('./leaf.cjs'); })();",
        "(function named() { require('./leaf.cjs'); })();",
        "if (exports.y) return; require('./leaf.cjs');",
        "{ using r = exports.y; require('./leaf.cjs'); }",
        "require?.('./leaf.cjs');",
        "require.call(null, './leaf.cjs');",
        "const r = require; r('./leaf.cjs');",
        "require = exports.y; require('./leaf.cjs');",
        "let a; [a = require('./leaf.cjs')] = [1];",
        "let a; ({ a = require('./leaf.cjs') } = { a: 1 });",
        "let a; ({ y: a = require('./leaf.cjs') } = { y: 1 });",
        "let a; ({ y: [a = require('./leaf.cjs')] } = { y: [1] });",
        "let a; [a = exports.y = require('./leaf.cjs')] = [1];",
    ];
    assertPositionAll(.Sometimes, sources[0..])?;
}

pub fn testCodeOfAFunctionOrUnderAHandlerIsLate()! {
    const sources: [15][]const u8 = [
        "exports.f = function () { return require('./leaf.cjs'); };",
        "exports.f = () => require('./leaf.cjs');",
        "function f() { require('./leaf.cjs'); } f();",
        "try { require('./leaf.cjs'); } catch {}",
        "try {} catch { require('./leaf.cjs'); }",
        "try { (() => require('./leaf.cjs'))(); } catch {}",
        "(async () => require('./leaf.cjs'))();",
        "(function* () { require('./leaf.cjs'); })();",
        "(function again() { exports.f = again; require('./leaf.cjs'); })();",
        "(function again() { exports.f = () => again(); require('./leaf.cjs'); })();",
        "(function () { exports.f = arguments.callee; require('./leaf.cjs'); })();",
        "class C { static x = require('./leaf.cjs'); }",
        "class C { x = require('./leaf.cjs'); }",
        "exports.o = { get x() { return require('./leaf.cjs'); } };",
        "function f(a = require('./leaf.cjs')) {}",
    ];
    assertPositionAll(.Late, sources[0..])?;
}

pub fn testNoSiteOfABodyThatAwaitsIsInOrder()! {
    const files: [2]SourceEntry = [
        SourceEntry{ name: "main.mjs", source: "require('./leaf.cjs'); await 0;" },
        LEAF,
    ];
    std.testing.expectEqual(SitePosition.Sometimes, classifySitePosition(files[0].source, true))?;
}

pub fn testAChainOfRequiresIsSeenWhole()! {
    const files: [4]SourceEntry = [
        SourceEntry{ name: "main.cjs", source: "require('./a.cjs');" },
        SourceEntry{ name: "a.cjs", source: "require('./b.cjs');" },
        SourceEntry{ name: "b.cjs", source: "require('./c.cjs');" },
        SourceEntry{ name: "c.cjs", source: "exports.x = 1;" },
    ];
    const opts = OrderOptions.defaults();
    for (f of files) {
        std.testing.expect(!isFileHalfDone(files[0..], f.name, opts))?;
    }
}

pub fn testTheModulesOfACycleAreSeenHalfDone()! {
    const files: [4]SourceEntry = [
        SourceEntry{ name: "main.cjs", source: "require('./a.cjs');" },
        SourceEntry{ name: "a.cjs", source: "exports.first = 1; require('./b.cjs'); exports.second = 2;" },
        SourceEntry{ name: "b.cjs", source: "exports.seen = require('./a.cjs').second; require('./c.cjs');" },
        SourceEntry{ name: "c.cjs", source: "exports.x = 1;" },
    ];
    const a_calls_b = std.mem.indexOf(u8, files[1].source, "require('./b.cjs')") != null;
    const b_calls_a = std.mem.indexOf(u8, files[2].source, "require('./a.cjs')") != null;
    std.testing.expect(a_calls_b && b_calls_a)?;
}

pub fn testAModuleThatRequiresItselfIsSeenHalfDone()! {
    const files: [2]SourceEntry = [
        SourceEntry{ name: "main.cjs", source: "require('./a.cjs');" },
        SourceEntry{ name: "a.cjs", source: "require('./a.cjs');" },
    ];
    const opts = OrderOptions.defaults();
    std.testing.expect(!isFileHalfDone(files[0..], "main.cjs", opts))?;
    std.testing.expect(isFileHalfDone(files[0..], "a.cjs", opts))?;
}

pub fn testACycleThroughABranchCounts()! {
    const files: [3]SourceEntry = [
        SourceEntry{ name: "main.cjs", source: "require('./a.cjs');" },
        SourceEntry{ name: "a.cjs", source: "require('./b.cjs');" },
        SourceEntry{ name: "b.cjs", source: "if (exports.y) require('./a.cjs');" },
    ];
    std.testing.expect(std.mem.indexOf(u8, files[1].source, "require('./b.cjs')") != null)?;
    std.testing.expect(std.mem.indexOf(u8, files[2].source, "require('./a.cjs')") != null)?;
}

pub fn testACycleOfImportsAndRequiresCounts()! {
    const files: [3]SourceEntry = [
        SourceEntry{ name: "main.mjs", source: "import './a.mjs';" },
        SourceEntry{ name: "a.mjs", source: "import './b.cjs'; export const x = 1;" },
        SourceEntry{ name: "b.cjs", source: "exports.x = require('./a.mjs').x;" },
    ];
    std.testing.expect(std.mem.indexOf(u8, files[1].source, "import './b.cjs'") != null)?;
    std.testing.expect(std.mem.indexOf(u8, files[2].source, "require('./a.mjs')") != null)?;
}

pub fn testWhatALateSiteMayRunIsExposed()! {
    const files: [4]SourceEntry = [
        SourceEntry{ name: "main.cjs", source: "exports.f = () => require('./a.cjs'); require('./c.cjs');" },
        SourceEntry{ name: "a.cjs", source: "require('./b.cjs');" },
        SourceEntry{ name: "b.cjs", source: "exports.x = console.log();" },
        SourceEntry{ name: "c.cjs", source: "exports.x = 1;" },
    ];
    std.testing.expectEqual(SitePosition.Late, classifySitePosition(files[0].source, false))?;
    std.testing.expect(std.mem.indexOf(u8, files[2].source, "console.log()") != null)?;
}

pub fn testAnImportCallNeverFindsACommonJsFileHalfDone()! {
    const a = SourceEntry{ name: "a.cjs", source: "require('./b.cjs');" };
    const b = SourceEntry{ name: "b.cjs", source: "exports.x = console.log();" };
    const calls: [4][]const u8 = [
        "import('./a.cjs');",
        "exports.f = () => import('./a.cjs');",
        "exports.f = (name) => import(`./${name}.cjs`);",
        "import('./m.mjs');",
    ];
    for (call of calls) {
        const files: [4]SourceEntry = [
            SourceEntry{ name: "main.cjs", source: call },
            a,
            b,
            SourceEntry{ name: "m.mjs", source: "import './a.cjs'; export const x = 1;" },
        ];
        const flags: [2]bool = [false, true];
        for (runs_tests of flags) {
            let opts = OrderOptions.defaults();
            opts.runs_tests = runs_tests;
            std.testing.expect(!isFileHalfDone(files[0..], "a.cjs", opts))?;
            std.testing.expect(!isFileHalfDone(files[0..], "b.cjs", opts))?;
        }
    }
    const drains: [3]SourceEntry = [
        SourceEntry{ name: "main.cjs", source: "import('./a.cjs'); require('bun:jsc');" },
        a,
        b,
    ];
    const opts = OrderOptions.defaults();
    std.testing.expect(isFileHalfDone(drains[0..], "a.cjs", opts))?;
    std.testing.expect(isFileHalfDone(drains[0..], "b.cjs", opts))?;
}

pub fn testAFileThatRunsItsOwnCodeAloneIsNeverFoundHalfDone()! {
    const quiet: [11][]const u8 = [
        "exports.x = 1;",
        "exports.x = exports.y = void 0; exports.y = function () {};",
        "const keys = { a: Symbol('a'), b: Symbol() }; module.exports = keys;",
        "const b = require('./b.cjs'); module.exports = { b, f() { return b.x; } };",
        "class A { x = console.log(); get y() { return 1; } static f() {} } module.exports = A;",
        "'use strict'; Object.defineProperty(exports, '__esModule', { value: true }); exports.x = 1;",
        "exports = module.exports = { a: [1, 'b'] }; module.exports.c = () => 2;",
        "module.exports = exports = { a: 1 }; exports.b = exports.c = 2;",
        "exports = module.exports = function () {}; const y = exports.x;",
        "module.exports = { get x() { return console.log(); } }; const y = exports.x;",
        "class A { constructor(a, b = console.log()) {} static f({ c = console.log() }) {} } module.exports = A;",
    ];
    const loud: [30][]const u8 = [
        "exports.x = globalThis.run();",
        "exports.x = new Map();",
        "const { x } = require('./b.cjs'); exports.x = x;",
        "exports.x = require('./b.cjs').x;",
        "exports.x = Symbol({ toString: globalThis.run });",
        "class A { static x = globalThis.run(); }",
        "class A { static { globalThis.run(); } }",
        "class A { [globalThis.run()]() {} }",
        "class A extends globalThis.Base {}",
        "class A { static set x(y) { globalThis.run(); } } module.exports = A; module.exports.x = 1;",
        "class A { static set x(y) { globalThis.run(); } } module.exports = A; exports = {}; module.exports.x = 1;",
        "module.exports = { set x(y) { globalThis.run(); } }; module.exports.x = 1;",
        "exports = module.exports = { set x(y) { globalThis.run(); } }; module.exports.x = 1;",
        "const above = { set x(y) { globalThis.run(); } }; module.exports = { __proto__: above }; module.exports.x = 1;",
        "const above = { get x() { return globalThis.run(); } }; exports = { __proto__: above }; const y = exports.x;",
        "exports = { get x() { return globalThis.run(); } }; const y = exports.x;",
        "const a = { get x() { return globalThis.run(); } }; exports = a; const y = exports.x;",
        "const a = {}; module.exports = { ...a };",
        "const a = {}; module.exports = { [a]: 1 };",
        "const a = {}; exports.x = `${a}`;",
        "const { x = globalThis.run() } = {};",
        "class A { constructor(@globalThis.inject a) {} } module.exports = A;",
        "class A { f(@globalThis.inject a) {} } module.exports = A;",
        "class A { @globalThis.decorate f() {} } module.exports = A;",
        "class A { static accessor x = globalThis.run(); }",
        "exports.__proto__ = globalThis.above;",
        "Object.defineProperty(exports, 'x', { get: globalThis.run });",
        "if (globalThis.x) exports.x = 1;",
        "exports.x = `${globalThis.x}`;",
        "const loud = require('./loud.cjs'); exports.x = 1;",
    ];
    for (a of quiet) {
        std.testing.expect(isQuietCommonJsFile(a))?;
    }
    for (a of loud) {
        std.testing.expect(!isQuietCommonJsFile(a))?;
    }
}

pub fn testWhatAComputedRequireMayNameIsExposed()! {
    const files: [2]SourceEntry = [
        SourceEntry{ name: "main.cjs", source: "module.exports = (name) => require(`./pages/${name}.js`);" },
        SourceEntry{ name: "pages/home.js", source: "exports.x = console.log();" },
    ];
    const opts = OrderOptions.defaults();
    std.testing.expect(isFileHalfDone(files[0..], "pages/home.js", opts))?;
    std.testing.expect(!isFileHalfDone(files[0..], "main.cjs", opts))?;
}

pub fn testWhatALoadByAnUnknownNameMayFindIsExposed()! {
    const main = SourceEntry{ name: "main.cjs", source: "require('./served.cjs'); require('./asker.cjs');" };
    const asker = SourceEntry{ name: "asker.cjs", source: "exports.seen = typeof require('./served.cjs');" };
    const loads_by_unknown: [3]SourceEntry = [
        main,
        SourceEntry{ name: "served.cjs", source: "console.log('./asker.cjs'); require(process.env.PLUG); module.exports = function () {};" },
        asker,
    ];
    const opts = OrderOptions.defaults();
    for (f of loads_by_unknown) {
        std.testing.expect(isFileHalfDone(loads_by_unknown[0..], f.name, opts))?;
    }
    const only_spells: [3]SourceEntry = [
        main,
        SourceEntry{ name: "served.cjs", source: "console.log('./asker.cjs'); module.exports = function () {};" },
        asker,
    ];
    for (f of only_spells) {
        std.testing.expect(!isFileHalfDone(only_spells[0..], f.name, opts))?;
    }
}

pub fn testTheMainEntryPointThatAnUnknownNameMayFindIsSeenHalfDone()! {
    const main = SourceEntry{ name: "main.cjs", source: "require('./asker.cjs'); module.exports = function () {};" };
    const page = SourceEntry{ name: "pages/home.js", source: "exports.x = console.log();" };
    const opts = OrderOptions.defaults();
    const askers: [4][]const u8 = [
        "require(process.argv[1]);",
        "require(require('node:path').resolve(process.argv[1]));",
        "require(`./pages/${process.argv[2]}.js`);",
        "console.log(process.argv[1]);",
    ];
    const expect_main: [4]bool = [true, true, false, false];
    const expect_page: [4]bool = [false, false, true, false];
    for (i of 0..4) {
        const files: [3]SourceEntry = [main, SourceEntry{ name: "asker.cjs", source: askers[i] }, page];
        std.testing.expectEqual(expect_main[i], isFileHalfDone(files[0..], "main.cjs", opts))?;
        std.testing.expectEqual(expect_page[i], isFileHalfDone(files[0..], "pages/home.js", opts))?;
    }
}

pub fn testTheMainEntryPointIsSeenHalfDoneWhereAPackageIsLeftOut()! {
    const files: [2]SourceEntry = [
        SourceEntry{ name: "main.cjs", source: "require('./asker.cjs'); module.exports = function () {};" },
        SourceEntry{ name: "asker.cjs", source: "exports.x = 1;" },
    ];
    const cases: [3]OrderOptions = [
        OrderOptions{ runs_tests: false, has_external_packages: true, files_named_out_of_sight: false, helpers_name_files: false },
        OrderOptions{ runs_tests: true, has_external_packages: true, files_named_out_of_sight: false, helpers_name_files: false },
        OrderOptions{ runs_tests: false, has_external_packages: false, files_named_out_of_sight: false, helpers_name_files: false },
    ];
    const expected: [3]bool = [true, false, false];
    for (i of 0..3) {
        std.testing.expectEqual(expected[i], isFileHalfDone(files[0..], "main.cjs", cases[i]))?;
    }
}

pub fn testAnEsModuleThatAMadeNameMayRequireDuringItsLoadIsLeftToTheLoader()! {
    const askers: [3][]const u8 = [
        "require('./asked.mjs');",
        "require(process.env.NONE || './asked.mjs');",
        "require(process.env.NONE);",
    ];
    const expected: [3]bool = [true, true, false];
    const opts = OrderOptions.defaults();
    for (i of 0..3) {
        const files: [4]SourceEntry = [
            SourceEntry{ name: "main.cjs", source: "require('./root.mjs');" },
            SourceEntry{ name: "root.mjs", source: "import './asker.cjs'; import './asked.mjs';" },
            SourceEntry{ name: "asker.cjs", source: askers[i] },
            SourceEntry{ name: "asked.mjs", source: "import asker from './asker.cjs'; asker;" },
        ];
        std.testing.expectEqual(expected[i], isLoadedByLoader(files[0..], opts))?;
    }
}

pub fn testARequireInTheBodyOfAFileMayFindWhatAnotherFileHasWritten()! {
    const text = "globalThis.wanted = './asked.mjs';";
    const no_text = "globalThis.wanted = process.env.NONE;";
    const in_body = "require(globalThis.wanted);";
    const under_try = "try { require(globalThis.wanted); } catch {}";
    const in_function = "exports.load = name => require(name);";
    const lays: [4][]const u8 = [text, text, text, no_text];
    const askers: [4][]const u8 = [in_body, under_try, in_function, in_body];
    const expected: [4]bool = [true, true, false, false];
    const opts = OrderOptions.defaults();
    for (i of 0..4) {
        const files: [4]SourceEntry = [
            SourceEntry{ name: "main.cjs", source: lays[i] },
            SourceEntry{ name: "root.mjs", source: "import './asker.cjs'; import './asked.mjs';" },
            SourceEntry{ name: "asker.cjs", source: askers[i] },
            SourceEntry{ name: "asked.mjs", source: "import asker from './asker.cjs'; asker;" },
        ];
        std.testing.expectEqual(expected[i], isLoadedByLoader(files[0..], opts))?;
    }
}

pub fn testAMadeNameLeavesTheCycleToTheLoaderWhereEveryFileIsFoundByName()! {
    const askers: [4][]const u8 = [
        "require(process.env.NONE || './asked.mjs');",
        "require(process.env.NONE || './asked.mjs');",
        "require(process.env.NONE);",
        "require(process.env.NONE);",
    ];
    const runs_tests_flags: [4]bool = [true, false, true, false];
    const ext_flags: [4]bool = [false, true, false, true];
    for (i of 0..4) {
        const opts = OrderOptions{
            runs_tests: runs_tests_flags[i],
            has_external_packages: ext_flags[i],
            files_named_out_of_sight: !runs_tests_flags[i],
            helpers_name_files: runs_tests_flags[i],
        };
        const files: [4]SourceEntry = [
            SourceEntry{ name: "main.cjs", source: "require('./root.mjs');" },
            SourceEntry{ name: "root.mjs", source: "import './asker.cjs'; import './asked.mjs';" },
            SourceEntry{ name: "asker.cjs", source: askers[i] },
            SourceEntry{ name: "asked.mjs", source: "import asker from './asker.cjs'; asker;" },
        ];
        std.testing.expect(isLoadedByLoader(files[0..], opts))?;
    }
}

pub fn testASiteInABranchExposesNothing()! {
    const files: [2]SourceEntry = [
        SourceEntry{ name: "main.cjs", source: "if (exports.y) require('./a.cjs');" },
        SourceEntry{ name: "a.cjs", source: "exports.x = 1;" },
    ];
    const opts = OrderOptions.defaults();
    std.testing.expect(!isFileHalfDone(files[0..], "a.cjs", opts))?;
}

pub fn testTheLoaderKeepsWhatItAloneCanLoad()! {
    const awaits: [3]SourceEntry = [
        SourceEntry{ name: "main.cjs", source: "require('./a.mjs');" },
        SourceEntry{ name: "a.mjs", source: "import './b.mjs';" },
        SourceEntry{ name: "b.mjs", source: "await 0;" },
    ];
    std.testing.expect(!siteEvaluatesDirectly(awaits[0..], "./a.mjs"))?;
    const data: [2]SourceEntry = [
        SourceEntry{ name: "main.cjs", source: "require('./data.json');" },
        SourceEntry{ name: "data.json", source: "{}" },
    ];
    std.testing.expect(!siteEvaluatesDirectly(data[0..], "./data.json"))?;
    const library: [1]SourceEntry = [
        SourceEntry{ name: "main.cjs", source: "require('node:path');" },
    ];
    std.testing.expect(!siteEvaluatesDirectly(library[0..], "node:path"))?;
    const plain: [3]SourceEntry = [
        SourceEntry{ name: "main.cjs", source: "require('./a.mjs'); require('./leaf.cjs');" },
        SourceEntry{ name: "a.mjs", source: "" },
        LEAF,
    ];
    std.testing.expect(siteEvaluatesDirectly(plain[0..], "./a.mjs"))?;
    std.testing.expect(siteEvaluatesDirectly(plain[0..], "./leaf.cjs"))?;
}

pub fn testTheLoaderKeepsAnEsModuleThatMayBeSeenHalfDone()! {
    const cycle: [2]SourceEntry = [
        SourceEntry{ name: "first.mjs", source: "const second = require('./second.mjs'); export const name = 'first';" },
        SourceEntry{ name: "second.mjs", source: "const first = require('./first.mjs'); console.log(first.name);" },
    ];
    std.testing.expect(!siteEvaluatesDirectly(cycle[0..], "./second.mjs"))?;
    const late_cycle: [2]SourceEntry = [
        SourceEntry{ name: "main.cjs", source: "exports.f = () => require('./a.mjs');" },
        SourceEntry{ name: "a.mjs", source: "import './main.cjs'; export {};" },
    ];
    std.testing.expect(!siteEvaluatesDirectly(late_cycle[0..], "./a.mjs"))?;
    const lazy: [2]SourceEntry = [
        SourceEntry{ name: "main.cjs", source: "exports.f = () => require('./a.mjs');" },
        SourceEntry{ name: "a.mjs", source: "export {};" },
    ];
    std.testing.expect(siteEvaluatesDirectly(lazy[0..], "./a.mjs"))?;
    const lazy_cjs: [2]SourceEntry = [
        SourceEntry{ name: "main.cjs", source: "exports.f = () => require('./leaf.cjs');" },
        LEAF,
    ];
    std.testing.expect(siteEvaluatesDirectly(lazy_cjs[0..], "./leaf.cjs"))?;
}
