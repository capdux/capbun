// Source: bun-v1.5.0 src/aot/tests/support/test_file.rs | Eco: decouple

pub const COMMENT_MARK: []const u8 = "//";
pub const DEFAULT_PREFIX: []const u8 = "CHECK";
pub const BLANKS: [2]u8 = [' ', '\t'];
pub const RESERVED_NAMES: [11][]const u8 = [
    "RUN",
    "OPTIONS",
    "DIAGNOSTIC",
    "STATISTIC",
    "CHECK",
    "FILE",
    "LINK",
    "ENTRY",
    "CWD",
    "SAME",
    "GENERATED",
];
pub const TEST_FILE_EXTENSIONS: [8][]const u8 = [
    ".ts", ".tsx", ".mts", ".cts", ".js", ".jsx", ".mjs", ".cjs",
];
pub const DECLARATION_FILE_EXTENSIONS: [3][]const u8 = [
    ".d.ts", ".d.mts", ".d.cts",
];
pub const MAX_CHECK_COUNT: u32 = 1000;
pub const MAX_TYPESCRIPT_CODE_DIGITS: usize = 9;
pub const DIAGNOSTIC_SYNTAX: []const u8 = "DIAGNOSTIC is written <name> [ <count> | <file>:<line> ]";
pub const LINK_SYNTAX: []const u8 = "LINK is written <path> -> <target>";
pub const SAME_SYNTAX: []const u8 = "SAME is written <prefix> <prefix>";
pub const STATISTIC_SYNTAX: []const u8 = "STATISTIC is written <name> = | >= | <= <n>";

pub enum CheckKind: u8 {
    Plain = 0,
    Next = 1,
    Not = 2,
    Label = 3,
    Count = 4,
}

pub enum UserDiagnosticKind: u8 {
    Unknown = 0,
    UnprovenInt32 = 1,
    UnsupportedSyntax = 2,

    static fn fromName(raw: []const u8): UserDiagnosticKind? {
        if (std.mem.eql(u8, raw, "Unknown")) return .Unknown;
        if (std.mem.eql(u8, raw, "UnprovenInt32")) return .UnprovenInt32;
        if (std.mem.eql(u8, raw, "UnsupportedSyntax")) return .UnsupportedSyntax;
        return null;
    }

    fn nameStr(): []const u8 {
        return switch (_) {
            .Unknown => "Unknown",
            .UnprovenInt32 => "UnprovenInt32",
            .UnsupportedSyntax => "UnsupportedSyntax",
        };
    }
}

pub enum InternalFailureKind: u8 {
    Unknown = 0,
    IdOutOfRange = 1,
    InvalidLayout = 2,

    static fn fromName(raw: []const u8): InternalFailureKind? {
        if (std.mem.eql(u8, raw, "Unknown")) return .Unknown;
        if (std.mem.eql(u8, raw, "IdOutOfRange")) return .IdOutOfRange;
        if (std.mem.eql(u8, raw, "InvalidLayout")) return .InvalidLayout;
        return null;
    }

    fn nameStr(): []const u8 {
        return switch (_) {
            .Unknown => "Unknown",
            .IdOutOfRange => "IdOutOfRange",
            .InvalidLayout => "InvalidLayout",
        };
    }
}

pub enum StatisticId: u8 {
    None = 0,
    FunctionsLowered = 1,
    ProgramBytes = 2,
    SourceFilesChecked = 3,
    SourceFilesInferred = 4,
    SourceFilesDemoted = 5,
    LowerNanoseconds = 6,

    static fn fromName(raw: []const u8): StatisticId? {
        if (std.mem.eql(u8, raw, "None")) return .None;
        if (std.mem.eql(u8, raw, "FunctionsLowered")) return .FunctionsLowered;
        if (std.mem.eql(u8, raw, "ProgramBytes")) return .ProgramBytes;
        if (std.mem.eql(u8, raw, "SourceFilesChecked")) return .SourceFilesChecked;
        if (std.mem.eql(u8, raw, "SourceFilesInferred")) return .SourceFilesInferred;
        if (std.mem.eql(u8, raw, "SourceFilesDemoted")) return .SourceFilesDemoted;
        if (std.mem.eql(u8, raw, "LowerNanoseconds")) return .LowerNanoseconds;
        return null;
    }

    fn nameStr(): []const u8 {
        return switch (_) {
            .None => "None",
            .FunctionsLowered => "FunctionsLowered",
            .ProgramBytes => "ProgramBytes",
            .SourceFilesChecked => "SourceFilesChecked",
            .SourceFilesInferred => "SourceFilesInferred",
            .SourceFilesDemoted => "SourceFilesDemoted",
            .LowerNanoseconds => "LowerNanoseconds",
        };
    }
}

pub enum DiagnosticNameTag: u8 {
    User = 0,
    Internal = 1,
    FrontEnd = 2,
    Build = 3,
    Resolve = 4,
}

pub struct DiagnosticName {
    tag: DiagnosticNameTag,
    user: UserDiagnosticKind,
    internal: InternalFailureKind,
    frontend_code: u32,

    static fn fromUser(k: UserDiagnosticKind): DiagnosticName {
        return DiagnosticName{ tag: .User, user: k, internal: .Unknown, frontend_code: 0 };
    }

    static fn fromInternal(k: InternalFailureKind): DiagnosticName {
        return DiagnosticName{ tag: .Internal, user: .Unknown, internal: k, frontend_code: 0 };
    }

    static fn fromFrontEnd(code: u32): DiagnosticName {
        return DiagnosticName{ tag: .FrontEnd, user: .Unknown, internal: .Unknown, frontend_code: code };
    }

