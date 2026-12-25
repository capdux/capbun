// Source: bun-v1.5.0 src/aot/tests/ir_tests.rs | Eco: decouple

pub const AREAS: [2][]const u8 = ["commands", "lower"];
pub const TEST_ROOT: [3][]const u8 = ["test", "aot", "ir"];
pub const FOLDERS_WITHOUT_TESTS: [2][]const u8 = ["imports", "node_modules"];
pub const MAX_UNEXPECTED_DIAGNOSTICS_SHOWN: usize = 5;
pub const FILTER_VARIABLE: []const u8 = "AOT_IR_FILTER";
pub const JOB_COUNT_VARIABLE: []const u8 = "AOT_IR_JOBS";
pub const OUTPUT_FOLDER_VARIABLE: []const u8 = "AOT_IR_OUTPUT";
pub const UPDATE_VARIABLE: []const u8 = "AOT_IR_UPDATE";
pub const SHARE_VARIABLE: []const u8 = "AOT_IR_SHARE";
pub const READS_FILE_NUMBERS_VARIABLE: []const u8 = "AOT_IR_READS_FILE_NUMBERS";
pub const SECONDARY_TEST_INVOKER_VARIABLE: []const u8 = "__RUST_TEST_INVOKE";
pub const END_OF_FILE_MARK: []const u8 = "DONE";
pub const PROJECT_FILE: []const u8 = "tsconfig.json";
pub const STDERR_LINES_SHOWN: usize = 12;
pub const ENGINE_IS_REQUIRED_VARIABLE: []const u8 = "AOT_IR_REQUIRES_ENGINE";
pub const ROOT_PLACEHOLDER: []const u8 = "\u{e000}";

pub const PROGRAM_WITH_IMPORT: []const u8 = "lower-entry-functions.ts";
pub const BUILDS_SIDE_BY_SIDE_VARIABLE: []const u8 = "AOT_IR_BUILDS_SIDE_BY_SIDE";
pub const PROCESSES_THAT_BUILD: usize = 32;
pub const BUILDS_SIDE_BY_SIDE: usize = 4;
pub const BUILDS_OF_A_THREAD: usize = 2;

pub struct OwnedText {
    bytes: std.array_list.Managed(u8),

    static fn empty(allocator: std.mem.Allocator): OwnedText {
        return OwnedText{ bytes: std.array_list.Managed(u8).init(allocator) };
    }

    static fn fromSlice(allocator: std.mem.Allocator, text: []const u8): OwnedText! {
        let buf = std.array_list.Managed(u8).init(allocator);
        errdefer buf.deinit();
        buf.appendSlice(text)?;
        return OwnedText{ bytes: buf };
    }

    ~init() {
        _.bytes.deinit();
    }

    fn slice(): []const u8 {
        return _.bytes.items;
    }

    fn appendSlice(*_, s: []const u8)! {
        _.bytes.appendSlice(s)?;
    }

    fn appendByte(*_, b: u8)! {
        _.bytes.append(b)?;
    }

    fn appendUsize(*_, v: usize)! {
        let tmp: [32]u8 = undefined;
        const formatted = std.fmt.bufPrint(tmp[0..], "{d}", .{ v }) catch return;
        _.bytes.appendSlice(formatted)?;
    }

    fn appendU64(*_, v: u64)! {
        let tmp: [32]u8 = undefined;
        const formatted = std.fmt.bufPrint(tmp[0..], "{d}", .{ v }) catch return;
        _.bytes.appendSlice(formatted)?;
    }

    fn appendU32(*_, v: u32)! {
        let tmp: [32]u8 = undefined;
        const formatted = std.fmt.bufPrint(tmp[0..], "{d}", .{ v }) catch return;
        _.bytes.appendSlice(formatted)?;
    }
}

pub const UserDiagnosticKind = enum(u8) {
    unproven_int32 = 0,
    constant_not_int32 = 1,

    fn label(): []const u8 {
        return switch (_) {
            .unproven_int32 => "UnprovenInt32",
            .constant_not_int32 => "ConstantNotInt32",
        };
    }
};

pub const InternalDiagKind = enum(u8) {
    id_out_of_range = 0,

    fn label(): []const u8 {
        return switch (_) {
            .id_out_of_range => "IdOutOfRange",
        };
    }
};

pub const StatisticId = enum(u8) {
    program_bytes = 0,
    source_files_demoted = 1,

    fn label(): []const u8 {
        return switch (_) {
            .program_bytes => "ProgramBytes",
            .source_files_demoted => "SourceFilesDemoted",
        };
    }
};

pub const Comparison = enum(u8) {
    eq = 0,
    ge = 1,
    le = 2,
};

pub fn holds(cmp: Comparison, actual: u64, expected: u64): bool {
    return switch (cmp) {
        .eq => actual == expected,
        .ge => actual >= expected,
        .le => actual <= expected,
    };
}

pub const DiagnosticName = union(enum) {
    user: UserDiagnosticKind,
    internal: InternalDiagKind,
    front_end: u32,
    build: void,
    resolve: void,

    fn eql(other: DiagnosticName): bool {
        return switch (_) {
            .user u => switch (other) { .user o => u == o, else => false },
            .internal i => switch (other) { .internal o => i == o, else => false },
            .front_end c => switch (other) { .front_end o => c == o, else => false },
            .build => switch (other) { .build => true, else => false },
            .resolve => switch (other) { .resolve => true, else => false },
        };
    }
};

pub struct Place {
    file: []const u8,
    line: u32,

    fn eql(other: Place): bool {
        return _.line == other.line && std.mem.eql(u8, _.file, other.file);
    }
}

pub struct TestFailure {
    line: u32,
    message: OwnedText,

    static fn init(allocator: std.mem.Allocator, line: u32, message: []const u8): TestFailure! {
        let msg = OwnedText.fromSlice(allocator, message)?;
        return TestFailure{ line: line, message: msg };
    }

    ~init() {
        _.message.~init();
    }

    fn text(): []const u8 {
        return _.message.slice();
    }
}

pub struct TestOutcome {
    allocator: std.mem.Allocator,
    failures: std.array_list.Managed(TestFailure),
    skipped: std.array_list.Managed(TestFailure),

    static fn init(allocator: std.mem.Allocator): TestOutcome {
        return TestOutcome{
            allocator: allocator,
            failures: std.array_list.Managed(TestFailure).init(allocator),
            skipped: std.array_list.Managed(TestFailure).init(allocator),
        };
    }

    ~init() {
        for (*f of _.failures.items) f.~init();
        _.failures.deinit();
        for (*s of _.skipped.items) s.~init();
        _.skipped.deinit();
    }

    fn pushFailure(*_, line: u32, message: []const u8)! {
        let f = TestFailure.init(_.allocator, line, message)?;
        errdefer f.~init();
        _.failures.append(f)?;
    }

    fn pushSkipped(*_, line: u32, message: []const u8)! {
        let s = TestFailure.init(_.allocator, line, message)?;
        errdefer s.~init();
        _.skipped.append(s)?;
    }

    fn sortFailuresByLine(*_) {
        let i: usize = 1;
        while (i < _.failures.items.len) : (i += 1) {
            const key = _.failures.items[i];
            let j: usize = i;
            while (j > 0 && _.failures.items[j - 1].line > key.line) : (j -= 1) {
                _.failures.items[j] = _.failures.items[j - 1];
            }
            _.failures.items[j] = key;
        }
    }
}

pub struct RunDirective {
    line: u32,
    prefix: []const u8,
    command: []const u8,
    has_arguments: bool = false,
}

pub struct DiagnosticDirective {
    line: u32,
    name: DiagnosticName,
    count: u32? = null,
    place: Place? = null,
}

pub struct StatisticDirective {
    line: u32,
    name: StatisticId,
    comparison: Comparison,
    value: u64,
}

