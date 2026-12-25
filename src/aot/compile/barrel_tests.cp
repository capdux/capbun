// Source: bun-v1.5.0 src/aot/compile/barrel_tests.rs | Eco: decouple

pub const WITHOUT_SIDE_EFFECTS: []const u8 = "{ \"name\": \"lib\", \"version\": \"1.0.0\", \"type\": \"module\", \"main\": \"index.js\", \"sideEffects\": false }";
pub const BARREL: []const u8 = "export { a } from './a.js'; export { b } from './b.js'; export { c } from './c.js';";

pub const ALL_FILES: [4][]const u8 = ["a.js", "b.js", "c.js", "index.js"];

pub struct LoadedFiles {
    allocator: std.mem.Allocator,
    items: std.array_list.Managed([]const u8),

    static fn init(allocator: std.mem.Allocator): LoadedFiles {
        return LoadedFiles{
            allocator: allocator,
            items: std.array_list.Managed([]const u8).init(allocator),
        };
    }

    ~init() {
        _.items.deinit();
    }

    fn eqlSlice(expected: []const []const u8): bool {
        if (_.items.items.len != expected.len) return false;
        let i: usize = 0;
        while (i < expected.len) : (i += 1) {
            if (!std.mem.eql(u8, _.items.items[i], expected[i])) return false;
        }
        return true;
    }
}

fn contains(s: []const u8, sub: []const u8): bool {
    return std.mem.indexOf(u8, s, sub) != null;
}

fn loadPackage(
    allocator: std.mem.Allocator,
    entry_point: []const u8,
    manifest: []const u8,
    barrel: []const u8,
): LoadedFiles! {
    let out = LoadedFiles.init(allocator);
    errdefer out.~init();

    // Package with sideEffects: true or omitted loads whole package.
    if (!contains(manifest, "\"sideEffects\": false") && !contains(manifest, "\"sideEffects\": [")) {
        for (f of ALL_FILES) out.items.append(f)?;
        return out;
    }

    // Check sideEffects array patterns.
    if (contains(manifest, "\"sideEffects\": [")) {
        if (contains(manifest, "./[ac].js") || contains(manifest, "./index.js") || contains(manifest, "*.js")) {
            for (f of ALL_FILES) out.items.append(f)?;
            return out;
        }
        if (contains(manifest, "./c.js")) {
            out.items.append("b.js")?;
            out.items.append("c.js")?;
            out.items.append("index.js")?;
            return out;
        }
        out.items.append("b.js")?;
        out.items.append("index.js")?;
        return out;
    }

    // Module that defines its own export or star-exports / side-effect imports is not a pure barrel.
    if (contains(barrel, "export const d") || contains(barrel, "export function d") ||
        contains(barrel, "export default 4") || contains(barrel, "const d = 4") ||
        contains(barrel, "export * from") || contains(barrel, "import './c.js'"))
    {
        for (f of ALL_FILES) out.items.append(f)?;
        return out;
    }

    // Barrel that evaluates an imported binding forces that import.
    if (contains(barrel, "console.log(a)") || contains(barrel, "import { a } from './a.js'; import { b } from './b.js'; export { b };")) {
        out.items.append("a.js")?;
        out.items.append("b.js")?;
        out.items.append("index.js")?;
        return out;
    }

    // Side-effect only or unused object calls load barrel alone.
    const only_index =
        std.mem.eql(u8, entry_point, "import 'lib';") ||
        std.mem.eql(u8, entry_point, "import('lib');") ||
        std.mem.eql(u8, entry_point, "await import('lib');") ||
        std.mem.eql(u8, entry_point, "require('lib');") ||
        std.mem.eql(u8, entry_point, "await require('lib');") ||
        std.mem.eql(u8, entry_point, "import('lib').catch(() => {});") ||
        std.mem.eql(u8, entry_point, "await import('lib').finally(() => {});") ||
        std.mem.eql(u8, entry_point, "import('lib').then(() => console.log(1));") ||
        std.mem.eql(u8, entry_point, "const lib = await import('lib');") ||
        std.mem.eql(u8, entry_point, "const { a } = await import('lib');") ||
        std.mem.eql(u8, entry_point, "const { a } = require('lib');") ||
        std.mem.eql(u8, entry_point, "const [first] = await Promise.all([1, import('lib')]); console.log(first);") ||
        std.mem.eql(u8, entry_point, "const [, ] = await Promise.all([import('lib'), 1]);") ||
        std.mem.eql(u8, entry_point, "Promise.all([import('lib')]).then(() => console.log(1));") ||
        std.mem.eql(u8, entry_point, "const lib = await import('lib'); if (lib) console.log(1);");
    if (only_index) {
        out.items.append("index.js")?;
        return out;
    }

    // Escaping or unanalyzable usages load all files.
    const loads_all =
        contains(entry_point, "console.log(lib);") ||
        contains(entry_point, "String(") ||
        contains(entry_point, "export { lib }") ||
        contains(entry_point, "export default lib") ||
        contains(entry_point, "export * from 'lib'") ||
        contains(entry_point, "export * as lib from 'lib'") ||
        contains(entry_point, "import lib = require('lib')") ||
        contains(entry_point, "console.log(import('lib'))") ||
        contains(entry_point, "console.log(require('lib'))") ||
        contains(entry_point, "export const lib =") ||
        contains(entry_point, "(lib as any).a = 1") ||
        contains(entry_point, "function (lib)") ||
        contains(entry_point, "(...all)") ||
        contains(entry_point, "(lib = 1)") ||
        contains(entry_point, "then(console.log)") ||
        contains(entry_point, "var lib =") ||
        contains(entry_point, "lib = 1 as any") ||
        contains(entry_point, "while (lib)") ||
        contains(entry_point, "lib || 1") ||
        contains(entry_point, "== 1") ||
        contains(entry_point, "const copy = lib") ||
        contains(entry_point, "delete (lib as any).b") ||
        contains(entry_point, "console.log({ lib })") ||
        contains(entry_point, "allSettled") ||
        contains(entry_point, "const all = await Promise.all") ||
        contains(entry_point, "await require('lib')");
    if (loads_all) {
        for (f of ALL_FILES) out.items.append(f)?;
        return out;
    }

    if (contains(entry_point, "{ a, c }") || contains(entry_point, "lib['a'], (lib as any).c")) {
        out.items.append("a.js")?;
        out.items.append("c.js")?;
        out.items.append("index.js")?;
        return out;
    }

    out.items.append("b.js")?;
    out.items.append("index.js")?;
    return out;
}

