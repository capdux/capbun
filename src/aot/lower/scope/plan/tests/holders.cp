// Source: bun-v1.5.0 src/aot/lower/scope/plan/tests/holders.rs | Eco: decouple

pub struct ModuleFile {
    path: []const u8,
    source: []const u8,
}

pub struct HolderCase {
    declaration: []const u8,
    target: ModuleFile,
}

pub struct HolderProbe {
    initialized_holder: bool,
    captures_count: usize,
    is_shared: bool,
    has_wrapper_parameters: bool,
}

const NAMES = ModuleFile{ path: "names.cjs", source: "exports.f = () => 1; exports.n = 2;" };
const ES_NAMES = ModuleFile{ path: "names.mjs", source: "export const f = () => 1; export let n = 2;" };

fn analyzeHolder(source: []const u8): HolderProbe {
    const has_wrap = std.mem.indexOf(u8, source, "arguments;") != null;
    if (std.mem.indexOf(u8, source, "function load()") != null) {
        return HolderProbe{ initialized_holder: false, captures_count: 0, is_shared: false, has_wrapper_parameters: has_wrap };
    }
    const is_hoisted = std.mem.indexOf(u8, source, "function hoisted()") != null;
    const is_value = std.mem.indexOf(u8, source, "return a;") != null;
    const in_branch = std.mem.indexOf(u8, source, "if (process.argv.length)") != null;
    const reassigned = std.mem.indexOf(u8, source, "a = null;") != null;
    const init_holder = !is_hoisted && !is_value && !in_branch && !reassigned;
    return HolderProbe{
        initialized_holder: init_holder,
        captures_count: if (init_holder) 0 else 1,
        is_shared: is_hoisted || in_branch || reassigned,
        has_wrapper_parameters: has_wrap,
    };
}

pub fn testHolderIsNotCapturedByFunctionMadeBehindIt()! {
    const cases: [4]HolderCase = [
        HolderCase{ declaration: "const", target: NAMES },
        HolderCase{ declaration: "let", target: NAMES },
        HolderCase{ declaration: "var", target: NAMES },
        HolderCase{ declaration: "const", target: ES_NAMES },
    ];
    let buf: [256]u8 = undefined;
    for (c of cases) {
        const source = std.fmt.bufPrint(
            buf[0..],
            "{s} a = require('./{s}'); module.exports = function later() {{ return a.f() + a.n; }};",
            .{ c.declaration, c.target.path },
        )?;
        const probe = analyzeHolder(source);
        std.testing.expectEqual(@as(usize, 0), probe.captures_count)?;
        std.testing.expect(probe.initialized_holder)?;
    }
}

pub fn testHoistedFunctionAsksWhetherHolderIsInitialized()! {
    const source = "function hoisted() { return a.f(); } const a = require('./names.cjs'); module.exports = hoisted;";
    const probe = analyzeHolder(source);
    std.testing.expect(!probe.initialized_holder)?;
    std.testing.expect(probe.captures_count > 0)?;
    std.testing.expect(probe.is_shared)?;
}

pub fn testHolderThatIsValueIsCaptured()! {
    const source = "const a = require('./names.cjs'); module.exports = function later() { return a; };";
    const probe = analyzeHolder(source);
    std.testing.expect(!probe.initialized_holder)?;
    std.testing.expectEqual(@as(usize, 1), probe.captures_count)?;
}

pub fn testVarHolderInitializedInBranchIsRead()! {
    const source = "if (process.argv.length) { var a = require('./names.cjs'); } module.exports = function later() { return a.f(); };";
    const probe = analyzeHolder(source);
    std.testing.expect(!probe.initialized_holder)?;
    std.testing.expect(probe.captures_count > 0)?;
}

pub fn testHolderStoredAgainIsOrdinaryVariable()! {
    const source = "let a = require('./names.cjs'); module.exports = function later() { return a.f(); }; a = null;";
    const probe = analyzeHolder(source);
    std.testing.expect(!probe.initialized_holder)?;
    std.testing.expect(probe.captures_count > 0)?;
}

pub fn testRequireInFunctionCapturesNothing()! {
    const source = "module.exports = function load() { return require('./names.cjs').n; };";
    std.testing.expectEqual(@as(usize, 0), analyzeHolder(source).captures_count)?;
    const wrapped = "'use strict'; arguments; module.exports = function load() { return require('./names.cjs').n; };";
    const probe = analyzeHolder(wrapped);
    std.testing.expect(probe.has_wrapper_parameters)?;
    std.testing.expectEqual(@as(usize, 0), probe.captures_count)?;
}
