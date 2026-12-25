// Source: bun-v1.5.0 src/runtime/node/MIMEType.rs | Eco: bun-only

//! `util.MIMEType` and `util.MIMEParams`: <https://mimesniff.spec.whatwg.org/#understanding-mime-types>

pub type JsHeapPtr = *!?;
pub type JsScopePtr = *!?;
pub type JsValueRaw = i64;
pub type JsStringPtr = *!?;
pub type JsMapPtr = *!?;
pub type JsObjectPtr = *!?;
pub type JsWrapperPtr = *!?;
pub type JsStructurePtr = *!?;
pub type WtfStringPtr = *!?;

pub const QUOTE: u16 = 0x22;
pub const BACKSLASH: u16 = 0x5c;
pub const SEMICOLON: u16 = 0x3b;
pub const EQUALS: u16 = 0x3d;
pub const SLASH: u16 = 0x2f;
pub const JS_NULL: JsValueRaw = 2;
pub const JS_UNDEFINED: JsValueRaw = 10;
pub const MAX_STRING_LENGTH: usize = 0x7fff_ffff;

pub err MimeError {
    AllocFailed,
    InvalidSyntax,
    JsException,
}

@c pub struct EncodedSliceRaw {
    is_utf16: bool,
    ptr: *!?,
    len: usize,
}

@c pub struct OwnedU8BufRaw {
    ptr: ([*]u8!)?,
    len: usize,
    cap: usize,
}

@c pub struct OwnedU16BufRaw {
    ptr: ([*]u16!)?,
    len: usize,
    cap: usize,
}

@c pub struct MapEntryRaw {
    has_next: bool,
    key: JsValueRaw,
    has_value: bool,
    value: JsValueRaw,
}

pub @c {
    fn Bun__Mime__u8BufReserve(buf: *OwnedU8BufRaw!, additional: usize): bool;
    fn Bun__Mime__u8BufFree(ptr: ([*]u8!)?, cap: usize);
    fn Bun__Mime__u16BufReserve(buf: *OwnedU16BufRaw!, additional: usize): bool;
    fn Bun__Mime__u16BufFree(ptr: ([*]u16!)?, cap: usize);

    fn Bun__WtfString__tryCopy(slice: EncodedSliceRaw): WtfStringPtr;
    fn Bun__WtfString__tryCopyAsciiLowercase(slice: EncodedSliceRaw): WtfStringPtr;
    fn Bun__WtfString__tryFromLatin1(ptr: ([*]const u8!)?, len: usize): WtfStringPtr;
    fn Bun__WtfString__tryFromUtf16(ptr: ([*]const u16!)?, len: usize): WtfStringPtr;
    fn Bun__WtfString__tryConcat3(a: EncodedSliceRaw, b: EncodedSliceRaw, c: EncodedSliceRaw): WtfStringPtr;
    fn Bun__WtfString__tryConcat5(
        a: EncodedSliceRaw,
        b: EncodedSliceRaw,
        c: EncodedSliceRaw,
        d: EncodedSliceRaw,
        e: EncodedSliceRaw,
    ): WtfStringPtr;
    fn Bun__WtfString__toEncodedSlice(s: WtfStringPtr): EncodedSliceRaw;
    fn Bun__WtfString__deref(s: WtfStringPtr);

    fn Bun__JsHeap__throwInvalidMimeSyntax(
        heap: JsHeapPtr,
        part_ptr: ([*]const u8!)?,
        part_len: usize,
        input: EncodedSliceRaw,
        has_pos: bool,
        pos: usize,
    );
    fn Bun__JsHeap__throwCalledWithoutNew(heap: JsHeapPtr, class_ptr: ([*]const u8!)?, class_len: usize);
    fn Bun__JsHeap__createMap(heap: JsHeapPtr): JsMapPtr;
    fn Bun__JsHeap__adoptWtfString(heap: JsHeapPtr, s: WtfStringPtr): JsStringPtr;
    fn Bun__JsHeap__createStringOfWtf(heap: JsHeapPtr, s: WtfStringPtr): JsStringPtr;
    fn Bun__JsHeap__releaseWtf(heap: JsHeapPtr, s: WtfStringPtr): bool;

    fn Bun__JsString__view(heap: JsHeapPtr, s: JsStringPtr, out: *EncodedSliceRaw!): bool;
    fn Bun__JsString__asValue(s: JsStringPtr): JsValueRaw;
    fn Bun__JsValue__toString(scope: JsScopePtr, val: JsValueRaw): JsStringPtr;
    fn Bun__JsValue__isUndefined(val: JsValueRaw): bool;

    fn Bun__JsMap__get(heap: JsHeapPtr, map: JsMapPtr, key: JsValueRaw, out: *JsValueRaw!): bool;
    fn Bun__JsMap__set(heap: JsHeapPtr, map: JsMapPtr, key: JsValueRaw, val: JsValueRaw): bool;
    fn Bun__JsMap__remove(heap: JsHeapPtr, map: JsMapPtr, key: JsValueRaw): bool;
    fn Bun__JsMap__entries(heap: JsHeapPtr, map: JsMapPtr): JsObjectPtr;
    fn Bun__JsMap__keys(heap: JsHeapPtr, map: JsMapPtr): JsObjectPtr;
    fn Bun__JsMap__values(heap: JsHeapPtr, map: JsMapPtr): JsObjectPtr;
    fn Bun__JsMapIter__next(heap: JsHeapPtr, iter: JsObjectPtr): MapEntryRaw;

    fn Bun__MIMEParams__getMap(wrapper: JsWrapperPtr, heap: JsHeapPtr): JsMapPtr;
    fn Bun__MIMEParams__setMap(wrapper: JsWrapperPtr, heap: JsHeapPtr, map: JsMapPtr);
    fn Bun__MIMEParams__createWrapper(heap: JsHeapPtr, structure: JsStructurePtr): JsWrapperPtr;
    fn Bun__MIMEParams__intoJs(heap: JsHeapPtr): JsWrapperPtr;

    fn Bun__MIMEType__getParams(wrapper: JsWrapperPtr, heap: JsHeapPtr): JsWrapperPtr;
    fn Bun__MIMEType__setParams(wrapper: JsWrapperPtr, heap: JsHeapPtr, params: JsWrapperPtr);
    fn Bun__MIMEType__createWrapper(heap: JsHeapPtr, structure: JsStructurePtr, native: *!): JsWrapperPtr;
    fn Bun__MIMEType__paramsAsValue(params: JsWrapperPtr): JsValueRaw;
}