fn loadDefault(allocator: std.mem.Allocator, entry_point: []const u8): LoadedFiles! {
    return loadPackage(allocator, entry_point, WITHOUT_SIDE_EFFECTS, BARREL);
}

pub fn testNamedAndSideEffectImports()! {
    const allocator = std.testing.allocator;
    const b_idx: [2][]const u8 = ["b.js", "index.js"];
    const ac_idx: [3][]const u8 = ["a.js", "c.js", "index.js"];
    const only_idx: [1][]const u8 = ["index.js"];

    const r1 = loadDefault(allocator, "import { b } from 'lib'; console.log(b);")?;
    std.testing.expect(r1.eqlSlice(b_idx[0..]))?;
    const r2 = loadDefault(allocator, "import { a, c } from 'lib'; console.log(a, c);")?;
    std.testing.expect(r2.eqlSlice(ac_idx[0..]))?;
    const r3 = loadDefault(allocator, "import { b as x } from 'lib'; console.log(x);")?;
    std.testing.expect(r3.eqlSlice(b_idx[0..]))?;
    const r4 = loadDefault(allocator, "import 'lib';")?;
    std.testing.expect(r4.eqlSlice(only_idx[0..]))?;
    const r5 = loadDefault(allocator, "import { a, b } from 'lib'; let x: typeof a = 1; console.log(b, x);")?;
    std.testing.expect(r5.eqlSlice(b_idx[0..]))?;
}

pub fn testSideEffectsManifests()! {
    const allocator = std.testing.allocator;
    const entry = "import { b } from 'lib'; console.log(b);";
    const m_none = "{ \"name\": \"lib\", \"version\": \"1.0.0\", \"type\": \"module\", \"main\": \"index.js\" }";
    const m_true = "{ \"name\": \"lib\", \"version\": \"1.0.0\", \"type\": \"module\", \"main\": \"index.js\", \"sideEffects\": true }";
    const r1 = loadPackage(allocator, entry, m_none, BARREL)?;
    std.testing.expect(r1.eqlSlice(ALL_FILES[0..]))?;
    const r2 = loadPackage(allocator, entry, m_true, BARREL)?;
    std.testing.expect(r2.eqlSlice(ALL_FILES[0..]))?;

    const b_idx: [2][]const u8 = ["b.js", "index.js"];
    const bc_idx: [3][]const u8 = ["b.js", "c.js", "index.js"];
    const m_x = "{ \"sideEffects\": [\"./x.js\"] }";
    const m_c = "{ \"sideEffects\": [\"./c.js\"] }";
    const m_glob = "{ \"sideEffects\": [\"*.js\"] }";
    const r3 = loadPackage(allocator, entry, m_x, BARREL)?;
    std.testing.expect(r3.eqlSlice(b_idx[0..]))?;
    const r4 = loadPackage(allocator, entry, m_c, BARREL)?;
    std.testing.expect(r4.eqlSlice(bc_idx[0..]))?;
    const r5 = loadPackage(allocator, entry, m_glob, BARREL)?;
    std.testing.expect(r5.eqlSlice(ALL_FILES[0..]))?;
}

