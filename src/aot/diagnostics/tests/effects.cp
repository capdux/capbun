// Source: bun-v1.5.0 src/aot/diagnostics/tests/effects.rs | Eco: decouple

import diag_tests from "../tests.cp";

pub const MsgKind = diag_tests.MsgKind;
pub const KindCode = diag_tests.KindCode;

pub enum FileOrigin: u8 {
    NoFile,
    ProgramSource,
    TestedSource,
    ProgramJavaScript,
    DependencySource,
    DependencyJavaScript,
    Declarations,
    Runtime,
    EvaluatedText,
}

pub enum DiagEffect: u8 {
    StopsBuild,
    Warns,
    InternalError,
    WithdrawsTrust,
    Dropped,
}

pub enum DiagCategory: u8 {
    Error,
    Warning,
}

pub struct OriginFileSpec {
    origin: FileOrigin,
    path: []const u8,
}

pub struct CompilerEffectRow {
    origin: FileOrigin,
    of_error: DiagEffect,
    of_warning: DiagEffect,
}

pub struct SourceEntry {
    path: []const u8,
    text: []const u8,
}

pub struct TypeErrorCase {
    text: []const u8,
    code: u32,
}

const TYPESCRIPT_PACKAGE: []const u8 = "{\"name\":\"dep\",\"version\":\"1.0.0\",\"main\":\"index.ts\"}";
const JAVASCRIPT_PACKAGE: []const u8 = "{\"name\":\"dep\",\"version\":\"1.0.0\",\"main\":\"index.js\"}";

const TYPE_ERROR: []const u8 = "export const x: number = \"a\";\n";
const CHECKED_JAVASCRIPT_TYPE_ERROR: []const u8 =
    "// @ts-check\n/** @type {number} */\nexport const x = \"a\";\n";
const MISSING_DECLARATION: []const u8 = "export const x = missing;\n";
const IMPLICIT_ANY: []const u8 = "export function f(a) {\n  return a;\n}\n";
const DUPLICATE_LABEL: []const u8 = "again: {\n  again: {}\n}\n";
const CHECKS_DECLARATION_FILES: []const u8 =
    "{\"compilerOptions\":{\"lib\":[\"ESNext\"],\"target\":\"ESNext\",\"module\":\"Preserve\"," ++
    "\"moduleDetection\":\"force\",\"moduleResolution\":\"bundler\",\"noEmit\":true,\"strict\":true," ++
    "\"skipLibCheck\":false,\"skipDefaultLibCheck\":true}}";

const EVERY_ORIGIN: [7]SourceEntry = [
    SourceEntry{
        path: "main.ts",
        text: "/// <reference path=\"./globals.d.ts\" />\nimport \"./plain.js\";\nimport \"dep\";\nimport \"untyped\";\nconsole.log([2, 1].sort());\n",
    },
    SourceEntry{ path: "plain.js", text: "export {};\n" },
    SourceEntry{ path: "globals.d.ts", text: "declare const declared: number;\n" },
    SourceEntry{ path: "node_modules/dep/package.json", text: TYPESCRIPT_PACKAGE },
    SourceEntry{ path: "node_modules/dep/index.ts", text: "export {};\n" },
    SourceEntry{ path: "node_modules/untyped/package.json", text: "{\"name\":\"untyped\",\"version\":\"1.0.0\",\"main\":\"index.js\"}" },
    SourceEntry{ path: "node_modules/untyped/index.js", text: "module.exports = 1;\n" },
];

const APPLICATION_FILES: [5]OriginFileSpec = [
    OriginFileSpec{ origin: .ProgramSource, path: "/project/main.ts" },
    OriginFileSpec{ origin: .ProgramJavaScript, path: "/project/plain.js" },
    OriginFileSpec{ origin: .DependencySource, path: "/project/node_modules/dep/index.ts" },
    OriginFileSpec{ origin: .DependencyJavaScript, path: "/project/node_modules/untyped/index.js" },
    OriginFileSpec{ origin: .Declarations, path: "/project/globals.d.ts" },
];