/// Owned `WTFString` handle with deterministic RAII release.
pub struct OwnedWtfString {
    ptr: WtfStringPtr = null,

    static fn empty(): OwnedWtfString {
        return OwnedWtfString{ ptr: null }
    }

    static fn fromRaw(ptr: WtfStringPtr): OwnedWtfString {
        return OwnedWtfString{ ptr: ptr }
    }

    fn isPresent(): bool {
        return _.ptr != null;
    }

    fn asEncoded(): EncodedSlice {
        if (_.ptr == null) return EncodedSlice.empty();
        return EncodedSlice.fromRaw(unsafe { Bun__WtfString__toEncodedSlice(_.ptr) });
    }

    fn takeRaw(*_): WtfStringPtr {
        const out = _.ptr;
        _.ptr = null;
        return out;
    }

    fn replace(*_, move next: OwnedWtfString): OwnedWtfString {
        const prev = OwnedWtfString{ ptr: _.ptr }
        _.ptr = next.takeRaw();
        return prev;
    }

    ~init() {
        if (_.ptr != null) {
            const p = _.ptr;
            _.ptr = null;
            unsafe { Bun__WtfString__deref(p); }
        }
    }
}

/// Dual-encoding (Latin-1 or UTF-16) string slice view.
pub struct EncodedSlice {
    is_utf16: bool = false,
    ptr: *!? = null,
    len: usize = 0,

    static fn empty(): EncodedSlice {
        return EncodedSlice{ is_utf16: false, ptr: null, len: 0 }
    }

    static fn fromRaw(raw: EncodedSliceRaw): EncodedSlice {
        return EncodedSlice{ is_utf16: raw.is_utf16, ptr: raw.ptr, len: raw.len }
    }

    static fn latin1(s: string): EncodedSlice {
        if (s.len == 0) return EncodedSlice.empty();
        return EncodedSlice{ is_utf16: false, ptr: unsafe { @ptrCast(@constCast(s.ptr)) }, len: s.len }
    }

    fn toRaw(): EncodedSliceRaw {
        return EncodedSliceRaw{ is_utf16: _.is_utf16, ptr: _.ptr, len: _.len }
    }

    fn isLatin1(): bool {
        return !_.is_utf16;
    }

