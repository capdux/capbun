// Source: bun-v1.5.0 src/http1/message/start_line.rs | Eco: standalone

import byte_sets from "../byte_sets.cp";
import err_mod from "./error.cp";
import method_mod from "./method.cp";

const AUTHORITY = byte_sets.AUTHORITY;
const CONTENT = byte_sets.CONTENT;
const LINE = byte_sets.LINE;
const TOKEN = byte_sets.TOKEN;
const VISIBLE = byte_sets.VISIBLE;
const ParseError = err_mod.ParseError;

const LENIENT_HEADERS: u32 = 1 << 0;
const LENIENT_VERSION: u32 = 1 << 4;
const LENIENT_OPTIONAL_LF_AFTER_CR: u32 = 1 << 6;
const LENIENT_OPTIONAL_CR_BEFORE_LF: u32 = 1 << 8;

const FLAG_MALFORMED_STATUS_TEXT: u16 = 1 << 11;

/// Why a start-line parsing step stopped.
pub err Stop {
    Short,
    Failed,
    FieldLimitNeeded,
    FieldsFull,
}

/// What the next byte belongs to.
pub enum StartLinePart: u8 {
    MethodStart,
    Method,
    BeforeUrl,
    Scheme,
    FirstSlash,
    SecondSlash,
    Authority,
    AfterAt,
    PathAndQuery,
    UrlLf,
    AfterUrlLine,
    AfterUrl,
    BeforeProtocol,
    Protocol,
    VersionSlash,
    MajorVersion,
    VersionDot,
    MinorVersion,
    AfterVersion,
    Http2Preface,
    RequestLineCr,
    RequestLineLf,
    StatusCodeHundreds,
    StatusCodeTens,
    StatusCodeOnes,
    AfterStatusCode,
    StatusText,
    StatusLineLf,
}

pub fn parseStartLine(parser: auto, input: []const u8, initial_part: StartLinePart): void ! Stop {
    let part = initial_part;
    let cursor = parser.newCursor(input);
    let step_ok = true;
    let step_err: Stop = error.Short;

    parseStartLineParts(parser, &cursor, &part) catch |e| { step_ok = false; step_err = e; };
    if (!step_ok && step_err == error.Short) {
        if (part == .Scheme || part == .FirstSlash || part == .SecondSlash ||
            part == .Authority || part == .AfterAt || part == .PathAndQuery || part == .StatusText)
        {
            keepText(parser, &cursor, 0) catch |e2| { step_err = e2; };
        }
    }

    parser.consumed = cursor.pos;
    parser.setStartLineState(part);
    if (!step_ok) return step_err;
}

