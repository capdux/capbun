// Source: bun-v1.5.0 src/aot/report/entry.rs | Eco: decouple

import engine_records from "../diagnostics/engine_records.cp";
import message from "./message.cp";

pub const ExplainSet = message.ExplainSet;
pub const NoteLabel = message.NoteLabel;
pub const MsgKind = message.MsgKind;
pub const MsgData = message.MsgData;
pub const Msg = message.Msg;
pub const ReportMessage = message.ReportMessage;
pub const Position = engine_records.Position;
pub const ModuleId = engine_records.ModuleId;
pub const SourceTexts = engine_records.SourceTexts;

pub enum EntryLevel: u8 {
    Plain,
    Note,
    Warning,
}

pub struct ReportNote {
    label: NoteLabel,
    text: std.array_list.Managed(u8),
    position: Position?,

    static fn initCopy(allocator: std.mem.Allocator, label: NoteLabel, text: []const u8, position: Position?): ReportNote! {
        let buf = std.array_list.Managed(u8).init(allocator);
        errdefer buf.deinit();
        buf.appendSlice(text)?;
        return ReportNote{
            label: label,
            text: move buf,
            position: position,
        };
    }

    ~init() {
        _.text.deinit();
    }
}

pub struct ReportEntry {
    kind: ExplainSet,
    level: EntryLevel,
    text: std.array_list.Managed(u8),
    position: Position?,
    notes: std.array_list.Managed(ReportNote),

    static fn line(allocator: std.mem.Allocator, kind: ExplainSet, text: []const u8): ReportEntry! {
        let entry = ReportEntry.at(allocator, kind, text, null)?;
        entry.level = .Plain;
        return move entry;
    }

    static fn at(allocator: std.mem.Allocator, kind: ExplainSet, text: []const u8, position: Position?): ReportEntry! {
        let buf = std.array_list.Managed(u8).init(allocator);
        errdefer buf.deinit();
        buf.appendSlice(text)?;
        let notes = std.array_list.Managed(ReportNote).init(allocator);
        return ReportEntry{
            kind: kind,
            level: .Note,
            text: move buf,
            position: position,
            notes: move notes,
        };
    }

    static fn fromOwned(allocator: std.mem.Allocator, kind: ExplainSet, level: EntryLevel, move text: std.array_list.Managed(u8), position: Position?): ReportEntry {
        return ReportEntry{
            kind: kind,
            level: level,
            text: move text,
            position: position,
            notes: std.array_list.Managed(ReportNote).init(allocator),
        };
    }

    fn addNote(*_, allocator: std.mem.Allocator, label: NoteLabel, text: []const u8, position: Position?)! {
        let note = ReportNote.initCopy(allocator, label, text, position)?;
        errdefer note.~init();
        _.notes.append(move note)?;
    }

    ~init() {
        for (*n of _.notes.items) {
            n.~init();
        }
        _.notes.deinit();
        _.text.deinit();
    }
}

fn isAllAscii(text: []const u8): bool {
    for (b of text) {
        if (b >= 0x80) return false;
    }
    return true;
}

fn appendHex2(out: *std.array_list.Managed(u8), b: u8)! {
    const hex = "0123456789abcdef";
    let buf: [4]u8 = undefined;
    buf[0] = '\\';
    buf[1] = 'x';
    buf[2] = hex[@as(usize, b >> 4)];
    buf[3] = hex[@as(usize, b & 0xF)];
    out.appendSlice(buf[0..4])?;
}

fn appendHex4(out: *std.array_list.Managed(u8), cp: u21)! {
    const hex = "0123456789abcdef";
    let buf: [6]u8 = undefined;
    buf[0] = '\\';
    buf[1] = 'u';
    buf[2] = hex[@as(usize, (cp >> 12) & 0xF)];
    buf[3] = hex[@as(usize, (cp >> 8) & 0xF)];
    buf[4] = hex[@as(usize, (cp >> 4) & 0xF)];
    buf[5] = hex[@as(usize, cp & 0xF)];
    out.appendSlice(buf[0..6])?;
}

