// Source: bun-v1.5.0 src/http1/message/mod.rs | Eco: standalone

import byte_sets from "../byte_sets.cp";
import chunks_mod from "./chunks.cp";
import err_mod from "./error.cp";
import fields_mod from "./fields.cp";
import method_mod from "./method.cp";
import start_line_mod from "./start_line.cp";

const ByteSet = byte_sets.ByteSet;
const CONTENT = byte_sets.CONTENT;
const LINE = byte_sets.LINE;
const RELAXED_CONTENT = byte_sets.RELAXED_CONTENT;

pub const ParseError = err_mod.ParseError;
pub const isHttp1Method = method_mod.isHttp1Method;
pub const methodNames = method_mod.methodNames;

pub const ChunkPart = chunks_mod.ChunkPart;
pub const MAX_EXTENSIONS_LEN = chunks_mod.MAX_EXTENSIONS_LEN;
pub const Field = fields_mod.Field;
pub const FieldPart = fields_mod.FieldPart;
pub const StartLinePart = start_line_mod.StartLinePart;

/// Byte range `[start, end)` inside an input or saved buffer.
pub struct ByteRange {
    start: usize = 0,
    end: usize = 0,

    @inline fn isEmpty(): bool { return _.start >= _.end; }
    @inline fn len(): usize { return if (_.end <= _.start) 0 else _.end - _.start; }
}

/// What to accept in spite of RFC 9112.
pub struct Lenient {
    bits: u32 = 0,

    static const HEADERS: u32 = 1 << 0;
    static const CHUNKED_LENGTH: u32 = 1 << 1;
    static const KEEP_ALIVE: u32 = 1 << 2;
    static const TRANSFER_ENCODING: u32 = 1 << 3;
    static const VERSION: u32 = 1 << 4;
    static const DATA_AFTER_CLOSE: u32 = 1 << 5;
    static const OPTIONAL_LF_AFTER_CR: u32 = 1 << 6;
    static const OPTIONAL_CRLF_AFTER_CHUNK: u32 = 1 << 7;
    static const OPTIONAL_CR_BEFORE_LF: u32 = 1 << 8;
    static const SPACES_AFTER_CHUNK_SIZE: u32 = 1 << 9;
    static const HEADER_VALUE_RELAXED: u32 = 1 << 10;

    static fn empty(): Lenient { return Lenient{ bits: 0 }; }
    static fn withBits(bits: u32): Lenient { return Lenient{ bits: bits }; }
    @inline fn contains(mask: u32): bool { return (_.bits & mask) == mask; }
    @inline fn add(*_, mask: u32) { _.bits |= mask; }
}

/// What is known of the current message.
pub struct Flags {
    bits: u16 = 0,

    static const CONNECTION_KEEP_ALIVE: u16 = 1 << 0;
    static const CONNECTION_CLOSE: u16 = 1 << 1;
    static const CONNECTION_UPGRADE: u16 = 1 << 2;
    static const UPGRADE: u16 = 1 << 3;
    static const CONTENT_LENGTH: u16 = 1 << 4;
    static const TRANSFER_ENCODING: u16 = 1 << 5;
    static const CHUNKED: u16 = 1 << 6;
    static const IN_TRAILERS: u16 = 1 << 7;
    static const SKIP_BODY: u16 = 1 << 8;
    /// Lasts until the next head is complete.
    static const SWITCHES_PROTOCOL: u16 = 1 << 9;
    static const IS_LAST: u16 = 1 << 10;
    static const MALFORMED_STATUS_TEXT: u16 = 1 << 11;

    static fn empty(): Flags { return Flags{ bits: 0 }; }
    @inline fn contains(mask: u16): bool { return (_.bits & mask) == mask; }
    @inline fn set(*_, mask: u16, enabled: bool) { if (enabled) { _.bits |= mask; } else { _.bits &= ~mask; } }
    @inline fn add(*_, mask: u16) { _.bits |= mask; }
    @inline fn remove(*_, mask: u16) { _.bits &= ~mask; }
}

pub enum MessageKind: u8 { Request, Response }
pub struct FailedEvent { parse_error: ParseError, consumed: usize }
pub struct HttpVersion { major: u8, minor: u8 }
pub struct FieldEntry { name: []const u8, value: []const u8 }
pub enum Eof: u8 { Ignored, CompletesMessage, CutsMessageShort }
pub err Stop { Short, Failed, FieldLimitNeeded, FieldsFull }

