// Source: bun-v1.5.0 src/aot/diagnostics/ignore_comments.rs | Eco: decouple

import sink from "./sink.cp";

pub const Span = sink.Span;
pub const Entry = sink.Entry;
pub const Msg = sink.Msg;
pub const MsgKind = sink.MsgKind;
pub const FileOrigin = sink.FileOrigin;
pub const Diagnostics = sink.Diagnostics;

pub const IGNORE_COMMENT_MARKER: []const u8 = "bun-ignore";
pub const COMPUTED_IMPORT_PATH: u32 = 100_064;
pub const IGNORE_COMMENT_SILENCES_NOTHING: u32 = 100_099;

pub struct IgnoredCode {
    number: u32,
    has_silenced: bool,
    has_met_error: bool,
    complaint: Msg?,
    error_complaint: Msg?,

    ~init() {
        if (*c := _.complaint) c.~init();
        if (*ec := _.error_complaint) ec.~init();
    }
}

pub struct IgnoreComment {
    file: std.array_list.Managed(u8),
    line: i64,
    silenced_code: Span,
    codes: std.array_list.Managed(IgnoredCode),

    ~init() {
        _.file.deinit();
        for (*c of _.codes.items) c.~init();
        _.codes.deinit();
    }
}

pub struct IgnoreCommentOptions {
    should_report_stale: bool,
    should_list_silenced: bool,
}

pub struct CommentRange {
    marker: u32,
    end: u32,
}

pub fn canBeSilenced(number: u32): bool {
    return number >= 100_000 && number <= 100_999 && number != IGNORE_COMMENT_SILENCES_NOTHING;
}

fn isAsciiWhitespace(b: u8): bool {
    return b == ' ' || b == '\t' || b == '\n' || b == '\r' || b == 0x0B || b == 0x0C;
}

fn isAsciiDigit(b: u8): bool {
    return b >= '0' && b <= '9';
}

