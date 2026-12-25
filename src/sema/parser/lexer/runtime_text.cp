// Source: bun-v1.5.0 src/sema/parser/lexer/runtime_text.rs | Eco: standalone
//! Runtime-compatible lexer text decoding: WTF-8/ill-formed UTF-8 handling,
//! HTML comment gating, template raw text normalization, and JSX attribute text.

pub type Atom = u32;
pub const ATOM_NONE: Atom = 0;

pub enum Token: u8 { TemplateHead, TemplateMiddle, NoSubstitutionTemplate, TemplateTail, Other }
pub enum Rejection: u8 { UnexpectedCharacter }
pub struct DecodedCp { cp: u32 = 0xFFFD, width: usize = 1 }
pub struct FlaggedError { code: u32 = 0, start: u32 = 0, end: u32 = 0 }

pub struct ByteBuf {
    ptr: ([*]u8!)? = null, len_val: usize = 0, cap_val: usize = 0,

    static fn init(): ByteBuf { return ByteBuf{}; }
    fn slice(): []const u8 { if (p := _.ptr) return unsafe { p[0.._.len_val] }; return ""; }
    fn clear(*_) { _.len_val = 0; }

    fn reserve(*_, extra: usize) {
        const need = _.len_val + extra;
        if (need <= _.cap_val) return;
        let nc: usize = if (_.cap_val == 0) 16 else _.cap_val * 2;
        while (nc < need) nc *= 2;
        unsafe {
            const mem = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM") else std.heap.c_allocator.alloc(u8, nc) catch @panic("OOM");
            _.ptr = mem.ptr; _.cap_val = mem.len;
        }
    }
    fn push(*_, b: u8) { _.reserve(1); unsafe { _.ptr.?[_.len_val] = b; } _.len_val += 1; }
    fn appendSlice(*_, s: []const u8) {
        if (s.len == 0) return;
        _.reserve(s.len);
        unsafe { std.mem.copyForwards(u8, _.ptr.?[_.len_val.._.len_val + s.len], s); }
        _.len_val += s.len;
    }
    ~init() { if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); } _.ptr = null; _.len_val = 0; _.cap_val = 0; } }
}

pub fn decodeAsBunRun(text: []const u8): DecodedCp {
    if (text.len == 0) return DecodedCp{ cp: 0, width: 0 };
    const n = std.unicode.utf8ByteSequenceLength(text[0]) catch return DecodedCp{ cp: 0xFFFD, width: 1 };
    if (n > text.len) return DecodedCp{ cp: 0xFFFD, width: 1 };
    const cp = std.unicode.utf8Decode(text[0..n]) catch return DecodedCp{ cp: 0xFFFD, width: 1 };
    return DecodedCp{ cp: cp as u32, width: n };
}

pub fn pushCodepointWtf8(decoded: *ByteBuf, cp: u32) {
    let buf: [4]u8 = [0, 0, 0, 0];
    if (cp <= 0x7F) { decoded.push(cp as u8); }
    else if (cp <= 0x7FF) { buf[0] = (0xC0 | (cp >> 6)) as u8; buf[1] = (0x80 | (cp & 0x3F)) as u8; decoded.appendSlice(buf[0..2]); }
    else if (cp <= 0xFFFF) { buf[0] = (0xE0 | (cp >> 12)) as u8; buf[1] = (0x80 | ((cp >> 6) & 0x3F)) as u8; buf[2] = (0x80 | (cp & 0x3F)) as u8; decoded.appendSlice(buf[0..3]); }
    else if (cp <= 0x10_FFFF) { buf[0] = (0xF0 | (cp >> 18)) as u8; buf[1] = (0x80 | ((cp >> 12) & 0x3F)) as u8; buf[2] = (0x80 | ((cp >> 6) & 0x3F)) as u8; buf[3] = (0x80 | (cp & 0x3F)) as u8; decoded.appendSlice(buf[0..4]); }
}

pub fn pushAsBunRun(text: []const u8, decoded: *ByteBuf) {
    let i: usize = 0;
    while (i < text.len) {
        const d = decodeAsBunRun(text[i..]);
        if (d.width == 0) break;
        pushCodepointWtf8(decoded, d.cp);
        i += d.width;
    }
}

pub fn readAsBunRun(text: []const u8): ByteBuf {
    let decoded = ByteBuf.init();
    pushAsBunRun(text, *decoded);
    return move decoded;
}

fn isWsSingle(c: i32): bool { return c == ' ' || c == '\t' || c == 0x0B || c == 0x0C || c == 0xA0 || c == 0xFEFF; }
fn isWs(c: i32): bool { return isWsSingle(c) || c == '\n' || c == '\r' || c == 0x2028 || c == 0x2029; }
fn isAscii(s: []const u8): bool { for (b of s) { if (b >= 0x80) return false; } return true; }

pub const AtomFromSourceFn = *const fn (*!?, []const u8, usize, usize) Atom;
pub const AtomNotInSourceFn = *const fn (*!?, []const u8, []const u8) Atom;
pub const ErrorFn = *const fn (*!?, Rejection, u32, usize, usize) bool;
pub const DecodeJsxFn = *const fn (*!?, []const u8, *ByteBuf) void;