fn isBidiControl(cp: u21): bool {
    return (cp >= 0x202A && cp <= 0x202E) ||
        (cp >= 0x2066 && cp <= 0x2069) ||
        cp == 0x200E || cp == 0x200F || cp == 0x061C;
}

fn escapeControlChars(allocator: std.mem.Allocator, text: []const u8, allow_multiline: bool, keep_del: bool): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    let i: usize = 0;
    while (i < text.len) {
        const b = text[i];
        if (b < 0x80) {
            if (b == '\n') {
                if (allow_multiline) {
                    out.append('\n')?;
                } else {
                    out.appendSlice("\\n")?;
                }
            } else if (b == '\r') {
                if (allow_multiline) {
                    out.append('\r')?;
                } else {
                    out.appendSlice("\\r")?;
                }
            } else if (b == '\t') {
                if (allow_multiline) {
                    out.append('\t')?;
                } else {
                    out.appendSlice("\\t")?;
                }
            } else if (b < 0x20) {
                appendHex2(*out, b)?;
            } else if (b == 0x7F) {
                if (keep_del) {
                    out.append(b)?;
                } else {
                    appendHex2(*out, b)?;
                }
            } else {
                out.append(b)?;
            }
            i += 1;
            continue;
        }
        const seq_len = std.unicode.utf8ByteSequenceLength(b) catch 0;
        if (seq_len >= 2 && i + seq_len <= text.len) {
            const slice = text[i .. i + seq_len];
            const cp_opt: u21? = std.unicode.utf8Decode(slice) catch null;
            if (cp := cp_opt) {
                if ((cp >= 0x80 && cp <= 0x9F) || isBidiControl(cp)) {
                    appendHex4(*out, cp)?;
                } else {
                    out.appendSlice(slice)?;
                }
                i += seq_len;
                continue;
            }
        }
        appendHex2(*out, b)?;
        i += 1;
    }
    return move out;
}

/// JSON has the `\u202e` of the escaper, but not its `\x7f`.
pub fn printableJson(allocator: std.mem.Allocator, text: []const u8): std.array_list.Managed(u8)! {
    if (isAllAscii(text)) {
        let out = std.array_list.Managed(u8).init(allocator);
        errdefer out.deinit();
        out.appendSlice(text)?;
        return move out;
    }
    return escapeControlChars(allocator, text, false, true);
}

/// The name of a property or a function can be any string.
pub fn printable(allocator: std.mem.Allocator, text: []const u8, kind: ExplainSet, level: EntryLevel): std.array_list.Managed(u8)! {
    if (message.isJsonReport(kind)) {
        return printableJson(allocator, text);
    }
    return switch (level) {
        .Plain => escapeControlChars(allocator, text, true, false),
        .Note, .Warning => escapeControlChars(allocator, text, false, false),
    };
}

struct PartItem {
    text: std.array_list.Managed(u8),
    position: Position?,

    ~init() {
        _.text.deinit();
    }
}

struct PartOrderCtx {
    parts: []const PartItem,
}

fn positionLess(a: Position?, b: Position?): bool {
    if (av := a) {
        if (bv := b) {
            if (av.module.raw != bv.module.raw) return av.module.raw < bv.module.raw;
            return av.offset < bv.offset;
        }
        return false;
    }
    return b != null;
}

fn partOrderLess(ctx: PartOrderCtx, a: usize, b: usize): bool {
    return positionLess(ctx.parts[a].position, ctx.parts[b].position);
}

