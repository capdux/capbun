// Source: bun-v1.5.0 src/format/js/settled/lexer.rs | Eco: standalone
//! Tokens. Anything unusual is a `T.Unknown`, which no rule of the parser accepts.

import tree from "./tree.cp";

pub const T = tree.TokenKind;
pub const OwnedList = tree.OwnedList;
pub const ByteBuf = tree.ByteBuf;
pub struct WordEntry { text: []const u8 = "", token: T = .Unknown }

const WORDS: [86]WordEntry = [
    WordEntry{ text: "abstract", token: .Abstract }, WordEntry{ text: "accessor", token: .Accessor }, WordEntry{ text: "any", token: .Any }, WordEntry{ text: "as", token: .As },
    WordEntry{ text: "asserts", token: .Asserts }, WordEntry{ text: "async", token: .Async }, WordEntry{ text: "bigint", token: .Bigint }, WordEntry{ text: "boolean", token: .Boolean },
    WordEntry{ text: "component", token: .Component }, WordEntry{ text: "constructor", token: .Constructor }, WordEntry{ text: "declare", token: .Declare }, WordEntry{ text: "eval", token: .Eval },
    WordEntry{ text: "from", token: .From }, WordEntry{ text: "get", token: .Get }, WordEntry{ text: "global", token: .Global }, WordEntry{ text: "hook", token: .Hook },
    WordEntry{ text: "infer", token: .Infer }, WordEntry{ text: "intrinsic", token: .Intrinsic }, WordEntry{ text: "is", token: .Is }, WordEntry{ text: "keyof", token: .Keyof },
    WordEntry{ text: "module", token: .Module }, WordEntry{ text: "namespace", token: .Namespace }, WordEntry{ text: "never", token: .Never }, WordEntry{ text: "number", token: .Number },
    WordEntry{ text: "object", token: .Object }, WordEntry{ text: "of", token: .Of }, WordEntry{ text: "out", token: .Out }, WordEntry{ text: "override", token: .Override },
    WordEntry{ text: "readonly", token: .Readonly }, WordEntry{ text: "require", token: .Require }, WordEntry{ text: "satisfies", token: .Satisfies }, WordEntry{ text: "set", token: .Set },
    WordEntry{ text: "string", token: .String }, WordEntry{ text: "symbol", token: .Symbol }, WordEntry{ text: "type", token: .Type }, WordEntry{ text: "undefined", token: .Undefined },
    WordEntry{ text: "unique", token: .Unique }, WordEntry{ text: "unknown", token: .UnknownWord }, WordEntry{ text: "using", token: .Using }, WordEntry{ text: "arguments", token: .Arguments },
    WordEntry{ text: "await", token: .Await }, WordEntry{ text: "implements", token: .Implements }, WordEntry{ text: "interface", token: .Interface }, WordEntry{ text: "let", token: .Let },
    WordEntry{ text: "package", token: .Package }, WordEntry{ text: "private", token: .Private }, WordEntry{ text: "protected", token: .Protected }, WordEntry{ text: "public", token: .Public },
    WordEntry{ text: "static", token: .Static }, WordEntry{ text: "yield", token: .Yield }, WordEntry{ text: "break", token: .Break }, WordEntry{ text: "case", token: .Case },
    WordEntry{ text: "catch", token: .Catch }, WordEntry{ text: "class", token: .Class }, WordEntry{ text: "const", token: .Const }, WordEntry{ text: "continue", token: .Continue },
    WordEntry{ text: "debugger", token: .Debugger }, WordEntry{ text: "default", token: .Default }, WordEntry{ text: "delete", token: .Delete }, WordEntry{ text: "do", token: .Do },
    WordEntry{ text: "else", token: .Else }, WordEntry{ text: "enum", token: .Enum }, WordEntry{ text: "export", token: .Export }, WordEntry{ text: "extends", token: .Extends },
    WordEntry{ text: "false", token: .False }, WordEntry{ text: "finally", token: .Finally }, WordEntry{ text: "for", token: .For }, WordEntry{ text: "function", token: .Function },
    WordEntry{ text: "if", token: .If }, WordEntry{ text: "import", token: .Import }, WordEntry{ text: "in", token: .In }, WordEntry{ text: "instanceof", token: .Instanceof },
    WordEntry{ text: "new", token: .New }, WordEntry{ text: "null", token: .Null }, WordEntry{ text: "return", token: .Return }, WordEntry{ text: "super", token: .Super },
    WordEntry{ text: "switch", token: .Switch }, WordEntry{ text: "this", token: .This }, WordEntry{ text: "throw", token: .Throw }, WordEntry{ text: "true", token: .True },
    WordEntry{ text: "try", token: .Try }, WordEntry{ text: "typeof", token: .Typeof }, WordEntry{ text: "var", token: .Var }, WordEntry{ text: "void", token: .Void },
    WordEntry{ text: "while", token: .While }, WordEntry{ text: "with", token: .With },
];

const HASH_MULT: u64 = ((0xc134_5b8a as u64) << 32) | (0xe613_06ed as u64);
const U64_MAX: u64 = std.math.maxInt(u64);

/// The first 8 bytes of `word`.
fn keyOf(word: []const u8): u64 {
    let key: u64 = 0;
    let i: usize = 0;
    const limit = if (word.len < 8) word.len else 8;
    while (i < limit) : (i += 1) { key |= (word[i] as u64) << @as(u6, @intCast(8 * i)); }
    return key;
}

/// A perfect hash.
fn slotOf(key: u64): usize { return @intCast((key *% HASH_MULT) >> 56); }

fn buildKeys(): [256]u64 {
    @setEvalBranchQuota(20000);
    let table: [256]u64 = [U64_MAX; 256];
    let i: usize = 0;
    while (i < WORDS.len) : (i += 1) { const k = keyOf(WORDS[i].text); table[slotOf(k)] = k; }
    return table;
}

fn buildWordTokens(): [256]T {
    @setEvalBranchQuota(20000);
    let table: [256]T = [.Unknown; 256];
    let i: usize = 0;
    while (i < WORDS.len) : (i += 1) { table[slotOf(keyOf(WORDS[i].text))] = WORDS[i].token; }
    return table;
}

fn buildFirstBytes(): [65]u64 {
    let table: [65]u64 = [U64_MAX; 65];
    let i: usize = 0;
    while (i < 8) : (i += 1) { table[i] = ((1 as u64) << @as(u6, @intCast(8 * i))) - 1; }
    return table;
}

const KEYS: [256]u64 = comptime buildKeys();
const WORD_TOKENS: [256]T = comptime buildWordTokens();
const FIRST_BYTES: [65]u64 = comptime buildFirstBytes();

/// `word` starts with the same 8 bytes as the keyword `token`.
fn longWord(word: []const u8, token: T): T {
    const idx = (@intFromEnum(token) as usize) -% ((@intFromEnum(T.Ident) as usize) + 1);
    return if (idx < WORDS.len && std.mem.eql(u8, WORDS[idx].text, word)) token else .Ident;
}