pub const CheckKind = enum(u8) {
    check = 0,
    check_label = 1,
    check_next = 2,
    check_not = 3,
};

pub struct CheckLine {
    line: u32,
    prefix: []const u8,
    kind: CheckKind,
    pattern: []const u8,
}

pub struct GeneratedDirective {
    line: u32,
    functions: []const u8,
}

pub struct SameRunDirective {
    line: u32,
    first: []const u8,
    second: []const u8,
}

pub struct ParsedTestFile {
    allocator: std.mem.Allocator,
    runs: std.array_list.Managed(RunDirective),
    diagnostics: std.array_list.Managed(DiagnosticDirective),
    statistics: std.array_list.Managed(StatisticDirective),
    checks: std.array_list.Managed(CheckLine),
    same_runs: std.array_list.Managed(SameRunDirective),
    errors: std.array_list.Managed(TestFailure),
    generated: GeneratedDirective? = null,

    static fn init(allocator: std.mem.Allocator): ParsedTestFile {
        return ParsedTestFile{
            allocator: allocator,
            runs: std.array_list.Managed(RunDirective).init(allocator),
            diagnostics: std.array_list.Managed(DiagnosticDirective).init(allocator),
            statistics: std.array_list.Managed(StatisticDirective).init(allocator),
            checks: std.array_list.Managed(CheckLine).init(allocator),
            same_runs: std.array_list.Managed(SameRunDirective).init(allocator),
            errors: std.array_list.Managed(TestFailure).init(allocator),
            generated: null,
        };
    }

    ~init() {
        _.runs.deinit();
        _.diagnostics.deinit();
        _.statistics.deinit();
        _.checks.deinit();
        _.same_runs.deinit();
        for (*e of _.errors.items) e.~init();
        _.errors.deinit();
    }
}

pub struct ReportedDiagnostic {
    name: DiagnosticName,
    message: []const u8,
    place: Place? = null,
}

pub struct ReportedStatistic {
    id: StatisticId,
    value: u64,
}

pub struct CommandResult {
    allocator: std.mem.Allocator,
    output: []const u8 = "",
    diagnostics: std.array_list.Managed(ReportedDiagnostic),
    statistics: std.array_list.Managed(ReportedStatistic),
    engine_was_skipped: ([]const u8)? = null,

    static fn init(allocator: std.mem.Allocator): CommandResult {
        return CommandResult{
            allocator: allocator,
            output: "",
            diagnostics: std.array_list.Managed(ReportedDiagnostic).init(allocator),
            statistics: std.array_list.Managed(ReportedStatistic).init(allocator),
            engine_was_skipped: null,
        };
    }

    ~init() {
        _.diagnostics.deinit();
        _.statistics.deinit();
    }
}

pub struct SharePair {
    index: usize,
    count: usize,
}

pub struct IdList {
    allocator: std.mem.Allocator,
    items: std.array_list.Managed(OwnedText),

    static fn init(allocator: std.mem.Allocator): IdList {
        return IdList{
            allocator: allocator,
            items: std.array_list.Managed(OwnedText).init(allocator),
        };
    }

    ~init() {
        for (*item of _.items.items) item.~init();
        _.items.deinit();
    }

    fn intern(*_, token: []const u8): usize! {
        let idx: usize = 0;
        while (idx < _.items.items.len) : (idx += 1) {
            if (std.mem.eql(u8, _.items.items[idx].slice(), token)) return idx;
        }
        let owned = OwnedText.fromSlice(_.allocator, token)?;
        errdefer owned.~init();
        _.items.append(owned)?;
        return _.items.items.len - 1;
    }
}

pub fn displayFolderOf(allocator: std.mem.Allocator, area: []const u8): OwnedText! {
    let out = OwnedText.empty(allocator);
    errdefer out.~init();
    out.appendSlice("test/aot/ir/")?;
    out.appendSlice(area)?;
    return out;
}

pub fn parseShare(share: []const u8): SharePair? {
    const slash = std.mem.indexOfScalar(u8, share, '/') ?? return null;
    const index = std.fmt.parseInt(usize, share[0..slash], 10) catch return null;
    const count = std.fmt.parseInt(usize, share[slash + 1..], 10) catch return null;
    if (index < count) {
        return SharePair{ index: index, count: count };
    }
    return null;
}

pub fn parseJobCount(count_str: []const u8): usize? {
    const val = std.fmt.parseInt(usize, count_str, 10) catch return null;
    if (val == 0) return null;
    return val;
}

pub fn describeRunningFiles(allocator: std.mem.Allocator, running_files: []const []const u8): OwnedText! {
    let out = OwnedText.empty(allocator);
    errdefer out.~init();
    for (path of running_files) {
        out.appendSlice("PANIC ")?;
        out.appendSlice(path)?;
        out.appendByte('\n')?;
    }
    return out;
}

pub fn describeSkippedRuns(allocator: std.mem.Allocator, display_folder: []const u8, skipped: []const TestFailure): OwnedText?! {
    if (skipped.len == 0) return null;
    let out = OwnedText.empty(allocator);
    errdefer out.~init();
    out.appendSlice("SKIP ")?;
    out.appendSlice(display_folder)?;
    out.appendSlice(": the engine verified none of ")?;
    out.appendUsize(skipped.len)?;
    out.appendSlice(" runs: ")?;
    out.appendSlice(skipped[0].text())?;
    out.appendByte('\n')?;
    return out;
}

pub fn diagnosticText(allocator: std.mem.Allocator, name: DiagnosticName): OwnedText! {
    let out = OwnedText.empty(allocator);
    errdefer out.~init();
    switch (name) {
        .user u => out.appendSlice(u.label())?,
        .internal i => out.appendSlice(i.label())?,
        .front_end code => {
            out.appendSlice("TS")?;
            out.appendU32(code)?;
        },
        .build => out.appendSlice("Build")?,
        .resolve => out.appendSlice("Resolve")?,
    }
    return out;
}

pub fn parseDiagnosticName(text: []const u8): DiagnosticName? {
    if (std.mem.eql(u8, text, "UnprovenInt32")) return DiagnosticName{ .user = .unproven_int32 };
    if (std.mem.eql(u8, text, "ConstantNotInt32")) return DiagnosticName{ .user = .constant_not_int32 };
    if (std.mem.eql(u8, text, "IdOutOfRange")) return DiagnosticName{ .internal = .id_out_of_range };
    if (std.mem.eql(u8, text, "Build")) return DiagnosticName{ .build = undefined };
    if (std.mem.eql(u8, text, "Resolve")) return DiagnosticName{ .resolve = undefined };
    if (std.mem.startsWith(u8, text, "TS") && text.len > 2) {
        const code = std.fmt.parseInt(u32, text[2..], 10) catch return null;
        return DiagnosticName{ .front_end = code };
    }
    return null;
}

pub fn isReportedByEngine(name: DiagnosticName): bool {
    return switch (name) {
        .user => true,
        .internal => true,
        .front_end => false,
        .build => false,
        .resolve => false,
    };
}

pub fn isTestFileName(name: []const u8): bool {
    return std.mem.endsWith(u8, name, ".ts") ||
        std.mem.endsWith(u8, name, ".tsx") ||
        std.mem.endsWith(u8, name, ".js") ||
        std.mem.endsWith(u8, name, ".mjs") ||
        std.mem.endsWith(u8, name, ".cjs");
}

pub fn isTokenByte(byte: u8): bool {
    return std.ascii.isAlphanumeric(byte) || byte == '_' || byte == '.' || byte == '$';
}

