// Source: bun-v1.5.0 src/sema/check/explain.rs | Eco: standalone

pub type FileId = u32;
pub type Atom = u32;
pub type Sym = u64;
pub type Args = []const []const u8;

pub const NOWHERE_FILE: FileId = 0xFFFF_FFFF;
pub const NO_LENGTH: u32 = 0xFFFF_FFFF;

pub struct Location { file: FileId = NOWHERE_FILE, start: u32 = 0, end: u32 = 0 }
pub const NOWHERE: Location = Location{ file: NOWHERE_FILE, start: 0, end: 0 };

pub enum Category: u8 { Error = 0, Warning = 1, Suggestion = 2, Message = 3 }
pub enum DiagnosticClass: u8 {
    EarlyError = 0, TypeScriptGrammar = 1, Semantic = 2,
    MissingDeclaration = 3, Style = 4, DeclarationFile = 5, EmittedOutput = 6,
}
pub union(enum) DiagnosticSubject { None: void, ModuleSpecifier: Atom, MemberContainer: Sym }
pub struct Line { code: u32 = 0, args: Args = [], level: u32 = 0 }

pub struct Reported {
    file: FileId = NOWHERE_FILE, start: u32 = 0, end: u32 = NO_LENGTH, code: u32 = 0,
    is_external: bool = false, is_suggestion: bool = false, was_bare: bool = false,
    args: Args = [], message_chain: []Reported = [], message_chain_len: usize = 0,
    related_information: []Reported = [],
    cls: DiagnosticClass = .Semantic, subject: DiagnosticSubject = .None,

    static fn make(loc: Location, code: u32, args: Args): Reported {
        return Reported{ file: loc.file, start: loc.start, end: loc.end, code: code, args: args };
    }
    fn is_bare(): bool { return _.end == NO_LENGTH; }
}

pub fn add_lines(chain: []Reported, chain_len: *usize, lines: []const Line) {
    for (line of lines) {
        const cur_len = chain_len.*;
        if (line.level <= 1 || cur_len == 0) {
            if (cur_len < chain.len) {
                chain[cur_len] = Reported.make(NOWHERE, line.code, line.args);
                chain_len.* += 1;
            }
            continue;
        }
        let target: *Reported! = unsafe { &chain[cur_len - 1] };
        let depth: u32 = 1;
        while (depth + 1 < line.level) : (depth += 1) {
            const sub_len = unsafe { target.message_chain_len };
            if (sub_len == 0) break;
            target = unsafe { &target.message_chain[sub_len - 1] };
        }
        unsafe {
            if (target.message_chain_len < target.message_chain.len) {
                target.message_chain[target.message_chain_len] = Reported.make(NOWHERE, line.code, line.args);
                target.message_chain_len += 1;
            }
        }
    }
}

pub struct MessageSpec { category: Category, template: []const u8 }
pub type MessageSpecOpt = MessageSpec?;

pub struct TextBuf {
    buf: []u8, len: usize = 0,
    fn push_byte(*_, b: u8) {
        if (_.len < _.buf.len) { _.buf[_.len] = b; _.len += 1; }
    }
    fn push_spaces(*_, count: usize) {
        let i: usize = 0;
        while (i < count) : (i += 1) _.push_byte(' ');
    }
    fn bytes(): []const u8 { return _.buf[0.._.len]; }
}

pub const MessageLookupFn = *const fn (*!?, u32) MessageSpecOpt;
pub const FormatMsgFn = *const fn (*!?, *TextBuf, []const u8, Args) void;
pub const ValidUtf8Fn = *const fn (*!?, []const u8) []const u8;
pub const U32BytesFn = *const fn (*!?, u32) []const u8;
pub const DiagnosticEndFn = *const fn (*!?, FileId, u32, u32) u32;

pub struct MessagesView {
    ctx: *!? = null, lookup: MessageLookupFn, format: FormatMsgFn, to_valid_utf8: ValidUtf8Fn,
}

pub struct MessageChain {
    code: u32 = 0, args: Args = [], message_chain: []const MessageChain = [],

