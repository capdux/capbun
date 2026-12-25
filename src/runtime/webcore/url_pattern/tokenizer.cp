// Source: bun-v1.5.0 src/runtime/webcore/url_pattern/tokenizer.rs | Eco: standalone

//! <https://urlpattern.spec.whatwg.org/#tokenizing>

/// WebKit's list holds as many bytes as a string has characters, which bounds what the URL parser is then given.
pub const WEBKIT_TOKEN_SIZE: usize = 40;
/// Maximum string length matching `bun_core::String::max_length()` (`i32::MAX`).
pub const MAX_STRING_LENGTH: usize = 0x7FFF_FFFF;
pub const INLINE_TOKEN_CAP: usize = 64;

pub const MSG_NOTHING_TO_ESCAPE: string = "No character is provided after escape.";
pub const MSG_NOT_ASCII: string = "Current codepoint is not ascii";
pub const MSG_REGEX_MODIFIER_START: string = "Regex cannot start with modifier.";
pub const MSG_NO_CLOSING_TOKEN: string = "No closing token is provided by end of string.";
pub const MSG_MISSING_OTHER_MODIFIER: string = "Required OtherModifier token is not provided in regex.";
pub const MSG_UNCLOSED_OPEN_TOKEN: string = "Current open token does not have a corresponding close token.";
pub const MSG_MAX_TOKENS_EXCEEDED: string = "URLPattern constructor: Failed to create URLPattern (from input string)";
pub const MSG_REGEX_LEN_ZERO: string = "Regex length is zero.";

pub enum TokenType: u8 {
    Open = 0,
    Close = 1,
    Regexp = 2,
    Name = 3,
    Char = 4,
    EscapedChar = 5,
    OtherModifier = 6,
    Asterisk = 7,
    End = 8,
    InvalidChar = 9,
}

pub enum Policy: u8 {
    Strict = 0,
    Lenient = 1,
}

pub enum PatternErrorKind: u8 {
    None = 0,
    Type = 1,
    EmptyName = 2,
}

pub err TokenizerError {
    PatternFailed,
}

/// Detailed error payload matching `PatternError::Type(&'static str)` and `PatternError::EmptyName(usize)`.
pub struct PatternErrorDetail {
    kind: PatternErrorKind = PatternErrorKind.None,
    message: string = "",
    position: usize = 0,

    static fn typeErr(msg: string): PatternErrorDetail {
        return PatternErrorDetail{
            kind: PatternErrorKind.Type,
            message: msg,
            position: 0,
        };
    }

    static fn emptyName(pos: usize): PatternErrorDetail {
        return PatternErrorDetail{
            kind: PatternErrorKind.EmptyName,
            message: "",
            position: pos,
        };
    }
}

/// Positions are in code units of a string, which has fewer than 2^31.
pub struct Token {
    kind: TokenType = TokenType.End,
    index: u32 = 0,
    value_start: u32 = 0,
    value_end: u32 = 0,

    static fn create(kind: TokenType, index: usize, start: usize, end: usize): Token {
        return Token{
            kind: kind,
            index: u32(index),
            value_start: u32(start),
            value_end: u32(end),
        };
    }

    fn getIndex(): usize {
        return usize(_.index);
    }

    fn valueStart(): usize {
        return usize(_.value_start);
    }

    fn valueEnd(): usize {
        return usize(_.value_end);
    }

    fn isEmptyValue(): bool {
        return _.value_start == _.value_end;
    }
}

/// Latin-1 or UTF-16 encoded input slice.
@c pub struct EncodedSlice {
    ptr: ([*]const u8!)?,
    len: usize,
    is_utf16: bool,

    fn charAt(pos: usize): u16 {
        if (p := _.ptr) {
            if (_.is_utf16) {
                const lo = u16(unsafe { p[pos * 2] });
                const hi = u16(unsafe { p[pos * 2 + 1] });
                return lo | (hi << 8);
            }
            return u16(unsafe { p[pos] });
        }
        return 0;
    }
}

pub @c {
    fn Bun__URLPattern__allocTokens(cap: usize): ([*]Token!)?;
    fn Bun__URLPattern__reallocTokens(ptr: ([*]Token!)?, old_cap: usize, new_cap: usize): ([*]Token!)?;
    fn Bun__URLPattern__freeTokens(ptr: ([*]Token!)?, cap: usize);
    fn Bun__URLPattern__isIdStart(cp: u32): bool;
    fn Bun__URLPattern__isIdContinue(cp: u32): bool;
}

