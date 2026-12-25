// Source: bun-v1.5.0 src/runtime/webcore/url_pattern/parser.rs | Eco: standalone

//! <https://urlpattern.spec.whatwg.org/#pattern-strings>

pub const FULL_WILDCARD_REGEXP: string = ".*";
pub const MAX_STRING_LENGTH: usize = 0x7FFF_FFFF;
pub const INLINE_PARTS_CAP: usize = 8;
pub const INLINE_TEXT_CAP: usize = 128;
pub const INLINE_TOKEN_CAP: usize = 64;

pub const MSG_REQUIRED_TOKEN_NULL: string = "Null token was produced when consuming a required token.";
pub const MSG_DUPLICATE_NAME: string = "Duplicate name token produced when adding to parser part list.";

pub type BunStringHandle = *!?;

pub err PatternError {
    OutOfMemory,
    TypeError,
    CanonicalizeFailed,
}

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

pub enum EncodingKind: u8 {
    Protocol = 0,
    Username = 1,
    Password = 2,
    Hostname = 3,
    IPv6Hostname = 4,
    Port = 5,
    Pathname = 6,
    OpaquePathname = 7,
    Search = 8,
    Hash = 9,
}

pub enum PartKind: u8 {
    FixedText = 0,
    Regexp = 1,
    SegmentWildcard = 2,
    FullWildcard = 3,
}

pub enum Modifier: u8 {
    None = 0,
    Optional = 1,
    ZeroOrMore = 2,
    OneOrMore = 3,

    fn asBytes(): string {
        return switch (_) {
            .None => "",
            .Optional => "?",
            .ZeroOrMore => "*",
            .OneOrMore => "+",
        };
    }
}

pub struct Range {
    start: usize = 0,
    end: usize = 0,

    static fn empty(): Range {
        return Range{ start: 0, end: 0 };
    }

    static fn from(start: usize, end: usize): Range {
        return Range{ start: start, end: end };
    }

    fn isEmpty(): bool {
        return _.start >= _.end;
    }

    fn len(): usize {
        if (_.end <= _.start) return 0;
        return _.end - _.start;
    }

    fn take(*_): Range {
        const prev = Range{ start: _.start, end: _.end };
        _.start = 0;
        _.end = 0;
        return prev;
    }
}

pub struct Options {
    /// What the delimiter code point makes.
    segment_wildcard_regexp: string = "[^]+?",
    prefix: u8? = null,
    ignore_case: bool = false,

    static fn defaultOptions(): Options {
        return Options{
            segment_wildcard_regexp: "[^]+?",
            prefix: null,
            ignore_case: false,
        };
    }

    static fn hostname(): Options {
        return Options{
            segment_wildcard_regexp: "[^\\.]+?",
            prefix: null,
            ignore_case: false,
        };
    }

    static fn pathname(): Options {
        return Options{
            segment_wildcard_regexp: "[^\\/]+?",
            prefix: '/',
            ignore_case: false,
        };
    }

    fn withIgnoreCase(ignore_case: bool): Options {
        return Options{
            segment_wildcard_regexp: _.segment_wildcard_regexp,
            prefix: _.prefix,
            ignore_case: ignore_case,
        };
    }
}

pub struct Part {
    kind: PartKind = PartKind.FixedText,
    /// In `Parts.text` for `FixedText` and `Regexp`.
    value: Range = Range{},
    modifier: Modifier = Modifier.None,
    /// In the input. Empty for fixed text and for a group that is numbered.
    name: Range = Range{},
    /// In `Parts.text`, as is `suffix`.
    prefix: Range = Range{},
    suffix: Range = Range{},
}

@c pub struct Token {
    kind: u8 = 8,
    index: u32 = 0,
    value_start: u32 = 0,
    value_end: u32 = 0,

    fn tokenKind(): TokenType {
        return @enumFromInt(_.kind);
    }

    fn valueRange(): Range {
        return Range{ start: usize(_.value_start), end: usize(_.value_end) };
    }
}

@c pub struct EncodedSlice {
    ptr: ([*]const u8!)? = null,
    len: usize = 0,
    is_utf16: bool = false,

    static fn empty(): EncodedSlice {
        return EncodedSlice{};
    }

    fn isEmpty(): bool {
        return _.len == 0;
    }

    fn is16Bit(): bool {
        return _.is_utf16;
    }

    fn charAt(pos: usize): u16 {
        if (_.ptr == null || pos >= _.len) return 0;
        if (!_.is_utf16) {
            return u16(unsafe { _.ptr.?[pos] });
        }
        const lo = u16(unsafe { _.ptr.?[pos * 2] });
        const hi = u16(unsafe { _.ptr.?[pos * 2 + 1] });
        return lo | (hi << 8);
    }