pub union(enum) Event {
    message_begin: void,
    /// A section of a request has a field. There is no limit without `MessageParser.setMaxFields`.
    field_limit_needed: void,
    /// The next call drops the fields so far to make room for more.
    fields_full: void,
    head_complete: void,
    body: ByteRange,
    /// The read is over. It is a part of the body after so many bytes.
    done_in_body: usize,
    message_complete: void,
    /// The read is over, after so many bytes. Any others belong to another protocol.
    done: usize,
    /// The read is over, after so many bytes.
    failed: FailedEvent,
}

pub union(enum) State {
    start: void,
    start_line: StartLinePart,
    fields: FieldPart,
    after_fields_full: void,
    after_head: void,
    /// A body with a length, or the data of a chunk.
    sized_body: void,
    body_until_eof: void,
    chunks: ChunkPart,
    message_done: void,
    after_message: void,
    closed: void,
}

/// Zero-allocation bounded storage for start-line text and up to 31 header pairs.
const MAX_FIELDS: usize = 31;
const MAX_TEXT_SLOTS: usize = 2 * MAX_FIELDS;
const SAVED_BUF_CAP: usize = 4096;

pub struct Texts {
    first_range: ByteRange = ByteRange{},
    names_and_values: [MAX_TEXT_SLOTS]ByteRange = undefined,
    nv_len: usize = 0,
    saved_count: usize = 0,
    saved_len: usize = 0,
    saved_buf: [SAVED_BUF_CAP]u8 = undefined,

    static fn init(): Texts {
        return Texts{
            first_range: ByteRange{},
            names_and_values: undefined,
            nv_len: 0,
            saved_count: 0,
            saved_len: 0,
            saved_buf: undefined,
        };
    }

    @inline fn clear(*_) { _.clearFirst(); _.nv_len = 0; _.saved_count = 0; _.saved_len = 0; }
    @inline fn clearFirst(*_) { _.first_range = ByteRange{}; }
    @inline fn lastIsName(): bool { return (_.nv_len & 1) != 0; }
    @inline fn fieldCount(): usize { return _.nv_len / 2; }

    @inline fn clearFields(*_) {
        _.nv_len = 0;
        if (_.saved_count > 1) {
            _.saved_count = 1;
            if (_.first_range.end <= _.saved_len) _.saved_len = _.first_range.end;
        }
    }

    @inline fn push(*_, text: ByteRange): bool {
        if (_.nv_len >= MAX_TEXT_SLOTS) return false;
        _.names_and_values[_.nv_len] = text;
        _.nv_len += 1;
        return true;
    }

    @inline fn appendSaved(*_, bytes: []const u8) {
        const room = SAVED_BUF_CAP - _.saved_len;
        const copy_len = if (bytes.len < room) bytes.len else room;
        if (copy_len > 0) {
            @memcpy(_.saved_buf[_.saved_len.._.saved_len + copy_len], bytes[0..copy_len]);
            _.saved_len += copy_len;
        }
    }

    @inline fn extend(*_, input: []const u8, text: ByteRange) {
        if (_.saved_count > _.nv_len) {
            _.appendSaved(sliceRange(input, text));
            if (_.nv_len > 0) { _.names_and_values[_.nv_len - 1].end = _.saved_len; }
            else { _.first_range.end = _.saved_len; }
        } else {
            if (_.nv_len > 0) { _.names_and_values[_.nv_len - 1] = text; }
            else { _.first_range = text; }
        }
    }

    @inline fn save(*_, input: []const u8) {
        const last_range = if (_.nv_len > 0) _.names_and_values[_.nv_len - 1] else _.first_range;
        const extra: usize = if (!last_range.isEmpty()) 1 else 0;
        const count = _.nv_len + extra;
        if (_.saved_count < count) _.saveUntil(input, count);
    }

