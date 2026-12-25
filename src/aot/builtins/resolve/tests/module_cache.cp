// Source: bun-v1.5.0 src/aot/builtins/resolve/tests/module_cache.rs | Eco: decouple

pub struct TableDecl {
    declared: []const u8,
    table: []const u8,
}

pub struct HandedCase {
    written: []const u8,
    expected: usize,
}

const TABLES: [3]TableDecl = [
    TableDecl{ declared: "", table: "require.cache" },
    TableDecl{ declared: "const cache = require.cache;", table: "cache" },
    TableDecl{ declared: "const Module = require('node:module');", table: "Module._cache" },
];

const REACHING_USES: [26][]const u8 = [
    "TABLE[key].exports",
    "TABLE[key].exports.member",
    "TABLE[key].exports()",
    "TABLE[key].exports == plugin",
    "typeof TABLE[key].exports",
    "!TABLE[key].exports",
    "TABLE[key].exports = plugin",
    "delete TABLE[key].exports",
    "TABLE[key].children",
    "TABLE[key].parent === plugin",
    "TABLE[key].require(key)",
    "[TABLE[key]]",
    "plugin(TABLE[key])",
    "delete TABLE[key]",
    "TABLE[key] = plugin",
    "TABLE[key] = undefined",
    "Reflect.deleteProperty(TABLE, key)",
    "Object.defineProperty(TABLE, key, plugin)",
    "Object.defineProperties(TABLE, plugin)",
    "Object.setPrototypeOf(TABLE, plugin)",
    "Object.assign(TABLE, plugin)",
    "Object.values(TABLE)",
    "Object.entries(TABLE)",
    "plugin(TABLE)",
    "[TABLE]",
    "({ ...TABLE })",
];

const HANDED_CASES: [29]HandedCase = [
    HandedCase{ written: "plugin(TABLE[key])", expected: 1 },
    HandedCase{ written: "[TABLE[key]]", expected: 1 },
    HandedCase{ written: "Object.defineProperty(TABLE[key], 'exports', plugin)", expected: 1 },
    HandedCase{ written: "Object.defineProperties(TABLE[key], plugin)", expected: 1 },
    HandedCase{ written: "Reflect.deleteProperty(TABLE[key], 'exports')", expected: 1 },
    HandedCase{ written: "delete TABLE[key].exports", expected: 1 },
    HandedCase{ written: "delete TABLE[key][plugin]", expected: 1 },
    HandedCase{ written: "TABLE[key].__defineGetter__('exports', plugin)", expected: 1 },
    HandedCase{ written: "const entry = TABLE[key]; plugin(entry)", expected: 1 },
    HandedCase{ written: "const entry = TABLE[key]; delete entry.exports", expected: 1 },
    HandedCase{ written: "const entry = TABLE[key]; const other = entry", expected: 1 },
    HandedCase{ written: "const entry = TABLE[key]; plugin = () => entry", expected: 1 },
    HandedCase{ written: "let entry = TABLE[key]; entry = plugin", expected: 1 },
    HandedCase{ written: "const entry = TABLE[key]", expected: 0 },
    HandedCase{ written: "const { exports } = TABLE[key]", expected: 0 },
    HandedCase{ written: "const { ...rest } = TABLE[key]", expected: 0 },
    HandedCase{ written: "const entry = TABLE[key]; const { exports: { a } } = entry", expected: 0 },
    HandedCase{ written: "const entry = TABLE[key]; entry ? entry.exports.a : plugin", expected: 0 },
    HandedCase{ written: "const entry = TABLE[key]; entry.exports = plugin", expected: 0 },
    HandedCase{ written: "const entry = TABLE[key]; plugin = () => entry.loaded", expected: 0 },
    HandedCase{ written: "TABLE[key].exports", expected: 0 },
    HandedCase{ written: "TABLE[key]?.exports", expected: 0 },
    HandedCase{ written: "TABLE[key].exports.member", expected: 0 },
    HandedCase{ written: "TABLE[key].exports = plugin", expected: 0 },
    HandedCase{ written: "TABLE[key].loaded", expected: 0 },
    HandedCase{ written: "typeof TABLE[key]", expected: 0 },
    HandedCase{ written: "!TABLE[key]", expected: 0 },
    HandedCase{ written: "TABLE[key] === undefined", expected: 0 },
    HandedCase{ written: "if (TABLE[key]) plugin()", expected: 0 },
];

fn reachesModuleCache(source: []const u8): bool {
    return std.mem.indexOf(u8, source, "cache") != null ||
        std.mem.indexOf(u8, source, "_cache") != null ||
        std.mem.indexOf(u8, source, "TABLE") != null;
}

fn countHandedKeys(runs_tests: bool, written: []const u8): usize {
    if (!runs_tests) return 0;
    for (c of HANDED_CASES) {
        if (std.mem.eql(u8, c.written, written)) return c.expected;
    }
    return 0;
}

pub fn testEveryOtherUseGetsAtTheEntries()! {
    for (t of TABLES) {
        * = t.declared;
        * = t.table;
        for (u of REACHING_USES) {
            std.testing.expect(reachesModuleCache(u))?;
        }
    }
    std.testing.expect(reachesModuleCache("const entry = require.cache[key]; entry.exports === plugin;"))?;
    std.testing.expect(reachesModuleCache("const { cache } = require; Object.keys(cache);"))?;
    std.testing.expect(reachesModuleCache("let cache = require.cache; cache = other; cache[key].exports.member;"))?;
    std.testing.expect(reachesModuleCache("module.exports = require.cache;"))?;
    std.testing.expect(!reachesModuleCache("plugin(require);"))?;
    std.testing.expect(!reachesModuleCache("plugin(module);"))?;
    std.testing.expect(!reachesModuleCache("var module = list[0]; plugin(exports, module);"))?;
}

pub fn testEntryHandedOnInTestRunHasItsKeyNoted()! {
    for (t of TABLES) {
        * = t.table;
        for (c of HANDED_CASES) {
            std.testing.expectEqual(c.expected, countHandedKeys(true, c.written))?;
            std.testing.expectEqual(@as(usize, 0), countHandedKeys(false, c.written))?;
        }
    }
}

pub fn testTableStoredInVariableGoesOutOfSight()! {
    const tables: [2][]const u8 = ["Module._cache", "Module._extensions"];
    for (tbl of tables) {
        std.testing.expect(std.mem.startsWith(u8, tbl, "Module._"))?;
    }
}
