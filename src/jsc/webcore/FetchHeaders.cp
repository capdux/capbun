// Source: bun-v1.5.0 src/jsc/webcore/FetchHeaders.rs | Eco: bun-only

//! <https://fetch.spec.whatwg.org/#headers-class>

import * as http_header from "./HTTPHeaderName.cp";
import * as webidl from "./webidl.cp";

pub type HTTPHeaderName = http_header.HTTPHeaderName;
pub type OwnedString = webidl.OwnedString;
pub type Pair = webidl.Pair;
pub type IterationKind = webidl.IterationKind;
pub type StringType = webidl.StringType;

pub type JsGlobal = *!?;
pub type JsHeap = *!?;
pub type JsScope = *!?;
pub type JsLocal = *!?;
pub type JsObject = *!?;
pub type JsArray = *!?;
pub type JsString = *!?;
pub type JsWrapper = *!?;
pub type JsNewTarget = *!?;
pub type IterWrapper = *!?;
pub type AnyRequestHandle = *!?;
pub type AnyResponseHandle = *!?;
pub type ETagHeadersHandle = *!?;
pub type BodyFacts = u64;

pub const BODY_FACTS_EMPTY: BodyFacts = 0;

pub err HeadersError { InvalidName, InvalidValue, NoPair, OutOfMemory, Immutable, JsException }
pub enum HeadersGuard: u8 { None = 0, Immutable = 1, Request = 2, RequestNoCors = 3, Response = 4 }
pub enum Reason: u8 { InvalidName = 0, InvalidValue = 1, NoPair = 2, OutOfMemory = 3 }

pub @c {
    fn FH__js_Headers__hasOriginalIterator(wrapper: JsWrapper): bool;
    fn FH__js_Headers__create(new_target: JsNewTarget, cx: JsScope, headers_ref: *FetchHeaders!, reported_size: usize, out_wrapper: *JsWrapper!): bool;
    fn FH__js_Headers__fromRef(global: JsGlobal, headers_ref: *FetchHeaders!, reported_size: usize): JsLocal;
    fn FH__js_Headers__asWrapper(global: JsGlobal, val: JsLocal): JsWrapper;
    fn FH__js_Headers__asClassRef(val: JsLocal): (*const Headers!)?;
    fn FH__js_Headers__payload(wrapper: JsWrapper): (*Headers!)?;
    fn FH__js_Headers__realm(wrapper: JsWrapper, heap: JsHeap): JsHeap;
    fn FH__js_Headers__asValue(wrapper: JsWrapper): JsLocal;
    fn FH__js_HeadersIterator__create(target: JsWrapper, heap: JsHeap, kind: u8): IterWrapper;
    fn FH__js_HeadersIterator__target(iter: IterWrapper, heap: JsHeap): JsWrapper;
    fn FH__js_HeadersIterator__clearTarget(iter: IterWrapper);
    fn FH__JS__isUndefined(val: JsLocal): bool;
    fn FH__JS__downcastObject(val: JsLocal): JsObject;
    fn FH__JS__hasIteratorMethod(cx: JsScope, obj: JsObject, out_method: *JsLocal!): bool;
    fn FH__JS__throwInvalidArgInstance(cx: JsScope, name: [*]const u8!, name_len: usize, expected: [*]const u8!, expected_len: usize, val: JsLocal);
    fn FH__JS__throwTypeError(heap: JsHeap, msg: [*]const u8!, len: usize);
    fn FH__JS__throwTypeErrorParts(heap: JsHeap, b_ptr: [*]const u8!, b_len: usize, n_ptr: [*]const u8!, n_len: usize, n_16: bool, a_ptr: [*]const u8!, a_len: usize);
    fn FH__JS__throwOOM(heap: JsHeap);
    fn FH__JS__checkTermination(heap: JsHeap): bool;
    fn FH__JS__resolveString(heap: JsHeap, s: JsString, out_ptr: *([*]const u8!)?!, out_len: *usize!, out_16: *bool!): bool;
    fn FH__JS__createString(heap: JsHeap, ptr: [*]const u8!, len: usize, is_16: bool): JsString;
    fn FH__JS__createKnownString(heap: JsHeap, header_id: u8): JsString;
    fn FH__JS__createArray(heap: JsHeap, cap: usize): JsArray;
    fn FH__JS__arrayPush(arr: JsArray, heap: JsHeap, val: JsLocal): bool;
    fn FH__JS__createPair(realm: JsHeap, name: JsLocal, value: JsLocal, out_pair: *JsLocal!): bool;
    fn FH__JS__createIteratorResult(heap: JsHeap, has_value: bool, value: JsLocal): JsObject;
    fn FH__JS__createObjectWithRoom(heap: JsHeap, count: usize): JsObject;
    fn FH__JS__putUnderAtom(obj: JsObject, heap: JsHeap, key: JsString, val: JsLocal): bool;
    fn FH__JS__putByAsciiKey(obj: JsObject, heap: JsHeap, ptr: [*]const u8!, len: usize, is_16: bool, val: JsLocal): bool;
    fn FH__JS__forEachStep(cx: JsScope, this_val: JsLocal, callback: JsLocal, this_arg: JsLocal, value: JsLocal, name: JsLocal): bool;
    fn FH__JS__convertSeqNext(cx: JsScope, obj: JsObject, method: JsLocal, st: u8, done: *bool!, valid: *bool!, kp: *([*]const u8!)?!, kl: *usize!, k16: *bool!, vp: *([*]const u8!)?!, vl: *usize!, v16: *bool!): bool;
    fn FH__JS__convertRecordLen(cx: JsScope, obj: JsObject, out_len: *usize!): bool;
    fn FH__JS__convertRecordAt(cx: JsScope, obj: JsObject, index: usize, st: u8, kp: *([*]const u8!)?!, kl: *usize!, k16: *bool!, vp: *([*]const u8!)?!, vl: *usize!, v16: *bool!): bool;
    fn FH__UWS__writeHeader(resp: AnyResponseHandle, n_ptr: [*]const u8!, n_len: usize, v_ptr: [*]const u8!, v_len: usize);
    fn FH__UWS__requestHeaderCount(req: AnyRequestHandle): usize;
    fn FH__UWS__requestHeaderAt(req: AnyRequestHandle, index: usize, np: *([*]const u8!)?!, nl: *usize!, vp: *([*]const u8!)?!, vl: *usize!): bool;
    fn FH__ETag__headersCount(hdrs: ETagHeadersHandle): usize;
    fn FH__ETag__headersAt(hdrs: ETagHeadersHandle, index: usize, np: *([*]const u8!)?!, nl: *usize!, vp: *([*]const u8!)?!, vl: *usize!): bool;
    fn FH__ETag__headersAppend(hdrs: ETagHeadersHandle, n_ptr: [*]const u8!, n_len: usize, v_ptr: [*]const u8!, v_len: usize);
}

// RFC 7230 Token & WHATWG Fetch Header Value Validation / Normalization

fn buildTokenLut(): [256]bool {
    @setEvalBranchQuota(20000);
    let lut: [256]bool = undefined;
    let i: usize = 0;
    while (i < 256) : (i += 1) {
        const c: u8 = @intCast(i);
        const alpha = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
        const digit = (c >= '0' && c <= '9');
        const sym = c == '!' || c == '#' || c == '$' || c == '%' || c == '&' ||
            c == '\'' || c == '*' || c == '+' || c == '-' || c == '.' ||
            c == '^' || c == '_' || c == '`' || c == '|' || c == '~';
        lut[i] = alpha || digit || sym;
    }
    return lut;
}

const TOKEN_LUT: [256]bool = comptime buildTokenLut();

fn codeUnitAt(bytes: []const u8, is_16bit: bool, idx: usize): u16 {
    return if (is_16bit) @as(u16, bytes[idx * 2]) | (@as(u16, bytes[idx * 2 + 1]) << 8) else bytes[idx];
}
fn codeUnitLen(bytes: []const u8, is_16bit: bool): usize { return if (is_16bit) bytes.len / 2 else bytes.len; }
fn isHttpTabOrSpace(u: u16): bool { return u == 0x09 || u == 0x20; }
fn isHttpTrimSpace(u: u16): bool { return u == 0x09 || u == 0x0A || u == 0x0D || u == 0x20; }
fn sliceFromRaw(ptr: ([*]const u8!)?, len: usize): []const u8 {
    if (p := ptr) return unsafe { p[0..len] };
    return "";
}
fn cloneOwnedString(src: OwnedString): OwnedString { return OwnedString.fromBytes(src.slice(), src.is_16bit); }
fn eqCodeUnits(a: OwnedString, b: OwnedString): bool { return webidl.cmpCodeUnits(a, b) == 0; }