    static fn build(): DiagnosticName {
        return DiagnosticName{ tag: .Build, user: .Unknown, internal: .Unknown, frontend_code: 0 };
    }

    static fn resolve(): DiagnosticName {
        return DiagnosticName{ tag: .Resolve, user: .Unknown, internal: .Unknown, frontend_code: 0 };
    }

    fn eql(other: DiagnosticName): bool {
        if (_.tag != other.tag) return false;
        return switch (_.tag) {
            .User => _.user == other.user,
            .Internal => _.internal == other.internal,
            .FrontEnd => _.frontend_code == other.frontend_code,
            .Build, .Resolve => true,
        };
    }
}

pub enum StatisticComparison: u8 {
    Equal = 0,
    AtLeast = 1,
    AtMost = 2,
}

pub struct TestFailure {
    line: u32,
    message: []const u8,

    fn eql(other: TestFailure): bool {
        return _.line == other.line && std.mem.eql(u8, _.message, other.message);
    }
}

pub struct CheckLine {
    kind: CheckKind,
    count: u32,
    line: u32,
    pattern: []const u8,
    uses_variable: bool,
    matches_every_line: bool,
}

pub struct RunDirective {
    prefix: []const u8,
    command: []const u8,
    arguments: std.array_list.Managed([]const u8),
    line: u32,

    ~init() {
        _.arguments.deinit();
    }
}

pub struct OptionWord {
    word: []const u8,
    line: u32,
}

pub struct RunOptionWord {
    prefix: []const u8,
    option: OptionWord,
}

pub struct Place {
    file: []const u8,
    line: u32,

    fn eql(other: Place): bool {
        return _.line == other.line && std.mem.eql(u8, _.file, other.file);
    }
}

pub struct ExpectedDiagnostic {
    name: DiagnosticName,
    count: u32?,
    place: Place?,
    line: u32,
}

pub struct Section {
    path: []const u8,
    text: std.array_list.Managed(u8),

    ~init() {
        _.text.deinit();
    }
}

pub struct Link {
    path: []const u8,
    target: []const u8,
}

pub struct SameRuns {
    first: []const u8,
    second: []const u8,
    line: u32,
}

pub struct Generated {
    functions: std.array_list.Managed([]const u8),
    line: u32,

    ~init() {
        _.functions.deinit();
    }
}

pub struct ExpectedStatistic {
    name: StatisticId,
    comparison: StatisticComparison,
    value: u64,
    line: u32,
}

pub struct CheckGroup {
    prefix: []const u8,
    lines: std.array_list.Managed(CheckLine),

    ~init() {
        _.lines.deinit();
    }
}

pub struct DirectiveLine {
    name: []const u8,
    parenthesized: ([]const u8)?,
    value: []const u8,
    line: u32,
}

pub struct TestFile {
    allocator: std.mem.Allocator,
    runs: std.array_list.Managed(RunDirective),
    option_words: std.array_list.Managed(OptionWord),
    option_words_of_runs: std.array_list.Managed(RunOptionWord),
    sections: std.array_list.Managed(Section),
    links: std.array_list.Managed(Link),
    entry_points: std.array_list.Managed([]const u8),
    working_directory: ([]const u8)?,
    same_runs: std.array_list.Managed(SameRuns),
    generated: Generated?,
    check_groups: std.array_list.Managed(CheckGroup),
    diagnostics: std.array_list.Managed(ExpectedDiagnostic),
    statistics: std.array_list.Managed(ExpectedStatistic),
    errors: std.array_list.Managed(TestFailure),
    owned_strings: std.array_list.Managed(std.array_list.Managed(u8)),

    static fn init(allocator: std.mem.Allocator): TestFile {
        return TestFile{
            allocator: allocator,
            runs: std.array_list.Managed(RunDirective).init(allocator),
            option_words: std.array_list.Managed(OptionWord).init(allocator),
            option_words_of_runs: std.array_list.Managed(RunOptionWord).init(allocator),
            sections: std.array_list.Managed(Section).init(allocator),
            links: std.array_list.Managed(Link).init(allocator),
            entry_points: std.array_list.Managed([]const u8).init(allocator),
            working_directory: null,
            same_runs: std.array_list.Managed(SameRuns).init(allocator),
            generated: null,
            check_groups: std.array_list.Managed(CheckGroup).init(allocator),
            diagnostics: std.array_list.Managed(ExpectedDiagnostic).init(allocator),
            statistics: std.array_list.Managed(ExpectedStatistic).init(allocator),
            errors: std.array_list.Managed(TestFailure).init(allocator),
            owned_strings: std.array_list.Managed(std.array_list.Managed(u8)).init(allocator),
        };
    }

    ~init() {
        for (*r of _.runs.items) r.~init();
        _.runs.deinit();
        _.option_words.deinit();
        _.option_words_of_runs.deinit();
        for (*s of _.sections.items) s.~init();
        _.sections.deinit();
        _.links.deinit();
        _.entry_points.deinit();
        _.same_runs.deinit();
        if (_.generated != null) {
            _.generated.?.~init();
        }
        for (*g of _.check_groups.items) g.~init();
        _.check_groups.deinit();
        _.diagnostics.deinit();
        _.statistics.deinit();
        _.errors.deinit();
        for (*s of _.owned_strings.items) s.deinit();
        _.owned_strings.deinit();
    }

    fn allocStr(*_, text: []const u8): ([]const u8)! {
        let buf = std.array_list.Managed(u8).init(_.allocator);
        errdefer buf.deinit();
        buf.appendSlice(text)?;
        const slice = buf.items;
        _.owned_strings.append(buf)?;
        return slice;
    }