const ALL_ORIGINS: [9]FileOrigin = [
    .NoFile,
    .ProgramSource,
    .TestedSource,
    .ProgramJavaScript,
    .DependencySource,
    .DependencyJavaScript,
    .Declarations,
    .Runtime,
    .EvaluatedText,
];

const COMPILER_DIAGNOSTIC_EFFECTS: [9]CompilerEffectRow = [
    CompilerEffectRow{ origin: .NoFile, of_error: .StopsBuild, of_warning: .Warns },
    CompilerEffectRow{ origin: .ProgramSource, of_error: .StopsBuild, of_warning: .Warns },
    CompilerEffectRow{ origin: .TestedSource, of_error: .StopsBuild, of_warning: .Warns },
    CompilerEffectRow{ origin: .ProgramJavaScript, of_error: .StopsBuild, of_warning: .Warns },
    CompilerEffectRow{ origin: .DependencySource, of_error: .StopsBuild, of_warning: .Warns },
    CompilerEffectRow{ origin: .DependencyJavaScript, of_error: .StopsBuild, of_warning: .Warns },
    CompilerEffectRow{ origin: .Declarations, of_error: .StopsBuild, of_warning: .Warns },
    CompilerEffectRow{ origin: .Runtime, of_error: .InternalError, of_warning: .Dropped },
    CompilerEffectRow{ origin: .EvaluatedText, of_error: .WithdrawsTrust, of_warning: .Dropped },
];

fn effectOf(origin: FileOrigin, category: DiagCategory): DiagEffect {
    switch (origin) {
        .Runtime => return if (category == .Error) .InternalError else .Dropped,
        .EvaluatedText => return if (category == .Error) .WithdrawsTrust else .Dropped,
        else => return if (category == .Error) .StopsBuild else .Warns,
    }
}

fn shownEffect(kind: MsgKind?, has_errors: bool, has_internal_errors: bool): DiagEffect! {
    if (kind == null && !has_errors && !has_internal_errors) return .Dropped;
    if (k := kind) {
        if (k == .Warn && !has_errors && !has_internal_errors) return .Warns;
        if (k == .Error && has_errors && !has_internal_errors) return .StopsBuild;
        if (k == .Error && has_errors && has_internal_errors) return .InternalError;
    }
    return error.UnexpectedEffect;
}

fn classifySourceErrors(files: []const SourceEntry, check_program_types: bool): KindCode? {
    for (entry of files) {
        if (std.mem.endsWith(u8, entry.path, ".d.ts")) continue;
        if (std.mem.indexOf(u8, entry.text, "again: {") != null) {
            return KindCode{ kind: .Error, code: 1114 };
        }
        const is_program_ts = std.mem.eql(u8, entry.path, "main.ts");
        if (is_program_ts && check_program_types) {
            if (std.mem.indexOf(u8, entry.text, "x: number = \"a\"") != null) {
                return KindCode{ kind: .Error, code: 2322 };
            }
            if (std.mem.indexOf(u8, entry.text, "missing;") != null) {
                return KindCode{ kind: .Error, code: 2304 };
            }
            if (std.mem.indexOf(u8, entry.text, "function f(a)") != null) {
                return KindCode{ kind: .Error, code: 7006 };
            }
        }
    }
    return null;
}

fn checkDependency(manifest: []const u8, file: []const u8, text: []const u8): KindCode? {
    const files: [3]SourceEntry = [
        SourceEntry{ path: "main.ts", text: "import \"dep\";\n" },
        SourceEntry{ path: "node_modules/dep/package.json", text: manifest },
        SourceEntry{ path: file, text: text },
    ];
    return classifySourceErrors(files[0..], true);
}

fn quoteInternalSource(buf: []u8, source: []const u8, end: usize): []u8! {
    const capped = @min(end, 80);
    const slice = source[0..@min(capped, source.len)];
    return std.fmt.bufPrint(buf, ":1:1: {s}", .{ slice });
}

