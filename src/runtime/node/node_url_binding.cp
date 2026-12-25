// Source: bun-v1.5.0 src/runtime/node/node_url_binding.rs | Eco: bun-only

//! Node `url` binding helpers: `domainToASCII`, `domainToUnicode`, and ICU/IDNA conversions.

pub type JsHeap = *!?;
pub type JSString = *!?;
pub type WTFStringPtr = *!?;
pub type ParsedUrlPtr = *!?;

pub enum IdnaMode: u8 {
    Default = 0,
    Lenient = 1,
}

pub enum IdnaStatus: u8 {
    Ok = 0,
    Invalid = 1,
    OutOfMemory = 2,
}

pub err UrlBindingError {
    AllocError,
    InvalidArgValue,
    JsException,
}

/// Latin-1 or UTF-16 code unit slice matching `bun_core::EncodedSlice`.
@c pub struct EncodedSlice {
    ptr: ([*]const u8!)? = null,
    len: usize = 0,
    is_utf16: bool = false,

    static fn latin1(bytes: []const u8): EncodedSlice {
        return EncodedSlice{
            ptr: if (bytes.len == 0) null else bytes.ptr,
            len: bytes.len,
            is_utf16: false,
        };
    }

    fn charAt(index: usize): u16 {
        if (_.ptr == null || index >= _.len) {
            return 0;
        }
        const raw = _.ptr.?;
        if (!_.is_utf16) {
            return @as(u16, unsafe { raw[index] });
        }
        const byte_idx = index * 2;
        const lo = @as(u16, unsafe { raw[byte_idx] });
        const hi = @as(u16, unsafe { raw[byte_idx + 1] });
        return lo | (hi << 8);
    }

    fn hasPrefixAscii(prefix: []const u8): bool {
        if (_.len < prefix.len) {
            return false;
        }
        let i: usize = 0;
        while (i < prefix.len) : (i += 1) {
            if (_.charAt(i) != @as(u16, prefix[i])) {
                return false;
            }
        }
        return true;
    }

    fn containsAscii(needle: u8): bool {
        const target = @as(u16, needle);
        let i: usize = 0;
        while (i < _.len) : (i += 1) {
            if (_.charAt(i) == target) {
                return true;
            }
        }
        return false;
    }

    fn countWhileHost(): usize {
        let i: usize = 0;
        while (i < _.len) : (i += 1) {
            const ch = _.charAt(i);
            if (ch == '/' || ch == '?' || ch == '#' || ch == '\\') {
                return i;
            }
        }
        return _.len;
    }

    fn trunc(new_len: usize): EncodedSlice {
        const clamped = if (new_len < _.len) new_len else _.len;
        return EncodedSlice{
            ptr: _.ptr,
            len: clamped,
            is_utf16: _.is_utf16,
        };
    }
}

pub @c {
    fn Bun__WTFString__empty(): WTFStringPtr;
    fn Bun__WTFString__deref(s: WTFStringPtr);
    fn Bun__WTFString__toEncodedSlice(s: WTFStringPtr): EncodedSlice;
    fn Bun__WTFString__tryConcat3(
        a: EncodedSlice,
        b: EncodedSlice,
        c: EncodedSlice,
        out_str: *WTFStringPtr!,
    ): bool;

    fn Bun__JSString__resolve(heap: JsHeap, s: JSString, out_wtf: *WTFStringPtr!): bool;
    fn Bun__JsHeap__emptyString(heap: JsHeap): JSString;
    fn Bun__JsHeap__adoptString(heap: JsHeap, wtf: WTFStringPtr): JSString;
    fn Bun__JsHeap__tryCreateString(
        heap: JsHeap,
        slice: EncodedSlice,
        out_str: *JSString!,
    ): bool;
    fn Bun__JsHeap__throwInvalidArgValue(
        heap: JsHeap,
        msg_ptr: [*]const u8!,
        msg_len: usize,
    );

    fn Bun__ParsedUrl__fromWtf(wtf: WTFStringPtr): ParsedUrlPtr;
    fn Bun__ParsedUrl__isValid(url: ParsedUrlPtr): bool;
    fn Bun__ParsedUrl__host(url: ParsedUrlPtr): EncodedSlice;
    fn Bun__ParsedUrl__destroy(url: ParsedUrlPtr);

    fn Bun__idna__hasValidPunycode(host: EncodedSlice): bool;
    fn Bun__idna__toUnicode(host: EncodedSlice, out_wtf: *WTFStringPtr!): u8;
    fn Bun__idna__toAscii(wtf: WTFStringPtr, mode: u8, out_wtf: *WTFStringPtr!): u8;
}

/// RAII owning wrapper for a `WTFString`, releasing its ref in `~init()`.
pub struct OwnedWTFString {
    ptr: WTFStringPtr = null,

    static fn fromRaw(ptr: WTFStringPtr): OwnedWTFString {
        return OwnedWTFString{ ptr: ptr };
    }

    static fn empty(): OwnedWTFString {
        return OwnedWTFString{ ptr: unsafe { Bun__WTFString__empty() } };
    }

    fn toEncodedSlice(): EncodedSlice {
        return unsafe { Bun__WTFString__toEncodedSlice(_.ptr) };
    }

    fn takePtr(*_): WTFStringPtr {
        const p = _.ptr;
        _.ptr = null;
        return p;
    }

    ~init() {
        if (_.ptr != null) {
            const p = _.ptr;
            _.ptr = null;
            unsafe { Bun__WTFString__deref(p); }
        }
    }
}

/// RAII owning wrapper for a WHATWG `Parsed` URL, destroyed in `~init()`.
pub struct OwnedParsedUrl {
    ptr: ParsedUrlPtr = null,