/// Small-buffer-optimized token list (64 inline slots, heap spillover) with deterministic RAII cleanup.
pub struct Tokens {
    inline_buf: [INLINE_TOKEN_CAP]Token = [Token{}; INLINE_TOKEN_CAP],
    heap_ptr: ([*]Token!)? = null,
    len: usize = 0,
    cap: usize = INLINE_TOKEN_CAP,

    fn tryReserveOne(*_): bool {
        if (_.len < _.cap) return true;
        const new_cap = _.cap * 2;
        if (hp := _.heap_ptr) {
            const next = unsafe { Bun__URLPattern__reallocTokens(hp, _.cap, new_cap) };
            if (next == null) return false;
            _.heap_ptr = next;
            _.cap = new_cap;
            return true;
        }
        const next = unsafe { Bun__URLPattern__allocTokens(new_cap) };
        if (next != null) {
            let p = next.?;
            let i: usize = 0;
            while (i < _.len) : (i += 1) {
                unsafe { p[i] = _.inline_buf[i]; }
            }
            _.heap_ptr = p;
            _.cap = new_cap;
            return true;
        }
        return false;
    }

    fn push(*_, token: Token) {
        if (_.heap_ptr != null) {
            let hp = _.heap_ptr.?;
            unsafe { hp[_.len] = token; }
        } else {
            _.inline_buf[_.len] = token;
        }
        _.len += 1;
    }

    fn get(idx: usize): Token {
        if (hp := _.heap_ptr) {
            return unsafe { hp[idx] };
        }
        return _.inline_buf[idx];
    }

    ~init() {
        if (hp := _.heap_ptr) {
            if (_.cap > 0) {
                unsafe { Bun__URLPattern__freeTokens(hp, _.cap); }
            }
        }
        _.heap_ptr = null;
        _.len = 0;
        _.cap = INLINE_TOKEN_CAP;
    }
}

struct CodePointPos {
    cp: u32,
    next: usize,
}

fn u16IsLead(unit: u16): bool {
    return unit >= 0xD800 && unit <= 0xDBFF;
}

fn decodeSurrogatePair(lead: u16, trail: u16): u32? {
    if (trail < 0xDC00 || trail > 0xDFFF) return null;
    const hi = u32(lead - 0xD800) << 10;
    const lo = u32(trail - 0xDC00);
    return 0x10000 + hi + lo;
}

/// <https://urlpattern.spec.whatwg.org/#is-a-valid-name-code-point>
pub fn isValidNameCodePoint(cp: u32, is_first: bool): bool {
    if (cp == '_' || cp == '$') return true;
    if (is_first) {
        return unsafe { Bun__URLPattern__isIdStart(cp) };
    }
    if (cp == 0x200C || cp == 0x200D) return true;
    return unsafe { Bun__URLPattern__isIdContinue(cp) };
}

/// The code point at `position`, and the position after it.
fn codePointAt(input: EncodedSlice, position: usize): CodePointPos {
    const unit = input.charAt(position);
    const next = position + 1;
    if (u16IsLead(unit) && next < input.len) {
        if (cp := decodeSurrogatePair(unit, input.charAt(next))) {
            return CodePointPos{ cp: cp, next: next + 1 };
        }
    }
    return CodePointPos{ cp: u32(unit), next: next };
}

fn asciiAt(input: EncodedSlice, position: usize): u8? {
    const unit = input.charAt(position);
    if (unit < 0x80) return u8(unit);
    return null;
}

fn nameEnd(input: EncodedSlice, start: usize, err_out: *PatternErrorDetail): usize!TokenizerError {
    let position = start;
    while (position < input.len) {
        const res = codePointAt(input, position);
        if (!isValidNameCodePoint(res.cp, position == start)) {
            break;
        }
        position = res.next;
    }
    if (position == start) {
        err_out.* = PatternErrorDetail.emptyName(start);
        return error.PatternFailed;
    }
    return position;
}