    fn charAt(index: usize): u16 {
        if (_.is_utf16) {
            const p: [*]const u16! = unsafe { @ptrCast(@alignCast(_.ptr.?)) }
            return unsafe { p[index] }
        }
        const p: [*]const u8! = unsafe { @ptrCast(_.ptr.?) }
        return unsafe { p[index] }
    }

    fn get(index: usize): u16? {
        if (index >= _.len) return null;
        return _.charAt(index);
    }

    fn trunc(new_len: usize): EncodedSlice {
        const n = if (new_len < _.len) new_len else _.len;
        return EncodedSlice{ is_utf16: _.is_utf16, ptr: _.ptr, len: n }
    }

    fn substring(start: usize): EncodedSlice {
        if (start >= _.len || _.ptr == null) return EncodedSlice.empty();
        if (_.is_utf16) {
            const p: [*]const u16! = unsafe { @ptrCast(@alignCast(_.ptr.?)) }
            const sub: *!? = unsafe { @ptrCast(@constCast(&p[start])) }
            return EncodedSlice{ is_utf16: true, ptr: sub, len: _.len - start }
        }
        const p: [*]const u8! = unsafe { @ptrCast(_.ptr.?) }
        const sub: *!? = unsafe { @ptrCast(@constCast(&p[start])) }
        return EncodedSlice{ is_utf16: false, ptr: sub, len: _.len - start }
    }

    fn containsAscii(byte: u8): bool {
        let i: usize = 0;
        while (i < _.len) : (i += 1) {
            if (_.charAt(i) == byte) return true;
        }
        return false;
    }

    fn indexOfAscii(byte: u8): usize? {
        let i: usize = 0;
        while (i < _.len) : (i += 1) {
            if (_.charAt(i) == byte) return i;
        }
        return null;
    }

    fn trimStartWhitespace(): EncodedSlice {
        let i: usize = 0;
        while (i < _.len && isWhitespace(_.charAt(i))) : (i += 1) {}
        return _.substring(i);
    }

    fn trimEndWhitespace(): EncodedSlice {
        let end = _.len;
        while (end > 0 && isWhitespace(_.charAt(end - 1))) : (end -= 1) {}
        return _.trunc(end);
    }

    fn countEscapes(): usize {
        let count: usize = 0;
        let i: usize = 0;
        while (i < _.len) : (i += 1) {
            if (needsEscape(_.charAt(i))) count += 1;
        }
        return count;
    }
}

fn isWhitespace(unit: u16): bool {
    return unit == 0x09 || unit == 0x0a || unit == 0x0d || unit == 0x20;
}

fn needsEscape(unit: u16): bool {
    return unit == QUOTE || unit == BACKSLASH;
}

/// HTTP token code points (RFC 7230 / WHATWG MIME Sniffing §4.2).
fn isTokenByte(b: u8): bool {
    if (b >= '0' && b <= '9') return true;
    if (b >= 'A' && b <= 'Z') return true;
    if (b >= 'a' && b <= 'z') return true;
    return b == '!' || b == '#' || b == '$' || b == '%' || b == '&'
        || b == '\'' || b == '*' || b == '+' || b == '-' || b == '.'
        || b == '^' || b == '_' || b == '`' || b == '|' || b == '~';
}

/// HTTP quoted-string token code points (WHATWG MIME Sniffing §4.2: 0x09, 0x20..=0x7E, 0x80..=0xFF).
fn isContentByte(b: u8): bool {
    return b == 0x09 || (b >= 0x20 && b <= 0x7e) || b >= 0x80;
}

fn firstOutsideToken(text: EncodedSlice): usize? {
    let i: usize = 0;
    while (i < text.len) : (i += 1) {
        const u = text.charAt(i);
        if (u > 0xff || !isTokenByte(@intCast(u))) return i;
    }
    return null;
}

fn firstOutsideContent(text: EncodedSlice): usize? {
    let i: usize = 0;
    while (i < text.len) : (i += 1) {
        const u = text.charAt(i);
        if (u > 0xff || !isContentByte(@intCast(u))) return i;
    }
    return null;
}

fn isToken(text: EncodedSlice): bool {
    return text.len > 0 && firstOutsideToken(text) == null;
}

fn isContent(text: EncodedSlice): bool {
    return firstOutsideContent(text) == null;
}