    fn pushError(*_, line: u32, msg: []const u8)! {
        const owned = _.allocStr(msg)?;
        _.errors.append(TestFailure{ line: line, message: owned })?;
    }

    fn pushError2(*_, line: u32, a: []const u8, b: []const u8)! {
        let buf = std.array_list.Managed(u8).init(_.allocator);
        errdefer buf.deinit();
        buf.appendSlice(a)?;
        buf.appendSlice(b)?;
        const slice = buf.items;
        _.owned_strings.append(buf)?;
        _.errors.append(TestFailure{ line: line, message: slice })?;
    }

    fn pushError3(*_, line: u32, a: []const u8, b: []const u8, c: []const u8)! {
        let buf = std.array_list.Managed(u8).init(_.allocator);
        errdefer buf.deinit();
        buf.appendSlice(a)?;
        buf.appendSlice(b)?;
        buf.appendSlice(c)?;
        const slice = buf.items;
        _.owned_strings.append(buf)?;
        _.errors.append(TestFailure{ line: line, message: slice })?;
    }

    fn findGroup(prefix: []const u8): usize? {
        let i: usize = 0;
        while (i < _.check_groups.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.check_groups.items[i].prefix, prefix)) return i;
        }
        return null;
    }

    fn checkLinesFor(prefix: []const u8): ([]const CheckLine)? {
        if (idx := _.findGroup(prefix)) {
            return _.check_groups.items[idx].lines.items;
        }
        return null;
    }

    fn optionWordsFor(allocator: std.mem.Allocator, prefix: []const u8): std.array_list.Managed(OptionWord)! {
        let out = std.array_list.Managed(OptionWord).init(allocator);
        errdefer out.deinit();
        for (w of _.option_words.items) {
            out.append(w)?;
        }
        for (rw of _.option_words_of_runs.items) {
            if (std.mem.eql(u8, rw.prefix, prefix)) {
                out.append(rw.option)?;
            }
        }
        return out;
    }
}

pub fn isTestFileName(name: []const u8): bool {
    let matches_ext = false;
    for (ext of TEST_FILE_EXTENSIONS) {
        if (std.mem.endsWith(u8, name, ext)) {
            matches_ext = true;
            break;
        }
    }
    if (!matches_ext) return false;
    for (decl of DECLARATION_FILE_EXTENSIONS) {
        if (std.mem.endsWith(u8, name, decl)) return false;
    }
    return true;
}

pub fn holds(comparison: StatisticComparison, actual: u64, expected: u64): bool {
    return switch (comparison) {
        .Equal => actual == expected,
        .AtLeast => actual >= expected,
        .AtMost => actual <= expected,
    };
}

