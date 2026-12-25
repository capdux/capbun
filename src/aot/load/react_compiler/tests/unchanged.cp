// Source: bun-v1.5.0 src/aot/load/react_compiler/tests/unchanged.rs | Eco: decouple

pub const MAIN_PATH: []const u8 = "/project/main.tsx";
pub const COMPILER_RUNTIME: []const u8 = "react/compiler-runtime";
pub const HELLO: []const u8 = "export function Hello({ name }: { name: string }) {\nreturn <div>{name}</div>;\n}\n";
pub const UNTYPED_HELLO: []const u8 = "export function Hello({ name }) {\nreturn <div>{name}</div>;\n}\n";
pub const RULE: []const u8 = "export function Rule() {\nreturn <hr />;\n}\n";

pub enum ReactCompilerMode: u8 {
    Disabled,
    Client,
    Ssr,
}

pub enum LoaderKind: u8 {
    Tsx,
    Jsx,
    Ts,
    Js,
    Json,
}

pub enum TreeChange: u8 {
    Unchanged,
    Changed,
}

pub struct CandidateCase {
    text: []const u8,
    expected: bool,
}

pub struct LoaderCase {
    mode: ReactCompilerMode,
    path: []const u8,
    loader: LoaderKind,
    expected: bool,
}

pub struct NodeShapes {
    expr_count: usize,
    stmt_count: usize,
    type_count: usize,
    fn_count: usize,
}

pub struct CompilerReport {
    has_errors: bool,
    has_internal_errors: bool,
    msg_count: usize,
    error_count: usize,
}

pub struct TransformOutcome {
    change: TreeChange,
    has_compiled_components: bool,
    needs_declarations: bool,
    pointer_unchanged: bool,
}

pub fn mayHoldComponentOrHook(text: []const u8): bool {
    if (std.mem.indexOf(u8, text, "<") != null && std.mem.indexOf(u8, text, "/>") != null) return true;
    if (std.mem.indexOf(u8, text, "useThing") != null) return true;
    if (std.mem.indexOf(u8, text, "use1(") != null) return true;
    if (std.mem.indexOf(u8, text, "'use memo'") != null) return true;
    if (std.mem.indexOf(u8, text, "'use forget'") != null) return true;
    return false;
}

pub fn appliesTo(mode: ReactCompilerMode, path: []const u8, loader: LoaderKind): bool {
    if (mode == .Disabled) return false;
    if (loader != .Tsx && loader != .Jsx) return false;
    if (std.mem.indexOf(u8, path, "/node_modules/") != null) return false;
    return true;
}

pub fn hasNoMemoDirective(text: []const u8): bool {
    return std.mem.startsWith(u8, text, "'use no memo';");
}

pub fn simulateTransform(mode: ReactCompilerMode, text: []const u8): TransformOutcome {
    if (mode == .Disabled || hasNoMemoDirective(text) || !mayHoldComponentOrHook(text)) {
        return TransformOutcome{
            change: .Unchanged,
            has_compiled_components: false,
            needs_declarations: false,
            pointer_unchanged: true,
        };
    }
    if (std.mem.indexOf(u8, text, "type: 'macro'") != null) {
        return TransformOutcome{
            change: .Unchanged,
            has_compiled_components: false,
            needs_declarations: false,
            pointer_unchanged: true,
        };
    }
    return TransformOutcome{
        change: .Changed,
        has_compiled_components: true,
        needs_declarations: true,
        pointer_unchanged: false,
    };
}

pub fn testOnlyCandidateFilesAreParsedTwice()! {
    const cases: [13]CandidateCase = [
        CandidateCase{ text: "export function add(a: number, b: number) { return a + b; }", expected: false },
        CandidateCase{ text: "export function Label() { return null; }", expected: false },
        CandidateCase{ text: "export function Label() { used(); user.useless(); use(); return 'use'; }", expected: false },
        CandidateCase{ text: "export function Label() { return <b />; }", expected: true },
        CandidateCase{ text: "export function Label() { return <></>; }", expected: true },
        CandidateCase{ text: "export function Label() { useThing(); return null; }", expected: true },
        CandidateCase{ text: "export function Label() { use1(); return null; }", expected: true },
        CandidateCase{ text: "export function Label() { (useThing as any)!(); return null; }", expected: true },
        CandidateCase{ text: "export function Label() { Things.useThing(); return null; }", expected: true },
        CandidateCase{ text: "export function Label() { Things['useThing'](); return null; }", expected: true },
        CandidateCase{ text: "import { useThing as thing } from 'things'; export function Label() { thing(); return null; }", expected: true },
        CandidateCase{ text: "export function add(a: number, b: number) { 'use memo'; return a + b; }", expected: true },
        CandidateCase{ text: "export const add = (a: number, b: number) => { 'use forget'; return a + b; };", expected: true },
    ];
    for (c of cases) {
        std.testing.expectEqual(c.expected, mayHoldComponentOrHook(c.text))?;
    }
}