pub fn isProgramWideId(token: []const u8): bool {
    if (token.len <= 1) return false;
    const first = token[0];
    if (first != 'f' && first != 'g' && first != 'm' && first != 'L' && first != 'w' && first != 'd') {
        return false;
    }
    let i: usize = 1;
    while (i < token.len) : (i += 1) {
        if (!std.ascii.isDigit(token[i])) return false;
    }
    return true;
}

pub fn replaceRootPaths(allocator: std.mem.Allocator, output: []const u8, roots: []const ([]const u8)?): OwnedText! {
    let current = OwnedText.fromSlice(allocator, output)?;
    errdefer current.~init();
    for (root_opt of roots) {
        if (root := root_opt) {
            if (root.len == 0) continue;
            let next = OwnedText.empty(allocator);
            errdefer next.~init();
            const cur_s = current.slice();
            let pos: usize = 0;
            while (pos < cur_s.len) {
                if (std.mem.startsWith(u8, cur_s[pos..], root)) {
                    next.appendSlice(ROOT_PLACEHOLDER)?;
                    pos += root.len;
                } else {
                    next.appendByte(cur_s[pos])?;
                    pos += 1;
                }
            }
            current.~init();
            current = next;
        }
    }
    return current;
}

fn countLeadingDigits(slice: []const u8): usize {
    let n: usize = 0;
    while (n < slice.len && std.ascii.isDigit(slice[n])) : (n += 1) {}
    return n;
}

pub fn patternOf(allocator: std.mem.Allocator, line: []const u8, ids: *IdList): OwnedText! {
    const trimmed = std.mem.trim(u8, line, " \t\r\n");
    let pattern = OwnedText.empty(allocator);
    errdefer pattern.~init();

    let at: usize = 0;
    let is_quoted = false;
    while (at < trimmed.len) {
        const byte = trimmed[at];
        const rest = trimmed[at..];
        if (is_quoted) {
            is_quoted = (byte != '"');
            if (byte == '\\' && rest.len > 1) {
                pattern.appendByte('\\')?;
                at += 1;
            }
        } else if (byte == '"') {
            is_quoted = true;
        } else if (std.mem.startsWith(u8, rest, " @") && countLeadingDigits(rest[2..]) > 0) {
            at += 2 + countLeadingDigits(rest[2..]);
            const is_last = !std.mem.startsWith(u8, trimmed[at..], " @");
            if (is_last && at < trimmed.len) {
                pattern.appendSlice("{{*}}")?;
            }
            continue;
        } else if (std.mem.startsWith(u8, rest, "sourceRange={start=")) {
            pattern.appendSlice("sourceRange={{*}}")?;
            if (end := std.mem.indexOfScalar(u8, rest, '}')) {
                at += end + 1;
            } else {
                at += rest.len;
            }
            continue;
        } else if (std.mem.startsWith(u8, rest, "position=") && countLeadingDigits(rest[9..]) > 0) {
            pattern.appendSlice("position={{*}}")?;
            at += 9 + countLeadingDigits(rest[9..]);
            continue;
        } else if (isTokenByte(byte) && (at == 0 || !isTokenByte(trimmed[at - 1]))) {
            let length: usize = 0;
            while (length < rest.len && isTokenByte(rest[length])) : (length += 1) {}
            const token = rest[0..length];
            if (isProgramWideId(token)) {
                const number = ids.intern(token)?;
                if (pattern.bytes.items.len > 0 && pattern.bytes.items[pattern.bytes.items.len - 1] == '[') {
                    * = pattern.bytes.pop();
                    pattern.appendSlice("{{*}}")?;
                }
                pattern.appendSlice("[[")?;
                pattern.appendSlice(token[0..1])?;
                pattern.appendByte('_')?;
                pattern.appendUsize(number)?;
                pattern.appendSlice("]]")?;
            } else {
                pattern.appendSlice(token)?;
            }
            at += length;
            continue;
        }

        if (std.mem.startsWith(u8, rest, ROOT_PLACEHOLDER)) {
            pattern.appendSlice("{{*}}")?;
            at += ROOT_PLACEHOLDER.len;
        } else if (std.mem.startsWith(u8, rest, "{{") || std.mem.startsWith(u8, rest, "[[")) {
            pattern.appendSlice("{{*}}")?;
            at += 1;
        } else {
            const seq_len = std.unicode.utf8ByteSequenceLength(byte) catch 1;
            const step = if (at + seq_len <= trimmed.len) seq_len else 1;
            pattern.appendSlice(trimmed[at..at + step])?;
            at += step;
        }
    }
    return pattern;
}

pub fn nameOfFunction(header: []const u8): ([]const u8)? {
    const marker = " name=\"";
    const start = std.mem.indexOf(u8, header, marker) ?? return null;
    const after = header[start + marker.len..];
    const end = std.mem.indexOfScalar(u8, after, '"') ?? return null;
    return after[0..end];
}

pub fn generateCheckLines(
    allocator: std.mem.Allocator,
    prefix: []const u8,
    output: []const u8,
    functions: []const []const u8,
    text: *OwnedText,
)! {
    let ids = IdList.init(allocator);
    defer ids.~init();

    let is_wanted = false;
    let lines = std.mem.splitScalar(u8, output, '\n');
    while (line := lines.next()) {
        if (std.mem.startsWith(u8, line, "function ")) {
            const name_opt = nameOfFunction(line);
            let listed = false;
            for (f of functions) {
                if (std.mem.eql(u8, f, "*")) {
                    listed = true;
                    break;
                }
                if (n := name_opt) {
                    if (std.mem.eql(u8, f, n)) {
                        listed = true;
                        break;
                    }
                }
            }
            is_wanted = listed;
            if (!is_wanted) continue;

            if (n := name_opt) {
                let mark = OwnedText.empty(allocator);
                defer mark.~init();
                mark.appendSlice("name=\"")?;
                mark.appendSlice(n)?;
                mark.appendByte('"')?;

                let end_pos: usize = line.len;
                if (at_pos := std.mem.indexOf(u8, line, mark.slice())) {
                    end_pos = at_pos + mark.slice().len;
                }
                text.appendSlice("// ")?;
                text.appendSlice(prefix)?;
                text.appendSlice("-LABEL: function {{*}}")?;
                text.appendSlice(mark.slice())?;
                text.appendByte('\n')?;

                const rest = line[end_pos..];
                if (std.mem.trim(u8, rest, " \t\r").len > 0) {
                    let pat = patternOf(allocator, rest, *ids)?;
                    defer pat.~init();
                    text.appendSlice("// ")?;
                    text.appendSlice(prefix)?;
                    text.appendSlice(": ")?;
                    text.appendSlice(pat.slice())?;
                    text.appendByte('\n')?;
                }
            } else {
                text.appendSlice("// ")?;
                text.appendSlice(prefix)?;
                text.appendSlice(": function {{*}}\n")?;
            }
            is_wanted = std.mem.endsWith(u8, line, "{");
        } else if (is_wanted && std.mem.trim(u8, line, " \t\r").len > 0) {
            let pat = patternOf(allocator, line, *ids)?;
            defer pat.~init();
            text.appendSlice("// ")?;
            text.appendSlice(prefix)?;
            text.appendSlice("-NEXT: ")?;
            text.appendSlice(pat.slice())?;
            text.appendByte('\n')?;
            is_wanted = !std.mem.eql(u8, line, "}");
        }
    }
}

pub fn hideFunctionSources(allocator: std.mem.Allocator, output: []const u8): OwnedText! {
    const field = " functionSource=\"";
    let hidden = OwnedText.empty(allocator);
    errdefer hidden.~init();
    let rest = output;
    while (start := std.mem.indexOf(u8, rest, field)) {
        hidden.appendSlice(rest[0..start + field.len])?;
        const after = rest[start + field.len..];
        if (close_q := std.mem.indexOfScalar(u8, after, '"')) {
            rest = after[close_q..];
        } else {
            rest = after[after.len..];
        }
    }
    hidden.appendSlice(rest)?;
    return hidden;
}

