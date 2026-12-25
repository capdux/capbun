// Source: bun-v1.5.0 src/aot/tests/support/commands.rs | Eco: decouple

pub const ENGINE_TOOL_VARIABLE: []const u8 = "TESTAOT";
pub const EXIT_CODE_WITH_DIAGNOSTICS: i32 = 1;
pub const STDERR_LINES_SHOWN: usize = 3;
pub const REWRITTEN_TYPE: []const u8 = "\u{2026}";
pub const SCHEMA_MISMATCH_MESSAGE: []const u8 = "schema mismatch";

pub enum CommandKind: u8 {
    Lower = 0,
    Link = 1,
    Emit = 2,
}

pub enum TargetPlatform: u8 {
    Darwin = 0,
    Linux = 1,
    Windows = 2,
}

pub enum DiagnosticNameKind: u8 {
    FrontEnd = 0,
    Build = 1,
    Resolve = 2,
    User = 3,
    Internal = 4,
}

pub enum UserDiagnosticKind: u8 {
    UnprovenInt32 = 0,
}

pub enum InternalErrorKind: u8 {
    SchemaMismatch = 0,
    IdOutOfRange = 1,
}

pub enum StatisticId: u8 {
    FunctionsLowered = 0,
    ProgramBytes = 1,
}

pub struct DiagnosticName {
    kind: DiagnosticNameKind,
    code: u32,

    static fn frontEnd(code: u32): DiagnosticName {
        return DiagnosticName{ kind: .FrontEnd, code: code };
    }

    static fn build(): DiagnosticName {
        return DiagnosticName{ kind: .Build, code: 0 };
    }

    static fn resolve(): DiagnosticName {
        return DiagnosticName{ kind: .Resolve, code: 0 };
    }

    static fn user(k: UserDiagnosticKind): DiagnosticName {
        return DiagnosticName{ kind: .User, code: @intFromEnum(k) };
    }

    static fn internal(k: InternalErrorKind): DiagnosticName {
        return DiagnosticName{ kind: .Internal, code: @intFromEnum(k) };
    }

    fn eql(other: DiagnosticName): bool {
        return _.kind == other.kind && _.code == other.code;
    }
}

pub struct DiagnosticEntry {
    name: DiagnosticName,
    text: []const u8,
}

pub struct StatisticEntry {
    id: StatisticId,
    value: u64,
}

pub struct OptionWord {
    word: []const u8,
    line: u32,
}

pub struct AotOptions {
    thread_count: u32,
    omits_builtin_modules: bool,
    erases_types: bool,
    obfuscates: bool,
    keeps_names: bool,
    entry_points_run_again: bool,
    runs_in_place: bool,
    discards_first_visits: bool,
    check_order: u32,
    runs_tests: bool,
    platform: TargetPlatform?,

    static fn defaults(): AotOptions {
        return AotOptions{
            thread_count: 1,
            omits_builtin_modules: true,
            erases_types: false,
            obfuscates: false,
            keeps_names: false,
            entry_points_run_again: false,
            runs_in_place: false,
            discards_first_visits: false,
            check_order: 0,
            runs_tests: false,
            platform: null,
        };
    }
}

pub struct OptionParseFailure {
    line: u32,
    message: std.array_list.Managed(u8),

    ~init() {
        _.message.deinit();
    }
}

pub struct OptionParseResult {
    ok: bool,
    options: AotOptions,
    failure_line: u32,
    failure_message: std.array_list.Managed(u8),

    ~init() {
        _.failure_message.deinit();
    }
}

pub struct CommandResult {
    output: []const u8,
    diagnostics: std.array_list.Managed(DiagnosticEntry),
    statistics: std.array_list.Managed(StatisticEntry),
    engine_was_skipped: ([]const u8)?,

    static fn init(allocator: std.mem.Allocator): CommandResult {
        return CommandResult{
            output: "",
            diagnostics: std.array_list.Managed(DiagnosticEntry).init(allocator),
            statistics: std.array_list.Managed(StatisticEntry).init(allocator),
            engine_was_skipped: null,
        };
    }

    ~init() {
        _.diagnostics.deinit();
        _.statistics.deinit();
    }
}

pub struct BuildFailed {
    stage_name: []const u8,
    is_internal_error: bool,
    functions_lowered: u64,
}

pub fn findCommand(name: []const u8): CommandKind? {
    if (std.mem.eql(u8, name, "lower")) return .Lower;
    if (std.mem.eql(u8, name, "link")) return .Link;
    if (std.mem.eql(u8, name, "emit")) return .Emit;
    return null;
}

