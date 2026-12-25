// Source: bun-v1.5.0 src/aot/diagnostics/tests/engine_records.rs | Eco: decouple

pub const ABSENT_WORD: u32 = 0xFFFF_FFFF;
pub const PROGRAM: u32 = 0;
pub const DEPENDENCY: u32 = 1;
pub const RUNTIME: u32 = 2;

pub enum DiagnosticSeverity: u8 { Error, Warning }
pub enum MsgKind: u8 { Err, Warn }
pub enum ModuleOrigin: u8 { Program, Dependency, Runtime }

pub enum UserDiagnosticKind: u8 {
    InvalidRegExpLiteral,
    RegExpWithoutCode,
    RegExpPatternNotConstant,

    fn severity(): DiagnosticSeverity {
        if (_ == .InvalidRegExpLiteral) return .Error;
        return .Warning;
    }

    fn code(): u32 {
        if (_ == .InvalidRegExpLiteral) return 100101;
        if (_ == .RegExpWithoutCode) return 100102;
        return 100103;
    }

    fn stageName(): []const u8 {
        if (_ == .InvalidRegExpLiteral) return "lower";
        return "engine";
    }

    fn message(): []const u8 {
        if (_ == .InvalidRegExpLiteral) return "invalid regular expression literal";
        if (_ == .RegExpWithoutCode) return "regular expression compiled without code";
        return "regular expression pattern is not constant";
    }
}

pub enum InternalErrorKind: u8 {
    UseNotDominated,

    fn name(): []const u8 { return "UseNotDominated"; }
    fn message(): []const u8 { return "value use is not dominated by definition"; }
}

pub enum Code: u8 {
    WorkerFileNotCompiled,
    WorkerStartedFromUnknownValue,
    UnsupportedOption,

    fn number(): u32 {
        if (_ == .WorkerFileNotCompiled) return 100041;
        if (_ == .WorkerStartedFromUnknownValue) return 100042;
        return 100050;
    }

    fn isError(): bool { return _ == .UnsupportedOption; }
}

pub struct SourceLocation { module: u32, position: u32 }
pub const NO_LOCATION: SourceLocation = SourceLocation{ module: ABSENT_WORD, position: 0 };
pub struct Witness { function: u32, value: u32, location: SourceLocation }
pub struct ModuleSource { path: []const u8, text: []const u8, origin: ModuleOrigin, package_name: ([]const u8)? }
pub struct ResolvedLine { line: u32, col: u32, line_text: []const u8 }
pub struct UserDiagnosticRecord { kind: UserDiagnosticKind, location: SourceLocation }
pub struct InternalErrorRecord { kind: InternalErrorKind, location: SourceLocation }

pub struct LogMsg {
    kind: MsgKind,
    text_buf: [256]u8,
    text_len: usize,
    path: ([]const u8)?,
    line: u32,
    col: u32,
    line_text: ([]const u8)?,
    is_internal: bool,

    fn text(): []const u8 {
        return _.text_buf[0.._.text_len];
    }
}

fn makeLogMsg(kind: MsgKind, txt: []const u8, path: ([]const u8)?, line: u32, col: u32, line_text: ([]const u8)?, is_internal: bool): LogMsg {
    let msg = LogMsg{
        kind: kind,
        text_buf: undefined,
        text_len: @min(txt.len, 256),
        path: path,
        line: line,
        col: col,
        line_text: line_text,
        is_internal: is_internal,
    };
    let i: usize = 0;
    while (i < msg.text_len) : (i += 1) {
        msg.text_buf[i] = txt[i];
    }
    return msg;
}

fn resolveLine(text: []const u8, position: u32): ResolvedLine {
    let line: u32 = 1;
    let line_start: usize = 0;
    const pos = @min(@as(usize, position), text.len);
    let i: usize = 0;
    while (i < pos) : (i += 1) {
        if (text[i] == '\n') {
            line += 1;
            line_start = i + 1;
        }
    }
    let line_end = line_start;
    while (line_end < text.len && text[line_end] != '\n') : (line_end += 1) {}
    return ResolvedLine{
        line: line,
        col: @as(u32, @intCast(pos - line_start + 1)),
        line_text: text[line_start..line_end],
    };
}

pub struct Diagnostics {
    msgs: std.array_list.Managed(LogMsg),
    errors: usize,
    warnings: usize,
    internal_errors: usize,

    static fn init(allocator: std.mem.Allocator): Diagnostics {
        return Diagnostics{
            msgs: std.array_list.Managed(LogMsg).init(allocator),
            errors: 0,
            warnings: 0,
            internal_errors: 0,
        };
    }

