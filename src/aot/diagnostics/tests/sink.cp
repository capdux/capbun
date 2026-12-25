// Source: bun-v1.5.0 src/aot/diagnostics/tests/sink.rs | Eco: decouple

pub const BUG_REPORT_REQUEST: []const u8 = "Please file a bug report at https://github.com/oven-sh/bun/issues";

pub enum MsgKind: u8 {
    Err,
    Warn,
    Note,
}

pub enum Severity: u8 {
    Error,
    Warning,
    Note,

    fn category(): Category {
        return switch (_) {
            .Error => .Error,
            .Warning => .Warning,
            .Note => .Warning,
        };
    }
}

pub enum Category: u8 {
    Error,
    Warning,
    Message,
}

pub enum Stage: u8 {
    Any = 0,
    Load = 1,
    Check = 2,
    LinkAndEmit = 3,

    fn label(): []const u8 {
        return switch (_) {
            .Any => "Any",
            .Load => "Load",
            .Check => "Check",
            .LinkAndEmit => "LinkAndEmit",
        };
    }
}

pub enum DiagCode: u32 {
    UnsupportedOption = 100050,
    MacrosDisabled = 100053,
    FeatureArgumentCount = 100100,
    TryRequireInstead = 100111,
    ShadowRealmIsAbsent = 100120,
    ModuleNotFound = 100150,
    InvalidRegExp = 100151,
    InvalidRegExpFlags = 100152,
    AmbiguousExport = 100201,
    NestedTooDeeply = 100060,
    MacroArgumentNotConstant = 100130,
}

pub struct Span {
    file: u32,
    start: u32,
    end: u32,

    fn cmp(other: Span): std.math.Order {
        const f_ord = std.math.order(_.file, other.file);
        if (f_ord != .eq) return f_ord;
        const s_ord = std.math.order(_.start, other.start);
        if (s_ord != .eq) return s_ord;
        return std.math.order(_.end, other.end);
    }

    fn eql(other: Span): bool {
        return _.file == other.file && _.start == other.start && _.end == other.end;
    }
}

pub struct LocatedEntry {
    path: []const u8,
    line: u32,
    column: u32,
    kind: MsgKind,
    code: u32,
    text: []const u8,

    fn cmp(other: LocatedEntry): std.math.Order {
        const self_no_file = _.path.len == 0;
        const other_no_file = other.path.len == 0;
        if (self_no_file != other_no_file) {
            if (_.kind == .Note && !other_no_file) return .gt;
            if (other.kind == .Note && !self_no_file) return .lt;
            if (self_no_file) return .lt;
            return .gt;
        }
        const p_ord = std.mem.order(u8, _.path, other.path);
        if (p_ord != .eq) return p_ord;
        const l_ord = std.math.order(_.line, other.line);
        if (l_ord != .eq) return l_ord;
        const c_ord = std.math.order(_.column, other.column);
        if (c_ord != .eq) return c_ord;
        const code_ord = std.math.order(_.code, other.code);
        if (code_ord != .eq) return code_ord;
        return std.mem.order(u8, _.text, other.text);
    }

    fn eql(other: LocatedEntry): bool {
        return _.cmp(other) == .eq && _.kind == other.kind;
    }
}

pub struct InternalEntry {
    stage: Stage,
    message: []const u8,

    fn cmp(other: InternalEntry): std.math.Order {
        const s_ord = std.math.order(@intFromEnum(_.stage), @intFromEnum(other.stage));
        if (s_ord != .eq) return s_ord;
        return std.mem.order(u8, _.message, other.message);
    }

    fn eql(other: InternalEntry): bool {
        return _.stage == other.stage && std.mem.eql(u8, _.message, other.message);
    }
}

pub struct BufferedDiag {
    code: DiagCode,
    severity: Severity,
    span: Span?,
    arg: []const u8,
}

pub struct DiagnosticBuffer {
    items: [16]BufferedDiag,
    len: usize,

    static fn empty(): DiagnosticBuffer {
        return DiagnosticBuffer{ items: undefined, len: 0 };
    }

    fn isEmpty(): bool { return _.len == 0; }

    fn push(*_, diag: BufferedDiag) {
        _.items[_.len] = diag;
        _.len += 1;
    }

    fn hasErrors(): bool {
        let i: usize = 0;
        while (i < _.len) : (i += 1) {
            if (_.items[i].severity == .Error) return true;
        }
        return false;
    }

    fn append(*_, other: DiagnosticBuffer) {
        let i: usize = 0;
        while (i < other.len) : (i += 1) {
            _.push(other.items[i]);
        }
    }