pub fn parseNonZeroU32(text: []const u8): u32? {
    if (text.len == 0) return null;
    let value: u64 = 0;
    for (ch of text) {
        if (ch < '0' || ch > '9') return null;
        value = value * 10 + @as(u64, ch - '0');
        if (value > std.math.maxInt(u32)) return null;
    }
    if (value == 0) return null;
    return @as(u32, @intCast(value));
}

pub fn parseOptionWords(allocator: std.mem.Allocator, words: []const OptionWord): OptionParseResult! {
    let aot = AotOptions.defaults();
    let err_msg = std.array_list.Managed(u8).init(allocator);
    errdefer err_msg.deinit();

    for (entry of words) {
        const w = entry.word;
        if (std.mem.eql(u8, w, "erase-types")) {
            aot.erases_types = true;
        } else if (std.mem.eql(u8, w, "builtin-modules")) {
            aot.omits_builtin_modules = false;
        } else if (std.mem.eql(u8, w, "obfuscates")) {
            aot.obfuscates = true;
        } else if (std.mem.eql(u8, w, "keeps-names")) {
            aot.keeps_names = true;
        } else if (std.mem.eql(u8, w, "entry-points-run-again")) {
            aot.entry_points_run_again = true;
        } else if (std.mem.eql(u8, w, "runs-in-place")) {
            aot.runs_in_place = true;
        } else if (std.mem.eql(u8, w, "discards-first-visits")) {
            aot.discards_first_visits = true;
        } else if (std.mem.eql(u8, w, "last-file-first")) {
            aot.check_order = std.math.maxInt(u32);
        } else if (std.mem.eql(u8, w, "runs-tests")) {
            aot.runs_tests = true;
            aot.runs_in_place = true;
        } else if (std.mem.eql(u8, w, "platform=darwin")) {
            aot.platform = .Darwin;
        } else if (std.mem.eql(u8, w, "platform=linux")) {
            aot.platform = .Linux;
        } else if (std.mem.eql(u8, w, "platform=windows")) {
            aot.platform = .Windows;
        } else if (std.mem.startsWith(u8, w, "threads=")) {
            if (count := parseNonZeroU32(w[8..])) {
                aot.thread_count = count;
            } else {
                err_msg.appendSlice("unknown option word ")?;
                err_msg.appendSlice(w)?;
                return OptionParseResult{
                    ok: false,
                    options: aot,
                    failure_line: entry.line,
                    failure_message: err_msg,
                };
            }
        } else {
            err_msg.appendSlice("unknown option word ")?;
            err_msg.appendSlice(w)?;
            return OptionParseResult{
                ok: false,
                options: aot,
                failure_line: entry.line,
                failure_message: err_msg,
            };
        }
    }
    return OptionParseResult{
        ok: true,
        options: aot,
        failure_line: 0,
        failure_message: err_msg,
    };
}

pub fn reportsOtherSchema(stderr: []const u8): bool {
    let it = std.mem.splitScalar(u8, stderr, '\n');
    while (line := it.next()) {
        if (std.mem.indexOf(u8, line, SCHEMA_MISMATCH_MESSAGE) != null) return true;
    }
    return false;
}

pub fn parseEngineDiagnosticName(kind: []const u8): DiagnosticName? {
    if (std.mem.eql(u8, kind, "UnprovenInt32")) return DiagnosticName.user(.UnprovenInt32);
    if (std.mem.eql(u8, kind, "IdOutOfRange")) return DiagnosticName.internal(.IdOutOfRange);
    if (std.mem.eql(u8, kind, "SchemaMismatch")) return DiagnosticName.internal(.SchemaMismatch);
    return null;
}

pub fn parseEngineDiagnostics(allocator: std.mem.Allocator, stderr: []const u8): std.array_list.Managed(DiagnosticEntry)! {
    let out = std.array_list.Managed(DiagnosticEntry).init(allocator);
    errdefer out.deinit();
    let it = std.mem.splitScalar(u8, stderr, '\n');
    while (line := it.next()) {
        if (sep := std.mem.indexOf(u8, line, ": ")) {
            const kind = line[0..sep];
            const msg = line[sep + 2 ..];
            if (name := parseEngineDiagnosticName(kind)) {
                out.append(DiagnosticEntry{ name: name, text: msg })?;
            }
        }
    }
    return out;
}