fn throwInvalidSyntax(heap: JsHeapPtr, part: string, input: EncodedSlice, position: usize?) {
    if (pos := position) {
        unsafe { Bun__JsHeap__throwInvalidMimeSyntax(heap, part.ptr, part.len, input.toRaw(), true, pos); }
    } else {
        unsafe { Bun__JsHeap__throwInvalidMimeSyntax(heap, part.ptr, part.len, input.toRaw(), false, 0); }
    }
}

fn requireToken(heap: JsHeapPtr, part: string, input: EncodedSlice, token: EncodedSlice): bool {
    if (!isToken(token)) {
        throwInvalidSyntax(heap, part, input, firstOutsideToken(token));
        return false;
    }
    return true;
}

fn unescapeLatin1(text: EncodedSlice): OwnedWtfString! {
    if (!text.containsAscii('\\')) {
        const copied = unsafe { Bun__WtfString__tryCopy(text.toRaw()) }
        if (copied == null) return MimeError.AllocFailed;
        return OwnedWtfString.fromRaw(copied);
    }
    let buf = SerializedBuffer.initLatin1();
    buf.tryReserve(text.len)?;
    let i: usize = 0;
    while (i < text.len) {
        const u = text.charAt(i);
        i += 1;
        if (u == BACKSLASH) {
            if (i < text.len) {
                buf.push(text.charAt(i));
                i += 1;
            } else {
                buf.push(BACKSLASH);
            }
        } else {
            buf.push(u);
        }
    }
    return buf.toWtfString()?;
}

/// Latin-1 / UTF-16 adaptive serializer buffer with deterministic RAII teardown.
pub struct SerializedBuffer {
    is_utf16: bool = false,
    u8_buf: OwnedU8BufRaw = OwnedU8BufRaw{ ptr: null, len: 0, cap: 0 },
    u16_buf: OwnedU16BufRaw = OwnedU16BufRaw{ ptr: null, len: 0, cap: 0 },

    static fn initLatin1(): SerializedBuffer {
        return SerializedBuffer{ is_utf16: false }
    }

    fn length(): usize {
        return if (_.is_utf16) _.u16_buf.len else _.u8_buf.len;
    }

    fn tryReserve(*_, additional: usize)! {
        if (_.length() + additional > MAX_STRING_LENGTH) {
            return MimeError.AllocFailed;
        }
        if (_.is_utf16) {
            if (!unsafe { Bun__Mime__u16BufReserve(&_.u16_buf, additional) }) {
                return MimeError.AllocFailed;
            }
        } else {
            if (!unsafe { Bun__Mime__u8BufReserve(&_.u8_buf, additional) }) {
                return MimeError.AllocFailed;
            }
        }
    }

    fn widen(*_)! {
        if (_.is_utf16) return;
        const count = _.u8_buf.len;
        if (count > 0) {
            if (!unsafe { Bun__Mime__u16BufReserve(&_.u16_buf, count) }) {
                return MimeError.AllocFailed;
            }
            const src = _.u8_buf.ptr.?;
            let dst = _.u16_buf.ptr.?;
            let i: usize = 0;
            while (i < count) : (i += 1) {
                unsafe { dst[i] = src[i]; }
            }
            _.u16_buf.len = count;
        }
        if (p := _.u8_buf.ptr) {
            if (_.u8_buf.cap > 0) unsafe { Bun__Mime__u8BufFree(p, _.u8_buf.cap); }
            _.u8_buf.ptr = null;
            _.u8_buf.len = 0;
            _.u8_buf.cap = 0;
        }
        _.is_utf16 = true;
    }

    fn push(*_, unit: u16) {
        if (_.is_utf16) {
            if (_.u16_buf.ptr != null) {
                let p = _.u16_buf.ptr.?;
                unsafe { p[_.u16_buf.len] = unit; }
                _.u16_buf.len += 1;
            }
        } else {
            if (_.u8_buf.ptr != null) {
                let p = _.u8_buf.ptr.?;
                unsafe { p[_.u8_buf.len] = @intCast(unit & 0xff); }
                _.u8_buf.len += 1;
            }
        }
    }

    fn appendSlice(*_, text: EncodedSlice) {
        let i: usize = 0;
        while (i < text.len) : (i += 1) {
            _.push(text.charAt(i));
        }
    }

    fn appendEscaped(*_, text: EncodedSlice) {
        let i: usize = 0;
        while (i < text.len) : (i += 1) {
            const u = text.charAt(i);
            if (needsEscape(u)) _.push(BACKSLASH);
            _.push(u);
        }
    }

