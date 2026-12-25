// Source: bun-v1.5.0 src/http1/message/fields.rs | Eco: standalone

import byte_sets from "../byte_sets.cp";
import err_mod from "./error.cp";

const LIST_ELEMENT = byte_sets.LIST_ELEMENT;
const TOKEN = byte_sets.TOKEN;
const ParseError = err_mod.ParseError;

const LENIENT_HEADERS: u32 = 1 << 0;
const LENIENT_CHUNKED_LENGTH: u32 = 1 << 1;
const LENIENT_TRANSFER_ENCODING: u32 = 1 << 3;
const LENIENT_OPTIONAL_LF_AFTER_CR: u32 = 1 << 6;
const LENIENT_OPTIONAL_CR_BEFORE_LF: u32 = 1 << 8;

const FLAG_CONNECTION_KEEP_ALIVE: u16 = 1 << 0;
const FLAG_CONNECTION_CLOSE: u16 = 1 << 1;
const FLAG_CONNECTION_UPGRADE: u16 = 1 << 2;
const FLAG_UPGRADE: u16 = 1 << 3;
const FLAG_CONTENT_LENGTH: u16 = 1 << 4;
const FLAG_TRANSFER_ENCODING: u16 = 1 << 5;
const FLAG_CHUNKED: u16 = 1 << 6;

/// Why a field parsing step stopped.
pub err Stop {
    Short,
    Failed,
    FieldLimitNeeded,
    FieldsFull,
}

/// What the next byte belongs to.
pub enum FieldPart: u8 {
    SectionStart,
    LineStart,
    Name,
    SpacesInName,
    BeforeValue,
    EmptyValueLf,
    AfterEmptyValue,
    ValueStart,
    Length,
    AfterLength,
    ElementStart,
    Word,
    AfterWord,
    OtherElement,
    Value,
    ValueLf,
    AfterValue,
    SectionLf,
}

/// How to read the value, or the next line of it.
pub enum Field: u8 {
    Other,
    Connection,
    ContentLength,
    TransferEncoding,
    Upgrade,

    @inline
    static fn named(field_name: []const u8): Field {
        if (isWord(field_name, "connection") || isWord(field_name, "proxy-connection")) {
            return Field.Connection;
        }
        if (isWord(field_name, "content-length")) return Field.ContentLength;
        if (isWord(field_name, "transfer-encoding")) return Field.TransferEncoding;
        if (isWord(field_name, "upgrade")) return Field.Upgrade;
        return Field.Other;
    }
}

/// ASCII case-insensitive equality against a lowercase-and-hyphen literal.
@inline
fn isWord(bytes: []const u8, word: []const u8): bool {
    if (bytes.len != word.len) return false;
    let diff: u8 = 0;
    let i: usize = 0;
    while (i < word.len) : (i += 1) {
        const expected = word[i];
        const mask: u8 = if (expected == '-') 0 else 0x20;
        diff |= (bytes[i] | mask) ^ expected;
    }
    return diff == 0;
}

@inline
fn isBlank(byte: u8): bool {
    return byte == ' ' || byte == '\t';
}

@inline
fn isNewline(byte: u8): bool {
    return byte == '\r' || byte == '\n';
}

@inline
fn toAsciiLower(byte: u8): u8 {
    if (byte >= 'A' && byte <= 'Z') return byte | 0x20;
    return byte;
}

pub fn parseFields(parser: auto, input: []const u8, initial_part: FieldPart): void ! Stop {
    let part = initial_part;
    let cursor = parser.newCursor(input);
    let step_ok = true;
    let step_err: Stop = error.Short;

    parseFieldParts(parser, &cursor, &part) catch |e| {
        step_ok = false;
        step_err = e;
    };

    if (!step_ok && step_err == error.Short) {
        if (part == .Name || part == .SpacesInName) {
            keepName(parser, &cursor, 0) catch |e2| {
                step_err = e2;
            };
        } else if (part == .Length ||
            part == .AfterLength ||
            part == .ElementStart ||
            part == .Word ||
            part == .AfterWord ||
            part == .OtherElement ||
            part == .Value)
        {
            keepValue(parser, &cursor, 0) catch |e2| {
                step_err = e2;
            };
        }
    }

    parser.consumed = cursor.pos;
    if (!step_ok && step_err == error.FieldsFull) {
        parser.setAfterFieldsFullState();
    } else {
        parser.setFieldsState(part);
    }
    if (!step_ok) return step_err;
}