    ~init() {
        _.msgs.deinit();
    }

    fn hasErrors(): bool { return _.errors > 0 || _.internal_errors > 0; }
    fn hasInternalErrors(): bool { return _.internal_errors > 0; }

    fn containsDuplicate(kind: MsgKind, text: []const u8, path: ([]const u8)?, line: u32, col: u32): bool {
        for (existing of _.msgs.items) {
            if (existing.kind != kind || existing.line != line || existing.col != col) continue;
            if (!std.mem.eql(u8, existing.text(), text)) continue;
            if (ep := existing.path) {
                if (p := path) {
                    if (std.mem.eql(u8, ep, p)) return true;
                }
            } else if (path == null) {
                return true;
            }
        }
        return false;
    }

    fn addUserDiagnostic(*_, record: UserDiagnosticRecord, engine_text: []const u8, sources: []const (ModuleSource?))! {
        const body = if (engine_text.len > 0) engine_text else record.kind.message();
        const has_loc = record.location.module != ABSENT_WORD;
        const src_opt: ModuleSource? = if (has_loc && record.location.module < sources.len) sources[record.location.module] else null;
        const is_runtime = if (has_loc) (if (src := src_opt) src.origin == .Runtime else true) else false;

        let buf: [256]u8 = undefined;
        if (is_runtime) {
            if (record.kind.severity() == .Warning) return;
            const stage = record.kind.stageName();
            const txt = if (src := src_opt)
                std.fmt.bufPrint(buf[0..], "internal compiler error ({s}): {s} at {s}", .{ stage, body, src.path })?
            else
                std.fmt.bufPrint(buf[0..], "internal compiler error ({s}): {s}", .{ stage, body })?;
            _.msgs.append(makeLogMsg(.Err, txt, null, 0, 0, null, true))?;
            _.internal_errors += 1;
            return;
        }

        const msg_kind: MsgKind = if (record.kind.severity() == .Error) .Err else .Warn;
        const formatted = std.fmt.bufPrint(buf[0..], "TS{d}: {s}", .{ record.kind.code(), body })?;
        if (src := src_opt) {
            const loc = resolveLine(src.text, record.location.position);
            if (_.containsDuplicate(msg_kind, formatted, src.path, loc.line, loc.col)) return;
            _.msgs.append(makeLogMsg(msg_kind, formatted, src.path, loc.line, loc.col, loc.line_text, false))?;
        } else {
            if (_.containsDuplicate(msg_kind, formatted, null, 0, 0)) return;
            _.msgs.append(makeLogMsg(msg_kind, formatted, null, 0, 0, null, false))?;
        }
        if (msg_kind == .Err) _.errors += 1 else _.warnings += 1;
    }

    fn addAtWitness(*_, code: Code, arg: []const u8, wit: Witness, sources: []const (ModuleSource?))! {
        let buf: [256]u8 = undefined;
        const sentence = formatSentence(buf[0..], code, arg)?;
        const msg_kind: MsgKind = if (code.isError()) .Err else .Warn;
        const has_loc = wit.location.module != ABSENT_WORD && wit.location.module < sources.len;
        if (has_loc) {
            if (src := sources[wit.location.module]) {
                const loc = resolveLine(src.text, wit.location.position);
                _.msgs.append(makeLogMsg(msg_kind, sentence, src.path, loc.line, loc.col, loc.line_text, false))?;
                if (msg_kind == .Err) _.errors += 1 else _.warnings += 1;
                return;
            }
        }
        _.msgs.append(makeLogMsg(msg_kind, sentence, null, 0, 0, null, false))?;
        if (msg_kind == .Err) _.errors += 1 else _.warnings += 1;
    }

    fn addWorkerStartWithoutName(*_, wit: Witness, arg: []const u8, sources: []const (ModuleSource?))! {
        if (wit.location.module == ABSENT_WORD) return;
        _.addAtWitness(.WorkerStartedFromUnknownValue, arg, wit, sources)?;
    }
}

fn defaultSources(): [3](ModuleSource?) {
    return [
        ModuleSource{ path: "/p/a.ts", text: "first;\nsecond;\n", origin: .Program, package_name: null },
        ModuleSource{ path: "/p/node_modules/b/b.js", text: "dependency;\n", origin: .Dependency, package_name: "b" },
        ModuleSource{ path: "node:http", text: "runtime;\n", origin: .Runtime, package_name: null },
    ];
}

fn packageWithSlowCode(record: UserDiagnosticRecord, sources: []const (ModuleSource?)): ([]const u8)? {
    if (record.kind != .RegExpPatternNotConstant) return null;
    if (record.location.module == ABSENT_WORD || record.location.module >= sources.len) return null;
    if (src := sources[record.location.module]) {
        if (src.origin == .Dependency) return src.package_name;
    }
    return null;
}

