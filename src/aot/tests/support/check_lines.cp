// Source: bun-v1.5.0 src/aot/tests/support/check_lines.rs | Eco: decouple

pub const BLANKS: [2]u8 = [' ', '\t'];
const ANY_TEXT: []const u8 = "{{*}}";

pub enum CheckKind: u8 {
    Plain = 0,
    Next = 1,
    Not = 2,
    Label = 3,
    Count = 4,
}

pub enum PatternElementKind: u8 {
    Text = 0,
    Blanks = 1,
    AnyText = 2,
    Variable = 3,
}

pub struct PatternElement {
    kind: PatternElementKind,
    bytes: std.array_list.Managed(u8),

    static fn initText(allocator: std.mem.Allocator, text: []const u8): PatternElement! {
        let buf = std.array_list.Managed(u8).init(allocator);
        errdefer buf.deinit();
        buf.appendSlice(text)?;
        return PatternElement{ kind: .Text, bytes: buf };
    }

    static fn initVariable(allocator: std.mem.Allocator, name: []const u8): PatternElement! {
        let buf = std.array_list.Managed(u8).init(allocator);
        errdefer buf.deinit();
        buf.appendSlice(name)?;
        return PatternElement{ kind: .Variable, bytes: buf };
    }

    static fn initTag(allocator: std.mem.Allocator, kind: PatternElementKind): PatternElement {
        return PatternElement{
            kind: kind,
            bytes: std.array_list.Managed(u8).init(allocator),
        };
    }

    ~init() {
        _.bytes.deinit();
    }

    fn eql(other: PatternElement): bool {
        if (_.kind != other.kind) return false;
        return std.mem.eql(u8, _.bytes.items, other.bytes.items);
    }
}

pub struct CheckLine {
    kind: CheckKind,
    count: u32,
    line: u32,
    pattern: []const u8,
    elements: std.array_list.Managed(PatternElement),

    ~init() {
        for (*elem of _.elements.items) {
            elem.bytes.deinit();
        }
        _.elements.deinit();
    }
}

pub enum CheckFailureKind: u8 {
    NoMatch = 0,
    NotOnNextLine = 1,
    ExcludedTextFound = 2,
    LabelNotFound = 3,
}

pub struct CheckFailure {
    kind: CheckFailureKind,
    line: u32,
    message: std.array_list.Managed(u8),

    ~init() {
        _.message.deinit();
    }
}

pub struct ValidationError {
    line: u32,
    message: []const u8,

    fn eql(other: ValidationError): bool {
        return _.line == other.line && std.mem.eql(u8, _.message, other.message);
    }
}

pub struct ParsePatternResult {
    ok: bool,
    error_message: []const u8,
    elements: std.array_list.Managed(PatternElement),

    ~init() {
        for (*elem of _.elements.items) {
            elem.bytes.deinit();
        }
        _.elements.deinit();
    }
}

pub struct Position {
    line: usize,
    column: usize,

    static fn lineStart(line: usize): Position {
        return Position{ line: line, column: 0 };
    }

    fn startColumnOn(line: usize): usize {
        return if (line == _.line) _.column else 0;
    }

    fn lessThan(other: Position): bool {
        if (_.line != other.line) return _.line < other.line;
        return _.column < other.column;
    }

    static fn minPos(a: Position, b: Position): Position {
        return if (a.lessThan(b)) a else b;
    }
}

pub struct LineSpan {
    start: Position,
    end: Position,
}

pub struct MatchBounds {
    start: usize,
    end: usize,
}

pub struct BindingEntry {
    name: []const u8,
    value: []const u8,
}

fn isBlank(byte: u8): bool {
    return byte == ' ' || byte == '\t';
}

fn isAsciiAlphaNum(byte: u8): bool {
    return (byte >= 'a' && byte <= 'z') || (byte >= 'A' && byte <= 'Z') || (byte >= '0' && byte <= '9');
}

fn isTokenByte(byte: u8): bool {
    return isAsciiAlphaNum(byte) || byte == '_' || byte == '.' || byte == '$';
}

fn isVariableNameByte(byte: u8): bool {
    return isAsciiAlphaNum(byte) || byte == '_';
}

fn countLeadingBlanks(bytes: []const u8): usize {
    let n: usize = 0;
    while (n < bytes.len && isBlank(bytes[n])) : (n += 1) {}
    return n;
}

fn countLeadingToken(bytes: []const u8): usize {
    let n: usize = 0;
    while (n < bytes.len && isTokenByte(bytes[n])) : (n += 1) {}
    return n;
}