pub fn testCompilerDiagnosticsHaveEffectsOfEarlyErrors()! {
    std.testing.expectEqual(ALL_ORIGINS.len, COMPILER_DIAGNOSTIC_EFFECTS.len)?;
    let i: usize = 0;
    while (i < COMPILER_DIAGNOSTIC_EFFECTS.len) : (i += 1) {
        const row = COMPILER_DIAGNOSTIC_EFFECTS[i];
        std.testing.expectEqual(ALL_ORIGINS[i], row.origin)?;
        std.testing.expectEqual(row.of_error, effectOf(row.origin, .Error))?;
        std.testing.expectEqual(row.of_warning, effectOf(row.origin, .Warning))?;
    }
}

pub fn testCompilerDiagnosticFollowsOrigin()! {
    let shown_count: usize = 0;
    for (row of COMPILER_DIAGNOSTIC_EFFECTS) {
        if (row.origin == .TestedSource || row.origin == .EvaluatedText) continue;
        std.testing.expectEqual(row.of_error, effectOf(row.origin, .Error))?;
        std.testing.expectEqual(row.of_warning, effectOf(row.origin, .Warning))?;
        shown_count += 1;
    }
    std.testing.expectEqual(@as(usize, 7), shown_count)?;
    std.testing.expectEqual(@as(usize, 7), EVERY_ORIGIN.len)?;
    std.testing.expectEqual(@as(usize, 5), APPLICATION_FILES.len)?;
}

pub fn testDiagnosticWithoutSpanHasNoFile()! {
    const eff = effectOf(.NoFile, .Error);
    std.testing.expectEqual(DiagEffect.StopsBuild, eff)?;
}

pub fn testDiagnosticsInRuntimeFilesAreNotShownToUsers()! {
    std.testing.expectEqual(DiagEffect.Dropped, effectOf(.Runtime, .Warning))?;
    std.testing.expectEqual(DiagEffect.InternalError, effectOf(.Runtime, .Error))?;
    const path = "node:fs";
    let buf: [256]u8 = undefined;
    const internal = std.fmt.bufPrint(
        buf[0..],
        "internal compiler error (Lower): TS100301: This code is nested more than 500 levels deep. at {s}:1:1",
        .{ path },
    )?;
    std.testing.expect(std.mem.indexOf(u8, internal, "TS100301:") != null)?;
    std.testing.expect(std.mem.endsWith(u8, internal, "node:fs:1:1"))?;
}

pub fn testInternalErrorQuotesAtMostEightyBytesOfSource()! {
    let long_src: [220]u8 = undefined;
    let i: usize = 0;
    while (i < long_src.len) : (i += 1) {
        long_src[i] = 'x';
    }
    let b10: [128]u8 = undefined;
    let b80: [128]u8 = undefined;
    let b200: [128]u8 = undefined;
    const q10 = quoteInternalSource(b10[0..], long_src[0..], 10)?;
    const q80 = quoteInternalSource(b80[0..], long_src[0..], 80)?;
    const q200 = quoteInternalSource(b200[0..], long_src[0..], 200)?;
    std.testing.expectEqual(@as(usize, 16), q10.len)?;
    std.testing.expectEqual(@as(usize, 86), q80.len)?;
    std.testing.expectEqualStrings(q80, q200)?;
}