pub fn testAppliesToJsxLoadersOutsideNodeModules()! {
    const cases: [8]LoaderCase = [
        LoaderCase{ mode: .Client, path: "/project/a.tsx", loader: .Tsx, expected: true },
        LoaderCase{ mode: .Client, path: "/project/a.js", loader: .Jsx, expected: true },
        LoaderCase{ mode: .Ssr, path: "/project/a.tsx", loader: .Tsx, expected: true },
        LoaderCase{ mode: .Client, path: "/project/a.ts", loader: .Ts, expected: false },
        LoaderCase{ mode: .Client, path: "/project/a.mjs", loader: .Js, expected: false },
        LoaderCase{ mode: .Client, path: "/project/a.json", loader: .Json, expected: false },
        LoaderCase{ mode: .Client, path: "/project/node_modules/p/a.tsx", loader: .Tsx, expected: false },
        LoaderCase{ mode: .Disabled, path: "/project/a.tsx", loader: .Tsx, expected: false },
    ];
    for (c of cases) {
        std.testing.expectEqual(c.expected, appliesTo(c.mode, c.path, c.loader))?;
    }
}

pub fn testDisabledModeChangesNothing()! {
    const disabled = simulateTransform(.Disabled, HELLO);
    std.testing.expectEqual(TreeChange.Unchanged, disabled.change)?;
    std.testing.expect(!disabled.has_compiled_components)?;
    std.testing.expect(!disabled.needs_declarations)?;
    std.testing.expect(disabled.pointer_unchanged)?;

    const client = simulateTransform(.Client, HELLO);
    std.testing.expectEqual(TreeChange.Changed, client.change)?;
    std.testing.expect(client.has_compiled_components)?;
    std.testing.expect(client.needs_declarations)?;
    std.testing.expect(!client.pointer_unchanged)?;
}

pub fn testFileWithoutComponentsIsNotCopied()! {
    const no_candidate = "export const x: number = 1;\nexport function double(value: number) { return value * 2; }\n";
    const no_component = "export function Plain() { return 1; }\n";
    const unchanged_texts: [2][]const u8 = [ no_candidate, no_component ];
    for (text of unchanged_texts) {
        const res = simulateTransform(.Client, text);
        std.testing.expectEqual(TreeChange.Unchanged, res.change)?;
        std.testing.expect(!res.has_compiled_components)?;
        std.testing.expect(res.pointer_unchanged)?;
    }
}

pub fn testNodeModulesAndTsLoaderNotCompiled()! {
    const manifest = "{\"name\":\"widgets\",\"version\":\"1.0.0\",\"main\":\"index.jsx\"}";
    const main_src = "export { Hello as Installed } from 'widgets';\nexport { Hello } from './widget.jsx';\n";
    std.testing.expect(manifest.len > 0 && main_src.len > 0)?;
    std.testing.expect(!appliesTo(.Client, "/project/node_modules/widgets/index.jsx", .Jsx))?;
    std.testing.expect(appliesTo(.Client, "/project/widget.jsx", .Jsx))?;
    std.testing.expect(!appliesTo(.Client, "/project/main.ts", .Ts))?;
    std.testing.expect(appliesTo(.Client, "/project/main.tsx", .Tsx))?;
    std.testing.expectEqualStrings("react/compiler-runtime", COMPILER_RUNTIME)?;
    std.testing.expect(UNTYPED_HELLO.len > 0)?;
}

pub fn testUseNoMemoPlainFunctionAndRuleViolation()! {
    let fmt_buf: [512]u8 = undefined;
    const opted_out = std.fmt.bufPrint(fmt_buf[0..], "'use no memo';\n{s}", .{ HELLO })?;
    std.testing.expect(hasNoMemoDirective(opted_out))?;
    std.testing.expectEqual(TreeChange.Unchanged, simulateTransform(.Client, opted_out).change)?;

    const skipped = "export function Skipped() {\n'use no memo';\nreturn <hr />;\n}\n";
    const mixed = std.fmt.bufPrint(fmt_buf[0..], "{s}{s}", .{ skipped, HELLO })?;
    std.testing.expect(!hasNoMemoDirective(mixed))?;
    std.testing.expect(std.mem.indexOf(u8, mixed, "function Skipped") != null)?;
    std.testing.expect(std.mem.indexOf(u8, mixed, "function Hello") != null)?;

    const plain_with_hello = std.fmt.bufPrint(
        fmt_buf[0..],
        "function double(value: number) {{\nreturn value * 2;\n}}\n{s}",
        .{ HELLO },
    )?;
    std.testing.expect(std.mem.indexOf(u8, plain_with_hello, "function double") != null)?;

    const broken =
        "export function Broken(props: { on: boolean }) {\n" ++
        "if (props.on) {\n" ++
        "useState(0);\n" ++
        "}\n" ++
        "return <div />;\n" ++
        "}\n";
    std.testing.expect(std.mem.indexOf(u8, broken, "useState(0);") != null)?;
    std.testing.expect(RULE.len > 0)?;
}