fn countLeadingVarName(bytes: []const u8): usize {
    let n: usize = 0;
    while (n < bytes.len && isVariableNameByte(bytes[n])) : (n += 1) {}
    return n;
}

fn parseVariableName(bytes: []const u8): ([]const u8)? {
    const len = countLeadingVarName(bytes);
    if (len == 0) return null;
    if (bytes[0] >= '0' && bytes[0] <= '9') return null;
    const rest = bytes[len..];
    if (!std.mem.startsWith(u8, rest, "]]")) return null;
    return bytes[0..len];
}

pub fn parseCheckPattern(allocator: std.mem.Allocator, pattern: []const u8): ParsePatternResult! {
    let elements = std.array_list.Managed(PatternElement).init(allocator);
    errdefer {
        for (*e of elements.items) e.bytes.deinit();
        elements.deinit();
    }
    let rest = std.mem.trim(u8, pattern, " \t");
    if (rest.len == 0) {
        return ParsePatternResult{
            ok: false,
            error_message: "the pattern is empty",
            elements: elements,
        };
    }

    let text = std.array_list.Managed(u8).init(allocator);
    defer text.deinit();

    while (rest.len > 0) {
        const first = rest[0];
        if (isBlank(first)) {
            if (text.items.len > 0) {
                elements.append(PatternElement.initText(allocator, text.items)?)?;
                text.clearRetainingCapacity();
            }
            elements.append(PatternElement.initTag(allocator, .Blanks))?;
            rest = rest[countLeadingBlanks(rest)..];
        } else if (std.mem.startsWith(u8, rest, "{{")) {
            if (!std.mem.startsWith(u8, rest, ANY_TEXT)) {
                return ParsePatternResult{
                    ok: false,
                    error_message: "only {{*}} can be written with {{: there are no regular expressions",
                    elements: elements,
                };
            }
            if (text.items.len > 0) {
                elements.append(PatternElement.initText(allocator, text.items)?)?;
                text.clearRetainingCapacity();
            }
            elements.append(PatternElement.initTag(allocator, .AnyText))?;
            rest = rest[ANY_TEXT.len..];
        } else if (std.mem.startsWith(u8, rest, "[[")) {
            const name_start = rest[2..];
            if (name := parseVariableName(name_start)) {
                if (text.items.len > 0) {
                    elements.append(PatternElement.initText(allocator, text.items)?)?;
                    text.clearRetainingCapacity();
                }
                elements.append(PatternElement.initVariable(allocator, name)?)?;
                rest = rest[name.len + 4 ..];
            } else {
                return ParsePatternResult{
                    ok: false,
                    error_message: "a variable is written [[name]]",
                    elements: elements,
                };
            }
        } else {
            text.append(first)?;
            rest = rest[1..];
        }
    }
    if (text.items.len > 0) {
        elements.append(PatternElement.initText(allocator, text.items)?)?;
    }

    let matches_every_line = true;
    for (elem of elements.items) {
        if (elem.kind != .Blanks && elem.kind != .AnyText) {
            matches_every_line = false;
            break;
        }
    }
    if (matches_every_line) {
        return ParsePatternResult{
            ok: false,
            error_message: "the pattern matches every line",
            elements: elements,
        };
    }
    return ParsePatternResult{
        ok: true,
        error_message: "",
        elements: elements,
    };
}

pub fn validateCheckLines(lines: []const CheckLine): ValidationError? {
    let prev: CheckKind? = null;
    for (chk of lines) {
        let follows_match = false;
        if (pk := prev) {
            follows_match = pk != .Not;
        }
        if (chk.kind == .Next && !follows_match) {
            return ValidationError{
                line: chk.line,
                message: "CHECK-NEXT needs a match directly before it",
            };
        }
        if (chk.kind == .Label) {
            for (elem of chk.elements.items) {
                if (elem.kind == .Variable) {
                    return ValidationError{
                        line: chk.line,
                        message: "a label cannot use a variable",
                    };
                }
            }
        }
        prev = chk.kind;
    }
    return null;
}

pub struct LineMatcher {
    allocator: std.mem.Allocator,
    lines: std.array_list.Managed([]const u8),
    bindings: std.array_list.Managed(BindingEntry),

