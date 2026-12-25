// Source: bun-v1.5.0 src/text_diff/patch.rs | Eco: standalone
import std from "std";
import bun from "bun";
import vec from "./vec.zig";
import core from "./core.zig";

pub const DiffVec = vec.DiffVec;
pub const CodeUnits = vec.CodeUnits;
pub const Hunk = core.Hunk;
pub const Edit = core.Edit;

pub const NO_NEWLINE: []const u8 = "\\ No newline at end of file";
const MAX_QUOTED: usize = 256;
const HASH_BASE: u64 = 0x9E37_79B9_7F4A_7C15;
const WORK_BASE: usize = 1 << 22;
const WORK_PER_UNIT: usize = 16;

pub struct Range {
    start: usize = 0,
    end: usize = 0,

    fn len(): usize {
        return _.end - _.start;
    }

    fn isEmpty(): bool {
        return _.start == _.end;
    }
}

pub union(enum) PatchLine {
    context: Range,
    delete: Range,
    insert: Range,
    no_newline: void,
}

pub struct PatchHunk {
    old_start: usize = 0,
    old_lines: usize = 0,
    new_start: usize = 0,
    new_lines: usize = 0,
    lines: DiffVec<PatchLine>,

    fn deinit(*_) {
        _.lines.~init();
    }
}

pub struct ParsedHunk {
    old_start: usize = 0,
    old_lines: usize = 0,
    new_start: usize = 0,
    new_lines: usize = 0,
    lines: DiffVec<Range>,

    fn deinit(*_) {
        _.lines.~init();
    }
}

pub struct GitHeader {
    has_old_mode: bool = false,
    old_mode: DiffVec<u16>,
    has_new_mode: bool = false,
    new_mode: DiffVec<u16>,
    is_rename: bool = false,
    is_copy: bool = false,
    is_create: bool = false,
    is_delete: bool = false,
    is_binary: bool = false,

    static fn init(): GitHeader {
        return GitHeader{
            has_old_mode: false,
            old_mode: DiffVec<u16>.init(),
            has_new_mode: false,
            new_mode: DiffVec<u16>.init(),
            is_rename: false,
            is_copy: false,
            is_create: false,
            is_delete: false,
            is_binary: false,
        };
    }

    fn setOldMode(*_, move old_mode_in: DiffVec<u16>) {
        _.old_mode.~init();
        _.old_mode = move old_mode_in;
        _.has_old_mode = true;
    }

    fn setNewMode(*_, move new_mode_in: DiffVec<u16>) {
        _.new_mode.~init();
        _.new_mode = move new_mode_in;
        _.has_new_mode = true;
    }

    fn deinit(*_) {
        _.old_mode.~init();
        _.new_mode.~init();
    }
}

pub struct FilePatch {
    has_index: bool = false,
    index: DiffVec<u16>,
    has_old_file_name: bool = false,
    old_file_name: DiffVec<u16>,
    has_old_header: bool = false,
    old_header: DiffVec<u16>,
    has_new_file_name: bool = false,
    new_file_name: DiffVec<u16>,
    has_new_header: bool = false,
    new_header: DiffVec<u16>,
    has_git: bool = false,
    git: GitHeader,
    lost_cr: bool = false,
    hunks: DiffVec<ParsedHunk>,

    static fn init(): FilePatch {
        return FilePatch{
            has_index: false,
            index: DiffVec<u16>.init(),
            has_old_file_name: false,
            old_file_name: DiffVec<u16>.init(),
            has_old_header: false,
            old_header: DiffVec<u16>.init(),
            has_new_file_name: false,
            new_file_name: DiffVec<u16>.init(),
            has_new_header: false,
            new_header: DiffVec<u16>.init(),
            has_git: false,
            git: GitHeader.init(),
            lost_cr: false,
            hunks: DiffVec<ParsedHunk>.init(),
        };
    }

    fn isEmpty(): bool {
        return !_.has_git && !_.has_index && !_.has_old_file_name && _.hunks.isEmpty();
    }

    fn isBinary(): bool {
        return _.has_git && _.git.is_binary;
    }

    fn setIndex(*_, move idx_in: DiffVec<u16>) {
        _.index.~init();
        _.index = move idx_in;
        _.has_index = true;
    }

    fn setOldFileName(*_, move ofn_in: DiffVec<u16>) {
        _.old_file_name.~init();
        _.old_file_name = move ofn_in;
        _.has_old_file_name = true;
    }

    fn setOldHeader(*_, move oh_in: DiffVec<u16>) {
        _.old_header.~init();
        _.old_header = move oh_in;
        _.has_old_header = true;
    }

    fn setNewFileName(*_, move nfn_in: DiffVec<u16>) {
        _.new_file_name.~init();
        _.new_file_name = move nfn_in;
        _.has_new_file_name = true;
    }

    fn setNewHeader(*_, move nh_in: DiffVec<u16>) {
        _.new_header.~init();
        _.new_header = move nh_in;
        _.has_new_header = true;
    }

    fn deinit(*_) {
        _.index.~init();
        _.old_file_name.~init();
        _.old_header.~init();
        _.new_file_name.~init();
        _.new_header.~init();
        _.git.deinit();
        let i: usize = 0;
        const n = _.hunks.len();
        const hs = _.hunks.sliceMut();
        while (i < n) : (i += 1) {
            hs[i].deinit();
        }
        _.hunks.~init();
    }
}

pub fn freePatchHunks(list: *DiffVec<PatchHunk>) {
    const hs = list.sliceMut();
    let i: usize = 0;
    while (i < hs.len) : (i += 1) {
        hs[i].deinit();
    }
    list.~init();
}

pub fn freeFilePatches(list: *DiffVec<FilePatch>) {
    const fs = list.sliceMut();
    let i: usize = 0;
    while (i < fs.len) : (i += 1) {
        fs[i].deinit();
    }
    list.~init();
}

pub struct MissingFileHeaderErr {
    marker: []const u8,
    name: DiffVec<u16>,
}

pub struct InvalidLineErr {
    at: usize,
    line: DiffVec<u16>,
}

pub struct ExtraLinesErr {
    at: usize,
    old_lines: usize,
    new_lines: usize,
}

pub union(enum) ParseError {
    missing_file_header: MissingFileHeaderErr,
    invalid_hunk_header: usize,
    invalid_line: InvalidLineErr,
    added_count: usize,
    removed_count: usize,
    extra_lines: ExtraLinesErr,

    fn deinit(*_) {
        switch (_) {
            .missing_file_header *m => m.name.~init(),
            .invalid_line *inv => inv.line.~init(),
            else => {},
        }
    }
}

pub union(enum) ParseResult {
    ok: DiffVec<FilePatch>,
    @"err": ParseError,
}

pub struct MismatchLine {
    line: usize,
    expected: DiffVec<u16>,
    has_found: bool,
    found: DiffVec<u16>,

    fn deinit(*_) {
        _.expected.~init();
        _.found.~init();
    }
}

pub union(enum) Mismatch {
    line: MismatchLine,
    already_applied: void,
    order: void,
    last_newline: void,

    fn deinit(*_) {
        switch (_) {
            .line *ml => ml.deinit(),
            else => {},
        }
    }
}

pub struct InvalidOpErr {
    hunk: usize,
    line: usize,
}

pub struct MismatchErr {
    hunk: usize,
    reason: Mismatch,
}

pub union(enum) ApplyError {
    invalid_operation: InvalidOpErr,
    mismatch: MismatchErr,

    fn deinit(*_) {
        switch (_) {
            .mismatch *m => m.reason.deinit(),
            else => {},
        }
    }
}

pub union(enum) ApplyResultLatin1 {
    ok: DiffVec<u8>,
    @"err": ApplyError,
}

pub union(enum) ApplyResultUtf16 {
    ok: DiffVec<u16>,
    @"err": ApplyError,
}

pub struct HunkToApply {
    old_start: u32,
    lines: []const CodeUnits,
}

// ───────────────────────────── helpers ─────────────────────────────

fn isUnit(s: CodeUnits, idx: usize, b: u8): bool {
    return idx < s.len() && s.at(idx) == @as(u16, b);
}

fn isFirst(s: CodeUnits, b: u8): bool {
    return s.len() > 0 && s.at(0) == @as(u16, b);
}

fn isLast(s: CodeUnits, b: u8): bool {
    const n = s.len();
    return n > 0 && s.at(n - 1) == @as(u16, b);
}

fn lineStart(text: CodeUnits, pos: usize): usize {
    if (pos == 0) return 0;
    if (nl := vec.lastIndexOfByte(text, pos, '\n')) {
        return nl + 1;
    }
    return 0;
}

fn lineEnd(text: CodeUnits, start: usize): usize {
    if (nl := vec.indexOfByte(text, start, '\n')) {
        return nl + 1;
    }
    return text.len();
}

fn countNewlines(text: CodeUnits): usize {
    let count: usize = 0;
    let pos: usize = 0;
    const n = text.len();
    while (pos < n) {
        if (nl := vec.indexOfByte(text, pos, '\n')) {
            count += 1;
            pos = nl + 1;
        } else {
            break;
        }
    }
    return count;
}

fn countLines(text: CodeUnits): usize {
    const n = text.len();
    if (n == 0) return 0;
    const nl = countNewlines(text);
    return if (text.at(n - 1) == '\n') nl else nl + 1;
}

fn isJsWhitespace(u: u32): bool {
    return switch (u) {
        0x09..=0x0D,
        0x20,
        0xA0,
        0x1680,
        0x2000..=0x200A,
        0x2028,
        0x2029,
        0x202F,
        0x205F,
        0x3000,
        0xFEFF,
        => true,
        else => false,
    };
}

fn isJsLineTerminator(u: u32): bool {
    return u == 0x0A || u == 0x0D || u == 0x2028 || u == 0x2029;
}

fn isDigit(u: u32): bool {
    return u >= 0x30 && u <= 0x39;
}

fn isWord(u: u32): bool {
    if (u >= 0x80) return false;
    return u == 0x5F || (u >= '0' && u <= '9') || (u >= 'A' && u <= 'Z') || (u >= 'a' && u <= 'z');
}

fn trimUnits(text: CodeUnits): CodeUnits {
    let lo: usize = 0;
    let hi: usize = text.len();
    while (lo < hi && isJsWhitespace(@as(u32, text.at(lo)))) {
        lo += 1;
    }
    while (hi > lo && isJsWhitespace(@as(u32, text.at(hi - 1)))) {
        hi -= 1;
    }
    return text.sub(lo, hi);
}

fn withoutCr(line: CodeUnits): CodeUnits {
    const n = line.len();
    if (n > 0 && line.at(n - 1) == '\r') {
        return line.sub(0, n - 1);
    }
    return line;
}

fn stripPrefix(text: CodeUnits, prefix: []const u8): CodeUnits? {
    if (text.len() < prefix.len) return null;
    let i: usize = 0;
    while (i < prefix.len) : (i += 1) {
        if (text.at(i) != @as(u16, prefix[i])) return null;
    }
    return text.sub(prefix.len, text.len());
}