pub fn isTokenBytes(bytes: []const u8, is_16bit: bool): bool {
    const n = codeUnitLen(bytes, is_16bit);
    if (n == 0) return false;
    let i: usize = 0;
    while (i < n) : (i += 1) {
        const u = codeUnitAt(bytes, is_16bit, i);
        if (u > 0x7F || !TOKEN_LUT[@as(usize, u)]) return false;
    }
    return true;
}

pub fn hasOnlyBytesOfValue(bytes: []const u8, is_16bit: bool): bool {
    const n = codeUnitLen(bytes, is_16bit);
    let i: usize = 0;
    while (i < n) : (i += 1) {
        const u = codeUnitAt(bytes, is_16bit, i);
        if (u == 0 || u == 0x0A || u == 0x0D || u > 0xFF) return false;
    }
    return true;
}

/// <https://fetch.spec.whatwg.org/#header-value>
pub fn isValidHeaderValue(bytes: []const u8, is_16bit: bool): bool {
    const n = codeUnitLen(bytes, is_16bit);
    if (n > 0) {
        if (isHttpTabOrSpace(codeUnitAt(bytes, is_16bit, 0))) return false;
        if (isHttpTabOrSpace(codeUnitAt(bytes, is_16bit, n - 1))) return false;
    }
    return hasOnlyBytesOfValue(bytes, is_16bit);
}

/// Normalizes a header value in place per Fetch spec (trims leading/trailing HTAB, LF, CR, SP).
pub fn normalizeValue(value: *OwnedString): bool {
    const raw = value.slice();
    const is16 = value.is_16bit;
    const n = codeUnitLen(raw, is16);
    if (n == 0) return false;
    if (!isHttpTrimSpace(codeUnitAt(raw, is16, 0)) && !isHttpTrimSpace(codeUnitAt(raw, is16, n - 1))) return false;
    let start: usize = 0;
    while (start < n && isHttpTrimSpace(codeUnitAt(raw, is16, start))) : (start += 1) {}
    let end: usize = n;
    while (end > start && isHttpTrimSpace(codeUnitAt(raw, is16, end - 1))) : (end -= 1) {}
    const stride: usize = if (is16) 2 else 1;
    const trimmed = OwnedString.fromBytes(raw[start * stride .. end * stride], is16);
    value.deinit();
    value.* = move trimmed;
    return true;
}

fn eqIgnoreAsciiCase(a: OwnedString, b_bytes: []const u8, b_16: bool): bool {
    const sa = a.slice();
    const la = codeUnitLen(sa, a.is_16bit);
    if (la != codeUnitLen(b_bytes, b_16)) return false;
    let i: usize = 0;
    while (i < la) : (i += 1) {
        let ca = codeUnitAt(sa, a.is_16bit, i);
        let cb = codeUnitAt(b_bytes, b_16, i);
        if (ca >= 'A' && ca <= 'Z') ca += 32;
        if (cb >= 'A' && cb <= 'Z') cb += 32;
        if (ca != cb) return false;
    }
    return true;
}

fn hasAsciiUppercase(bytes: []const u8, is_16bit: bool): bool {
    const n = codeUnitLen(bytes, is_16bit);
    let i: usize = 0;
    while (i < n) : (i += 1) {
        const c = codeUnitAt(bytes, is_16bit, i);
        if (c >= 'A' && c <= 'Z') return true;
    }
    return false;
}

pub fn copyAsciiLowercase(src: OwnedString): OwnedString {
    const raw = src.slice();
    const is16 = src.is_16bit;
    let out = OwnedString.fromBytes(raw, is16);
    if (p := out.ptr) {
        let mp = p;
        const n = codeUnitLen(raw, is16);
        let i: usize = 0;
        while (i < n) : (i += 1) {
            const c = codeUnitAt(raw, is16, i);
            if (c >= 'A' && c <= 'Z') {
                const pos = if (is16) i * 2 else i;
                unsafe { mp[pos] = @intCast(c + 32); }
            }
        }
    }
    return move out;
}

fn findHeaderName(bytes: []const u8, is_16bit: bool): HTTPHeaderName? {
    if (!is_16bit) return HTTPHeaderName.findLatin1(bytes);
    const count = bytes.len / 2;
    if (count < 2 || count > http_header.MAX_LENGTH) return null;
    let buf: [http_header.MAX_LENGTH]u8 = undefined;
    let i: usize = 0;
    while (i < count) : (i += 1) {
        const unit = codeUnitAt(bytes, true, i);
        if (unit > 0x7F) return null;
        buf[i] = @intCast(unit);
    }
    return HTTPHeaderName.fromBytes(buf[0..count]);
}

/// Narrows an OwnedString into Latin-1 bytes (valid names/values have no code unit > 0xFF).
pub struct NarrowedBytes {
    inline_buf: [64]u8 = undefined,
    heap_ptr: ([*]u8!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn fromString(s: OwnedString): NarrowedBytes {
        let out = NarrowedBytes{};
        const raw = s.slice();
        const count = codeUnitLen(raw, s.is_16bit);
        out.len_val = count;
        let dst: []u8 = out.inline_buf[0..0];
        if (count <= 64) {
            dst = out.inline_buf[0..count];
        } else {
            let buf = unsafe { std.heap.c_allocator.alloc(u8, count) catch @panic("OOM") };
            out.heap_ptr = buf.ptr;
            out.cap_val = count;
            dst = buf;
        }
        if (!s.is_16bit) {
            if (count > 0) @memcpy(dst, raw);
        } else {
            let i: usize = 0;
            while (i < count) : (i += 1) {
                const u = codeUnitAt(raw, true, i);
                dst[i] = if (u <= 0xFF) @as(u8, @intCast(u)) else '?';
            }
        }
        return move out;
    }

    fn slice(): []const u8 {
        if (p := _.heap_ptr) return unsafe { p[0.._.len_val] };
        return _.inline_buf[0.._.len_val];
    }

    fn deinit(*_) {
        if (p := _.heap_ptr) {
            if (_.cap_val > 0) unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); }
            _.heap_ptr = null;
        }
        _.len_val = 0;
        _.cap_val = 0;
    }

    ~init() { _.deinit(); }
}

// Name, Refused, Validation & String Joining

pub struct Name {
    is_known: bool = false,
    known_val: HTTPHeaderName = .Accept,
    other_val: OwnedString = OwnedString.init(),

    static fn fromKnown(k: HTTPHeaderName): Name { return Name{ is_known: true, known_val: k, other_val: OwnedString.init() }; }
    static fn fromOther(move s: OwnedString): Name { return Name{ is_known: false, known_val: .Accept, other_val: move s }; }
    fn separator(): []const u8 { return if (_.is_known && _.known_val == .Cookie) "; " else ", "; }

    fn intoJs(move _, heap: JsHeap): JsLocal {
        if (_.is_known) return unsafe { FH__JS__createKnownString(heap, @intFromEnum(_.known_val)) };
        const s = _.other_val.slice();
        const js = unsafe { FH__JS__createString(heap, s.ptr, s.len, _.other_val.is_16bit) };
        _.other_val.deinit();
        return js;
    }

    fn deinit(*_) { _.other_val.deinit(); }
    ~init() { _.deinit(); }
}

fn validateNameAndValue(name: Name, value: OwnedString): Reason? {
    if (!name.is_known && !isTokenBytes(name.other_val.slice(), name.other_val.is_16bit)) return .InvalidName;
    if (!hasOnlyBytesOfValue(value.slice(), value.is_16bit)) return .InvalidValue;
    return null;
}