    fn saveUntil(*_, input: []const u8, count: usize) {
        let idx = _.saved_count;
        while (idx < count) : (idx += 1) {
            if (idx == 0) {
                const start_pos = _.saved_len;
                _.appendSaved(sliceRange(input, _.first_range));
                _.first_range = ByteRange{ start: start_pos, end: _.saved_len };
            } else if (idx - 1 < _.nv_len) {
                const slot = idx - 1;
                const start_pos = _.saved_len;
                _.appendSaved(sliceRange(input, _.names_and_values[slot]));
                _.names_and_values[slot] = ByteRange{ start: start_pos, end: _.saved_len };
            }
        }
        _.saved_count = count;
    }

    @inline fn getAt(input: []const u8, index: usize, text: ByteRange): []const u8 {
        if (index < _.saved_count) return sliceRange(_.saved_buf[0.._.saved_len], text);
        return sliceRange(input, text);
    }

    @inline fn first(input: []const u8): []const u8 { return _.getAt(input, 0, _.first_range); }

    @inline fn last(input: []const u8): []const u8 {
        const last_range = if (_.nv_len > 0) _.names_and_values[_.nv_len - 1] else _.first_range;
        return _.getAt(input, _.nv_len, last_range);
    }

    @inline fn fieldAt(input: []const u8, idx: usize): FieldEntry {
        const name = _.getAt(input, 2 * idx + 1, _.names_and_values[2 * idx]);
        let value = _.getAt(input, 2 * idx + 2, _.names_and_values[2 * idx + 1]);
        while (value.len > 0 && (value[value.len - 1] == ' ' || value[value.len - 1] == '\t')) {
            value = value[0..value.len - 1];
        }
        return FieldEntry{ name: name, value: value };
    }
}

pub struct Cursor {
    input: []const u8,
    pos: usize,
    /// Where the text that `pos` is in starts, as far as it is in this read.
    mark: usize,

    @inline static fn init(input: []const u8, pos: usize): Cursor { return Cursor{ input: input, pos: pos, mark: pos }; }
    @inline fn peek(): u8 ! Stop { if (_.pos >= _.input.len) return error.Short; return _.input[_.pos]; }
    @inline fn bump(*_) { _.pos += 1; }
    @inline fn rest(): []const u8 { return if (_.pos >= _.input.len) "" else _.input[_.pos..]; }
    @inline fn setMark(*_) { _.mark = _.pos; }
    @inline fn marked(): ByteRange { return ByteRange{ start: _.mark, end: _.pos }; }
    @inline fn markedLen(): u64 { return @as(u64, _.pos - _.mark); }
    @inline fn markedBytes(): []const u8 { return sliceRange(_.input, _.marked()); }

    /// Returns the byte after the run.
    @inline fn skip(*_, set: ByteSet): u8 ! Stop {
        * = _.peek()?;
        _.pos += set.prefixLen(_.rest());
        return _.peek();
    }

    fn skipSpaces(*_): u8 ! Stop {
        while (true) { const b = _.peek()?; if (b != ' ') return b; _.bump(); }
    }

    fn skipBlanks(*_): u8 ! Stop {
        while (true) { const b = _.peek()?; if (!isBlank(b)) return b; _.bump(); }
    }

    fn skipNewlines(*_): u8 ! Stop {
        while (true) { const b = _.peek()?; if (!isNewline(b)) return b; _.bump(); }
    }

    fn skipAlpha(*_): u8 ! Stop {
        while (true) {
            const b = _.peek()?;
            if (!((b >= 'A' && b <= 'Z') || (b >= 'a' && b <= 'z'))) return b;
            _.bump();
        }
    }
}

/// Parses the requests or the responses of a connection, read by read.
pub struct MessageParser {
    kind: MessageKind,
    lenient: Lenient,
    /// What the value of a field is made of.
    value_bytes: ByteSet,
    max_section_len: u64,

    state: State,
    error_val: ParseError?,
    pending_error: ParseError?,
    /// How much of the current read is parsed.
    consumed: usize,

    method_val: u8,
    major_version: u8,
    minor_version: u8,
    status_code_val: u16,
    flags: Flags,
    /// What is left of the body or of the chunk.
    remaining: u64,

    /// What is left to match of a word, or what has matched of a method.
    word: []const u8,
    protocol_initial: u8,
    field: Field,
    /// Whether the list has transfer codings or connection options.
    lists_codings: bool,
    /// What the element of a list means, if nothing is added to it.
    flag_of_word: Flags,
    texts: Texts,