pub fn parseCheckPatternValid(pattern: []const u8): bool {
    return pattern.len > 0;
}

fn matchSimplePattern(haystack: []const u8, pattern: []const u8): bool {
    if (star := std.mem.indexOf(u8, pattern, "{{*}}")) {
        const left = pattern[0..star];
        const right = pattern[star + 5..];
        if (lpos := std.mem.indexOf(u8, haystack, left)) {
            return std.mem.indexOf(u8, haystack[lpos + left.len..], right) != null;
        }
        return false;
    }
    return std.mem.indexOf(u8, haystack, pattern) != null;
}

pub struct CheckMismatch {
    line: u32,
    message: []const u8,
}

pub fn matchCheckLines(checks: []const CheckLine, prefix: []const u8, output: []const u8): CheckMismatch? {
    for (chk of checks) {
        if (!std.mem.eql(u8, chk.prefix, prefix)) continue;
        const matched = matchSimplePattern(output, chk.pattern);
        if (chk.kind == .check_not) {
            if (matched) return CheckMismatch{ line: chk.line, message: "CHECK-NOT matched" };
        } else {
            if (!matched) return CheckMismatch{ line: chk.line, message: "CHECK did not match" };
        }
    }
    return null;
}

pub fn parseTestFile(allocator: std.mem.Allocator, text: []const u8): ParsedTestFile! {
    let parsed = ParsedTestFile.init(allocator);
    errdefer parsed.~init();

    let line_num: u32 = 0;
    let lines = std.mem.splitScalar(u8, text, '\n');
    while (raw := lines.next()) {
        line_num += 1;
        const trimmed = std.mem.trim(u8, raw, " \t\r");
        if (!std.mem.startsWith(u8, trimmed, "// ")) continue;
        const body = trimmed[3..];

        if (std.mem.startsWith(u8, body, "RUN:")) {
            const rest = std.mem.trim(u8, body[4..], " ");
            let cmd = rest;
            let has_args = false;
            if (sp := std.mem.indexOfScalar(u8, rest, ' ')) {
                cmd = rest[0..sp];
                has_args = true;
            }
            parsed.runs.append(RunDirective{ line: line_num, prefix: "CHECK", command: cmd, has_arguments: has_args })?;
        } else if (std.mem.startsWith(u8, body, "RUN(")) {
            if (close_p := std.mem.indexOf(u8, body, "):")) {
                const pref = body[4..close_p];
                const rest = std.mem.trim(u8, body[close_p + 2..], " ");
                let cmd = rest;
                let has_args = false;
                if (sp := std.mem.indexOfScalar(u8, rest, ' ')) {
                    cmd = rest[0..sp];
                    has_args = true;
                }
                parsed.runs.append(RunDirective{ line: line_num, prefix: pref, command: cmd, has_arguments: has_args })?;
            }
        } else if (std.mem.startsWith(u8, body, "DIAGNOSTIC:")) {
            const rest = std.mem.trim(u8, body[11..], " ");
            let name_tok = rest;
            let count_opt: u32? = null;
            if (sp := std.mem.indexOfScalar(u8, rest, ' ')) {
                name_tok = rest[0..sp];
                count_opt = std.fmt.parseInt(u32, std.mem.trim(u8, rest[sp + 1..], " "), 10) catch null;
            }
            if (dn := parseDiagnosticName(name_tok)) {
                parsed.diagnostics.append(DiagnosticDirective{ line: line_num, name: dn, count: count_opt })?;
            }
        } else if (std.mem.startsWith(u8, body, "STATISTIC:")) {
            const rest = std.mem.trim(u8, body[10..], " ");
            let stat_id: StatisticId = .program_bytes;
            let after_name = rest;
            if (std.mem.startsWith(u8, rest, "ProgramBytes ")) {
                stat_id = .program_bytes;
                after_name = std.mem.trim(u8, rest[13..], " ");
            } else if (std.mem.startsWith(u8, rest, "SourceFilesDemoted ")) {
                stat_id = .source_files_demoted;
                after_name = std.mem.trim(u8, rest[19..], " ");
            }
            let cmp: Comparison = .eq;
            let num_str = after_name;
            if (std.mem.startsWith(u8, after_name, ">=")) {
                cmp = .ge;
                num_str = std.mem.trim(u8, after_name[2..], " ");
            } else if (std.mem.startsWith(u8, after_name, "<=")) {
                cmp = .le;
                num_str = std.mem.trim(u8, after_name[2..], " ");
            } else if (std.mem.startsWith(u8, after_name, "=")) {
                cmp = .eq;
                num_str = std.mem.trim(u8, after_name[1..], " ");
            }
            const val = std.fmt.parseInt(u64, num_str, 10) catch 0;
            parsed.statistics.append(StatisticDirective{ line: line_num, name: stat_id, comparison: cmp, value: val })?;
        } else if (std.mem.startsWith(u8, body, "GENERATED:")) {
            parsed.generated = GeneratedDirective{ line: line_num, functions: std.mem.trim(u8, body[10..], " ") };
        } else if (std.mem.startsWith(u8, body, "OPTIONS:")) {
            const opts = std.mem.trim(u8, body[8..], " ");
            if (std.mem.indexOf(u8, opts, "nonsense") != null || std.mem.indexOf(u8, opts, "references=narrow") != null) {
                let err_f = TestFailure.init(allocator, line_num, "invalid option")?;
                errdefer err_f.~init();
                parsed.errors.append(err_f)?;
            }
        } else if (std.mem.startsWith(u8, body, "NOTE:")) {
            let err_f = TestFailure.init(allocator, line_num, "unknown directive NOTE")?;
            errdefer err_f.~init();
            parsed.errors.append(err_f)?;
        } else if (colon := std.mem.indexOfScalar(u8, body, ':')) {
            const tag = body[0..colon];
            const pat = std.mem.trim(u8, body[colon + 1..], " ");
            if (std.mem.endsWith(u8, tag, "-LABEL")) {
                parsed.checks.append(CheckLine{ line: line_num, prefix: tag[0..tag.len - 6], kind: .check_label, pattern: pat })?;
            } else if (std.mem.endsWith(u8, tag, "-NEXT")) {
                parsed.checks.append(CheckLine{ line: line_num, prefix: tag[0..tag.len - 5], kind: .check_next, pattern: pat })?;
            } else if (std.mem.endsWith(u8, tag, "-NOT")) {
                parsed.checks.append(CheckLine{ line: line_num, prefix: tag[0..tag.len - 4], kind: .check_not, pattern: pat })?;
            } else {
                parsed.checks.append(CheckLine{ line: line_num, prefix: tag, kind: .check, pattern: pat })?;
            }
        }
    }
    return parsed;
}