fn joinStrings(first: OwnedString, second: OwnedString, sep: []const u8): OwnedString? {
    const la = codeUnitLen(first.slice(), first.is_16bit);
    const lb = codeUnitLen(second.slice(), second.is_16bit);
    if (la + sep.len + lb > webidl.MAX_JS_LENGTH) return null;
    const out_16 = first.is_16bit || second.is_16bit;
    const total_bytes = if (out_16) (la + sep.len + lb) * 2 else la + sep.len + lb;
    let buf = unsafe { std.heap.c_allocator.alloc(u8, total_bytes) catch return null };

    if (!out_16) {
        const sa = first.slice();
        const sb = second.slice();
        if (sa.len > 0) @memcpy(buf[0..sa.len], sa);
        @memcpy(buf[sa.len .. sa.len + sep.len], sep);
        if (sb.len > 0) @memcpy(buf[sa.len + sep.len .. total_bytes], sb);
    } else {
        let pos: usize = 0;
        let i: usize = 0;
        while (i < la) : (i += 1) {
            const u = codeUnitAt(first.slice(), first.is_16bit, i);
            buf[pos] = @truncate(u); buf[pos + 1] = @truncate(u >> 8); pos += 2;
        }
        for (b of sep) { buf[pos] = b; buf[pos + 1] = 0; pos += 2; }
        i = 0;
        while (i < lb) : (i += 1) {
            const u = codeUnitAt(second.slice(), second.is_16bit, i);
            buf[pos] = @truncate(u); buf[pos + 1] = @truncate(u >> 8); pos += 2;
        }
    }
    return OwnedString{ ptr: buf.ptr, len_val: total_bytes, cap_val: total_bytes, is_16bit: out_16 };
}

fn throwRefusal(heap: JsHeap, name_bytes: []const u8, name_16: bool, reason: Reason) {
    if (reason == .NoPair) {
        const msg = "Header sub-sequence must contain exactly two items";
        unsafe { FH__JS__throwTypeError(heap, msg.ptr, msg.len); }
        return;
    }
    if (reason == .OutOfMemory) {
        unsafe { FH__JS__throwOOM(heap); }
        return;
    }
    const before = if (reason == .InvalidName) "Invalid header name: '" else "Header '";
    const after = if (reason == .InvalidName) "'" else "' has invalid value";
    unsafe { FH__JS__throwTypeErrorParts(heap, before.ptr, before.len, name_bytes.ptr, name_bytes.len, name_16, after.ptr, after.len); }
}

pub struct Refused {
    spelling: OwnedString = OwnedString.init(),
    reason: Reason = .OutOfMemory,

    static fn fromName(move name: Name, reason: Reason): Refused {
        if (name.is_known) return Refused{ spelling: OwnedString.fromBytes(name.known_val.inResponse(), false), reason: reason };
        let sp = OwnedString.init();
        sp = move name.other_val;
        return Refused{ spelling: move sp, reason: reason };
    }
    static fn oom(): Refused { return Refused{ spelling: OwnedString.init(), reason: .OutOfMemory }; }
    static fn noPair(): Refused { return Refused{ spelling: OwnedString.init(), reason: .NoPair }; }
    fn throwError(heap: JsHeap) { throwRefusal(heap, _.spelling.slice(), _.spelling.is_16bit, _.reason); }
    fn deinit(*_) { _.spelling.deinit(); }
    ~init() { _.deinit(); }
}

// Generic RAII List for Owned Header Entries (`KnownEntry`, `Pair`, `OwnedString`)

pub struct KnownEntry {
    name: HTTPHeaderName = .Accept,
    value: OwnedString = OwnedString.init(),

    fn deinit(*_) { _.value.deinit(); }
    ~init() { _.deinit(); }
}

pub struct OwnedVec<T> {
    ptr: ([*]T!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): OwnedVec<T> { return OwnedVec<T>{}; }
    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }
    fn slice(): []const T {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        return [];
    }
    fn sliceMut(*_): []T {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        let empty: [0]T = undefined;
        return empty[0..0];
    }

    fn reallocTo(*_, new_cap: usize): bool {
        const buf = unsafe { std.heap.c_allocator.alloc(T, new_cap) catch return false };
        if (old := _.ptr) {
            if (_.len_val > 0) unsafe { @memcpy(buf[0.._.len_val], old[0.._.len_val]); }
            if (_.cap_val > 0) unsafe { std.heap.c_allocator.free(old[0.._.cap_val]); }
        }
        _.ptr = buf.ptr;
        _.cap_val = new_cap;
        return true;
    }

    fn tryReserveExact(*_, additional: usize): bool {
        const needed = _.len_val + additional;
        return if (needed <= _.cap_val) true else _.reallocTo(needed);
    }

    fn tryPush(*_, move item: T): bool {
        if (_.len_val >= webidl.MAX_JS_LENGTH / @max(@sizeOf(T), 1)) return false;
        if (_.len_val == _.cap_val) {
            const extra = if (_.len_val < 6) @max(6 - _.len_val, 1) else _.len_val / 2;
            if (!_.tryReserveExact(extra)) return false;
        }
        if (p := _.ptr) { let mp = p; unsafe { mp[_.len_val] = move item; } _.len_val += 1; return true; }
        return false;
    }

    fn removeAndDrop(*_, idx: usize) {
        let s = _.sliceMut();
        s[idx].deinit();
        let i = idx;
        while (i + 1 < _.len_val) : (i += 1) { s[i] = s[i + 1]; }
        _.len_val -= 1;
    }

    fn shrinkToFit(*_) {
        if (_.len_val == _.cap_val) return;
        if (_.len_val == 0) {
            if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); } _.ptr = null; _.cap_val = 0; }
            return;
        }
        * = _.reallocTo(_.len_val);
    }

    fn clear(*_) {
        let i: usize = 0;
        while (i < _.len_val) : (i += 1) {
            if (p := _.ptr) unsafe { p[i].deinit(); }
        }
        _.len_val = 0;
    }

    fn deinit(*_) {
        _.clear();
        if (p := _.ptr) {
            if (_.cap_val > 0) unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); }
            _.ptr = null;
        }
        _.cap_val = 0;
    }

    ~init() { _.deinit(); }
}

// Core Header List (`known`, `others`, `cookies`)

pub struct HeaderList {
    known: OwnedVec<KnownEntry> = OwnedVec<KnownEntry>.init(),
    others: OwnedVec<Pair> = OwnedVec<Pair>.init(),
    cookies: OwnedVec<OwnedString> = OwnedVec<OwnedString>.init(),

    static fn init(): HeaderList { return HeaderList{}; }
    fn len(): usize { return _.known.len() + _.others.len() + _.cookies.len(); }

    fn indexOfKnown(name: HTTPHeaderName): usize? {
        const s = _.known.slice();
        let i: usize = 0;
        while (i < s.len) : (i += 1) { if (s[i].name == name) return i; }
        return null;
    }

    fn indexOfOther(name_bytes: []const u8, is_16: bool): usize? {
        const s = _.others.slice();
        let i: usize = 0;
        while (i < s.len) : (i += 1) { if (eqIgnoreAsciiCase(s[i].name, name_bytes, is_16)) return i; }
        return null;
    }

    fn hasKnown(name: HTTPHeaderName): bool {
        return if (name == .SetCookie) !_.cookies.isEmpty() else _.indexOfKnown(name) != null;
    }

    fn valuePtrMut(*_, name: Name): (*OwnedString!)? {
        if (name.is_known) {
            if (idx := _.indexOfKnown(name.known_val)) {
                let s = _.known.sliceMut();
                return unsafe { &s[idx].value };
            }
            return null;
        }
        if (idx := _.indexOfOther(name.other_val.slice(), name.other_val.is_16bit)) {
            let s = _.others.sliceMut();
            return unsafe { &s[idx].value };
        }
        return null;
    }

    fn reserveCounts(*_, known_cnt: usize, other_cnt: usize, cookie_cnt: usize) {
        * = _.known.tryReserveExact(@min(known_cnt, http_header.COUNT));
        * = _.others.tryReserveExact(other_cnt);
        * = _.cookies.tryReserveExact(cookie_cnt);
    }

    fn shrinkToFit(*_) {
        _.known.shrinkToFit();
        _.others.shrinkToFit();
    }

    fn push(*_, move name: Name, move value: OwnedString): bool {
        if (name.is_known) {
            if (name.known_val == .SetCookie) {
                return _.cookies.tryPush(move value);
            } else {
                const entry = KnownEntry{ name: name.known_val, value: move value };
                return _.known.tryPush(move entry);
            }
        } else {
            const pair = Pair.init(move name.other_val, move value);
            return _.others.tryPush(move pair);
        }
    }

    fn removeKnown(*_, name: HTTPHeaderName) {
        if (name == .SetCookie) { _.cookies.clear(); return; }
        if (idx := _.indexOfKnown(name)) _.known.removeAndDrop(idx);
    }