fn parseFieldParts(parser: auto, cursor: auto, part: *FieldPart): void ! Stop {
    while (true) {
        switch (part.*) {
            .SectionStart => {
                if (cursor.peek()? == ' ') {
                    cursor.bump();
                    parser.tolerateMask(LENIENT_HEADERS, ParseError.SpaceAfterStartLine)?;
                }
                part.* = .LineStart;
            },
            .LineStart => {
                const byte = cursor.peek()?;
                if (byte == '\r') {
                    cursor.bump();
                    part.* = .SectionLf;
                } else if (byte == '\n') {
                    return parser.skipLoneLf(cursor, ParseError.WhitespaceInName);
                } else if (byte == ':') {
                    return parser.fail(ParseError.NameByte);
                } else {
                    cursor.setMark();
                    part.* = .Name;
                }
            },
            .Name => {
                const byte = cursor.skip(TOKEN)?;
                if (byte == ':') {
                    parser.field = fieldNamedSoFar(parser, cursor);
                    keepName(parser, cursor, 1)?;
                    checkName(parser)?;
                    part.* = .BeforeValue;
                } else if (byte == ' ') {
                    parser.field = fieldNamedSoFar(parser, cursor);
                    if (parser.field == Field.Other) {
                        return parser.fail(ParseError.NameByte);
                    }
                    if (!parser.allowsMask(LENIENT_HEADERS)) {
                        keepName(parser, cursor, 1)?;
                        return parser.fail(ParseError.WhitespaceInName);
                    }
                    part.* = .SpacesInName;
                } else {
                    return parser.fail(ParseError.NameByte);
                }
            },
            .SpacesInName => {
                const byte = cursor.skipSpaces()?;
                if (byte == ':') {
                    keepName(parser, cursor, 1)?;
                    checkName(parser)?;
                    part.* = .BeforeValue;
                } else {
                    part.* = .Name;
                }
            },
            .BeforeValue => {
                const byte = cursor.skipBlanks()?;
                if (byte == '\r') {
                    cursor.bump();
                    part.* = .EmptyValueLf;
                } else if (byte == '\n') {
                    parser.skipLoneLf(cursor, ParseError.ValueByte)?;
                    part.* = .AfterEmptyValue;
                } else {
                    part.* = .ValueStart;
                }
            },
            .EmptyValueLf => {
                parser.expectLf(cursor, LENIENT_HEADERS, ParseError.NoLfAfterCr)?;
                part.* = .AfterEmptyValue;
            },
            .AfterEmptyValue => {
                if (isBlank(cursor.peek()?)) {
                    cursor.bump();
                    parser.tolerateMask(LENIENT_HEADERS, ParseError.ValueByte)?;
                    part.* = .BeforeValue;
                } else {
                    if (parser.field == Field.ContentLength) {
                        return parser.fail(ParseError.EmptyContentLength);
                    }
                    if (parser.field == Field.TransferEncoding) {
                        return parser.fail(ParseError.EmptyTransferEncoding);
                    }
                    * = parser.pushEmptyText();
                    part.* = .LineStart;
                }
            },
            .ValueStart => {
                cursor.setMark();
                switch (parser.field) {
                    .Other => {
                        part.* = .Value;
                    },
                    .Connection => {
                        parser.lists_codings = false;
                        part.* = .ElementStart;
                    },
                    .ContentLength => {
                        if (parser.hasFlagMask(FLAG_CONTENT_LENGTH)) {
                            return parser.fail(ParseError.DuplicateContentLength);
                        }
                        part.* = .Length;
                    },
                    .TransferEncoding => {
                        if (parser.hasFlagMask(FLAG_CHUNKED)) {
                            checkCodingAfterChunked(parser, cursor)?;
                        }
                        parser.addFlagMask(FLAG_TRANSFER_ENCODING);
                        parser.removeFlagMask(FLAG_CHUNKED);
                        parser.field = Field.Other;
                        parser.lists_codings = true;
                        part.* = .ElementStart;
                    },
                    .Upgrade => {
                        parser.addFlagMask(FLAG_UPGRADE);
                        part.* = .Value;
                    },
                }
            },
            .Length => {
                while (true) {
                    const byte = cursor.peek()?;
                    if (byte < '0' || byte > '9') {
                        part.* = .AfterLength;
                        break;
                    }
                    cursor.bump();
                    const digit: u64 = @as(u64, byte - '0');
                    const max_mul: u64 = std.math.maxInt(u64) / 10;
                    if (parser.remaining > max_mul) {
                        return failInValue(parser, cursor, 0, ParseError.ContentLengthOverflow);
                    }
                    const scaled = parser.remaining * 10;
                    if (scaled > std.math.maxInt(u64) - digit) {
                        return failInValue(parser, cursor, 0, ParseError.ContentLengthOverflow);
                    }
                    parser.remaining = scaled + digit;
                }
            },
            .AfterLength => {
                if (!isNewline(cursor.skipBlanks()?)) {
                    return failInValue(parser, cursor, 0, ParseError.ContentLengthByte);
                }
                parser.addFlagMask(FLAG_CONTENT_LENGTH);
                part.* = .Value;
            },
            .ElementStart => {
                const initial = toAsciiLower(cursor.skipBlanks()?);
                if (!parser.lists_codings && initial == 'k') {
                    beginWord(parser, cursor, "keep-alive", FLAG_CONNECTION_KEEP_ALIVE);
                    part.* = .Word;
                } else if (!parser.lists_codings && initial == 'c') {
                    beginWord(parser, cursor, "close", FLAG_CONNECTION_CLOSE);
                    part.* = .Word;
                } else if (!parser.lists_codings && initial == 'u') {
                    beginWord(parser, cursor, "upgrade", FLAG_CONNECTION_UPGRADE);
                    part.* = .Word;
                } else if (parser.lists_codings && initial == 'c') {
                    beginWord(parser, cursor, "chunked", FLAG_CHUNKED);
                    part.* = .Word;
                } else {
                    part.* = .OtherElement;
                }
            },
            .Word => {
                if (parser.matchWordLower(cursor)?) {
                    parser.field = Field.Other;
                    part.* = .AfterWord;
                } else {
                    parser.clearWordFlag();
                    part.* = .OtherElement;
                }
            },
            .AfterWord => {
                const byte = cursor.skipBlanks()?;
                if (byte == '\r' || byte == '\n') {
                    part.* = .Value;
                } else if (byte == ',') {
                    if (parser.lists_codings) {
                        checkCodingAfterChunked(parser, cursor)?;
                        parser.clearWordFlag();
                    } else {
                        applyWord(parser);
                        parser.field = Field.Connection;
                    }
                    cursor.bump();
                    part.* = .ElementStart;
                } else {
                    parser.clearWordFlag();
                    part.* = .OtherElement;
                }
            },
            .OtherElement => {
                if (cursor.skip(LIST_ELEMENT)? == ',') {
                    cursor.bump();
                    part.* = .ElementStart;
                } else {
                    part.* = .Value;
                }
            },
            .Value => {
                const byte = cursor.skip(parser.value_bytes)?;
                if (byte == '\r') {
                    keepValue(parser, cursor, 1)?;
                    part.* = .ValueLf;
                } else if (byte == '\n') {
                    keepValue(parser, cursor, 0)?;
                    parser.tolerateMask(LENIENT_OPTIONAL_CR_BEFORE_LF, ParseError.NoCrAfterValue)?;
                    part.* = .ValueLf;
                } else {
                    return failInValue(parser, cursor, 0, ParseError.ValueByte);
                }
            },
            .ValueLf => {
                if (cursor.peek()? != '\n') {
                    return parser.fail(ParseError.NoLfAfterValue);
                }
                cursor.bump();
                part.* = .AfterValue;
            },
            .AfterValue => {
                if (isBlank(cursor.peek()?)) {
                    parser.tolerateMask(LENIENT_HEADERS, ParseError.FoldedValue)?;
                    parser.removeWordFlagMask(FLAG_CHUNKED);
                    parser.texts.save(cursor.input);
                    part.* = .ValueStart;
                } else {
                    applyWord(parser);
                    part.* = .LineStart;
                }
            },
            .SectionLf => {
                return parser.expectLf(
                    cursor,
                    LENIENT_OPTIONAL_LF_AFTER_CR,
                    ParseError.NoLfAfterFields,
                );
            },
        }
    }
}