    static fn fromRaw(ptr: ParsedUrlPtr): OwnedParsedUrl {
        return OwnedParsedUrl{ ptr: ptr };
    }

    fn isValid(): bool {
        return _.ptr != null && unsafe { Bun__ParsedUrl__isValid(_.ptr) };
    }

    fn host(): EncodedSlice {
        return unsafe { Bun__ParsedUrl__host(_.ptr) };
    }

    ~init() {
        if (_.ptr != null) {
            const p = _.ptr;
            _.ptr = null;
            unsafe { Bun__ParsedUrl__destroy(p); }
        }
    }
}

fn resolveJsString(heap: JsHeap, s: JSString): OwnedWTFString!UrlBindingError {
    let wtf: WTFStringPtr = null;
    const ok = unsafe { Bun__JSString__resolve(heap, s, &wtf) };
    if (!ok) {
        return error.JsException;
    }
    return OwnedWTFString.fromRaw(wtf);
}

/// Parse `domain` as the `hostname` setter of a `ws:` URL, which is what Node runs.
fn parseAsHost(heap: JsHeap, domain: JSString): (OwnedParsedUrl?)!UrlBindingError {
    const resolved = resolveJsString(heap, domain)?;
    const domain_slice = resolved.toEncodedSlice();
    const host = domain_slice.trunc(domain_slice.countWhileHost());

    const is_refused = if (host.hasPrefixAscii("["))
        host.charAt(host.len - 1) != @as(u16, ']')
    else
        host.len == 0 || host.containsAscii(':') || host.containsAscii('@');
    if (is_refused) {
        return null;
    }

    let concat_ptr: WTFStringPtr = null;
    const concat_ok = unsafe {
        Bun__WTFString__tryConcat3(
            EncodedSlice.latin1("ws://"),
            host,
            EncodedSlice.latin1("/"),
            &concat_ptr,
        )
    };
    if (!concat_ok) {
        return error.AllocError;
    }
    const concat_wtf = OwnedWTFString.fromRaw(concat_ptr);
    const parsed_raw = unsafe { Bun__ParsedUrl__fromWtf(concat_wtf.ptr) };
    const url = OwnedParsedUrl.fromRaw(parsed_raw);
    if (url.isValid() && unsafe { Bun__idna__hasValidPunycode(url.host()) }) {
        return move url;
    }
    return null;
}

pub fn domainToAscii(heap: JsHeap, domain: JSString): JSString!UrlBindingError {
    const maybe_url = parseAsHost(heap, domain)?;
    if (url := maybe_url) {
        let out_str: JSString = null;
        const ok = unsafe { Bun__JsHeap__tryCreateString(heap, url.host(), &out_str) };
        if (!ok) {
            return error.AllocError;
        }
        return out_str;
    }
    return unsafe { Bun__JsHeap__emptyString(heap) };
}

pub fn domainToUnicode(heap: JsHeap, domain: JSString): JSString!UrlBindingError {
    const maybe_url = parseAsHost(heap, domain)?;
    if (url := maybe_url) {
        let out_wtf: WTFStringPtr = null;
        const status = unsafe { Bun__idna__toUnicode(url.host(), &out_wtf) };
        if (status == @intFromEnum(IdnaStatus.Ok)) {
            return unsafe { Bun__JsHeap__adoptString(heap, out_wtf) };
        }
        if (status == @intFromEnum(IdnaStatus.OutOfMemory)) {
            return error.AllocError;
        }
    }
    return unsafe { Bun__JsHeap__emptyString(heap) };
}

pub fn idnaToAscii(heap: JsHeap, move domain: OwnedWTFString): JSString {
    let out_wtf: WTFStringPtr = null;
    const status = unsafe {
        Bun__idna__toAscii(domain.ptr, @intFromEnum(IdnaMode.Default), &out_wtf)
    };
    if (status == @intFromEnum(IdnaStatus.Ok)) {
        return unsafe { Bun__JsHeap__adoptString(heap, out_wtf) };
    }
    let empty_wtf = OwnedWTFString.empty();
    return unsafe { Bun__JsHeap__adoptString(heap, empty_wtf.takePtr()) };
}

fn orCannotConvert(
    heap: JsHeap,
    status: u8,
    out_wtf: WTFStringPtr,
    error_message: []const u8,
): JSString!UrlBindingError {
    if (status == @intFromEnum(IdnaStatus.Ok)) {
        return unsafe { Bun__JsHeap__adoptString(heap, out_wtf) };
    }
    unsafe {
        Bun__JsHeap__throwInvalidArgValue(heap, error_message.ptr, error_message.len);
    }
    return error.InvalidArgValue;
}

pub fn icuToAscii(heap: JsHeap, move domain: OwnedWTFString, lenient: bool): JSString!UrlBindingError {
    const mode = if (lenient) @intFromEnum(IdnaMode.Lenient) else @intFromEnum(IdnaMode.Default);
    let out_wtf: WTFStringPtr = null;
    const status = unsafe { Bun__idna__toAscii(domain.ptr, mode, &out_wtf) };
    return orCannotConvert(heap, status, out_wtf, "Cannot convert name to ASCII");
}

pub fn icuToUnicode(heap: JsHeap, domain: JSString): JSString!UrlBindingError {
    const resolved = resolveJsString(heap, domain)?;
    let out_wtf: WTFStringPtr = null;
    const status = unsafe { Bun__idna__toUnicode(resolved.toEncodedSlice(), &out_wtf) };
    return orCannotConvert(heap, status, out_wtf, "Cannot convert name to Unicode");
}