fn stripPrefixUnits(text: CodeUnits, prefix: CodeUnits): CodeUnits? {
    if (text.len() < prefix.len()) return null;
    if (!vec.isSameUnits(text.sub(0, prefix.len()), prefix)) return null;
    return text.sub(prefix.len(), text.len());
}

fn startsWithSpace(text: CodeUnits): bool {
    return text.len() > 0 && isJsWhitespace(@as(u32, text.at(0)));
}

fn widenUnits(text: CodeUnits): DiffVec<u16> {
    const n = text.len();
    let widened = DiffVec<u16>.withCapacity(n);
    switch (text) {
        .latin1 s => {
            let i: usize = 0;
            while (i < n) : (i += 1) {
                widened.push(@as(u16, s[i]));
            }
        },
        .utf16 s => {
            widened.appendSlice(s);
        },
    }
    return move widened;
}

fn appendUtf16AsUtf8(out: *DiffVec<u8>, units: []const u16) {
    let i: usize = 0;
    while (i < units.len) {
        const u = units[i];
        if (u < 0x80) {
            out.push(@as(u8, @intCast(u)));
            i += 1;
        } else if (u < 0x800) {
            out.push(@as(u8, @intCast(0xC0 | (u >> 6))));
            out.push(@as(u8, @intCast(0x80 | (u & 0x3F))));
            i += 1;
        } else if (u >= 0xD800 && u <= 0xDBFF && i + 1 < units.len && units[i + 1] >= 0xDC00 && units[i + 1] <= 0xDFFF) {
            const hi = @as(u32, u - 0xD800);
            const lo = @as(u32, units[i + 1] - 0xDC00);
            const cp: u32 = 0x10000 + ((hi << 10) | lo);
            out.push(@as(u8, @intCast(0xF0 | (cp >> 18))));
            out.push(@as(u8, @intCast(0x80 | ((cp >> 12) & 0x3F))));
            out.push(@as(u8, @intCast(0x80 | ((cp >> 6) & 0x3F))));
            out.push(@as(u8, @intCast(0x80 | (cp & 0x3F))));
            i += 2;
        } else {
            // Unpaired surrogate or BMP
            const cp: u32 = if (u >= 0xD800 && u <= 0xDFFF) 0xFFFD else @as(u32, u);
            out.push(@as(u8, @intCast(0xE0 | (cp >> 12))));
            out.push(@as(u8, @intCast(0x80 | ((cp >> 6) & 0x3F))));
            out.push(@as(u8, @intCast(0x80 | (cp & 0x3F))));
            i += 1;
        }
    }
}

fn appendUtf8AsUtf16(out: *DiffVec<u16>, bytes: []const u8) {
    let i: usize = 0;
    while (i < bytes.len) {
        const b0 = bytes[i];
        if (b0 < 0x80) {
            out.push(@as(u16, b0));
            i += 1;
        } else if (b0 >= 0xC2 && b0 <= 0xDF && i + 1 < bytes.len && (bytes[i + 1] & 0xC0) == 0x80) {
            const cp = (@as(u16, b0 & 0x1F) << 6) | @as(u16, bytes[i + 1] & 0x3F);
            out.push(cp);
            i += 2;
        } else if (b0 >= 0xE0 && b0 <= 0xEF && i + 2 < bytes.len && (bytes[i + 1] & 0xC0) == 0x80 && (bytes[i + 2] & 0xC0) == 0x80) {
            const cp: u32 = (@as(u32, b0 & 0x0F) << 12) | (@as(u32, bytes[i + 1] & 0x3F) << 6) | @as(u32, bytes[i + 2] & 0x3F);
            if (cp >= 0x800 && !(cp >= 0xD800 && cp <= 0xDFFF)) {
                out.push(@as(u16, @intCast(cp)));
                i += 3;
            } else {
                out.push(0xFFFD);
                i += 1;
            }
        } else if (b0 >= 0xF0 && b0 <= 0xF4 && i + 3 < bytes.len && (bytes[i + 1] & 0xC0) == 0x80 && (bytes[i + 2] & 0xC0) == 0x80 && (bytes[i + 3] & 0xC0) == 0x80) {
            const cp: u32 = (@as(u32, b0 & 0x07) << 18) | (@as(u32, bytes[i + 1] & 0x3F) << 12) | (@as(u32, bytes[i + 2] & 0x3F) << 6) | @as(u32, bytes[i + 3] & 0x3F);
            if (cp >= 0x10000 && cp <= 0x10FFFF) {
                const v = cp - 0x10000;
                out.push(@as(u16, @intCast(0xD800 + (v >> 10))));
                out.push(@as(u16, @intCast(0xDC00 + (v & 0x3FF))));
                i += 4;
            } else {
                out.push(0xFFFD);
                i += 1;
            }
        } else {
            out.push(0xFFFD);
            i += 1;
        }
    }
}

fn appendUsizeDecimal(out: *DiffVec<u8>, val: usize) {
    let buf: [32]u8 = undefined;
    const s = std.fmt.bufPrint(&buf, "{d}", .{ val }) catch unreachable;
    out.appendSlice(s);
}

fn appendDebugQuotedUtf16(out: *DiffVec<u8>, units: []const u16) {
    out.push('"');
    let utf8 = DiffVec<u8>.withCapacity(units.len);
    appendUtf16AsUtf8(&utf8, units);
    const bytes = utf8.slice();
    let i: usize = 0;
    while (i < bytes.len) : (i += 1) {
        const b = bytes[i];
        switch (b) {
            '\\' => out.appendSlice("\\\\"),
            '"' => out.appendSlice("\\\""),
            '\n' => out.appendSlice("\\n"),
            '\r' => out.appendSlice("\\r"),
            '\t' => out.appendSlice("\\t"),
            0x00..=0x08, 0x0B..=0x0C, 0x0E..=0x1F, 0x7F => {
                let hex: [8]u8 = undefined;
                const s = std.fmt.bufPrint(&hex, "\\u{{{x}}}", .{ b }) catch unreachable;
                out.appendSlice(s);
            },
            else => out.push(b),
        }
    }
    out.push('"');
}

pub fn formatParseError(e: *const ParseError, out: *DiffVec<u8>) {
    switch (e.*) {
        .missing_file_header m => {
            out.appendSlice("Missing \"");
            out.appendSlice(m.marker);
            out.appendSlice(" ...\" file header for ");
            const s = m.name.slice();
            const n = @min(s.len, MAX_QUOTED);
            appendUtf16AsUtf8(out, s[0..n]);
        },
        .invalid_hunk_header at => {
            out.appendSlice("Hunk at line ");
            appendUsizeDecimal(out, at);
            out.appendSlice(" does not start with \"@@ -start,lines +start,lines @@\"");
        },
        .invalid_line inv => {
            out.appendSlice("Hunk at line ");
            appendUsizeDecimal(out, inv.at);
            out.appendSlice(" contained invalid line ");
            const s = inv.line.slice();
            const n = @min(s.len, MAX_QUOTED);
            appendUtf16AsUtf8(out, s[0..n]);
        },
        .added_count at => {
            out.appendSlice("Added line count did not match for hunk at line ");
            appendUsizeDecimal(out, at);
        },
        .removed_count at => {
            out.appendSlice("Removed line count did not match for hunk at line ");
            appendUsizeDecimal(out, at);
        },
        .extra_lines ex => {
            out.appendSlice("Hunk at line ");
            appendUsizeDecimal(out, ex.at);
            out.appendSlice(" has more lines than expected (expected ");
            appendUsizeDecimal(out, ex.old_lines);
            out.appendSlice(" old lines and ");
            appendUsizeDecimal(out, ex.new_lines);
            out.appendSlice(" new lines)");
        },
    }
}

pub fn formatMismatch(m: *const Mismatch, out: *DiffVec<u8>) {
    switch (m.*) {
        .line ml => {
            out.appendSlice("expected ");
            appendDebugQuotedUtf16(out, ml.expected.slice());
            out.appendSlice(" at line ");
            appendUsizeDecimal(out, ml.line);
            if (ml.has_found) {
                out.appendSlice(", found ");
                appendDebugQuotedUtf16(out, ml.found.slice());
            } else {
                out.appendSlice(", found the end of the source");
            }
        },
        .already_applied => out.appendSlice("the source already has its changes"),
        .order => out.appendSlice("it goes before the end of the previous hunk"),
        .last_newline => out.appendSlice("the source does not end as the hunk says"),
    }
}

// ───────────────────────────── create ─────────────────────────────

fn makePatchLine(op: u8, range: Range): PatchLine {
    if (op == '-') return PatchLine{ delete: range };
    if (op == '+') return PatchLine{ insert: range };
    return PatchLine{ context: range };
}

fn pushLine(lines: *DiffVec<PatchLine>, op: u8, text: CodeUnits, start: usize, end: usize) {
    if (end > start && text.at(end - 1) == '\n') {
        lines.push(makePatchLine(op, Range{ start: start, end: end - 1 }));
    } else {
        lines.push(makePatchLine(op, Range{ start: start, end: end }));
        lines.push(PatchLine{ no_newline: {} });
    }
}

fn pushLines(lines: *DiffVec<PatchLine>, op: u8, text: CodeUnits, start: usize, end: usize, count: usize) {
    let at = start;
    if (count > 16) {
        while (at < end) {
            if (nl := vec.indexOfByte(text, at, '\n')) {
                if (nl < end) {
                    lines.push(makePatchLine(op, Range{ start: at, end: nl }));
                    at = nl + 1;
                    continue;
                }
            }
            break;
        }
    } else {
        let i: usize = 1;
        while (i < count) : (i += 1) {
            const next_end = lineEnd(text, at);
            pushLine(lines, op, text, at, next_end);
            at = next_end;
        }
    }
    if (at < end) {
        pushLine(lines, op, text, at, end);
    }
}

pub fn hunks(a: CodeUnits, b: CodeUnits, edits: []const Edit, context: usize): DiffVec<PatchHunk> {
    let hunks_out = DiffVec<PatchHunk>.init();
    if (edits.len == 0) {
        let empty_hunks = DiffVec<PatchHunk>.init();
        return move empty_hunks;
    }
    const reach: usize = if (context > std.math.maxInt(usize) / 2) std.math.maxInt(usize) else context * 2;
    let g_start: usize = 0;
    while (g_start < edits.len) {
        let g_end: usize = g_start + 1;
        while (g_end < edits.len && edits[g_end].tokens.a_lo - edits[g_end - 1].tokens.a_hi <= reach) {
            g_end += 1;
        }
        const first = edits[g_start];
        const last = edits[g_end - 1];
        const before = @min(context, first.tokens.a_lo);
        let at = first.units.b_lo;
        let k: usize = 0;
        while (k < before) : (k += 1) {
            at = lineStart(b, at - 1);
        }
        const start_a = first.tokens.a_lo - before;
        const start_b = first.tokens.b_lo - before;
        let inserted: usize = 0;
        let gi = g_start;
        while (gi < g_end) : (gi += 1) {
            inserted += edits[gi].tokens.b_hi - edits[gi].tokens.b_lo;
        }
        let h_lines = DiffVec<PatchLine>.withCapacity((last.tokens.a_hi - start_a) + inserted + @min(context, 8) + 2);
        let line = start_a;
        gi = g_start;
        while (gi < g_end) : (gi += 1) {
            const ed = edits[gi];
            pushLines(&h_lines, ' ', b, at, ed.units.b_lo, ed.tokens.a_lo - line);
            pushLines(&h_lines, '-', a, ed.units.a_lo, ed.units.a_hi, ed.tokens.a_hi - ed.tokens.a_lo);
            pushLines(&h_lines, '+', b, ed.units.b_lo, ed.units.b_hi, ed.tokens.b_hi - ed.tokens.b_lo);
            at = ed.units.b_hi;
            line = ed.tokens.a_hi;
        }
        let after: usize = 0;
        const b_len = b.len();
        while (after < context && at < b_len) {
            const next_end = lineEnd(b, at);
            pushLine(&h_lines, ' ', b, at, next_end);
            at = next_end;
            after += 1;
        }
        hunks_out.push(PatchHunk{
            old_start: start_a + 1,
            old_lines: (last.tokens.a_hi - start_a) + after,
            new_start: start_b + 1,
            new_lines: (last.tokens.b_hi - start_b) + after,
            lines: move h_lines,
        });
        g_start = g_end;
    }
    return move hunks_out;
}

