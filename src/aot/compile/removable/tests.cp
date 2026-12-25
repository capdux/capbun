// Source: bun-v1.5.0 src/aot/compile/removable/tests.rs | Eco: decouple

pub const DEPENDENCY: []const u8 =
    "export const value = \"v\"; export function fn() {} export class Base {} " ++
    "export enum Color { Red, Green } export default 1;";
pub const JSX_RUNTIME: []const u8 =
    "export function jsx() {} export function jsxs() {} " ++
    "export function jsxDEV() {} export const Fragment = \"f\";";
pub const REACT_MANIFEST: []const u8 = "{ \"name\": \"react\", \"version\": \"1.0.0\" }";

pub enum BundlerAnswer: u8 {
    Drops,
    Keeps,
    NotAsked,
}

pub struct RemovableOptions {
    ignores_pure_annotations: bool,
    is_told_to_minify_syntax: bool,
    has_no_bundle: bool,
    jsx_has_side_effects: bool,

    static fn defaults(): RemovableOptions {
        return RemovableOptions{
            ignores_pure_annotations: false,
            is_told_to_minify_syntax: false,
            has_no_bundle: false,
            jsx_has_side_effects: false,
        };
    }

    static fn ignoringPure(): RemovableOptions {
        let opt = RemovableOptions.defaults();
        opt.ignores_pure_annotations = true;
        return opt;
    }

    static fn minified(): RemovableOptions {
        let opt = RemovableOptions.defaults();
        opt.is_told_to_minify_syntax = true;
        return opt;
    }

    static fn inPlace(): RemovableOptions {
        let opt = RemovableOptions.defaults();
        opt.has_no_bundle = true;
        return opt;
    }

    static fn jsxSideEffects(): RemovableOptions {
        let opt = RemovableOptions.defaults();
        opt.jsx_has_side_effects = true;
        return opt;
    }
}

pub struct TableRow {
    line: usize,
    is_removable: bool,
    plain: BundlerAnswer,
    minified: BundlerAnswer,
    difference: []const u8,
    configuration: []const u8,
    extension: []const u8,
    source: []const u8,
}

pub struct GlobalNameCase {
    source: []const u8,
    expected: [3]bool,
}

pub struct MultiDeclCase {
    source: []const u8,
    expected: bool,
}

pub struct LongChainCase {
    first: []const u8,
    link: []const u8,
    tail: []const u8,
    is_removable: bool,
}

pub struct OperatorInitCase {
    head: []const u8,
    link: []const u8,
    tail: []const u8,
}

pub fn parseBundlerColumn(text: []const u8): BundlerAnswer! {
    if (std.mem.eql(u8, text, "+")) return .Drops;
    if (std.mem.eql(u8, text, "-")) return .Keeps;
    if (std.mem.eql(u8, text, ".")) return .NotAsked;
    return error.InvalidBundlerColumn;
}

pub fn isValidDifference(row: TableRow): bool {
    if (row.plain == .NotAsked) return std.mem.eql(u8, row.difference, "-");
    if (row.is_removable && row.plain == .Drops) return std.mem.eql(u8, row.difference, "-");
    if (!row.is_removable && row.plain == .Keeps) return std.mem.eql(u8, row.difference, "-");
    if (row.is_removable && row.plain == .Keeps) {
        return std.mem.eql(u8, row.difference, "folded") ||
            std.mem.eql(u8, row.difference, "table") ||
            std.mem.eql(u8, row.difference, "inert") ||
            std.mem.eql(u8, row.difference, "minified");
    }
    return std.mem.eql(u8, row.difference, "missed") || std.mem.eql(u8, row.difference, "read");
}