fn buildTokenOfByte(): [256]T {
    @setEvalBranchQuota(20000);
    let table: [256]T = [.Unknown; 256];
    let i: usize = 0;
    while (i < 128) : (i += 1) {
        const c: u8 = @intCast(i);
        table[i] = switch (c) {
            'a'..='z', 'A'..='Z', '_', '$' => .Ident,
            '(' => .OpenParen, ')' => .CloseParen, '{' => .OpenBrace, '}' => .CloseBrace,
            '[' => .OpenBracket, ']' => .CloseBracket, ',' => .Comma, ';' => .Semicolon,
            ':' => .Colon, '>' => .Gt, '.' => .Dot, '~' => .Tilde, '@' => .At,
            '=' => .Eq, '!' => .Bang, '?' => .Question, '&' => .Amp, '|' => .Bar,
            '<' => .Lt, '+' => .Plus, '-' => .Minus, '*' => .Star, '%' => .Percent, '^' => .Caret,
            else => .Unknown,
        };
    }
    return table;
}

const TOKEN_OF_BYTE: [256]T = comptime buildTokenOfByte();
const ALWAYS: u8 = 1;
const OPERATOR: u8 = 2;
const DOT: u8 = 4;
const CLOSING: u8 = 8;

fn buildNeedsLook0(): [256]u8 {
    @setEvalBranchQuota(20000);
    let table: [256]u8 = [0; 256];
    let i: usize = 0;
    while (i < 256) : (i += 1) {
        const c: u8 = @intCast(i);
        table[i] = if (TOKEN_OF_BYTE[i] == .Unknown) ALWAYS else switch (c) {
            '=', '!', '?', '&', '|', '<', '+', '-', '*', '%', '^' => OPERATOR,
            '.' => DOT, '}', '>' => CLOSING, else => 0,
        };
    }
    return table;
}

fn buildNeedsLook1(): [256]u8 {
    @setEvalBranchQuota(20000);
    let table: [256]u8 = [0; 256];
    let i: usize = 0;
    while (i < 256) : (i += 1) {
        const c: u8 = @intCast(i);
        const extra: u8 = switch (c) {
            '=', '>', '?', '&', '|', '<', '!', '+', '-', '*' => OPERATOR,
            '.' => OPERATOR | DOT, '0'..='9' => DOT, else => 0,
        };
        table[i] = ALWAYS | extra;
    }
    return table;
}

const NEEDS_LOOK_0: [256]u8 = comptime buildNeedsLook0();
const NEEDS_LOOK_1: [256]u8 = comptime buildNeedsLook1();

pub struct TraitOf {
    static const SPACE: u8 = 1;
    static const OTHER_GAP: u8 = 2;
    static const GAP: u8 = SPACE | OTHER_GAP;
    static const NEWLINE_BEFORE: u8 = 4;
    static const COMMENT_BEFORE: u8 = 8;
    static const MULTILINE: u8 = 16;
    static const ESCAPE: u8 = 32;
    static const UNUSUAL: u8 = 64;
}

const UNCLEAR_GAP: u8 = 64;

fn buildGapAfter0(): [256]u8 {
    let table: [256]u8 = [0; 256];
    table['\n'] = TraitOf.NEWLINE_BEFORE | TraitOf.OTHER_GAP;
    table[' '] = TraitOf.SPACE | UNCLEAR_GAP;
    table['\t'] = UNCLEAR_GAP << 1;
    return table;
}

fn buildGapAfter1(): [256]u8 {
    const def_val: u8 = ~UNCLEAR_GAP;
    let table: [256]u8 = [def_val; 256];
    const not_space: u8 = ~TraitOf.SPACE;
    table['\n'] = not_space; table[' '] = not_space; table['\t'] = not_space;
    return table;
}

const GAP_AFTER_0: [256]u8 = comptime buildGapAfter0();
const GAP_AFTER_1: [256]u8 = comptime buildGapAfter1();

fn buildIsNamePart(): [256]bool {
    @setEvalBranchQuota(20000);
    let table: [256]bool = [false; 256];
    let i: usize = 0;
    while (i < 128) : (i += 1) {
        const c: u8 = @intCast(i);
        table[i] = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '$';
    }
    return table;
}