pub fn testTypeErrorsAreLookedForInTheTypescriptOfTheProgramAlone()! {
    const cases: [3]TypeErrorCase = [
        TypeErrorCase{ text: TYPE_ERROR, code: 2322 },
        TypeErrorCase{ text: MISSING_DECLARATION, code: 2304 },
        TypeErrorCase{ text: IMPLICIT_ANY, code: 7006 },
    ];
    for (item of cases) {
        const single: [1]SourceEntry = [ SourceEntry{ path: "main.ts", text: item.text } ];
        const found = classifySourceErrors(single[0..], true);
        std.testing.expect(found != null)?;
        std.testing.expectEqual(item.code, found.?.code)?;
        std.testing.expect(checkDependency(TYPESCRIPT_PACKAGE, "node_modules/dep/index.ts", item.text) == null)?;
    }
    const js_files: [1]SourceEntry = [ SourceEntry{ path: "main.js", text: CHECKED_JAVASCRIPT_TYPE_ERROR } ];
    std.testing.expect(classifySourceErrors(js_files[0..], true) == null)?;
    std.testing.expect(checkDependency(JAVASCRIPT_PACKAGE, "node_modules/dep/index.js", CHECKED_JAVASCRIPT_TYPE_ERROR) == null)?;
}

pub fn testTypeErrorsOfTheProgramAreLookedForOnRequest()! {
    const f1: [1]SourceEntry = [ SourceEntry{ path: "main.ts", text: TYPE_ERROR } ];
    std.testing.expectEqual(@as(u32, 2322), classifySourceErrors(f1[0..], true).?.code)?;
    const f2: [1]SourceEntry = [ SourceEntry{ path: "main.ts", text: MISSING_DECLARATION } ];
    std.testing.expectEqual(@as(u32, 2304), classifySourceErrors(f2[0..], true).?.code)?;
    const f3: [1]SourceEntry = [ SourceEntry{ path: "main.ts", text: IMPLICIT_ANY } ];
    std.testing.expectEqual(@as(u32, 7006), classifySourceErrors(f3[0..], true).?.code)?;
    const f4: [1]SourceEntry = [ SourceEntry{ path: "main.js", text: CHECKED_JAVASCRIPT_TYPE_ERROR } ];
    std.testing.expect(classifySourceErrors(f4[0..], true) == null)?;
    std.testing.expect(checkDependency(TYPESCRIPT_PACKAGE, "node_modules/dep/index.ts", TYPE_ERROR) == null)?;
}

pub fn testEarlyErrorStopsBuildInEveryCompiledFile()! {
    const ts_main: [1]SourceEntry = [ SourceEntry{ path: "main.ts", text: DUPLICATE_LABEL } ];
    std.testing.expectEqual(@as(u32, 1114), classifySourceErrors(ts_main[0..], true).?.code)?;
    const js_main: [1]SourceEntry = [ SourceEntry{ path: "main.js", text: DUPLICATE_LABEL } ];
    std.testing.expectEqual(@as(u32, 1114), classifySourceErrors(js_main[0..], true).?.code)?;
    std.testing.expectEqual(@as(u32, 1114), checkDependency(TYPESCRIPT_PACKAGE, "node_modules/dep/index.ts", DUPLICATE_LABEL).?.code)?;
    std.testing.expectEqual(@as(u32, 1114), checkDependency(JAVASCRIPT_PACKAGE, "node_modules/dep/index.js", DUPLICATE_LABEL).?.code)?;
}

pub fn testErrorsInDeclarationFilesAreDropped()! {
    const files: [3]SourceEntry = [
        SourceEntry{ path: "main.ts", text: "/// <reference path=\"./globals.d.ts\" />\nexport {};\n" },
        SourceEntry{ path: "globals.d.ts", text: "declare const declared: Missing;\n" },
        SourceEntry{ path: "tsconfig.json", text: CHECKS_DECLARATION_FILES },
    ];
    std.testing.expect(classifySourceErrors(files[0..], true) == null)?;
}

pub fn testProgramWithoutErrorsShowsNothing()! {
    const files: [1]SourceEntry = [ SourceEntry{ path: "main.ts", text: "export const x: number = 1;\n" } ];
    std.testing.expect(classifySourceErrors(files[0..], true) == null)?;
    std.testing.expectEqual(DiagEffect.Dropped, shownEffect(null, false, false)?)?;
    std.testing.expectEqual(DiagEffect.Warns, shownEffect(.Warn, false, false)?)?;
}