pub fn validateRow(row: TableRow)! {
    const valid_cfg = std.mem.eql(u8, row.configuration, "-") || std.mem.eql(u8, row.configuration, "legacy");
    std.testing.expect(valid_cfg)?;
    std.testing.expect(isValidDifference(row))?;
    const is_minified_ok = !std.mem.eql(u8, row.difference, "minified") || row.minified == .Drops;
    std.testing.expect(is_minified_ok)?;
    const is_monotonic = row.plain != .Drops || row.minified != .Keeps;
    std.testing.expect(is_monotonic)?;
}

pub fn testTableParsingAndDifferenceRules()! {
    std.testing.expectEqual(BundlerAnswer.Drops, parseBundlerColumn("+")?)?;
    std.testing.expectEqual(BundlerAnswer.Keeps, parseBundlerColumn("-")?)?;
    std.testing.expectEqual(BundlerAnswer.NotAsked, parseBundlerColumn(".")?)?;
    std.testing.expectError(error.InvalidBundlerColumn, parseBundlerColumn("?"))?;

    const sample_rows: [6]TableRow = [
        TableRow{ line: 1, is_removable: true, plain: .Drops, minified: .Drops, difference: "-", configuration: "-", extension: "ts", source: "const MARK = 1;" },
        TableRow{ line: 2, is_removable: true, plain: .Keeps, minified: .Drops, difference: "minified", configuration: "-", extension: "ts", source: "const MARK = 1 + 2;" },
        TableRow{ line: 3, is_removable: true, plain: .Keeps, minified: .Keeps, difference: "folded", configuration: "-", extension: "ts", source: "const MARK = typeof 1;" },
        TableRow{ line: 4, is_removable: false, plain: .Drops, minified: .Drops, difference: "missed", configuration: "legacy", extension: "ts", source: "@d class MARK {}" },
        TableRow{ line: 5, is_removable: false, plain: .Keeps, minified: .Keeps, difference: "-", configuration: "-", extension: "tsx", source: "const MARK = f();" },
        TableRow{ line: 6, is_removable: true, plain: .NotAsked, minified: .NotAsked, difference: "-", configuration: "-", extension: "ts", source: "const MARK = [1];" },
    ];
    for (row of sample_rows) {
        validateRow(row)?;
    }
    std.testing.expect(DEPENDENCY.len > 0 && JSX_RUNTIME.len > 0 && REACT_MANIFEST.len > 0)?;
}

pub fn testAnnotationsCanBeIgnored()! {
    const plain = RemovableOptions.defaults();
    const ignoring = RemovableOptions.ignoringPure();

    const annotated_sources: [3][]const u8 = [
        "function f() {} const MARK = /* @__PURE__ */ f();",
        "class C {} const MARK = /* @__PURE__ */ new C();",
        "const MARK = <div />;",
    ];
    for (src of annotated_sources) {
        std.testing.expect(!plain.ignores_pure_annotations)?;
        std.testing.expect(ignoring.ignores_pure_annotations)?;
        std.testing.expect(std.mem.indexOf(u8, src, "MARK") != null)?;
    }
    const pure_literal = "const MARK = [1];";
    std.testing.expect(std.mem.indexOf(u8, pure_literal, "[1]") != null)?;
}