fn escapeLetter(byte: u8): u8? {
    return switch (byte) {
        0x07 => 'a',
        0x08 => 'b',
        '\t' => 't',
        '\n' => 'n',
        0x0B => 'v',
        0x0C => 'f',
        '\r' => 'r',
        '"' => '"',
        '\\' => '\\',
        else => null,
    };
}

fn unescapeLetter(ch: u16): u8? {
    return switch (ch) {
        'a' => 0x07,
        'b' => 0x08,
        't' => '\t',
        'n' => '\n',
        'v' => 0x0B,
        'f' => 0x0C,
        'r' => '\r',
        '"' => '"',
        '\\' => '\\',
        else => null,
    };
}

fn isPlainFileNameByte(byte: u8): bool {
    return byte >= 0x20 && byte <= 0x7E && byte != '"' && byte != '\\';
}

fn quoteFileName(name: []const u8): DiffVec<u8> {
    const is_padded = name.len > 0 && (name[0] == ' ' || name[name.len - 1] == ' ');
    let all_plain = !is_padded;
    if (all_plain) {
        let i: usize = 0;
        while (i < name.len) : (i += 1) {
            if (!isPlainFileNameByte(name[i])) {
                all_plain = false;
                break;
            }
        }
    }
    if (all_plain) {
        let plain_res = DiffVec<u8>.withCapacity(name.len);
        plain_res.appendSlice(name);
        return move plain_res;
    }
    let quoted_out = DiffVec<u8>.withCapacity(name.len + 2);
    quoted_out.push('"');
    let i: usize = 0;
    while (i < name.len) : (i += 1) {
        const b = name[i];
        if (isPlainFileNameByte(b)) {
            quoted_out.push(b);
        } else if (letter := escapeLetter(b)) {
            quoted_out.push('\\');
            quoted_out.push(letter);
        } else {
            quoted_out.push('\\');
            quoted_out.push('0' + ((b >> 6) & 7));
            quoted_out.push('0' + ((b >> 3) & 7));
            quoted_out.push('0' + (b & 7));
        }
    }
    quoted_out.push('"');
    return move quoted_out;
}

pub fn writeFileHeaderLatin1(out: *DiffVec<u8>, marker: []const u8, name: []const u8, header: []const u8) {
    out.appendSlice(marker);
    let quoted = quoteFileName(name);
    out.appendSlice(quoted.slice());
    if (header.len > 0 || std.mem.indexOfScalar(u8, name, ' ') != null) {
        out.push('\t');
        out.appendSlice(header);
    }
    out.push('\n');
}

pub fn writeFileHeaderUtf16(out: *DiffVec<u16>, marker: []const u8, name: []const u8, header: []const u16) {
    out.appendAscii(marker);
    let quoted = quoteFileName(name);
    out.appendAscii(quoted.slice());
    if (header.len > 0 || std.mem.indexOfScalar(u8, name, ' ') != null) {
        out.push('\t');
        out.appendSlice(header);
    }
    out.push('\n');
}

fn formatHunkRange(out: *DiffVec<u8>, start: usize, lines: usize) {
    if (lines == 0) {
        appendUsizeDecimal(out, start - 1);
        out.appendSlice(",0");
    } else if (lines == 1) {
        appendUsizeDecimal(out, start);
    } else {
        appendUsizeDecimal(out, start);
        out.push(',');
        appendUsizeDecimal(out, lines);
    }
}

fn formatHunkHeader(hunk: *const PatchHunk): DiffVec<u8> {
    let hdr_buf = DiffVec<u8>.withCapacity(32);
    hdr_buf.appendSlice("@@ -");
    formatHunkRange(&hdr_buf, hunk.old_start, hunk.old_lines);
    hdr_buf.appendSlice(" +");
    formatHunkRange(&hdr_buf, hunk.new_start, hunk.new_lines);
    hdr_buf.appendSlice(" @@\n");
    return move hdr_buf;
}

pub fn writeHunkLatin1(out: *DiffVec<u8>, hunk: *const PatchHunk, a: []const u8, b: []const u8) {
    let hdr = formatHunkHeader(hunk);
    out.appendSlice(hdr.slice());
    const ls = hunk.lines.slice();
    let i: usize = 0;
    while (i < ls.len) : (i += 1) {
        switch (ls[i]) {
            .context r => {
                out.push(' ');
                out.appendSlice(b[r.start..r.end]);
            },
            .delete r => {
                out.push('-');
                out.appendSlice(a[r.start..r.end]);
            },
            .insert r => {
                out.push('+');
                out.appendSlice(b[r.start..r.end]);
            },
            .no_newline => out.appendSlice(NO_NEWLINE),
        }
        out.push('\n');
    }
}

fn appendCodeUnitsToUtf16(out: *DiffVec<u16>, src: CodeUnits, start: usize, end: usize) {
    switch (src) {
        .latin1 s => out.appendAscii(s[start..end]),
        .utf16 s => out.appendSlice(s[start..end]),
    }
}

pub fn writeHunkUtf16(out: *DiffVec<u16>, hunk: *const PatchHunk, a: CodeUnits, b: CodeUnits) {
    let hdr = formatHunkHeader(hunk);
    out.appendAscii(hdr.slice());
    const ls = hunk.lines.slice();
    let i: usize = 0;
    while (i < ls.len) : (i += 1) {
        switch (ls[i]) {
            .context r => {
                out.push(' ');
                appendCodeUnitsToUtf16(out, b, r.start, r.end);
            },
            .delete r => {
                out.push('-');
                appendCodeUnitsToUtf16(out, a, r.start, r.end);
            },
            .insert r => {
                out.push('+');
                appendCodeUnitsToUtf16(out, b, r.start, r.end);
            },
            .no_newline => out.appendAscii(NO_NEWLINE),
        }
        out.push('\n');
    }
}

// ───────────────────────────── parse ─────────────────────────────

const GIT_HEADER_PREFIX: []const u8 = "diff --git ";

fn afterMarker(line: CodeUnits, marker: []const u8): CodeUnits? {
    if (rest := stripPrefix(line, marker)) {
        if (startsWithSpace(rest)) return rest;
    }
    return null;
}

fn isFileHeader(line: CodeUnits): bool {
    return afterMarker(line, "---") != null || afterMarker(line, "+++") != null;
}

fn isHunkHeader(line: CodeUnits): bool {
    if (rest := stripPrefix(line, "@@")) {
        return rest.isEmpty() || startsWithSpace(rest);
    }
    return false;
}

fn indexName(line: CodeUnits): CodeUnits? {
    if (nm := afterMarker(line, "Index:")) {
        return nm;
    }
    const diff_opt = stripPrefix(line, "diff");
    if (diff_opt == null) return null;
    let rest = diff_opt.?;
    let found_name: CodeUnits? = null;
    while (true) {
        const af_opt = stripPrefix(rest, " -r ");
        if (af_opt == null) break;
        const after_flag = af_opt.?;
        let rev_len: usize = 0;
        while (rev_len < after_flag.len() && isWord(@as(u32, after_flag.at(rev_len)))) {
            rev_len += 1;
        }
        if (rev_len == 0) break;
        const after_rev = after_flag.sub(rev_len, after_flag.len());
        if (!startsWithSpace(after_rev)) break;
        rest = after_rev;
        found_name = after_rev;
    }
    return found_name;
}

fn isDiffHeader(line: CodeUnits): bool {
    return stripPrefix(line, GIT_HEADER_PREFIX) != null || indexName(line) != null;
}

fn isRule(line: CodeUnits): bool {
    if (line.len() < 67) return false;
    let i: usize = 0;
    while (i < 67) : (i += 1) {
        if (line.at(i) != '=') return false;
    }
    return true;
}

struct UnquoteResult {
    name: DiffVec<u16>,
    rest: CodeUnits,
}

fn unquoteUnits(text: CodeUnits): UnquoteResult? {
    const q_opt = stripPrefix(text, "\"");
    if (q_opt == null) return null;
    let rest = q_opt.?;
    let unq_name = DiffVec<u16>.init();
    let bytes = DiffVec<u8>.init();
    let ok = false;
    while (true) {
        if (rest.len() >= 4 && rest.at(0) == '\\') {
            const d0 = rest.at(1);
            const d1 = rest.at(2);
            const d2 = rest.at(3);
            if (d0 >= '0' && d0 <= '3' && d1 >= '0' && d1 <= '7' && d2 >= '0' && d2 <= '7') {
                const val: u8 = @as(u8, @intCast(((d0 - '0') * 64) + ((d1 - '0') * 8) + (d2 - '0')));
                bytes.push(val);
                rest = rest.sub(4, rest.len());
                continue;
            }
        }
        if (!bytes.isEmpty()) {
            appendUtf8AsUtf16(&unq_name, bytes.slice());
            bytes.clear();
        }
        if (rest.isEmpty()) {
            break;
        }
        const unit = rest.at(0);
        rest = rest.sub(1, rest.len());
        if (unit == '"') {
            ok = true;
            break;
        }
        if (unit == '\\') {
            if (rest.isEmpty()) {
                break;
            }
            const letter = rest.at(0);
            if (esc := unescapeLetter(letter)) {
                unq_name.push(@as(u16, esc));
                rest = rest.sub(1, rest.len());
            } else {
                break;
            }
        } else {
            unq_name.push(unit);
        }
    }
    if (!ok) {
        unq_name.~init();
        return null;
    }
    return UnquoteResult{ name: move unq_name, rest: rest };
}

fn unquoteIfQuoted(text: CodeUnits): DiffVec<u16> {
    if (uq_res := unquoteUnits(text)) {
        return move uq_res.name;
    }
    return widenUnits(text);
}

struct GitNamesPair {
    old_name: DiffVec<u16>,
    new_name: DiffVec<u16>,
}

