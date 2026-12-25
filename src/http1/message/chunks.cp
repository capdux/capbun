// Source: bun-v1.5.0 src/http1/message/chunks.rs | Eco: standalone

import byte_sets from "../byte_sets.cp";
import err_mod from "./error.cp";

const CONTENT = byte_sets.CONTENT;
const QUOTED_TEXT = byte_sets.QUOTED_TEXT;
const TOKEN = byte_sets.TOKEN;
const ParseError = err_mod.ParseError;

/// For the names and values of one chunk together.
pub const MAX_EXTENSIONS_LEN: u64 = 16 * 1024;

const LENIENT_OPTIONAL_LF_AFTER_CR: u32 = 1 << 6;
const LENIENT_OPTIONAL_CRLF_AFTER_CHUNK: u32 = 1 << 7;
const LENIENT_OPTIONAL_CR_BEFORE_LF: u32 = 1 << 8;
const LENIENT_SPACES_AFTER_CHUNK_SIZE: u32 = 1 << 9;

/// Why a chunk parsing step stopped.
pub err Stop {
    Short,
    Failed,
    FieldLimitNeeded,
    FieldsFull,
}

/// What the next byte belongs to.
pub enum ChunkPart: u8 {
    DataCr,
    DataLf,
    SizeStart,
    Size,
    AfterSize,
    ExtensionStart,
    ExtensionName,
    ExtensionValue,
    QuotedValue,
    EscapedByte,
    AfterQuotedValue,
    SizeLf,
}

/// The end of the last chunk and the size line of the next.
pub fn parseChunkHead(parser: auto, input: []const u8, initial_part: ChunkPart): void ! Stop {
    let part = initial_part;
    let cursor = parser.newCursor(input);
    let step_ok = true;
    let step_err: Stop = error.Short;
    parseChunkParts(parser, &cursor, &part) catch |e| { step_ok = false; step_err = e; };
    if (!step_ok && step_err == error.Short) {
        if (part == .ExtensionName || part == .ExtensionValue || part == .QuotedValue || part == .EscapedByte) {
            countMarked(parser, &cursor, 0) catch |e2| { step_err = e2; };
        }
    }

    parser.consumed = cursor.pos;
    parser.setChunkState(part);
    if (!step_ok) return step_err;
}