/// The position of the `)` that closes the group whose contents begin at `start`.
fn regexpEnd(input: EncodedSlice, start: usize, err_out: *PatternErrorDetail): usize!TokenizerError {
    let depth: usize = 1;
    let position = start;
    while (position < input.len) {
        const is_last = position == input.len - 1;
        const ch_opt = asciiAt(input, position);
        let ch: u8 = 0;
        if (c := ch_opt) {
            ch = c;
        } else {
            err_out.* = PatternErrorDetail.typeErr(MSG_NOT_ASCII);
            return error.PatternFailed;
        }

        if (ch == '?' && position == start) {
            err_out.* = PatternErrorDetail.typeErr(MSG_REGEX_MODIFIER_START);
            return error.PatternFailed;
        } else if (ch == '\\' && is_last) {
            err_out.* = PatternErrorDetail.typeErr(MSG_NOTHING_TO_ESCAPE);
            return error.PatternFailed;
        } else if (ch == '\\') {
            position += 1;
            if (asciiAt(input, position) == null) {
                err_out.* = PatternErrorDetail.typeErr(MSG_NOT_ASCII);
                return error.PatternFailed;
            }
        } else if (ch == ')' && depth == 1) {
            return position;
        } else if (ch == ')') {
            depth -= 1;
        } else if (ch == '(' && is_last) {
            err_out.* = PatternErrorDetail.typeErr(MSG_NO_CLOSING_TOKEN);
            return error.PatternFailed;
        } else if (ch == '(') {
            const next_ch = asciiAt(input, position + 1);
            if (next_ch == null || next_ch.? != '?') {
                err_out.* = PatternErrorDetail.typeErr(MSG_MISSING_OTHER_MODIFIER);
                return error.PatternFailed;
            }
            depth += 1;
        }
        position += 1;
    }
    err_out.* = PatternErrorDetail.typeErr(MSG_UNCLOSED_OPEN_TOKEN);
    return error.PatternFailed;
}

fn tokenAt(input: EncodedSlice, index: usize, err_out: *PatternErrorDetail): Token!TokenizerError {
    const res = codePointAt(input, index);
    if (res.cp <= 0xFF) {
        const b = u8(res.cp);
        if (b == '*') {
            return Token.create(TokenType.Asterisk, index, index, res.next);
        }
        if (b == '+' || b == '?') {
            return Token.create(TokenType.OtherModifier, index, index, res.next);
        }
        if (b == '{') {
            return Token.create(TokenType.Open, index, index, res.next);
        }
        if (b == '}') {
            return Token.create(TokenType.Close, index, index, res.next);
        }
        if (b == '\\') {
            if (res.next == input.len) {
                err_out.* = PatternErrorDetail.typeErr(MSG_NOTHING_TO_ESCAPE);
                return error.PatternFailed;
            }
            const escaped = codePointAt(input, res.next);
            return Token.create(TokenType.EscapedChar, index, res.next, escaped.next);
        }
        if (b == ':') {
            const end_pos = nameEnd(input, res.next, err_out)?;
            return Token.create(TokenType.Name, index, res.next, end_pos);
        }
        if (b == '(') {
            const end_pos = regexpEnd(input, res.next, err_out)?;
            return Token.create(TokenType.Regexp, index, res.next, end_pos);
        }
    }
    return Token.create(TokenType.Char, index, index, res.next);
}

fn addToken(tokens: *Tokens, max_tokens: usize, token: Token, err_out: *PatternErrorDetail): void!TokenizerError {
    if (tokens.len >= max_tokens || !tokens.tryReserveOne()) {
        err_out.* = PatternErrorDetail.typeErr(MSG_MAX_TOKENS_EXCEEDED);
        return error.PatternFailed;
    }
    tokens.push(token);
}

/// <https://urlpattern.spec.whatwg.org/#tokenize>. It fills `tokens`, which ends with `TokenType.End`.
pub fn tokenize(
    input: EncodedSlice,
    policy: Policy,
    tokens: *Tokens,
    err_out: *PatternErrorDetail,
): void!TokenizerError {
    const max_tokens = MAX_STRING_LENGTH / WEBKIT_TOKEN_SIZE;

    let index: usize = 0;
    while (index < input.len) {
        const invalid = Token.create(TokenType.InvalidChar, index, index, index + 1);
        let tok = invalid;
        if (policy == Policy.Strict) {
            tok = tokenAt(input, index, err_out)?;
        } else {
            let ignored = PatternErrorDetail{};
            tok = tokenAt(input, index, &ignored) catch invalid;
        }

        const is_regexp = tok.kind == TokenType.Regexp;
        // Unlike the spec, an empty group becomes a token too, and is accepted at the end of a pattern.
        const is_empty_regexp = is_regexp && tok.isEmptyValue();
        if (is_empty_regexp && policy == Policy.Lenient) {
            addToken(tokens, max_tokens, invalid, err_out)?;
            tok.index += 1;
        }
        addToken(tokens, max_tokens, tok, err_out)?;
        index = tok.valueEnd() + (if (is_regexp) 1 else 0);
        if (is_empty_regexp && policy == Policy.Strict && index < input.len) {
            err_out.* = PatternErrorDetail.typeErr(MSG_REGEX_LEN_ZERO);
            return error.PatternFailed;
        }
    }
    addToken(tokens, max_tokens, Token.create(TokenType.End, index, index, index), err_out)?;
}