fn gitHeaderNames(names: CodeUnits): GitNamesPair? {
    if (q := vec.indexOfByte(names, 0, '"')) {
        if (q == 0) {
            const first_opt = unquoteUnits(names);
            if (first_opt == null) return null;
            let first_u = first_opt.?;
            const after = if (first_u.rest.len() > 0) first_u.rest.sub(1, first_u.rest.len()) else first_u.rest;
            if (isFirst(after, '"')) {
                if (second_u := unquoteUnits(after)) {
                    return GitNamesPair{ old_name: move first_u.name, new_name: move second_u.name };
                }
                first_u.name.~init();
                return null;
            }
            return GitNamesPair{ old_name: move first_u.name, new_name: widenUnits(after) };
        } else {
            if (second_u2 := unquoteUnits(names.sub(q, names.len()))) {
                return GitNamesPair{ old_name: widenUnits(names.sub(0, q - 1)), new_name: move second_u2.name };
            }
            return null;
        }
    }
    if (stripPrefix(names, "a/") == null) return null;
    let total_splits: usize = 0;
    let i: usize = 1;
    while (i < names.len()) : (i += 1) {
        if (stripPrefix(names.sub(i, names.len()), " b/") != null) {
            total_splits += 1;
        }
    }
    if (total_splits == 0) return null;
    const target = total_splits / 2;
    let seen: usize = 0;
    i = 1;
    while (i < names.len()) : (i += 1) {
        if (stripPrefix(names.sub(i, names.len()), " b/") != null) {
            if (seen == target) {
                return GitNamesPair{
                    old_name: widenUnits(names.sub(0, i)),
                    new_name: widenUnits(names.sub(i + 1, names.len())),
                };
            }
            seen += 1;
        }
    }
    return null;
}

fn readGitSideName(line: CodeUnits, prefix: []const u8, side: u8): DiffVec<u16>? {
    const rest_opt = stripPrefix(line, prefix);
    if (rest_opt == null) return null;
    const rest = rest_opt.?;
    let len: usize = 0;
    while (len < rest.len() && !isJsLineTerminator(@as(u32, rest.at(len)))) {
        len += 1;
    }
    let unq = unquoteIfQuoted(rest.sub(0, len));
    let side_out = DiffVec<u16>.withCapacity(2 + unq.len());
    side_out.push(@as(u16, side));
    side_out.push('/');
    side_out.appendSlice(unq.slice());
    return move side_out;
}

fn readGitMode(line: CodeUnits, prefix: []const u8): DiffVec<u16>? {
    const rest_opt = stripPrefix(line, prefix);
    if (rest_opt == null) return null;
    const rest = rest_opt.?;
    let len: usize = 0;
    while (len < rest.len() && isDigit(@as(u32, rest.at(len)))) {
        len += 1;
    }
    if (len == 0) return null;
    return widenUnits(rest.sub(0, len));
}

fn readGitHeaderLine(file: *FilePatch, line: CodeUnits) {
    if (n1 := readGitSideName(line, "rename from ", 'a')) {
        file.setOldFileName(move n1);
        file.git.is_rename = true;
    } else if (n2 := readGitSideName(line, "rename to ", 'b')) {
        file.setNewFileName(move n2);
        file.git.is_rename = true;
    } else if (n3 := readGitSideName(line, "copy from ", 'a')) {
        file.setOldFileName(move n3);
        file.git.is_copy = true;
    } else if (n4 := readGitSideName(line, "copy to ", 'b')) {
        file.setNewFileName(move n4);
        file.git.is_copy = true;
    } else if (m1 := readGitMode(line, "new file mode ")) {
        file.git.setNewMode(move m1);
        file.git.is_create = true;
    } else if (m2 := readGitMode(line, "deleted file mode ")) {
        file.git.setOldMode(move m2);
        file.git.is_delete = true;
    } else if (m3 := readGitMode(line, "old mode ")) {
        file.git.setOldMode(move m3);
    } else if (m4 := readGitMode(line, "new mode ")) {
        file.git.setNewMode(move m4);
    } else if (stripPrefix(line, "Binary files ") != null || stripPrefix(line, "GIT binary patch") != null) {
        file.git.is_binary = true;
    }
}

fn readFileHeaderLine(file: *FilePatch, line: CodeUnits) {
    const rest = trimUnits(line.sub(3, line.len()));
    let name_raw = rest;
    let hdr_raw = rest.sub(rest.len(), rest.len());
    if (tab := vec.indexOfByte(rest, 0, '\t')) {
        name_raw = rest.sub(0, tab);
        const after_tab = rest.sub(tab + 1, rest.len());
        if (tab2 := vec.indexOfByte(after_tab, 0, '\t')) {
            hdr_raw = trimUnits(after_tab.sub(0, tab2));
        } else {
            hdr_raw = trimUnits(after_tab);
        }
    }
    let fh_hdr = widenUnits(hdr_raw);
    let fh_name = DiffVec<u16>.init();
    if (isFirst(name_raw, '"')) {
        fh_name.~init();
        fh_name = unquoteIfQuoted(name_raw);
    } else {
        let i: usize = 0;
        const n = name_raw.len();
        fh_name.ensureCapacity(n);
        while (i < n) {
            fh_name.push(name_raw.at(i));
            if (i + 1 < n && name_raw.at(i) == '\\' && name_raw.at(i + 1) == '\\') {
                i += 2;
            } else {
                i += 1;
            }
        }
    }
    if (isFirst(line, '-')) {
        file.setOldFileName(move fh_name);
        file.setOldHeader(move fh_hdr);
    } else {
        file.setNewFileName(move fh_name);
        file.setNewHeader(move fh_hdr);
    }
}

struct ParsedNumber {
    val: usize,
    rest: CodeUnits,
}

fn parseHunkNumber(text: CodeUnits): ParsedNumber? {
    let len: usize = 0;
    let acc: i32 = 0;
    while (len < text.len() && isDigit(@as(u32, text.at(len)))) {
        const digit = @as(i32, @intCast(text.at(len) - '0'));
        const mul = @mulWithOverflow(acc, @as(i32, 10));
        if (mul[1] != 0) return null;
        const add = @addWithOverflow(mul[0], digit);
        if (add[1] != 0) return null;
        acc = add[0];
        len += 1;
    }
    if (len == 0) return null;
    return ParsedNumber{ val: @as(usize, @intCast(acc)), rest: text.sub(len, text.len()) };
}

struct ParsedHunkRange {
    start: usize,
    lines: usize,
    rest: CodeUnits,
}

fn parseHunkRange(text: CodeUnits): ParsedHunkRange? {
    const sn_opt = parseHunkNumber(text);
    if (sn_opt == null) return null;
    const start_num = sn_opt.?;
    let lines_val: usize = 1;
    let rest = start_num.rest;
    if (after_comma := stripPrefix(rest, ",")) {
        const ln_opt = parseHunkNumber(after_comma);
        if (ln_opt == null) return null;
        const lines_num = ln_opt.?;
        lines_val = lines_num.val;
        rest = lines_num.rest;
    }
    const adj_extra: usize = if (lines_val == 0) 1 else 0;
    const adj_start = start_num.val + adj_extra;
    return ParsedHunkRange{ start: adj_start, lines: lines_val, rest: rest };
}

fn parseHunkHeader(line: CodeUnits): ParsedHunk? {
    const r0_opt = stripPrefix(line, "@@ -");
    if (r0_opt == null) return null;
    const old_r_opt = parseHunkRange(r0_opt.?);
    if (old_r_opt == null) return null;
    const old_r = old_r_opt.?;
    const r1_opt = stripPrefix(old_r.rest, " +");
    if (r1_opt == null) return null;
    const new_r_opt = parseHunkRange(r1_opt.?);
    if (new_r_opt == null) return null;
    const new_r = new_r_opt.?;
    if (stripPrefix(new_r.rest, " @@") == null) return null;
    return ParsedHunk{
        old_start: old_r.start,
        old_lines: old_r.lines,
        new_start: new_r.start,
        new_lines: new_r.lines,
        lines: DiffVec<Range>.init(),
    };
}

enum Operation {
    keep,
    remove,
    add,
    no_newline,

    static fn of(line: CodeUnits): Operation? {
        if (line.isEmpty()) return .keep;
        return switch (line.at(0)) {
            0x20 => .keep,
            0x2D => .remove,
            0x2B => .add,
            0x5C => .no_newline,
            else => null,
        };
    }
}

struct NextHeader {
    number: usize = 0,
    is_section: bool = false,
}

struct Parser {
    text: CodeUnits,
    has_line: bool = false,
    line: Range,
    number: usize = 1,
    next_header: NextHeader,

    static fn lineRangeFrom(text: CodeUnits, start: usize): Range {
        if (nl := vec.indexOfByte(text, start, '\n')) {
            return Range{ start: start, end: nl };
        }
        return Range{ start: start, end: text.len() };
    }

    static fn init(text: CodeUnits): Parser {
        return Parser{
            text: text,
            has_line: true,
            line: Parser.lineRangeFrom(text, 0),
            number: 1,
            next_header: NextHeader{},
        };
    }

    fn peek(): CodeUnits? {
        if (!_.has_line) return null;
        return withoutCr(_.text.sub(_.line.start, _.line.end));
    }

    fn advance(*_) {
        if (_.has_line && _.line.end < _.text.len()) {
            _.line = Parser.lineRangeFrom(_.text, _.line.end + 1);
        } else {
            _.has_line = false;
        }
        _.number += 1;
    }

    fn prevLine(pos: *usize): CodeUnits? {
        if (pos.* == 0) return null;
        const end = pos.* - 1;
        const start = lineStart(_.text, end);
        pos.* = start;
        return withoutCr(_.text.sub(start, end));
    }

    fn isAfterRuleOfIndex(): bool {
        let pos: usize = if (_.has_line) _.line.start else 0;
        const p1_opt = _.prevLine(&pos);
        if (p1_opt == null) return false;
        if (!isRule(p1_opt.?)) return false;
        const p2_opt = _.prevLine(&pos);
        if (p2_opt == null) return false;
        return indexName(p2_opt.?) != null;
    }

    fn isInHeader(next: CodeUnits): bool {
        let pos: usize = if (_.has_line) _.line.start else 0;
        const last = _.prevLine(&pos) ?? _.text.sub(0, 0);
        if (indexName(last) != null) return true;
        if (_.isAfterRuleOfIndex()) return true;
        if (afterMarker(last, "***") != null) {
            if (next.len() >= 15) {
                let i: usize = 0;
                let all_stars = true;
                while (i < 15) : (i += 1) {
                    if (next.at(i) != '*') {
                        all_stars = false;
                        break;
                    }
                }
                if (all_stars) return true;
            }
        }
        return false;
    }