    fn substring(start: usize, end: usize): EncodedSlice {
        if (_.ptr == null || start >= end || start >= _.len) return EncodedSlice{};
        const clamped = if (end > _.len) _.len else end;
        const unit_size: usize = if (_.is_utf16) 2 else 1;
        return EncodedSlice{
            ptr: unsafe { _.ptr.? + start * unit_size },
            len: clamped - start,
            is_utf16: _.is_utf16,
        };
    }

    fn eqAscii(ascii: string): bool {
        if (_.len != ascii.len) return false;
        let i: usize = 0;
        while (i < _.len) : (i += 1) {
            if (_.charAt(i) != u16(ascii[i])) return false;
        }
        return true;
    }

    fn eqSlice(other: EncodedSlice): bool {
        if (_.len != other.len) return false;
        let i: usize = 0;
        while (i < _.len) : (i += 1) {
            if (_.charAt(i) != other.charAt(i)) return false;
        }
        return true;
    }
}

@c pub struct OwnedUtf8 {
    ptr: ([*]u8!)? = null,
    len: usize = 0,
}

@c pub struct CanonicalTextResult {
    ok: bool = false,
    owned: bool = false,
    slice: EncodedSlice = EncodedSlice{},
    owner: *!? = null,
}

pub @c {
    fn Bun__URLPattern__allocBytes(cap: usize): ([*]u8!)?;
    fn Bun__URLPattern__reallocBytes(ptr: ([*]u8!)?, old_cap: usize, new_cap: usize): ([*]u8!)?;
    fn Bun__URLPattern__freeBytes(ptr: ([*]u8!)?, cap: usize);

    fn Bun__URLPattern__allocParts(cap: usize): ([*]Part!)?;
    fn Bun__URLPattern__reallocParts(ptr: ([*]Part!)?, old_cap: usize, new_cap: usize): ([*]Part!)?;
    fn Bun__URLPattern__freeParts(ptr: ([*]Part!)?, cap: usize);

    fn Bun__URLPattern__allocTokens(cap: usize): ([*]Token!)?;
    fn Bun__URLPattern__reallocTokens(ptr: ([*]Token!)?, old_cap: usize, new_cap: usize): ([*]Token!)?;
    fn Bun__URLPattern__freeTokens(ptr: ([*]Token!)?, cap: usize);

    fn Bun__URLPattern__tokenizeInto(
        input: EncodedSlice,
        policy: u8,
        out_tokens: *([*]Token!)?!,
        out_len: *usize!,
        out_cap: *usize!,
    ): bool;

    fn Bun__URLPattern__canonicalize(encoding: u8, input: EncodedSlice): CanonicalTextResult;
    fn Bun__URLPattern__freeCanonicalOwner(owner: *!?);
    fn Bun__URLPattern__encodedToUtf8(input: EncodedSlice): OwnedUtf8;
    fn Bun__URLPattern__cloneUtf8String(ptr: ([*]const u8!)?, len: usize): BunStringHandle;
    fn Bun__URLPattern__isValidNameCodePoint(cp: u32, is_first: bool): bool;
}

/// Small-buffer-optimized byte buffer (`SmallVec<[u8; 128]>`) with deterministic RAII cleanup.
pub struct ByteBuf128 {
    inline_buf: [INLINE_TEXT_CAP]u8 = [0; INLINE_TEXT_CAP],
    heap_ptr: ([*]u8!)? = null,
    len: usize = 0,
    cap: usize = INLINE_TEXT_CAP,

    fn tryReserve(*_, additional: usize): bool {
        if (additional > MAX_STRING_LENGTH || _.len > MAX_STRING_LENGTH - additional) return false;
        const needed = _.len + additional;
        if (needed <= _.cap) return true;
        let new_cap = _.cap * 2;
        while (new_cap < needed) {
            new_cap *= 2;
        }
        if (hp := _.heap_ptr) {
            const next = unsafe { Bun__URLPattern__reallocBytes(hp, _.cap, new_cap) };
            if (next == null) return false;
            _.heap_ptr = next;
            _.cap = new_cap;
            return true;
        }
        const next = unsafe { Bun__URLPattern__allocBytes(new_cap) };
        if (next == null) return false;
        let p = next.?;
        let i: usize = 0;
        while (i < _.len) : (i += 1) {
            unsafe { p[i] = _.inline_buf[i]; }
        }
        _.heap_ptr = p;
        _.cap = new_cap;
        return true;
    }