    fn removeOther(*_, name_bytes: []const u8, is_16: bool) {
        if (idx := _.indexOfOther(name_bytes, is_16)) _.others.removeAndDrop(idx);
    }

    fn joinedCookies(): OwnedString?!HeadersError {
        const cs = _.cookies.slice();
        if (cs.len == 0) return null;
        if (cs.len == 1) return cloneOwnedString(cs[0]);
        let acc = cloneOwnedString(cs[0]);
        let i: usize = 1;
        while (i < cs.len) : (i += 1) {
            if (joined := joinStrings(acc, cs[i], ", ")) {
                acc.deinit();
                acc = move joined;
            } else {
                acc.deinit();
                return error.OutOfMemory;
            }
        }
        return move acc;
    }

    fn copyFrom(*_, other: HeaderList) {
        const ks = other.known.slice();
        * = _.known.tryReserveExact(ks.len);
        for (k of ks) {
            const entry = KnownEntry{ name: k.name, value: cloneOwnedString(k.value) };
            * = _.known.tryPush(move entry);
        }
        const os = other.others.slice();
        * = _.others.tryReserveExact(os.len);
        for (o of os) {
            const p = Pair.init(cloneOwnedString(o.name), cloneOwnedString(o.value));
            * = _.others.tryPush(move p);
        }
        const cs = other.cookies.slice();
        * = _.cookies.tryReserveExact(cs.len);
        for (c of cs) { * = _.cookies.tryPush(cloneOwnedString(c)); }
    }

    fn normalizeAllValues(*_) {
        for (*k of _.known.sliceMut()) { * = normalizeValue(&k.value); }
        for (*o of _.others.sliceMut()) { * = normalizeValue(&o.value); }
        for (*c of _.cookies.sliceMut()) { * = normalizeValue(c); }
    }

    fn appendRawField(*_, name_bytes: []const u8, val_bytes: []const u8) {
        let nm = Name.fromOther(OwnedString.init());
        if (known := HTTPHeaderName.fromBytes(name_bytes)) {
            nm = Name.fromKnown(known);
        } else {
            nm = Name.fromOther(OwnedString.fromBytes(name_bytes, false));
        }
        const val = OwnedString.fromBytes(val_bytes, false);
        if (existing := _.valuePtrMut(nm)) {
            let me = existing;
            if (joined := joinStrings(unsafe { me.* }, val, nm.separator())) {
                unsafe { me.deinit(); me.* = move joined; }
            }
        } else {
            * = _.push(move nm, move val);
        }
    }

    fn memoryCost(): usize {
        let total: usize = _.known.len() * @sizeOf(KnownEntry) +
            _.others.len() * @sizeOf(Pair) + _.cookies.len() * @sizeOf(OwnedString);
        for (k of _.known.slice()) { total += k.value.len_val; }
        for (o of _.others.slice()) { total += o.name.len_val + o.value.len_val; }
        for (c of _.cookies.slice()) { total += c.len_val; }
        return total;
    }

    fn deinit(*_) {
        _.known.deinit();
        _.others.deinit();
        _.cookies.deinit();
    }
    ~init() { _.deinit(); }
}

// FetchHeaders (Ref-Counted Core) & HeadersRef (RAII Handle)

pub struct HeaderCountStats {
    field_count: usize,
    byte_count: usize,
}

fn isWebSocketHandshakeHeader(name: HTTPHeaderName): bool {
    return name == .Upgrade || name == .Connection || name == .SecWebSocketAccept ||
        name == .SecWebSocketKey || name == .SecWebSocketVersion ||
        name == .SecWebSocketProtocol || name == .SecWebSocketExtensions;
}

pub struct FetchHeaders {
    ref_count: u32 = 1,
    list: HeaderList = HeaderList.init(),
    changes: u64 = 0,
    native_removals: u16 = 0,
    body_facts: BodyFacts = BODY_FACTS_EMPTY,
    guard: HeadersGuard = .None,

    static fn createBoxed(): *FetchHeaders! {
        let ptr = unsafe { std.heap.c_allocator.create(FetchHeaders) catch @panic("OOM") };
        unsafe { ptr.* = FetchHeaders{}; }
        return ptr;
    }

    fn retain(*_) { _.ref_count += 1; }
    fn isEmpty(): bool { return _.list.len() == 0; }
    fn fastHas(name: HTTPHeaderName): bool { return _.list.hasKnown(name); }
    fn bodyFacts(): BodyFacts { return _.body_facts; }
    fn setBodyFacts(*_, facts: BodyFacts) { _.body_facts = facts; }
    fn memoryCost(): usize { return @sizeOf(FetchHeaders) + _.list.memoryCost(); }

    fn willStore(*_, name: Name) {
        if (name.is_known && (name.known_val == .ContentEncoding || name.known_val == .ContentLength)) {
            _.body_facts = BODY_FACTS_EMPTY;
        }
    }

    fn appendPair(*_, known: HTTPHeaderName?, move raw_name: OwnedString, move raw_value: OwnedString): Refused? {
        if (_.guard == .Immutable) return null;
        let val = move raw_value;
        * = normalizeValue(&val);

        let nm = Name.fromOther(OwnedString.init());
        if (k := known) { nm = Name.fromKnown(k); } else { nm = Name.fromOther(move raw_name); }
        _.willStore(nm);
        const invalid_reason = validateNameAndValue(nm, val);
        _.changes += 1;

        if (existing := _.list.valuePtrMut(nm)) {
            if (r := invalid_reason) {
                return Refused.fromName(move nm, r);
            } else {
                let me = existing;
                if (joined := joinStrings(unsafe { me.* }, val, nm.separator())) {
                    unsafe { me.deinit(); me.* = move joined; }
                    return null;
                } else {
                    return Refused.fromName(move nm, .OutOfMemory);
                }
            }
        } else if (r := invalid_reason) {
            return Refused.fromName(move nm, r);
        } else if (!_.list.push(move nm, move val)) {
            return Refused.oom();
        }
        return null;
    }

    fn setValid(*_, move nm: Name, move val: OwnedString) {
        if (_.guard == .Immutable) return;
        _.willStore(nm);
        _.changes += 1;
        if (nm.is_known && nm.known_val == .SetCookie) {
            _.list.cookies.clear();
            * = _.list.cookies.tryPush(move val);
        } else if (existing := _.list.valuePtrMut(nm)) {
            let me = existing;
            unsafe { me.deinit(); me.* = move val; }
        } else {
            * = _.list.push(move nm, move val);
        }
    }

    fn put(*_, name: HTTPHeaderName, value_bytes: []const u8, is_16: bool, heap: JsHeap): bool {
        let val = OwnedString.fromBytes(value_bytes, is_16);
        * = normalizeValue(&val);
        let nm = Name.fromKnown(name);
        if (reason := validateNameAndValue(nm, val)) {
            const refused = Refused.fromName(move nm, reason);
            refused.throwError(heap);
            return false;
        } else {
            _.setValid(move nm, move val);
            return true;
        }
    }

    fn putDefault(*_, name: HTTPHeaderName, value_bytes: []const u8, is_16: bool, heap: JsHeap): bool {
        if (_.fastHas(name)) return true;
        return _.put(name, value_bytes, is_16, heap);
    }

    fn fastGetString(name: HTTPHeaderName): OwnedString? {
        if (idx := _.list.indexOfKnown(name)) {
            const s = _.list.known.slice();
            if (s[idx].value.len_val > 0) return cloneOwnedString(s[idx].value);
        }
        return null;
    }

    fn getOther(name_bytes: []const u8): OwnedString? {
        if (idx := _.list.indexOfOther(name_bytes, false)) {
            const s = _.list.others.slice();
            if (s[idx].value.len_val > 0) return cloneOwnedString(s[idx].value);
        }
        return null;
    }

    fn fastRemove(*_, name: HTTPHeaderName) {
        _.native_removals +%= 1;
        _.changes += 1;
        _.list.removeKnown(name);
    }

    fn cloneThis(): HeadersRef {
        let clone = HeadersRef.createEmpty();
        if (p := clone.ptr) {
            unsafe { p.list.copyFrom(_.list); p.body_facts = _.body_facts; }
        }
        return move clone;
    }