fn isNameChar(ch: u8): bool {
    return (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '-';
}

fn isName(text: []const u8): bool {
    if (text.len == 0) return false;
    if (!(text[0] >= 'A' && text[0] <= 'Z')) return false;
    for (ch of text) {
        if (!isNameChar(ch)) return false;
    }
    return true;
}

fn isValidPrefix(text: []const u8): bool {
    if (!isName(text)) return false;
    if (std.mem.indexOfScalar(u8, text, '-') != null) return false;
    for (res of RESERVED_NAMES) {
        if (std.mem.eql(u8, text, res)) return false;
    }
    return true;
}

fn trimLeftBlanks(s: []const u8): []const u8 {
    return std.mem.trimLeft(u8, s, BLANKS[0..]);
}

fn trimBlanks(s: []const u8): []const u8 {
    return std.mem.trim(u8, s, BLANKS[0..]);
}

pub fn splitDirective(line: []const u8, number: u32): DirectiveLine? {
    const trimmed = trimLeftBlanks(line);
    if (!std.mem.startsWith(u8, trimmed, COMMENT_MARK)) return null;
    const comment = trimLeftBlanks(trimmed[COMMENT_MARK.len..]);
    let name_end: usize = 0;
    while (name_end < comment.len && isNameChar(comment[name_end])) : (name_end += 1) {}
    const name = comment[0..name_end];
    if (!isName(name)) return null;

    let rest = comment[name_end..];
    let paren: ([]const u8)? = null;
    if (rest.len > 0 && rest[0] == '(') {
        const after_open = rest[1..];
        const close_idx = std.mem.indexOfScalar(u8, after_open, ')');
        if (close_idx == null) return null;
        paren = after_open[0..close_idx.?];
        rest = after_open[close_idx.? + 1..];
    }
    if (rest.len == 0 || rest[0] != ':') return null;
    return DirectiveLine{
        name: name,
        parenthesized: paren,
        value: trimBlanks(rest[1..]),
        line: number,
    };
}

pub fn parseDecimalU32(word: []const u8): u32? {
    if (word.len == 0) return null;
    for (b of word) {
        if (b < '0' || b > '9') return null;
    }
    return std.fmt.parseInt(u32, word, 10) catch null;
}

pub fn parseDecimalU64(word: []const u8): u64? {
    if (word.len == 0) return null;
    for (b of word) {
        if (b < '0' || b > '9') return null;
    }
    return std.fmt.parseInt(u64, word, 10) catch null;
}

pub fn isPathBelowRoot(word: []const u8): bool {
    if (word.len == 0 || word[0] == '/') return false;
    if (std.mem.indexOfScalar(u8, word, '\\') != null) return false;
    let start: usize = 0;
    let i: usize = 0;
    while (i <= word.len) : (i += 1) {
        if (i == word.len || word[i] == '/') {
            const part = word[start..i];
            if (part.len == 0 || std.mem.eql(u8, part, ".") || std.mem.eql(u8, part, "..")) {
                return false;
            }
            start = i + 1;
        }
    }
    return true;
}

pub fn parseEngineDiagnosticName(word: []const u8): DiagnosticName? {
    if (u := UserDiagnosticKind.fromName(word)) {
        if (u != .Unknown) return DiagnosticName.fromUser(u);
    }
    if (int_k := InternalFailureKind.fromName(word)) {
        if (int_k != .Unknown) return DiagnosticName.fromInternal(int_k);
    }
    return null;
}

pub fn parseDiagnosticName(word: []const u8): DiagnosticName? {
    if (eng := parseEngineDiagnosticName(word)) return eng;
    if (std.mem.eql(u8, word, "Build")) return DiagnosticName.build();
    if (std.mem.eql(u8, word, "Resolve")) return DiagnosticName.resolve();
    if (!std.mem.startsWith(u8, word, "TS")) return null;
    const digits = word[2..];
    if (digits.len == 0 || digits.len > MAX_TYPESCRIPT_CODE_DIGITS) return null;
    if (code := parseDecimalU32(digits)) {
        if (code != 0) return DiagnosticName.fromFrontEnd(code);
    }
    return null;
}

fn splitWords(allocator: std.mem.Allocator, value: []const u8): std.array_list.Managed([]const u8)! {
    let words = std.array_list.Managed([]const u8).init(allocator);
    errdefer words.deinit();
    let i: usize = 0;
    while (i < value.len) {
        while (i < value.len && (value[i] == ' ' || value[i] == '\t')) : (i += 1) {}
        const start = i;
        while (i < value.len && value[i] != ' ' && value[i] != '\t') : (i += 1) {}
        if (i > start) {
            words.append(value[start..i])?;
        }
    }
    return words;
}

fn parseCheckPatternCheck(value: []const u8): ([]const u8)? {
    if (value.len == 0) return "the pattern is empty";
    if (pos := std.mem.indexOf(u8, value, "{{")) {
        if (!std.mem.startsWith(u8, value[pos..], "{{*}}")) {
            return "only {{*}} can be written with {{: there are no regular expressions";
        }
    }
    if (pos := std.mem.indexOf(u8, value, "[[")) {
        const after = value[pos + 2..];
        if (after.len == 0 || !(after[0] >= 'a' && after[0] <= 'z') && !(after[0] >= 'A' && after[0] <= 'Z') && after[0] != '_') {
            return "a variable is written [[name]]";
        }
    }
    return null;
}

fn parseDirectiveInto(file: *TestFile, directive: DirectiveLine)! {
    if (std.mem.eql(u8, directive.name, "RUN")) {
        let prefix: []const u8 = DEFAULT_PREFIX;
        if (p := directive.parenthesized) {
            if (!isValidPrefix(p)) {
                file.pushError2(directive.line, p, " cannot be a prefix")?;
                return;
            }
            prefix = p;
        }
        if (file.findGroup(prefix) == null) {
            const p_owned = file.allocStr(prefix)?;
            file.check_groups.append(CheckGroup{
                prefix: p_owned,
                lines: std.array_list.Managed(CheckLine).init(file.allocator),
            })?;
        }
        let words = splitWords(file.allocator, directive.value)?;
        defer words.deinit();
        if (words.items.len == 0) {
            file.pushError(directive.line, "RUN needs a command")?;
            return;
        }
        let args = std.array_list.Managed([]const u8).init(file.allocator);
        errdefer args.deinit();
        let i: usize = 1;
        while (i < words.items.len) : (i += 1) {
            args.append(file.allocStr(words.items[i])?)?;
        }
        file.runs.append(RunDirective{
            prefix: file.allocStr(prefix)?,
            command: file.allocStr(words.items[0])?,
            arguments: args,
            line: directive.line,
        })?;
        return;
    }

    if (std.mem.eql(u8, directive.name, "OPTIONS")) {
        if (directive.value.len == 0) {
            file.pushError(directive.line, "OPTIONS needs a word")?;
            return;
        }
        let words = splitWords(file.allocator, directive.value)?;
        defer words.deinit();
        if (p := directive.parenthesized) {
            if (file.findGroup(p) == null) {
                file.pushError2(directive.line, "no RUN has the prefix ", p)?;
                return;
            }
            for (w of words.items) {
                file.option_words_of_runs.append(RunOptionWord{
                    prefix: file.allocStr(p)?,
                    option: OptionWord{ word: file.allocStr(w)?, line: directive.line },
                })?;
            }
        } else {
            for (w of words.items) {
                file.option_words.append(OptionWord{ word: file.allocStr(w)?, line: directive.line })?;
            }
        }
        return;
    }

    if (directive.parenthesized != null) {
        file.pushError3(directive.line, "unknown directive ", directive.name, "(..)")?;
        return;
    }

    if (std.mem.eql(u8, directive.name, "FILE")) {
        if (!isPathBelowRoot(directive.value)) {
            file.pushError2(directive.line, directive.value, " is no path below the root, written with /")?;
        }
        return;
    }

    if (std.mem.eql(u8, directive.name, "LINK")) {
        let words = splitWords(file.allocator, directive.value)?;
        defer words.deinit();
        if (words.items.len != 3 || !std.mem.eql(u8, words.items[1], "->")) {
            file.pushError(directive.line, LINK_SYNTAX)?;
            return;
        }
        if (!isPathBelowRoot(words.items[0])) {
            file.pushError2(directive.line, words.items[0], " is no path below the root, written with /")?;
            return;
        }
        if (!isPathBelowRoot(words.items[2])) {
            file.pushError2(directive.line, words.items[2], " is no path below the root, written with /")?;
            return;
        }
        file.links.append(Link{
            path: file.allocStr(words.items[0])?,
            target: file.allocStr(words.items[2])?,
        })?;
        return;
    }

    if (std.mem.eql(u8, directive.name, "ENTRY")) {
        let words = splitWords(file.allocator, directive.value)?;
        defer words.deinit();
        for (w of words.items) {
            if (!isPathBelowRoot(w)) {
                file.pushError2(directive.line, w, " is no path below the root, written with /")?;
                return;
            }
            file.entry_points.append(file.allocStr(w)?)?;
        }
        return;
    }

    if (std.mem.eql(u8, directive.name, "CWD")) {
        if (!isPathBelowRoot(directive.value)) {
            file.pushError2(directive.line, directive.value, " is no path below the root, written with /")?;
            return;
        }
        file.working_directory = file.allocStr(directive.value)?;
        return;
    }

    if (std.mem.eql(u8, directive.name, "SAME")) {
        let words = splitWords(file.allocator, directive.value)?;
        defer words.deinit();
        if (words.items.len != 2) {
            file.pushError(directive.line, SAME_SYNTAX)?;
            return;
        }
        for (w of words.items) {
            if (file.findGroup(w) == null) {
                file.pushError2(directive.line, "no RUN has the prefix ", w)?;
                return;
            }
        }
        file.same_runs.append(SameRuns{
            first: file.allocStr(words.items[0])?,
            second: file.allocStr(words.items[1])?,
            line: directive.line,
        })?;
        return;
    }

    if (std.mem.eql(u8, directive.name, "GENERATED")) {
        let words = splitWords(file.allocator, directive.value)?;
        defer words.deinit();
        if (words.items.len == 0) {
            file.pushError(directive.line, "GENERATED needs the names of functions, or *")?;
            return;
        }
        let funcs = std.array_list.Managed([]const u8).init(file.allocator);
        errdefer funcs.deinit();
        for (w of words.items) {
            funcs.append(file.allocStr(w)?)?;
        }
        if (file.generated != null) {
            file.generated.?.~init();
        }
        file.generated = Generated{ functions: funcs, line: directive.line };
        return;
    }

    if (std.mem.eql(u8, directive.name, "DIAGNOSTIC")) {
        let words = splitWords(file.allocator, directive.value)?;
        defer words.deinit();
        if (words.items.len == 0 || words.items.len > 2) {
            file.pushError(directive.line, DIAGNOSTIC_SYNTAX)?;
            return;
        }
        const word = words.items[0];
        let place: Place? = null;
        let count_word: ([]const u8)? = null;
        if (words.items.len == 2) {
            const second = words.items[1];
            if (colon := std.mem.lastIndexOfScalar(u8, second, ':')) {
                const p_file = second[0..colon];
                const p_line = parseDecimalU32(second[colon + 1..]);
                if (isPathBelowRoot(p_file) && p_line != null) {
                    place = Place{ file: file.allocStr(p_file)?, line: p_line.? };
                } else {
                    count_word = second;
                }
            } else {
                count_word = second;
            }
        }
        const name_opt = parseDiagnosticName(word);
        if (name_opt == null) {
            file.pushError2(directive.line, "unknown diagnostic ", word)?;
            return;
        }
        let count: u32? = null;
        if (cw := count_word) {
            const parsed = parseDecimalU32(cw);
            if (parsed == null || parsed.? == 0) {
                file.pushError(directive.line, "the count must be above 0")?;
                return;
            }
            count = parsed.?;
        }
        for (listed of file.diagnostics.items) {
            if (listed.name.eql(name_opt.?)) {
                const dup_place = listed.place == null || place == null || listed.place.?.eql(place.?);
                if (dup_place) {
                    file.pushError2(directive.line, word, " is listed twice")?;
                    return;
                }
            }
        }
        file.diagnostics.append(ExpectedDiagnostic{
            name: name_opt.?,
            count: count,
            place: place,
            line: directive.line,
        })?;
        return;
    }

    if (std.mem.eql(u8, directive.name, "STATISTIC")) {
        let words = splitWords(file.allocator, directive.value)?;
        defer words.deinit();
        if (words.items.len != 3) {
            file.pushError(directive.line, STATISTIC_SYNTAX)?;
            return;
        }
        const stat_opt = StatisticId.fromName(words.items[0]);
        if (stat_opt == null || stat_opt.? == .None) {
            file.pushError2(directive.line, "unknown statistic ", words.items[0])?;
            return;
        }
        let cmp: StatisticComparison = .Equal;
        if (std.mem.eql(u8, words.items[1], "=")) {
            cmp = .Equal;
        } else if (std.mem.eql(u8, words.items[1], ">=")) {
            cmp = .AtLeast;
        } else if (std.mem.eql(u8, words.items[1], "<=")) {
            cmp = .AtMost;
        } else {
            file.pushError(directive.line, STATISTIC_SYNTAX)?;
            return;
        }
        const val_opt = parseDecimalU64(words.items[2]);
        if (val_opt == null) {
            file.pushError(directive.line, STATISTIC_SYNTAX)?;
            return;
        }
        file.statistics.append(ExpectedStatistic{
            name: stat_opt.?,
            comparison: cmp,
            value: val_opt.?,
            line: directive.line,
        })?;
        return;
    }

    // Check line
    let prefix: []const u8 = directive.name;
    let suffix: ([]const u8)? = null;
    if (dash := std.mem.indexOfScalar(u8, directive.name, '-')) {
        prefix = directive.name[0..dash];
        suffix = directive.name[dash + 1..];
    }
    const group_idx = file.findGroup(prefix);
    if (group_idx == null) {
        file.pushError2(directive.line, "unknown directive ", directive.name)?;
        return;
    }
    let kind: CheckKind = .Plain;
    let count: u32 = 1;
    if (suf := suffix) {
        if (std.mem.eql(u8, suf, "NEXT")) {
            kind = .Next;
        } else if (std.mem.eql(u8, suf, "NOT")) {
            kind = .Not;
        } else if (std.mem.eql(u8, suf, "LABEL")) {
            kind = .Label;
        } else if (std.mem.startsWith(u8, suf, "COUNT-")) {
            const digits = suf["COUNT-".len..];
            const parsed = parseDecimalU32(digits);
            if (parsed == null || parsed.? == 0 || parsed.? > MAX_CHECK_COUNT) {
                file.pushError(directive.line, "the count must be 1 to 1000")?;
                return;
            }
            kind = .Count;
            count = parsed.?;
        } else {
            file.pushError2(directive.line, "unknown directive ", directive.name)?;
            return;
        }
    }

    if (pat_fail := parseCheckPatternCheck(directive.value)) {
        file.pushError(directive.line, pat_fail)?;
        return;
    }
    const uses_var = std.mem.indexOf(u8, directive.value, "[[") != null;
    const matches_all = std.mem.eql(u8, directive.value, "{{*}}");
    file.check_groups.items[group_idx.?].lines.append(CheckLine{
        kind: kind,
        count: count,
        line: directive.line,
        pattern: file.allocStr(directive.value)?,
        uses_variable: uses_var,
        matches_every_line: matches_all,
    })?;
}

fn validateGroupLines(file: *TestFile, lines: []const CheckLine)! {
    let has_prev_match = false;
    for (cl of lines) {
        if (cl.kind == .Not && cl.matches_every_line) {
            file.pushError(cl.line, "the pattern matches every line")?;
            return;
        }
        if (cl.kind == .Next && !has_prev_match) {
            file.pushError(cl.line, "CHECK-NEXT needs a match directly before it")?;
            return;
        }
        if (cl.kind == .Label && cl.uses_variable) {
            file.pushError(cl.line, "a label cannot use a variable")?;
            return;
        }
        if (cl.kind != .Not) {
            has_prev_match = true;
        }
    }
}

pub fn parseTestFile(allocator: std.mem.Allocator, text: []const u8): TestFile! {
    let file = TestFile.init(allocator);
    errdefer file.~init();

    let runs = std.array_list.Managed(DirectiveLine).init(allocator);
    defer runs.deinit();
    let others = std.array_list.Managed(DirectiveLine).init(allocator);
    defer others.deinit();

    let line_num: u32 = 1;
    let pos: usize = 0;
    while (pos <= text.len) {
        if (pos == text.len && text.len > 0 && text[text.len - 1] == '\n') break;
        const nl = std.mem.indexOfScalarPos(u8, text, pos, '\n');
        const end = if (nl != null) nl.? else text.len;
        let line = text[pos..end];
        if (line.len > 0 && line[line.len - 1] == '\r') {
            line = line[0..line.len - 1];
        }
        if (dir := splitDirective(line, line_num)) {
            if (std.mem.eql(u8, dir.name, "RUN")) {
                runs.append(dir)?;
            } else {
                others.append(dir)?;
            }
        }
        if (nl == null) break;
        pos = nl.? + 1;
        line_num += 1;
    }

    if (runs.items.len == 0) {
        file.pushError(1, "the file has no RUN line")?;
    }
    for (d of runs.items) parseDirectiveInto(&file, d)?;
    for (d of others.items) parseDirectiveInto(&file, d)?;

    for (g of file.check_groups.items) {
        validateGroupLines(&file, g.lines.items)?;
        let is_compared = false;
        for (sr of file.same_runs.items) {
            if (std.mem.eql(u8, sr.first, g.prefix) || std.mem.eql(u8, sr.second, g.prefix)) {
                is_compared = true;
                break;
            }
        }
        if (g.lines.items.len == 0 &&
            !std.mem.eql(u8, g.prefix, DEFAULT_PREFIX) &&
            file.generated == null &&
            !is_compared)
        {
            for (r of file.runs.items) {
                if (std.mem.eql(u8, r.prefix, g.prefix)) {
                    file.pushError2(r.line, "no line has the prefix ", g.prefix)?;
                    break;
                }
            }
        }
    }

    // Split FILE sections
    pos = 0;
    while (pos < text.len) {
        const nl = std.mem.indexOfScalarPos(u8, text, pos, '\n');
        const next_pos = if (nl != null) nl.? + 1 else text.len;
        const full_line = text[pos..next_pos];
        const trimmed_line = std.mem.trimRight(u8, full_line, "\r\n");
        if (dir := splitDirective(trimmed_line, 0)) {
            if (dir.parenthesized == null && std.mem.eql(u8, dir.name, "GENERATED")) {
                break;
            }
            if (dir.parenthesized == null && std.mem.eql(u8, dir.name, "FILE")) {
                file.sections.append(Section{
                    path: file.allocStr(dir.value)?,
                    text: std.array_list.Managed(u8).init(allocator),
                })?;
                pos = next_pos;
                continue;
            }
        }
        if (file.sections.items.len > 0) {
            file.sections.items[file.sections.items.len - 1].text.appendSlice(full_line)?;
        }
        pos = next_pos;
    }

    // Sort errors by line (insertion sort, stable)
    let errs = file.errors.items;
    let i: usize = 1;
    while (i < errs.len) : (i += 1) {
        const key = errs[i];
        let j = i;
        while (j > 0 && errs[j - 1].line > key.line) : (j -= 1) {
            errs[j] = errs[j - 1];
        }
        errs[j] = key;
    }
    return file;
}

// ============================================================================
// Tests (1:1 port of all tests in src/aot/tests/support/test_file.rs)
// ============================================================================

fn expectSingleError(allocator: std.mem.Allocator, text: []const u8, line: u32, message: []const u8)! {
    let f = parseTestFile(allocator, text)?;
    std.testing.expect(f.errors.items.len == 1)?;
    std.testing.expect(f.errors.items[0].line == line)?;
    std.testing.expect(std.mem.eql(u8, f.errors.items[0].message, message))?;
}

fn expectErrorAfterRun(allocator: std.mem.Allocator, directive: []const u8, message: []const u8)! {
    let buf = std.array_list.Managed(u8).init(allocator);
    defer buf.deinit();
    buf.appendSlice("// RUN: lower\n")?;
    buf.appendSlice(directive)?;
    buf.append('\n')?;
    expectSingleError(allocator, buf.items, 2, message)?;
}

pub fn testTestFileNames()! {
    const valid: [8][]const u8 = ["add.ts", "add.tsx", "add.mts", "add.cts", "add.js", "add.jsx", "add.mjs", "add.cjs"];
    for (name of valid) std.testing.expect(isTestFileName(name))?;
    const invalid: [9][]const u8 = ["add.d.ts", "add.d.mts", "add.d.cts", "add.ir", "add.json", "tsconfig.json", "package.json", "add.ts.txt", "ts"];
    for (name of invalid) std.testing.expect(!isTestFileName(name))?;
}

pub fn testRunsAndCheckGroups(allocator: std.mem.Allocator)! {
    const text = "// CHECK: Add\r\n//RUN: lower a \t b\r\n// RUN(SECOND): link\r\n \t// SECOND-NOT: x\r\n// CHECK-COUNT-3:   x  y \r\n// RUN: link\r\n";
    let f = parseTestFile(allocator, text)?;
    std.testing.expect(f.errors.items.len == 0)?;
    std.testing.expect(f.runs.items.len == 3)?;
    std.testing.expect(std.mem.eql(u8, f.runs.items[0].prefix, "CHECK") && std.mem.eql(u8, f.runs.items[0].command, "lower") && f.runs.items[0].line == 2)?;
    std.testing.expect(std.mem.eql(u8, f.runs.items[1].prefix, "SECOND") && std.mem.eql(u8, f.runs.items[1].command, "link") && f.runs.items[1].line == 3)?;
    std.testing.expect(std.mem.eql(u8, f.runs.items[2].prefix, "CHECK") && std.mem.eql(u8, f.runs.items[2].command, "link") && f.runs.items[2].line == 6)?;
    std.testing.expect(f.runs.items[0].arguments.items.len == 2)?;
    std.testing.expect(f.runs.items[1].arguments.items.len == 0)?;
    const check_lines = f.checkLinesFor("CHECK").?;
    std.testing.expect(check_lines.len == 2)?;
    std.testing.expect(check_lines[0].kind == .Plain && check_lines[0].count == 1 && check_lines[0].line == 1)?;
    std.testing.expect(check_lines[1].kind == .Count && check_lines[1].count == 3 && check_lines[1].line == 5)?;
    std.testing.expect(std.mem.eql(u8, check_lines[1].pattern, "x  y"))?;
    const sec_lines = f.checkLinesFor("SECOND").?;
    std.testing.expect(sec_lines.len == 1 && sec_lines[0].kind == .Not && sec_lines[0].line == 4)?;
}

pub fn testCheckKindsAndPrefixEqualsSuffix(allocator: std.mem.Allocator)! {
    const t1 = "// RUN: lower\n// CHECK-LABEL: a\n// CHECK-NEXT: b\n// CHECK-COUNT-1000: c\n";
    let f1 = parseTestFile(allocator, t1)?;
    std.testing.expect(f1.errors.items.len == 0)?;
    const lines1 = f1.checkLinesFor("CHECK").?;
    std.testing.expect(lines1.len == 3)?;
    std.testing.expect(lines1[0].kind == .Label && lines1[1].kind == .Next && lines1[2].kind == .Count && lines1[2].count == 1000)?;

    const t2 = "// RUN(NEXT): lower\n// NEXT: a\n// NEXT-NEXT: b\n// NEXT-COUNT-2: c\n// NEXT-COUNT-1: d\n";
    let f2 = parseTestFile(allocator, t2)?;
    std.testing.expect(f2.errors.items.len == 0)?;
    const lines2 = f2.checkLinesFor("NEXT").?;
    std.testing.expect(lines2.len == 4 && lines2[0].kind == .Plain && lines2[1].kind == .Next && lines2[2].count == 2 && lines2[3].count == 1)?;

    let f3 = parseTestFile(allocator, "// RUN: link\n")?;
    std.testing.expect(f3.checkLinesFor("CHECK").?.len == 0)?;
    std.testing.expect(f3.checkLinesFor("OTHER") == null)?;
}

pub fn testDirectivesAndOtherLines(allocator: std.mem.Allocator)! {
    const t1 = "//RUN: lower\n  // CHECK: Add\n# RUN: link\nconst a = 1; // CHECK: no\n";
    let f1 = parseTestFile(allocator, t1)?;
    std.testing.expect(f1.errors.items.len == 0 && f1.runs.items.len == 1 && f1.checkLinesFor("CHECK").?.len == 1)?;
    expectSingleError(allocator, "# RUN: lower\n", 1, "the file has no RUN line")?;

    const t2 = "// RUN: lower\n// A comment\n//\n// CHECK without a colon\n// check: x\n// 1CHECK: x\n// -CHECK: x\n// CHECK : x\n/// CHECK: x\n/* CHECK: x */\n";
    let f2 = parseTestFile(allocator, t2)?;
    std.testing.expect(f2.errors.items.len == 0 && f2.checkLinesFor("CHECK").?.len == 0)?;
}

pub fn testRunAndUnknownAndCheckLineErrors(allocator: std.mem.Allocator)! {
    expectSingleError(allocator, "export {};\n", 1, "the file has no RUN line")?;
    expectSingleError(allocator, "// RUN:\n", 1, "RUN needs a command")?;
    expectSingleError(allocator, "// RUN(lower): lower\n", 1, "lower cannot be a prefix")?;
    expectSingleError(allocator, "// RUN(A-B): lower\n", 1, "A-B cannot be a prefix")?;
    expectSingleError(allocator, "// RUN(1A): lower\n", 1, "1A cannot be a prefix")?;
    expectSingleError(allocator, "// RUN(ONLY): lower\n", 1, "no line has the prefix ONLY")?;

    expectErrorAfterRun(allocator, "// CHECK(X): x", "unknown directive CHECK(..)")?;
    expectErrorAfterRun(allocator, "// NOTE: x", "unknown directive NOTE")?;
    expectErrorAfterRun(allocator, "// CHECK-COUNT-0: x", "the count must be 1 to 1000")?;
    expectErrorAfterRun(allocator, "// CHECK-COUNT-1001: x", "the count must be 1 to 1000")?;
    expectErrorAfterRun(allocator, "// CHECK:", "the pattern is empty")?;
    expectErrorAfterRun(allocator, "// CHECK: {{x}}", "only {{*}} can be written with {{: there are no regular expressions")?;
    expectErrorAfterRun(allocator, "// CHECK: [[1]]", "a variable is written [[name]]")?;
    expectErrorAfterRun(allocator, "// CHECK-NOT: {{*}}", "the pattern matches every line")?;
    expectErrorAfterRun(allocator, "// CHECK-NEXT: x", "CHECK-NEXT needs a match directly before it")?;
    expectErrorAfterRun(allocator, "// CHECK-LABEL: [[x]]", "a label cannot use a variable")?;
}

pub fn testOptionsDiagnosticsStatisticsAndSections(allocator: std.mem.Allocator)! {
    let f_opt = parseTestFile(allocator, "// RUN: lower\n// OPTIONS: a \t b=1\n// OPTIONS: c\n")?;
    std.testing.expect(f_opt.errors.items.len == 0 && f_opt.option_words.items.len == 3)?;
    expectErrorAfterRun(allocator, "// OPTIONS:", "OPTIONS needs a word")?;

    let f_diag = parseTestFile(allocator, "// RUN: link\n// DIAGNOSTIC: UnprovenInt32 2\n// DIAGNOSTIC: IdOutOfRange\n// DIAGNOSTIC: TS2322")?;
    std.testing.expect(f_diag.errors.items.len == 0 && f_diag.diagnostics.items.len == 3)?;
    std.testing.expect(f_diag.diagnostics.items[0].count == 2)?;
    std.testing.expect(parseDiagnosticName("TS999999999") != null)?;
    std.testing.expect(parseDiagnosticName("TS0") == null)?;
    std.testing.expect(parseDiagnosticName("Build") != null && parseDiagnosticName("Resolve") != null)?;
    expectErrorAfterRun(allocator, "// DIAGNOSTIC: Nothing", "unknown diagnostic Nothing")?;
    expectErrorAfterRun(allocator, "// DIAGNOSTIC: UnprovenInt32 0", "the count must be above 0")?;
    expectSingleError(allocator, "// RUN: lower\n// DIAGNOSTIC: TS2322\n// DIAGNOSTIC: TS2322\n", 3, "TS2322 is listed twice")?;

    let f_stat = parseTestFile(allocator, "// RUN: lower\n// STATISTIC: FunctionsLowered >= 1\n// STATISTIC: ProgramBytes = 64\n")?;
    std.testing.expect(f_stat.errors.items.len == 0 && f_stat.statistics.items.len == 2)?;
    std.testing.expect(holds(.Equal, 5, 5) && !holds(.Equal, 4, 5))?;
    std.testing.expect(holds(.AtLeast, 6, 5) && !holds(.AtLeast, 4, 5))?;
    std.testing.expect(holds(.AtMost, 4, 5) && !holds(.AtMost, 6, 5))?;

    let f_sec = parseTestFile(allocator, "// RUN: link\nhead\n// FILE: a.ts\nA\n// CHECK: x\n// FILE: b/c.json\n{}\n// GENERATED: *\n// CHECK: y\n")?;
    std.testing.expect(f_sec.errors.items.len == 0 && f_sec.sections.items.len == 2)?;
    std.testing.expect(std.mem.eql(u8, f_sec.sections.items[0].path, "a.ts"))?;
    std.testing.expect(std.mem.eql(u8, f_sec.sections.items[1].path, "b/c.json"))?;
    std.testing.expect(f_sec.generated != null && f_sec.generated.?.line == 8)?;

    let f_paths = parseTestFile(allocator, "// RUN: link\n// LINK: a/b -> c\n// ENTRY: x.ts y/z.ts\n// CWD: y\n")?;
    std.testing.expect(f_paths.errors.items.len == 0 && f_paths.links.items.len == 1 && f_paths.entry_points.items.len == 2)?;
    std.testing.expect(std.mem.eql(u8, f_paths.working_directory.?, "y"))?;

    let f_run_opt = parseTestFile(allocator, "// RUN: link\n// RUN(B): link\n// SAME: CHECK B\n// OPTIONS(B): threads=4\n// OPTIONS: erase-types\n")?;
    std.testing.expect(f_run_opt.errors.items.len == 0)?;
    let w_b = f_run_opt.optionWordsFor(allocator, "B")?;
    defer w_b.deinit();
    std.testing.expect(w_b.items.len == 2)?;
}