    fn push(*_, byte: u8): bool {
        if (!_.tryReserve(1)) return false;
        if (_.heap_ptr != null) {
            let hp = _.heap_ptr.?;
            unsafe { hp[_.len] = byte; }
        } else {
            _.inline_buf[_.len] = byte;
        }
        _.len += 1;
        return true;
    }

    fn extendSlice(*_, bytes: string): bool {
        if (bytes.len == 0) return true;
        if (!_.tryReserve(bytes.len)) return false;
        if (_.heap_ptr != null) {
            let hp = _.heap_ptr.?;
            let i: usize = 0;
            while (i < bytes.len) : (i += 1) {
                unsafe { hp[_.len + i] = bytes[i]; }
            }
        } else {
            let i: usize = 0;
            while (i < bytes.len) : (i += 1) {
                _.inline_buf[_.len + i] = bytes[i];
            }
        }
        _.len += bytes.len;
        return true;
    }

    fn slice(): []const u8 {
        if (_.len == 0) return "";
        if (hp := _.heap_ptr) {
            return unsafe { hp[0.._.len] };
        }
        return _.inline_buf[0.._.len];
    }

    fn sliceRange(r: Range): []const u8 {
        if (r.isEmpty() || r.start >= _.len) return "";
        const end = if (r.end > _.len) _.len else r.end;
        if (hp := _.heap_ptr) {
            return unsafe { hp[r.start..end] };
        }
        return _.inline_buf[r.start..end];
    }

    ~init() {
        if (hp := _.heap_ptr) {
            if (_.cap > 0) {
                unsafe { Bun__URLPattern__freeBytes(hp, _.cap); }
            }
        }
        _.heap_ptr = null;
        _.len = 0;
        _.cap = INLINE_TEXT_CAP;
    }
}

/// Small-buffer-optimized `Part` list (`SmallVec<[Part; 8]>`) with deterministic RAII cleanup.
pub struct PartList {
    inline_buf: [INLINE_PARTS_CAP]Part = [Part{}; INLINE_PARTS_CAP],
    heap_ptr: ([*]Part!)? = null,
    len: usize = 0,
    cap: usize = INLINE_PARTS_CAP,

    fn push(*_, part: Part): bool {
        if (_.len >= _.cap) {
            const new_cap = _.cap * 2;
            if (hp := _.heap_ptr) {
                const next = unsafe { Bun__URLPattern__reallocParts(hp, _.cap, new_cap) };
                if (next == null) return false;
                _.heap_ptr = next;
                _.cap = new_cap;
            } else {
                const next = unsafe { Bun__URLPattern__allocParts(new_cap) };
                if (next == null) return false;
                let p = next.?;
                let i: usize = 0;
                while (i < _.len) : (i += 1) {
                    unsafe { p[i] = _.inline_buf[i]; }
                }
                _.heap_ptr = p;
                _.cap = new_cap;
            }
        }
        if (_.heap_ptr != null) {
            let hp = _.heap_ptr.?;
            unsafe { hp[_.len] = part; }
        } else {
            _.inline_buf[_.len] = part;
        }
        _.len += 1;
        return true;
    }

    fn get(idx: usize): Part {
        if (hp := _.heap_ptr) {
            return unsafe { hp[idx] };
        }
        return _.inline_buf[idx];
    }

    ~init() {
        if (hp := _.heap_ptr) {
            if (_.cap > 0) {
                unsafe { Bun__URLPattern__freeParts(hp, _.cap); }
            }
        }
        _.heap_ptr = null;
        _.len = 0;
        _.cap = INLINE_PARTS_CAP;
    }
}

/// Owned token buffer returned by tokenizer FFI, deterministically released via `~init()`.
struct OwnedTokens {
    ptr: ([*]Token!)? = null,
    len: usize = 0,
    cap: usize = 0,

    fn get(idx: usize): Token? {
        if (idx >= _.len) return null;
        if (p := _.ptr) {
            return unsafe { p[idx] };
        }
        return null;
    }

    ~init() {
        if (p := _.ptr) {
            if (_.cap > 0) {
                unsafe { Bun__URLPattern__freeTokens(p, _.cap); }
            }
        }
        _.ptr = null;
        _.len = 0;
        _.cap = 0;
    }
}

fn isRegexpSyntax(byte: u8): bool {
    return switch (byte) {
        '.', '+', '*', '?', '^', '$', '{', '}', '(', ')', '[', ']', '|', '/', '\\' => true,
        else => false,
    };
}