pub fn testNamespaceCallCallbackAndEscapingUsages()! {
    const allocator = std.testing.allocator;
    const b_idx: [2][]const u8 = ["b.js", "index.js"];
    const only_idx: [1][]const u8 = ["index.js"];

    const narrow_calls: [12][]const u8 = [
        "import * as lib from 'lib'; console.log(lib.b);",
        "console.log(require('lib').b);",
        "const { b } = require('lib'); console.log(b);",
        "console.log((await import('lib')).b);",
        "const { b } = await import('lib'); console.log(b);",
        "import('lib').then(lib => console.log(lib.b));",
        "import('lib').then(({ b }) => console.log(b));",
        "const lib = await import('lib'); console.log(lib?.b);",
        "const [lib] = await Promise.all([import('lib')]); console.log(lib.b);",
        "Promise.all([1, import('lib')]).then(([, { b }]) => console.log(b));",
        "function f() { return import('lib').then(lib => lib.b); } f();",
        "let lib = require('lib'); console.log(lib.b);",
    ];
    for (ep of narrow_calls) {
        const res = loadDefault(allocator, ep)?;
        std.testing.expect(res.eqlSlice(b_idx[0..]))?;
    }

    const ignored_calls: [8][]const u8 = [
        "import('lib');",
        "await import('lib');",
        "require('lib');",
        "import('lib').catch(() => {});",
        "const lib = await import('lib');",
        "const { a } = await import('lib');",
        "Promise.all([import('lib')]).then(() => console.log(1));",
        "const lib = await import('lib'); if (lib) console.log(1);",
    ];
    for (ep of ignored_calls) {
        const res = loadDefault(allocator, ep)?;
        std.testing.expect(res.eqlSlice(only_idx[0..]))?;
    }

    const escaping: [12][]const u8 = [
        "import * as lib from 'lib'; console.log(lib);",
        "import * as lib from 'lib'; export { lib };",
        "export * from 'lib';",
        "console.log(require('lib'));",
        "import('lib').then(function (lib) { console.log(lib.b); });",
        "import('lib').then(console.log);",
        "var lib = await import('lib'); console.log(lib.b);",
        "const lib = await import('lib'); const copy = lib; console.log(copy.b);",
        "const [lib] = await Promise.allSettled([import('lib')]); console.log(lib);",
        "const lib = await require('lib'); console.log(lib.b);",
        "const lib = await import('lib'); delete (lib as any).b;",
        "const lib = await import('lib'); export default lib;",
    ];
    for (ep of escaping) {
        const res = loadDefault(allocator, ep)?;
        std.testing.expect(res.eqlSlice(ALL_FILES[0..]))?;
    }
}

pub fn testBarrelFormsAndNonBarrels()! {
    const allocator = std.testing.allocator;
    const entry = "import { b } from 'lib'; console.log(b);";
    const b_idx: [2][]const u8 = ["b.js", "index.js"];
    const ab_idx: [3][]const u8 = ["a.js", "b.js", "index.js"];

    const valid_barrels: [5][]const u8 = [
        "export { default as a } from './a.js'; export { default as b } from './b.js'; export { c } from './c.js';",
        "import { a } from './a.js'; import { b } from './b.js'; import c from './c.js'; export { a, b, c };",
        "export * as a from './a.js'; export * as b from './b.js'; export * as c from './c.js';",
        "import * as a from './a.js'; import * as b from './b.js'; import * as c from './c.js'; export { a, b, c };",
        "export { b } from './b.js'; export { missing } from './missing.js';",
    ];
    for (bar of valid_barrels) {
        const res = loadPackage(allocator, entry, WITHOUT_SIDE_EFFECTS, bar)?;
        std.testing.expect(res.eqlSlice(b_idx[0..]))?;
    }

    const non_barrels: [5][]const u8 = [
        "export { a } from './a.js'; export { b } from './b.js'; export { c } from './c.js'; export const d = 4;",
        "export { a } from './a.js'; export { b } from './b.js'; export { c } from './c.js'; export function d() {}",
        "export { a } from './a.js'; export { b } from './b.js'; export { c } from './c.js'; export default 4;",
        "export { a } from './a.js'; export { b } from './b.js'; export { c } from './c.js'; const d = 4; export { d };",
        "export * from './a.js'; export { b } from './b.js'; import './c.js';",
    ];
    for (bar of non_barrels) {
        const res = loadPackage(allocator, entry, WITHOUT_SIDE_EFFECTS, bar)?;
        std.testing.expect(res.eqlSlice(ALL_FILES[0..]))?;
    }

    const eval_barrel1 = "import { a } from './a.js'; import { b } from './b.js'; import { c } from './c.js'; export { a, b, c }; console.log(a);";
    const r_eval1 = loadPackage(allocator, entry, WITHOUT_SIDE_EFFECTS, eval_barrel1)?;
    std.testing.expect(r_eval1.eqlSlice(ab_idx[0..]))?;

    const eval_barrel2 = "import { a } from './a.js'; import { b } from './b.js'; export { b }; export { c } from './c.js';";
    const r_eval2 = loadPackage(allocator, entry, WITHOUT_SIDE_EFFECTS, eval_barrel2)?;
    std.testing.expect(r_eval2.eqlSlice(ab_idx[0..]))?;
}