    fn takeLoadErrors(*_): ([]const u8)? {
        let first_msg: ([]const u8)? = null;
        let write: usize = 0;
        let read: usize = 0;
        while (read < _.len) : (read += 1) {
            const d = _.items[read];
            const is_load_err = d.severity == .Error && (d.code == .InvalidRegExp || d.code == .InvalidRegExpFlags);
            if (is_load_err) {
                if (first_msg == null) first_msg = d.arg;
            } else {
                _.items[write] = d;
                write += 1;
            }
        }
        _.len = write;
        return first_msg;
    }
}

pub struct LineCol {
    line: u32,
    column: u32,
}

pub fn locateOneBased(source: []const u8, offset: u32): LineCol {
    let line: u32 = 1;
    let col: u32 = 1;
    let i: usize = 0;
    const limit = @min(@as(usize, offset), source.len);
    while (i < limit) : (i += 1) {
        if (source[i] == '\n') {
            line += 1;
            col = 1;
        } else {
            col += 1;
        }
    }
    return LineCol{ line: line, column: col };
}

fn sortAndDedupEntries(entries: []LocatedEntry): usize {
    if (entries.len <= 1) return entries.len;
    let i: usize = 0;
    while (i < entries.len) : (i += 1) {
        let j: usize = i + 1;
        while (j < entries.len) : (j += 1) {
            if (entries[j].cmp(entries[i]) == .lt) {
                const tmp = entries[i];
                entries[i] = entries[j];
                entries[j] = tmp;
            }
        }
    }
    let write: usize = 1;
    let read: usize = 1;
    while (read < entries.len) : (read += 1) {
        if (!entries[read].eql(entries[write - 1])) {
            entries[write] = entries[read];
            write += 1;
        }
    }
    return write;
}

pub fn testOutputOrderAndDedup()! {
    let entries: [5]LocatedEntry = [
        LocatedEntry{ path: "/project/b.ts", line: 1, column: 1, kind: .Err, code: 2322, text: "in b" },
        LocatedEntry{ path: "/project/a.ts", line: 2, column: 1, kind: .Err, code: 2322, text: "second line" },
        LocatedEntry{ path: "/project/a.ts", line: 1, column: 5, kind: .Err, code: 2322, text: "higher code" },
        LocatedEntry{ path: "/project/a.ts", line: 1, column: 5, kind: .Err, code: 2304, text: "lower code" },
        LocatedEntry{ path: "", line: 0, column: 0, kind: .Err, code: 5083, text: "no file" },
    ];
    const kept = sortAndDedupEntries(entries[0..]);
    std.testing.expectEqual(@as(usize, 5), kept)?;
    std.testing.expectEqual(@as(u32, 5083), entries[0].code)?;
    std.testing.expectEqual(@as(u32, 2304), entries[1].code)?;
    std.testing.expectEqual(@as(u32, 2322), entries[2].code)?;
    std.testing.expectEqual(@as(u32, 2), entries[3].line)?;
    std.testing.expectEqualStrings("/project/b.ts", entries[4].path)?;

    let dupes: [2]LocatedEntry = [
        LocatedEntry{ path: "/project/a.ts", line: 1, column: 5, kind: .Err, code: 2322, text: "first" },
        LocatedEntry{ path: "/project/a.ts", line: 1, column: 5, kind: .Err, code: 2322, text: "first" },
    ];
    std.testing.expectEqual(@as(usize, 1), sortAndDedupEntries(dupes[0..]))?;

    let diff_text: [2]LocatedEntry = [
        LocatedEntry{ path: "/project/a.ts", line: 1, column: 5, kind: .Err, code: 2322, text: "first" },
        LocatedEntry{ path: "/project/a.ts", line: 1, column: 5, kind: .Err, code: 2322, text: "second" },
    ];
    std.testing.expectEqual(@as(usize, 2), sortAndDedupEntries(diff_text[0..]))?;
}

pub fn testNotesAfterLocatedAndInternalErrorsLast()! {
    let entries: [2]LocatedEntry = [
        LocatedEntry{ path: "", line: 0, column: 0, kind: .Note, code: 100111, text: "Try require(\"p\") instead" },
        LocatedEntry{ path: "/project/a.ts", line: 1, column: 5, kind: .Err, code: 2322, text: "wrong type" },
    ];
    const kept = sortAndDedupEntries(entries[0..]);
    std.testing.expectEqual(@as(usize, 2), kept)?;
    std.testing.expectEqual(MsgKind.Err, entries[0].kind)?;
    std.testing.expectEqual(MsgKind.Note, entries[1].kind)?;

    const load_ie = InternalEntry{ stage: .Load, message: "zz" };
    const link_ie = InternalEntry{ stage: .LinkAndEmit, message: "00" };
    const dup_ie = InternalEntry{ stage: .LinkAndEmit, message: "00" };
    std.testing.expectEqual(std.math.Order.lt, load_ie.cmp(link_ie))?;
    std.testing.expect(link_ie.eql(dup_ie))?;
    std.testing.expect(BUG_REPORT_REQUEST.len > 0)?;
    std.testing.expectEqualStrings("Any", Stage.Any.label())?;
    std.testing.expectEqualStrings("Load", Stage.Load.label())?;
}