pub fn toMessages(
    allocator: std.mem.Allocator,
    texts: SourceTexts,
    entries: []const ReportEntry,
): std.array_list.Managed(ReportMessage)! {
    let parts = std.array_list.Managed(PartItem).init(allocator);
    defer {
        for (*p of parts.items) p.~init();
        parts.deinit();
    }
    for (entry of entries) {
        let main_txt = printable(allocator, entry.text.items, entry.kind, entry.level)?;
        errdefer main_txt.deinit();
        parts.append(PartItem{ text: move main_txt, position: entry.position })?;
        for (note of entry.notes.items) {
            let note_txt = printable(allocator, note.text.items, entry.kind, entry.level)?;
            errdefer note_txt.deinit();
            parts.append(PartItem{ text: move note_txt, position: note.position })?;
        }
    }

    let order = std.array_list.Managed(usize).init(allocator);
    defer order.deinit();
    let idx: usize = 0;
    while (idx < parts.items.len) : (idx += 1) {
        order.append(idx)?;
    }
    std.sort.pdq(usize, order.items, PartOrderCtx{ parts: parts.items }, partOrderLess);

    let has_loc = std.array_list.Managed(bool).init(allocator);
    defer has_loc.deinit();
    has_loc.appendNTimes(false, parts.items.len)?;
    for (oi of order.items) {
        if (pos := parts.items[oi].position) {
            has_loc.items[oi] = texts.locate(pos) != null;
        }
    }

    let out = std.array_list.Managed(ReportMessage).init(allocator);
    errdefer {
        for (*m of out.items) m.~init();
        out.deinit();
    }

    let cursor: usize = 0;
    for (entry of entries) {
        let main_copy = std.array_list.Managed(u8).init(allocator);
        errdefer main_copy.deinit();
        main_copy.appendSlice(parts.items[cursor].text.items)?;
        const main_has_loc = has_loc.items[cursor];
        cursor += 1;

        let msg_notes = std.array_list.Managed(MsgData).init(allocator);
        errdefer {
            for (*n of msg_notes.items) n.~init();
            msg_notes.deinit();
        }
        let note_labels = std.array_list.Managed(NoteLabel).init(allocator);
        errdefer note_labels.deinit();

        for (note of entry.notes.items) {
            let note_copy = std.array_list.Managed(u8).init(allocator);
            errdefer note_copy.deinit();
            note_copy.appendSlice(parts.items[cursor].text.items)?;
            const n_has_loc = has_loc.items[cursor];
            cursor += 1;
            msg_notes.append(MsgData{ text: move note_copy, has_location: n_has_loc })?;
            note_labels.append(note.label)?;
        }

        const msg_kind: MsgKind = if (entry.level == .Warning) .Warn else .Note;
        let msg = Msg{
            kind: msg_kind,
            data: MsgData{ text: move main_copy, has_location: main_has_loc },
            notes: move msg_notes,
        };
        out.append(ReportMessage{
            kind: entry.kind,
            message: move msg,
            is_plain: entry.level == .Plain,
            note_labels: move note_labels,
        })?;
    }
    return move out;
}

pub fn testEntryAndEscaping(allocator: std.mem.Allocator)! {
    let e1 = ReportEntry.line(allocator, ExplainSet.TEXT, "heading")?;
    defer e1.~init();
    std.debug.assert(e1.level == .Plain);

    let e2 = ReportEntry.at(allocator, ExplainSet.TEXT, "cause", null)?;
    defer e2.~init();
    e2.level = .Warning;
    e2.addNote(allocator, .Slow, "read", null)?;
    e2.addNote(allocator, .Fix, "change", null)?;
    std.debug.assert(e2.notes.items.len == 2);

    let esc = printable(allocator, "a\n\x1b\xc2\x9b\xe2\x80\xae", ExplainSet.TEXT, .Note)?;
    defer esc.deinit();
    std.debug.assert(std.mem.eql(u8, esc.items, "a\\n\\x1b\\u009b\\u202e"));

    let json_esc = printable(allocator, "{\"f\":\"\xc3\xb6\\n\x7f\xc2\x9b\xe2\x80\xae\"}", ExplainSet.JSON, .Plain)?;
    defer json_esc.deinit();
    std.debug.assert(std.mem.eql(u8, json_esc.items, "{\"f\":\"\xc3\xb6\\n\x7f\\u009b\\u202e\"}"));
}