    fn flatten(msgs: MessagesView, text: *TextBuf, level: usize) {
        text.push_byte('\n');
        text.push_spaces(2 * level);
        let template: []const u8 = "";
        if (spec := msgs.lookup(msgs.ctx, _.code)) template = spec.template;
        msgs.format(msgs.ctx, text, template, _.args);
        for (entry of _.message_chain) entry.flatten(msgs, text, level + 1);
    }
}

pub struct RelatedExplained {
    at: Location? = null, code: u32 = 0, category: Category = .Message,
    text: []const u8 = "", args: Args = [], message_chain: []const MessageChain = [],
}

pub struct Explained {
    start: u32 = 0, end: u32 = 0, code: u32 = 0, category: Category = .Error,
    text: []const u8 = "", args: Args = [],
    message_chain: []const MessageChain = [], related: []const RelatedExplained = [],
    external_source: []const u8 = "",
    cls: DiagnosticClass = .Semantic, subject: DiagnosticSubject = .None,
}

pub struct ExplainChecker {
    ctx: *!? = null, captures_suggestions_opt: bool = false,
    atom_bytes: U32BytesFn, file_text: U32BytesFn, diagnostic_end: DiagnosticEndFn,

    fn captures_suggestions(): bool { return _.captures_suggestions_opt; }
    fn atom_text(name: Atom): []const u8 { return _.atom_bytes(_.ctx, name); }

    fn source_text(file: FileId, start: u32, end: u32): []const u8 {
        const text = _.file_text(_.ctx, file);
        const clamped_end = if (usize(end) < text.len) usize(end) else text.len;
        const clamped_start = if (usize(start) < clamped_end) usize(start) else clamped_end;
        return text[clamped_start..clamped_end];
    }

    fn resolve_span_end(d: *Reported) {
        d.was_bare = d.is_bare();
        d.end = _.diagnostic_end(_.ctx, d.file, d.start, d.end);
    }
}

pub struct FormattedDiagnostic { category: Category, text: []const u8 }

pub fn format_reported(
    msgs: MessagesView, d: Reported, default_category: Category,
    chain: []const MessageChain, text: *TextBuf,
): FormattedDiagnostic {
    let category = default_category;
    let template: []const u8 = "Unknown error.";
    if (spec := msgs.lookup(msgs.ctx, d.code)) {
        category = spec.category;
        template = spec.template;
    }
    msgs.format(msgs.ctx, text, template, d.args);
    for (entry of chain) entry.flatten(msgs, text, 1);
    return FormattedDiagnostic{ category: category, text: msgs.to_valid_utf8(msgs.ctx, text.bytes()) };
}

pub fn explain_reported(
    msgs: MessagesView, d: Reported, chain: []const MessageChain,
    related_out: []RelatedExplained, text: *TextBuf, related_buf: *TextBuf,
): Explained {
    if (d.is_external && d.args.len == 2) {
        return Explained{
            start: d.start, end: d.end, code: d.code, category: .Error,
            text: msgs.to_valid_utf8(msgs.ctx, d.args[0]), external_source: d.args[1],
            args: d.args, cls: d.cls, subject: d.subject,
        };
    }
    const primary = format_reported(msgs, d, .Error, chain, text);
    let rel_len: usize = 0;
    for (rel of d.related_information) {
        if (rel_len >= related_out.len) break;
        related_buf.len = 0;
        const fmt = format_reported(msgs, rel, .Message, [], related_buf);
        const rel_end = if (rel.end == NO_LENGTH) rel.start else rel.end;
        let at: Location? = null;
        if (rel.file != NOWHERE.file) at = Location{ file: rel.file, start: rel.start, end: rel_end };
        related_out[rel_len] = RelatedExplained{
            at: at, code: rel.code, category: fmt.category,
            text: fmt.text, args: rel.args, message_chain: [],
        };
        rel_len += 1;
    }
    return Explained{
        start: d.start, end: d.end, code: d.code,
        category: if (d.is_suggestion) .Suggestion else primary.category,
        text: primary.text, args: d.args, message_chain: chain,
        related: related_out[0..rel_len], cls: d.cls, subject: d.subject,
    };
}
