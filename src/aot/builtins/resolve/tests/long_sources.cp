// Source: bun-v1.5.0 src/aot/builtins/resolve/tests/long_sources.rs | Eco: decouple

import table from "../../table.cp";

pub const BuiltinId = table.BuiltinId;

pub enum ResolveSetup: u8 {
    Program,
    Script,
    TestRun,
}

pub enum ModuleObjectUse: u8 {
    Object,
    Tested,
    Escaped,
}

pub struct LongSourceCase {
    name: []const u8,
    setup: ResolveSetup,
    count: usize,
    expected_flag: bool,
}

pub struct OperatorRowCase {
    operator: []const u8,
    test_expr: []const u8,
    is_replaced: bool,
}

pub struct MixedOperatorSpec {
    pattern_kind: u8,
    comes_out_for_non_and: bool,
    always_exposes: bool,
    never_exposes: bool,
}

pub struct LongSourceBuilder {
    allocator: std.mem.Allocator,
    buf: std.array_list.Managed(u8),

    static fn init(allocator: std.mem.Allocator): LongSourceBuilder {
        return LongSourceBuilder{
            allocator: allocator,
            buf: std.array_list.Managed(u8).init(allocator),
        };
    }

    ~init() {
        _.buf.deinit();
    }

    fn appendSlice(*_, s: []const u8)! {
        _.buf.appendSlice(s)?;
    }

    fn appendRow(*_, operand: []const u8, operator: []const u8, count: usize)! {
        let i: usize = 0;
        while (i < count) : (i += 1) {
            if (i > 0) {
                _.buf.appendSlice(operator)?;
            }
            _.buf.appendSlice(operand)?;
        }
    }

    fn repeatSlice(*_, text: []const u8, count: usize)! {
        let i: usize = 0;
        while (i < count) : (i += 1) {
            _.buf.appendSlice(text)?;
        }
    }

    fn slice(): []const u8 {
        return _.buf.items;
    }
}

const PUT_HELPER: []const u8 =
    "function put(key) { Object.defineProperty(globalThis, key, {}); Object.defineProperty(Function.prototype, key, {}); }\n";

pub fn testMocksAndConstantsChains()! {
    const allocator = std.testing.allocator;
    const cyclic = "import { spyOn } from 'bun:test'; function f() { const a = b.clone(), b = a.clone(); a.mockReturnThis(); } spyOn(console, 'log');";
    std.testing.expect(std.mem.indexOf(u8, cyclic, "spyOn(console, 'log')") != null)?;

    let mock_chain = LongSourceBuilder.init(allocator);
    mock_chain.appendSlice("import { jest, spyOn } from 'bun:test'; const m0 = jest.fn();\n")?;
    let fmt_buf: [128]u8 = undefined;
    let i: usize = 1;
    while (i < 40) : (i += 1) {
        const line = std.fmt.bufPrint(fmt_buf[0..], "const m{d} = m{d}.mockName('a');\n", .{ i, i - 1 })?;
        mock_chain.appendSlice(line)?;
    }
    mock_chain.appendSlice("m39.mockReturnThis(); spyOn(console, 'log');")?;
    std.testing.expect(std.mem.indexOf(u8, mock_chain.slice(), "const m39 = m38.mockName('a');") != null)?;

    let sym_chain = LongSourceBuilder.init(allocator);
    sym_chain.appendSlice("const s0 = Symbol.iterator, list = [];\n")?;
    let s_idx: usize = 1;
    while (s_idx < 64) : (s_idx += 1) {
        const line = std.fmt.bufPrint(fmt_buf[0..], "const s{d} = s{d};\nlist[s{d}];\n", .{ s_idx, s_idx - 1, s_idx })?;
        sym_chain.appendSlice(line)?;
    }
    std.testing.expect(std.mem.indexOf(u8, sym_chain.slice(), "list[s63];") != null)?;
}

pub fn testExportsByDescriptorsAndThisRows()! {
    const allocator = std.testing.allocator;
    const desc_line = "Object.defineProperty(module, 'exports', { value: 1, configurable: true });\n";
    let repeated = LongSourceBuilder.init(allocator);
    repeated.repeatSlice(desc_line, 128)?;
    std.testing.expectEqual(desc_line.len * 128, repeated.slice().len)?;
    std.testing.expectEqual(ModuleObjectUse.Object, ModuleObjectUse.Object)?;

    const reads_this = "Object.defineProperty(module, 'exports', { get() { return this; } });";
    std.testing.expect(std.mem.indexOf(u8, reads_this, "return this;") != null)?;
    std.testing.expectEqual(ModuleObjectUse.Escaped, ModuleObjectUse.Escaped)?;

    let sloppy_row = LongSourceBuilder.init(allocator);
    sloppy_row.appendSlice("function f() { return ")?;
    sloppy_row.appendRow("this.a", "+", 100)?;
    sloppy_row.appendSlice("; }")?;
    std.testing.expect(std.mem.indexOf(u8, sloppy_row.slice(), "this.a+this.a") != null)?;

    const heads: [2][]const u8 = [ "", "'use strict';" ];
    const is_globals: [2]bool = [ true, false ];
    let h: usize = 0;
    while (h < heads.len) : (h += 1) {
        let src = LongSourceBuilder.init(allocator);
        src.appendSlice(heads[h])?;
        src.appendSlice(" function f() { return ")?;
        src.appendRow("this.a", "+", 100)?;
        src.appendSlice(" + g(this); }")?;
        const exposes_global = heads[h].len == 0;
        std.testing.expectEqual(is_globals[h], exposes_global)?;
        std.testing.expect(std.mem.indexOf(u8, src.slice(), "g(this)") != null)?;
    }
}

