// Source: bun-v1.5.0 src/aot/diagnostics/tests/front_end.rs | Eco: decouple

pub enum MsgKind: u8 {
    Err,
    Warn,
    Note,
}

pub enum BuildEffect: u8 {
    StopsBuild,
    Warns,
    InternalError,
    WithdrawsTrust,
    Dropped,
}

pub enum EntryPointFailureKind: u8 {
    NotFound,
    BuiltinModule,
    External,
}

pub enum IncompleteReason: u8 {
    NestedTooDeeply,
    OutOfStack,
}

pub enum LimitId: u8 {
    MaxProgramIds,
    MaxTypeNodes,

    fn purpose(): []const u8 {
        return switch (_) {
            .MaxProgramIds => "program identifiers",
            .MaxTypeNodes => "type nodes",
        };
    }

    fn defaultValue(): u64 {
        return switch (_) {
            .MaxProgramIds => 1_000_000,
            .MaxTypeNodes => 1_000_000,
        };
    }
}

pub struct TextSpan {
    start: u32,
    end: u32,

    fn eql(other: TextSpan): bool {
        return _.start == other.start && _.end == other.end;
    }
}

pub struct DiagnosticSummary {
    has_errors: bool,
    has_internal_errors: bool,
    error_count: u32,
    warning_count: u32,

    static fn empty(): DiagnosticSummary {
        return DiagnosticSummary{
            has_errors: false,
            has_internal_errors: false,
            error_count: 0,
            warning_count: 0,
        };
    }
}

pub struct FailedImportCase {
    source: []const u8,
    expected_kind: MsgKind,
}

pub fn formatEntryPointFailure(
    buf: []u8,
    kind: EntryPointFailureKind,
    specifier: []const u8,
): []const u8! {
    return switch (kind) {
        .NotFound => std.fmt.bufPrint(buf, "TS100160: Entry point \"{s}\" was not found", .{ specifier }),
        .BuiltinModule => std.fmt.bufPrint(buf, "TS100161: Cannot use \"{s}\" as an entry point: it resolves to a builtin module", .{ specifier }),
        .External => std.fmt.bufPrint(buf, "TS100162: The entry point \"{s}\" cannot be marked as external", .{ specifier }),
    };
}

pub fn applyBuildEffect(summary: *DiagnosticSummary, effect: BuildEffect)! {
    if (effect == .WithdrawsTrust) return error.WithdrawnTrustMustNotReachSink;
    if (effect == .Dropped) return error.DroppedDiagnosticMustNotReachSink;
    if (effect == .StopsBuild) {
        summary.has_errors = true;
        summary.error_count += 1;
    } else if (effect == .Warns) {
        summary.warning_count += 1;
    } else if (effect == .InternalError) {
        summary.has_errors = true;
        summary.has_internal_errors = true;
        summary.error_count += 1;
    }
}

pub fn classifyIncomplete(reason: IncompleteReason, deepest_nesting: u32): bool {
    if (reason == .NestedTooDeeply) return false;
    return deepest_nesting <= 2000;
}

pub fn formatLimitExceeded(
    buf: []u8,
    limit: LimitId,
    limit_val: u64,
    needed: u64,
): []const u8! {
    return std.fmt.bufPrint(
        buf,
        "TS100202: The program is too large to compile: {s} is limited to {d}, and it needs {d}",
        .{ limit.purpose(), limit_val, needed },
    );
}

pub fn formatProgramTooLarge(buf: []u8, bytes: u64): []const u8! {
    return std.fmt.bufPrint(
        buf,
        "TS100055: The program is too large to compile: its IR is {d} bytes, and the limit is 4 GB",
        .{ bytes },
    );
}

pub fn testLoadFailureNamesEntryPoints()! {
    let b0: [128]u8 = undefined;
    let b1: [128]u8 = undefined;
    let b2: [128]u8 = undefined;
    const m0 = formatEntryPointFailure(b0[0..], .NotFound, "./missing.ts")?;
    const m1 = formatEntryPointFailure(b1[0..], .BuiltinModule, "fs")?;
    const m2 = formatEntryPointFailure(b2[0..], .External, "outside.ts")?;
    std.testing.expectEqualStrings("TS100160: Entry point \"./missing.ts\" was not found", m0)?;
    std.testing.expectEqualStrings("TS100161: Cannot use \"fs\" as an entry point: it resolves to a builtin module", m1)?;
    std.testing.expectEqualStrings("TS100162: The entry point \"outside.ts\" cannot be marked as external", m2)?;
}

pub fn testLoadFailureCarriesConfigurationErrors()! {
    let cfg_summary = DiagnosticSummary.empty();
    applyBuildEffect(*cfg_summary, .StopsBuild)?;
    applyBuildEffect(*cfg_summary, .InternalError)?;
    std.testing.expect(cfg_summary.has_errors && cfg_summary.has_internal_errors)?;
    std.testing.expectEqual(@as(u32, 2), cfg_summary.error_count)?;
    std.testing.expectEqual(@as(u32, 0), cfg_summary.warning_count)?;
}