fn parseChunkParts(parser: auto, cursor: auto, part: *ChunkPart): void ! Stop {
    while (true) {
        switch (part.*) {
            .DataCr => {
                const byte = cursor.peek()?;
                if (byte == '\r') {
                    cursor.bump();
                    part.* = .DataLf;
                } else if (byte == '\n') {
                    parser.skipLoneLf(cursor, ParseError.NoCrAfterChunkData)?;
                    part.* = .SizeStart;
                } else {
                    part.* = .DataLf;
                }
            },
            .DataLf => {
                parser.expectLf(cursor, LENIENT_OPTIONAL_CRLF_AFTER_CHUNK, ParseError.NoLfAfterChunkData)?;
                part.* = .SizeStart;
            },
            .SizeStart => {
                const byte = cursor.peek()?;
                const opt_digit = hexDigit(byte);
                if (digit := opt_digit) {
                    cursor.bump();
                    parser.remaining = digit;
                    parser.extensions_len = 0;
                    part.* = .Size;
                } else {
                    return parser.fail(ParseError.ChunkSizeByte);
                }
            },
            .Size => {
                while (true) {
                    const byte = cursor.peek()?;
                    const opt_digit = hexDigit(byte);
                    if (digit := opt_digit) {
                        cursor.bump();
                        if (parser.remaining > (std.math.maxInt(u64) >> 4)) {
                            return parser.fail(ParseError.ChunkSizeOverflow);
                        }
                        parser.remaining = (parser.remaining << 4) | digit;
                    } else {
                        break;
                    }
                }
                part.* = .AfterSize;
            },
            .AfterSize => {
                const byte = cursor.peek()?;
                if (byte == '\r') {
                    cursor.bump();
                    part.* = .SizeLf;
                } else if (byte == '\n') {
                    // Stands for the CR per llhttp behavior.
                    parser.skipLoneLf(cursor, ParseError.NoCrAfterChunkSize)?;
                    part.* = .SizeLf;
                } else if (byte == ';') {
                    cursor.bump();
                    part.* = .ExtensionStart;
                } else if (byte == ' ' || byte == '\t') {
                    cursor.bump();
                    parser.tolerateMask(LENIENT_SPACES_AFTER_CHUNK_SIZE, ParseError.ChunkSizeByte)?;
                    part.* = .AfterSize;
                } else {
                    return parser.fail(ParseError.ChunkSizeByte);
                }
            },
            .ExtensionStart => {
                const byte = cursor.peek()?;
                if (byte == '\r' || byte == ' ') {
                    return parser.failAfter(cursor, ParseError.ExtensionStartByte);
                }
                cursor.setMark();
                part.* = .ExtensionName;
            },
            .ExtensionName => {
                const byte = cursor.skip(TOKEN)?;
                if (byte == '=') {
                    countMarked(parser, cursor, 1)?;
                    cursor.setMark();
                    part.* = .ExtensionValue;
                } else {
                    part.* = endExtension(parser, cursor, byte, ParseError.NoCrAfterExtensionName, ParseError.ExtensionNameByte)?;
                }
            },
            .ExtensionValue => {
                const byte = cursor.skip(TOKEN)?;
                if (byte == '"') {
                    cursor.bump();
                    part.* = .QuotedValue;
                } else {
                    part.* = endExtension(parser, cursor, byte, ParseError.NoCrAfterExtensionValue, ParseError.ExtensionValueByte)?;
                }
            },
            .QuotedValue => {
                const byte = cursor.skip(QUOTED_TEXT)?;
                if (byte == '"') {
                    cursor.bump();
                    countMarked(parser, cursor, 0)?;
                    part.* = .AfterQuotedValue;
                } else if (byte == '\\') {
                    cursor.bump();
                    part.* = .EscapedByte;
                } else {
                    countMarked(parser, cursor, 1)?;
                    return parser.fail(ParseError.QuotedExtensionByte);
                }
            },
            .EscapedByte => {
                const byte = cursor.peek()?;
                if (!CONTENT.contains(byte)) {
                    countMarked(parser, cursor, 1)?;
                    return parser.fail(ParseError.EscapedExtensionByte);
                }
                cursor.bump();
                part.* = .QuotedValue;
            },
            .AfterQuotedValue => {
                const byte = cursor.peek()?;
                if (byte == ';') {
                    cursor.bump();
                    part.* = .ExtensionStart;
                } else if (byte == '\r') {
                    cursor.bump();
                    part.* = .SizeLf;
                } else if (byte == '\n') {
                    parser.tolerateMask(LENIENT_OPTIONAL_CR_BEFORE_LF, ParseError.NoCrAfterExtensionValue)?;
                    part.* = .SizeLf;
                } else {
                    return parser.fail(ParseError.AfterQuotedExtension);
                }
            },
            .SizeLf => {
                return parser.expectLf(cursor, LENIENT_OPTIONAL_LF_AFTER_CR, ParseError.NoLfAfterChunkSize);
            },
        }
    }
}

/// `byte` follows a name or an unquoted value.
@inline
fn endExtension(parser: auto, cursor: auto, byte: u8, no_cr: ParseError, invalid_byte: ParseError): ChunkPart ! Stop {
    if (byte == '\n') {
        countMarked(parser, cursor, 0)?;
        parser.tolerateMask(LENIENT_OPTIONAL_CR_BEFORE_LF, no_cr)?;
        return ChunkPart.SizeLf;
    }
    countMarked(parser, cursor, 1)?;
    if (byte == ';') return ChunkPart.ExtensionStart;
    if (byte == '\r') return ChunkPart.SizeLf;
    return parser.fail(invalid_byte);
}

/// Counts what is marked as a part of the extensions, then skips the `skipped` bytes that end it.
@inline
fn countMarked(parser: auto, cursor: auto, skipped: usize): void ! Stop {
    parser.extensions_len += cursor.markedLen();
    cursor.pos += skipped;
    if (parser.extensions_len > MAX_EXTENSIONS_LEN) {
        return parser.fail(ParseError.ExtensionsTooLong);
    }
}

@inline
fn hexDigit(byte: u8): u64? {
    if (byte >= '0' && byte <= '9') return @as(u64, byte - '0');
    if (byte >= 'a' && byte <= 'f') return @as(u64, byte - 'a' + 10);
    if (byte >= 'A' && byte <= 'F') return @as(u64, byte - 'A' + 10);
    return null;
}