pub fn findEndOfItem(text: []const u8): usize {
    let depth: usize = 0;
    let is_quoted = false;
    let i: usize = 0;
    while (i < text.len) : (i += 1) {
        const b = text[i];
        if (is_quoted) {
            if (b == '\\' && i + 1 < text.len) {
                i += 1;
            } else if (b == '"') {
                is_quoted = false;
            }
            continue;
        }
        if (b == '"') {
            is_quoted = true;
        } else if (b == '<' || b == '[' || b == '(' || b == '{') {
            depth += 1;
        } else if (b == '>' || b == ']' || b == ')' || b == '}' || b == ',' || b == ' ') {
            if (depth == 0) return i;
            if (b != ',' && b != ' ') depth -= 1;
        }
    }
    return text.len;
}

pub struct SplitFieldsResult {
    head: []const u8,
    fields: std.array_list.Managed([]const u8),
    rest: []const u8,

    ~init() {
        _.fields.deinit();
    }
}

pub fn splitAtFields(allocator: std.mem.Allocator, line: []const u8): SplitFieldsResult?! {
    const list_tag = " fields=[";
    if (!std.mem.startsWith(u8, line, "layout ")) return null;
    const start_opt = std.mem.indexOf(u8, line, list_tag);
    if (start := start_opt) {
        let rest = line[start + list_tag.len ..];
        let fields = std.array_list.Managed([]const u8).init(allocator);
        errdefer fields.deinit();
        while (std.mem.startsWith(u8, rest, "{")) {
            const end_idx = findEndOfItem(rest);
            fields.append(rest[0..end_idx])?;
            rest = rest[end_idx..];
            if (std.mem.startsWith(u8, rest, ", ")) {
                rest = rest[2..];
            }
        }
        if (!std.mem.startsWith(u8, rest, "]")) {
            fields.deinit();
            return null;
        }
        return SplitFieldsResult{
            head: line[0..start],
            fields: fields,
            rest: rest[1..],
        };
    }
    return null;
}

pub fn removeInheritedFields(allocator: std.mem.Allocator, engine_line: []const u8, front_end_line: []const u8): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    const eng_opt = splitAtFields(allocator, engine_line)?;
    if (eng := eng_opt) {
        let own_count: usize = 0;
        const fe_opt = splitAtFields(allocator, front_end_line)?;
        if (fe := fe_opt) {
            own_count = fe.fields.items.len;
        }
        const split_pos = if (own_count < eng.fields.items.len) own_count else eng.fields.items.len;
        let all_inherited = true;
        let k = split_pos;
        while (k < eng.fields.items.len) : (k += 1) {
            if (std.mem.indexOf(u8, eng.fields.items[k], " originLayout=L") == null) {
                all_inherited = false;
                break;
            }
        }
        if (!all_inherited) {
            out.appendSlice(engine_line)?;
            return out;
        }
        out.appendSlice(eng.head)?;
        if (split_pos > 0) {
            out.appendSlice(" fields=[")?;
            for (j of 0..split_pos) {
                if (j > 0) out.appendSlice(", ")?;
                out.appendSlice(eng.fields.items[j])?;
            }
            out.appendSlice("]")?;
        }
        out.appendSlice(eng.rest)?;
        return out;
    }
    out.appendSlice(engine_line)?;
    return out;
}

pub fn removeExpectationsOfFields(allocator: std.mem.Allocator, line: []const u8): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    if (!std.mem.startsWith(u8, line, "layout ")) {
        out.appendSlice(line)?;
        return out;
    }
    let tmp = std.array_list.Managed(u8).init(allocator);
    defer tmp.deinit();
    let i: usize = 0;
    const pat1 = " flags=[IsExpected]";
    while (i < line.len) {
        if (std.mem.startsWith(u8, line[i..], pat1)) {
            i += pat1.len;
        } else {
            tmp.append(line[i])?;
            i += 1;
        }
    }
    let j: usize = 0;
    const pat2 = "IsExpected, ";
    while (j < tmp.items.len) {
        if (std.mem.startsWith(u8, tmp.items[j..], pat2)) {
            j += pat2.len;
        } else {
            out.append(tmp.items[j])?;
            j += 1;
        }
    }
    return out;
}

pub fn isSameLine(allocator: std.mem.Allocator, engine_line: []const u8, front_end_line: []const u8): bool! {
    let stripped_eng = removeInheritedFields(allocator, engine_line, front_end_line)?;
    defer stripped_eng.deinit();
    let norm_eng = removeExpectationsOfFields(allocator, stripped_eng.items)?;
    defer norm_eng.deinit();
    let norm_fe = removeExpectationsOfFields(allocator, front_end_line)?;
    defer norm_fe.deinit();

    let it = std.mem.splitSequence(u8, norm_fe.items, REWRITTEN_TYPE);
    const first = it.next() ?? "";
    if (!std.mem.startsWith(u8, norm_eng.items, first)) return false;
    let rest = norm_eng.items[first.len..];
    while (part := it.next()) {
        const end_idx = findEndOfItem(rest);
        const after = rest[end_idx..];
        if (!std.mem.startsWith(u8, after, part)) return false;
        rest = after[part.len..];
    }
    return rest.len == 0;
}