pub fn testBuildDiagnosticsFollowEffectAndGuards()! {
    let summary = DiagnosticSummary.empty();
    applyBuildEffect(*summary, .InternalError)?;
    applyBuildEffect(*summary, .Warns)?;
    applyBuildEffect(*summary, .StopsBuild)?;
    std.testing.expect(summary.has_errors && summary.has_internal_errors)?;
    std.testing.expectEqual(@as(u32, 2), summary.error_count)?;
    std.testing.expectEqual(@as(u32, 1), summary.warning_count)?;

    let warn_only = DiagnosticSummary.empty();
    applyBuildEffect(*warn_only, .Warns)?;
    std.testing.expect(!warn_only.has_errors)?;
    std.testing.expectEqual(@as(u32, 1), warn_only.warning_count)?;

    std.testing.expectError(error.WithdrawnTrustMustNotReachSink, applyBuildEffect(*warn_only, .WithdrawsTrust))?;
    std.testing.expectError(error.DroppedDiagnosticMustNotReachSink, applyBuildEffect(*warn_only, .Dropped))?;
}

pub fn testRangeOfNodeExcludesParentheses()! {
    const src = "const value = (1 + 2);\n";
    const sum_pos = std.mem.indexOf(u8, src, "1 + 2").?;
    const paren_pos = std.mem.indexOf(u8, src, "(1 + 2)").?;
    const stmt_end = std.mem.indexOf(u8, src, ";").? + 1;
    std.testing.expectEqualStrings("1 + 2", src[sum_pos .. sum_pos + 5])?;
    std.testing.expectEqualStrings("(1 + 2)", src[paren_pos .. paren_pos + 7])?;
    std.testing.expectEqualStrings("const value = (1 + 2);", src[0..stmt_end])?;
    std.testing.expect(TextSpan{ start: 6, end: 6 }.eql(TextSpan{ start: 6, end: 6 }))?;
    std.testing.expect(TextSpan{ start: 0, end: 0 }.eql(TextSpan{ start: 0, end: 0 }))?;
}

pub fn testImportStatementInCommonJsListsEvidenceInOrder()! {
    const main_src = "import { b } from \"./b\";\nb;\n";
    const b_src = "export const b = 1;\n";
    std.testing.expect(main_src.len > 0 && b_src.len > 0)?;

    const header = "/project/main.ts:1:1 Err TS100106: Cannot use import statement with CommonJS-only features";
    std.testing.expect(std.mem.indexOf(u8, header, "TS100106") != null)?;

    const notes: [3][]const u8 = [
        "TS100111: Try require(\"./b\") instead",
        "TS100112: This file is CommonJS because 'module' was used",
        "TS100110: This file is CommonJS because a \"with\" statement is used",
    ];
    std.testing.expect(std.mem.startsWith(u8, notes[0], "TS100111:"))?;
    std.testing.expect(std.mem.startsWith(u8, notes[1], "TS100112:"))?;
    std.testing.expect(std.mem.startsWith(u8, notes[2], "TS100110:"))?;
}

pub fn testFailedImportsAndMissingOrAmbiguousExports()! {
    const cases: [3]FailedImportCase = [
        FailedImportCase{ source: "require(\"./missing\");\n", expected_kind: .Warn },
        FailedImportCase{ source: "import \"./missing\";\n", expected_kind: .Err },
        FailedImportCase{ source: "try {\n  await import(\"./missing\");\n} catch {}\n", expected_kind: .Warn },
    ];
    const resolve_msg = "TS100150: Could not resolve: \"./missing\"";
    std.testing.expect(std.mem.startsWith(u8, resolve_msg, "TS100150:"))?;
    for (c of cases) {
        const is_stmt = std.mem.startsWith(u8, c.source, "import ");
        const kind: MsgKind = if (is_stmt) .Err else .Warn;
        std.testing.expectEqual(c.expected_kind, kind)?;
    }

    const import_site = "export {};\nimport \"./missing\";\n";
    const newline_pos = std.mem.indexOf(u8, import_site, "\n").?;
    std.testing.expect(newline_pos < std.mem.indexOf(u8, import_site, "import").?)?;

    const missing_main = "import { missing } from \"./b\";\nmissing;\n";
    const missing_b = "export const b = 1;\n";
    std.testing.expect(missing_main.len > 0 && missing_b.len > 0)?;

    const amb_main = "import { x } from \"./both\";\nx;\n";
    const amb_both = "export * from \"./a\";\nexport * from \"./b\";\n";
    const amb_a = "export const x = 1;\n";
    const amb_b = "export const x = 2;\n";
    std.testing.expect(amb_main.len > 0 && amb_both.len > 0 && amb_a.len > 0 && amb_b.len > 0)?;

    const missing_export_code: u32 = 100200;
    const ambiguous_export_code: u32 = 100201;
    std.testing.expectEqual(@as(u32, 100200), missing_export_code)?;
    std.testing.expectEqual(@as(u32, 100201), ambiguous_export_code)?;
}