    static fn init(allocator: std.mem.Allocator, output: []const u8): LineMatcher! {
        let lines = std.array_list.Managed([]const u8).init(allocator);
        errdefer lines.deinit();
        let start: usize = 0;
        let i: usize = 0;
        while (i < output.len) : (i += 1) {
            if (output[i] == '\n') {
                let end = i;
                if (end > start && output[end - 1] == '\r') {
                    end -= 1;
                }
                lines.append(output[start..end])?;
                start = i + 1;
            }
        }
        if (start < output.len) {
            lines.append(output[start..])?;
        }
        return LineMatcher{
            allocator: allocator,
            lines: lines,
            bindings: std.array_list.Managed(BindingEntry).init(allocator),
        };
    }

    ~init() {
        _.lines.deinit();
        _.bindings.deinit();
    }

    fn visibleText(line: usize, limit: Position): []const u8 {
        if (line >= _.lines.items.len) return "";
        const text = _.lines.items[line];
        if (line == limit.line) {
            const cap = if (limit.column < text.len) limit.column else text.len;
            return text[0..cap];
        }
        return text;
    }

    fn matchVariable(*_, name: []const u8, text: []const u8, column: usize): usize?! {
        if (column > 0 && isTokenByte(text[column - 1])) return null;
        const rest = text[column..];
        const tlen = countLeadingToken(rest);
        if (tlen == 0) return null;
        const token = rest[0..tlen];
        for (b of _.bindings.items) {
            if (std.mem.eql(u8, b.name, name)) {
                if (!std.mem.eql(u8, b.value, token)) return null;
                return tlen;
            }
        }
        _.bindings.append(BindingEntry{ name: name, value: token })?;
        return tlen;
    }

    fn matchElements(*_, elements: []const PatternElement, text: []const u8, start_col: usize): usize?! {
        let col = start_col;
        let idx: usize = 0;
        while (idx < elements.len) : (idx += 1) {
            const elem = elements[idx];
            const rest = text[col..];
            switch (elem.kind) {
                .Text => {
                    if (!std.mem.startsWith(u8, rest, elem.bytes.items)) return null;
                    col += elem.bytes.items.len;
                },
                .Blanks => {
                    const n = countLeadingBlanks(rest);
                    if (n == 0) return null;
                    col += n;
                },
                .Variable => {
                    const matched_opt = _.matchVariable(elem.bytes.items, text, col)?;
                    if (matched := matched_opt) {
                        col += matched;
                    } else return null;
                },
                .AnyText => {
                    const following = elements[idx + 1 ..];
                    const found_opt = _.findInText(following, text, col)?;
                    if (found := found_opt) {
                        return found.end;
                    }
                    return null;
                },
            }
        }
        return col;
    }

    fn findInText(*_, elements: []const PatternElement, text: []const u8, first_start: usize): MatchBounds?! {
        const saved = _.bindings.items.len;
        let start = first_start;
        while (start <= text.len) : (start += 1) {
            const end_opt = _.matchElements(elements, text, start)?;
            if (end := end_opt) {
                return MatchBounds{ start: start, end: end };
            }
            _.bindings.shrinkRetainingCapacity(saved);
        }
        return null;
    }

    fn find(*_, elements: []const PatternElement, span: LineSpan): LineSpan?! {
        let line = span.start.line;
        while (line <= span.end.line) : (line += 1) {
            const text = _.visibleText(line, span.end);
            const first_start = span.start.startColumnOn(line);
            const found_opt = _.findInText(elements, text, first_start)?;
            if (found := found_opt) {
                return LineSpan{
                    start: Position{ line: line, column: found.start },
                    end: Position{ line: line, column: found.end },
                };
            }
        }
        return null;
    }

    fn findWithoutBinding(*_, elements: []const PatternElement, span: LineSpan): LineSpan?! {
        const saved = _.bindings.items.len;
        const found = _.find(elements, span)?;
        _.bindings.shrinkRetainingCapacity(saved);
        return found;
    }

    fn findNearestLine(elements: []const PatternElement, span: LineSpan): ([]const u8)? {
        let longest: []const u8 = "";
        for (elem of elements) {
            if (elem.kind == .Text && elem.bytes.items.len > longest.len) {
                longest = elem.bytes.items;
            }
        }
        if (longest.len == 0) return null;
        let line = span.start.line;
        while (line <= span.end.line) : (line += 1) {
            const text = _.visibleText(line, span.end);
            const start_col = span.start.startColumnOn(line);
            if (start_col <= text.len) {
                if (std.mem.indexOf(u8, text[start_col..], longest) != null) {
                    return text;
                }
            }
        }
        return null;
    }