fn formatInternalError(buf: []u8, record: InternalErrorRecord, engine_text: []const u8, sources: []const (ModuleSource?)): []const u8! {
    const body = if (engine_text.len > 0) engine_text else record.kind.message();
    if (record.location.module != ABSENT_WORD && record.location.module < sources.len) {
        if (src := sources[record.location.module]) {
            const loc = resolveLine(src.text, record.location.position);
            return std.fmt.bufPrint(buf, "{s}: {s} at {s}:{d}:{d}", .{ record.kind.name(), body, src.path, loc.line, loc.col });
        }
    }
    return std.fmt.bufPrint(buf, "{s}: {s}", .{ record.kind.name(), body });
}

fn formatSentence(buf: []u8, code: Code, arg: []const u8): []const u8! {
    if (code == .WorkerFileNotCompiled) {
        return std.fmt.bufPrint(buf, "TS{d}: worker file {s} was not compiled", .{ code.number(), arg });
    }
    if (code == .WorkerStartedFromUnknownValue) {
        return std.fmt.bufPrint(buf, "TS{d}: worker started from unknown value", .{ code.number() });
    }
    return std.fmt.bufPrint(buf, "TS{d}: --aot does not support {s}", .{ code.number(), arg });
}

fn describeMsg(buf: []u8, msg: LogMsg): []const u8! {
    const tag: []const u8 = if (msg.kind == .Err) "Err" else "Warn";
    if (p := msg.path) {
        return std.fmt.bufPrint(buf, "{s}:{d}:{d} {s} {s}", .{ p, msg.line, msg.col, tag, msg.text() });
    }
    return std.fmt.bufPrint(buf, "{s} {s}", .{ tag, msg.text() });
}

pub fn testChosenKindsHaveExpectedSeverity()! {
    std.testing.expectEqual(DiagnosticSeverity.Error, UserDiagnosticKind.InvalidRegExpLiteral.severity())?;
    std.testing.expectEqual(DiagnosticSeverity.Warning, UserDiagnosticKind.RegExpWithoutCode.severity())?;
}

pub fn testEngineWarningPrintsNumberAndCompiledLine()! {
    const sources = defaultSources();
    let diag = Diagnostics.init(std.testing.allocator);
    diag.addUserDiagnostic(
        UserDiagnosticRecord{ kind: .RegExpWithoutCode, location: SourceLocation{ module: PROGRAM, position: 7 } },
        "runs slowly",
        sources[0..],
    )?;
    std.testing.expect(!diag.hasErrors())?;
    std.testing.expectEqual(@as(usize, 0), diag.errors)?;
    std.testing.expectEqual(@as(usize, 1), diag.warnings)?;
    let buf: [256]u8 = undefined;
    const desc = describeMsg(buf[0..], diag.msgs.items[0])?;
    std.testing.expectEqualStrings("/p/a.ts:2:1 Warn TS100102: runs slowly", desc)?;
    std.testing.expectEqualStrings("second;", diag.msgs.items[0].line_text.?)?;
}

pub fn testSlowCodeIsCountedOnlyInPackages()! {
    const sources = defaultSources();
    const dep = packageWithSlowCode(
        UserDiagnosticRecord{ kind: .RegExpPatternNotConstant, location: SourceLocation{ module: DEPENDENCY, position: 0 } },
        sources[0..],
    );
    std.testing.expectEqualStrings("b", dep.?)?;
    std.testing.expect(packageWithSlowCode(
        UserDiagnosticRecord{ kind: .RegExpPatternNotConstant, location: SourceLocation{ module: PROGRAM, position: 0 } },
        sources[0..],
    ) == null)?;
    std.testing.expect(packageWithSlowCode(
        UserDiagnosticRecord{ kind: .RegExpPatternNotConstant, location: SourceLocation{ module: RUNTIME, position: 0 } },
        sources[0..],
    ) == null)?;
    std.testing.expect(packageWithSlowCode(
        UserDiagnosticRecord{ kind: .RegExpPatternNotConstant, location: NO_LOCATION },
        sources[0..],
    ) == null)?;
    std.testing.expect(packageWithSlowCode(
        UserDiagnosticRecord{ kind: .RegExpWithoutCode, location: SourceLocation{ module: DEPENDENCY, position: 0 } },
        sources[0..],
    ) == null)?;
}

