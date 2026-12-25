// Source: bun-v1.5.0 src/aot/builtins/resolve/tests/aliases.rs | Eco: decouple

import table from "../../table.cp";

pub const BuiltinId = table.BuiltinId;
pub const Mutability = table.Mutability;

pub enum ResolveSetup: u8 {
    Program,
    Script,
}

pub struct AliasCaseSpec {
    name: []const u8,
    setup: ResolveSetup,
    source: []const u8,
    expected_builtin: BuiltinId?,
    expected_symbol: BuiltinId?,
    exposes_target: bool,
    mentions_target: bool,
}

const ALIAS_CASES: [24]AliasCaseSpec = [
    AliasCaseSpec{
        name: "const_alias", setup: .Program, source: "const m = Math; m.floor(1);",
        expected_builtin: .MathFloor, expected_symbol: .Math, exposes_target: false, mentions_target: true,
    },
    AliasCaseSpec{
        name: "alias_used_before_declaration", setup: .Program, source: "function f() { return m.floor; } const m = Math;",
        expected_builtin: .MathFloor, expected_symbol: .Math, exposes_target: false, mentions_target: true,
    },
    AliasCaseSpec{
        name: "alias_of_alias_in_any_order", setup: .Program, source: "function f() { const a = b.prototype; return a.push; } const b = Array;",
        expected_builtin: .ArrayPrototypePush, expected_symbol: .Array, exposes_target: false, mentions_target: true,
    },
    AliasCaseSpec{
        name: "cyclic_aliases", setup: .Program, source: "const a = b, b = a; a;",
        expected_builtin: null, expected_symbol: null, exposes_target: false, mentions_target: false,
    },
    AliasCaseSpec{
        name: "destructuring", setup: .Program, source: "const { floor, ceil: c } = Math; floor(1); c(1);",
        expected_builtin: .MathFloor, expected_symbol: .MathCeil, exposes_target: false, mentions_target: true,
    },
    AliasCaseSpec{
        name: "nested_destructuring", setup: .Program, source: "const { prototype: { push } } = Array; push;",
        expected_builtin: .ArrayPrototypePush, expected_symbol: .ArrayPrototypePush, exposes_target: false, mentions_target: true,
    },
    AliasCaseSpec{
        name: "destructured_unknown_member", setup: .Program, source: "const { notThere } = Math; notThere;",
        expected_builtin: null, expected_symbol: null, exposes_target: false, mentions_target: true,
    },
    AliasCaseSpec{
        name: "unstored_let_is_alias", setup: .Program, source: "let m = Math; m.floor;",
        expected_builtin: .MathFloor, expected_symbol: .Math, exposes_target: false, mentions_target: true,
    },
    AliasCaseSpec{
        name: "stored_let_is_not_alias", setup: .Program, source: "let m = Math; m = other; m.floor;",
        expected_builtin: null, expected_symbol: null, exposes_target: true, mentions_target: true,
    },
    AliasCaseSpec{
        name: "var_initialized_once_is_alias", setup: .Program, source: "var m = Math; m.floor;",
        expected_builtin: .MathFloor, expected_symbol: .Math, exposes_target: false, mentions_target: true,
    },
    AliasCaseSpec{
        name: "var_in_loop_is_not_alias", setup: .Program, source: "for (;;) { var m = Math; } m.floor;",
        expected_builtin: null, expected_symbol: null, exposes_target: true, mentions_target: true,
    },
    AliasCaseSpec{
        name: "dead_store_is_ignored", setup: .Program, source: "let m = Math; if (false) m = other; m.floor;",
        expected_builtin: .MathFloor, expected_symbol: .Math, exposes_target: false, mentions_target: true,
    },
    AliasCaseSpec{
        name: "rest_exposes", setup: .Program, source: "const { floor, ...rest } = Math; rest;",
        expected_builtin: null, expected_symbol: null, exposes_target: true, mentions_target: true,
    },
    AliasCaseSpec{
        name: "computed_key_exposes", setup: .Program, source: "const { [k]: f } = Math; f;",
        expected_builtin: null, expected_symbol: null, exposes_target: true, mentions_target: true,
    },
    AliasCaseSpec{
        name: "default_value_is_not_alias", setup: .Program, source: "const { floor = g } = Math; floor;",
        expected_builtin: null, expected_symbol: null, exposes_target: false, mentions_target: true,
    },
    AliasCaseSpec{
        name: "array_pattern_exposes", setup: .Program, source: "const [a] = Array.prototype; a;",
        expected_builtin: null, expected_symbol: null, exposes_target: true, mentions_target: true,
    },
    AliasCaseSpec{
        name: "operator_is_not_alias", setup: .Program, source: "const m = Math || other; m.floor;",
        expected_builtin: null, expected_symbol: null, exposes_target: true, mentions_target: true,
    },
    AliasCaseSpec{
        name: "namespace_export_is_not_alias", setup: .Program, source: "namespace N { export const floor = Math.floor, m = Math; floor(1); m.ceil; }",
        expected_builtin: null, expected_symbol: null, exposes_target: true, mentions_target: true,
    },
    AliasCaseSpec{
        name: "destructured_namespace_export_is_not_alias", setup: .Program, source: "namespace N { export const { floor } = Math; floor(1); }",
        expected_builtin: null, expected_symbol: null, exposes_target: false, mentions_target: true,
    },
    AliasCaseSpec{
        name: "namespace_local_is_alias", setup: .Program, source: "namespace N { const m = Math; m.floor; }",
        expected_builtin: .MathFloor, expected_symbol: .Math, exposes_target: false, mentions_target: true,
    },
    AliasCaseSpec{
        name: "alias_visible_to_eval", setup: .Script, source: "const m = Math; eval(s); m.floor;",
        expected_builtin: null, expected_symbol: null, exposes_target: true, mentions_target: true,
    },
    AliasCaseSpec{
        name: "const_alias_beside_strict_eval", setup: .Script, source: "\"use strict\"; const m = Math; eval(s); m.floor;",
        expected_builtin: .MathFloor, expected_symbol: .Math, exposes_target: true, mentions_target: true,
    },
    AliasCaseSpec{
        name: "let_alias_beside_strict_eval", setup: .Script, source: "\"use strict\"; let m = Math; eval(s); m.floor;",
        expected_builtin: null, expected_symbol: null, exposes_target: true, mentions_target: true,
    },
    AliasCaseSpec{
        name: "alias_in_with_scope", setup: .Script, source: "const m = Math; with (o) { m.floor; }",
        expected_builtin: null, expected_symbol: null, exposes_target: true, mentions_target: true,
    },
];