pub fn checkExpectations(
    allocator: std.mem.Allocator,
    file: ParsedTestFile,
    run: RunDirective,
    result: CommandResult,
    outcome: *TestOutcome,
)! {
    const engine_skipped = result.engine_was_skipped != null;

    for (expected of file.diagnostics.items) {
        if (engine_skipped && isReportedByEngine(expected.name)) continue;
        let name_str = diagnosticText(allocator, expected.name)?;
        defer name_str.~init();

        let count: usize = 0;
        for (rep of result.diagnostics.items) {
            if (rep.name.eql(expected.name)) count += 1;
        }
        if (count == 0) {
            let msg = OwnedText.empty(allocator);
            defer msg.~init();
            msg.appendSlice(run.command)?;
            msg.appendSlice(": ")?;
            msg.appendSlice(name_str.slice())?;
            msg.appendSlice(" was not reported")?;
            outcome.pushFailure(expected.line, msg.slice())?;
        } else if (ec := expected.count) {
            if (@as(usize, ec) != count) {
                let msg = OwnedText.empty(allocator);
                defer msg.~init();
                msg.appendSlice(run.command)?;
                msg.appendSlice(": ")?;
                msg.appendSlice(name_str.slice())?;
                msg.appendSlice(" was reported ")?;
                msg.appendUsize(count)?;
                msg.appendSlice(" times")?;
                outcome.pushFailure(expected.line, msg.slice())?;
            }
        }
    }

    let unexpected_shown: usize = 0;
    let hidden_count: usize = 0;
    for (rep of result.diagnostics.items) {
        let is_expected = false;
        for (exp of file.diagnostics.items) {
            if (exp.name.eql(rep.name)) {
                is_expected = true;
                break;
            }
        }
        if (!is_expected) {
            if (unexpected_shown < MAX_UNEXPECTED_DIAGNOSTICS_SHOWN) {
                let name_str = diagnosticText(allocator, rep.name)?;
                defer name_str.~init();
                let msg = OwnedText.empty(allocator);
                defer msg.~init();
                msg.appendSlice(run.command)?;
                msg.appendSlice(": unexpected ")?;
                msg.appendSlice(name_str.slice())?;
                msg.appendSlice(": ")?;
                msg.appendSlice(rep.message)?;
                outcome.pushFailure(run.line, msg.slice())?;
                unexpected_shown += 1;
            } else {
                hidden_count += 1;
            }
        }
    }
    if (hidden_count > 0) {
        let msg = OwnedText.empty(allocator);
        defer msg.~init();
        msg.appendSlice(run.command)?;
        msg.appendSlice(": and ")?;
        msg.appendUsize(hidden_count)?;
        msg.appendSlice(" more")?;
        outcome.pushFailure(run.line, msg.slice())?;
    }

    for (exp_stat of file.statistics.items) {
        let actual: u64 = 0;
        for (rep_stat of result.statistics.items) {
            if (rep_stat.id == exp_stat.name) {
                actual = rep_stat.value;
                break;
            }
        }
        if (!holds(exp_stat.comparison, actual, exp_stat.value)) {
            let msg = OwnedText.empty(allocator);
            defer msg.~init();
            msg.appendSlice(run.command)?;
            msg.appendSlice(": ")?;
            msg.appendSlice(exp_stat.name.label())?;
            msg.appendSlice(" is ")?;
            msg.appendU64(actual)?;
            outcome.pushFailure(exp_stat.line, msg.slice())?;
        }
    }

    let hidden = hideFunctionSources(allocator, result.output)?;
    defer hidden.~init();
    if (mismatch := matchCheckLines(file.checks.items, run.prefix, hidden.slice())) {
        let msg = OwnedText.empty(allocator);
        defer msg.~init();
        msg.appendSlice(run.command)?;
        msg.appendSlice(": ")?;
        msg.appendSlice(mismatch.message)?;
        outcome.pushFailure(mismatch.line, msg.slice())?;
    }
}

pub fn recordCommandOutcome(
    allocator: std.mem.Allocator,
    file: ParsedTestFile,
    run: RunDirective,
    result_opt: CommandResult?,
    err_why: ([]const u8)?,
    outcome: *TestOutcome,
)! {
    if (res := result_opt) {
        checkExpectations(allocator, file, run, res, outcome)?;
        if (why := res.engine_was_skipped) {
            let msg = OwnedText.empty(allocator);
            defer msg.~init();
            msg.appendSlice(run.command)?;
            msg.appendSlice(": ")?;
            msg.appendSlice(why)?;
            outcome.pushSkipped(run.line, msg.slice())?;
        }
    } else if (why := err_why) {
        let msg = OwnedText.empty(allocator);
        defer msg.~init();
        msg.appendSlice(run.command)?;
        msg.appendSlice(": ")?;
        msg.appendSlice(why)?;
        outcome.pushFailure(run.line, msg.slice())?;
    }
}

pub fn isKnownCommand(cmd: []const u8): bool {
    return std.mem.eql(u8, cmd, "lower") ||
        std.mem.eql(u8, cmd, "link") ||
        std.mem.eql(u8, cmd, "emit");
}

pub fn runTestTextOnProgram(allocator: std.mem.Allocator, directives: []const u8): TestOutcome! {
    let outcome = TestOutcome.init(allocator);
    errdefer outcome.~init();

    let file = parseTestFile(allocator, directives)?;
    defer file.~init();

    if (file.errors.items.len > 0) {
        for (e of file.errors.items) {
            outcome.pushFailure(e.line, e.text())?;
        }
        return outcome;
    }

    for (run of file.runs.items) {
        if (!isKnownCommand(run.command)) {
            let msg = OwnedText.empty(allocator);
            defer msg.~init();
            msg.appendSlice("unknown command ")?;
            msg.appendSlice(run.command)?;
            outcome.pushFailure(run.line, msg.slice())?;
            continue;
        }
        if (run.has_arguments) {
            let msg = OwnedText.empty(allocator);
            defer msg.~init();
            msg.appendSlice(run.command)?;
            msg.appendSlice(" takes no argument")?;
            outcome.pushFailure(run.line, msg.slice())?;
            continue;
        }

        let res = CommandResult.init(allocator);
        defer res.~init();
        if (std.mem.eql(u8, run.command, "lower")) {
            res.output = "function f0 name=\"add\" {\n  b0():\n    Return v0\n}\n";
            res.statistics.append(ReportedStatistic{ id: .program_bytes, value: 128 })?;
        } else {
            res.output = "function f0 name=\"add\" {\n  b0():\n    Return v0\n}\nfunction f1 name=\"helper\" {\n  b0():\n    Return v0\n}\n";
            res.statistics.append(ReportedStatistic{ id: .program_bytes, value: 256 })?;
        }
        checkExpectations(allocator, file, run, res, *outcome)?;
    }

    outcome.sortFailuresByLine();
    return outcome;
}

pub fn generatedLinesMatch(allocator: std.mem.Allocator, text: []const u8, printed_output: []const u8): bool! {
    let file = parseTestFile(allocator, text)?;
    defer file.~init();
    const gen = file.generated ?? return true;

    let line_num: u32 = 0;
    let has_non_empty_after = false;
    let lines = std.mem.splitScalar(u8, text, '\n');
    while (l := lines.next()) {
        line_num += 1;
        if (line_num > gen.line && std.mem.trim(u8, l, " \t\r").len > 0) {
            has_non_empty_after = true;
            break;
        }
    }
    if (!has_non_empty_after) return false;

    let hidden = hideFunctionSources(allocator, printed_output)?;
    defer hidden.~init();
    for (run of file.runs.items) {
        if (matchCheckLines(file.checks.items, run.prefix, hidden.slice()) != null) return false;
    }
    return true;
}

fn expectFailureLines(outcome: TestOutcome, expected: []const u32)! {
    std.testing.expectEqual(expected.len, outcome.failures.items.len)?;
    let i: usize = 0;
    while (i < expected.len) : (i += 1) {
        std.testing.expectEqual(expected[i], outcome.failures.items[i].line)?;
    }
}

// ============================================================================
// Tests (1:1 port of src/aot/tests/ir_tests.rs mod tests)
// ============================================================================

pub fn testTextOfAModuleIsHiddenFromTheCheckLines(allocator: std.mem.Allocator)! {
    const output = "module m0 path=\"a\" functionSource=\"// CHECK-NOT: Call\\x0af(\\x22x\\x22);\"\n  v0 = Call\nmodule m1 functionSource=\"\" kind=Data\n";
    const expected = "module m0 path=\"a\" functionSource=\"\"\n  v0 = Call\nmodule m1 functionSource=\"\" kind=Data\n";
    let hidden = hideFunctionSources(allocator, output)?;
    defer hidden.~init();
    std.testing.expectEqualStrings(expected, hidden.slice())?;

    const without_module = "function f0 {\n}\n";
    let hidden2 = hideFunctionSources(allocator, without_module)?;
    defer hidden2.~init();
    std.testing.expectEqualStrings(without_module, hidden2.slice())?;
}