    fn makeFailure(
        kind: CheckFailureKind,
        chk: CheckLine,
        summary: []const u8,
        searched: LineSpan?,
    ): CheckFailure! {
        let msg = std.array_list.Managed(u8).init(_.allocator);
        errdefer msg.deinit();
        msg.appendSlice(summary)?;
        if (span := searched) {
            if (nearest := _.findNearestLine(chk.elements.items, span)) {
                msg.appendSlice("; nearest: ")?;
                msg.appendSlice(std.mem.trim(u8, nearest, " \t"))?;
            }
        }
        for (b of _.bindings.items) {
            let used = false;
            for (elem of chk.elements.items) {
                if (elem.kind == .Variable && std.mem.eql(u8, elem.bytes.items, b.name)) {
                    used = true;
                    break;
                }
            }
            if (used) {
                msg.appendSlice("; [[")?;
                msg.appendSlice(b.name)?;
                msg.appendSlice("]] is ")?;
                msg.appendSlice(b.value)?;
            }
        }
        return CheckFailure{ kind: kind, line: chk.line, message: msg };
    }
}

pub fn matchCheckLines(allocator: std.mem.Allocator, checks: []const CheckLine, output: []const u8): CheckFailure?! {
    let matcher = LineMatcher.init(allocator, output)?;
    const output_end = Position.lineStart(matcher.lines.items.len);

    let labels = std.array_list.Managed(LineSpan).init(allocator);
    defer labels.deinit();
    let label_indices = std.array_list.Managed(usize).init(allocator);
    defer label_indices.deinit();

    let cursor = Position.lineStart(0);
    for (idx of 0..checks.len) {
        if (checks[idx].kind != .Label) continue;
        const found_opt = matcher.find(checks[idx].elements.items, LineSpan{ start: cursor, end: output_end })?;
        if (found := found_opt) {
            cursor = found.end;
            labels.append(found)?;
            label_indices.append(idx)?;
        } else {
            return matcher.makeFailure(.LabelNotFound, checks[idx], "label not found", null)?;
        }
    }

    let group_start: usize = 0;
    const total_groups = labels.items.len + 1;
    for (g of 0..total_groups) {
        const group_end = if (g < label_indices.items.len) label_indices.items[g] else checks.len;
        const block_end = if (g < labels.items.len) Position.lineStart(labels.items[g].start.line) else output_end;
        let cur = if (g == 0) Position.lineStart(0) else labels.items[g - 1].end;
        let prev_line: usize? = if (g == 0) null else labels.items[g - 1].start.line;

        let pending = std.array_list.Managed(usize).init(allocator);
        defer pending.deinit();

        let ci = group_start;
        while (ci < group_end) : (ci += 1) {
            const chk = checks[ci];
            let rep: u32 = 0;
            while (rep < chk.count) : (rep += 1) {
                if (chk.kind == .Not) {
                    pending.append(ci)?;
                    continue;
                }
                let found_span: LineSpan = LineSpan{ start: cur, end: cur };
                if (chk.kind == .Plain || chk.kind == .Count) {
                    const search_span = LineSpan{ start: cur, end: block_end };
                    const found_opt = matcher.find(chk.elements.items, search_span)?;
                    if (f := found_opt) {
                        found_span = f;
                    } else {
                        return matcher.makeFailure(.NoMatch, chk, "no match", search_span)?;
                    }
                } else if (chk.kind == .Next) {
                    let next_line_idx: usize = 0;
                    if (pl := prev_line) {
                        next_line_idx = pl + 1;
                    }
                    const next_pos = Position.lineStart(next_line_idx);
                    const limit = Position.minPos(Position.lineStart(next_line_idx + 1), block_end);
                    const search_span = LineSpan{ start: next_pos, end: limit };
                    const found_opt = matcher.find(chk.elements.items, search_span)?;
                    if (f := found_opt) {
                        found_span = f;
                    } else {
                        let summary_buf = std.array_list.Managed(u8).init(allocator);
                        defer summary_buf.deinit();
                        summary_buf.appendSlice("output line does not match")?;
                        const later_opt = matcher.findWithoutBinding(chk.elements.items, LineSpan{ start: limit, end: block_end })?;
                        if (later := later_opt) {
                            let num_buf: [32]u8 = undefined;
                            const num_str = std.fmt.bufPrint(num_buf[0..], " (line {d} does)", .{ later.start.line + 1 }) catch "";
                            summary_buf.appendSlice(num_str)?;
                        }
                        return matcher.makeFailure(.NotOnNextLine, chk, summary_buf.items, search_span)?;
                    }
                }
                for (pi of pending.items) {
                    const excl = checks[pi];
                    const excl_found = matcher.findWithoutBinding(excl.elements.items, LineSpan{ start: cur, end: found_span.start })?;
                    if (excl_found != null) {
                        return matcher.makeFailure(.ExcludedTextFound, excl, "excluded text found", null)?;
                    }
                }
                pending.clearRetainingCapacity();
                cur = found_span.end;
                prev_line = found_span.start.line;
            }
        }
        for (pi of pending.items) {
            const excl = checks[pi];
            const excl_found = matcher.findWithoutBinding(excl.elements.items, LineSpan{ start: cur, end: block_end })?;
            if (excl_found != null) {
                return matcher.makeFailure(.ExcludedTextFound, excl, "excluded text found", null)?;
            }
        }
        group_start = if (g < label_indices.items.len) label_indices.items[g] + 1 else checks.len;
    }
    return null;
}