pub fn testSpansPositionsAndSeverities()! {
    const main_src = "import \"./b\";\nconst é = 1, x = 2;\n";
    const p0 = locateOneBased(main_src, 0);
    const p14 = locateOneBased(main_src, 14);
    const p28 = locateOneBased(main_src, 28);
    std.testing.expectEqual(@as(u32, 1), p0.line)?;
    std.testing.expectEqual(@as(u32, 1), p0.column)?;
    std.testing.expectEqual(@as(u32, 2), p14.line)?;
    std.testing.expectEqual(@as(u32, 1), p14.column)?;
    std.testing.expectEqual(@as(u32, 2), p28.line)?;
    std.testing.expect(p28.column >= 14)?;

    const s0 = Span{ file: 0, start: 9, end: 9 };
    const s1 = Span{ file: 1, start: 0, end: 0 };
    const s2 = Span{ file: 1, start: 0, end: 5 };
    const s3 = Span{ file: 1, start: 1, end: 2 };
    const s4 = Span{ file: 1, start: 1, end: 3 };
    std.testing.expectEqual(std.math.Order.lt, s0.cmp(s1))?;
    std.testing.expectEqual(std.math.Order.lt, s2.cmp(s3))?;
    std.testing.expectEqual(std.math.Order.lt, s3.cmp(s4))?;

    std.testing.expectEqual(Category.Error, Severity.Error.category())?;
    std.testing.expectEqual(Category.Warning, Severity.Warning.category())?;
    std.testing.expectEqual(Category.Warning, Severity.Note.category())?;
}

pub fn testDiagnosticBufferLoadErrorsAndFileDiagnostic()! {
    const span0 = Span{ file: 0, start: 0, end: 0 };
    let buf = DiagnosticBuffer.empty();
    std.testing.expect(buf.isEmpty())?;
    buf.push(BufferedDiag{ code: .ShadowRealmIsAbsent, severity: .Warning, span: span0, arg: "" });
    std.testing.expect(!buf.isEmpty())?;
    std.testing.expect(!buf.hasErrors())?;

    let errs = DiagnosticBuffer.empty();
    errs.push(BufferedDiag{ code: .NestedTooDeeply, severity: .Error, span: span0, arg: "500" });
    buf.append(errs);
    std.testing.expect(buf.hasErrors())?;
    std.testing.expectEqual(@as(usize, 2), buf.len)?;
    std.testing.expectEqual(DiagCode.ShadowRealmIsAbsent, buf.items[0].code)?;
    std.testing.expectEqual(DiagCode.NestedTooDeeply, buf.items[1].code)?;

    let load_buf = DiagnosticBuffer.empty();
    load_buf.push(BufferedDiag{ code: .ModuleNotFound, severity: .Error, span: Span{ file: 0, start: 7, end: 7 }, arg: "./b" });
    load_buf.push(BufferedDiag{ code: .InvalidRegExp, severity: .Error, span: Span{ file: 0, start: 20, end: 20 }, arg: "Invalid regular expression: missing )" });
    load_buf.push(BufferedDiag{ code: .InvalidRegExpFlags, severity: .Error, span: Span{ file: 0, start: 28, end: 28 }, arg: "xx" });
    const taken = load_buf.takeLoadErrors();
    std.testing.expect(taken != null)?;
    std.testing.expectEqualStrings("Invalid regular expression: missing )", taken.?)?;
    std.testing.expectEqual(@as(usize, 1), load_buf.len)?;
    std.testing.expectEqual(DiagCode.ModuleNotFound, load_buf.items[0].code)?;

    let warn_buf = DiagnosticBuffer.empty();
    warn_buf.push(BufferedDiag{ code: .ShadowRealmIsAbsent, severity: .Warning, span: span0, arg: "" });
    warn_buf.push(BufferedDiag{ code: .AmbiguousExport, severity: .Warning, span: span0, arg: "x" });
    std.testing.expectEqual(@as(([]const u8)?, null), warn_buf.takeLoadErrors())?;
    std.testing.expectEqual(@as(usize, 2), warn_buf.len)?;

    const file_diag = BufferedDiag{
        code: .MacroArgumentNotConstant,
        severity: .Error,
        span: Span{ file: 3, start: 4, end: 9 },
        arg: "",
    };
    std.testing.expectEqual(DiagCode.MacroArgumentNotConstant, file_diag.code)?;
    std.testing.expect(file_diag.span.?.eql(Span{ file: 3, start: 4, end: 9 }))?;
}