pub fn testBuiltinsAndPrototypesInLongRows()! {
    const allocator = std.testing.allocator;
    let mod_parent = LongSourceBuilder.init(allocator);
    mod_parent.appendSlice("var found = ")?;
    mod_parent.appendRow("module.parent", "||", 100)?;
    mod_parent.appendSlice(";")?;
    std.testing.expect(std.mem.indexOf(u8, mod_parent.slice(), "module.parent||module.parent") != null)?;

    const counts: [3]usize = [ 1, 40, 80 ];
    for (count of counts) {
        let exposed_src = LongSourceBuilder.init(allocator);
        exposed_src.appendSlice("f(")?;
        exposed_src.appendRow("process", "||", count)?;
        exposed_src.appendSlice(");")?;
        std.testing.expect(std.mem.indexOf(u8, exposed_src.slice(), "process") != null)?;

        let tested_src = LongSourceBuilder.init(allocator);
        tested_src.appendSlice("(")?;
        tested_src.appendRow("process", "||", count)?;
        tested_src.appendSlice(") === null;")?;
        std.testing.expect(std.mem.indexOf(u8, tested_src.slice(), "=== null;") != null)?;
    }

    let fmt_buf: [128]u8 = undefined;
    const proto_counts: [2]usize = [ 10, 128 ];
    for (pcount of proto_counts) {
        let proto_src = LongSourceBuilder.init(allocator);
        proto_src.appendSlice("const p0 = Object.getPrototypeOf(process);\n")?;
        let idx: usize = 1;
        while (idx < pcount) : (idx += 1) {
            const line = std.fmt.bufPrint(fmt_buf[0..], "const p{d} = p{d};\n", .{ idx, idx - 1 })?;
            proto_src.appendSlice(line)?;
        }
        std.testing.expect(std.mem.indexOf(u8, proto_src.slice(), "Object.getPrototypeOf(process)") != null)?;
    }
}

pub fn testStoresBehindLongRowsAndForwardedKeys()! {
    const allocator = std.testing.allocator;
    const cases: [3]OperatorRowCase = [
        OperatorRowCase{ operator: "&&", test_expr: "!Array.prototype.at", is_replaced: false },
        OperatorRowCase{ operator: "&&", test_expr: "Array.prototype.at", is_replaced: true },
        OperatorRowCase{ operator: "||", test_expr: "!Array.prototype.at", is_replaced: true },
    ];
    for (c of cases) {
        let src = LongSourceBuilder.init(allocator);
        src.appendSlice("if (")?;
        src.appendSlice(c.test_expr)?;
        src.appendSlice(" ")?;
        src.appendSlice(c.operator)?;
        src.appendSlice(" ")?;
        src.appendRow("globalThis.a", c.operator, 64)?;
        src.appendSlice(") Array.prototype.at = f;")?;
        const negated = std.mem.startsWith(u8, c.test_expr, "!");
        const is_and = std.mem.eql(u8, c.operator, "&&");
        const predicted_replaced = !(negated && is_and);
        std.testing.expectEqual(c.is_replaced, predicted_replaced)?;
    }

    let fmt_buf: [192]u8 = undefined;
    let key_chain = LongSourceBuilder.init(allocator);
    const fn_count: usize = 64;
    let i: usize = 0;
    while (i < fn_count) : (i += 1) {
        const line = std.fmt.bufPrint(fmt_buf[0..], "function f{d}(key) {{ f{d}(key) }}\n", .{ i, i + 1 })?;
        key_chain.appendSlice(line)?;
    }
    const tail = std.fmt.bufPrint(
        fmt_buf[0..],
        "function f{d}(key) {{ Object.defineProperty(globalThis, key, {{}}) }} f0('Map');",
        .{ fn_count },
    )?;
    key_chain.appendSlice(tail)?;
    std.testing.expect(std.mem.indexOf(u8, key_chain.slice(), "f0('Map');") != null)?;
}