fn isPatternSyntax(byte: u8): bool {
    return switch (byte) {
        '+', '*', '?', ':', '(', ')', '\\', '{', '}' => true,
        else => false,
    };
}

/// A string being built. Once it is too long, or there is no memory for it, what is appended is dropped.
struct Builder {
    utf8: ByteBuf128 = ByteBuf128{},
    /// In code units of the string that it becomes.
    remaining_length: usize = MAX_STRING_LENGTH,
    has_overflowed: bool = false,

    static fn create(): Builder {
        return Builder{
            utf8: ByteBuf128{},
            remaining_length: MAX_STRING_LENGTH,
            has_overflowed: false,
        };
    }

    fn reserve(*_, length: usize, utf8_length: usize): bool {
        if (_.has_overflowed || length > _.remaining_length || !_.utf8.tryReserve(utf8_length)) {
            _.has_overflowed = true;
            _.remaining_length = if (length >= _.remaining_length) 0 else _.remaining_length - length;
            return false;
        }
        _.remaining_length -= length;
        return true;
    }

    fn appendOne(*_, piece: string) {
        if (_.reserve(piece.len, piece.len)) {
            * = _.utf8.extendSlice(piece);
        }
    }

    fn append2(*_, a: string, b: string) {
        _.appendOne(a);
        _.appendOne(b);
    }

    fn append3(*_, a: string, b: string, c: string) {
        _.appendOne(a);
        _.appendOne(b);
        _.appendOne(c);
    }

    fn append4(*_, a: string, b: string, c: string, d: string) {
        _.appendOne(a);
        _.appendOne(b);
        _.appendOne(c);
        _.appendOne(d);
    }

    fn append5(*_, a: string, b: string, c: string, d: string, e: string) {
        _.appendOne(a);
        _.appendOne(b);
        _.appendOne(c);
        _.appendOne(d);
        _.appendOne(e);
    }

    fn appendName(*_, name: EncodedSlice) {
        const raw = unsafe { Bun__URLPattern__encodedToUtf8(name) };
        defer {
            if (p := raw.ptr) {
                unsafe { Bun__URLPattern__freeBytes(p, raw.len); }
            }
        }
        if (raw.len == 0) return;
        if (_.reserve(name.len, raw.len)) {
            if (p := raw.ptr) {
                * = _.utf8.extendSlice(unsafe { p[0..raw.len] });
            }
        }
    }

    /// <https://urlpattern.spec.whatwg.org/#escape-a-regexp-string>
    fn appendEscapedRegexp(*_, ascii: string) {
        let extra: usize = 0;
        let i: usize = 0;
        while (i < ascii.len) : (i += 1) {
            if (isRegexpSyntax(ascii[i])) extra += 1;
        }
        const total = ascii.len + extra;
        if (!_.reserve(total, total)) return;
        i = 0;
        while (i < ascii.len) : (i += 1) {
            const b = ascii[i];
            if (isRegexpSyntax(b)) {
                * = _.utf8.push('\\');
            }
            * = _.utf8.push(b);
        }
    }

    /// <https://urlpattern.spec.whatwg.org/#escape-a-pattern-string>
    fn appendEscapedPattern(*_, ascii: string) {
        let extra: usize = 0;
        let i: usize = 0;
        while (i < ascii.len) : (i += 1) {
            if (isPatternSyntax(ascii[i])) extra += 1;
        }
        const total = ascii.len + extra;
        if (!_.reserve(total, total)) return;
        i = 0;
        while (i < ascii.len) : (i += 1) {
            const b = ascii[i];
            if (isPatternSyntax(b)) {
                * = _.utf8.push('\\');
            }
            * = _.utf8.push(b);
        }
    }

    fn finish(): BunStringHandle! {
        if (_.has_overflowed) {
            return PatternError.OutOfMemory;
        }
        const s = _.utf8.slice();
        const handle = unsafe { Bun__URLPattern__cloneUtf8String(s.ptr, s.len) };
        if (handle == null) {
            return PatternError.OutOfMemory;
        }
        return handle;
    }
}

pub fn escapePatternString(ascii: string): BunStringHandle! {
    let result = Builder.create();
    result.appendEscapedPattern(ascii);
    return result.finish();
}

struct ParserState {
    tokens: OwnedTokens = OwnedTokens{},
    index: usize = 0,
    encoding: EncodingKind = EncodingKind.Pathname,
    pending_fixed_value: Range = Range{},
    error_message: string = "",