fn isAsciiAlnum(b: u8): bool {
    return isAsciiDigit(b) || (b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z');
}

fn trimAsciiStart(s: []const u8): []const u8 {
    let i: usize = 0;
    while (i < s.len && isAsciiWhitespace(s[i])) : (i += 1) {}
    return s[i..];
}

fn trimAscii(s: []const u8): []const u8 {
    const start_trimmed = trimAsciiStart(s);
    let end = start_trimmed.len;
    while (end > 0 && isAsciiWhitespace(start_trimmed[end - 1])) : (end -= 1) {}
    return start_trimmed[0..end];
}

pub fn textAfterMarker(text: []const u8, comment: CommentRange): ([]const u8)? {
    const start = @as(usize, comment.marker);
    const end = @as(usize, comment.end);
    if (start > end || end > text.len) return null;
    const raw = text[start..end];
    if (!std.mem.startsWith(u8, raw, IGNORE_COMMENT_MARKER)) return null;
    let rest = raw[IGNORE_COMMENT_MARKER.len..];
    if (std.mem.endsWith(u8, rest, "*/")) {
        rest = rest[0 .. rest.len - 2];
    }
    if (rest.len > 0 && !isAsciiWhitespace(rest[0])) return null;
    return rest;
}

pub fn startOfLine(text: []const u8, at: usize): usize {
    let before = @min(at, text.len);
    while (before > 0) {
        before -= 1;
        const b = text[before];
        if (b == '\n' || b == '\r') return before + 1;
        if (b == 0xE2 && before + 2 < text.len && text[before + 1] == 0x80
            && (text[before + 2] == 0xA8 || text[before + 2] == 0xA9))
        {
            return before + 3;
        }
    }
    return 0;
}

pub fn endOfLine(text: []const u8, at: usize): usize {
    let end = @min(at, text.len);
    while (end < text.len) {
        const b = text[end];
        if (b == '\n' || b == '\r') return end;
        if (b == 0xE2 && end + 2 < text.len && text[end + 1] == 0x80
            && (text[end + 2] == 0xA8 || text[end + 2] == 0xA9))
        {
            return end;
        }
        end += 1;
    }
    return text.len;
}

pub fn skipLineTerminator(text: []const u8, at: usize): usize {
    if (at >= text.len) return at;
    if (text[at] == '\r' && at + 1 < text.len && text[at + 1] == '\n') return at + 2;
    if (text[at] == 0xE2) return @min(at + 3, text.len);
    return at + 1;
}

fn skipBlanks(text: []const u8, from_pos: usize, to_pos: usize): usize {
    const trimmed = trimAsciiStart(text[from_pos..to_pos]);
    return to_pos - trimmed.len;
}

pub fn findSilencedCode(text: []const u8, comment: CommentRange): usize {
    const marker = @as(usize, comment.marker);
    const end = @as(usize, comment.end);
    const line_start = startOfLine(text, marker);
    let line_end = endOfLine(text, end);

    const opening = trimAscii(text[line_start..marker]);
    let opening_only_comment_chars = true;
    for (b of opening) {
        if (b != '/' && b != '*' && b != '{') {
            opening_only_comment_chars = false;
            break;
        }
    }
    if (!opening_only_comment_chars) return skipBlanks(text, line_start, marker);

    const trailing = trimAscii(text[end..line_end]);
    if (trailing.len > 0 && !std.mem.eql(u8, trailing, "}")) {
        return skipBlanks(text, end, line_end);
    }

    while (line_end < text.len) {
        const next_start = skipLineTerminator(text, line_end);
        line_end = endOfLine(text, next_start);
        const code_pos = skipBlanks(text, next_start, line_end);
        if (code_pos < line_end && !std.mem.startsWith(u8, text[code_pos..], "//")) {
            return code_pos;
        }
    }
    return text.len;
}

pub fn parseCodes(allocator: std.mem.Allocator, written: []const u8): std.array_list.Managed(u32)! {
    let codes = std.array_list.Managed(u32).init(allocator);
    let i: usize = 0;
    while (i < written.len) {
        while (i < written.len && (isAsciiWhitespace(written[i]) || written[i] == ',' || written[i] == ';')) : (i += 1) {}
        if (i >= written.len) break;
        const word_start = i;
        while (i < written.len && !isAsciiWhitespace(written[i]) && written[i] != ',' && written[i] != ';') : (i += 1) {}
        const word = written[word_start..i];
        if (!std.mem.startsWith(u8, word, "TS")) break;
        const rest = word[2..];
        let digits: usize = 0;
        while (digits < rest.len && isAsciiDigit(rest[digits])) : (digits += 1) {}
        if (digits == 0) break;
        const tail = rest[digits..];
        if (tail.len > 0 && isAsciiAlnum(tail[0])) break;
        const num = std.fmt.parseInt(u32, rest[0..digits], 10) catch break;
        codes.append(num)?;
        if (tail.len > 0) break;
    }
    return move codes;
}

pub fn isEditedByUser(origin: FileOrigin): bool {
    return switch (origin) {
        .ProgramSource, .TestedSource, .ProgramJavaScript => true,
        else => false,
    };
}

pub fn silence(comments: []IgnoreComment, entry: Entry): bool {
    const number = entry.key.code;
    if (!canBeSilenced(number)) return false;
    const is_error = entry.message.kind != .Warn && entry.message.kind != .Note;
    let is_silenced = false;
    for (*comment of comments) {
        if (comment.line != entry.key.line) continue;
        if (!std.mem.eql(u8, comment.file.items, entry.key.file.items)) continue;
        for (*code of comment.codes.items) {
            if (code.number == number) {
                if (is_error) code.has_met_error = true;
                if (!is_error) code.has_silenced = true;
                is_silenced = !is_error;
            }
        }
    }
    return is_silenced;
}

pub struct IgnoreCommentState {
    comments: std.array_list.Managed(IgnoreComment),
    withheld: std.array_list.Managed(Entry),

    static fn init(allocator: std.mem.Allocator): IgnoreCommentState {
        return IgnoreCommentState{
            comments: std.array_list.Managed(IgnoreComment).init(allocator),
            withheld: std.array_list.Managed(Entry).init(allocator),
        };
    }

    ~init() {
        for (*c of _.comments.items) c.~init();
        _.comments.deinit();
        for (*w of _.withheld.items) w.~init();
        _.withheld.deinit();
    }

    fn buildComment(
        *_,
        allocator: std.mem.Allocator,
        file_path: []const u8,
        line: i64,
        silenced_code: Span,
        written: []const u8,
        options: IgnoreCommentOptions,
    )! {
        let numbers = parseCodes(allocator, written)?;
        defer numbers.deinit();
        if (numbers.items.len == 0) return;

        let codes = std.array_list.Managed(IgnoredCode).init(allocator);
        for (num of numbers.items) {
            let reason_buf: [128]u8 = undefined;
            let complaint: Msg? = null;
            if (num == IGNORE_COMMENT_SILENCES_NOTHING) {
                const s = std.fmt.bufPrint(&reason_buf, "TS{d} can't be silenced", .{ num }) catch "";
                complaint = makeComplaintMsg(allocator, s)?;
            } else if (canBeSilenced(num)) {
                if (options.should_report_stale) {
                    const s = std.fmt.bufPrint(&reason_buf, "the build reports no TS{d} on the line it applies to", .{ num }) catch "";
                    complaint = makeComplaintMsg(allocator, s)?;
                }
            } else {
                const s = std.fmt.bufPrint(&reason_buf, "TS{d} isn't one of the compiler's own warnings, which are TS100000 to TS100999", .{ num }) catch "";
                complaint = makeComplaintMsg(allocator, s)?;
            }
            const err_s = std.fmt.bufPrint(&reason_buf, "TS{d} is an error here, and a comment can't silence an error", .{ num }) catch "";
            codes.append(IgnoredCode{
                number: num,
                has_silenced: false,
                has_met_error: false,
                complaint: move complaint,
                error_complaint: makeComplaintMsg(allocator, err_s)?,
            })?;
        }
        let fpath = std.array_list.Managed(u8).init(allocator);
        fpath.appendSlice(file_path)?;
        _.comments.append(IgnoreComment{
            file: move fpath,
            line: line,
            silenced_code: silenced_code,
            codes: move codes,
        })?;
    }

    fn applyTo(*_, diags: *Diagnostics)! {
        if (_.comments.items.len == 0) return;
        for (entry of _.withheld.items) {
            * = silence(_.comments.items, entry);
        }
        let kept = std.array_list.Managed(Entry).init(diags.allocator);
        for (i of 0..diags.entries.items.len) {
            let entry = diags.entries.items[i];
            if (!silence(_.comments.items, entry)) {
                kept.append(entry)?;
            } else if (diags.should_list_silenced) {
                let text = std.array_list.Managed(u8).init(diags.allocator);
                text.appendSlice("Silenced by bun-ignore: ")?;
                text.appendSlice(entry.message.data.text.items)?;
                entry.message.kind = .Note;
                entry.message.data.text.deinit();
                entry.message.data.text = move text;
                const code = entry.key.code;
                entry.key.~init();
                kept.append(Entry.init(diags.allocator, code, move entry.message)?)?;
            } else {
                entry.~init();
            }
        }
        diags.entries.clearRetainingCapacity();
        for (e of kept.items) diags.entries.append(e)?;
        kept.deinit();

        for (*comment of _.comments.items) {
            for (*code of comment.codes.items) {
                const is_judged = diags.has_run_to_end || !canBeSilenced(code.number);
                if (code.has_met_error) {
                    if (ec := code.error_complaint) {
                        code.error_complaint = null;
                        diags.addMessage(IGNORE_COMMENT_SILENCES_NOTHING, move ec)?;
                    }
                } else if (!code.has_silenced && is_judged) {
                    if (c := code.complaint) {
                        code.complaint = null;
                        diags.addMessage(IGNORE_COMMENT_SILENCES_NOTHING, move c)?;
                    }
                }
            }
        }
    }
}

fn makeComplaintMsg(allocator: std.mem.Allocator, text: []const u8): Msg! {
    let buf = std.array_list.Managed(u8).init(allocator);
    buf.appendSlice(text)?;
    return Msg{
        kind: .Warn,
        data: sink.MsgData{ text: move buf, location: null },
        notes: std.array_list.Managed(sink.MsgData).init(allocator),
    };
}
