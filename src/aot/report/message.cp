// Source: bun-v1.5.0 src/aot/report/message.rs | Eco: decouple

import aot_opts from "../../options_types/aot_options.cp";

pub const ExplainSet = aot_opts.ExplainSet;
pub const LINE_LABEL: []const u8 = "aot: ";

pub const ANSI_CYAN: []const u8 = "\x1b[36m";
pub const ANSI_DIM: []const u8 = "\x1b[2m";
pub const ANSI_GREEN: []const u8 = "\x1b[32m";
pub const ANSI_YELLOW: []const u8 = "\x1b[33m";
pub const ANSI_RESET: []const u8 = "\x1b[0m";

pub struct Label { word: []const u8, color: []const u8, text_color: []const u8 }

pub enum MsgKind: u8 {
    Error, Warn, Note,
    fn label(): Label {
        return switch (_) {
            .Error => Label{ word: "error", color: "\x1b[31m", text_color: "" },
            .Warn => Label{ word: "warn", color: ANSI_YELLOW, text_color: "" },
            .Note => Label{ word: "note", color: ANSI_CYAN, text_color: "" },
        };
    }
}

/// What a line below the headline of an entry answers.
pub enum NoteLabel: u8 {
    Note, Slow, Also, Fix, Docs,
    fn label(): Label {
        return switch (_) {
            .Note => MsgKind.Note.label(),
            .Slow => Label{ word: "slow", color: ANSI_YELLOW, text_color: "" },
            .Also => Label{ word: "also", color: ANSI_YELLOW, text_color: "" },
            .Fix => Label{ word: " fix", color: ANSI_GREEN, text_color: "" },
            .Docs => Label{ word: "docs", color: ANSI_DIM, text_color: ANSI_CYAN },
        };
    }
}

pub struct MsgData {
    text: std.array_list.Managed(u8),
    has_location: bool,
    ~init() { _.text.deinit(); }
}

pub struct Msg {
    kind: MsgKind,
    data: MsgData,
    notes: std.array_list.Managed(MsgData),
    ~init() {
        for (*n of _.notes.items) n.~init();
        _.notes.deinit();
        _.data.~init();
    }
}

pub struct ReportMessage {
    kind: ExplainSet,
    message: Msg,
    /// A heading or a closing line goes without `warn:` or `note:`.
    is_plain: bool,
    /// One for each note of `message`.
    note_labels: std.array_list.Managed(NoteLabel),
    ~init() {
        _.note_labels.deinit();
        _.message.~init();
    }
}

fn prependLabel(allocator: std.mem.Allocator, lbl: Label, data: *MsgData)! {
    const trimmed = std.mem.trimLeft(u8, lbl.word, " \t");
    let next = std.array_list.Managed(u8).init(allocator);
    errdefer next.deinit();
    next.appendSlice(trimmed)?;
    next.appendSlice(": ")?;
    next.appendSlice(data.text.items)?;
    data.text.deinit();
    data.text = move next;
}

/// A log of a build has one level and one kind of note, so a label becomes the start of the text.
pub fn intoLogMessage(allocator: std.mem.Allocator, move report: ReportMessage): Msg! {
    let msg = move report.message;
    errdefer msg.~init();
    if (isMessageReport(report.kind) && !report.is_plain) {
        prependLabel(allocator, msg.kind.label(), *msg.data)?;
    }
    let i: usize = 0;
    while (i < msg.notes.items.len && i < report.note_labels.items.len) : (i += 1) {
        const lbl = report.note_labels.items[i];
        if (lbl != .Note) prependLabel(allocator, lbl.label(), *msg.notes.items[i])?;
    }
    return move msg;
}

pub fn isJsonReport(kind: ExplainSet): bool {
    return kind.intersects(ExplainSet.fromBits(ExplainSet.JSON | ExplainSet.CHECKS_JSON));
}

pub fn isMessageReport(kind: ExplainSet): bool {
    return kind.intersects(ExplainSet.fromBits(ExplainSet.TEXT | ExplainSet.CHECKS));
}

pub fn hasLineLabel(kind: ExplainSet): bool {
    return kind.intersects(ExplainSet.fromBits(ExplainSet.RUNTIME_USE | ExplainSet.ALLOCATIONS | ExplainSet.FORMS));
}

/// Which of the reports that are lines to write.
pub enum LineFormat: u8 { Text, Json }

pub fn writeLines(messages: []const ReportMessage, format: LineFormat, out: *std.array_list.Managed(u8))! {
    const want_json = format == .Json;
    for (report of messages) {
        if (isMessageReport(report.kind) || isJsonReport(report.kind) != want_json) continue;
        if (hasLineLabel(report.kind)) out.appendSlice(LINE_LABEL)?;
        out.appendSlice(report.message.data.text.items)?;
        out.append('\n')?;
    }
}

fn writeLabeled(data: MsgData, lbl: Label, has_colors: bool, out: *std.array_list.Managed(u8))! {
    if (has_colors) {
        out.appendSlice(lbl.color)?;
        out.appendSlice(lbl.word)?;
        out.appendSlice(": ")?;
        out.appendSlice(ANSI_RESET)?;
        if (lbl.text_color.len > 0) out.appendSlice(lbl.text_color)?;
        out.appendSlice(data.text.items)?;
        if (lbl.text_color.len > 0) out.appendSlice(ANSI_RESET)?;
    } else {
        out.appendSlice(lbl.word)?;
        out.appendSlice(": ")?;
        out.appendSlice(data.text.items)?;
    }
    out.append('\n')?;
}

/// An empty line follows whatever has a place in the code, and two follow an entry of several parts.
pub fn writeMessages(messages: []const ReportMessage, has_colors: bool, out: *std.array_list.Managed(u8))! {
    let separator: []const u8 = "";
    for (report of messages) {
        if (!isMessageReport(report.kind)) continue;
        out.appendSlice(separator)?;
        if (report.is_plain) {
            out.appendSlice(report.message.data.text.items)?;
            out.append('\n')?;
        } else {
            writeLabeled(report.message.data, report.message.kind.label(), has_colors, out)?;
        }
        let follows_place = report.message.data.has_location;
        let i: usize = 0;
        while (i < report.message.notes.items.len && i < report.note_labels.items.len) : (i += 1) {
            const note = report.message.notes.items[i];
            if (follows_place || note.has_location) out.append('\n')?;
            writeLabeled(note, report.note_labels.items[i].label(), has_colors, out)?;
            follows_place = note.has_location;
        }
        separator = if (report.message.notes.items.len == 0) "\n" else "\n\n";
    }
}