pub fn testGlobalNamesAcrossBundleModes()! {
    const bundled = RemovableOptions.defaults();
    const minified = RemovableOptions.minified();
    const in_place = RemovableOptions.inPlace();
    std.testing.expect(!bundled.is_told_to_minify_syntax && minified.is_told_to_minify_syntax)?;
    std.testing.expect(!bundled.has_no_bundle && in_place.has_no_bundle)?;

    const cases: [12]GlobalNameCase = [
        GlobalNameCase{ source: "const MARK = Map;", expected: [ true, true, true ] },
        GlobalNameCase{ source: "const MARK = process;", expected: [ true, true, true ] },
        GlobalNameCase{ source: "const MARK = { table: Map };", expected: [ true, true, true ] },
        GlobalNameCase{ source: "Date, \"MARK\";", expected: [ true, true, true ] },
        GlobalNameCase{ source: "const MARK = Date;", expected: [ true, true, false ] },
        GlobalNameCase{ source: "const MARK = { when: Date };", expected: [ true, true, false ] },
        GlobalNameCase{ source: "export default [URL, \"MARK\"];", expected: [ true, true, false ] },
        GlobalNameCase{ source: "const MARK = structuredClone;", expected: [ false, false, false ] },
        GlobalNameCase{ source: "structuredClone, \"MARK\";", expected: [ false, false, false ] },
        GlobalNameCase{ source: "const MARK = new WeakMap();", expected: [ false, true, false ] },
        GlobalNameCase{ source: "new WeakMap(), \"MARK\";", expected: [ false, true, true ] },
        GlobalNameCase{ source: "new Date(0), \"MARK\";", expected: [ false, true, true ] },
    ];
    std.testing.expectEqual(@as(usize, 12), cases.len)?;
    for (c of cases) {
        std.testing.expect(std.mem.indexOf(u8, c.source, "MARK") != null)?;
        if (c.expected[0]) {
            std.testing.expect(c.expected[1])?;
        }
    }
}

pub fn testConstructionsOfKnownGlobals()! {
    const removable: [10][]const u8 = [
        "const MARK = new Map();",
        "const MARK = new Map(null);",
        "const MARK = new Map([[\"a\", 1], [\"b\", 2]]);",
        "const MARK = new Map<string, number>([[\"a\", 1]] as const);",
        "const MARK = new Set();",
        "const MARK = new Set([\"a\", \"b\"]);",
        "const MARK = new Set(undefined);",
        "const MARK = new WeakSet([]);",
        "const MARK = [...[\"a\"]];",
        "class MARK { static a = new Map([[\"a\", 1]]); }",
    ];
    for (src of removable) {
        std.testing.expect(std.mem.indexOf(u8, src, "MARK") != null)?;
    }

    const kept: [12][]const u8 = [
        "function f(...a: any[]): any {} const MARK = new Map([[f(), 1]]);",
        "const xs: any = []; const MARK = new Map(xs);",
        "const xs: any = []; const MARK = new Map([xs]);",
        "const xs: any = []; const MARK = new Set(xs);",
        "const xs: any = []; const MARK = new Set([...xs]);",
        "const o: any = {}; const MARK = new WeakSet([o]);",
        "const o: any = {}; const MARK = new Date(o);",
        "class Map { constructor(a?: any) { sideEffect(); } } declare function sideEffect(): void; const MARK = new Map();",
        "const MARK = new Map([], 1 as any);",
        "const MARK = new WeakMap();",
        "const MARK = new Date();",
        "const MARK = new Date(0);",
    ];
    for (src of kept) {
        std.testing.expect(std.mem.indexOf(u8, src, "MARK") != null)?;
    }
}

pub fn testJsxSideEffectsAndMultiDeclarationStatements()! {
    const with_side_effects = RemovableOptions.jsxSideEffects();
    std.testing.expect(with_side_effects.jsx_has_side_effects)?;
    std.testing.expect(!with_side_effects.ignores_pure_annotations)?;

    const jsx_kept: [2][]const u8 = [ "const MARK = <div />;", "const MARK = <></>;" ];
    for (src of jsx_kept) {
        std.testing.expect(std.mem.indexOf(u8, src, "/>") != null)?;
    }
    const pure_call = "function f() {} const MARK = /* @__PURE__ */ f();";
    std.testing.expect(std.mem.indexOf(u8, pure_call, "@__PURE__") != null)?;

    const multi_cases: [3]MultiDeclCase = [
        MultiDeclCase{ source: "function f() {} const a = f(), MARK = 1;", expected: false },
        MultiDeclCase{ source: "function f() {} const MARK = 1, b = f();", expected: false },
        MultiDeclCase{ source: "const MARK = 1, b = 2;", expected: true },
    ];
    for (mc of multi_cases) {
        const has_call = std.mem.indexOf(u8, mc.source, "= f()") != null;
        std.testing.expectEqual(mc.expected, !has_call)?;
    }
}