pub fn testEngineErrorAndRuntimeHandling()! {
    const sources = defaultSources();
    let d1 = Diagnostics.init(std.testing.allocator);
    d1.addUserDiagnostic(
        UserDiagnosticRecord{ kind: .InvalidRegExpLiteral, location: SourceLocation{ module: PROGRAM, position: 0 } },
        "cannot be compiled",
        sources[0..],
    )?;
    std.testing.expect(d1.hasErrors() && !d1.hasInternalErrors())?;

    let d2 = Diagnostics.init(std.testing.allocator);
    d2.addUserDiagnostic(
        UserDiagnosticRecord{ kind: .InvalidRegExpLiteral, location: SourceLocation{ module: RUNTIME, position: 0 } },
        "cannot be compiled",
        sources[0..],
    )?;
    std.testing.expect(d2.hasInternalErrors())?;
    std.testing.expectEqualStrings(
        "internal compiler error (lower): cannot be compiled at node:http",
        d2.msgs.items[0].text(),
    )?;

    let d3 = Diagnostics.init(std.testing.allocator);
    d3.addUserDiagnostic(
        UserDiagnosticRecord{ kind: .RegExpWithoutCode, location: SourceLocation{ module: RUNTIME, position: 0 } },
        "runs slowly",
        sources[0..],
    )?;
    std.testing.expectEqual(@as(usize, 0), d3.msgs.items.len)?;

    const missing_sources: [1](ModuleSource?) = [null];
    let d4 = Diagnostics.init(std.testing.allocator);
    d4.addUserDiagnostic(
        UserDiagnosticRecord{ kind: .InvalidRegExpLiteral, location: SourceLocation{ module: 0, position: 3 } },
        "x",
        missing_sources[0..],
    )?;
    std.testing.expectEqualStrings("internal compiler error (lower): x", d4.msgs.items[0].text())?;
}

pub fn testDeduplicationAndInternalErrorText()! {
    const sources = defaultSources();
    let diag = Diagnostics.init(std.testing.allocator);
    const rec = UserDiagnosticRecord{ kind: .RegExpWithoutCode, location: SourceLocation{ module: PROGRAM, position: 7 } };
    diag.addUserDiagnostic(rec, "runs slowly", sources[0..])?;
    diag.addUserDiagnostic(rec, "runs slowly", sources[0..])?;
    std.testing.expectEqual(@as(usize, 1), diag.msgs.items.len)?;

    let buf1: [256]u8 = undefined;
    const txt = formatInternalError(
        buf1[0..],
        InternalErrorRecord{ kind: .UseNotDominated, location: SourceLocation{ module: PROGRAM, position: 7 } },
        "v3 is used in b1",
        sources[0..],
    )?;
    std.testing.expectEqualStrings("UseNotDominated: v3 is used in b1 at /p/a.ts:2:1", txt)?;

    let buf2: [256]u8 = undefined;
    const no_loc = formatInternalError(
        buf2[0..],
        InternalErrorRecord{ kind: .UseNotDominated, location: NO_LOCATION },
        "x",
        sources[0..],
    )?;
    std.testing.expectEqualStrings("UseNotDominated: x", no_loc)?;
}

pub fn testWitnessWarningsAndErrors()! {
    const sources = defaultSources();
    let d1 = Diagnostics.init(std.testing.allocator);
    d1.addAtWitness(
        .WorkerFileNotCompiled,
        "./worker.ts",
        Witness{ function: ABSENT_WORD, value: ABSENT_WORD, location: SourceLocation{ module: PROGRAM, position: 7 } },
        sources[0..],
    )?;
    std.testing.expect(!d1.hasErrors())?;
    std.testing.expectEqualStrings("second;", d1.msgs.items[0].line_text.?)?;

    let d2 = Diagnostics.init(std.testing.allocator);
    d2.addWorkerStartWithoutName(Witness{ function: ABSENT_WORD, value: ABSENT_WORD, location: NO_LOCATION }, "", sources[0..])?;
    std.testing.expectEqual(@as(usize, 0), d2.msgs.items.len)?;

    let d3 = Diagnostics.init(std.testing.allocator);
    d3.addAtWitness(
        .UnsupportedOption,
        "--splitting",
        Witness{ function: ABSENT_WORD, value: ABSENT_WORD, location: SourceLocation{ module: DEPENDENCY, position: 0 } },
        sources[0..],
    )?;
    std.testing.expect(d3.hasErrors() && !d3.hasInternalErrors())?;
    let buf: [256]u8 = undefined;
    const desc = describeMsg(buf[0..], d3.msgs.items[0])?;
    std.testing.expectEqualStrings("/p/node_modules/b/b.js:1:1 Err TS100050: --aot does not support --splitting", desc)?;
}