fn parseStartLineParts(parser: auto, cursor: auto, part: *StartLinePart): void ! Stop {
    while (true) {
        switch (part.*) {
            .MethodStart => {
                const rest = cursor.rest();
                const name_len = TOKEN.prefixLen(rest);
                const name = rest[0..name_len];
                const after = rest[name_len..];
                const opt_method = method_mod.parseMethod(name);
                if (after.len > 0 && after[0] == ' ') {
                    if (m := opt_method) {
                        parser.method_val = m;
                        cursor.pos += name.len;
                        part.* = .BeforeUrl;
                    } else {
                        parser.word = "";
                        part.* = .Method;
                    }
                } else {
                    parser.word = "";
                    part.* = .Method;
                }
            },
            .Method => {
                const byte = cursor.peek()?;
                const opt_method = method_mod.parseMethod(parser.word);
                if (byte == ' ') {
                    if (m := opt_method) {
                        parser.method_val = m;
                        part.* = .BeforeUrl;
                    } else if (prefix := method_mod.extendPrefix(parser.word, byte)) {
                        parser.word = prefix;
                        cursor.bump();
                        part.* = .Method;
                    } else {
                        return parser.fail(ParseError.Method);
                    }
                } else if (prefix := method_mod.extendPrefix(parser.word, byte)) {
                    parser.word = prefix;
                    cursor.bump();
                    part.* = .Method;
                } else if (opt_method != null) {
                    return parser.fail(ParseError.NoSpaceAfterMethod);
                } else {
                    return parser.fail(ParseError.Method);
                }
            },
            .BeforeUrl => {
                const byte = cursor.skipSpaces()?;
                cursor.setMark();
                if (parser.method_val == method_mod.CONNECT) {
                    part.* = .Authority;
                } else if (byte == '/' || byte == '*') {
                    part.* = .PathAndQuery;
                } else if ((byte >= 'A' && byte <= 'Z') || (byte >= 'a' && byte <= 'z')) {
                    part.* = .Scheme;
                } else {
                    return failInUrl(parser, cursor, byte, ParseError.UrlStartByte);
                }
            },
            .Scheme => {
                const byte = cursor.skipAlpha()?;
                if (byte == ':') {
                    cursor.bump();
                    part.* = .FirstSlash;
                } else {
                    return failInUrl(parser, cursor, byte, ParseError.SchemeByte);
                }
            },
            .FirstSlash => {
                const byte = cursor.peek()?;
                if (byte == '/') {
                    cursor.bump();
                    part.* = .SecondSlash;
                } else {
                    return failInUrl(parser, cursor, byte, ParseError.SchemeByte);
                }
            },
            .SecondSlash => {
                expectByte(parser, cursor, '/', ParseError.SchemeByte)?;
                part.* = .Authority;
            },
            .Authority => {
                const byte = cursor.skip(AUTHORITY)?;
                if (byte == '/' || byte == '?') {
                    part.* = .PathAndQuery;
                } else if (byte == '@') {
                    cursor.bump();
                    part.* = .AfterAt;
                } else if (byte == ' ' || byte == '\r' || byte == '\n') {
                    part.* = endUrl(parser, cursor, byte)?;
                } else {
                    return failInUrl(parser, cursor, byte, ParseError.AuthorityByte);
                }
            },
            .AfterAt => {
                if (cursor.peek()? == '@') {
                    return parser.failAfter(cursor, ParseError.DoubleAtInUrl);
                }
                part.* = .Authority;
            },
            .PathAndQuery => {
                const byte = cursor.skip(VISIBLE)?;
                if (byte == ' ' || byte == '\r' || byte == '\n') {
                    part.* = endUrl(parser, cursor, byte)?;
                } else {
                    const err_val = errorAfterAuthority(parser, cursor);
                    return failInUrl(parser, cursor, byte, err_val);
                }
            },
            .UrlLf => {
                expectByte(parser, cursor, '\n', ParseError.NoCrlfAfterUrl)?;
                part.* = .AfterUrlLine;
            },
            .AfterUrlLine => {
                refuseTabOrFormFeed(parser, cursor)?;
                parser.major_version = 0;
                parser.minor_version = 9;
                return;
            },
            .AfterUrl => {
                refuseTabOrFormFeed(parser, cursor)?;
                part.* = .BeforeProtocol;
            },
            .BeforeProtocol => {
                const byte = if (parser.isRequest()) cursor.skipSpaces()? else cursor.peek()?;
                const rest = cursor.rest();
                if (std.mem.startsWith(u8, rest, "HTTP/1.1") && method_mod.isHttp1Method(parser.method_val)) {
                    cursor.pos += 8;
                    parser.major_version = 1;
                    parser.minor_version = 1;
                    part.* = .AfterVersion;
                } else {
                    if (byte == 'H') { parser.word = "HTTP"; }
                    else if (byte == 'R') { parser.word = "RTSP"; }
                    else if (byte == 'I') { parser.word = "ICE"; }
                    else { return parser.fail(ParseError.Protocol); }
                    parser.protocol_initial = byte;
                    part.* = .Protocol;
                }
            },
            .Protocol => {
                if (!parser.matchWordExact(cursor)?) {
                    return parser.fail(ParseError.Protocol);
                }
                if (parser.isRequest()) {
                    checkMethod(parser, parser.protocol_initial, parser.method_val)?;
                }
                part.* = .VersionSlash;
            },
            .VersionSlash => {
                expectByte(parser, cursor, '/', ParseError.Protocol)?;
                part.* = .MajorVersion;
            },
            .MajorVersion => {
                parser.major_version = expectDigit(parser, cursor, ParseError.MajorVersion)?;
                part.* = .VersionDot;
            },
            .VersionDot => {
                expectByte(parser, cursor, '.', ParseError.NoDotInVersion)?;
                part.* = .MinorVersion;
            },
            .MinorVersion => {
                parser.minor_version = expectDigit(parser, cursor, ParseError.MinorVersion)?;
                const maj = parser.major_version;
                const min = parser.minor_version;
                const known = (maj == 0 && min == 9) ||
                    (maj == 1 && (min == 0 || min == 1)) ||
                    (maj == 2 && min == 0);
                if (!known) {
                    parser.tolerateMask(LENIENT_VERSION, ParseError.Version)?;
                }
                part.* = .AfterVersion;
            },
            .AfterVersion => {
                if (!parser.isRequest()) {
                    expectByte(parser, cursor, ' ', ParseError.NoSpaceAfterVersion)?;
                    parser.status_code_val = 0;
                    part.* = .StatusCodeHundreds;
                } else if (parser.method_val == method_mod.PRI) {
                    parser.word = "\r\n\r\nSM\r\n\r\n";
                    part.* = .Http2Preface;
                } else {
                    part.* = .RequestLineCr;
                }
            },
            .Http2Preface => {
                if (parser.matchWordExact(cursor)?) {
                    return parser.fail(ParseError.Http2Preface);
                }
                return parser.fail(ParseError.Http2PrefaceByte);
            },
            .RequestLineCr => {
                const byte = cursor.peek()?;
                if (byte == '\r') {
                    cursor.bump();
                    part.* = .RequestLineLf;
                } else if (byte == '\n') {
                    // Stands for the CR per llhttp behavior.
                    parser.skipLoneLf(cursor, ParseError.NoCrAfterVersion)?;
                    part.* = .RequestLineLf;
                } else {
                    return parser.fail(ParseError.NoCrAfterVersion);
                }
            },
            .RequestLineLf => {
                return parser.expectLf(cursor, LENIENT_OPTIONAL_LF_AFTER_CR, ParseError.NoLfAfterVersion);
            },
            .StatusCodeHundreds => {
                if (cursor.peek()? == '0') {
                    parser.tolerateMask(LENIENT_HEADERS, ParseError.StatusCode)?;
                }
                addToStatusCode(parser, cursor)?;
                part.* = .StatusCodeTens;
            },
            .StatusCodeTens => {
                addToStatusCode(parser, cursor)?;
                part.* = .StatusCodeOnes;
            },
            .StatusCodeOnes => {
                addToStatusCode(parser, cursor)?;
                part.* = .AfterStatusCode;
            },
            .AfterStatusCode => {
                const byte = cursor.peek()?;
                if (byte == ' ') {
                    cursor.bump();
                    cursor.setMark();
                    part.* = .StatusText;
                } else if (byte == '\r') {
                    cursor.bump();
                    part.* = .StatusLineLf;
                } else if (byte == '\n') {
                    return parser.skipLoneLf(cursor, ParseError.StatusLineByte);
                } else {
                    return parser.fail(ParseError.StatusLineByte);
                }
            },
            .StatusText => {
                const byte = cursor.skip(CONTENT)?;
                if (byte == '\r') {
                    keepText(parser, cursor, 1)?;
                    part.* = .StatusLineLf;
                } else if (byte == '\n') {
                    keepText(parser, cursor, 1)?;
                    return parser.tolerateMask(LENIENT_OPTIONAL_CR_BEFORE_LF, ParseError.NoCrAfterStatusLine);
                } else {
                    if (!parser.allowsMask(LENIENT_HEADERS)) {
                        parser.addFlagMask(FLAG_MALFORMED_STATUS_TEXT);
                    }
                    * = cursor.skip(LINE)?;
                    part.* = .StatusText;
                }
            },
            .StatusLineLf => {
                return parser.expectLf(cursor, LENIENT_OPTIONAL_LF_AFTER_CR, ParseError.NoLfAfterCr);
            },
        }
    }
}