pub struct RuntimeLexer {
    src: []const u8 = "", start: u32 = 0, end: u32 = 0,
    token: Token = .Other, atom: Atom = ATOM_NONE,
    is_script: bool = false, compiles: bool = false, is_ecmascript: bool = false, decodes_ill_formed_text: bool = false,
    buffer: ByteBuf = ByteBuf.init(),
    flag_ptr: ([*]FlaggedError!)? = null, flag_len: usize = 0, flag_cap: usize = 0,
    host_ctx: *!? = null, atom_from_source_fn: AtomFromSourceFn? = null,
    atom_not_in_source_fn: AtomNotInSourceFn? = null, error_fn: ErrorFn? = null, decode_jsx_fn: DecodeJsxFn? = null,

    fn text(): []const u8 { const s = _.start as usize; const e = _.end as usize; return if (s <= e && e <= _.src.len) _.src[s..e] else ""; }
    fn readsHtmlComments(): bool { return _.is_script || _.compiles; }
    fn isWhiteSpaceBetweenTokens(c: i32): bool { return if (_.decodes_ill_formed_text) isWs(c) else isWsSingle(c); }
    fn htmlOpenError(*_, pos: usize): bool {
        const end = pos + 4;
        if (_.is_ecmascript) {
            if (_.flag_len == _.flag_cap) {
                const nc: usize = if (_.flag_cap == 0) 4 else _.flag_cap * 2;
                unsafe {
                    const mem = if (p := _.flag_ptr) std.heap.c_allocator.realloc(p[0.._.flag_cap], nc) catch @panic("OOM") else std.heap.c_allocator.alloc(FlaggedError, nc) catch @panic("OOM");
                    _.flag_ptr = mem.ptr; _.flag_cap = mem.len;
                }
            }
            unsafe { _.flag_ptr.?[_.flag_len] = FlaggedError{ code: 1127, start: pos as u32, end: end as u32 }; }
            _.flag_len += 1; return true;
        }
        if (f := _.error_fn) return f(_.host_ctx, .UnexpectedCharacter, 1127, pos, end);
        return false;
    }
    fn decodeEscapedByte(at: usize): DecodedCp {
        if (!_.decodes_ill_formed_text) return DecodedCp{ cp: 0xFFFD, width: 1 };
        return decodeAsBunRun(if (at < _.src.len) _.src[at..] else "");
    }
    fn pushWritten(written: []const u8, out: *ByteBuf) {
        if (_.decodes_ill_formed_text && !isAscii(written) && !std.unicode.utf8ValidateSlice(written)) pushAsBunRun(written, out);
        else out.appendSlice(written);
    }

    fn atomOfWritten(*_, start: usize, end: usize, is_well_formed: bool): Atom {
        if (_.decodes_ill_formed_text && !is_well_formed) {
            let read = readAsBunRun(if (start <= end && end <= _.src.len) _.src[start..end] else "");
            if (f := _.atom_not_in_source_fn) return f(_.host_ctx, _.src, read.slice());
            return ATOM_NONE;
        }
        if (f := _.atom_from_source_fn) return f(_.host_ctx, _.src, start, end);
        return ATOM_NONE;
    }

    fn templateRaw(*_): Atom {
        const tok_text = _.text();
        const closer_len: usize = switch (_.token) {
            .TemplateHead, .TemplateMiddle => 2,
            .NoSubstitutionTemplate, .TemplateTail => if (tok_text.len > 0 && tok_text[tok_text.len - 1] == '`') 1 else 0,
            .Other => return ATOM_NONE,
        };
        const end_pos = if (tok_text.len > closer_len) tok_text.len - closer_len else 0;
        const piece = if (end_pos >= 1) tok_text[1..end_pos] else "";
        if (std.mem.indexOfAny(u8, piece, "\\\r") == null) return _.atom;
        _.buffer.clear();
        let rest = piece;
        while (at := std.mem.indexOfScalar(u8, rest, '\r')) {
            _.pushWritten(rest[0..at], *_.buffer);
            _.buffer.push('\n');
            rest = rest[at + 1..];
            if (rest.len > 0 && rest[0] == '\n') rest = rest[1..];
        }
        _.pushWritten(rest, *_.buffer);
        if (f := _.atom_not_in_source_fn) return f(_.host_ctx, _.src, _.buffer.slice());
        return ATOM_NONE;
    }

    fn jsxAttributeText(*_): Atom {
        const tok = _.text();
        const after = if (tok.len >= 1) tok[1..] else "";
        const written = if (after.len > 0 && tok.len >= 1 && after[after.len - 1] == tok[0]) after[0..after.len - 1] else after;
        let needs_decode = false;
        for (b of written) { if (b == '&' || b >= 0x80) { needs_decode = true; break; } }
        if (needs_decode) {
            let decoded = ByteBuf.init();
            if (f := _.decode_jsx_fn) {
                if (std.unicode.utf8ValidateSlice(written)) f(_.host_ctx, written, *decoded);
                else { let read = readAsBunRun(written); f(_.host_ctx, read.slice(), *decoded); }
            } else decoded.appendSlice(written);
            if (af := _.atom_not_in_source_fn) return af(_.host_ctx, _.src, decoded.slice());
            return ATOM_NONE;
        }
        if (std.mem.indexOfScalar(u8, written, '\\') == null) return _.atom;
        const begin = (_.start as usize) + 1;
        if (af := _.atom_from_source_fn) return af(_.host_ctx, _.src, begin, begin + written.len);
        return ATOM_NONE;
    }

    ~init() { if (p := _.flag_ptr) { unsafe { std.heap.c_allocator.free(p[0.._.flag_cap]); } _.flag_ptr = null; _.flag_len = 0; _.flag_cap = 0; } }
}