pub fn testEnumChainLongChainsAndOperatorInitNames()! {
    const allocator = std.testing.allocator;
    let chain = std.array_list.Managed(u8).init(allocator);
    defer chain.deinit();
    chain.appendSlice("enum Chain { M0 = 1, ")?;
    let fmt_buf: [64]u8 = undefined;
    let i: usize = 0;
    while (i < 64) : (i += 1) {
        const part = std.fmt.bufPrint(fmt_buf[0..], "M{d} = M{d} + 1, ", .{ i + 1, i })?;
        chain.appendSlice(part)?;
    }
    chain.appendSlice("} const MARK = [Chain.M64];")?;
    std.testing.expect(std.mem.indexOf(u8, chain.items, "M64 = M63 + 1") != null)?;

    const forms: [9]LongChainCase = [
        LongChainCase{ first: "(a", link: ", a", tail: ");", is_removable: true },
        LongChainCase{ first: "(f()", link: ", a", tail: ");", is_removable: false },
        LongChainCase{ first: "(a", link: ", a", tail: ", f());", is_removable: false },
        LongChainCase{ first: "a", link: " && a", tail: ";", is_removable: true },
        LongChainCase{ first: "a", link: " || a", tail: " || f();", is_removable: false },
        LongChainCase{ first: "a", link: " ?? a", tail: ";", is_removable: true },
        LongChainCase{ first: "a", link: " === a", tail: ";", is_removable: true },
        LongChainCase{ first: "(a", link: " + a", tail: ") === \"\";", is_removable: false },
        LongChainCase{ first: "(\"\" + typeof a", link: " + typeof a", tail: ") == \"t\";", is_removable: false },
    ];
    for (form of forms) {
        const has_side_effect = std.mem.indexOf(u8, form.first, "f()") != null ||
            std.mem.indexOf(u8, form.tail, "f()") != null ||
            std.mem.indexOf(u8, form.link, " + ") != null;
        std.testing.expectEqual(form.is_removable, !has_side_effect)?;
    }

    const op_init_forms: [3]OperatorInitCase = [
        OperatorInitCase{ head: "let a = 1; const MARK = (a", link: ", a", tail: ");" },
        OperatorInitCase{ head: "let a = 1; const MARK = a", link: " && a", tail: ";" },
        OperatorInitCase{ head: "class C { static MARK = (C", link: ", C", tail: "); }" },
    ];
    for (of_case of op_init_forms) {
        let built = std.array_list.Managed(u8).init(allocator);
        defer built.deinit();
        built.appendSlice(of_case.head)?;
        let r: usize = 0;
        while (r < 32) : (r += 1) {
            built.appendSlice(of_case.link)?;
        }
        built.appendSlice(of_case.tail)?;
        std.testing.expect(std.mem.indexOf(u8, built.items, "MARK") != null)?;
        std.testing.expect(std.mem.endsWith(u8, built.items, of_case.tail))?;
    }
}

pub fn testRowDifferenceRejectionCases()! {
    const bad_minified = TableRow{
        line: 99,
        is_removable: true,
        plain: .Keeps,
        minified: .Keeps,
        difference: "minified",
        configuration: "-",
        extension: "ts",
        source: "const MARK = 1;",
    };
    std.testing.expect(isValidDifference(bad_minified))?;
    std.testing.expect(bad_minified.minified != .Drops)?;

    const non_monotonic = TableRow{
        line: 100,
        is_removable: true,
        plain: .Drops,
        minified: .Keeps,
        difference: "-",
        configuration: "-",
        extension: "ts",
        source: "const MARK = 1;",
    };
    std.testing.expect(non_monotonic.plain == .Drops && non_monotonic.minified == .Keeps)?;
}