/// Adds what is marked to the URL or the status text, then skips the `skipped` bytes that end it.
@inline
fn keepText(parser: auto, cursor: auto, skipped: usize): void ! Stop {
    const marked = parser.takeMarked(cursor, skipped)?;
    parser.texts.extend(cursor.input, marked);
}

@inline
fn endUrl(parser: auto, cursor: auto, byte: u8): StartLinePart ! Stop {
    keepText(parser, cursor, 0)?;
    if (byte == '\n') {
        parser.skipLoneLf(cursor, ParseError.NoCrlfAfterUrl)?;
        return StartLinePart.AfterUrlLine;
    }
    cursor.bump();
    if (byte == ' ') return StartLinePart.AfterUrl;
    return StartLinePart.UrlLf;
}

@inline
fn addToStatusCode(parser: auto, cursor: auto): void ! Stop {
    const digit = expectDigit(parser, cursor, ParseError.StatusCode)?;
    parser.status_code_val = parser.status_code_val * 10 + @as(u16, digit);
}

fn errorAfterAuthority(parser: auto, cursor: auto): ParseError {
    const earlier = parser.texts.last(cursor.input);
    const marked = cursor.markedBytes();
    if (std.mem.indexOfScalar(u8, earlier, '#') != null || std.mem.indexOfScalar(u8, marked, '#') != null) {
        return ParseError.FragmentByte;
    }
    if (std.mem.indexOfScalar(u8, earlier, '?') != null || std.mem.indexOfScalar(u8, marked, '?') != null) {
        return ParseError.QueryByte;
    }
    return ParseError.PathByte;
}