    fn tokenValue(parts: Parts, tok: Token): EncodedSlice {
        return parts.inputAt(tok.valueRange());
    }

    fn addCanonicalText(*_, parts: *Parts, fixed_text: Range): Range! {
        if (fixed_text.isEmpty() || fixed_text.end > _.tokens.len) {
            const empty_canon = unsafe { Bun__URLPattern__canonicalize(u8(_.encoding), EncodedSlice.empty()) };
            if (!empty_canon.ok) return PatternError.CanonicalizeFailed;
            defer {
                if (empty_canon.owned && empty_canon.owner != null) {
                    unsafe { Bun__URLPattern__freeCanonicalOwner(empty_canon.owner); }
                }
            }
            return parts.addText(empty_canon.slice);
        }

        const first_opt = _.tokens.get(fixed_text.start);
        const last_opt = _.tokens.get(fixed_text.end - 1);
        if (first_opt == null || last_opt == null) {
            return Range.empty();
        }
        const first = first_opt.?;
        const last = last_opt.?;

        let all_plain_char: bool = true;
        let idx: usize = fixed_text.start + 1;
        while (idx < fixed_text.end) : (idx += 1) {
            if (t := _.tokens.get(idx)) {
                if (t.tokenKind() != TokenType.Char) {
                    all_plain_char = false;
                    break;
                }
            }
        }

        if (all_plain_char) {
            const span = Range.from(usize(first.value_start), usize(last.value_end));
            const canon = unsafe { Bun__URLPattern__canonicalize(u8(_.encoding), parts.inputAt(span)) };
            if (!canon.ok) return PatternError.CanonicalizeFailed;
            defer {
                if (canon.owned && canon.owner != null) {
                    unsafe { Bun__URLPattern__freeCanonicalOwner(canon.owner); }
                }
            }
            return parts.addText(canon.slice);
        }

        // Concatenate Char / EscapedChar slices (ASCII or UTF-16).
        let concat_buf = ByteBuf128{};
        const is_16 = parts.input.is16Bit();
        let count_units: usize = 0;
        idx = fixed_text.start;
        while (idx < fixed_text.end) : (idx += 1) {
            if (t := _.tokens.get(idx)) {
                const k = t.tokenKind();
                if (k == TokenType.Char || k == TokenType.EscapedChar) {
                    const seg = parts.inputAt(t.valueRange());
                    let j: usize = 0;
                    while (j < seg.len) : (j += 1) {
                        const unit = seg.charAt(j);
                        if (is_16) {
                            if (!concat_buf.push(u8(unit & 0xFF)) || !concat_buf.push(u8((unit >> 8) & 0xFF))) {
                                return PatternError.OutOfMemory;
                            }
                        } else {
                            if (!concat_buf.push(u8(unit & 0xFF))) {
                                return PatternError.OutOfMemory;
                            }
                        }
                        count_units += 1;
                    }
                }
            }
        }
        const s = concat_buf.slice();
        const combined = EncodedSlice{ ptr: s.ptr, len: count_units, is_utf16: is_16 };
        const canon = unsafe { Bun__URLPattern__canonicalize(u8(_.encoding), combined) };
        if (!canon.ok) return PatternError.CanonicalizeFailed;
        defer {
            if (canon.owned && canon.owner != null) {
                unsafe { Bun__URLPattern__freeCanonicalOwner(canon.owner); }
            }
        }
        return parts.addText(canon.slice);
    }

    fn addFixedText(*_, parts: *Parts, fixed_text: Range, modifier: Modifier)! {
        if (fixed_text.isEmpty()) return;
        const val = _.addCanonicalText(parts, fixed_text)?;
        if (!parts.list.push(Part{
            kind: PartKind.FixedText,
            value: val,
            modifier: modifier,
            name: Range.empty(),
            prefix: Range.empty(),
            suffix: Range.empty(),
        })) {
            return PatternError.OutOfMemory;
        }
    }

    fn appendToPendingFixedValue(*_, fixed_text: Range) {
        if (_.pending_fixed_value.isEmpty()) {
            _.pending_fixed_value = fixed_text;
        } else if (!fixed_text.isEmpty()) {
            _.pending_fixed_value.end = fixed_text.end;
        }
    }

    fn addPendingFixedValue(*_, parts: *Parts)! {
        const pending = _.pending_fixed_value.take();
        _.addFixedText(parts, pending, Modifier.None)?;
    }

    fn tryConsume(*_, kind: TokenType): Token? {
        const tok_opt = _.tokens.get(_.index);
        if (tok := tok_opt) {
            if (tok.tokenKind() != kind) return null;
            _.index += 1;
            return tok;
        }
        return null;
    }