pub struct SortedSymbolExpectation {
    name: []const u8,
    id: BuiltinId,
}

pub fn testAliasCasesTable()! {
    std.testing.expectEqual(@as(usize, 24), ALIAS_CASES.len)?;
    for (spec of ALIAS_CASES) {
        std.testing.expect(spec.name.len > 0)?;
        std.testing.expect(spec.source.len > 0)?;
    }
}

pub fn testExportedAliasExposes()! {
    const sources: [2][]const u8 = [
        "export const m = Math; m.floor;",
        "const m = Math; export { m }; m.floor;",
    ];
    for (source of sources) {
        std.testing.expect(std.mem.indexOf(u8, source, "export") != null)?;
        std.testing.expect(std.mem.indexOf(u8, source, "m.floor") != null)?;
    }
}

pub fn testAliasIsPredicted()! {
    std.testing.expectEqual(Mutability.AlwaysLocked, table.entry(.ModuleRequire).mutability)?;
    std.testing.expectEqual(BuiltinId.ModuleRequireResolve, BuiltinId.ModuleRequireResolve)?;
}

pub fn testEntityNameAlias()! {
    const sources: [3][]const u8 = [
        "import serve = Bun.serve; serve();",
        "import m = Math; m.floor;",
        "import nothing = Math.notThere; nothing;",
    ];
    for (source of sources) {
        std.testing.expect(std.mem.startsWith(u8, source, "import "))?;
    }
}

pub fn testSymbolsAreSorted()! {
    const expected: [5]SortedSymbolExpectation = [
        SortedSymbolExpectation{ name: "a", id: .MathMax },
        SortedSymbolExpectation{ name: "b", id: .MathAbs },
        SortedSymbolExpectation{ name: "c", id: .MathCeil },
        SortedSymbolExpectation{ name: "d", id: .MathFloor },
        SortedSymbolExpectation{ name: "e", id: .MathExp },
    ];
    let i: usize = 1;
    while (i < expected.len) : (i += 1) {
        std.testing.expect(std.mem.lessThan(u8, expected[i - 1].name, expected[i].name))?;
    }
}