const SAMPLE_OUTPUT: []const u8 =
    "function f0 \"sum\"\n" ++
    "  v2 = Add v0, v1\n" ++
    "  v3 = Mul v2, v2\n" ++
    "  v12 = Sub v3, v0\n" ++
    "  Return v12\n" ++
    "function f1 \"sum2\"\n" ++
    "  v1 = Negate v0\n" ++
    "  Return v1\n";

const SUM: []const u8 = "\"sum\"";
const SUM2: []const u8 = "\"sum2\"";

fn makeCheck(allocator: std.mem.Allocator, kind: CheckKind, count: u32, line: u32, pattern: []const u8): CheckLine! {
    let parsed = parseCheckPattern(allocator, pattern)?;
    std.testing.expect(parsed.ok)?;
    let elems = parsed.elements;
    parsed.elements = std.array_list.Managed(PatternElement).init(allocator);
    return CheckLine{
        kind: kind,
        count: count,
        line: line,
        pattern: pattern,
        elements: elems,
    };
}

pub fn testPatternElements(allocator: std.mem.Allocator)! {
    const parsed = parseCheckPattern(allocator, " \t Mul  \t [[x_1]],{{*}}v2 ")?;
    std.testing.expect(parsed.ok)?;
    std.testing.expectEqual(@as(usize, 6), parsed.elements.items.len)?;
    std.testing.expectEqualStrings("Mul", parsed.elements.items[0].bytes.items)?;
    std.testing.expectEqual(PatternElementKind.Blanks, parsed.elements.items[1].kind)?;
    std.testing.expectEqual(PatternElementKind.Variable, parsed.elements.items[2].kind)?;
    std.testing.expectEqualStrings("x_1", parsed.elements.items[2].bytes.items)?;
    std.testing.expectEqualStrings(",", parsed.elements.items[3].bytes.items)?;
    std.testing.expectEqual(PatternElementKind.AnyText, parsed.elements.items[4].kind)?;
    std.testing.expectEqualStrings("v2", parsed.elements.items[5].bytes.items)?;
}

pub fn testPatternErrors(allocator: std.mem.Allocator)! {
    const empty_cases: [2][]const u8 = ["", " \t "];
    for (p of empty_cases) {
        const r = parseCheckPattern(allocator, p)?;
        std.testing.expect(!r.ok)?;
        std.testing.expectEqualStrings("the pattern is empty", r.error_message)?;
    }
    const brace_cases: [4][]const u8 = ["{{a}}", "a{{", "{{*}", "{{{*}}"];
    for (p of brace_cases) {
        const r = parseCheckPattern(allocator, p)?;
        std.testing.expect(!r.ok)?;
        std.testing.expectEqualStrings("only {{*}} can be written with {{: there are no regular expressions", r.error_message)?;
    }
    const var_cases: [5][]const u8 = ["[[1x]]", "[[x", "[[x]", "[[]]", "[[x y]]"];
    for (p of var_cases) {
        const r = parseCheckPattern(allocator, p)?;
        std.testing.expect(!r.ok)?;
        std.testing.expectEqualStrings("a variable is written [[name]]", r.error_message)?;
    }
    const wild_cases: [2][]const u8 = ["{{*}}", "{{*}} {{*}}"];
    for (p of wild_cases) {
        const r = parseCheckPattern(allocator, p)?;
        std.testing.expect(!r.ok)?;
        std.testing.expectEqualStrings("the pattern matches every line", r.error_message)?;
    }
}