    /// What is left of `max_section_len`.
    section_room: u64,
    extensions_len: u64,
    /// Where the last head, piece of a body or message ends, from the start of the current read.
    delivered: i64,
    fields_left: u64?,

    /// The texts of a head, or of a trailer section, are shorter than `max_section_len` together.
    @inline
    static fn init(kind: MessageKind, lenient: Lenient, max_section_len: u64): MessageParser {
        const vb = if (lenient.contains(Lenient.HEADERS))
            LINE
        else if (lenient.contains(Lenient.HEADER_VALUE_RELAXED))
            RELAXED_CONTENT
        else
            CONTENT;
        return MessageParser{
            kind: kind,
            lenient: lenient,
            value_bytes: vb,
            max_section_len: max_section_len,
            state: State{ start: {} },
            error_val: null,
            pending_error: null,
            consumed: 0,
            method_val: 0,
            major_version: 0,
            minor_version: 0,
            status_code_val: 0,
            flags: Flags.empty(),
            remaining: 0,
            word: "",
            protocol_initial: 0,
            field: Field.Other,
            lists_codings: false,
            flag_of_word: Flags.empty(),
            texts: Texts.init(),
            section_room: 0,
            extensions_len: 0,
            delivered: 0,
            fields_left: null,
        };
    }

    /// Call it with the same `input` until the read is over. No read starts while there is an error.
    fn advance(*_, input: []const u8): Event {
        return _.nextEvent(input) catch |e| {
            if (e == error.Short) return _.completeRead(input);
            if (e == error.Failed) {
                const pe = _.pending_error ?? ParseError.Callback;
                _.pending_error = null;
                return Event{ failed: FailedEvent{ parse_error: pe, consumed: _.abort(input, pe) } };
            }
            if (e == error.FieldLimitNeeded) return Event{ field_limit_needed: {} };
            return Event{ fields_full: {} };
        };
    }

    fn nextEvent(*_, input: []const u8): Event ! Stop {
        while (true) {
            switch (_.state) {
                .start => {
                    * = _.skipNewlines(input)?;
                    return _.beginMessage();
                },
                .start_line => |part| {
                    start_line_mod.parseStartLine(_, input, part)?;
                    _.state = State{ fields: FieldPart.SectionStart };
                },
                .fields => |part| {
                    fields_mod.parseFields(_, input, part)?;
                    if (!_.flags.contains(Flags.IN_TRAILERS)) {
                        return _.completeHead();
                    }
                    _.state = State{ message_done: {} };
                },
                .after_fields_full => {
                    _.texts.clearFields();
                    _.state = State{ fields: FieldPart.LineStart };
                },
                .after_head => {
                    _.state = _.beginBody()?;
                },
                .sized_body, .body_until_eof => {
                    return _.takeBody(input);
                },
                .chunks => |part| {
                    chunks_mod.parseChunkHead(_, input, part)?;
                    if (_.remaining > 0) {
                        _.state = State{ sized_body: {} };
                        return _.takeBody(input);
                    }
                    _.flags.add(Flags.IN_TRAILERS);
                    _.section_room = _.max_section_len;
                    _.state = State{ fields: FieldPart.LineStart };
                },
                .message_done => {
                    _.state = State{ after_message: {} };
                    return _.deliver(Event{ message_complete: {} });
                },
                .after_message => {
                    _.state = _.endMessage()?;
                },
                .closed => {
                    return _.skipAfterClose(input);
                },
            }
        }
    }

    @inline
    fn deliver(*_, event: Event): Event {
        _.delivered = @as(i64, @intCast(_.consumed));
        return event;
    }

    /// What can be read between two deliveries leaves room for delimiters of section and extensions.
    @inline
    fn completeRead(*_, input: []const u8): Event {
        const diff_i64: i64 = @as(i64, @intCast(_.consumed)) - _.delivered;
        const undelivered_len: u64 = if (diff_i64 > 0) @as(u64, @intCast(diff_i64)) else 0;
        const limit = _.max_section_len +| MAX_EXTENSIONS_LEN;
        if (undelivered_len / 8 < limit) {
            return Event{ done: _.endRead(input) };
        }
        switch (_.state) {
            .closed => return Event{ done: _.endRead(input) },
            .chunks, .sized_body => {
                const pe = ParseError.ExtensionsTooLong;
                return Event{ failed: FailedEvent{ parse_error: pe, consumed: _.abort(input, pe) } };
            },
            else => {
                const pe = ParseError.SectionTooLong;
                return Event{ failed: FailedEvent{ parse_error: pe, consumed: _.abort(input, pe) } };
            },
        }
    }