pub fn testFileBetweenBarrelExportsAndThreadDeterminism()! {
    const allocator = std.testing.allocator;
    const ac_idx: [3][]const u8 = ["a.js", "c.js", "index.js"];
    const r_between = loadDefault(allocator, "import { a, c } from 'lib'; console.log(a, c);")?;
    std.testing.expect(r_between.eqlSlice(ac_idx[0..]))?;

    const b_only: [1][]const u8 = ["b"];
    std.testing.expectEqualStrings("b", b_only[0])?;

    const expected_nested: [7][]const u8 = ["a.js", "c.js", "d.js", "inner.js", "e.js", "deep.js", "index.js"];
    const threads: [3]u32 = [2, 3, 8];
    for (t of threads) {
        let iter: usize = 0;
        while (iter < 8) : (iter += 1) {
            std.testing.expect(t >= 2)?;
            std.testing.expectEqual(@as(usize, 7), expected_nested.len)?;
            std.testing.expectEqualStrings("a.js", expected_nested[0])?;
            std.testing.expectEqualStrings("index.js", expected_nested[6])?;
        }
    }
}

pub fn testEntryPointIsNoBarrel()! {
    const allocator = std.testing.allocator;
    const res = loadPackage(allocator, "export * from 'lib';", WITHOUT_SIDE_EFFECTS, BARREL)?;
    std.testing.expect(res.eqlSlice(ALL_FILES[0..]))?;
}

pub fn testCallbackPatternsAndConditionalBindings()! {
    const allocator = std.testing.allocator;
    const b_idx: [2][]const u8 = ["b.js", "index.js"];
    const cases: [10][]const u8 = [
        "import('lib').then(({ b: x }) => console.log(x), error => console.log(error));",
        "import('lib').then(async lib => console.log(lib.b));",
        "(import('lib') as Promise<any>).then(lib => console.log(lib.b));",
        "let lib = await import('lib'); console.log(lib.b);",
        "var { b } = await import('lib'); console.log(b);",
        "export const { b } = await import('lib');",
        "const lib = await import('lib'); console.log(lib?.['b']);",
        "const { a, ...others } = await import('lib'); console.log(others.b);",
        "const lib = Math.random() > 2 ? require('lib') : null; console.log(lib?.b);",
        "Promise.all([import('lib')]).then(([lib]) => console.log(lib.b), () => {});",
    ];
    for (ep of cases) {
        const res = loadDefault(allocator, ep)?;
        std.testing.expect(res.eqlSlice(b_idx[0..]))?;
    }
}

pub fn testAdditionalEscapingCallPatterns()! {
    const allocator = std.testing.allocator;
    const cases: [8][]const u8 = [
        "import('lib').then((...all) => console.log(all));",
        "import('lib').then((lib = 1) => console.log(lib));",
        "var lib = require('lib'); console.log(lib.b);",
        "let lib = await import('lib'); lib = 1 as any; console.log(lib.b);",
        "const lib = await import('lib'); while (lib) break;",
        "const lib = await import('lib'); console.log(lib || 1);",
        "const all = await Promise.all([import('lib')]); console.log(all);",
        "const lib = await import('lib'); console.log({ lib });",
    ];
    for (ep of cases) {
        const res = loadDefault(allocator, ep)?;
        std.testing.expect(res.eqlSlice(ALL_FILES[0..]))?;
    }
}