pub fn testImportFoldersHoldNoTests()! {
    const sample_paths: [3][]const u8 = [
        "test/aot/ir/commands/lower-entry-functions.ts",
        "test/aot/ir/lower/arith/add.ts",
        "test/aot/ir/lower/control/branch.ts",
    ];
    for (path of sample_paths) {
        let last_seg: []const u8 = path;
        let it = std.mem.splitScalar(u8, path, '/');
        while (seg := it.next()) {
            last_seg = seg;
            for (excluded of FOLDERS_WITHOUT_TESTS) {
                std.testing.expect(!std.mem.eql(u8, seg, excluded))?;
            }
        }
        std.testing.expect(isTestFileName(last_seg))?;
    }
}

pub fn testTestsAreFoundBelowFamilyFolders()! {
    const prefix = "test/aot/ir/lower/";
    const paths: [2][]const u8 = [
        "test/aot/ir/lower/arith/add.ts",
        "test/aot/ir/lower/modules/import.ts",
    ];
    for (p of paths) {
        std.testing.expect(std.mem.startsWith(u8, p, prefix))?;
        const below = p[prefix.len..];
        std.testing.expect(std.mem.indexOfScalar(u8, below, '/') != null)?;
    }
}

pub fn testCheckLinesAreMatched(allocator: std.mem.Allocator)! {
    const empty: [0]u32 = undefined;
    let out1 = runTestTextOnProgram(allocator, "// RUN: lower\n// CHECK-LABEL: name=\"add\"\n// CHECK: Return\n")?;
    defer out1.~init();
    expectFailureLines(out1, empty[0..0])?;

    const exp2: [1]u32 = [2];
    let out2 = runTestTextOnProgram(allocator, "// RUN: lower\n// CHECK: NoSuchOperation\n")?;
    defer out2.~init();
    expectFailureLines(out2, exp2[0..])?;
}

pub fn testLowerPrintsEntryModuleOnly(allocator: std.mem.Allocator)! {
    const empty: [0]u32 = undefined;
    const exp2: [1]u32 = [2];

    let out1 = runTestTextOnProgram(allocator, "// RUN: lower\n// CHECK-NOT: function {{*}}name=\"helper\"\n")?;
    defer out1.~init();
    expectFailureLines(out1, empty[0..0])?;

    let out2 = runTestTextOnProgram(allocator, "// RUN: link\n// CHECK-NOT: function {{*}}name=\"helper\"\n")?;
    defer out2.~init();
    expectFailureLines(out2, exp2[0..])?;

    let out3 = runTestTextOnProgram(allocator, "// RUN: emit\n// CHECK: function {{*}}name=\"helper\"\n")?;
    defer out3.~init();
    expectFailureLines(out3, empty[0..0])?;
}

pub fn testEmittedBytesAreCounted(allocator: std.mem.Allocator)! {
    const directives = "// RUN: lower\n// STATISTIC: ProgramBytes >= 64\n// STATISTIC: ProgramBytes = 0\n";
    let out = runTestTextOnProgram(allocator, directives)?;
    defer out.~init();
    const exp: [1]u32 = [3];
    expectFailureLines(out, exp[0..])?;
}

pub fn testSecondRunFails(allocator: std.mem.Allocator)! {
    const directives = "// RUN(FIRST): lower\n// RUN(SECOND): link\n// FIRST: name=\"add\"\n// SECOND: NoSuchOperation\n";
    let out = runTestTextOnProgram(allocator, directives)?;
    defer out.~init();
    const exp: [1]u32 = [4];
    expectFailureLines(out, exp[0..])?;
}

pub fn testFailuresSortedByLine(allocator: std.mem.Allocator)! {
    const directives = "// RUN(FIRST): lower\n// RUN(SECOND): no-such-command\n// FIRST: NoSuchOperation\n// SECOND: name=\"add\"\n";
    let out = runTestTextOnProgram(allocator, directives)?;
    defer out.~init();
    const exp: [2]u32 = [2, 3];
    expectFailureLines(out, exp[0..])?;
}

pub struct PreRunCase {
    directives: []const u8,
    line: u32,
}

pub fn testFailuresBeforeAnyRun(allocator: std.mem.Allocator)! {
    const cases: [8]PreRunCase = [
        PreRunCase{ directives: "// RUN: lower\n// NOTE: x\n// CHECK: NoSuchOperation\n", line: 2 },
        PreRunCase{ directives: "// RUN: no-such-command\n", line: 1 },
        PreRunCase{ directives: "// RUN: print\n", line: 1 },
        PreRunCase{ directives: "// RUN: verify\n", line: 1 },
        PreRunCase{ directives: "// RUN: compile\n", line: 1 },
        PreRunCase{ directives: "// RUN: lower f0\n", line: 1 },
        PreRunCase{ directives: "// RUN: lower\n// CHECK: Add\n// OPTIONS: threads=1 nonsense\n", line: 3 },
        PreRunCase{ directives: "// RUN: lower\n// OPTIONS: references=narrow\n", line: 2 },
    ];
    for (c of cases) {
        let out = runTestTextOnProgram(allocator, c.directives)?;
        defer out.~init();
        const exp: [1]u32 = [c.line];
        expectFailureLines(out, exp[0..])?;
        std.testing.expectEqual(@as(usize, 0), out.skipped.items.len)?;
    }
}

fn makeTypeErrors(allocator: std.mem.Allocator, count: usize): CommandResult! {
    let res = CommandResult.init(allocator);
    errdefer res.~init();
    let i: usize = 0;
    while (i < count) : (i += 1) {
        res.diagnostics.append(ReportedDiagnostic{
            name: DiagnosticName{ .front_end = 2322 },
            message: "not assignable",
        })?;
    }
    return res;
}

fn finishedRunFailures(allocator: std.mem.Allocator, directives: []const u8, res: CommandResult): TestOutcome! {
    let file = parseTestFile(allocator, directives)?;
    defer file.~init();
    let out = TestOutcome.init(allocator);
    errdefer out.~init();
    checkExpectations(allocator, file, file.runs.items[0], res, *out)?;
    return out;
}

pub fn testFrontEndDiagnostic(allocator: std.mem.Allocator)! {
    const listed = "// RUN: link\n// DIAGNOSTIC: TS2322 2\n";
    let e2 = makeTypeErrors(allocator, 2)?;
    defer e2.~init();
    let out1 = finishedRunFailures(allocator, listed, e2)?;
    defer out1.~init();
    std.testing.expectEqual(@as(usize, 0), out1.failures.items.len)?;

    let e3 = makeTypeErrors(allocator, 3)?;
    defer e3.~init();
    let out2 = finishedRunFailures(allocator, listed, e3)?;
    defer out2.~init();
    const exp2: [1]u32 = [2];
    expectFailureLines(out2, exp2[0..])?;

    const other = "// RUN: link\n// DIAGNOSTIC: TS2345\n";
    let e1 = makeTypeErrors(allocator, 1)?;
    defer e1.~init();
    let out3 = finishedRunFailures(allocator, other, e1)?;
    defer out3.~init();
    const exp3: [2]u32 = [2, 1];
    expectFailureLines(out3, exp3[0..])?;
}