/// Adds what is marked to the name, then skips the `skipped` bytes that end it.
@inline
fn keepName(parser: auto, cursor: auto, skipped: usize): void ! Stop {
    if (parser.texts.lastIsName()) {
        const marked = parser.takeMarked(cursor, skipped)?;
        parser.texts.extend(cursor.input, marked);
        return;
    }
    if (parser.hasRoom(cursor)) {
        if (fields_left := parser.fields_left) {
            if (fields_left == 0) {
                cursor.pos += skipped;
                return parser.fail(ParseError.SectionTooLong);
            }
            if (!parser.texts.push(cursor.marked())) {
                cursor.pos = cursor.mark;
                return error.FieldsFull;
            }
            parser.fields_left = fields_left - 1;
        } else {
            parser.fields_left = std.math.maxInt(u64);
            cursor.pos = cursor.mark;
            return error.FieldLimitNeeded;
        }
    }
    * = parser.takeMarked(cursor, skipped)?;
}

/// Adds what is marked to the value, then skips the `skipped` bytes that end it.
@inline
fn keepValue(parser: auto, cursor: auto, skipped: usize): void ! Stop {
    const marked = parser.takeMarked(cursor, skipped)?;
    if (parser.texts.lastIsName()) {
        * = parser.texts.push(marked);
    } else {
        parser.texts.extend(cursor.input, marked);
    }
}