const IS_NAME_PART: [256]bool = comptime buildIsNamePart();
pub fn isNamePart(c: u8): bool { return IS_NAME_PART[c]; }
fn isAsciiDigit(c: u8): bool { return c >= '0' && c <= '9'; }
fn isAsciiHexDigit(c: u8): bool { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'); }
fn isOctalDigit(c: u8): bool { return c >= '0' && c <= '7'; }
fn isBinaryDigit(c: u8): bool { return c == '0' || c == '1'; }
fn toAsciiLower(c: u8): u8 { return if (c >= 'A' && c <= 'Z') c + 32 else c; }

/// True if the word at `start` isn't a keyword of any kind, or is `this`.
pub fn isPlainNameAt(src: []const u8, start: usize): bool {
    if (start >= src.len) return true;
    const rest = src[start..];
    let len: usize = 0;
    while (len < rest.len && isNamePart(rest[len])) : (len += 1) {}
    const word = rest[0..len];
    const key = keyOf(word);
    const s = slotOf(key);
    if (KEYS[s] != key) return true;
    const tok = longWord(word, WORD_TOKENS[s]);
    return tok == .Ident || tok == .This;
}

pub enum CommentKind: u8 { Line, Block }
pub struct Comment { start: u32 = 0, end: u32 = 0, kind: CommentKind = .Line, is_first_on_line: bool = false }
pub enum Gap: u8 { None = 0, Space = 1, Open = 4 }
pub struct Token { start: u32 = 0, end: u32 = 0, token: T = .Unknown, traits: u8 = 0, static const NONE: Token = Token{}; }
pub struct Block { starts: u64 = 0, is_not_name: u64 = 0 }
pub struct LineSpan { start: u32 = 0, end: u32 = 0 }
pub struct PeekResult { token: T = .Unknown, newline_before: bool = false }
struct TokenScanResult { token: T = .Unknown, len: usize = 0, traits: u8 = 0 }
struct OpResult { token: T = .Unknown, len: usize = 0 }
struct NumEndResult { token: T = .Unknown, end: usize = 0 }

/// What a parser that goes back has to restore.
pub struct Position {
    token: T = .Unknown, traits: u8 = 0, start: u32 = 0, end: u32 = 0, prev_end: u32 = 0,
    prev_line: u32 = 0, prev_comment: u32 = 0, prev_odd: u32 = 0, gap: Gap = .Open, next: u32 = 0,
}

/// One bit per byte of a text, lowest bit first. A set bit is a byte that ends a run.
pub struct Stops {
    data: []const u8 = "",
    fn window(pos: usize): u64 {
        const at = pos >> 3;
        if (at + 8 > _.data.len) return 1;
        return readU64Le(_.data[at..at + 8]) >> @as(u6, @intCast(pos & 7));
    }
    fn block(index: usize): u64 {
        const at = index * 8;
        return if (at + 8 > _.data.len) U64_MAX else readU64Le(_.data[at..at + 8]);
    }
    fn next(pos_in: usize): usize {
        let pos = pos_in;
        while (true) {
            const w = _.window(pos);
            if (w != 0) return pos + (@ctz(w) as usize);
            pos += 56;
        }
    }
}

pub struct ScannerStops { after_name: Stops = Stops{}, after_blanks: Stops = Stops{}, in_string: Stops = Stops{} }

/// Reusable RAII buffer for `ScannerStops`.
pub struct ScannerStopsBuffer {
    planes: OwnedList<u8>,
    static fn init(): ScannerStopsBuffer { return ScannerStopsBuffer{ planes: OwnedList<u8>.init() }; }
    ~init() { _.planes.~init(); }
    static fn planeLen(text_len: usize): usize { return ((text_len + 63) / 64) * 8 + 8; }

    fn find(*_, text: []const u8): ScannerStops {
        const plane_len = ScannerStopsBuffer.planeLen(text.len);
        const total = 3 * plane_len;
        _.planes.clear();
        _.planes.reserve(total);
        let k: usize = 0;
        while (k < total) : (k += 1) { _.planes.push(0); }
        let buf = _.planes.sliceMut();
        let p: usize = 0;
        while (p < 3) : (p += 1) {
            const base = p * plane_len;
            let tail: usize = plane_len - 8;
            while (tail < plane_len) : (tail += 1) { buf[base + tail] = 0xFF; }
        }
        const n_blocks = (text.len + 63) / 64;
        let b: usize = 0;
        while (b < n_blocks) : (b += 1) {
            let m_name: u64 = 0; let m_blank: u64 = 0; let m_str: u64 = 0;
            let bit: usize = 0;
            const block_start = b * 64;
            while (bit < 64) : (bit += 1) {
                const idx = block_start + bit;
                const mask: u64 = (1 as u64) << @as(u6, @intCast(bit));
                if (idx >= text.len) {
                    m_name |= mask; m_blank |= mask; m_str |= mask;
                } else {
                    const c = text[idx];
                    if (!isNamePart(c)) m_name |= mask;
                    if (c != ' ' && c != '\t') m_blank |= mask;
                    if (c == '"' || c == '\'' || c == '`' || c == '$' || c == '\\' || c < 0x20 || c >= 0x80) m_str |= mask;
                }
            }
            writeU64Le(buf[b * 8..b * 8 + 8], m_name);
            writeU64Le(buf[plane_len + b * 8..plane_len + b * 8 + 8], m_blank);
            writeU64Le(buf[2 * plane_len + b * 8..2 * plane_len + b * 8 + 8], m_str);
        }
        const s = _.planes.slice();
        return ScannerStops{
            after_name: Stops{ data: s[0..plane_len] },
            after_blanks: Stops{ data: s[plane_len..2 * plane_len] },
            in_string: Stops{ data: s[2 * plane_len..3 * plane_len] },
        };
    }
}

fn readU64Le(b: []const u8): u64 {
    return (b[0] as u64) | ((b[1] as u64) << 8) | ((b[2] as u64) << 16) | ((b[3] as u64) << 24)
        | ((b[4] as u64) << 32) | ((b[5] as u64) << 40) | ((b[6] as u64) << 48) | ((b[7] as u64) << 56);
}

fn writeU64Le(out: []u8, v: u64) {
    out[0] = @truncate(v); out[1] = @truncate(v >> 8); out[2] = @truncate(v >> 16); out[3] = @truncate(v >> 24);
    out[4] = @truncate(v >> 32); out[5] = @truncate(v >> 40); out[6] = @truncate(v >> 48); out[7] = @truncate(v >> 56);
}

fn byteBits(text: []const u8, needle: u8, out: *OwnedList<u64>) {
    out.clear();
    const n_blocks = (text.len + 63) / 64;
    out.reserve(n_blocks);
    let b: usize = 0;
    while (b < n_blocks) : (b += 1) {
        let bits: u64 = 0;
        const base = b * 64;
        const limit = if (base + 64 < text.len) 64 else text.len - base;
        let i: usize = 0;
        while (i < limit) : (i += 1) {
            if (text[base + i] == needle) bits |= (1 as u64) << @as(u6, @intCast(i));
        }
        out.push(bits);
    }
}

fn countByte(haystack: []const u8, needle: u8): usize {
    let n: usize = 0;
    for (c of haystack) { if (c == needle) n += 1; }
    return n;
}

fn hasByte(haystack: []const u8, needle: u8): bool { return std.mem.indexOfScalar(u8, haystack, needle) != null; }

/// Prettier's `printNumber` normalization: returns true if `text` is already in canonical trimmed form.
fn isCanonicalTrimmedNumber(text: []const u8): bool {
    if (text.len == 1) return true;
    let all_digits = true;
    for (c of text) {
        if (!isAsciiDigit(c)) { all_digits = false; break; }
    }
    if (all_digits) return true;

    let out = OwnedList<u8>.init();
    out.reserve(text.len + 2);
    for (c of text) { out.push(toAsciiLower(c)); }

    let mantissa_len: usize = 0;
    while (mantissa_len < out.len()) : (mantissa_len += 1) {
        const ch = out.slice()[mantissa_len];
        if (!isAsciiDigit(ch) && ch != '.') break;
    }
    if (mantissa_len > 0 && mantissa_len < out.len() && out.slice()[mantissa_len] == 'e') {
        const sign = mantissa_len + 1;
        const has_sign = sign < out.len() && (out.slice()[sign] == '+' || out.slice()[sign] == '-');
        const digits = sign + (if (has_sign) @as(usize, 1) else @as(usize, 0));
        let zeros: usize = 0;
        while (digits + zeros < out.len() && out.slice()[digits + zeros] == '0') : (zeros += 1) {}
        const next_is_digit = digits + zeros < out.len() && isAsciiDigit(out.slice()[digits + zeros]);
        const removed_zeros = if (next_is_digit) zeros else if (zeros > 0) zeros - 1 else 0;
        if (digits + removed_zeros < out.len() && isAsciiDigit(out.slice()[digits + removed_zeros])) {
            drainBytes(*out, digits, digits + removed_zeros);
            if (sign < out.len() && out.slice()[sign] == '+') {
                drainBytes(*out, sign, sign + 1);
            }
        }
        const has_sign2 = sign < out.len() && (out.slice()[sign] == '+' || out.slice()[sign] == '-');
        const digits2 = sign + (if (has_sign2) @as(usize, 1) else @as(usize, 0));
        if (digits2 < out.len()) {
            let all_zero = true;
            let k = digits2;
            while (k < out.len()) : (k += 1) {
                if (out.slice()[k] != '0') { all_zero = false; break; }
            }
            if (all_zero) out.truncate(mantissa_len);
        }
    }

    if (out.len() > 0 && out.slice()[0] == '.') {
        insertByte(*out, 0, '0');
    }

    let from_pos: usize = 0;
    while (from_pos < out.len()) {
        const rel = std.mem.indexOfScalar(u8, out.slice()[from_pos..], '.');
        if (rel == null) break;
        const dot = from_pos + rel.?;
        const fraction = dot + 1;
        let fraction_end = fraction;
        while (fraction_end < out.len() && isAsciiDigit(out.slice()[fraction_end])) : (fraction_end += 1) {}
        if (fraction_end == out.len() || out.slice()[fraction_end] == 'e') {
            let zeros: usize = 0;
            let rev = fraction_end;
            while (rev > fraction && out.slice()[rev - 1] == '0') {
                zeros += 1;
                rev -= 1;
            }
            const kept_end = if (fraction_end - zeros > fraction + 1) fraction_end - zeros else fraction + 1;
            if (kept_end < fraction_end) {
                drainBytes(*out, kept_end, fraction_end);
                break;
            }
        }
        from_pos = fraction;
    }

    from_pos = 0;
    while (from_pos < out.len()) {
        const rel = std.mem.indexOfScalar(u8, out.slice()[from_pos..], '.');
        if (rel == null) break;
        const dot = from_pos + rel.?;
        if (dot + 1 == out.len() || out.slice()[dot + 1] == 'e') {
            drainBytes(*out, dot, dot + 1);
            break;
        }
        from_pos = dot + 1;
    }

    return std.mem.eql(u8, out.slice(), text);
}

fn drainBytes(list: *OwnedList<u8>, start: usize, end: usize) {
    if (start >= end || end > list.len()) return;
    const count = end - start;
    const len = list.len();
    let s = list.sliceMut();
    let i = start;
    while (i + count < len) : (i += 1) {
        s[i] = s[i + count];
    }
    list.truncate(len - count);
}

fn insertByte(list: *OwnedList<u8>, index: usize, value: u8) {
    const old_len = list.len();
    list.push(0);
    let s = list.sliceMut();
    let i = old_len;
    while (i > index) : (i -= 1) {
        s[i] = s[i - 1];
    }
    s[index] = value;
}

pub struct Buffers {
    tokens: OwnedList<Token>, blocks: OwnedList<Block>, line_feeds: OwnedList<u64>,
    comments: OwnedList<Comment>, wide_lines: OwnedList<LineSpan>, long_lines: OwnedList<LineSpan>,
    static fn init(): Buffers {
        return Buffers{
            tokens: OwnedList<Token>.init(), blocks: OwnedList<Block>.init(),
            line_feeds: OwnedList<u64>.init(), comments: OwnedList<Comment>.init(),
            wide_lines: OwnedList<LineSpan>.init(), long_lines: OwnedList<LineSpan>.init(),
        };
    }
    ~init() {
        _.tokens.~init(); _.blocks.~init(); _.line_feeds.~init();
        _.comments.~init(); _.wide_lines.~init(); _.long_lines.~init();
    }
}

const BATCH: usize = 64;
const WINDOW: usize = 64 + 64 + 8;

/// It works ahead of the parser. Where the tokens depend on the syntax, the parser has it go back.
pub struct Lexer {
    src: []const u8, stops: ScannerStops, at: Position,
    tokens: OwnedList<Token>, len: usize, blocks: OwnedList<Block>,
    line_feeds: OwnedList<u64>, comments: OwnedList<Comment>,
    wide_lines: OwnedList<LineSpan>, long_lines: OwnedList<LineSpan>,
    markup_depth: u32, last_rescan: u32, wasted: u32, scanned: u32,
    line_width: u32, columns_per_tab: u32,

    static fn init(src: []const u8, stops: ScannerStops, move buffers_in: Buffers, line_width: u32, columns_per_tab: u32): Lexer {
        let buffers = move buffers_in;
        buffers.comments.clear(); buffers.long_lines.clear(); buffers.wide_lines.clear();
        byteBits(src, '\n', *buffers.line_feeds);
        let was_not_name: u64 = 1;
        buffers.blocks.clear();
        const lf_len = buffers.line_feeds.len();
        buffers.blocks.reserve(lf_len + 2);
        const lf_slice = buffers.line_feeds.slice();
        let i: usize = 0;
        while (i < lf_len + 2) : (i += 1) {
            const lf: u64 = if (i < lf_len) lf_slice[i] else 0;
            const is_not_name = stops.after_name.block(i);
            const is_first = is_not_name | (is_not_name << 1) | was_not_name;
            was_not_name = is_not_name >> 63;
            buffers.blocks.push(Block{ starts: stops.after_blanks.block(i) & (~lf) & is_first, is_not_name: is_not_name });
        }
        let hashbang: u32 = 0;
        if (src.len >= 2 && src[0] == '#' && src[1] == '!') {
            if (nl := std.mem.indexOfScalar(u8, src, '\n')) { hashbang = @intCast(nl); } else { hashbang = @intCast(src.len); }
        }
        const tab_cols: u32 = if (hasByte(src, '\t')) columns_per_tab else 0;
        let lexer = Lexer{
            src: src, stops: stops,
            at: Position{ token: .Unknown, traits: 0, start: hashbang, end: hashbang, prev_end: hashbang, prev_line: 0, prev_comment: 0, prev_odd: 0, gap: .Open, next: 0 },
            tokens: move buffers.tokens, len: 0, blocks: move buffers.blocks,
            line_feeds: move buffers.line_feeds, comments: move buffers.comments,
            wide_lines: move buffers.wide_lines, long_lines: move buffers.long_lines,
            markup_depth: 0, last_rescan: 0, wasted: 0, scanned: hashbang,
            line_width: line_width, columns_per_tab: tab_cols,
        };
        lexer.findWideLines();
        return move lexer;
    }

    fn intoBuffers(move _): Buffers {
        return Buffers{
            tokens: move _.tokens, blocks: move _.blocks, line_feeds: move _.line_feeds,
            comments: move _.comments, wide_lines: move _.wide_lines, long_lines: move _.long_lines,
        };
    }

    ~init() {
        _.tokens.~init(); _.blocks.~init(); _.line_feeds.~init();
        _.comments.~init(); _.wide_lines.~init(); _.long_lines.~init();
    }

    fn isWide(start: u32, end: u32): bool {
        let width: u32 = end - start;
        if (_.columns_per_tab != 0) {
            const s: usize = @intCast(start);
            const e: usize = @intCast(end);
            const text = if (s <= e && e <= _.src.len) _.src[s..e] else "";
            width += (@as(u32, @intCast(countByte(text, '\t')))) * _.columns_per_tab;
        }
        return width >= _.line_width;
    }

    fn findWideLines(*_) {
        let line: u32 = 0;
        const only_first_can_be_wide = _.line_width >= 64 && _.columns_per_tab == 0;
        const lf_len = _.line_feeds.len();
        let i: usize = 0;
        while (i < lf_len) : (i += 1) {
            let line_feeds = _.line_feeds.slice()[i];
            const block: u32 = @intCast(i * 64);
            if (only_first_can_be_wide) {
                const end = block + @as(u32, @ctz(line_feeds));
                if (line_feeds != 0 && (end - line >= _.line_width)) {
                    _.wide_lines.push(LineSpan{ start: line, end: end });
                }
                const next_line = block + 64 - @as(u32, @clz(line_feeds));
                if (line_feeds != 0) line = next_line;
                continue;
            }
            while (line_feeds != 0) {
                const end = block + @as(u32, @ctz(line_feeds));
                line_feeds &= line_feeds - 1;
                if (_.isWide(line, end)) {
                    _.wide_lines.push(LineSpan{ start: line, end: end });
                }
                line = end + 1;
            }
        }
        // Reverse `wide_lines` in place.
        let wl = _.wide_lines.sliceMut();
        let lo: usize = 0;
        let hi: usize = wl.len;
        while (lo + 1 < hi) {
            hi -= 1;
            const tmp = wl[lo];
            wl[lo] = wl[hi];
            wl[hi] = tmp;
            lo += 1;
        }
    }

    /// Adds the start and end of the code on each line that starts before the current token and may be wider than the limit.
    fn findLongLines(*_) {
        const next_start = _.at.start;
        while (_.wide_lines.len() > 0) {
            const top = _.wide_lines.slice()[_.wide_lines.len() - 1];
            if (top.start >= next_start) break;
            const start = top.start;
            let end = top.end;
            if (end < next_start) {
                _.wide_lines.truncate(_.wide_lines.len() - 1);
                const comments = _.comments.slice();
                // Binary search partition_point(|it| it.start < end)
                let lo: usize = 0;
                let hi: usize = comments.len;
                while (lo < hi) {
                    const mid = lo + (hi - lo) / 2;
                    if (comments[mid].start < end) { lo = mid + 1; } else { hi = mid; }
                }
                if (lo > 0) {
                    const cm = comments[lo - 1];
                    if (cm.end >= end && (cm.kind == .Line || cm.is_first_on_line || cm.start < start)) {
                        const s: usize = @intCast(start);
                        const cs: usize = @intCast(cm.start);
                        const code = if (s <= cs && cs <= _.src.len) _.src[s..cs] else "";
                        let trimmed_len = code.len;
                        while (trimmed_len > 0) {
                            const b = code[trimmed_len - 1];
                            if (b == ' ' || b == '\t' || b == '\n' || b == '\r' || b == 0x0c) {
                                trimmed_len -= 1;
                            } else break;
                        }
                        end = start + @as(u32, @intCast(trimmed_len));
                    }
                }
                if (_.isWide(start, end)) {
                    _.long_lines.push(LineSpan{ start: start, end: end });
                }
            } else {
                _.long_lines.push(LineSpan{ start: start, end: end });
                return;
            }
        }
    }

    /// The parser won't go back to anything before the current token.
    fn forgetPast(*_) {
        const next_idx: usize = @intCast(_.at.next);
        _.long_lines.clear();
        if (next_idx > 4 * BATCH && next_idx <= _.len && _.len <= _.tokens.len()) {
            const count = _.len - next_idx;
            let toks = _.tokens.sliceMut();
            let i: usize = 0;
            while (i < count) : (i += 1) {
                toks[i] = toks[next_idx + i];
            }
            _.len = count;
            _.at.next = 0;
            _.last_rescan = 0;
        }
    }

    fn byte(at: usize): u8 {
        return if (at < _.src.len) _.src[at] else 0;
    }

    fn leaveToken(*_, before_in: Gap, after: Gap) {
        const before = if (before_in == .Open) _.at.gap else before_in;
        const is_odd = (_.at.traits & TraitOf.GAP) != @intFromEnum(before);
        if (is_odd) _.at.prev_odd = _.at.start;
        _.at.gap = after;
        _.at.prev_end = _.at.end;
        if ((_.at.traits & TraitOf.NEWLINE_BEFORE) != 0) _.at.prev_line = _.at.start;
        if ((_.at.traits & (TraitOf.COMMENT_BEFORE | TraitOf.MULTILINE | TraitOf.UNUSUAL)) != 0) {
            if ((_.at.traits & TraitOf.UNUSUAL) != 0) _.at.prev_odd = _.at.end;
            if ((_.at.traits & TraitOf.COMMENT_BEFORE) != 0) _.at.prev_comment = _.at.start;
            if ((_.at.traits & TraitOf.MULTILINE) != 0) _.at.prev_line = _.at.end;
        }
    }

    fn upcoming(*_): Token {
        const next_idx: usize = @intCast(_.at.next);
        if (next_idx >= _.len) _.scan();
        if (tok := _.tokens.get(next_idx)) return tok;
        return Token.NONE;
    }

    fn next(*_, before: Gap, after: Gap) {
        _.leaveToken(before, after);
        const tok = _.upcoming();
        _.at.token = tok.token;
        _.at.traits = tok.traits;
        _.at.start = tok.start;
        _.at.end = tok.end;
        _.at.next += 1;
    }

    /// The next token, and whether a line break is before it.
    fn peek(*_): PeekResult {
        const tok = _.upcoming();
        return PeekResult{
            token: tok.token,
            newline_before: (tok.traits & TraitOf.NEWLINE_BEFORE) != 0,
        };
    }

    /// Adds at least one token.
    fn scan(*_) {
        if (_.tokens.len() < _.len + BATCH) {
            const target = 2 * (_.len + BATCH);
            _.tokens.reserve(target - _.tokens.len());
            while (_.tokens.len() < target) {
                _.tokens.push(Token.NONE);
            }
        }
        let batch_out: [BATCH]Token = [Token.NONE; BATCH];
        const added = _.scanInto(*batch_out);
        let dst = _.tokens.sliceMut();
        let i: usize = 0;
        while (i < added) : (i += 1) {
            dst[_.len + i] = batch_out[i];
        }
        _.len += added;
    }

    /// The traits of the token after `end`, as far as the whitespace there tells.
    fn gapAfter(end: usize, first: u8, second: u8): u8 {
        const traits = GAP_AFTER_0[first] & GAP_AFTER_1[second];
        return if (traits < UNCLEAR_GAP) traits else _.unclearGapAfter(end);
    }

    fn unclearGapAfter(end: usize): u8 {
        return if (_.byte(_.stops.after_blanks.next(end)) == '\n')
            TraitOf.OTHER_GAP | TraitOf.NEWLINE_BEFORE
        else
            TraitOf.OTHER_GAP;
    }

    fn scanInto(*_, out: *[BATCH]Token): usize {
        const closing: u8 = if (_.markup_depth > 0) CLOSING else 0;
        const src = _.src;
        let count: usize = 0;
        let from_pos: usize = @intCast(_.scanned);
        let traits = _.gapAfter(from_pos, _.byte(from_pos), _.byte(from_pos + 1));
        let padded: [WINDOW]u8 = [0; WINDOW];
        let is_after_token = true;
        while (true) {
            const base = from_pos & ~@as(usize, 63);
            const block_idx = from_pos / 64;
            if (block_idx + 1 >= _.blocks.len()) return count;
            const block = _.blocks.slice()[block_idx];
            const next_block = _.blocks.slice()[block_idx + 1];
            let window: []const u8 = "";
            if (base + WINDOW <= src.len) {
                window = src[base..base + WINDOW];
            } else {
                let z: usize = 0;
                while (z < WINDOW) : (z += 1) { padded[z] = 0; }
                if (base < src.len) {
                    const avail = src.len - base;
                    const copy_len = if (avail < WINDOW) avail else WINDOW;
                    let k: usize = 0;
                    while (k < copy_len) : (k += 1) { padded[k] = src[base + k]; }
                }
                window = padded[0..WINDOW];
            }
            const is_not_name: u128 = (block.is_not_name as u128) | ((next_block.is_not_name as u128) << 64);
            const rem_shift: u6 = @intCast(from_pos % 64);
            const after_bit: u64 = if (is_after_token) 1 else 0;
            const name_at_from = (~block.is_not_name) & (after_bit << rem_shift);
            let starts: u64 = (block.starts & (U64_MAX << rem_shift)) | name_at_from;
            from_pos = base + 64;
            is_after_token = false;
            while (starts != 0) {
                const at: usize = @ctz(starts);
                starts &= starts - 1;
                const bytes = readU64Le(window[at..at + 8]);
                const first: u8 = @truncate(bytes);
                const second: u8 = @truncate(bytes >> 8);
                const shifted_not_name: u64 = @truncate(is_not_name >> @as(u7, @intCast(at)));
                const name_len: usize = @ctz(shifted_not_name);
                const start = base + at;
                if (((NEEDS_LOOK_0[first] & (NEEDS_LOOK_1[second] | closing)) != 0) || name_len == 64) {
                    let end: usize = 0;
                    let handled_comment = false;
                    if (first == '/' && (second == '/' || second == '*')) {
                        if (c_end := _.comment(start)) {
                            const text = if (start <= c_end && c_end <= src.len) src[start..c_end] else "";
                            traits |= TraitOf.COMMENT_BEFORE | TraitOf.OTHER_GAP;
                            if (second == '*' && hasByte(text, '\n')) {
                                traits |= TraitOf.NEWLINE_BEFORE;
                            }
                            traits |= _.gapAfter(c_end, _.byte(c_end), _.byte(c_end + 1));
                            end = c_end;
                            handled_comment = true;
                        }
                    }
                    if (!handled_comment) {
                        const res = _.uncommonToken(start, first);
                        end = start + res.len;
                        out.*[count % BATCH] = Token{
                            start: @intCast(start),
                            end: @intCast(end),
                            token: res.token,
                            traits: traits | res.traits,
                        };
                        count += 1;
                        if (count == BATCH || _.mayBeRescanned(res.token, end)) {
                            _.scanned = @intCast(end);
                            return count;
                        }
                        traits = _.gapAfter(end, _.byte(end), _.byte(end + 1));
                    }
                    if (end >= from_pos) {
                        from_pos = end;
                        is_after_token = true;
                        break;
                    }
                    const bit: u64 = (1 as u64) << @as(u6, @intCast(end % 64));
                    const neg_bit: u64 = (~bit) +% 1;
                    starts = (block.starts & neg_bit) | ((~block.is_not_name) & bit);
                    continue;
                }
                const key = bytes & FIRST_BYTES[name_len];
                const s = slotOf(key);
                const is_keyword = KEYS[s] == key;
                let tok = if (is_keyword) WORD_TOKENS[s] else TOKEN_OF_BYTE[first];
                if (is_keyword && name_len >= 8) {
                    tok = longWord(window[at..at + name_len], tok);
                }
                const tok_len = if (name_len > 1) name_len else 1;
                out.*[count % BATCH] = Token{
                    start: @intCast(start),
                    end: @intCast(start + tok_len),
                    token: tok,
                    traits: traits,
                };
                count += 1;
                if (count == BATCH) {
                    _.scanned = @intCast(start + tok_len);
                    return count;
                }
                traits = _.gapAfter(start + tok_len, window[at + tok_len], window[at + tok_len + 1]);
            }
        }
    }

    /// True if it's likely that what follows `token`, which ends at `end`, isn't made of ordinary tokens.
    fn mayBeRescanned(tok: T, end: usize): bool {
        return switch (tok) {
            .Unknown, .Eof, .TemplateHead, .CloseBrace, .Gt, .SlashEq => true,
            .Slash => _.byte(end) != ' ' && _.byte(end) != '>',
            else => false,
        };
    }

    /// Returns the token, its length and its traits.
    fn uncommonToken(*_, start: usize, c: u8): TokenScanResult {
        if (c == '"' || c == '\'') return _.scanString(start, c);
        if (c == '`') return _.scanTemplate(start);
        if (c >= '0' && c <= '9') return _.scanNumber(start);
        if (c == '.') {
            const b1 = _.byte(start + 1);
            if (b1 >= '0' && b1 <= '9') return _.scanNumber(start);
            if (b1 == '.' && _.byte(start + 2) == '.') return TokenScanResult{ token: .DotDotDot, len: 3, traits: 0 };
            return TokenScanResult{ token: .Dot, len: 1, traits: 0 };
        }
        if (c == '}') return TokenScanResult{ token: .CloseBrace, len: 1, traits: 0 };
        if (c == '>') return TokenScanResult{ token: .Gt, len: 1, traits: 0 };
        if (isNamePart(c)) return TokenScanResult{ token: .Ident, len: _.nameLen(start), traits: 0 };
        const op = _.operator(start, c);
        return TokenScanResult{ token: op.token, len: op.len, traits: 0 };
    }

    /// Returns the end of the comment at `start`, or `null` if it isn't closed.
    fn comment(*_, start: usize): usize? {
        if (start + 2 > _.src.len) return null;
        const rest = _.src[start + 2..];
        const kind: CommentKind = if (_.byte(start + 1) == '/') .Line else .Block;
        let is_first = true;
        let j = start;
        while (j > 0) {
            j -= 1;
            const b = _.src[j];
            if (b != ' ' && b != '\t') {
                is_first = b == '\n';
                break;
            }
        }
        let end: usize = 0;
        if (kind == .Line) {
            if (nl := std.mem.indexOfScalar(u8, rest, '\n')) {
                end = start + 2 + nl;
            } else {
                end = start + 2 + rest.len;
            }
        } else {
            if (close_idx := std.mem.indexOf(u8, rest, "*/")) {
                end = start + 2 + close_idx + 2;
            } else {
                _.wasted +|= @as(u32, @intCast(rest.len));
                return null;
            }
        }
        _.comments.push(Comment{
            start: @intCast(start),
            end: @intCast(end),
            kind: kind,
            is_first_on_line: is_first,
        });
        return end;
    }

    /// Drops the tokens after the current one. The next one is looked for from `from_pos` on.
    fn scanAgainFrom(*_, from_pos: u32) {
        _.last_rescan = _.at.next;
        _.len = @intCast(_.at.next);
        const prev_scanned = _.scanned;
        _.scanned = from_pos;
        if (prev_scanned != from_pos) {
            _.wasted +|= prev_scanned -| from_pos;
            while (_.comments.len() > 0) {
                const last = _.comments.slice()[_.comments.len() - 1];
                if (last.start >= from_pos) {
                    _.comments.truncate(_.comments.len() - 1);
                } else break;
            }
        }
    }

    fn goBack(*_, to: Position) {
        _.at = to;
        if (_.last_rescan >= to.next) {
            _.scanAgainFrom(to.end);
        }
    }

    /// Makes the current token longer.
    fn extendToken(*_, tok: T, end_usize: usize) {
        const end: u32 = @intCast(end_usize);
        while (_.at.end < end) {
            const next_tok = _.upcoming();
            if (next_tok.end > end || next_tok.start != _.at.end) {
                _.scanAgainFrom(_.at.end);
                _.scanned = end;
                break;
            }
            _.at.end = next_tok.end;
            _.at.next += 1;
        }
        _.at.token = tok;
        _.at.end = end;
    }

    /// Moves on to the token after `end`, which is at the end of a line.
    fn skipTo(*_, end: u32) {
        _.scanAgainFrom(_.at.end);
        _.at.end = end;
        _.at.traits |= TraitOf.MULTILINE;
        _.scanned = end;
        _.next(.Open, .Open);
    }

    fn nameLen(start: usize): usize {
        return _.stops.after_name.next(start) - start;
    }

    fn operator(start: usize, c: u8): OpResult {
        const second = _.byte(start + 1);
        const third = _.byte(start + 2);
        return switch (c) {
            '=' => if (second == '=' && third == '=') OpResult{ token: .EqEqEq, len: 3 }
                else if (second == '=') OpResult{ token: .EqEq, len: 2 }
                else if (second == '>') OpResult{ token: .Arrow, len: 2 }
                else OpResult{ token: .Eq, len: 1 },
            '!' => if (second == '=' && third == '=') OpResult{ token: .BangEqEq, len: 3 }
                else if (second == '=') OpResult{ token: .BangEq, len: 2 }
                else OpResult{ token: .Bang, len: 1 },
            '?' => if (second == '?' && third == '=') OpResult{ token: .QuestionQuestionEq, len: 3 }
                else if (second == '?') OpResult{ token: .QuestionQuestion, len: 2 }
                else if (second == '.' && !isAsciiDigit(third)) OpResult{ token: .QuestionDot, len: 2 }
                else OpResult{ token: .Question, len: 1 },
            '&' => if (second == '&' && third == '=') OpResult{ token: .AmpAmpEq, len: 3 }
                else if (second == '&') OpResult{ token: .AmpAmp, len: 2 }
                else if (second == '=') OpResult{ token: .AmpEq, len: 2 }
                else OpResult{ token: .Amp, len: 1 },
            '|' => if (second == '|' && third == '=') OpResult{ token: .BarBarEq, len: 3 }
                else if (second == '|') OpResult{ token: .BarBar, len: 2 }
                else if (second == '=') OpResult{ token: .BarEq, len: 2 }
                else OpResult{ token: .Bar, len: 1 },
            '<' => if (second == '!' && third == '-') OpResult{ token: .Unknown, len: 1 }
                else if (second == '<' && third == '=') OpResult{ token: .ShlEq, len: 3 }
                else if (second == '<') OpResult{ token: .Shl, len: 2 }
                else if (second == '=') OpResult{ token: .LtEq, len: 2 }
                else OpResult{ token: .Lt, len: 1 },
            '+' => if (second == '+') OpResult{ token: .PlusPlus, len: 2 }
                else if (second == '=') OpResult{ token: .PlusEq, len: 2 }
                else OpResult{ token: .Plus, len: 1 },
            '-' => if (second == '-' && third == '>') OpResult{ token: .Unknown, len: 1 }
                else if (second == '-') OpResult{ token: .MinusMinus, len: 2 }
                else if (second == '=') OpResult{ token: .MinusEq, len: 2 }
                else OpResult{ token: .Minus, len: 1 },
            '*' => if (second == '*' && third == '=') OpResult{ token: .StarStarEq, len: 3 }
                else if (second == '*') OpResult{ token: .StarStar, len: 2 }
                else if (second == '=') OpResult{ token: .StarEq, len: 2 }
                else OpResult{ token: .Star, len: 1 },
            '/' => if (second == '*') OpResult{ token: .Unknown, len: 1 }
                else if (second == '=') OpResult{ token: .SlashEq, len: 2 }
                else OpResult{ token: .Slash, len: 1 },
            '%' => if (second == '=') OpResult{ token: .PercentEq, len: 2 }
                else OpResult{ token: .Percent, len: 1 },
            '^' => if (second == '=') OpResult{ token: .CaretEq, len: 2 }
                else OpResult{ token: .Caret, len: 1 },
            '#' => if ((second >= 'a' && second <= 'z') || (second >= 'A' && second <= 'Z') || second == '_' || second == '$')
                    OpResult{ token: .PrivateName, len: 1 + _.nameLen(start + 1) }
                else OpResult{ token: .Unknown, len: 1 },
            else => if (start >= _.src.len) OpResult{ token: .Eof, len: 0 }
                else OpResult{ token: .Unknown, len: 1 },
        };
    }

    /// At a `>` in an expression.
    fn rescanGreaterThan(*_) {
        const start: usize = @intCast(_.at.start);
        const b1 = _.byte(start + 1);
        const b2 = _.byte(start + 2);
        const b3 = _.byte(start + 3);
        let tok: T = .Gt;
        let len: usize = 1;
        if (b1 == '>' && b2 == '>' && b3 == '=') { tok = .UShrEq; len = 4; }
        else if (b1 == '>' && b2 == '>') { tok = .UShr; len = 3; }
        else if (b1 == '>' && b2 == '=') { tok = .ShrEq; len = 3; }
        else if (b1 == '>') { tok = .Shr; len = 2; }
        else if (b1 == '=') { tok = .GtEq; len = 2; }
        _.extendToken(tok, start + len);
    }

    fn digits(start_i: usize, radix_kind: u8): usize? {
        let i = start_i;
        if (!matchesDigit(_.byte(i), radix_kind)) return null;
        while (true) {
            i += 1;
            const c = _.byte(i);
            if (c == '_' && matchesDigit(_.byte(i + 1), radix_kind)) {
                i += 1;
            } else if (matchesDigit(c, radix_kind)) {
                // continue
            } else {
                return i;
            }
        }
    }

    fn scanNumber(start: usize): TokenScanResult {
        const res_opt = _.numberEnd(start);
        if (res_opt == null) return TokenScanResult{ token: .Unknown, len: 1, traits: 0 };
        const res = res_opt.?;
        if (isNamePart(_.byte(res.end))) return TokenScanResult{ token: .Unknown, len: 1, traits: 0 };
        const text = if (start <= res.end && res.end <= _.src.len) _.src[start..res.end] else "";
        let all_digits = true;
        for (ch of text) { if (!isAsciiDigit(ch)) { all_digits = false; break; } }
        const is_plain = all_digits || (res.token == .Num && isCanonicalTrimmedNumber(text));
        return TokenScanResult{
            token: res.token,
            len: res.end - start,
            traits: if (is_plain) 0 else TraitOf.UNUSUAL,
        };
    }

    fn numberEnd(start: usize): NumEndResult? {
        const b0 = _.byte(start);
        const b1 = _.byte(start + 1);
        let i = start;
        if (b0 == '0' && (b1 == 'x' || b1 == 'X')) {
            if (end := _.digits(start + 2, 16)) return integerToken(_.byte(end), end);
            return null;
        }
        if (b0 == '0' && (b1 == 'o' || b1 == 'O')) {
            if (end := _.digits(start + 2, 8)) return integerToken(_.byte(end), end);
            return null;
        }
        if (b0 == '0' && (b1 == 'b' || b1 == 'B')) {
            if (end := _.digits(start + 2, 2)) return integerToken(_.byte(end), end);
            return null;
        }
        if (b0 == '0' && (isAsciiDigit(b1) || b1 == '_')) return null;
        if (b0 != '.') {
            const d_opt = _.digits(start, 10);
            if (d_opt == null) return null;
            i = d_opt.?;
            const after = _.byte(i);
            if (after != '.' && after != 'e' && after != 'E') {
                return integerToken(after, i);
            }
        }
        if (_.byte(i) == '.') {
            if (frac_end := _.digits(i + 1, 10)) { i = frac_end; } else { i = i + 1; }
        }
        const exp_c = _.byte(i);
        if (exp_c == 'e' || exp_c == 'E') {
            const sign_c = _.byte(i + 1);
            const sign: usize = if (sign_c == '+' || sign_c == '-') 1 else 0;
            const exp_opt = _.digits(i + 1 + sign, 10);
            if (exp_opt == null) return null;
            i = exp_opt.?;
        }
        return NumEndResult{ token: .Num, end: i };
    }

    /// Returns the end of the escape sequence whose backslash is at `at`, if it's valid everywhere.
    fn escapeEnd(at: usize): usize? {
        const b1 = _.byte(at + 1);
        if (b1 == '0' && !isAsciiDigit(_.byte(at + 2))) return at + 2;
        if ((b1 >= '0' && b1 <= '9') || b1 < 0x20) return null;
        if (b1 == 'x') return _.hexRun(at + 2, 2);
        if (b1 == 'u' && _.byte(at + 2) == '{') {
            let count: usize = 0;
            while (count < 6 && isAsciiHexDigit(_.byte(at + 3 + count))) : (count += 1) {}
            if (count >= 1 && count <= 5 && _.byte(at + 3 + count) == '}') return at + 4 + count;
            return null;
        }
        if (b1 == 'u') return _.hexRun(at + 2, 4);
        return at + 2;
    }

    fn hexRun(from_pos: usize, count: usize): usize? {
        let k: usize = 0;
        while (k < count) : (k += 1) {
            if (!isAsciiHexDigit(_.byte(from_pos + k))) return null;
        }
        return from_pos + count;
    }

    fn scanString(start: usize, quote: u8): TokenScanResult {
        let i = start + 1;
        let traits: u8 = 0;
        while (true) {
            i = _.stops.in_string.next(i);
            const c = _.byte(i);
            if (c == quote) return TokenScanResult{ token: .Str, len: i + 1 - start, traits: traits };
            if (c == '\\') {
                traits |= TraitOf.ESCAPE;
                if (end := _.escapeEnd(i)) { i = end; } else return TokenScanResult{ token: .Unknown, len: 1, traits: 0 };
            } else if (c < 0x20) {
                return TokenScanResult{ token: .Unknown, len: 1, traits: 0 };
            } else if (c >= 0x80) {
                i += 1;
                traits |= TraitOf.UNUSUAL;
            } else {
                i += 1;
            }
        }
    }

    /// `start` is the position of the `` ` `` or the `}`.
    fn scanTemplate(*_, start: usize): TokenScanResult {
        let i = start + 1;
        let traits: u8 = 0;
        while (true) {
            i = _.stops.in_string.next(i);
            const c = _.byte(i);
            if (c == '`') return TokenScanResult{ token: .Template, len: i + 1 - start, traits: traits };
            if (c == '$' && _.byte(i + 1) == '{') {
                return TokenScanResult{ token: .TemplateHead, len: i + 2 - start, traits: traits };
            }
            if (c == '\\') {
                if (end := _.escapeEnd(i)) {
                    i = end;
                } else {
                    if (_.byte(i + 1) != '\n') traits |= TraitOf.ESCAPE;
                    i += 1;
                }
            } else if (c == '\n') {
                traits |= TraitOf.MULTILINE;
                i += 1;
            } else if (c == '\t' || c >= 0x80) {
                i += 1;
                traits |= TraitOf.UNUSUAL;
            } else if (c < 0x20) {
                _.wasted +|= @as(u32, @intCast(i - start));
                return TokenScanResult{ token: .Unknown, len: 1, traits: 0 };
            } else {
                i += 1;
            }
        }
    }

    /// At the `}` that ends a substitution.
    fn rescanTemplate(*_) {
        _.scanAgainFrom(_.at.end);
        const res = _.scanTemplate(@as(usize, @intCast(_.at.start)));
        _.at.token = res.token;
        _.at.end = _.at.start + @as(u32, @intCast(res.len));
        _.at.traits |= res.traits;
        _.scanned = _.at.end;
    }

    /// At a `/` or `/=` that starts an expression.
    fn rescanRegex(*_) {
        const start: usize = @intCast(_.at.start);
        let i = start + 1;
        let is_in_class = false;
        _.at.token = .Unknown;
        while (true) {
            const c = _.byte(i);
            if (c < 0x20) return;
            if (c == '\\') {
                const next_c = _.byte(i + 1);
                if (next_c < 0x20) return;
                if (next_c < 0x80) i += 1;
            } else if (c >= 0x80) {
                _.at.traits |= TraitOf.UNUSUAL;
            } else if (c == '[') {
                is_in_class = true;
            } else if (c == ']') {
                is_in_class = false;
            } else if (c == '/' && !is_in_class) {
                break;
            }
            i += 1;
        }
        const end = i + 1 + _.nameLen(i + 1);
        const flags = if (i + 1 <= end && end <= _.src.len) _.src[i + 1..end] else "";
        let are_sorted = true;
        let fi: usize = 0;
        while (fi + 1 < flags.len) : (fi += 1) {
            if (flags[fi] >= flags[fi + 1]) { are_sorted = false; break; }
        }
        let are_known = true;
        for (fc of flags) {
            const ok = fc == 'd' || fc == 'g' || fc == 'i' || fc == 'm' || fc == 's' || fc == 'u' || fc == 'v' || fc == 'y';
            if (!ok) { are_known = false; break; }
        }
        const has_uv = std.mem.indexOf(u8, flags, "uv") != null;
        if (are_sorted && are_known && !has_uv) {
            _.scanAgainFrom(_.at.end);
            _.at.token = .Regex;
            _.at.end = @intCast(end);
            _.scanned = @intCast(end);
        }
    }

    /// At a word in a JSX tag, which can contain `-`.
    fn rescanJsxName(*_) {
        let end: usize = @intCast(_.at.end);
        while (_.byte(end) == '-') {
            end += 1 + _.nameLen(end + 1);
        }
        _.extendToken(.Ident, end);
    }

    /// Like `Lexer.next`, after the `=` of a JSX attribute. A string has no escapes there.
    fn nextJsxAttributeValue(*_) {
        const start: usize = @intCast(_.at.end);
        const quote = _.byte(start);
        const next_tok = _.upcoming();
        if ((quote != '"' && quote != '\'') || (next_tok.token == .Str && next_tok.traits == 0)) {
            _.next(.None, .None);
            return;
        }
        let len: usize = 0;
        if (start + 1 < _.src.len) {
            const rest = _.src[start + 1..];
            while (len < rest.len && rest[len] != quote && rest[len] >= 0x20) : (len += 1) {}
        }
        if (_.byte(start + 1 + len) == quote) {
            _.nextIs(.None, .Str, start + len + 2);
        } else {
            _.nextIs(.None, .Unknown, start + 1);
        }
        _.at.traits = TraitOf.UNUSUAL;
    }

    /// Moves on to `token`, which is directly after the current one and has no line break.
    fn nextIs(*_, before: Gap, tok: T, end: usize) {
        _.scanAgainFrom(_.at.end);
        _.leaveToken(before, .Open);
        _.at.token = tok;
        _.at.traits = 0;
        _.at.start = _.at.end;
        _.at.end = @intCast(end);
        _.scanned = _.at.end;
    }

    /// Like `Lexer.next`, between the tags of a JSX element.
    fn nextJsxChild(*_) {
        const start = _.at.end;
        const start_usize: usize = @intCast(start);
        const start_b = _.byte(start_usize);
        if (start_b == '\n' || start_b == '{' || start_b == '<') {
            const next_tok = _.upcoming();
            if ((next_tok.token == .OpenBrace || next_tok.token == .Lt)
                && (next_tok.traits & TraitOf.COMMENT_BEFORE) == 0)
            {
                if (next_tok.start == start) {
                    _.next(.None, .Open);
                    _.at.traits = 0;
                } else {
                    _.leaveToken(.None, .Open);
                    _.at.token = .JsxText;
                    _.at.traits = TraitOf.MULTILINE;
                    _.at.start = start;
                    _.at.end = next_tok.start;
                }
                return;
            }
        }
        _.nextIs(.None, .Unknown, start_usize);
        let i: usize = start_usize;
        while (true) {
            const c = _.byte(i);
            if ((c == '{' || c == '<') && i > start_usize) break;
            if (c == '\n') {
                _.at.traits = TraitOf.MULTILINE;
            } else if (c == '\t') {
                // ok
            } else if (c == '{' || c == '<' || c == '>' || c == '}' || c < 0x20) {
                return;
            }
            i += 1;
        }
        _.at.token = .JsxText;
        _.at.end = @intCast(i);
        _.scanned = @intCast(i);
    }
}

fn matchesDigit(c: u8, radix_kind: u8): bool {
    return switch (radix_kind) {
        16 => isAsciiHexDigit(c),
        8 => isOctalDigit(c),
        2 => isBinaryDigit(c),
        else => isAsciiDigit(c),
    };
}

fn integerToken(after: u8, end: usize): NumEndResult {
    return if (after == 'n') NumEndResult{ token: .BigInt, end: end + 1 }
        else NumEndResult{ token: .Num, end: end };
}