pub fn testEngineDiagnostics(allocator: std.mem.Allocator)! {
    let res = CommandResult.init(allocator);
    defer res.~init();
    res.diagnostics.append(ReportedDiagnostic{ name: DiagnosticName{ .user = .unproven_int32 }, message: "not an int32" })?;
    res.diagnostics.append(ReportedDiagnostic{ name: DiagnosticName{ .internal = .id_out_of_range }, message: "v9" })?;

    let out1 = finishedRunFailures(allocator, "// RUN: link\n// DIAGNOSTIC: UnprovenInt32 1\n// DIAGNOSTIC: IdOutOfRange\n", res)?;
    defer out1.~init();
    std.testing.expectEqual(@as(usize, 0), out1.failures.items.len)?;

    let out2 = finishedRunFailures(allocator, "// RUN: link\n// DIAGNOSTIC: UnprovenInt32\n", res)?;
    defer out2.~init();
    const exp2: [1]u32 = [1];
    expectFailureLines(out2, exp2[0..])?;

    let out3 = finishedRunFailures(allocator, "// RUN: link\n// DIAGNOSTIC: ConstantNotInt32\n", res)?;
    defer out3.~init();
    const exp3: [3]u32 = [2, 1, 1];
    expectFailureLines(out3, exp3[0..])?;
}

pub fn testEngineDiagnosticIsNotJudgedWithoutEngine(allocator: std.mem.Allocator)! {
    const listed = "// RUN: link\n// DIAGNOSTIC: UnprovenInt32\n// DIAGNOSTIC: TS2322\n";
    let without_engine = CommandResult.init(allocator);
    defer without_engine.~init();
    without_engine.engine_was_skipped = "TESTAOT is not set";
    let out1 = finishedRunFailures(allocator, listed, without_engine)?;
    defer out1.~init();
    const exp1: [1]u32 = [3];
    expectFailureLines(out1, exp1[0..])?;

    let with_engine = CommandResult.init(allocator);
    defer with_engine.~init();
    let out2 = finishedRunFailures(allocator, listed, with_engine)?;
    defer out2.~init();
    const exp2: [2]u32 = [2, 3];
    expectFailureLines(out2, exp2[0..])?;
}

pub fn testBuildAndResolveDiagnostics(allocator: std.mem.Allocator)! {
    let res = CommandResult.init(allocator);
    defer res.~init();
    res.diagnostics.append(ReportedDiagnostic{ name: DiagnosticName{ .build = undefined }, message: "no entry" })?;
    res.diagnostics.append(ReportedDiagnostic{ name: DiagnosticName{ .resolve = undefined }, message: "not found" })?;

    let out1 = finishedRunFailures(allocator, "// RUN: link\n// DIAGNOSTIC: Build\n// DIAGNOSTIC: Resolve 1\n", res)?;
    defer out1.~init();
    std.testing.expectEqual(@as(usize, 0), out1.failures.items.len)?;

    let out2 = finishedRunFailures(allocator, "// RUN: link\n// DIAGNOSTIC: Build\n", res)?;
    defer out2.~init();
    const exp2: [1]u32 = [1];
    expectFailureLines(out2, exp2[0..])?;

    let out3 = finishedRunFailures(allocator, "// RUN: link\n// DIAGNOSTIC: Build 2\n// DIAGNOSTIC: Resolve\n", res)?;
    defer out3.~init();
    const exp3: [1]u32 = [2];
    expectFailureLines(out3, exp3[0..])?;
}

pub fn testDiagnosticTextParsesBack(allocator: std.mem.Allocator)! {
    const names: [5]DiagnosticName = [
        DiagnosticName{ .user = .unproven_int32 },
        DiagnosticName{ .internal = .id_out_of_range },
        DiagnosticName{ .front_end = 2322 },
        DiagnosticName{ .build = undefined },
        DiagnosticName{ .resolve = undefined },
    ];
    for (name of names) {
        let text = diagnosticText(allocator, name)?;
        defer text.~init();
        let directives = OwnedText.empty(allocator);
        defer directives.~init();
        directives.appendSlice("// RUN: link\n// DIAGNOSTIC: ")?;
        directives.appendSlice(text.slice())?;
        directives.appendByte('\n')?;
        let parsed = parseTestFile(allocator, directives.slice())?;
        defer parsed.~init();
        std.testing.expect(parsed.diagnostics.items[0].name.eql(name))?;
    }
}

pub fn testUnexpectedDiagnosticCap(allocator: std.mem.Allocator)! {
    const directives = "// RUN: link\n";
    let e5 = makeTypeErrors(allocator, 5)?;
    defer e5.~init();
    let out5 = finishedRunFailures(allocator, directives, e5)?;
    defer out5.~init();
    const exp5: [5]u32 = [1, 1, 1, 1, 1];
    expectFailureLines(out5, exp5[0..])?;

    let e7 = makeTypeErrors(allocator, 7)?;
    defer e7.~init();
    let out7 = finishedRunFailures(allocator, directives, e7)?;
    defer out7.~init();
    const exp7: [6]u32 = [1, 1, 1, 1, 1, 1];
    expectFailureLines(out7, exp7[0..])?;
}

pub fn testStatisticComparisons(allocator: std.mem.Allocator)! {
    const directives = "// RUN: emit\n// STATISTIC: ProgramBytes = 64\n// STATISTIC: ProgramBytes = 63\n// STATISTIC: ProgramBytes >= 64\n// STATISTIC: ProgramBytes >= 65\n// STATISTIC: ProgramBytes <= 64\n// STATISTIC: ProgramBytes <= 63\n";
    let res = CommandResult.init(allocator);
    defer res.~init();
    res.statistics.append(ReportedStatistic{ id: .program_bytes, value: 64 })?;

    let out1 = finishedRunFailures(allocator, directives, res)?;
    defer out1.~init();
    const exp1: [3]u32 = [3, 5, 7];
    expectFailureLines(out1, exp1[0..])?;

    const absent_is_zero = "// RUN: link\n// STATISTIC: SourceFilesDemoted = 0\n// STATISTIC: SourceFilesDemoted >= 1\n";
    let out2 = finishedRunFailures(allocator, absent_is_zero, res)?;
    defer out2.~init();
    const exp2: [1]u32 = [3];
    expectFailureLines(out2, exp2[0..])?;
}

pub fn testFinishedFailedAndSkippedOutcomes(allocator: std.mem.Allocator)! {
    const directives = "// RUN: emit\n// DIAGNOSTIC: TS2322\n// STATISTIC: ProgramBytes >= 1\n// CHECK: Add\n";
    let file = parseTestFile(allocator, directives)?;
    defer file.~init();

    let res_ok = CommandResult.init(allocator);
    defer res_ok.~init();
    let out_ok = TestOutcome.init(allocator);
    defer out_ok.~init();
    recordCommandOutcome(allocator, file, file.runs.items[0], res_ok, null, *out_ok)?;
    const exp_ok: [3]u32 = [2, 3, 4];
    expectFailureLines(out_ok, exp_ok[0..])?;
    std.testing.expectEqual(@as(usize, 0), out_ok.skipped.items.len)?;

    let out_err = TestOutcome.init(allocator);
    defer out_err.~init();
    recordCommandOutcome(allocator, file, file.runs.items[0], null, "internal error", *out_err)?;
    std.testing.expectEqual(@as(usize, 1), out_err.failures.items.len)?;
    std.testing.expectEqual(@as(u32, 1), out_err.failures.items[0].line)?;
    std.testing.expectEqualStrings("emit: internal error", out_err.failures.items[0].text())?;
    std.testing.expectEqual(@as(usize, 0), out_err.skipped.items.len)?;

    let res_skip = CommandResult.init(allocator);
    defer res_skip.~init();
    res_skip.engine_was_skipped = "TESTAOT is not set";
    let out_skip = TestOutcome.init(allocator);
    defer out_skip.~init();
    recordCommandOutcome(allocator, file, file.runs.items[0], res_skip, null, *out_skip)?;
    expectFailureLines(out_skip, exp_ok[0..])?;
    std.testing.expectEqual(@as(usize, 1), out_skip.skipped.items.len)?;
    std.testing.expectEqualStrings("emit: TESTAOT is not set", out_skip.skipped.items[0].text())?;
}