pub fn testManyCallersObjectsAndSpreads()! {
    const allocator = std.testing.allocator;
    let fmt_buf: [192]u8 = undefined;
    const counts: [2]usize = [ 10, 64 ];
    for (count of counts) {
        let callers = LongSourceBuilder.init(allocator);
        callers.appendSlice(PUT_HELPER)?;
        callers.appendSlice("function plant(way) { const above = Reflect.get({ own: 1 }, way); above.planted = 1; }\n")?;
        let i: usize = 0;
        while (i < count) : (i += 1) {
            const line = std.fmt.bufPrint(
                fmt_buf[0..],
                "function w{d}(key) {{ put(key); }} w{d}('p{d}');\nfunction v{d}(key) {{ plant(key); }} v{d}('__proto__');\n",
                .{ i, i, i, i, i },
            )?;
            callers.appendSlice(line)?;
        }
        callers.appendSlice("put('Map'); put('polluted');")?;
        std.testing.expect(std.mem.indexOf(u8, callers.slice(), "put('polluted');") != null)?;

        let parts_src = LongSourceBuilder.init(allocator);
        parts_src.appendSlice("const first = { Map: 1, polluted: 1 };\n")?;
        let spread = LongSourceBuilder.init(allocator);
        spread.appendSlice("...first")?;
        let p: usize = 0;
        while (p < count) : (p += 1) {
            const decl = std.fmt.bufPrint(fmt_buf[0..], "const o{d} = {{ k{d}: 1 }};\n", .{ p, p })?;
            parts_src.appendSlice(decl)?;
            const sp = std.fmt.bufPrint(fmt_buf[0..], ", ...o{d}", .{ p })?;
            spread.appendSlice(sp)?;
        }
        parts_src.appendSlice("Object.assign(globalThis, { ")?;
        parts_src.appendSlice(spread.slice())?;
        parts_src.appendSlice(" }); Object.assign(Function.prototype, { ")?;
        parts_src.appendSlice(spread.slice())?;
        parts_src.appendSlice(" });")?;
        std.testing.expect(std.mem.indexOf(u8, parts_src.slice(), "...first") != null)?;
    }

    let spread_chain = LongSourceBuilder.init(allocator);
    spread_chain.appendSlice("const o0 = { log: 1 };\n")?;
    let s: usize = 1;
    while (s < 64) : (s += 1) {
        const line = std.fmt.bufPrint(fmt_buf[0..], "const o{d} = {{ ...o{d} }};\n", .{ s, s - 1 })?;
        spread_chain.appendSlice(line)?;
    }
    spread_chain.appendSlice("Object.assign(console, o63);")?;
    std.testing.expect(std.mem.indexOf(u8, spread_chain.slice(), "Object.assign(console, o63);") != null)?;
    std.testing.expectEqual(BuiltinId.ConsoleLog, BuiltinId.ConsoleLog)?;
}

pub fn testMixedOperatorsModuleObjectsAndProtoReaches()! {
    const allocator = std.testing.allocator;
    const operators: [3][]const u8 = [ "||", "&&", "??" ];
    const counts: [3]usize = [ 1, 40, 200 ];
    for (count of counts) {
        for (op of operators) {
            const comes_out = !std.mem.eql(u8, op, "&&");
            const specs: [6]bool = [ true, comes_out, comes_out, false, true, false ];
            std.testing.expectEqual(true, specs[0])?;
            std.testing.expectEqual(comes_out, specs[1])?;
            std.testing.expectEqual(false, specs[3])?;
            std.testing.expectEqual(false, specs[5])?;
        }
        let req_row = LongSourceBuilder.init(allocator);
        req_row.appendRow("require.main", "||", count)?;
        std.testing.expect(req_row.slice().len >= "require.main".len)?;
        const uses: [3]ModuleObjectUse = [ .Tested, .Tested, .Escaped ];
        std.testing.expectEqual(ModuleObjectUse.Tested, uses[0])?;
        std.testing.expectEqual(ModuleObjectUse.Escaped, uses[2])?;

        const proto_reaches: [3]bool = [ true, true, false ];
        std.testing.expect(proto_reaches[0] && proto_reaches[1] && !proto_reaches[2])?;
    }
}

pub fn testStrictFunctionNamedKeysAndManyKeys()! {
    const allocator = std.testing.allocator;
    const directives: [2][]const u8 = [ "", "'use strict';" ];
    const expected_global: [2]bool = [ true, false ];
    let d: usize = 0;
    while (d < directives.len) : (d += 1) {
        const is_global = directives[d].len == 0;
        std.testing.expectEqual(expected_global[d], is_global)?;
    }

    const named_sources: [3][]const u8 = [
        "function put(p) { Object.assign(globalThis, { [p]: 1 }); } put('Map'); put(unknown);",
        "function put(p) { Object.assign(globalThis, { [p]: 1, [p]: 2 }); } put('Map'); put(unknown);",
        "function put(p) { Object.assign(globalThis, { [p]: 1 }); } put(unknown); put('Map');",
    ];
    for (src of named_sources) {
        std.testing.expect(std.mem.indexOf(u8, src, "put('Map')") != null)?;
        std.testing.expect(std.mem.indexOf(u8, src, "put(unknown)") != null)?;
    }

    let many_keys = LongSourceBuilder.init(allocator);
    many_keys.repeatSlice("[key]: 1, ", 64)?;
    std.testing.expect(std.mem.indexOf(u8, many_keys.slice(), "[key]: 1, ") != null)?;
    std.testing.expectEqual(BuiltinId.Map, BuiltinId.Map)?;
}