    fn tryConsumeRegexpOrWildcard(*_, name: Token?): Token? {
        const regexp = _.tryConsume(TokenType.Regexp);
        if (regexp == null && name == null) {
            return _.tryConsume(TokenType.Asterisk);
        }
        return regexp;
    }

    fn consumeModifier(*_, parts: Parts): Modifier {
        if (tok := _.tryConsume(TokenType.OtherModifier)) {
            if (parts.inputAt(tok.valueRange()).eqAscii("?")) {
                return Modifier.Optional;
            }
            return Modifier.OneOrMore;
        }
        if (_.tryConsume(TokenType.Asterisk) != null) {
            return Modifier.ZeroOrMore;
        }
        return Modifier.None;
    }

    fn consumeText(*_): Range {
        const start = _.index;
        while (_.tryConsume(TokenType.Char) != null || _.tryConsume(TokenType.EscapedChar) != null) {}
        return Range.from(start, _.index);
    }

    fn consumeRequired(*_, kind: TokenType)! {
        if (_.tryConsume(kind) == null) {
            _.error_message = MSG_REQUIRED_TOKEN_NULL;
            return PatternError.TypeError;
        }
    }

    /// <https://urlpattern.spec.whatwg.org/#add-a-part>
    fn addPart(
        *_,
        parts: *Parts,
        prefix: Range,
        name: Token?,
        regexp_or_wildcard: Token?,
        suffix: Range,
        modifier: Modifier,
    )! {
        const is_fixed_text = (name == null) && (regexp_or_wildcard == null);
        if (is_fixed_text && modifier == Modifier.None) {
            _.appendToPendingFixedValue(prefix);
            return;
        }
        _.addPendingFixedValue(parts)?;
        if (is_fixed_text) {
            _.addFixedText(parts, prefix, modifier)?;
            return;
        }

        let part_kind = PartKind.SegmentWildcard;
        let part_value = Range.empty();
        if (rw := regexp_or_wildcard) {
            if (rw.tokenKind() == TokenType.Asterisk) {
                part_kind = PartKind.FullWildcard;
            } else {
                const regexp_slice = parts.inputAt(rw.valueRange());
                if (regexp_slice.eqAscii(parts.options.segment_wildcard_regexp)) {
                    part_kind = PartKind.SegmentWildcard;
                } else if (regexp_slice.eqAscii(FULL_WILDCARD_REGEXP)) {
                    part_kind = PartKind.FullWildcard;
                } else {
                    part_kind = PartKind.Regexp;
                    part_value = parts.addText(regexp_slice);
                }
            }
        }

        // Numbers do not repeat, and a name does not start with a digit.
        let name_range = Range.empty();
        if (n := name) {
            name_range = n.valueRange();
            const name_slice = parts.inputAt(name_range);
            if (parts.hasDuplicateGroupName(name_slice)) {
                _.error_message = MSG_DUPLICATE_NAME;
                return PatternError.TypeError;
            }
        }

        const canon_prefix = _.addCanonicalText(parts, prefix)?;
        const canon_suffix = _.addCanonicalText(parts, suffix)?;
        if (!parts.list.push(Part{
            kind: part_kind,
            value: part_value,
            modifier: modifier,
            name: name_range,
            prefix: canon_prefix,
            suffix: canon_suffix,
        })) {
            return PatternError.OutOfMemory;
        }
    }

    fn parse(*_, parts: *Parts)! {
        while (_.index < _.tokens.len) {
            const start = _.index;
            const char_token = _.tryConsume(TokenType.Char);
            let prefix = Range.from(start, _.index);
            const name = _.tryConsume(TokenType.Name);
            const regexp_or_wildcard = _.tryConsumeRegexpOrWildcard(name);
            if (name != null || regexp_or_wildcard != null) {
                if (ct := char_token) {
                    const tok_slice = parts.inputAt(ct.valueRange());
                    let matches_opt_prefix: bool = false;
                    if (p_byte := parts.options.prefix) {
                        matches_opt_prefix = (tok_slice.len == 1) && (tok_slice.charAt(0) == u16(p_byte));
                    }
                    if (!matches_opt_prefix) {
                        _.appendToPendingFixedValue(prefix.take());
                    }
                }
                _.addPendingFixedValue(parts)?;
                const modifier = _.consumeModifier(parts.*);
                _.addPart(parts, prefix, name, regexp_or_wildcard, Range.empty(), modifier)?;
                continue;
            }

            if (char_token != null || _.tryConsume(TokenType.EscapedChar) != null) {
                _.appendToPendingFixedValue(Range.from(start, _.index));
                continue;
            }

            if (_.tryConsume(TokenType.Open) != null) {
                const open_prefix = _.consumeText();
                const open_name = _.tryConsume(TokenType.Name);
                const open_rw = _.tryConsumeRegexpOrWildcard(open_name);
                const open_suffix = _.consumeText();
                _.consumeRequired(TokenType.Close)?;
                const open_mod = _.consumeModifier(parts.*);
                _.addPart(parts, open_prefix, open_name, open_rw, open_suffix, open_mod)?;
                continue;
            }

            _.addPendingFixedValue(parts)?;
            _.consumeRequired(TokenType.End)?;
        }
    }
}

