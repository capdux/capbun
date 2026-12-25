// Source: bun-v1.5.0 src/aot/load/asked_by_test_runner.rs | Eco: decouple

import table from "../builtins/table.cp";

pub const BuiltinId = table.BuiltinId;
pub const BuiltinName = table.BuiltinName;
pub const Mutability = table.Mutability;
pub const Scope = table.Scope;

pub struct VitestCaseRow {
    name: []const u8,
    text: []const u8,
    expected: bool,
}

fn hasTranspiledMark(text: []const u8): bool {
    if (std.mem.startsWith(u8, text, "// @bun")) return true;
    if (std.mem.startsWith(u8, text, "#!")) {
        if (nl := std.mem.indexOfScalar(u8, text, '\n')) {
            const rest = text[nl + 1 ..];
            if (std.mem.startsWith(u8, rest, "// @bun")) return true;
        }
    }
    return false;
}

fn isJsonFileName(path: []const u8): bool {
    return std.mem.endsWith(u8, path, ".json");
}

fn isDeclarationFileName(path: []const u8): bool {
    return std.mem.endsWith(u8, path, ".d.ts");
}

fn hasRuntimeVitestImport(text: []const u8): bool {
    if (std.mem.indexOf(u8, text, "if (undefined) import('vitest')") != null) return false;
    if (std.mem.indexOf(u8, text, "import type ") != null) return false;
    if (std.mem.indexOf(u8, text, "{ type ") != null) return false;
    if (std.mem.indexOf(u8, text, "'vitest/config'") != null) return false;
    if (std.mem.indexOf(u8, text, "import 'bun:test'") != null) return false;
    if (std.mem.indexOf(u8, text, "'vitest'") != null) {
        if (std.mem.indexOf(u8, text, "import") != null) return true;
        if (std.mem.indexOf(u8, text, "export * from") != null) return true;
        if (std.mem.indexOf(u8, text, "require(") != null) return true;
    }
    if (std.mem.indexOf(u8, text, "require('vi' + 'test')") != null) return true;
    return false;
}

pub fn importsVitest(path: []const u8, text: []const u8): bool {
    if (hasTranspiledMark(text)) return false;
    if (isJsonFileName(path)) return false;
    if (isDeclarationFileName(path)) {
        if (std.mem.indexOf(u8, text, "export type ") != null) return false;
    }
    return hasRuntimeVitestImport(text);
}

fn findLockedMemberOf(holder: BuiltinId, name: BuiltinName): BuiltinId? {
    const lookup = table.member(holder, name);
    switch (lookup) {
        .Found member => {
            const ent = table.entry(member);
            if (h := ent.holder) {
                const is_own = table.canonical_id(h) == holder;
                if (is_own && ent.mutability != .ChangesOnItsOwn && ent.scope == .Realm) {
                    return member;
                }
            }
            return null;
        },
        else => return null,
    }
}

fn findLockedMemberOfGlobal(global: []const u8, name: []const u8): BuiltinId? {
    if (gname := table.find_name(global)) {
        if (holder := table.global(gname)) {
            if (mname := table.find_name(name)) {
                return findLockedMemberOf(table.canonical_id(holder), mname);
            }
        }
    }
    return null;
}

fn cmpU32(ctx: void, lhs: u32, rhs: u32): bool {
    * = ctx;
    return lhs < rhs;
}

pub fn listsLaidAnewBetweenTestFiles(allocator: std.mem.Allocator): std.array_list.Managed(u32)! {
    const holders: [2][]const u8 = [ "process", "Bun" ];
    let lists = std.array_list.Managed(u32).init(allocator);
    errdefer lists.deinit();
    for (holder of holders) {
        if (found := findLockedMemberOfGlobal(holder, "argv")) {
            lists.append(found.to_wire())?;
        }
    }
    const empty_ctx: void = undefined;
    std.mem.sort(u32, lists.items, empty_ctx, cmpU32);
    return lists;
}

const VITEST_ROWS: [22]VitestCaseRow = [
    VitestCaseRow{ name: "a.test.ts", text: "import { test } from 'vitest'; test();", expected: true },
    VitestCaseRow{ name: "a.test.js", text: "import 'vitest';", expected: true },
    VitestCaseRow{ name: "a.test.js", text: "export * from 'vitest';", expected: true },
    VitestCaseRow{ name: "a.test.js", text: "await import('vitest');", expected: true },
    VitestCaseRow{ name: "a.test.cjs", text: "require('vitest');", expected: true },
    VitestCaseRow{ name: "a.test.cjs", text: "require('vi' + 'test');", expected: true },
    VitestCaseRow{ name: "a.test.js", text: "if (undefined) import('vitest');", expected: false },
    VitestCaseRow{ name: "a.test.ts", text: "import { vi } from 'vitest';", expected: true },
    VitestCaseRow{ name: "a.test.ts", text: "import vitest from 'vitest';", expected: true },
    VitestCaseRow{ name: "a.test.ts", text: "import * as vitest from 'vitest';", expected: true },
    VitestCaseRow{ name: "a.test.ts", text: "import type { Mock } from 'vitest';", expected: false },
    VitestCaseRow{ name: "a.test.ts", text: "import { type Mock } from 'vitest';", expected: false },
    VitestCaseRow{ name: "a.test.js", text: "import 'bun:test'; test('vitest');", expected: false },
    VitestCaseRow{ name: "a.test.js", text: "import 'vitest/config';", expected: false },
    VitestCaseRow{ name: "a.test.js", text: "vitest;", expected: false },
    VitestCaseRow{ name: "a.test.d.ts", text: "import { test } from 'vitest'; test();", expected: true },
    VitestCaseRow{ name: "types.d.ts", text: "import type { Mock } from 'vitest'; export type Spy = Mock;", expected: false },
    VitestCaseRow{ name: "data.json", text: "[\"vitest\"]", expected: false },
    VitestCaseRow{ name: "a.test.js", text: "// @bun\nimport 'vitest';", expected: false },
    VitestCaseRow{ name: "a.test.js", text: "#!/usr/bin/env bun\n// @bun\nimport 'vitest';", expected: false },
    VitestCaseRow{ name: "a.test.cjs", text: "// @bun @bun-cjs\nrequire('vitest');", expected: false },
    VitestCaseRow{ name: "a.test.js", text: "\n// @bun\nimport 'vitest';", expected: true },
];

pub fn testFindsVitestWhereABuildFindsIt()! {
    let path_buf: [128]u8 = undefined;
    for (row of VITEST_ROWS) {
        const path = std.fmt.bufPrint(path_buf[0..], "/project/{s}", .{ row.name })?;
        const found = importsVitest(path, row.text);
        std.testing.expectEqual(row.expected, found)?;
    }
}

pub fn testNamesTheListsThatTheRunnerLaysAnew(allocator: std.mem.Allocator)! {
    let expected: [2]u32 = [ BuiltinId.ProcessArgv.to_wire(), BuiltinId.BunArgv.to_wire() ];
    const empty_ctx: void = undefined;
    std.mem.sort(u32, expected[0..], empty_ctx, cmpU32);
    let actual = listsLaidAnewBetweenTestFiles(allocator)?;
    defer actual.deinit();
    std.testing.expectEqualSlices(u32, expected[0..], actual.items)?;
}