    fn appendParam(*_, name: EncodedSlice, value: EncodedSlice)! {
        if (!name.isLatin1() || !value.isLatin1()) {
            _.widen()?;
        }
        const semicolon: usize = if (_.length() > 0) 1 else 0;
        const val_is_token = isToken(value);
        const quotes: usize = if (val_is_token) 0 else 2;
        const escapes: usize = if (val_is_token) 0 else value.countEscapes();
        _.tryReserve(semicolon + name.len + 1 + value.len + quotes + escapes)?;
        if (semicolon > 0) _.push(SEMICOLON);
        _.appendSlice(name);
        _.push(EQUALS);
        if (val_is_token) {
            _.appendSlice(value);
            return;
        }
        _.push(QUOTE);
        if (escapes == 0) {
            _.appendSlice(value);
        } else {
            _.appendEscaped(value);
        }
        _.push(QUOTE);
    }

    fn toWtfString(): OwnedWtfString! {
        let raw: WtfStringPtr = null;
        if (_.is_utf16) {
            raw = unsafe { Bun__WtfString__tryFromUtf16(_.u16_buf.ptr, _.u16_buf.len) }
        } else {
            raw = unsafe { Bun__WtfString__tryFromLatin1(_.u8_buf.ptr, _.u8_buf.len) }
        }
        if (raw == null) return MimeError.AllocFailed;
        return OwnedWtfString.fromRaw(raw);
    }

    ~init() {
        if (p := _.u8_buf.ptr) {
            if (_.u8_buf.cap > 0) unsafe { Bun__Mime__u8BufFree(p, _.u8_buf.cap); }
            _.u8_buf.ptr = null;
            _.u8_buf.len = 0;
            _.u8_buf.cap = 0;
        }
        if (p := _.u16_buf.ptr) {
            if (_.u16_buf.cap > 0) unsafe { Bun__Mime__u16BufFree(p, _.u16_buf.cap); }
            _.u16_buf.ptr = null;
            _.u16_buf.len = 0;
            _.u16_buf.cap = 0;
        }
    }
}

fn lengthBeforeClosingQuote(text: EncodedSlice): usize {
    let length: usize = 0;
    while (length < text.len) {
        const u = text.charAt(length);
        if (u == QUOTE || u == BACKSLASH) break;
        length += 1;
    }
    while (unit := text.get(length)) {
        if (unit == QUOTE) break;
        length += if (unit == BACKSLASH) 2 else 1;
    }
    return if (length < text.len) length else text.len;
}

fn parseParams(heap: JsHeapPtr, map: JsMapPtr, input: EncodedSlice): bool {
    let rest = input;
    while (rest.len > 0) {
        rest = rest.trimStartWhitespace();
        let name_len: usize = 0;
        while (name_len < rest.len) {
            const u = rest.charAt(name_len);
            if (u == SEMICOLON || u == EQUALS) break;
            name_len += 1;
        }
        const name = rest.trunc(name_len);
        const has_value = rest.get(name.len) == EQUALS;
        rest = rest.substring(name.len + 1);
        if (!has_value) continue;

        const is_quoted = rest.get(0) == QUOTE;
        let value = EncodedSlice.empty();
        if (is_quoted) {
            const inside = rest.substring(1);
            const v_len = lengthBeforeClosingQuote(inside);
            value = inside.trunc(v_len);
            rest = inside.substring(v_len + 1);
        } else {
            const semi = rest.indexOfAscii(';');
            const v_len = semi ?? rest.len;
            const raw_val = rest.trunc(v_len);
            rest = rest.substring(v_len);
            value = raw_val.trimEndWhitespace();
        }

        if ((!is_quoted && value.len == 0) || !isToken(name) || !isContent(value)) {
            continue;
        }
        const lower_name = unsafe { Bun__WtfString__tryCopyAsciiLowercase(name.toRaw()) }
        if (lower_name == null) return false;
        const js_name = unsafe { Bun__JsHeap__adoptWtfString(heap, lower_name) }
        const js_name_val = unsafe { Bun__JsString__asValue(js_name) }

        let existing: JsValueRaw = JS_UNDEFINED;
        if (!unsafe { Bun__JsMap__get(heap, map, js_name_val, &existing) }) return false;
        if (unsafe { Bun__JsValue__isUndefined(existing) }) {
            let wtf_val = OwnedWtfString.empty();
            if (is_quoted) {
                wtf_val = unescapeLatin1(value) catch return false;
            } else {
                const raw_v = unsafe { Bun__WtfString__tryCopy(value.toRaw()) }
                if (raw_v == null) return false;
                wtf_val = OwnedWtfString.fromRaw(raw_v);
            }
            const js_val = unsafe { Bun__JsHeap__adoptWtfString(heap, wtf_val.takeRaw()) }
            const js_val_raw = unsafe { Bun__JsString__asValue(js_val) }
            if (!unsafe { Bun__JsMap__set(heap, map, js_name_val, js_val_raw) }) return false;
        }
    }
    return true;
}