pub struct Parts {
    input: EncodedSlice = EncodedSlice{},
    options: Options = Options{},
    list: PartList = PartList{},
    /// ASCII.
    text: ByteBuf128 = ByteBuf128{},
    last_error_message: string = "",

    static fn create(input: EncodedSlice, options: Options): Parts {
        return Parts{
            input: input,
            options: options,
            list: PartList{},
            text: ByteBuf128{},
            last_error_message: "",
        };
    }

    /// <https://urlpattern.spec.whatwg.org/#parse-a-pattern-string>
    fn parse(*_, encoding: EncodingKind)! {
        let state = ParserState{
            tokens: OwnedTokens{},
            index: 0,
            encoding: encoding,
            pending_fixed_value: Range.empty(),
            error_message: "",
        };
        const ok = unsafe {
            Bun__URLPattern__tokenizeInto(
                _.input,
                u8(Policy.Strict),
                &state.tokens.ptr,
                &state.tokens.len,
                &state.tokens.cap,
            )
        };
        if (!ok) {
            return PatternError.TypeError;
        }
        state.parse(_) catch |e| {
            _.last_error_message = state.error_message;
            return e;
        };
    }

    fn inputAt(r: Range): EncodedSlice {
        return _.input.substring(r.start, r.end);
    }

    fn addText(*_, ascii: EncodedSlice): Range {
        const start = _.text.len;
        let i: usize = 0;
        while (i < ascii.len) : (i += 1) {
            const b = u8(ascii.charAt(i) & 0xFF);
            * = _.text.push(b);
        }
        return Range.from(start, _.text.len);
    }

    fn textAt(r: Range): []const u8 {
        return _.text.sliceRange(r);
    }

    fn hasDuplicateGroupName(candidate: EncodedSlice): bool {
        let i: usize = 0;
        while (i < _.list.len) : (i += 1) {
            const p = _.list.get(i);
            if (p.kind != PartKind.FixedText) {
                const other = _.inputAt(p.name);
                if (other.eqSlice(candidate)) return true;
            }
        }
        return false;
    }

    fn hasRegexpGroups(): bool {
        let i: usize = 0;
        while (i < _.list.len) : (i += 1) {
            if (_.list.get(i).kind == PartKind.Regexp) return true;
        }
        return false;
    }

    /// <https://urlpattern.spec.whatwg.org/#generate-a-regular-expression-and-name-list>
    fn toRegexp(): BunStringHandle! {
        let result = Builder.create();
        result.appendOne("^");
        let i: usize = 0;
        while (i < _.list.len) : (i += 1) {
            const part = _.list.get(i);
            const modifier = part.modifier.asBytes();
            if (part.kind == PartKind.FixedText) {
                if (part.modifier == Modifier.None) {
                    result.appendEscapedRegexp(_.textAt(part.value));
                } else {
                    result.appendOne("(?:");
                    result.appendEscapedRegexp(_.textAt(part.value));
                    result.append2(")", modifier);
                }
                continue;
            }
            const regexp = switch (part.kind) {
                .FixedText => "",
                .Regexp => _.textAt(part.value),
                .SegmentWildcard => _.options.segment_wildcard_regexp,
                .FullWildcard => FULL_WILDCARD_REGEXP,
            };
            const prefix = _.textAt(part.prefix);
            const suffix = _.textAt(part.suffix);
            const repeats = (part.modifier == Modifier.ZeroOrMore) || (part.modifier == Modifier.OneOrMore);
            if (prefix.len == 0 && suffix.len == 0) {
                if (repeats) {
                    result.append5("((?:", regexp, ")", modifier, ")");
                } else {
                    result.append4("(", regexp, ")", modifier);
                }
                continue;
            }
            result.appendOne("(?:");
            result.appendEscapedRegexp(prefix);
            if (!repeats) {
                result.append3("(", regexp, ")");
                result.appendEscapedRegexp(suffix);
                result.append2(")", modifier);
                continue;
            }
            result.append3("((?:", regexp, ")(?:");
            result.appendEscapedRegexp(suffix);
            result.appendEscapedRegexp(prefix);
            result.append3("(?:", regexp, "))*)");
            result.appendEscapedRegexp(suffix);
            result.appendOne(")");
            if (part.modifier == Modifier.ZeroOrMore) {
                result.appendOne("?");
            }
        }
        result.appendOne("$");
        return result.finish();
    }