    fn writeToResponse(resp: AnyResponseHandle, filter_ws: bool) {
        const cname = "set-cookie";
        for (cookie of _.list.cookies.slice()) {
            const nb = NarrowedBytes.fromString(cookie); const vs = nb.slice();
            unsafe { FH__UWS__writeHeader(resp, cname.ptr, cname.len, vs.ptr, vs.len); }
        }
        for (entry of _.list.known.slice()) {
            if (filter_ws && isWebSocketHandshakeHeader(entry.name)) continue;
            const n = entry.name.inResponse(); const nb = NarrowedBytes.fromString(entry.value); const vs = nb.slice();
            unsafe { FH__UWS__writeHeader(resp, n.ptr, n.len, vs.ptr, vs.len); }
        }
        for (entry of _.list.others.slice()) {
            const nn = NarrowedBytes.fromString(entry.name); const nv = NarrowedBytes.fromString(entry.value);
            const ns = nn.slice(); const vs = nv.slice();
            unsafe { FH__UWS__writeHeader(resp, ns.ptr, ns.len, vs.ptr, vs.len); }
        }
    }

    fn toUwsResponse(resp: AnyResponseHandle) { _.writeToResponse(resp, false); }
    fn toUwsResponseForWebsocketUpgrade(resp: AnyResponseHandle) { _.writeToResponse(resp, true); }

    fn countStats(): HeaderCountStats {
        let bytes: usize = 0;
        for (k of _.list.known.slice()) { bytes += k.name.lowercase().len + codeUnitLen(k.value.slice(), k.value.is_16bit); }
        for (o of _.list.others.slice()) { bytes += codeUnitLen(o.name.slice(), o.name.is_16bit) + codeUnitLen(o.value.slice(), o.value.is_16bit); }
        for (c of _.list.cookies.slice()) { bytes += "set-cookie".len + codeUnitLen(c.slice(), c.is_16bit); }
        return HeaderCountStats{ field_count: _.list.len(), byte_count: bytes };
    }

    fn appendToETagHeaders(target: ETagHeadersHandle) {
        let sorted = OwnedVec<Pair>.init();
        for (k of _.list.known.slice()) { * = sorted.tryPush(Pair.init(OwnedString.fromBytes(k.name.inRequest(), false), cloneOwnedString(k.value))); }
        for (o of _.list.others.slice()) { * = sorted.tryPush(Pair.init(cloneOwnedString(o.name), cloneOwnedString(o.value))); }
        webidl.sortPairsByName(sorted.sliceMut());
        for (f of sorted.slice()) {
            const nn = NarrowedBytes.fromString(f.name); const nv = NarrowedBytes.fromString(f.value);
            const ns = nn.slice(); const vs = nv.slice();
            unsafe { FH__ETag__headersAppend(target, ns.ptr, ns.len, vs.ptr, vs.len); }
        }
        const cname = "set-cookie";
        for (c of _.list.cookies.slice()) {
            const nv = NarrowedBytes.fromString(c); const vs = nv.slice();
            unsafe { FH__ETag__headersAppend(target, cname.ptr, cname.len, vs.ptr, vs.len); }
        }
    }

    fn deinit(*_) { _.list.deinit(); }
    ~init() { _.deinit(); }
}

/// Ref-counted RAII handle to `FetchHeaders`.
pub struct HeadersRef {
    ptr: (*FetchHeaders!)? = null,

    static fn createEmpty(): HeadersRef { return HeadersRef{ ptr: FetchHeaders.createBoxed() }; }

    static fn fromRequest(req: AnyRequestHandle): HeadersRef {
        let hr = HeadersRef.createEmpty();
        const cnt = unsafe { FH__UWS__requestHeaderCount(req) };
        if (p := hr.ptr) {
            let np: ([*]const u8!)? = null; let nl: usize = 0; let vp: ([*]const u8!)? = null; let vl: usize = 0;
            let i: usize = 0;
            while (i < cnt) : (i += 1) {
                if (unsafe { FH__UWS__requestHeaderAt(req, i, &np, &nl, &vp, &vl) }) unsafe { p.list.appendRawField(sliceFromRaw(np, nl), sliceFromRaw(vp, vl)); }
            }
            unsafe { p.list.shrinkToFit(); }
        }
        return move hr;
    }

    static fn fromETagHeaders(hdrs: ETagHeadersHandle): HeadersRef {
        let hr = HeadersRef.createEmpty();
        const cnt = unsafe { FH__ETag__headersCount(hdrs) };
        if (p := hr.ptr) {
            let np: ([*]const u8!)? = null; let nl: usize = 0; let vp: ([*]const u8!)? = null; let vl: usize = 0;
            let i: usize = 0;
            while (i < cnt) : (i += 1) {
                if (unsafe { FH__ETag__headersAt(hdrs, i, &np, &nl, &vp, &vl) }) unsafe { p.list.appendRawField(sliceFromRaw(np, nl), sliceFromRaw(vp, vl)); }
            }
            unsafe { p.list.shrinkToFit(); }
        }
        return move hr;
    }

    static fn castAsInit(global: JsGlobal, val: JsLocal): HeadersRef? {
        const wrapper = unsafe { FH__js_Headers__asWrapper(global, val) };
        if (wrapper == null || !unsafe { FH__js_Headers__hasOriginalIterator(wrapper) }) return null;
        if (payload := unsafe { FH__js_Headers__payload(wrapper) }) return unsafe { payload.list.cloneRef() };
        return null;
    }

    fn cloneRef(): HeadersRef {
        if (p := _.ptr) {
            unsafe { p.retain(); }
            return HeadersRef{ ptr: p };
        }
        return HeadersRef{ ptr: null };
    }

    fn toJs(global: JsGlobal): JsLocal {
        if (p := _.ptr) {
            const reported = if (unsafe { p.ref_count > 1 }) @as(usize, 0) else unsafe { p.memoryCost() };
            unsafe { p.retain(); }
            return unsafe { FH__js_Headers__fromRef(global, p, reported) };
        }
        const empty: JsLocal = null;
        return empty;
    }

    fn deinit(*_) {
        if (p := _.ptr) {
            _.ptr = null;
            unsafe {
                if (p.ref_count <= 1) { p.deinit(); std.heap.c_allocator.destroy(p); }
                else { p.ref_count -= 1; }
            }
        }
    }
    ~init() { _.deinit(); }
}

// HeadersInit Conversion

pub struct HeadersInit {
    has_error: bool = false,
    refused: Refused = Refused.oom(),
    headers: HeadersRef = HeadersRef{ ptr: null },

    static fn emptyOk(): HeadersInit { return HeadersInit{}; }
    static fn fromRefused(move r: Refused): HeadersInit { return HeadersInit{ has_error: true, refused: move r }; }
    static fn fromHeaders(move h: HeadersRef): HeadersInit { return HeadersInit{ headers: move h }; }

    static fn appendConverted(headers: *HeadersRef, kp: ([*]const u8!)?, kl: usize, k16: bool, vp: ([*]const u8!)?, vl: usize, v16: bool): Refused? {
        const ks = sliceFromRaw(kp, kl);
        const vs = sliceFromRaw(vp, vl);
        if (hp := headers.ptr) {
            return unsafe { hp.appendPair(findHeaderName(ks, k16), OwnedString.fromBytes(ks, k16), OwnedString.fromBytes(vs, v16)) };
        }
        return null;
    }

    static fn convert(cx: JsScope, heap: JsHeap, obj: JsObject, string_type: StringType): HeadersInit? {
        let headers = HeadersRef.createEmpty();
        let any_added = false;
        let method: JsLocal = null;
        let kp: ([*]const u8!)? = null; let kl: usize = 0; let k16 = false;
        let vp: ([*]const u8!)? = null; let vl: usize = 0; let v16 = false;

        if (unsafe { FH__JS__hasIteratorMethod(cx, obj, &method) } && method != null) {
            while (true) {
                let done = false; let valid_pair = false;
                if (!unsafe { FH__JS__convertSeqNext(cx, obj, method, @intFromEnum(string_type), &done, &valid_pair, &kp, &kl, &k16, &vp, &vl, &v16) }) return null;
                if (done) break;
                if (!unsafe { FH__JS__checkTermination(heap) }) return null;
                any_added = true;
                if (!valid_pair) return HeadersInit.fromRefused(Refused.noPair());
                if (refused := HeadersInit.appendConverted(&headers, kp, kl, k16, vp, vl, v16)) return HeadersInit.fromRefused(move refused);
            }
        } else {
            let rec_len: usize = 0;
            if (!unsafe { FH__JS__convertRecordLen(cx, obj, &rec_len) }) return null;
            let i: usize = 0;
            while (i < rec_len) : (i += 1) {
                if (!unsafe { FH__JS__convertRecordAt(cx, obj, i, @intFromEnum(string_type), &kp, &kl, &k16, &vp, &vl, &v16) }) return null;
                if (!unsafe { FH__JS__checkTermination(heap) }) return null;
                any_added = true;
                if (refused := HeadersInit.appendConverted(&headers, kp, kl, k16, vp, vl, v16)) return HeadersInit.fromRefused(move refused);
            }
        }
        if (!any_added) return HeadersInit.emptyOk();
        if (hp := headers.ptr) unsafe { hp.list.shrinkToFit(); }
        return HeadersInit.fromHeaders(move headers);
    }