fn mapOf(params: JsWrapperPtr, heap: JsHeapPtr): JsMapPtr {
    return unsafe { Bun__MIMEParams__getMap(params, heap) }
}

fn giveMap(params: JsWrapperPtr, heap: JsHeapPtr): JsWrapperPtr {
    const map = unsafe { Bun__JsHeap__createMap(heap) }
    unsafe { Bun__MIMEParams__setMap(params, heap, map); }
    return params;
}

/// `util.MIMEParams` native bindings.
pub struct MIMEParams {
    _unused: u8 = 0,

    static fn constructor(heap: JsHeapPtr, structure: JsStructurePtr): JsWrapperPtr {
        const wrapper = unsafe { Bun__MIMEParams__createWrapper(heap, structure) }
        return giveMap(wrapper, heap);
    }

    static fn callWithoutNew(heap: JsHeapPtr) {
        const name = "MIMEParams";
        unsafe { Bun__JsHeap__throwCalledWithoutNew(heap, name.ptr, name.len); }
    }

    static fn get(wrapper: JsWrapperPtr, heap: JsHeapPtr, name: JsStringPtr): JsValueRaw! {
        let value: JsValueRaw = JS_UNDEFINED;
        const key = unsafe { Bun__JsString__asValue(name) }
        if (!unsafe { Bun__JsMap__get(heap, mapOf(wrapper, heap), key, &value) }) {
            return MimeError.JsException;
        }
        if (unsafe { Bun__JsValue__isUndefined(value) }) return JS_NULL;
        return value;
    }

    static fn has(wrapper: JsWrapperPtr, heap: JsHeapPtr, name: JsStringPtr): bool! {
        let value: JsValueRaw = JS_UNDEFINED;
        const key = unsafe { Bun__JsString__asValue(name) }
        if (!unsafe { Bun__JsMap__get(heap, mapOf(wrapper, heap), key, &value) }) {
            return MimeError.JsException;
        }
        return !unsafe { Bun__JsValue__isUndefined(value) }
    }

    static fn set(wrapper: JsWrapperPtr, heap: JsHeapPtr, name: JsStringPtr, value: JsStringPtr)! {
        let name_raw = EncodedSliceRaw{ is_utf16: false, ptr: null, len: 0 }
        let val_raw = EncodedSliceRaw{ is_utf16: false, ptr: null, len: 0 }
        if (!unsafe { Bun__JsString__view(heap, name, &name_raw) }) return MimeError.JsException;
        if (!unsafe { Bun__JsString__view(heap, value, &val_raw) }) return MimeError.JsException;

        const name_text = EncodedSlice.fromRaw(name_raw);
        const value_text = EncodedSlice.fromRaw(val_raw);
        if (!requireToken(heap, "parameter name", name_text, name_text)) {
            return MimeError.InvalidSyntax;
        }
        if (!isContent(value_text)) {
            throwInvalidSyntax(heap, "parameter value", value_text, firstOutsideContent(value_text));
            return MimeError.InvalidSyntax;
        }
        const k = unsafe { Bun__JsString__asValue(name) }
        const v = unsafe { Bun__JsString__asValue(value) }
        if (!unsafe { Bun__JsMap__set(heap, mapOf(wrapper, heap), k, v) }) {
            return MimeError.JsException;
        }
    }

    static fn delete(wrapper: JsWrapperPtr, heap: JsHeapPtr, name: JsStringPtr)! {
        const k = unsafe { Bun__JsString__asValue(name) }
        if (!unsafe { Bun__JsMap__remove(heap, mapOf(wrapper, heap), k) }) {
            return MimeError.JsException;
        }
    }