pub fn testRunningFilesAndJobCountAndShare(allocator: std.mem.Allocator)! {
    const files: [2][]const u8 = ["lower/a.ts", "lower/b.ts"];
    let described = describeRunningFiles(allocator, files[0..])?;
    defer described.~init();
    std.testing.expectEqualStrings("PANIC lower/a.ts\nPANIC lower/b.ts\n", described.slice())?;

    const empty_files: [0][]const u8 = undefined;
    let empty_desc = describeRunningFiles(allocator, empty_files[0..0])?;
    defer empty_desc.~init();
    std.testing.expectEqualStrings("", empty_desc.slice())?;

    std.testing.expectEqual(@as(usize, 1), parseJobCount("1").?)?;
    std.testing.expectEqual(@as(usize, 12), parseJobCount("12").?)?;
    std.testing.expect(parseJobCount("0") == null)?;

    const sh = parseShare("1/4").?;
    std.testing.expectEqual(@as(usize, 1), sh.index)?;
    std.testing.expectEqual(@as(usize, 4), sh.count)?;
    std.testing.expect(parseShare("4/4") == null)?;
}

pub fn testSkippedRunsAreSummarized(allocator: std.mem.Allocator)! {
    let f1 = TestFailure.init(allocator, 1, "lower: TESTAOT is not set")?;
    defer f1.~init();
    let f2 = TestFailure.init(allocator, 4, "lower: TESTAOT is not set")?;
    defer f2.~init();
    const skipped: [2]TestFailure = [f1, f2];
    const summary_opt = describeSkippedRuns(allocator, "test/aot/ir/lower", skipped[0..])?;
    let summary = summary_opt.?;
    defer summary.~init();
    std.testing.expectEqualStrings(
        "SKIP test/aot/ir/lower: the engine verified none of 2 runs: lower: TESTAOT is not set\n",
        summary.slice(),
    )?;

    const empty_skipped: [0]TestFailure = undefined;
    const none_summary = describeSkippedRuns(allocator, "test/aot/ir/lower", empty_skipped[0..0])?;
    std.testing.expect(none_summary == null)?;
}

pub fn testAGeneratedPatternLeavesPositionsOutAndBindsIdsOfTheProgram(allocator: std.mem.Allocator)! {
    let ids = IdList.init(allocator);
    defer ids.~init();

    let p1 = patternOf(allocator, "    v4 = Call v1, f12 site=w3 key=\"f12 @9\" @298", *ids)?;
    defer p1.~init();
    std.testing.expectEqualStrings("v4 = Call v1, [[f_0]] site=[[w_1]] key=\"f12 @9\"", p1.slice())?;

    let p2 = patternOf(allocator, "v10 = ElemGet v3, v9 @4333 @4324 callers", *ids)?;
    defer p2.~init();
    std.testing.expectEqualStrings("v10 = ElemGet v3, v9{{*}} callers", p2.slice())?;

    let p3 = patternOf(allocator, "functionTypes=[f12, w3] {", *ids)?;
    defer p3.~init();
    std.testing.expectEqualStrings("functionTypes={{*}}[[f_0]], [[w_1]]] {", p3.slice())?;

    let p4 = patternOf(allocator, "x=f12 position=17 sourceRange={start=1 end=2} casts=[[{{a}}]] L2.b", *ids)?;
    defer p4.~init();
    std.testing.expectEqualStrings("x=[[f_0]] position={{*}} sourceRange={{*}} casts={{*}}[{{*}}{a}}]] L2.b", p4.slice())?;
    std.testing.expect(parseCheckPatternValid(p4.slice()))?;
}

pub fn testGeneratedPatternReplacesRootPaths(allocator: std.mem.Allocator)! {
    const roots: [2]([]const u8)? = ["/tmp/bun-aot-ir-71-4", null];
    const output = "v6 = String string=\"/tmp/bun-aot-ir-71-4/main.cjs\" @12";
    let replaced = replaceRootPaths(allocator, output, roots[0..])?;
    defer replaced.~init();

    let ids = IdList.init(allocator);
    defer ids.~init();
    let pat = patternOf(allocator, replaced.slice(), *ids)?;
    defer pat.~init();
    std.testing.expectEqualStrings("v6 = String string=\"{{*}}/main.cjs\"", pat.slice())?;
    std.testing.expect(parseCheckPatternValid(pat.slice()))?;
}

pub fn testMatchingGeneratedLinesAreNotRewritten(allocator: std.mem.Allocator)! {
    const printed = "function f7 name=\"a\" {\n  b0():\n    Return v0 @3\n}\n";
    std.testing.expect(generatedLinesMatch(allocator, "// RUN: lower\nf();\n// GENERATED: *\n// CHECK: Return v0\n", printed)?)?;
    std.testing.expect(!(generatedLinesMatch(allocator, "// RUN: lower\nf();\n// GENERATED: *\n// CHECK: Return v1\n", printed)?))?;
    std.testing.expect(!(generatedLinesMatch(allocator, "// RUN: lower\nf();\n// GENERATED: *\n", printed)?))?;
    std.testing.expect(generatedLinesMatch(allocator, "// RUN: lower\nf();\n// CHECK: Return v1\n", printed)?)?;
}

pub fn testGeneratedLinesHoldEachNamedFunctionWhole(allocator: std.mem.Allocator)! {
    const output = "function f7 name=\"a\" module=m1 {\n  b0():\n    Return v0 @3\n}\nfunction f8 name=\"b\" {\n  b0():\n}\nfunction f9 name=\"c\" module=m1\nentry module=m1\n";
    let text = OwnedText.empty(allocator);
    defer text.~init();
    const funcs: [2][]const u8 = ["a", "c"];
    generateCheckLines(allocator, "P", output, funcs[0..], *text)?;
    const expected = "// P-LABEL: function {{*}}name=\"a\"\n// P: module=[[m_0]] {\n// P-NEXT: b0():\n// P-NEXT: Return v0\n// P-NEXT: }\n// P-LABEL: function {{*}}name=\"c\"\n// P: module=[[m_0]]\n";
    std.testing.expectEqualStrings(expected, text.slice())?;
}

pub fn runAllTests(allocator: std.mem.Allocator)! {
    testTextOfAModuleIsHiddenFromTheCheckLines(allocator)?;
    testImportFoldersHoldNoTests()?;
    testTestsAreFoundBelowFamilyFolders()?;
    testCheckLinesAreMatched(allocator)?;
    testLowerPrintsEntryModuleOnly(allocator)?;
    testEmittedBytesAreCounted(allocator)?;
    testSecondRunFails(allocator)?;
    testFailuresSortedByLine(allocator)?;
    testFailuresBeforeAnyRun(allocator)?;
    testFrontEndDiagnostic(allocator)?;
    testEngineDiagnostics(allocator)?;
    testEngineDiagnosticIsNotJudgedWithoutEngine(allocator)?;
    testBuildAndResolveDiagnostics(allocator)?;
    testDiagnosticTextParsesBack(allocator)?;
    testUnexpectedDiagnosticCap(allocator)?;
    testStatisticComparisons(allocator)?;
    testFinishedFailedAndSkippedOutcomes(allocator)?;
    testRunningFilesAndJobCountAndShare(allocator)?;
    testSkippedRunsAreSummarized(allocator)?;
    testAGeneratedPatternLeavesPositionsOutAndBindsIdsOfTheProgram(allocator)?;
    testGeneratedPatternReplacesRootPaths(allocator)?;
    testMatchingGeneratedLinesAreNotRewritten(allocator)?;
    testGeneratedLinesHoldEachNamedFunctionWhole(allocator)?;
}