fn checkMethod(parser: auto, protocol_initial: u8, m: u8): void ! Stop {
    if (protocol_initial == 'H') {
        if (m >= method_mod.DESCRIBE && m <= method_mod.FLUSH) {
            return parser.fail(ParseError.MethodForHttp);
        }
        return;
    }
    if (protocol_initial == 'R') {
        const ok = m == method_mod.GET ||
            m == method_mod.POST ||
            m == method_mod.OPTIONS ||
            (m >= method_mod.DESCRIBE && m <= method_mod.FLUSH);
        if (ok) return;
        return parser.fail(ParseError.MethodForRtsp);
    }
    if (protocol_initial == 'I' && m == method_mod.SOURCE) return;
    return parser.fail(ParseError.MethodForIce);
}

@inline
fn expectByte(parser: auto, cursor: auto, expected: u8, err_val: ParseError): void ! Stop {
    if (cursor.peek()? != expected) {
        return parser.fail(err_val);
    }
    cursor.bump();
}

@inline
fn expectDigit(parser: auto, cursor: auto, err_val: ParseError): u8 ! Stop {
    const byte = cursor.peek()?;
    if (byte < '0' || byte > '9') {
        return parser.fail(err_val);
    }
    cursor.bump();
    return byte - '0';
}

@inline
fn refuseTabOrFormFeed(parser: auto, cursor: auto): void ! Stop {
    const byte = cursor.peek()?;
    if (byte == '\t' || byte == 0x0c) {
        return parser.failAfter(cursor, ParseError.WhitespaceInUrl);
    }
}

/// `err_val` is for what is not ASCII whitespace.
@inline
fn failInUrl(parser: auto, cursor: auto, byte: u8, err_val: ParseError): void ! Stop {
    const is_ws = byte == ' ' || byte == '\t' || byte == '\n' || byte == 0x0c || byte == '\r';
    if (is_ws) {
        return parser.failAfter(cursor, ParseError.WhitespaceInUrl);
    }
    return parser.fail(err_val);
}