    /// Ends the read with `parse_error`. Returns how much of it was consumed.
    fn abort(*_, input: []const u8, parse_error: ParseError): usize {
        _.error_val = parse_error;
        return _.endRead(input);
    }

    @inline
    fn endRead(*_, input: []const u8): usize {
        _.texts.save(input);
        _.delivered -= @as(i64, @intCast(_.consumed));
        const result = _.consumed;
        _.consumed = 0;
        return result;
    }

    fn parseError(): ParseError? { return _.error_val; }
    fn pause(*_) { if (_.error_val == null) _.error_val = ParseError.Paused; }
    fn resumeParsing(*_) {
        if (pe := _.error_val) {
            if (pe == ParseError.Paused || pe == ParseError.PausedAfterHead) _.error_val = null;
        }
    }

    /// The connection has ended.
    fn finish(*_): Eof {
        if (_.error_val != null) return Eof.Ignored;
        switch (_.state) {
            .start, .closed => return Eof.Ignored,
            .body_until_eof => { _.state = State{ closed: {} }; return Eof.CompletesMessage; },
            else => return Eof.CutsMessageShort,
        }
    }

    fn messageKind(): MessageKind { return _.kind; }
    fn method(): u8 { return _.method_val; }
    fn version(): HttpVersion { return HttpVersion{ major: _.major_version, minor: _.minor_version }; }
    fn statusCode(): u16 { return _.status_code_val; }
    fn startLineText(input: []const u8): []const u8 {
        if (_.flags.contains(Flags.MALFORMED_STATUS_TEXT)) return "";
        return _.texts.first(input);
    }
    fn clearUrl(*_) { if (_.isRequest()) _.texts.clearFirst(); }
    @inline fn fieldCount(): usize { return _.texts.fieldCount(); }
    @inline fn fieldAt(input: []const u8, idx: usize): FieldEntry { return _.texts.fieldAt(input, idx); }
    fn clearFields(*_) { _.texts.clearFields(); _.forgetFieldLimit(); }
    fn forgetFieldLimit(*_) { _.fields_left = if (!_.isRequest()) std.math.maxInt(u64) else null; }
    fn setMaxFields(*_, max_fields: u64) { _.fields_left = max_fields; }
    fn isUpgrade(): bool { return _.flags.contains(Flags.SWITCHES_PROTOCOL); }
    fn shouldKeepAlive(): bool { return _.isPersistent() && _.canBeFollowed(); }
    @inline fn isPersistent(): bool {
        return !_.flags.contains(Flags.CONNECTION_CLOSE) && (_.isHttp11() || _.flags.contains(Flags.CONNECTION_KEEP_ALIVE));
    }
    fn isHttp11(): bool { return _.major_version > 0 && _.minor_version > 0; }
    fn skipBody(*_) { _.flags.add(Flags.SKIP_BODY); }
    fn switchProtocol(*_) { _.flags.add(Flags.SKIP_BODY | Flags.SWITCHES_PROTOCOL); }

    /// RFC 9110 §8.6 and RFC 9112 §6.1
    @inline fn canBeFollowed(): bool {
        const has_codings = _.flags.contains(Flags.TRANSFER_ENCODING);
        if (_.endsWithConnection()) return false;
        const sc = _.status_code_val;
        if (sc == 101) return false;
        if (sc >= 100 && sc <= 199) return true;
        if (sc == 204) return !has_codings && _.remaining == 0;
        return !has_codings || _.isHttp11();
    }

    fn skipNewlines(*_, input: []const u8): u8 ! Stop {
        let cursor = Cursor.init(input, _.consumed);
        let ok = true;
        let out: u8 = 0;
        let err_stop: Stop = error.Short;
        out = cursor.skipNewlines() catch |e| {
            ok = false;
            err_stop = e;
            0
        };
        _.consumed = cursor.pos;
        if (!ok) return err_stop;
        return out;
    }