    static fn fromArgument(cx: JsScope, heap: JsHeap, arg_name: []const u8, init_val: JsLocal): HeadersInit? {
        const obj = unsafe { FH__JS__downcastObject(init_val) };
        if (obj == null) {
            const expected = "Headers, Array, or Object";
            unsafe { FH__JS__throwInvalidArgInstance(cx, arg_name.ptr, arg_name.len, expected.ptr, expected.len, init_val); }
            return null;
        }
        return HeadersInit.convert(cx, heap, obj, .Dom);
    }

    static fn fromJs(cx: JsScope, heap: JsHeap, init_val: JsLocal): HeadersInit? {
        const obj = unsafe { FH__JS__downcastObject(init_val) };
        if (obj == null) {
            const msg = "Type error";
            unsafe { FH__JS__throwTypeError(heap, msg.ptr, msg.len); }
            return null;
        }
        return HeadersInit.convert(cx, heap, obj, .Byte);
    }

    static fn copyOf(headers: FetchHeaders): HeadersInit {
        let copy = headers.cloneThis();
        if (p := copy.ptr) unsafe { p.list.normalizeAllValues(); }
        return HeadersInit.fromHeaders(move copy);
    }

    fn validate(move _, heap: JsHeap): HeadersRef? {
        if (_.has_error) { _.refused.throwError(heap); return null; }
        let out = HeadersRef{ ptr: _.headers.ptr };
        _.headers.ptr = null;
        return move out;
    }

    fn deinit(*_) { _.refused.deinit(); _.headers.deinit(); }
    ~init() { _.deinit(); }
}

// Sorted Iteration Cursor (`Place`, `Cursor`)

pub enum PlaceKind: u8 { Known = 0, Other = 1, Cookie = 2 }
pub struct Place { kind: PlaceKind = .Cookie, known_name: HTTPHeaderName = .Accept, index: u32 = 0 }

pub struct CursorEntry {
    name: Name,
    value: OwnedString,
    fn deinit(*_) { _.name.deinit(); _.value.deinit(); }
    ~init() { _.deinit(); }
}

pub struct Cursor {
    places_ptr: ([*]Place!)? = null,
    places_len: usize = 0,
    lower_ptr: ([*]OwnedString!)? = null,
    lower_has_ptr: ([*]bool!)? = null,
    lower_len: usize = 0,
    index: usize = 0,
    changes: u64 = 0,
    native_removals: u16 = 0,

    static fn init(): Cursor { return Cursor{}; }

    fn freeLower(*_) {
        if (lp := _.lower_ptr) {
            let i: usize = 0;
            while (i < _.lower_len) : (i += 1) { unsafe { lp[i].deinit(); } }
            if (_.lower_len > 0) unsafe { std.heap.c_allocator.free(lp[0.._.lower_len]); }
            _.lower_ptr = null;
        }
        if (hp := _.lower_has_ptr) {
            if (_.lower_len > 0) unsafe { std.heap.c_allocator.free(hp[0.._.lower_len]); }
            _.lower_has_ptr = null;
        }
        _.lower_len = 0;
    }

    fn otherNameRef(list: HeaderList, idx: u32): OwnedString {
        const i: usize = idx;
        if (hp := _.lower_has_ptr) {
            if (lp := _.lower_ptr) {
                if (i < _.lower_len && unsafe { hp[i] }) return unsafe { lp[i] };
            }
        }
        return list.others.slice()[i].name;
    }

    fn collect(*_, headers: FetchHeaders) {
        const removals: u16 = headers.native_removals -% _.native_removals;
        if (removals > 0 && @as(u64, removals) == headers.changes - _.changes) {
            if (pp := _.places_ptr) {
                let gone: usize = 0;
                const passed_len = @min(_.index, _.places_len);
                let i: usize = 0;
                while (i < passed_len) : (i += 1) {
                    const pl = unsafe { pp[i] };
                    const is_gone = switch (pl.kind) {
                        .Known => !headers.list.hasKnown(pl.known_name),
                        .Other => false,
                        .Cookie => headers.list.cookies.isEmpty(),
                    };
                    if (is_gone) gone += 1;
                }
                _.index -= gone;
            }
        }
        _.native_removals = headers.native_removals;
        _.changes = headers.changes;
        const total = headers.list.len();
        if (_.places_len != total) {
            if (pp := _.places_ptr) {
                if (_.places_len > 0) unsafe { std.heap.c_allocator.free(pp[0.._.places_len]); }
                _.places_ptr = null; _.places_len = 0;
            }
            if (total > 0) {
                const buf = unsafe { std.heap.c_allocator.alloc(Place, total) catch @panic("OOM") };
                _.places_ptr = buf.ptr; _.places_len = total;
            }
        }
        if (pp := _.places_ptr) {
            let mpp = pp;
            let all_bits: u128 = 0;
            const ks = headers.list.known.slice();
            for (k of ks) { all_bits |= @as(u128, 1) << @as(u7, @intCast(@intFromEnum(k.name))); }
            let i: usize = 0;
            while (i < ks.len) : (i += 1) {
                const kname = ks[i].name;
                const pos: usize = @popCount(all_bits & ((@as(u128, 1) << @as(u7, @intCast(@intFromEnum(kname)))) - 1));
                unsafe { mpp[pos] = Place{ kind: .Known, known_name: kname, index: @intCast(i) }; }
            }
            const c_len = headers.list.cookies.len();
            const c_start = total - c_len;
            i = 0;
            while (i < c_len) : (i += 1) { unsafe { mpp[c_start + i] = Place{ kind: .Cookie, known_name: .SetCookie, index: @intCast(i) }; } }
        }
        _.freeLower();
        if (!headers.list.others.isEmpty()) _.mergeOthers(headers.list);
    }

    fn mergeOthers(*_, list: HeaderList) {
        const k_len = list.known.len();
        const o_len = list.others.len();
        let pp = _.places_ptr ?? return;

        let i: usize = 0;
        while (i < o_len) : (i += 1) { unsafe { pp[k_len + i] = Place{ kind: .Other, known_name: .Accept, index: @intCast(i) }; } }

        const os = list.others.slice();
        i = 0;
        while (i < o_len) : (i += 1) {
            const nm = os[i].name;
            if (hasAsciiUppercase(nm.slice(), nm.is_16bit)) {
                if (_.lower_len == 0) {
                    let lbuf = unsafe { std.heap.c_allocator.alloc(OwnedString, o_len) catch @panic("OOM") };
                    let hbuf = unsafe { std.heap.c_allocator.alloc(bool, o_len) catch @panic("OOM") };
                    let j: usize = 0;
                    while (j < o_len) : (j += 1) { lbuf[j] = OwnedString.init(); hbuf[j] = false; }
                    _.lower_ptr = lbuf.ptr;
                    _.lower_has_ptr = hbuf.ptr;
                    _.lower_len = o_len;
                }
                if (lp := _.lower_ptr) {
                    if (hp := _.lower_has_ptr) {
                        let mlp = lp;
                        let mhp = hp;
                        unsafe { mlp[i] = copyAsciiLowercase(nm); mhp[i] = true; }
                    }
                }
            }
        }

        let oi: usize = 1;
        while (oi < o_len) : (oi += 1) {
            const key = unsafe { pp[k_len + oi] };
            const key_name = _.otherNameRef(list, key.index);
            let j = oi;
            while (j > 0) : (j -= 1) {
                const prev = unsafe { pp[k_len + j - 1] };
                if (webidl.cmpCodeUnits(_.otherNameRef(list, prev.index), key_name) <= 0) break;
                unsafe { pp[k_len + j] = prev; }
            }
            unsafe { pp[k_len + j] = key; }
        }

        if (k_len == 0) return;
        const first_other = _.otherNameRef(list, unsafe { pp[k_len].index });
        if (!isOtherBeforeKnown(first_other, unsafe { pp[k_len - 1].known_name })) return;

        const saved = unsafe { std.heap.c_allocator.alloc(Place, k_len) catch @panic("OOM") };
        defer unsafe { std.heap.c_allocator.free(saved); }
        unsafe { @memcpy(saved[0..k_len], pp[0..k_len]); }

        let to: usize = 0;
        let src_idx: usize = k_len;
        const end = k_len + o_len;
        let ki: usize = 0;
        while (ki < k_len) : (ki += 1) {
            const kpl = saved[ki];
            while (src_idx < end) {
                const opl = unsafe { pp[src_idx] };
                if (!isOtherBeforeKnown(_.otherNameRef(list, opl.index), kpl.known_name)) break;
                unsafe { pp[to] = opl; }
                to += 1;
                src_idx += 1;
            }
            unsafe { pp[to] = kpl; }
            to += 1;
        }
    }