@inline
fn fieldNamedSoFar(parser: auto, cursor: auto): Field {
    if (parser.texts.lastIsName()) {
        return fieldNamedInTwoParts(parser, cursor);
    }
    return Field.named(cursor.markedBytes());
}

/// Zero-allocation two-part field name classification (longest known header is 17 bytes).
fn fieldNamedInTwoParts(parser: auto, cursor: auto): Field {
    const first = parser.texts.last(cursor.input);
    const second = cursor.markedBytes();
    const total = first.len + second.len;
    if (total > 17) return Field.Other;
    let buf: [20]u8 = undefined;
    @memcpy(buf[0..first.len], first);
    @memcpy(buf[first.len..total], second);
    return Field.named(buf[0..total]);
}

@inline
fn checkName(parser: auto): void ! Stop {
    if (parser.field == Field.ContentLength) {
        if (parser.hasFlagMask(FLAG_TRANSFER_ENCODING)) {
            parser.tolerateMask(LENIENT_CHUNKED_LENGTH, ParseError.ContentLengthAfterTransferEncoding)?;
        }
    } else if (parser.field == Field.TransferEncoding) {
        if (parser.hasFlagMask(FLAG_CONTENT_LENGTH)) {
            parser.tolerateMask(LENIENT_CHUNKED_LENGTH, ParseError.TransferEncodingAfterContentLength)?;
        }
    }
}

@inline
fn beginWord(parser: auto, cursor: auto, word: []const u8, flag_mask: u16) {
    parser.setWordFlagMask(flag_mask);
    const rest = cursor.rest();
    if (rest.len >= word.len && isWord(rest[0..word.len], word)) {
        cursor.pos += word.len;
        parser.word = "";
    } else {
        parser.word = word;
    }
}

@inline
fn applyWord(parser: auto) {
    parser.applyWordFlag();
}

/// RFC 9112 §6.1
@inline
fn checkCodingAfterChunked(parser: auto, cursor: auto): void ! Stop {
    if (parser.isRequest() && !parser.allowsMask(LENIENT_TRANSFER_ENCODING)) {
        return failInValue(parser, cursor, 1, ParseError.CodingAfterChunked);
    }
}

/// A value that is too long is reported as that.
@inline
fn failInValue(parser: auto, cursor: auto, skipped: usize, err_val: ParseError): void ! Stop {
    * = parser.takeMarked(cursor, skipped)?;
    return parser.fail(err_val);
}