    @inline
    fn beginMessage(*_): Event {
        _.section_room = _.max_section_len;
        _.forgetFieldLimit();
        if (_.kind == MessageKind.Request) {
            _.state = State{ start_line: StartLinePart.MethodStart };
        } else {
            _.state = State{ start_line: StartLinePart.BeforeProtocol };
        }
        return Event{ message_begin: {} };
    }

    @inline
    fn completeHead(*_): Event {
        const switches_protocol = if (_.flags.contains(Flags.UPGRADE | Flags.CONNECTION_UPGRADE))
            (_.isRequest() || _.status_code_val == 101)
        else
            (_.method_val == method_mod.CONNECT);
        _.flags.set(Flags.SWITCHES_PROTOCOL, switches_protocol);
        _.state = State{ after_head: {} };
        return _.deliver(Event{ head_complete: {} });
    }

    /// RFC 9112 §6.3
    @inline
    fn beginBody(*_): State ! Stop {
        const is_persistent = _.isPersistent() || _.allowsMask(Lenient.KEEP_ALIVE);
        _.flags.set(Flags.IS_LAST, !(is_persistent && _.canBeFollowed()));

        const is_chunked = _.flags.contains(Flags.CHUNKED);
        const has_length = is_chunked || _.remaining > 0;
        if (_.isBodiless() || (_.isUpgrade() && (_.method_val == method_mod.CONNECT || !has_length))) {
            return State{ message_done: {} };
        }
        if (!_.isRequest()) {
            _.texts.clearFirst();
        }
        if (is_chunked) {
            return State{ chunks: ChunkPart.SizeStart };
        }
        if (!_.endsWithConnection()) {
            if (has_length) return State{ sized_body: {} };
            return State{ message_done: {} };
        }
        if (_.isRequest() && !_.allowsMask(Lenient.CHUNKED_LENGTH)) {
            _.tolerateMask(Lenient.TRANSFER_ENCODING, ParseError.RequestNotChunked)?;
        }
        _.remaining = std.math.maxInt(u64);
        return State{ body_until_eof: {} };
    }

    fn isBodiless(): bool {
        if (_.flags.contains(Flags.SKIP_BODY)) return true;
        const sc = _.status_code_val;
        return (sc >= 100 && sc <= 199) || sc == 204 || sc == 304;
    }

    fn endsWithConnection(): bool {
        if (_.isBodiless() || _.flags.contains(Flags.CHUNKED)) return false;
        return _.flags.contains(Flags.TRANSFER_ENCODING) ||
            !(_.isRequest() || _.flags.contains(Flags.CONTENT_LENGTH));
    }

    @inline
    fn takeBody(*_, input: []const u8): Event ! Stop {
        const start = _.consumed;
        if (start >= input.len) return error.Short;
        const avail: u64 = @as(u64, input.len - start);
        const len_u64 = if (_.remaining < avail) _.remaining else avail;
        const len_usize: usize = @intCast(len_u64);
        _.consumed += len_usize;
        _.remaining -= len_u64;
        const event = _.deliver(Event{ body: ByteRange{ start: start, end: _.consumed } });
        if (_.remaining > 0) {
            * = _.endRead(input);
            return Event{ done_in_body: start };
        }
        if (_.flags.contains(Flags.CHUNKED)) {
            _.state = State{ chunks: ChunkPart.DataCr };
        } else {
            _.state = State{ message_done: {} };
        }
        return event;
    }

    @inline
    fn endMessage(*_): State ! Stop {
        const switches_protocol = _.isUpgrade() || _.status_code_val == 101;
        const next_state = if (_.flags.contains(Flags.IS_LAST))
            State{ closed: {} }
        else
            State{ start: {} };
        _.flags.bits &= Flags.SWITCHES_PROTOCOL;
        _.remaining = 0;
        _.texts.clear();
        if (switches_protocol) {
            _.resumeParsing();
            _.state = next_state;
            // The rest of the input is not HTTP.
            return error.Short;
        }
        return next_state;
    }

    @inline
    fn skipAfterClose(*_, input: []const u8): Event ! Stop {
        if (_.allowsMask(Lenient.DATA_AFTER_CLOSE)) {
            _.consumed = input.len;
        }
        * = _.skipNewlines(input)?;
        _.consumed += 1;
        return _.fail(ParseError.DataAfterClose);
    }

    // --- Internal helpers shared with start_line / fields / chunks sub-parsers ---