pub fn testSequenceErrors(allocator: std.mem.Allocator)! {
    let c1: [1]CheckLine = [makeCheck(allocator, .Next, 1, 1, "x")?];
    defer c1[0].~init();
    const e1 = validateCheckLines(c1[0..]).?;
    std.testing.expectEqual(@as(u32, 1), e1.line)?;
    std.testing.expectEqualStrings("CHECK-NEXT needs a match directly before it", e1.message)?;

    let c2: [2]CheckLine = [
        makeCheck(allocator, .Plain, 1, 1, "[[x]]")?,
        makeCheck(allocator, .Label, 1, 2, "[[x]]")?,
    ];
    defer c2[0].~init();
    defer c2[1].~init();
    const e2 = validateCheckLines(c2[0..]).?;
    std.testing.expectEqual(@as(u32, 2), e2.line)?;
    std.testing.expectEqualStrings("a label cannot use a variable", e2.message)?;
}

pub fn testPlainNextNotLabelVariablesCountAndEvidence(allocator: std.mem.Allocator)! {
    {
        let checks: [3]CheckLine = [
            makeCheck(allocator, .Plain, 1, 1, "Add")?,
            makeCheck(allocator, .Plain, 1, 2, "Sub")?,
            makeCheck(allocator, .Plain, 1, 3, "Negate")?,
        ];
        defer for (*c of checks) c.~init();
        const res = matchCheckLines(allocator, checks[0..], SAMPLE_OUTPUT)?;
        std.testing.expect(res == null)?;
    }
    {
        let checks: [3]CheckLine = [
            makeCheck(allocator, .Plain, 1, 1, "Add")?,
            makeCheck(allocator, .Not, 1, 2, "Mul")?,
            makeCheck(allocator, .Plain, 1, 3, "Sub")?,
        ];
        defer for (*c of checks) c.~init();
        const fail_opt = matchCheckLines(allocator, checks[0..], SAMPLE_OUTPUT)?;
        const fail = fail_opt.?;
        std.testing.expectEqual(CheckFailureKind.ExcludedTextFound, fail.kind)?;
        std.testing.expectEqual(@as(u32, 2), fail.line)?;
    }
    {
        let checks: [4]CheckLine = [
            makeCheck(allocator, .Label, 1, 1, SUM)?,
            makeCheck(allocator, .Not, 1, 2, "Negate")?,
            makeCheck(allocator, .Label, 1, 3, SUM2)?,
            makeCheck(allocator, .Plain, 1, 4, "Negate")?,
        ];
        defer for (*c of checks) c.~init();
        const res = matchCheckLines(allocator, checks[0..], SAMPLE_OUTPUT)?;
        std.testing.expect(res == null)?;
    }
    {
        let checks: [2]CheckLine = [
            makeCheck(allocator, .Plain, 1, 1, "[[x]] = Add")?,
            makeCheck(allocator, .Plain, 1, 2, "Negate [[x]]")?,
        ];
        defer for (*c of checks) c.~init();
        const fail_opt = matchCheckLines(allocator, checks[0..], SAMPLE_OUTPUT)?;
        const fail = fail_opt.?;
        std.testing.expect(std.mem.indexOf(u8, fail.message.items, "nearest: v1 = Negate v0") != null)?;
        std.testing.expect(std.mem.indexOf(u8, fail.message.items, "[[x]] is v2") != null)?;
    }
    {
        let checks: [2]CheckLine = [
            makeCheck(allocator, .Plain, 1, 1, "Add")?,
            makeCheck(allocator, .Next, 1, 2, "Sub")?,
        ];
        defer for (*c of checks) c.~init();
        const fail_opt = matchCheckLines(allocator, checks[0..], SAMPLE_OUTPUT)?;
        const fail = fail_opt.?;
        std.testing.expectEqual(CheckFailureKind.NotOnNextLine, fail.kind)?;
        std.testing.expect(std.mem.indexOf(u8, fail.message.items, "(line 4 does)") != null)?;
    }
    {
        let checks: [2]CheckLine = [
            makeCheck(allocator, .Count, 2, 1, "Return")?,
            makeCheck(allocator, .Not, 1, 2, "Return")?,
        ];
        defer for (*c of checks) c.~init();
        const res = matchCheckLines(allocator, checks[0..], SAMPLE_OUTPUT)?;
        std.testing.expect(res == null)?;
    }
}