    fn next(*_, headers: FetchHeaders): CursorEntry? {
        if (_.places_len == 0 || _.changes != headers.changes) _.collect(headers);
        if (_.index >= _.places_len) return null;
        const pp = _.places_ptr ?? return null;
        const pl = unsafe { pp[_.index] };
        _.index += 1;

        if (pl.kind == .Known) {
            const ks = headers.list.known.slice();
            if (pl.index < ks.len) return CursorEntry{ name: Name.fromKnown(pl.known_name), value: cloneOwnedString(ks[pl.index].value) };
        } else if (pl.kind == .Other) {
            const os = headers.list.others.slice();
            if (pl.index < os.len) return CursorEntry{ name: Name.fromOther(cloneOwnedString(_.otherNameRef(headers.list, pl.index))), value: cloneOwnedString(os[pl.index].value) };
        } else {
            const cs = headers.list.cookies.slice();
            if (pl.index < cs.len) return CursorEntry{ name: Name.fromKnown(.SetCookie), value: cloneOwnedString(cs[pl.index]) };
        }
        return null;
    }

    fn deinit(*_) {
        _.freeLower();
        if (pp := _.places_ptr) {
            if (_.places_len > 0) unsafe { std.heap.c_allocator.free(pp[0.._.places_len]); }
            _.places_ptr = null;
        }
        _.places_len = 0;
        _.index = 0;
    }
    ~init() { _.deinit(); }
}

fn isOtherBeforeKnown(other: OwnedString, known: HTTPHeaderName): bool {
    const kbytes = known.lowercase();
    const sa = other.slice();
    const la = codeUnitLen(sa, other.is_16bit);
    const n = @min(la, kbytes.len);
    let i: usize = 0;
    while (i < n) : (i += 1) {
        const ca = codeUnitAt(sa, other.is_16bit, i);
        const cb: u16 = kbytes[i];
        if (ca < cb) return true;
        if (ca > cb) return false;
    }
    return la < kbytes.len;
}

// JS `Headers` Wrapper & `HeadersIterator`

fn toJsStr(heap: JsHeap, s: OwnedString): JsString {
    const raw = s.slice();
    return unsafe { FH__JS__createString(heap, raw.ptr, raw.len, s.is_16bit) };
}

struct ResolvedStr { bytes: []const u8, is_16: bool }

fn resolveJsStr(heap: JsHeap, s: JsString): ResolvedStr? {
    let p: ([*]const u8!)? = null; let l: usize = 0; let is16 = false;
    if (!unsafe { FH__JS__resolveString(heap, s, &p, &l, &is16) }) return null;
    return ResolvedStr{ bytes: sliceFromRaw(p, l), is_16: is16 };
}

pub struct Headers {
    list: HeadersRef = HeadersRef{ ptr: null },
    reported_size: usize = 0,

    fn fetchHeaders(): (*FetchHeaders!)? { return _.list.ptr; }
    fn estimatedSize(): usize { return _.reported_size; }
    fn memoryCost(): usize {
        if (p := _.list.ptr) return unsafe { p.memoryCost() };
        return 0;
    }

    static fn constructor(cx: JsScope, global: JsGlobal, heap: JsHeap, new_target: JsNewTarget, init_val: JsLocal): JsWrapper {
        const empty: JsWrapper = null;
        let out: JsWrapper = null;
        if (other := HeadersRef.castAsInit(global, init_val)) {
            if (op := other.ptr) {
                let cloned = unsafe { op.cloneThis() };
                if (cp := cloned.ptr) {
                    if (unsafe { FH__js_Headers__create(new_target, cx, cp, 0, &out) }) { cloned.ptr = null; return out; }
                }
                return empty;
            }
        }
        let parsed = HeadersInit.emptyOk();
        if (!unsafe { FH__JS__isUndefined(init_val) }) {
            if (converted := HeadersInit.fromArgument(cx, heap, "init", init_val)) { parsed = move converted; }
            else return empty;
        }
        let list_ref = HeadersRef{ ptr: null };
        if (hr := parsed.validate(heap)) { list_ref = if (hr.ptr != null) move hr else HeadersRef.createEmpty(); }
        else return empty;
        if (p := list_ref.ptr) {
            const reported = unsafe { p.memoryCost() };
            if (unsafe { FH__js_Headers__create(new_target, cx, p, reported, &out) }) { list_ref.ptr = null; return out; }
        }
        return empty;
    }

    fn append(heap: JsHeap, move name: OwnedString, move value: OwnedString): bool {
        const known = findHeaderName(name.slice(), name.is_16bit);
        if (p := _.list.ptr) {
            if (refused := unsafe { p.appendPair(known, move name, move value) }) {
                refused.throwError(heap);
                return false;
            }
        }
        return true;
    }

    fn set(heap: JsHeap, move name: OwnedString, move value: OwnedString): bool {
        let val = move value;
        * = normalizeValue(&val);
        const known = findHeaderName(name.slice(), name.is_16bit);

        let nm = Name.fromOther(OwnedString.init());
        let spelling = OwnedString.init();
        let has_spelling = false;
        if (k := known) { nm = Name.fromKnown(k); spelling = move name; has_spelling = true; }
        else { nm = Name.fromOther(move name); }

        if (reason := validateNameAndValue(nm, val)) {
            if (has_spelling) {
                const refused = Refused{ spelling: move spelling, reason: reason };
                refused.throwError(heap);
            } else {
                const refused = Refused.fromName(move nm, reason);
                refused.throwError(heap);
            }
            return false;
        } else {
            if (p := _.list.ptr) unsafe { p.setValid(move nm, move val); }
            return true;
        }
    }

    fn delete(heap: JsHeap, name_js: JsString): bool {
        const rs = resolveJsStr(heap, name_js) ?? return false;
        if (p := _.list.ptr) {
            if (unsafe { p.guard == .Immutable }) return true;
            if (known := findHeaderName(rs.bytes, rs.is_16)) {
                unsafe { p.changes += 1; p.list.removeKnown(known); }
                return true;
            }
            if (!isTokenBytes(rs.bytes, rs.is_16)) {
                throwRefusal(heap, rs.bytes, rs.is_16, .InvalidName);
                return false;
            }
            unsafe { p.changes += 1; p.list.removeOther(rs.bytes, rs.is_16); }
        }
        return true;
    }

    fn get(heap: JsHeap, name_js: JsString, out_found: *bool): JsString {
        const empty: JsString = null;
        out_found.* = false;
        const rs = resolveJsStr(heap, name_js) ?? return empty;
        const known = findHeaderName(rs.bytes, rs.is_16);
        if (p := _.list.ptr) {
            if (k := known) {
                if (k == .SetCookie) {
                    const joined_opt = unsafe { p.list.joinedCookies() } catch { unsafe { FH__JS__throwOOM(heap); } return empty; };
                    if (j := joined_opt) { out_found.* = true; return toJsStr(heap, j); }
                    return empty;
                }
                if (idx := unsafe { p.list.indexOfKnown(k) }) { out_found.* = true; return toJsStr(heap, unsafe { p.list.known.slice()[idx].value }); }
                return empty;
            }
            if (idx := unsafe { p.list.indexOfOther(rs.bytes, rs.is_16) }) { out_found.* = true; return toJsStr(heap, unsafe { p.list.others.slice()[idx].value }); }
        }
        if (known == null && !isTokenBytes(rs.bytes, rs.is_16)) throwRefusal(heap, rs.bytes, rs.is_16, .InvalidName);
        return empty;
    }