    @inline fn newCursor(input: []const u8): Cursor { return Cursor.init(input, _.consumed); }
    @inline fn isRequest(): bool { return _.kind == MessageKind.Request; }
    @inline fn allowsMask(mask: u32): bool { return _.lenient.contains(mask); }
    @inline fn hasFlagMask(mask: u16): bool { return _.flags.contains(mask); }
    @inline fn addFlagMask(*_, mask: u16) { _.flags.add(mask); }
    @inline fn removeFlagMask(*_, mask: u16) { _.flags.remove(mask); }
    @inline fn setWordFlagMask(*_, mask: u16) { _.flag_of_word = Flags{ bits: mask }; }
    @inline fn clearWordFlag(*_) { _.flag_of_word = Flags.empty(); }
    @inline fn removeWordFlagMask(*_, mask: u16) { _.flag_of_word.remove(mask); }
    @inline fn applyWordFlag(*_) { _.flags.bits |= _.flag_of_word.bits; _.flag_of_word = Flags.empty(); }
    @inline fn setChunkState(*_, part: ChunkPart) { _.state = State{ chunks: part }; }
    @inline fn setFieldsState(*_, part: FieldPart) { _.state = State{ fields: part }; }
    @inline fn setAfterFieldsFullState(*_) { _.state = State{ after_fields_full: {} }; }
    @inline fn setStartLineState(*_, part: StartLinePart) { _.state = State{ start_line: part }; }
    @inline fn pushEmptyText(*_): bool { return _.texts.push(ByteRange{}); }
    @inline fn fail(*_, parse_error: ParseError): Stop { _.pending_error = parse_error; return error.Failed; }
    @inline fn failAfter(*_, cursor: *Cursor, parse_error: ParseError): Stop { cursor.bump(); return _.fail(parse_error); }

    /// Matches the rest of `word` exactly.
    fn matchWordExact(*_, cursor: *Cursor): bool ! Stop {
        while (_.word.len > 0) {
            if (cursor.peek()? != _.word[0]) return false;
            cursor.bump();
            _.word = _.word[1..];
        }
        return true;
    }

    /// Matches the rest of `word` with ASCII lowercasing applied to input.
    fn matchWordLower(*_, cursor: *Cursor): bool ! Stop {
        while (_.word.len > 0) {
            let b = cursor.peek()?;
            if (b >= 'A' && b <= 'Z') b |= 0x20;
            if (b != _.word[0]) return false;
            cursor.bump();
            _.word = _.word[1..];
        }
        return true;
    }

    /// For the LF after a CR.
    @inline fn expectLf(*_, cursor: *Cursor, optional_with: u32, parse_error: ParseError): void ! Stop {
        if (cursor.peek()? == '\n') { cursor.bump(); return; }
        return _.tolerateMask(optional_with, parse_error);
    }

    @inline fn skipLoneLf(*_, cursor: *Cursor, parse_error: ParseError): void ! Stop {
        cursor.bump();
        return _.tolerateMask(Lenient.OPTIONAL_CR_BEFORE_LF, parse_error);
    }

    @inline fn tolerateMask(*_, mask: u32, parse_error: ParseError): void ! Stop {
        if (_.allowsMask(mask)) return;
        return _.fail(parse_error);
    }

    /// Whether the section has room for what is marked.
    @inline fn hasRoom(cursor: *Cursor): bool { return cursor.markedLen() < _.section_room; }

    /// Counts what is marked as a part of the section, then skips the `skipped` bytes that end it.
    @inline fn takeMarked(*_, cursor: *Cursor, skipped: usize): ByteRange ! Stop {
        const room_ok = _.hasRoom(cursor);
        const marked = cursor.marked();
        cursor.pos += skipped;
        if (!room_ok) return _.fail(ParseError.SectionTooLong);
        _.section_room -= @as(u64, marked.len());
        return marked;
    }
}

@inline fn sliceRange(source: []const u8, range: ByteRange): []const u8 {
    if (range.start > range.end || range.end > source.len) return "";
    return source[range.start..range.end];
}

@inline fn isNewline(byte: u8): bool { return byte == '\r' || byte == '\n'; }
@inline fn isBlank(byte: u8): bool { return byte == ' ' || byte == '\t'; }