    fn isAtFileHeader(*_): bool {
        const line_opt = _.peek();
        if (line_opt == null) return false;
        const line = line_opt.?;
        if (!isFileHeader(line)) return false;
        let ahead = Parser{
            text: _.text,
            has_line: _.has_line,
            line: _.line,
            number: _.number,
            next_header: _.next_header,
        };
        ahead.advance();
        const next = ahead.peek() ?? _.text.sub(0, 0);
        if (isFirst(line, '-') && (afterMarker(next, "+++") != null || _.isInHeader(next))) {
            return true;
        }
        if (_.number >= _.next_header.number) {
            let last = line;
            while (true) {
                const cur_opt = ahead.peek();
                if (cur_opt == null) break;
                const cur = cur_opt.?;
                if (isDiffHeader(cur)) break;
                if (stripPrefix(cur, "@@") != null) break;
                if (afterMarker(cur, "+++") != null && afterMarker(last, "---") != null) break;
                last = cur;
                ahead.advance();
            }
            const peek_end = ahead.peek();
            const is_sec = if (peek_end != null) (stripPrefix(peek_end.?, "@@") == null) else false;
            _.next_header = NextHeader{
                number: ahead.number,
                is_section: is_sec,
            };
        }
        return !_.next_header.is_section;
    }

    fn isAtStrayLine(*_): bool {
        const next_opt = _.peek();
        if (next_opt == null) return false;
        const next = next_opt.?;
        if (next.isEmpty()) return false;
        const c0 = next.at(0);
        if (c0 != 0x20 && c0 != 0x2B && c0 != 0x2D) return false;
        if (_.isAtFileHeader()) return false;
        const trimmed = trimUnits(next);
        if (rest := stripPrefix(trimmed, "--")) {
            if (rest.isEmpty()) return false;
        }
        return true;
    }

    fn restoreCr(header: CodeUnits, hunks_slice: []ParsedHunk): bool {
        const end = _.text.len();
        if (_.has_line || isLast(_.text, '\r')) return false;
        if (hunks_slice.len == 0) return false;
        const last_idx = hunks_slice.len - 1;
        const last_lines = hunks_slice[last_idx].lines.sliceMut();
        let at: usize = 0;
        while (at < last_lines.len && last_lines[at].end < end) {
            at += 1;
        }
        const trimmed_count = last_lines.len - at;
        if (trimmed_count == 0) return false;

        let lost_cr = isLast(header, '\r');
        if (!lost_cr) {
            let trimmed_has_marker = false;
            let ti = at;
            while (ti < last_lines.len) : (ti += 1) {
                if (isUnit(_.text, last_lines[ti].start, '\\')) {
                    trimmed_has_marker = true;
                    break;
                }
            }
            if (!trimmed_has_marker) {
                let any_cr = false;
                let all_ok = true;
                if (at > 0) {
                    let i: usize = 0;
                    while (i < at) : (i += 1) {
                        const r = last_lines[i];
                        const is_m = isUnit(_.text, r.start, '\\');
                        const has_c = r.end > r.start && _.text.at(r.end - 1) == '\r';
                        const next_is_m = (i + 1 < at) && isUnit(_.text, last_lines[i + 1].start, '\\');
                        if (has_c) any_cr = true;
                        if (!(next_is_m || is_m || has_c)) {
                            all_ok = false;
                            break;
                        }
                    }
                } else {
                    let hi: usize = 0;
                    while (hi < last_idx && all_ok) : (hi += 1) {
                        const ls = hunks_slice[hi].lines.slice();
                        let li: usize = 0;
                        while (li < ls.len) : (li += 1) {
                            const r = ls[li];
                            const is_m = isUnit(_.text, r.start, '\\');
                            const has_c = r.end > r.start && _.text.at(r.end - 1) == '\r';
                            let next_is_m = false;
                            if (li + 1 < ls.len) {
                                next_is_m = isUnit(_.text, ls[li + 1].start, '\\');
                            } else {
                                let nhi = hi + 1;
                                while (nhi < last_idx) : (nhi += 1) {
                                    const nls = hunks_slice[nhi].lines.slice();
                                    if (nls.len > 0) {
                                        next_is_m = isUnit(_.text, nls[0].start, '\\');
                                        break;
                                    }
                                }
                            }
                            if (has_c) any_cr = true;
                            if (!(next_is_m || is_m || has_c)) {
                                all_ok = false;
                                break;
                            }
                        }
                    }
                }
                lost_cr = all_ok && any_cr;
            }
        }
        if (lost_cr) {
            let ti = at;
            while (ti < last_lines.len) : (ti += 1) {
                last_lines[ti].end += 1;
            }
        }
        return lost_cr;
    }

    fn parseHunk(*_, header: CodeUnits): HunkParseResult {
        const at = _.number;
        const h_opt = parseHunkHeader(header);
        if (h_opt == null) {
            return HunkParseResult{ @"err": ParseError{ invalid_hunk_header: at } };
        }
        let ph = h_opt.?;
        _.advance();

        let added: usize = 0;
        let removed: usize = 0;
        let kept: usize = 0;
        while (_.has_line) {
            const place = _.line;
            const line = withoutCr(_.text.sub(place.start, place.end));
            if (removed >= ph.old_lines && added >= ph.new_lines && !isFirst(line, '\\')) {
                break;
            }
            const is_after_last_nl = line.isEmpty() && place.end == _.text.len();
            const op_opt: Operation? = if (is_after_last_nl) null else Operation.of(line);
            if (op := op_opt) {
                switch (op) {
                    .add => added += 1,
                    .remove => removed += 1,
                    .keep => {
                        added += 1;
                        removed += 1;
                        kept += 1;
                    },
                    .no_newline => {},
                }
            } else {
                const qlen = @min(line.len(), MAX_QUOTED);
                ph.deinit();
                return HunkParseResult{
                    @"err": ParseError{
                        invalid_line: InvalidLineErr{
                            at: at,
                            line: widenUnits(line.sub(0, qlen)),
                        },
                    },
                };
            }
            ph.lines.push(place);
            _.advance();
        }

        const end = _.text.len();
        let trimmed_ok = false;
        if (!_.has_line && ph.old_lines >= removed) {
            const missing = ph.old_lines - removed;
            if (missing >= 1 && missing <= 3 && added + missing == ph.new_lines && end > 0 && !startsWithSpace(_.text.sub(end - 1, end)) && added + removed != 2 * kept && !isUnit(_.text, lineStart(_.text, end), '\\')) {
                let mi: usize = 0;
                while (mi < missing) : (mi += 1) {
                    ph.lines.push(Range{ start: end, end: end });
                }
                trimmed_ok = true;
            }
        }
        if (!trimmed_ok) {
            if (added != ph.new_lines) {
                ph.deinit();
                return HunkParseResult{ @"err": ParseError{ added_count: at } };
            }
            if (removed != ph.old_lines) {
                ph.deinit();
                return HunkParseResult{ @"err": ParseError{ removed_count: at } };
            }
            if (_.isAtStrayLine()) {
                const old_l = ph.old_lines;
                const new_l = ph.new_lines;
                ph.deinit();
                return HunkParseResult{
                    @"err": ParseError{
                        extra_lines: ExtraLinesErr{
                            at: at,
                            old_lines: old_l,
                            new_lines: new_l,
                        },
                    },
                };
            }
        }
        return HunkParseResult{ ok: move ph };
    }

    fn parseFile(*_): FileParseResult {
        let pf = FilePatch.init();
        let has_diff_header = false;
        let early_done = false;
        while (true) {
            const line_opt = _.peek();
            if (line_opt == null) break;
            const line = line_opt.?;
            if (_.isAtFileHeader() || isHunkHeader(line)) break;
            const is_svn_git = stripPrefix(line, GIT_HEADER_PREFIX) != null && _.isAfterRuleOfIndex();
            if (isDiffHeader(line)) {
                if (has_diff_header && !is_svn_git) {
                    early_done = true;
                    break;
                }
                has_diff_header = true;
            }
            if (pf.has_git) {
                readGitHeaderLine(&pf, line);
            } else if (names := stripPrefix(line, GIT_HEADER_PREFIX)) {
                pf.has_git = true;
                if (pair := gitHeaderNames(names)) {
                    pf.setOldFileName(move pair.old_name);
                    pf.setNewFileName(move pair.new_name);
                }
            } else if (name_in := indexName(line)) {
                pf.setIndex(widenUnits(trimUnits(name_in)));
            }
            _.advance();
        }
        if (!early_done) {
            let fh_i: usize = 0;
            while (fh_i < 2) : (fh_i += 1) {
                if (line := _.peek()) {
                    if (isFileHeader(line)) {
                        readFileHeaderLine(&pf, line);
                        _.advance();
                    }
                }
            }
            if (pf.has_old_file_name && !pf.has_new_file_name) {
                let nm1 = DiffVec<u16>.withCapacity(pf.old_file_name.len());
                nm1.appendSlice(pf.old_file_name.slice());
                pf.deinit();
                return FileParseResult{
                    @"err": ParseError{
                        missing_file_header: MissingFileHeaderErr{ marker: "+++", name: move nm1 },
                    },
                };
            }
            if (!pf.has_old_file_name && pf.has_new_file_name) {
                let nm2 = DiffVec<u16>.withCapacity(pf.new_file_name.len());
                nm2.appendSlice(pf.new_file_name.slice());
                pf.deinit();
                return FileParseResult{
                    @"err": ParseError{
                        missing_file_header: MissingFileHeaderErr{ marker: "---", name: move nm2 },
                    },
                };
            }
            if (_.isAtStrayLine()) {
                pf.deinit();
                return FileParseResult{ @"err": ParseError{ invalid_hunk_header: _.number } };
            }

            let has_first_text = false;
            let first_text_at: usize = 0;
            let first_text_line = _.text.sub(0, 0);
            while (true) {
                const line_opt = _.peek();
                if (line_opt == null) break;
                const line = line_opt.?;
                if (isDiffHeader(line) || _.isAtFileHeader() || isRule(line)) break;
                if (isHunkHeader(line)) {
                    const raw_hdr = if (_.has_line) _.text.sub(_.line.start, _.line.end) else _.text.sub(0, 0);
                    const hr = _.parseHunk(line);
                    switch (hr) {
                        .ok h_ok => {
                            pf.hunks.push(move h_ok);
                            pf.lost_cr = _.restoreCr(raw_hdr, pf.hunks.sliceMut());
                        },
                        .@"err" pe1 => {
                            pf.deinit();
                            return FileParseResult{ @"err": move pe1 };
                        },
                    }
                } else {
                    if (!has_first_text && !trimUnits(line).isEmpty()) {
                        has_first_text = true;
                        first_text_at = _.number;
                        first_text_line = line;
                    }
                    _.advance();
                }
            }
            if (has_first_text && pf.hunks.isEmpty() && stripPrefix(first_text_line, "Property changes on:") == null) {
                pf.deinit();
                return FileParseResult{ @"err": ParseError{ invalid_hunk_header: first_text_at } };
            }
        }
        return FileParseResult{ ok: move pf };
    }
}

union(enum) HunkParseResult {
    ok: ParsedHunk,
    @"err": ParseError,
}

union(enum) FileParseResult {
    ok: FilePatch,
    @"err": ParseError,
}