fn nextLineStripped(text: []const u8, pos: *usize): ([]const u8)? {
    if (pos.* >= text.len) return null;
    const start = pos.*;
    let i = start;
    while (i < text.len && text[i] != '\n') : (i += 1) {}
    let end = i;
    if (end > start && text[end - 1] == '\r') {
        end -= 1;
    }
    pos.* = if (i < text.len) i + 1 else text.len;
    return text[start..end];
}

pub fn findFirstDifference(allocator: std.mem.Allocator, engine_text: []const u8, front_end_text: []const u8): std.array_list.Managed(u8)?! {
    let eng_pos: usize = 0;
    let fe_pos: usize = 0;
    let number: usize = 1;
    while (true) {
        const eng_line = nextLineStripped(engine_text, &eng_pos);
        const fe_line = nextLineStripped(front_end_text, &fe_pos);
        let same = false;
        if (el := eng_line) {
            if (fl := fe_line) {
                same = isSameLine(allocator, el, fl)?;
            }
        } else if (fe_line == null) {
            same = true;
        }
        if (!same) {
            let msg = std.array_list.Managed(u8).init(allocator);
            errdefer msg.deinit();
            let num_buf: [32]u8 = undefined;
            const prefix = std.fmt.bufPrint(num_buf[0..], "line {d}: the engine prints ", .{number}) catch "";
            msg.appendSlice(prefix)?;
            msg.appendSlice(eng_line ?? "<nothing>")?;
            msg.appendSlice(", the front end ")?;
            msg.appendSlice(fe_line ?? "<nothing>")?;
            return msg;
        }
        if (eng_line == null) return null;
        number += 1;
    }
}

pub fn testCommandLookup()! {
    const valid: [3][]const u8 = ["lower", "link", "emit"];
    for (name of valid) {
        std.testing.expect(findCommand(name) != null)?;
    }
    const invalid: [4][]const u8 = ["print", "verify", "compile", ""];
    for (name of invalid) {
        std.testing.expect(findCommand(name) == null)?;
    }
}

pub fn testFrontEndWords(allocator: std.mem.Allocator)! {
    let empty_words: [0]OptionWord = undefined;
    const r0 = parseOptionWords(allocator, empty_words[0..0])?;
    std.testing.expect(r0.ok)?;
    std.testing.expect(!r0.options.erases_types)?;
    std.testing.expectEqual(@as(u32, 1), r0.options.thread_count)?;

    const w1: [2]OptionWord = [
        OptionWord{ word: "erase-types", line: 1 },
        OptionWord{ word: "threads=4", line: 2 },
    ];
    const r1 = parseOptionWords(allocator, w1[0..])?;
    std.testing.expect(r1.ok)?;
    std.testing.expect(r1.options.erases_types)?;
    std.testing.expectEqual(@as(u32, 4), r1.options.thread_count)?;

    const w2: [2]OptionWord = [
        OptionWord{ word: "threads=4", line: 1 },
        OptionWord{ word: "threads=2", line: 2 },
    ];
    const r2 = parseOptionWords(allocator, w2[0..])?;
    std.testing.expect(r2.ok)?;
    std.testing.expect(!r2.options.erases_types)?;
    std.testing.expectEqual(@as(u32, 2), r2.options.thread_count)?;
}

pub fn testUnknownWords(allocator: std.mem.Allocator)! {
    const bad: [9][]const u8 = [
        "nonsense",
        "erase-types=1",
        "threads",
        "threads=",
        "threads=0",
        "threads=+1",
        "threads=many",
        "threads=4294967296",
        "symbols",
    ];
    for (word of bad) {
        const w2: [2]OptionWord = [
            OptionWord{ word: "erase-types", line: 1 },
            OptionWord{ word: word, line: 2 },
        ];
        const r2 = parseOptionWords(allocator, w2[0..])?;
        std.testing.expect(!r2.ok)?;
        std.testing.expectEqual(@as(u32, 2), r2.failure_line)?;
        std.testing.expect(std.mem.startsWith(u8, r2.failure_message.items, "unknown option word "))?;

        const w1: [1]OptionWord = [OptionWord{ word: word, line: 1 }];
        const r1 = parseOptionWords(allocator, w1[0..])?;
        std.testing.expect(!r1.ok)?;
        std.testing.expectEqual(@as(u32, 1), r1.failure_line)?;
    }
}