    fn has(heap: JsHeap, name_js: JsString, out_ok: *bool): bool {
        out_ok.* = true;
        if (rs := resolveJsStr(heap, name_js)) {
            if (p := _.list.ptr) {
                if (known := findHeaderName(rs.bytes, rs.is_16)) return unsafe { p.fastHas(known) };
                const found = unsafe { p.list.indexOfOther(rs.bytes, rs.is_16) != null };
                if (!found && !isTokenBytes(rs.bytes, rs.is_16)) {
                    throwRefusal(heap, rs.bytes, rs.is_16, .InvalidName);
                    out_ok.* = false;
                    return false;
                }
                return found;
            }
            return false;
        }
        out_ok.* = false;
        return false;
    }

    fn getAll(heap: JsHeap, name_js: JsString): JsArray {
        const empty: JsArray = null;
        if (name_js == null) {
            const msg = "Missing argument";
            unsafe { FH__JS__throwTypeError(heap, msg.ptr, msg.len); }
            return empty;
        }
        const rs = resolveJsStr(heap, name_js) ?? return empty;
        const known = findHeaderName(rs.bytes, rs.is_16);
        if (known == null || known.? != .SetCookie) {
            const msg = "Only \"set-cookie\" is supported.";
            unsafe { FH__JS__throwTypeError(heap, msg.ptr, msg.len); }
            return empty;
        }
        return _.getSetCookie(heap);
    }

    fn getSetCookie(heap: JsHeap): JsArray {
        const empty: JsArray = null;
        if (p := _.list.ptr) {
            const cs = unsafe { p.list.cookies.slice() };
            const arr = unsafe { FH__JS__createArray(heap, cs.len) };
            for (c of cs) { if (!unsafe { FH__JS__arrayPush(arr, heap, toJsStr(heap, c)) }) return empty; }
            return arr;
        }
        return unsafe { FH__JS__createArray(heap, 0) };
    }

    fn getCount(): u32 {
        if (p := _.list.ptr) return @as(u32, @intCast(unsafe { p.list.len() }));
        return 0;
    }
    fn entries(wrapper: JsWrapper, heap: JsHeap): IterWrapper { return HeadersIterator.create(wrapper, heap, .Entries); }
    fn keys(wrapper: JsWrapper, heap: JsHeap): IterWrapper { return HeadersIterator.create(wrapper, heap, .Keys); }
    fn values(wrapper: JsWrapper, heap: JsHeap): IterWrapper { return HeadersIterator.create(wrapper, heap, .Values); }

    fn forEach(wrapper: JsWrapper, cx: JsScope, heap: JsHeap, callback: JsLocal, this_arg: JsLocal): bool {
        let cursor = Cursor.init();
        const this_val = unsafe { FH__js_Headers__asValue(wrapper) };
        if (p := _.list.ptr) {
            while (entry := cursor.next(unsafe { p.* })) {
                if (!unsafe { FH__JS__forEachStep(cx, this_val, callback, this_arg, toJsStr(heap, entry.value), entry.name.intoJs(heap)) }) return false;
            }
        }
        return true;
    }

    fn toJSON(heap: JsHeap): JsObject {
        const empty: JsObject = null;
        const p = _.list.ptr ?? return unsafe { FH__JS__createObjectWithRoom(heap, 0) };
        const k_len = unsafe { p.list.known.len() };
        const o_len = unsafe { p.list.others.len() };
        const has_cookies = unsafe { !p.list.cookies.isEmpty() };
        const obj = unsafe { FH__JS__createObjectWithRoom(heap, k_len + o_len + (if (has_cookies) @as(usize, 1) else 0)) };
        let i: usize = 0;
        while (i < k_len) : (i += 1) {
            const entry = unsafe { p.list.known.slice()[i] };
            const key = unsafe { FH__JS__createKnownString(heap, @intFromEnum(entry.name)) };
            if (!unsafe { FH__JS__putUnderAtom(obj, heap, key, toJsStr(heap, entry.value)) }) return empty;
        }
        if (has_cookies) {
            const key = unsafe { FH__JS__createKnownString(heap, @intFromEnum(HTTPHeaderName.SetCookie)) };
            const arr = _.getSetCookie(heap);
            if (arr == null || !unsafe { FH__JS__putUnderAtom(obj, heap, key, arr) }) return empty;
        }
        i = 0;
        while (i < o_len) : (i += 1) {
            const entry = unsafe { p.list.others.slice()[i] };
            const lower = copyAsciiLowercase(entry.name);
            const ls = lower.slice();
            if (!unsafe { FH__JS__putByAsciiKey(obj, heap, ls.ptr, ls.len, lower.is_16bit, toJsStr(heap, entry.value)) }) return empty;
        }
        return obj;
    }

    fn inspectCustom(heap: JsHeap): JsObject { return _.toJSON(heap); }

    fn hasSameFieldsAs(other_val: JsLocal): bool {
        const other_ptr = unsafe { FH__js_Headers__asClassRef(other_val) } ?? return false;
        const p1 = _.list.ptr ?? return false;
        const p2 = unsafe { other_ptr.list.ptr } ?? return false;
        const l1 = unsafe { p1.list };
        const l2 = unsafe { p2.list };
        if (l1.len() != l2.len() || l1.cookies.len() != l2.cookies.len()) return false;
        for (k of l1.known.slice()) {
            const idx2 = l2.indexOfKnown(k.name) ?? return false;
            if (!eqCodeUnits(k.value, l2.known.slice()[idx2].value)) return false;
        }
        for (o of l1.others.slice()) {
            const idx2 = l2.indexOfOther(o.name.slice(), o.name.is_16bit) ?? return false;
            if (!eqCodeUnits(o.value, l2.others.slice()[idx2].value)) return false;
        }
        const c1 = l1.cookies.slice();
        const c2 = l2.cookies.slice();
        let i: usize = 0;
        while (i < c1.len) : (i += 1) { if (!eqCodeUnits(c1[i], c2[i])) return false; }
        return true;
    }

    fn deinit(*_) { _.list.deinit(); }
    ~init() { _.deinit(); }
}

pub struct HeadersIterator {
    kind: IterationKind = .Entries,
    cursor: Cursor = Cursor.init(),

    static fn create(target: JsWrapper, heap: JsHeap, kind: IterationKind): IterWrapper {
        return unsafe { FH__js_HeadersIterator__create(target, FH__js_Headers__realm(target, heap), @intFromEnum(kind)) };
    }

    fn next(*_, iter_wrapper: IterWrapper, heap: JsHeap): JsObject {
        const target = unsafe { FH__js_HeadersIterator__target(iter_wrapper, heap) };
        if (target == null) return unsafe { FH__JS__createIteratorResult(heap, false, null) };
        const payload = unsafe { FH__js_Headers__payload(target) } ?? return unsafe { FH__JS__createIteratorResult(heap, false, null) };
        const headers_ptr = unsafe { payload.list.ptr } ?? return unsafe { FH__JS__createIteratorResult(heap, false, null) };

        if (entry := _.cursor.next(unsafe { headers_ptr.* })) {
            const js_name: JsLocal = if (_.kind != .Values) entry.name.intoJs(heap) else null;
            const js_val: JsLocal = if (_.kind != .Keys) toJsStr(heap, entry.value) else null;
            let out_val: JsLocal = if (_.kind == .Keys) js_name else js_val;
            if (_.kind == .Entries) {
                const empty_obj: JsObject = null;
                if (!unsafe { FH__JS__createPair(FH__js_Headers__realm(target, heap), js_name, js_val, &out_val) }) return empty_obj;
            }
            return unsafe { FH__JS__createIteratorResult(heap, true, out_val) };
        }
        unsafe { FH__js_HeadersIterator__clearTarget(iter_wrapper); }
        _.cursor.deinit();
        return unsafe { FH__JS__createIteratorResult(heap, false, null) };
    }

    fn deinit(*_) { _.cursor.deinit(); }
    ~init() { _.deinit(); }
}

pub fn lowercaseHeaderName(heap: JsHeap, move name: OwnedString): JsString {
    return toJsStr(heap, copyAsciiLowercase(name));
}