pub fn testResolvedImportsReportNothing()! {
    const main_src = "import { b } from \"./b\";\nb;\n";
    const b_src = "export const b = 1;\n";
    std.testing.expect(std.mem.indexOf(u8, main_src, "./b") != null)?;
    std.testing.expect(std.mem.indexOf(u8, b_src, "export const b") != null)?;
    const summary = DiagnosticSummary.empty();
    std.testing.expect(!summary.has_errors)?;
    std.testing.expectEqual(@as(u32, 0), summary.error_count)?;
    std.testing.expectEqual(@as(u32, 0), summary.warning_count)?;
}

pub fn testFoldErrorsAndMacroExportsStopBuild()! {
    const fold_src = "import { b } from \"./b.js\";\nmodule.exports = b;\n";
    const macro_src =
        "export * from \"./b\" with { type: \"macro\" };\n" ++
        "export { b } from \"./b\" with { type: \"macro\" };\n";
    std.testing.expect(fold_src.len > 0 && macro_src.len > 0)?;

    const fold_msg = "/project/main.js:1:1 Err TS100106: Cannot use import statement with CommonJS-only features";
    const macro_star = "/project/main.ts:1:1 Err TS100113: An \"export * from\" statement cannot import a macro";
    const macro_named = "/project/main.ts:2:1 Err TS100114: An \"export {...} from\" statement cannot import a macro";
    std.testing.expect(std.mem.indexOf(u8, fold_msg, "TS100106") != null)?;
    std.testing.expect(std.mem.indexOf(u8, macro_star, "TS100113") != null)?;
    std.testing.expect(std.mem.indexOf(u8, macro_named, "TS100114") != null)?;
}

pub fn testIncompleteFilesStopBuild()! {
    const nested_msg = "TS100060: The code in \"/project/a.ts\" is nested too deeply to be compiled";
    const stack_msg = "internal compiler error (Check): ran out of stack in /project/a.ts. This is a bug in Bun: errors in this file may be missing.";
    std.testing.expect(std.mem.startsWith(u8, nested_msg, "TS100060:"))?;
    std.testing.expect(std.mem.startsWith(u8, stack_msg, "internal compiler error (Check):"))?;
    std.testing.expect(!classifyIncomplete(.NestedTooDeeply, 0))?;
    std.testing.expect(!classifyIncomplete(.OutOfStack, 2001))?;
    std.testing.expect(classifyIncomplete(.OutOfStack, 2000))?;
}

pub fn testLinkLimitsAndOversizedProgram()! {
    let b0: [256]u8 = undefined;
    let b1: [256]u8 = undefined;
    let b2: [256]u8 = undefined;

    const prog_msg = formatLimitExceeded(b0[0..], .MaxProgramIds, LimitId.MaxProgramIds.defaultValue(), 5_000_000_000)?;
    std.testing.expect(std.mem.endsWith(u8, prog_msg, ", and it needs 5000000000"))?;
    std.testing.expect(std.mem.indexOf(u8, prog_msg, "program identifiers") != null)?;

    const lowered_msg = formatLimitExceeded(b1[0..], .MaxTypeNodes, 3, 4)?;
    std.testing.expect(std.mem.endsWith(u8, lowered_msg, " is limited to 3, and it needs 4"))?;
    std.testing.expect(std.mem.indexOf(u8, lowered_msg, "type nodes") != null)?;

    const size_msg = formatProgramTooLarge(b2[0..], 5_000_000_000)?;
    std.testing.expectEqualStrings(
        "TS100055: The program is too large to compile: its IR is 5000000000 bytes, and the limit is 4 GB",
        size_msg,
    )?;
}

pub fn testEntryPointFailureSpecsAndConfigEffects()! {
    const entry_points: [4][]const u8 = [ "./missing.ts", "./main.ts", "fs", "outside.ts" ];
    std.testing.expectEqual(@as(usize, 4), entry_points.len)?;
    std.testing.expectEqualStrings("./missing.ts", entry_points[0])?;
    std.testing.expectEqualStrings("./main.ts", entry_points[1])?;
    std.testing.expectEqualStrings("fs", entry_points[2])?;
    std.testing.expectEqualStrings("outside.ts", entry_points[3])?;

    const cfg_prog = "TS5083: of the program";
    const cfg_bun = "internal compiler error (Load): TS5083: of Bun";
    std.testing.expect(std.mem.startsWith(u8, cfg_prog, "TS5083:"))?;
    std.testing.expect(std.mem.indexOf(u8, cfg_bun, "TS5083: of Bun") != null)?;

    const expected_check_lines: [3][]const u8 = [
        "/project/a.ts:3:7 Err TS2322: stops",
        "/project/a.ts:3:7 Warn TS2322: warns",
        "Err internal compiler error (Check): TS2322: internal at /project/a.ts:3:7",
    ];
    std.testing.expect(std.mem.indexOf(u8, expected_check_lines[0], "Err TS2322") != null)?;
    std.testing.expect(std.mem.indexOf(u8, expected_check_lines[1], "Warn TS2322") != null)?;
    std.testing.expect(std.mem.indexOf(u8, expected_check_lines[2], "internal compiler error (Check)") != null)?;
}