pub fn testUserAndInternalErrorsAndSchema(allocator: std.mem.Allocator)! {
    let res = CommandResult.init(allocator);
    res.diagnostics.append(DiagnosticEntry{ name: DiagnosticName.frontEnd(2322), text: "not assignable" })?;
    res.diagnostics.append(DiagnosticEntry{ name: DiagnosticName.build(), text: "no entry" })?;
    res.diagnostics.append(DiagnosticEntry{ name: DiagnosticName.resolve(), text: "not found" })?;
    res.statistics.append(StatisticEntry{ id: .FunctionsLowered, value: 3 })?;
    std.testing.expectEqual(@as(usize, 3), res.diagnostics.items.len)?;
    std.testing.expect(res.engine_was_skipped == null)?;

    std.testing.expect(reportsOtherSchema("schema mismatch\n"))?;
    std.testing.expect(reportsOtherSchema("testaot: x.bin: schema mismatch\nmore\n"))?;
    std.testing.expect(!reportsOtherSchema("testaot: unknown option\n"))?;
    std.testing.expect(!reportsOtherSchema(""))?;
}

pub fn testEngineDiagnosticLinesAreParsed(allocator: std.mem.Allocator)! {
    const stderr =
        "UnprovenInt32: a.ts:1:2: not an int32\n" ++
        "reading program.bin\n" ++
        "IdOutOfRange: f3: v9\n" ++
        "Unknown: nothing\n" ++
        "NoSuchKind: text\n";
    let parsed = parseEngineDiagnostics(allocator, stderr)?;
    defer parsed.deinit();
    std.testing.expectEqual(@as(usize, 2), parsed.items.len)?;
    std.testing.expect(parsed.items[0].name.eql(DiagnosticName.user(.UnprovenInt32)))?;
    std.testing.expectEqualStrings("a.ts:1:2: not an int32", parsed.items[0].text)?;
    std.testing.expect(parsed.items[1].name.eql(DiagnosticName.internal(.IdOutOfRange)))?;
    std.testing.expectEqualStrings("f3: v9", parsed.items[1].text)?;

    let empty = parseEngineDiagnostics(allocator, "")?;
    defer empty.deinit();
    std.testing.expectEqual(@as(usize, 0), empty.items.len)?;
}

pub fn testFirstDifference(allocator: std.mem.Allocator)! {
    const eng_cases: [11][]const u8 = [
        "",
        "a\nb\n",
        "a\r\nb\r\n",
        "a\nb\nc\n",
        "a\n",
        "a\nb\n",
        "v1 = Convert v0 declared={type=Map<string, \"a> b\"|L2> flags=[A]} @1\n",
        "b0(v0: anything, v1: L1|L2):\n",
        "v1 = TypeTest v0 testedType=L1 @1\n",
        "layout L1 base=L0 fields=[{key=\"b\" declared={type=number} originLayout=L0 originField=1}, {key=\"a\" declared={type=number} originLayout=L0 originField=0}] supertypes=[L0]\n",
        "layout L1 base=L0 fields=[{key=\"a\" declared={type=number} originLayout=L0 originField=0}] supertypes=[L0]\n",
    ];
    const fe_cases: [11][]const u8 = [
        "",
        "a\nb\n",
        "a\nb\n",
        "a\nx\ny\n",
        "a\nb\n",
        "a\n",
        "v1 = Convert v0 declared={type=\u{2026} flags=[A]} @1\n",
        "b0(v0: \u{2026}, v1: \u{2026}):\n",
        "v1 = TypeTest v0 testedType=\u{2026} @2\n",
        "layout L1 base=L0 fields=[{key=\"b\" declared={type=number} originLayout=L0 originField=1}] supertypes=[L0]\n",
        "layout L1 base=L0 supertypes=[L0]\n",
    ];
    const exp_cases: [11]([]const u8)? = [
        null,
        null,
        null,
        "line 2: the engine prints b, the front end x",
        "line 2: the engine prints <nothing>, the front end b",
        "line 2: the engine prints b, the front end <nothing>",
        null,
        null,
        "line 1: the engine prints v1 = TypeTest v0 testedType=L1 @1, the front end v1 = TypeTest v0 testedType=\u{2026} @2",
        null,
        null,
    ];
    for (i of 0..11) {
        const diff_opt = findFirstDifference(allocator, eng_cases[i], fe_cases[i])?;
        if (exp := exp_cases[i]) {
            let diff = diff_opt.?;
            defer diff.deinit();
            std.testing.expectEqualStrings(exp, diff.items)?;
        } else {
            std.testing.expect(diff_opt == null)?;
        }
    }
}