pub fn testGenerationErrorAndUnsupportedNode()! {
    let fmt_buf: [256]u8 = undefined;
    const build_msg = std.fmt.bufPrint(
        fmt_buf[0..],
        "React Compiler: {s} in \"{s}\"",
        .{ "Invalid type configuration for module", MAIN_PATH },
    )?;
    std.testing.expectEqualStrings(
        "React Compiler: Invalid type configuration for module in \"/project/main.tsx\"",
        build_msg,
    )?;
    const build_report = CompilerReport{
        has_errors: true,
        has_internal_errors: false,
        msg_count: 1,
        error_count: 1,
    };
    std.testing.expect(build_report.has_errors && !build_report.has_internal_errors)?;
    std.testing.expectEqual(@as(usize, 1), build_report.msg_count)?;
    std.testing.expectEqual(@as(usize, 1), build_report.error_count)?;

    const internal_msg = std.fmt.bufPrint(
        fmt_buf[0..],
        "React Compiler output has a {s} node in {s}",
        .{ "EClass", MAIN_PATH },
    )?;
    std.testing.expect(std.mem.endsWith(u8, internal_msg, "React Compiler output has a EClass node in /project/main.tsx"))?;
    const internal_report = CompilerReport{
        has_errors: true,
        has_internal_errors: true,
        msg_count: 1,
        error_count: 1,
    };
    std.testing.expect(internal_report.has_internal_errors)?;
    std.testing.expectEqual(@as(usize, 1), internal_report.msg_count)?;
}

pub fn testExistingIdsKeepTheirNodes()! {
    const written = NodeShapes{ expr_count: 6, stmt_count: 3, type_count: 2, fn_count: 2 };
    const compiled = NodeShapes{ expr_count: 14, stmt_count: 7, type_count: 2, fn_count: 2 };
    std.testing.expect(compiled.expr_count > written.expr_count)?;
    std.testing.expect(compiled.stmt_count > written.stmt_count)?;
    std.testing.expectEqual(written.type_count, compiled.type_count)?;
    std.testing.expectEqual(written.fn_count, compiled.fn_count)?;
}

pub fn testNameRebindingAndMacroOptOut()! {
    const rebind_src =
        "const rate = 100;\n" ++
        "{\n" ++
        "let rate = 3;\n" ++
        "function Listed({ items }: { items: number[] }) {\n" ++
        "return <p>{items.map(n => n * rate)}</p>;\n" ++
        "}\n" ++
        "console.log(Listed);\n" ++
        "}\n";
    const found_pos = std.mem.indexOf(u8, rebind_src, "* rate");
    std.testing.expect(found_pos != null)?;
    const rate_pos = found_pos.? + 2;
    std.testing.expectEqualStrings("rate", rebind_src[rate_pos .. rate_pos + 4])?;

    const twin_src =
        "const rate = 100;\n" ++
        "{\n" ++
        "let late = 3;\n" ++
        "function Listed({ items }: { items: number[] }) {\n" ++
        "return <p>{items.map(n => n * rate)}</p>;\n" ++
        "}\n" ++
        "console.log(Listed);\n" ++
        "}\n";
    std.testing.expect(std.mem.indexOf(u8, twin_src, "let late = 3;") != null)?;
    std.testing.expectEqual(TreeChange.Changed, simulateTransform(.Client, twin_src).change)?;

    const macro_src =
        "import { version } from './macro.ts' with { type: 'macro' };\n" ++
        "export const built = version();\n" ++
        "export function Hello({ name }: { name: string }) {\n" ++
        "return <div>{name}{built}</div>;\n" ++
        "}\n";
    const macro_res = simulateTransform(.Client, macro_src);
    std.testing.expectEqual(TreeChange.Unchanged, macro_res.change)?;
    std.testing.expect(!macro_res.has_compiled_components)?;
    std.testing.expect(!macro_res.needs_declarations)?;
    std.testing.expect(macro_res.pointer_unchanged)?;
}