pub fn parse(text: CodeUnits): ParseResult {
    let parser = Parser.init(text);
    let parsed_files = DiffVec<FilePatch>.init();
    while (parser.has_line) {
        const res = parser.parseFile();
        switch (res) {
            .ok f_ok => {
                if (!f_ok.isEmpty()) {
                    parsed_files.push(move f_ok);
                } else {
                    let empty_f = move f_ok;
                    empty_f.deinit();
                }
            },
            .@"err" pe2 => {
                freeFilePatches(&parsed_files);
                return ParseResult{ @"err": move pe2 };
            },
        }
    }
    return ParseResult{ ok: move parsed_files };
}

pub fn canLackHunks(text: CodeUnits, file: (*const FilePatch)?): bool {
    if (f := file) {
        if (f.has_git) {
            if (f.git.is_rename || f.git.is_copy || f.git.has_old_mode || f.git.has_new_mode) {
                return true;
            }
        }
        return f.has_new_header;
    }
    return trimUnits(text).isEmpty();
}

// ───────────────────────────── apply ─────────────────────────────

struct Step {
    operation: Operation,
    text: CodeUnits,
    has_cr: bool,
    has_line_ending: bool,

    fn hasNewline(): bool {
        return vec.indexOfByte(_.text, 0, '\n') != null;
    }

    fn totalLen(): usize {
        const cr_extra: usize = if (_.has_cr) 1 else 0;
        return _.text.len() + cr_extra;
    }
}

struct StepList {
    items: DiffVec<Step>,

    fn deinit(*_) {
        _.items.~init();
    }
}

fn freeStepLists(lists: *DiffVec<StepList>) {
    const s = lists.sliceMut();
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        s[i].deinit();
    }
    lists.~init();
}

union(enum) StepsResult {
    ok: StepList,
    invalid_line: usize,
}

fn stepsOf(lines: []const CodeUnits): StepsResult {
    let items = DiffVec<Step>.withCapacity(lines.len);
    let at: usize = 0;
    while (at < lines.len) : (at += 1) {
        const raw = lines[at];
        const has_cr_raw = isLast(raw, '\r');
        const line = if (has_cr_raw) raw.sub(0, raw.len() - 1) else raw;
        const next_is_marker = (at + 1 < lines.len) && isFirst(lines[at + 1], '\\');
        const cur_is_marker = isFirst(raw, '\\');
        const is_converted = next_is_marker && isLast(lines[at + 1], '\r');
        const op_opt = Operation.of(line);
        if (op_opt == null) {
            items.~init();
            return StepsResult{ invalid_line: at };
        }
        const op = op_opt.?;
        const text = if (line.len() > 0) line.sub(1, line.len()) else line;
        items.push(Step{
            operation: op,
            text: text,
            has_cr: has_cr_raw && !is_converted,
            has_line_ending: !cur_is_marker && !next_is_marker,
        });
    }
    return StepsResult{ ok: StepList{ items: move items } };
}

fn convertLineEndings(source: CodeUnits, hunks_steps: []StepList) {
    const term_end = lineStart(source, source.len());
    if (term_end == 0) return;
    const terminated = source.sub(0, term_end - 1);

    let all_src_cr = true;
    let any_src_cr = false;
    let pos: usize = 0;
    while (true) {
        const nl = vec.indexOfByte(terminated, pos, '\n');
        const end = nl ?? terminated.len();
        const line_has_cr = end > pos && terminated.at(end - 1) == '\r';
        if (line_has_cr) {
            any_src_cr = true;
        } else {
            all_src_cr = false;
        }
        if (idx := nl) {
            pos = idx + 1;
        } else {
            break;
        }
    }

    let all_no_cr = true;
    let all_have_cr = true;
    let any_step_cr = false;
    let hi: usize = 0;
    while (hi < hunks_steps.len) : (hi += 1) {
        const ss = hunks_steps[hi].items.slice();
        let si: usize = 0;
        while (si < ss.len) : (si += 1) {
            const st = ss[si];
            if (st.has_cr && st.operation != .no_newline) {
                all_no_cr = false;
            }
            if (!st.has_cr && st.has_line_ending) {
                all_have_cr = false;
            }
            if (st.has_cr && (st.has_line_ending || st.operation == .no_newline)) {
                any_step_cr = true;
            }
        }
    }

    if (all_no_cr && all_src_cr) {
        hi = 0;
        while (hi < hunks_steps.len) : (hi += 1) {
            const ss = hunks_steps[hi].items.sliceMut();
            let si: usize = 0;
            while (si < ss.len) : (si += 1) {
                ss[si].has_cr = ss[si].has_line_ending;
            }
        }
    } else if (all_have_cr && any_step_cr && !any_src_cr) {
        hi = 0;
        while (hi < hunks_steps.len) : (hi += 1) {
            const ss = hunks_steps[hi].items.sliceMut();
            let si: usize = 0;
            while (si < ss.len) : (si += 1) {
                ss[si].has_cr = false;
            }
        }
    }
}

struct Place {
    line: usize = 0,
    unit: usize = 0,

    fn after(length: usize): Place {
        return Place{ line: _.line + 1, unit: _.unit + length + 1 };
    }
}

fn lacksNewline(steps: []const Step, side: Operation): bool {
    if (steps.len < 2) return false;
    let i: usize = 0;
    while (i + 1 < steps.len) : (i += 1) {
        if (steps[i].operation == side && steps[i + 1].operation == .no_newline) {
            return true;
        }
    }
    return false;
}

fn changeLastNewline(end: *Place, has_newline: bool, last_hunk: []const Step): bool {
    const rem_no = lacksNewline(last_hunk, .remove);
    const add_no = lacksNewline(last_hunk, .add);
    if (!rem_no && !add_no) return true;
    if (rem_no && has_newline) return false;
    if (rem_no && add_no) return true;
    if (rem_no && !add_no) {
        end.* = end.after(0);
        return true;
    }
    if (has_newline) {
        end.line -= 1;
        end.unit -= 1;
        return true;
    }
    return false;
}

fn hasOnlyContextBefore(steps: []const Step): bool {
    if (steps.len == 0) return false;
    return steps[0].operation == .keep && steps[steps.len - 1].operation != .keep;
}

fn hunkGrowth(steps: []const Step): isize {
    let adds: isize = 0;
    let rems: isize = 0;
    let i: usize = 0;
    while (i < steps.len) : (i += 1) {
        if (steps[i].operation == .add) adds += 1;
        if (steps[i].operation == .remove) rems += 1;
    }
    return adds - rems;
}

fn rollHash(hash: u64, line: CodeUnits, extra_cr: bool): u64 {
    const text = if (extra_cr) line else withoutCr(line);
    const has_cr = extra_cr || text.len() < line.len();
    const seed: u64 = if (has_cr) 1 else 0;
    let line_hash: u64 = core.hashCodeUnits(text) ^ (seed *% 0x9E3779B97F4A7C15);
    return (hash *% HASH_BASE) +% line_hash;
}

fn powWrapU64(base: u64, exp: u32): u64 {
    let result: u64 = 1;
    let b = base;
    let e = exp;
    while (e > 0) {
        if ((e & 1) != 0) {
            result *%= b;
        }
        b *%= b;
        e >>= 1;
    }
    return result;
}

struct LineIndex {
    hashes: DiffVec<u64>,
    lengths: DiffVec<u32>,

    static fn init(): LineIndex {
        return LineIndex{
            hashes: DiffVec<u64>.init(),
            lengths: DiffVec<u32>.init(),
        };
    }

    fn deinit(*_) {
        _.hashes.~init();
        _.lengths.~init();
    }
}

struct DiffAt {
    step_idx: usize,
    place: Place,
}

struct SourceState {
    text: CodeUnits,
    line_count: usize,
    end: Place,
    has_index: bool,
    index: LineIndex,
    work: usize,

    fn deinit(*_) {
        _.index.deinit();
    }

    fn textFrom(unit: usize): CodeUnits {
        if (unit >= _.text.len()) return _.text.sub(_.text.len(), _.text.len());
        return _.text.sub(unit, _.text.len());
    }

    fn lineAt(unit: usize): CodeUnits {
        const rest = _.textFrom(unit);
        if (nl := vec.indexOfByte(rest, 0, '\n')) {
            return rest.sub(0, nl);
        }
        return rest;
    }

    fn place(line: usize, before: Place): Place {
        if (_.has_index) {
            return Place{ line: line, unit: @as(usize, _.index.lengths.get(line)) };
        }
        let left = line - before.line;
        let unit = before.unit;
        const n = _.text.len();
        while (left > 0 && unit < n) {
            const blk_end = @min(unit + 512, n);
            const nl = countNewlines(_.text.sub(unit, blk_end));
            if (nl < left) {
                left -= nl;
                unit = blk_end;
            } else {
                break;
            }
        }
        while (left > 0) : (left -= 1) {
            const l = _.lineAt(unit);
            unit += l.len() + 1;
        }
        return Place{ line: line, unit: unit };
    }

    fn stepMatchesAt(st: Step, at: Place): bool {
        const rest0 = _.textFrom(at.unit);
        const r1_opt = stripPrefixUnits(rest0, st.text);
        if (r1_opt == null) return false;
        const rest1 = r1_opt.?;
        let rest2 = rest1;
        if (st.has_cr) {
            if (!isFirst(rest1, '\r')) return false;
            rest2 = rest1.sub(1, rest1.len());
        }
        return rest2.isEmpty() || isFirst(rest2, '\n');
    }

    fn differenceOld(steps: []const Step, start_at: Place, max_steps: usize): DiffAt? {
        let at = start_at;
        let seen: usize = 0;
        let i: usize = 0;
        while (i < steps.len && seen < max_steps) : (i += 1) {
            const st = steps[i];
            if (st.operation == .keep || st.operation == .remove) {
                seen += 1;
                if (_.stepMatchesAt(st, at)) {
                    at = at.after(st.totalLen());
                } else {
                    return DiffAt{ step_idx: i, place: at };
                }
            }
        }
        return null;
    }

    fn differenceNew(steps: []const Step, start_at: Place): DiffAt? {
        let at = start_at;
        let i: usize = 0;
        while (i < steps.len) : (i += 1) {
            const st = steps[i];
            if (st.operation == .keep || st.operation == .add) {
                if (_.stepMatchesAt(st, at)) {
                    at = at.after(st.totalLen());
                } else {
                    return DiffAt{ step_idx: i, place: at };
                }
            }
        }
        return null;
    }

    fn declared(wanted: isize, first: Place): Place? {
        if (wanted < 0) return null;
        const line = @as(usize, @intCast(wanted));
        if (line < first.line || line >= _.line_count) return null;
        return _.place(line, first);
    }

    fn isApplied(steps: []const Step, wanted: isize, first: Place): bool {
        let has_add = false;
        let new_count: usize = 0;
        let i: usize = 0;
        while (i < steps.len) : (i += 1) {
            const op = steps[i].operation;
            if (op == .add) {
                has_add = true;
                new_count += 1;
            } else if (op == .keep) {
                new_count += 1;
            }
        }
        if (!has_add) return false;
        if (at := _.declared(wanted, first)) {
            return at.line + new_count <= _.line_count && _.differenceNew(steps, at) == null;
        }
        return false;
    }