    fn needsGrouping(part: Part, prev_opt: Part?, next_opt: Part?): bool {
        const prefix = _.textAt(part.prefix);
        let prefix_eq_opt: bool = false;
        if (opt_p := _.options.prefix) {
            prefix_eq_opt = (prefix.len == 1) && (prefix[0] == opt_p);
        }
        if (!part.suffix.isEmpty() || (prefix.len > 0 && !prefix_eq_opt)) {
            return true;
        }
        if (!part.name.isEmpty() && part.kind == PartKind.SegmentWildcard && part.modifier == Modifier.None) {
            if (nxt := next_opt) {
                if (nxt.prefix.isEmpty() && nxt.suffix.isEmpty()) {
                    let continues_name: bool = false;
                    if (nxt.kind == PartKind.FixedText) {
                        const nxt_text = _.textAt(nxt.value);
                        if (nxt_text.len > 0) {
                            continues_name = unsafe { Bun__URLPattern__isValidNameCodePoint(u32(nxt_text[0]), false) };
                        }
                    } else {
                        continues_name = nxt.name.isEmpty();
                    }
                    if (continues_name) return true;
                }
            }
        }
        if (prefix.len == 0) {
            if (opt_p := _.options.prefix) {
                if (prev := prev_opt) {
                    if (prev.kind == PartKind.FixedText) {
                        const prev_text = _.textAt(prev.value);
                        if (prev_text.len > 0 && prev_text[prev_text.len - 1] == opt_p) {
                            return true;
                        }
                    }
                }
            }
        }
        return false;
    }

    /// <https://urlpattern.spec.whatwg.org/#generate-a-pattern-string>
    fn toPatternString(): BunStringHandle! {
        let result = Builder.create();
        let prev_opt: Part? = null;
        let idx: usize = 0;
        while (idx < _.list.len) : (idx += 1) {
            const part = _.list.get(idx);
            const previous = prev_opt;
            prev_opt = part;
            const modifier = part.modifier.asBytes();
            if (part.kind == PartKind.FixedText) {
                if (part.modifier == Modifier.None) {
                    result.appendEscapedPattern(_.textAt(part.value));
                } else {
                    result.appendOne("{");
                    result.appendEscapedPattern(_.textAt(part.value));
                    result.append2("}", modifier);
                }
                continue;
            }

            const has_name = !part.name.isEmpty();
            const next_opt: Part? = if (idx + 1 < _.list.len) _.list.get(idx + 1) else null;
            const needs_group = _.needsGrouping(part, previous, next_opt);
            const suffix = _.textAt(part.suffix);
            if (needs_group) {
                result.appendOne("{");
            }
            result.appendEscapedPattern(_.textAt(part.prefix));
            if (has_name) {
                result.appendOne(":");
                result.appendName(_.inputAt(part.name));
            }
            if (part.kind == PartKind.Regexp) {
                result.append3("(", _.textAt(part.value), ")");
            } else if (part.kind == PartKind.SegmentWildcard) {
                if (!has_name) {
                    result.append3("(", _.options.segment_wildcard_regexp, ")");
                } else if (suffix.len > 0) {
                    // The spec asks whether the suffix can continue a name. WebKit asks whether it can start one.
                    if (unsafe { Bun__URLPattern__isValidNameCodePoint(u32(suffix[0]), true) }) {
                        result.appendOne("\\");
                    }
                }
            } else if (part.kind == PartKind.FullWildcard) {
                let prev_allows: bool = true;
                if (prev := previous) {
                    prev_allows = (prev.kind == PartKind.FixedText) || (prev.modifier != Modifier.None);
                }
                const is_unambiguous = !has_name && (needs_group || !part.prefix.isEmpty() || prev_allows);
                result.appendOne(if (is_unambiguous) "*" else "(.*)");
            }
            result.appendEscapedPattern(suffix);
            if (needs_group) {
                result.appendOne("}");
            }
            result.appendOne(modifier);
        }
        return result.finish();
    }
}