    static fn toJsString(wrapper: JsWrapperPtr, scope: JsScopePtr, heap: JsHeapPtr): JsStringPtr! {
        const iter = unsafe { Bun__JsMap__entries(heap, mapOf(wrapper, heap)) }
        let text = SerializedBuffer.initLatin1();
        while (true) {
            const entry = unsafe { Bun__JsMapIter__next(heap, iter) }
            if (!entry.has_next) break;
            const k_str = unsafe { Bun__JsValue__toString(scope, entry.key) }
            if (k_str == null) return MimeError.JsException;
            const raw_v = if (entry.has_value) entry.value else JS_UNDEFINED;
            const v_str = unsafe { Bun__JsValue__toString(scope, raw_v) }
            if (v_str == null) return MimeError.JsException;

            let k_view = EncodedSliceRaw{ is_utf16: false, ptr: null, len: 0 }
            let v_view = EncodedSliceRaw{ is_utf16: false, ptr: null, len: 0 }
            if (!unsafe { Bun__JsString__view(heap, k_str, &k_view) }) return MimeError.JsException;
            if (!unsafe { Bun__JsString__view(heap, v_str, &v_view) }) return MimeError.JsException;
            text.appendParam(EncodedSlice.fromRaw(k_view), EncodedSlice.fromRaw(v_view))?;
        }
        let wtf = text.toWtfString()?;
        return unsafe { Bun__JsHeap__adoptWtfString(heap, wtf.takeRaw()) }
    }

    static fn entries(wrapper: JsWrapperPtr, heap: JsHeapPtr): JsObjectPtr {
        return unsafe { Bun__JsMap__entries(heap, mapOf(wrapper, heap)) }
    }

    static fn keys(wrapper: JsWrapperPtr, heap: JsHeapPtr): JsObjectPtr {
        return unsafe { Bun__JsMap__keys(heap, mapOf(wrapper, heap)) }
    }

    static fn values(wrapper: JsWrapperPtr, heap: JsHeapPtr): JsObjectPtr {
        return unsafe { Bun__JsMap__values(heap, mapOf(wrapper, heap)) }
    }
}

/// `util.MIMEType` native object with owned `type` and `subtype` `WTFString`s.
pub struct MIMEType {
    mime_type: OwnedWtfString = OwnedWtfString.empty(),
    subtype: OwnedWtfString = OwnedWtfString.empty(),

    static fn parseAndInit(
        scope: JsScopePtr,
        heap: JsHeapPtr,
        input_val: JsValueRaw,
        out_params: *JsWrapperPtr!,
    ): MIMEType! {
        const js_str = unsafe { Bun__JsValue__toString(scope, input_val) }
        if (js_str == null) return MimeError.JsException;
        let raw_view = EncodedSliceRaw{ is_utf16: false, ptr: null, len: 0 }
        if (!unsafe { Bun__JsString__view(heap, js_str, &raw_view) }) return MimeError.JsException;

        const input = EncodedSlice.fromRaw(raw_view);
        const rest = input.trimStartWhitespace();
        const slash_opt = rest.indexOfAscii('/');
        if (slash_opt == null) {
            throwInvalidSyntax(heap, "type", input, firstOutsideToken(rest));
            return MimeError.InvalidSyntax;
        }
        const slash_idx = slash_opt.?;
        const type_slice = rest.trunc(slash_idx);
        const after_slash = rest.substring(slash_idx + 1);
        if (!requireToken(heap, "type", input, type_slice)) {
            return MimeError.InvalidSyntax;
        }

        const semi_opt = after_slash.indexOfAscii(';');
        let subtype_raw = after_slash;
        let params_rest = EncodedSlice.empty();
        if (semi_idx := semi_opt) {
            subtype_raw = after_slash.trunc(semi_idx);
            params_rest = after_slash.substring(semi_idx + 1);
        }
        const subtype_slice = subtype_raw.trimEndWhitespace();
        if (!requireToken(heap, "subtype", input, subtype_slice)) {
            return MimeError.InvalidSyntax;
        }

        const params = giveMap(unsafe { Bun__MIMEParams__intoJs(heap) }, heap);
        if (!parseParams(heap, mapOf(params, heap), params_rest)) {
            return MimeError.JsException;
        }

        const type_wtf = unsafe { Bun__WtfString__tryCopyAsciiLowercase(type_slice.toRaw()) }
        if (type_wtf == null) return MimeError.AllocFailed;
        const subtype_wtf = unsafe { Bun__WtfString__tryCopyAsciiLowercase(subtype_slice.toRaw()) }
        if (subtype_wtf == null) {
            unsafe { Bun__WtfString__deref(type_wtf); }
            return MimeError.AllocFailed;
        }

        unsafe { out_params.* = params; }
        return MIMEType{
            mime_type: OwnedWtfString.fromRaw(type_wtf),
            subtype: OwnedWtfString.fromRaw(subtype_wtf),
        }
    }