    fn ensureIndex(*_) {
        if (_.has_index) return;
        const count = _.end.line + 1;
        _.index.hashes.ensureCapacity(count);
        _.index.lengths.ensureCapacity(count);
        _.index.hashes.push(0);
        _.index.lengths.push(0);
        let h: u64 = 0;
        let length: u32 = 0;
        let unit: usize = 0;
        let i: usize = 0;
        while (i < _.end.line) : (i += 1) {
            const l = _.lineAt(unit);
            h = rollHash(h, l, false);
            length += @as(u32, @intCast(l.len())) + 1;
            _.index.hashes.push(h);
            _.index.lengths.push(length);
            unit += l.len() + 1;
        }
        _.has_index = true;
    }

    fn locate(*_, steps: []const Step, wanted: isize, first: Place, prefers_end: bool): Place? {
        let old_lines: usize = 0;
        let has_keep = false;
        let has_nl = false;
        let units_sum: usize = 0;
        let last_old_has_le = false;
        let i: usize = 0;
        while (i < steps.len) : (i += 1) {
            const st = steps[i];
            if (st.operation == .keep || st.operation == .remove) {
                old_lines += 1;
                if (st.operation == .keep) has_keep = true;
                if (st.hasNewline()) has_nl = true;
                units_sum += st.totalLen() + 1;
                last_old_has_le = st.has_line_ending;
            }
        }
        const end_line: usize = if (steps.len > 0 && (steps[steps.len - 1].operation == .keep || steps[steps.len - 1].operation == .no_newline)) _.end.line else _.line_count;
        if (end_line < old_lines) return null;
        const min_line = first.line;
        const max_line = end_line - old_lines;
        if (old_lines == 0) {
            const clamped: usize = if (wanted <= 0) 0 else @min(@as(usize, @intCast(wanted)), max_line);
            if (clamped >= min_line) return _.place(clamped, first);
            return null;
        }
        if (min_line > max_line) return null;
        if (has_nl) return null;

        const has_newline = isLast(_.text, '\n');
        if (prefers_end && _.line_count >= old_lines) {
            const extra_u: usize = if (!has_newline) 1 else 0;
            const total_u = _.text.len() + extra_u;
            if (total_u >= units_sum) {
                const line = _.line_count - old_lines;
                const unit = total_u - units_sum;
                if (unit >= first.unit && (unit == 0 || isUnit(_.text, unit - 1, '\n')) && last_old_has_le == has_newline) {
                    const candidate = Place{ line: line, unit: unit };
                    if (_.differenceOld(steps, candidate, old_lines) == null) {
                        const moved = @as(isize, @intCast(line)) - wanted;
                        const is_twice = moved > 0 && moved == hunkGrowth(steps) && has_keep && _.isApplied(steps, wanted, first);
                        if (!is_twice) return candidate;
                        return null;
                    }
                }
            }
        }

        const min_i = @as(isize, @intCast(min_line));
        const max_i = @as(isize, @intCast(max_line));
        const nearest_i = if (wanted < min_i) min_i else if (wanted > max_i) max_i else wanted;
        const nearest = @as(usize, @intCast(nearest_i));
        const at = _.place(nearest, first);
        const fits_here = _.differenceOld(steps, at, old_lines) == null;
        if ((prefers_end || !fits_here) && has_keep && _.isApplied(steps, wanted, at)) {
            return null;
        }
        if (fits_here) return at;

        _.ensureIndex();
        let target_hash: u64 = 0;
        i = 0;
        while (i < steps.len) : (i += 1) {
            const st = steps[i];
            if (st.operation == .keep || st.operation == .remove) {
                target_hash = rollHash(target_hash, st.text, st.has_cr);
            }
        }
        const shift = powWrapU64(HASH_BASE, @as(u32, @intCast(old_lines)));
        const max_dist = @max(max_line - nearest, nearest - min_line);
        const hashes = _.index.hashes.slice();
        let dist: usize = 1;
        while (dist <= max_dist) : (dist += 1) {
            if (nearest + dist <= max_line) {
                const cand_line = nearest + dist;
                if ((hashes[cand_line + old_lines] -% (hashes[cand_line] *% shift)) == target_hash) {
                    const p = _.place(cand_line, first);
                    if (_.differenceOld(steps, p, old_lines) == null) {
                        return p;
                    }
                    if (_.work < units_sum) return null;
                    _.work -= units_sum;
                }
                if (_.work < 1) return null;
                _.work -= 1;
            }
            if (nearest >= dist && nearest - dist >= min_line) {
                const cand_line = nearest - dist;
                if ((hashes[cand_line + old_lines] -% (hashes[cand_line] *% shift)) == target_hash) {
                    const p = _.place(cand_line, first);
                    if (_.differenceOld(steps, p, old_lines) == null) {
                        return p;
                    }
                    if (_.work < units_sum) return null;
                    _.work -= units_sum;
                }
                if (_.work < 1) return null;
                _.work -= 1;
            }
        }
        return null;
    }

    fn mismatchReason(steps: []const Step, wanted: isize, first: Place): Mismatch {
        if (_.isApplied(steps, wanted, first)) {
            return Mismatch{ already_applied: {} };
        }
        const first_i = @as(isize, @intCast(first.line));
        const lc_i = @as(isize, @intCast(_.line_count));
        const clamped_i = if (wanted < first_i) first_i else if (wanted > lc_i) lc_i else wanted;
        const line = @as(usize, @intCast(clamped_i));
        const at = _.place(line, first);
        const left = _.line_count - line;

        let nl_old_pos: usize? = null;
        let nl_step_idx: usize = 0;
        let old_idx: usize = 0;
        let i: usize = 0;
        while (i < steps.len) : (i += 1) {
            const st = steps[i];
            if (st.operation == .keep || st.operation == .remove) {
                if (st.hasNewline()) {
                    nl_old_pos = old_idx;
                    nl_step_idx = i;
                    break;
                }
                old_idx += 1;
            }
        }

        let diff_opt: DiffAt? = null;
        if (before := nl_old_pos) {
            diff_opt = DiffAt{
                step_idx: nl_step_idx,
                place: _.place(line + @min(before, left), at),
            };
        } else {
            diff_opt = _.differenceOld(steps, at, left);
        }

        let has_found = false;
        let found_units = _.text.sub(0, 0);
        let mismatch_step_idx: usize = 0;
        let mismatch_line: usize = 0;
        let has_mismatch = false;

        if (d := diff_opt) {
            has_mismatch = true;
            mismatch_step_idx = d.step_idx;
            mismatch_line = d.place.line;
            if (d.place.line < _.line_count) {
                has_found = true;
                found_units = _.lineAt(d.place.unit);
            }
        } else {
            // Look for an old step beyond `left`
            let seen: usize = 0;
            i = 0;
            while (i < steps.len) : (i += 1) {
                if (steps[i].operation == .keep || steps[i].operation == .remove) {
                    if (seen == left) {
                        has_mismatch = true;
                        mismatch_step_idx = i;
                        mismatch_line = _.line_count;
                        break;
                    }
                    seen += 1;
                }
            }
        }

        if (!has_mismatch) {
            return Mismatch{ order: {} };
        }

        const st = steps[mismatch_step_idx];
        const min_len = @min(st.text.len(), found_units.len());
        let same: usize = 0;
        while (same < min_len && st.text.at(same) == found_units.at(same)) {
            same += 1;
        }
        const quote_start = if (same > MAX_QUOTED / 2) same - (MAX_QUOTED / 2) else 0;

        let expected = DiffVec<u16>.init();
        if (quote_start < st.text.len()) {
            const avail = st.text.len() - quote_start;
            const take = @min(avail, MAX_QUOTED);
            let k: usize = 0;
            while (k < take) : (k += 1) {
                expected.push(st.text.at(quote_start + k));
            }
        }
        if (st.has_cr && expected.len() < MAX_QUOTED) {
            expected.push('\r');
        }

        let found_vec = DiffVec<u16>.init();
        if (has_found && quote_start < found_units.len()) {
            const avail = found_units.len() - quote_start;
            const take = @min(avail, MAX_QUOTED);
            let k: usize = 0;
            while (k < take) : (k += 1) {
                found_vec.push(found_units.at(quote_start + k));
            }
        }

        return Mismatch{
            line: MismatchLine{
                line: mismatch_line + 1,
                expected: move expected,
                has_found: has_found,
                found: move found_vec,
            },
        };
    }
}

fn copySourceLatin1(out: *DiffVec<u8>, src: *const SourceState, start: Place, to: Place) {
    const rest = src.textFrom(start.unit);
    const length = to.unit - start.unit;
    const take = @min(rest.len(), length);
    switch (rest) {
        .latin1 s => out.appendSlice(s[0..take]),
        .utf16 s => {
            let i: usize = 0;
            while (i < take) : (i += 1) {
                out.push(@as(u8, @truncate(s[i])));
            }
        },
    }
    if (take < length) {
        const pad = length - take;
        out.resize(out.len() + pad, '\n');
    }
}

fn copySourceUtf16(out: *DiffVec<u16>, src: *const SourceState, start: Place, to: Place) {
    const rest = src.textFrom(start.unit);
    const length = to.unit - start.unit;
    const take = @min(rest.len(), length);
    switch (rest) {
        .latin1 s => out.appendAscii(s[0..take]),
        .utf16 s => out.appendSlice(s[0..take]),
    }
    if (take < length) {
        const pad = length - take;
        out.resize(out.len() + pad, '\n');
    }
}

fn appendCodeUnitsLatin1(out: *DiffVec<u8>, u: CodeUnits) {
    switch (u) {
        .latin1 s => out.appendSlice(s),
        .utf16 s => {
            let i: usize = 0;
            while (i < s.len) : (i += 1) {
                out.push(@as(u8, @truncate(s[i])));
            }
        },
    }
}

fn appendCodeUnitsUtf16(out: *DiffVec<u16>, u: CodeUnits) {
    switch (u) {
        .latin1 s => out.appendAscii(s),
        .utf16 s => out.appendSlice(s),
    }
}

fn checkTrailingCr(steps_list: []const StepList, out_last_is_cr: bool, src_last_is_cr: bool): bool {
    if (!out_last_is_cr || src_last_is_cr) return true;
    let hi = steps_list.len;
    while (hi > 0) {
        hi -= 1;
        const ss = steps_list[hi].items.slice();
        let si = ss.len;
        while (si > 0) {
            si -= 1;
            if (ss[si].operation == .add) {
                return !ss[si].has_line_ending;
            }
        }
    }
    return false;
}