    static fn callWithoutNew(heap: JsHeapPtr) {
        const name = "MIMEType";
        unsafe { Bun__JsHeap__throwCalledWithoutNew(heap, name.ptr, name.len); }
    }

    fn getType(heap: JsHeapPtr): JsStringPtr {
        return unsafe { Bun__JsHeap__createStringOfWtf(heap, _.mime_type.ptr) }
    }

    fn setType(*_, heap: JsHeapPtr, value: JsStringPtr)! {
        setPart(&_.mime_type, heap, "type", value)?;
    }

    fn getSubtype(heap: JsHeapPtr): JsStringPtr {
        return unsafe { Bun__JsHeap__createStringOfWtf(heap, _.subtype.ptr) }
    }

    fn setSubtype(*_, heap: JsHeapPtr, value: JsStringPtr)! {
        setPart(&_.subtype, heap, "subtype", value)?;
    }

    fn serialize(params: EncodedSlice): OwnedWtfString! {
        const slash = EncodedSlice.latin1("/");
        const semi = EncodedSlice.latin1(";");
        const t = _.mime_type.asEncoded();
        const st = _.subtype.asEncoded();
        let raw: WtfStringPtr = null;
        if (params.len == 0) {
            raw = unsafe { Bun__WtfString__tryConcat3(t.toRaw(), slash.toRaw(), st.toRaw()) }
        } else {
            raw = unsafe { Bun__WtfString__tryConcat5(t.toRaw(), slash.toRaw(), st.toRaw(), semi.toRaw(), params.toRaw()) }
        }
        if (raw == null) return MimeError.AllocFailed;
        return OwnedWtfString.fromRaw(raw);
    }

    fn getEssence(heap: JsHeapPtr): JsStringPtr! {
        let s = _.serialize(EncodedSlice.empty())?;
        return unsafe { Bun__JsHeap__adoptWtfString(heap, s.takeRaw()) }
    }

    fn getParams(wrapper: JsWrapperPtr, heap: JsHeapPtr): JsWrapperPtr {
        return unsafe { Bun__MIMEType__getParams(wrapper, heap) }
    }

    fn toJsString(wrapper: JsWrapperPtr, scope: JsScopePtr, heap: JsHeapPtr): JsStringPtr! {
        const params_wrapper = _.getParams(wrapper, heap);
        const params_val = unsafe { Bun__MIMEType__paramsAsValue(params_wrapper) }
        const params_str = unsafe { Bun__JsValue__toString(scope, params_val) }
        if (params_str == null) return MimeError.JsException;
        let view = EncodedSliceRaw{ is_utf16: false, ptr: null, len: 0 }
        if (!unsafe { Bun__JsString__view(heap, params_str, &view) }) return MimeError.JsException;
        let serialized = _.serialize(EncodedSlice.fromRaw(view))?;
        return unsafe { Bun__JsHeap__adoptWtfString(heap, serialized.takeRaw()) }
    }
}

fn setPart(part: *OwnedWtfString, heap: JsHeapPtr, label: string, value: JsStringPtr)! {
    let view = EncodedSliceRaw{ is_utf16: false, ptr: null, len: 0 }
    if (!unsafe { Bun__JsString__view(heap, value, &view) }) return MimeError.JsException;
    const slice = EncodedSlice.fromRaw(view);
    if (!requireToken(heap, label, slice, slice)) {
        return MimeError.InvalidSyntax;
    }
    const lower = unsafe { Bun__WtfString__tryCopyAsciiLowercase(view) }
    if (lower == null) return MimeError.AllocFailed;
    let prev = part.replace(move OwnedWtfString.fromRaw(lower));
    if (prev.isPresent()) {
        const prev_raw = prev.takeRaw();
        if (!unsafe { Bun__JsHeap__releaseWtf(heap, prev_raw) }) {
            return MimeError.JsException;
        }
    }
}