pub fn applyLatin1(source: CodeUnits, hunks_to_apply: []const HunkToApply): ApplyResultLatin1 {
    let steps_list = DiffVec<StepList>.withCapacity(hunks_to_apply.len);
    let hi: usize = 0;
    while (hi < hunks_to_apply.len) : (hi += 1) {
        const sr = stepsOf(hunks_to_apply[hi].lines);
        switch (sr) {
            .ok sl_l1 => steps_list.push(move sl_l1),
            .invalid_line line_idx => {
                freeStepLists(&steps_list);
                return ApplyResultLatin1{
                    @"err": ApplyError{
                        invalid_operation: InvalidOpErr{ hunk: hi, line: line_idx },
                    },
                };
            },
        }
    }

    convertLineEndings(source, steps_list.sliceMut());
    const line_count = countLines(source);
    const has_newline = source.isEmpty() || isLast(source, '\n');
    const extra_nl_l1: usize = if (has_newline) 1 else 0;
    let end = Place{
        line: line_count + extra_nl_l1,
        unit: source.len() + 1,
    };
    const last_hunk: []const Step = if (steps_list.len() > 0) steps_list.slice()[steps_list.len() - 1].items.slice() else {
        let empty_s: [0]Step = undefined;
        empty_s[0..0]
    };
    let has_marker = false;
    let mi: usize = 0;
    while (mi < last_hunk.len) : (mi += 1) {
        if (!last_hunk[mi].has_line_ending) {
            has_marker = true;
            break;
        }
    }
    if (has_marker && !changeLastNewline(&end, has_newline, last_hunk)) {
        const fail_hunk = if (hunks_to_apply.len > 0) hunks_to_apply.len - 1 else 0;
        freeStepLists(&steps_list);
        return ApplyResultLatin1{
            @"err": ApplyError{
                mismatch: MismatchErr{ hunk: fail_hunk, reason: Mismatch{ last_newline: {} } },
            },
        };
    }
    const is_made_at_end = has_marker || hasOnlyContextBefore(last_hunk);

    let add_units: usize = 0;
    let rem_units: usize = 0;
    const all_sl = steps_list.slice();
    hi = 0;
    while (hi < all_sl.len) : (hi += 1) {
        const ss = all_sl[hi].items.slice();
        let si: usize = 0;
        while (si < ss.len) : (si += 1) {
            if (ss[si].operation == .add) add_units += ss[si].totalLen() + 1;
            if (ss[si].operation == .remove) rem_units += ss[si].totalLen() + 1;
        }
    }
    const growth = if (add_units > rem_units) add_units - rem_units else 0;
    let out_l1 = DiffVec<u8>.withCapacity(end.unit + @min(growth, source.len()));
    let src = SourceState{
        text: source,
        line_count: line_count,
        end: end,
        has_index: false,
        index: LineIndex.init(),
        work: WORK_BASE + WORK_PER_UNIT * source.len(),
    };

    let copied = Place{};
    let offset: isize = 0;
    hi = 0;
    while (hi < hunks_to_apply.len) : (hi += 1) {
        const hunk = hunks_to_apply[hi];
        const steps = all_sl[hi].items.slice();
        const declared_u = if (hunk.old_start > 0) @as(usize, hunk.old_start - 1) else 0;
        const declared = @as(isize, @intCast(declared_u));
        const prefers_end = (hi + 1 == hunks_to_apply.len) && is_made_at_end;
        const loc_opt = src.locate(steps, declared + offset, copied, prefers_end);
        if (loc_opt == null) {
            const reason_l1 = src.mismatchReason(steps, declared + offset, copied);
            src.deinit();
            freeStepLists(&steps_list);
            out_l1.~init();
            return ApplyResultLatin1{
                @"err": ApplyError{ mismatch: MismatchErr{ hunk: hi, reason: move reason_l1 } },
            };
        }
        let at = loc_opt.?;
        offset = @as(isize, @intCast(at.line)) - declared;
        copySourceLatin1(&out_l1, &src, copied, at);
        copied = at;
        let has_last_line = false;
        let si: usize = 0;
        while (si < steps.len) : (si += 1) {
            const st = steps[si];
            if (!st.has_line_ending && (st.operation == .add || st.operation == .remove)) {
                has_last_line = true;
            }
            const next = at.after(st.totalLen());
            switch (st.operation) {
                .keep => at = next,
                .remove => {
                    copySourceLatin1(&out_l1, &src, copied, at);
                    at = next;
                    copied = next;
                },
                .add => {
                    copySourceLatin1(&out_l1, &src, copied, at);
                    copied = at;
                    appendCodeUnitsLatin1(&out_l1, st.text);
                    if (st.has_cr) out_l1.push('\r');
                    out_l1.push('\n');
                },
                .no_newline => {},
            }
        }
        if (copied.line > line_count || (has_last_line && at.line < line_count)) {
            src.deinit();
            freeStepLists(&steps_list);
            out_l1.~init();
            return ApplyResultLatin1{
                @"err": ApplyError{ mismatch: MismatchErr{ hunk: hi, reason: Mismatch{ last_newline: {} } } },
            };
        }
    }
    copySourceLatin1(&out_l1, &src, copied, end);
    * = out_l1.pop();
    const out_last_cr = out_l1.len() > 0 && out_l1.get(out_l1.len() - 1) == '\r';
    if (!checkTrailingCr(all_sl, out_last_cr, isLast(source, '\r'))) {
        const fail_hunk = if (hunks_to_apply.len > 0) hunks_to_apply.len - 1 else 0;
        src.deinit();
        freeStepLists(&steps_list);
        out_l1.~init();
        return ApplyResultLatin1{
            @"err": ApplyError{ mismatch: MismatchErr{ hunk: fail_hunk, reason: Mismatch{ last_newline: {} } } },
        };
    }
    src.deinit();
    freeStepLists(&steps_list);
    return ApplyResultLatin1{ ok: move out_l1 };
}

pub fn applyUtf16(source: CodeUnits, hunks_to_apply: []const HunkToApply): ApplyResultUtf16 {
    let steps_list = DiffVec<StepList>.withCapacity(hunks_to_apply.len);
    let hi: usize = 0;
    while (hi < hunks_to_apply.len) : (hi += 1) {
        const sr = stepsOf(hunks_to_apply[hi].lines);
        switch (sr) {
            .ok sl_u16 => steps_list.push(move sl_u16),
            .invalid_line line_idx => {
                freeStepLists(&steps_list);
                return ApplyResultUtf16{
                    @"err": ApplyError{
                        invalid_operation: InvalidOpErr{ hunk: hi, line: line_idx },
                    },
                };
            },
        }
    }

    convertLineEndings(source, steps_list.sliceMut());
    const line_count = countLines(source);
    const has_newline = source.isEmpty() || isLast(source, '\n');
    const extra_nl_l1: usize = if (has_newline) 1 else 0;
    let end = Place{
        line: line_count + extra_nl_l1,
        unit: source.len() + 1,
    };
    const last_hunk: []const Step = if (steps_list.len() > 0) steps_list.slice()[steps_list.len() - 1].items.slice() else {
        let empty_s: [0]Step = undefined;
        empty_s[0..0]
    };
    let has_marker = false;
    let mi: usize = 0;
    while (mi < last_hunk.len) : (mi += 1) {
        if (!last_hunk[mi].has_line_ending) {
            has_marker = true;
            break;
        }
    }
    if (has_marker && !changeLastNewline(&end, has_newline, last_hunk)) {
        const fail_hunk = if (hunks_to_apply.len > 0) hunks_to_apply.len - 1 else 0;
        freeStepLists(&steps_list);
        return ApplyResultUtf16{
            @"err": ApplyError{
                mismatch: MismatchErr{ hunk: fail_hunk, reason: Mismatch{ last_newline: {} } },
            },
        };
    }
    const is_made_at_end = has_marker || hasOnlyContextBefore(last_hunk);

    let add_units: usize = 0;
    let rem_units: usize = 0;
    const all_sl = steps_list.slice();
    hi = 0;
    while (hi < all_sl.len) : (hi += 1) {
        const ss = all_sl[hi].items.slice();
        let si: usize = 0;
        while (si < ss.len) : (si += 1) {
            if (ss[si].operation == .add) add_units += ss[si].totalLen() + 1;
            if (ss[si].operation == .remove) rem_units += ss[si].totalLen() + 1;
        }
    }
    const growth = if (add_units > rem_units) add_units - rem_units else 0;
    let out_u16 = DiffVec<u16>.withCapacity(end.unit + @min(growth, source.len()));
    let src = SourceState{
        text: source,
        line_count: line_count,
        end: end,
        has_index: false,
        index: LineIndex.init(),
        work: WORK_BASE + WORK_PER_UNIT * source.len(),
    };

    let copied = Place{};
    let offset: isize = 0;
    hi = 0;
    while (hi < hunks_to_apply.len) : (hi += 1) {
        const hunk = hunks_to_apply[hi];
        const steps = all_sl[hi].items.slice();
        const declared_u = if (hunk.old_start > 0) @as(usize, hunk.old_start - 1) else 0;
        const declared = @as(isize, @intCast(declared_u));
        const prefers_end = (hi + 1 == hunks_to_apply.len) && is_made_at_end;
        const loc_opt = src.locate(steps, declared + offset, copied, prefers_end);
        if (loc_opt == null) {
            const reason_u16 = src.mismatchReason(steps, declared + offset, copied);
            src.deinit();
            freeStepLists(&steps_list);
            out_u16.~init();
            return ApplyResultUtf16{
                @"err": ApplyError{ mismatch: MismatchErr{ hunk: hi, reason: move reason_u16 } },
            };
        }
        let at = loc_opt.?;
        offset = @as(isize, @intCast(at.line)) - declared;
        copySourceUtf16(&out_u16, &src, copied, at);
        copied = at;
        let has_last_line = false;
        let si: usize = 0;
        while (si < steps.len) : (si += 1) {
            const st = steps[si];
            if (!st.has_line_ending && (st.operation == .add || st.operation == .remove)) {
                has_last_line = true;
            }
            const next = at.after(st.totalLen());
            switch (st.operation) {
                .keep => at = next,
                .remove => {
                    copySourceUtf16(&out_u16, &src, copied, at);
                    at = next;
                    copied = next;
                },
                .add => {
                    copySourceUtf16(&out_u16, &src, copied, at);
                    copied = at;
                    appendCodeUnitsUtf16(&out_u16, st.text);
                    if (st.has_cr) out_u16.push('\r');
                    out_u16.push('\n');
                },
                .no_newline => {},
            }
        }
        if (copied.line > line_count || (has_last_line && at.line < line_count)) {
            src.deinit();
            freeStepLists(&steps_list);
            out_u16.~init();
            return ApplyResultUtf16{
                @"err": ApplyError{ mismatch: MismatchErr{ hunk: hi, reason: Mismatch{ last_newline: {} } } },
            };
        }
    }
    copySourceUtf16(&out_u16, &src, copied, end);
    * = out_u16.pop();
    const out_last_cr = out_u16.len() > 0 && out_u16.get(out_u16.len() - 1) == '\r';
    if (!checkTrailingCr(all_sl, out_last_cr, isLast(source, '\r'))) {
        const fail_hunk = if (hunks_to_apply.len > 0) hunks_to_apply.len - 1 else 0;
        src.deinit();
        freeStepLists(&steps_list);
        out_u16.~init();
        return ApplyResultUtf16{
            @"err": ApplyError{ mismatch: MismatchErr{ hunk: fail_hunk, reason: Mismatch{ last_newline: {} } } },
        };
    }
    src.deinit();
    freeStepLists(&steps_list);
    return ApplyResultUtf16{ ok: move out_u16 };
}
