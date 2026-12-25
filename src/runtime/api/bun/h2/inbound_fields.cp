// Source: bun-v1.5.0 src/runtime/api/bun/h2/inbound_fields.rs | Eco: bun-only

//! What JavaScript gets for a header block that was received.

pub type JsHeap = *!?;
pub type JSValue = i64;
pub type JSString = *!?;
pub type JSArray = *!?;
pub type JSObject = *!?;
pub type JSIdentifier = *!?;

pub const JS_UNDEFINED: JSValue = 0;

pub err H2InboundError {
    AllocError,
    JsException,
    NameTooLong,
}

/// HTTP/2 pseudo-header names matching `H2PseudoHeader`.
pub enum H2PseudoHeader: u8 {
    Authority = 0,
    Method = 1,
    Path = 2,
    Scheme = 3,
    Status = 4,
}

/// Array storage hint matching `bun_jsc::js_array::ArrayStorage`.
pub enum ArrayStorageKind: u8 {
    ForString = 0,
    Undecided = 1,
}

pub const IS_SENSITIVE: u32 = 1 << 31;

/// Packed lengths for a single inbound header entry.
pub struct Lengths {
    /// Name byte length OR'd with `IS_SENSITIVE`.
    name: u32 = 0,
    value: u32 = 0,
}

pub @c {
    fn Bun__H2Buf__allocBytes(cap: usize): ([*]u8!)?;
    fn Bun__H2Buf__freeBytes(ptr: ([*]u8!)?, cap: usize);
    fn Bun__H2Buf__allocLengths(cap: usize): ([*]Lengths!)?;
    fn Bun__H2Buf__freeLengths(ptr: ([*]Lengths!)?, cap: usize);

    fn Bun__HTTPHeaderName__fromBytes(ptr: [*]const u8!, len: usize, out_id: *u16!): bool;
    fn Bun__HTTPHeaderName__toJsString(id: u16, heap: JsHeap): JSString;
    fn Bun__HTTPHeaderName__isSetCookie(id: u16): bool;
    fn Bun__HTTPHeaderName__isCookie(id: u16): bool;
    fn Bun__H2PseudoHeader__toJsString(pseudo: u8, heap: JsHeap): JSString;

    fn Bun__JsHeap__createArrayOfHoles(
        heap: JsHeap,
        len: u32,
        storage_kind: u8,
        out_arr: *JSArray!,
    ): bool;
    fn Bun__JsHeap__createObjectWithoutPrototype(heap: JsHeap): JSObject;
    fn Bun__JsHeap__createAtomStringLatin1(heap: JsHeap, ptr: [*]const u8!, len: usize): JSString;
    fn Bun__JsHeap__createLatin1String(heap: JsHeap, ptr: [*]const u8!, len: usize): JSString;
    fn Bun__JsHeap__concatStrings3(
        heap: JsHeap,
        a: JSString,
        b: JSString,
        c: JSString,
        out_str: *JSString!,
    ): bool;
    fn Bun__JsHeap__createArray3(
        heap: JsHeap,
        a: JSValue,
        b: JSValue,
        c: JSValue,
        out_arr: *JSValue!,
    ): bool;
    fn Bun__JsHeap__toJsI32(heap: JsHeap, n: i32, out_val: *JSValue!): bool;

    fn Bun__JSString__asValue(s: JSString): JSValue;
    fn Bun__JSString__toIdentifier(s: JSString): JSIdentifier;
    fn Bun__JSString__toInt32(s: JSString, heap: JsHeap, out_n: *i32!): bool;
    fn Bun__JSArray__asValue(arr: JSArray): JSValue;
    fn Bun__JSArray__length(arr: JSArray): u32;
    fn Bun__JSArray__putElement(arr: JSArray, heap: JsHeap, index: u32, val: JSValue): bool;
    fn Bun__JSObject__asValue(obj: JSObject): JSValue;
    fn Bun__JSObject__getByIdentifier(
        obj: JSObject,
        heap: JsHeap,
        ident: JSIdentifier,
        out_val: *JSValue!,
    ): bool;
    fn Bun__JSObject__putByIdentifier(
        obj: JSObject,
        heap: JsHeap,
        ident: JSIdentifier,
        val: JSValue,
    ): bool;
    fn Bun__JSObject__putUnderRegisteredSymbol(
        obj: JSObject,
        heap: JsHeap,
        key_ptr: [*]const u8!,
        key_len: usize,
        val: JSValue,
    );
    fn Bun__JSValue__downcastString(val: JSValue): JSString;
}

fn eqBytes(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) {
        return false;
    }
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (a[i] != b[i]) {
            return false;
        }
    }
    return true;
}

pub fn findPseudoHeader(name: []const u8): H2PseudoHeader? {
    if (eqBytes(name, ":authority")) return .Authority;
    if (eqBytes(name, ":method")) return .Method;
    if (eqBytes(name, ":path")) return .Path;
    if (eqBytes(name, ":scheme")) return .Scheme;
    if (eqBytes(name, ":status")) return .Status;
    return null;
}

/// Headers that take at most one value in Node's `node:http2` (mirrors `outbound_fields::takes_one_value`).
pub fn takesOneValue(name: []const u8): bool {
    if (name.len == 2) return eqBytes(name, "tk");
    if (name.len == 3) return eqBytes(name, "age") || eqBytes(name, "dnt");
    if (name.len == 4) {
        return eqBytes(name, "date") || eqBytes(name, "etag")
            || eqBytes(name, "from") || eqBytes(name, "host");
    }
    if (name.len == 5) return eqBytes(name, ":path") || eqBytes(name, "range");
    if (name.len == 7) {
        return eqBytes(name, ":status") || eqBytes(name, ":method")
            || eqBytes(name, ":scheme") || eqBytes(name, "expires")
            || eqBytes(name, "referer");
    }
    if (name.len == 8) {
        return eqBytes(name, "if-match") || eqBytes(name, "if-range")
            || eqBytes(name, "location");
    }
    if (name.len == 9) return eqBytes(name, ":protocol");
    if (name.len == 10) return eqBytes(name, ":authority") || eqBytes(name, "user-agent");
    if (name.len == 11) return eqBytes(name, "content-md5") || eqBytes(name, "retry-after");
    if (name.len == 12) return eqBytes(name, "content-type") || eqBytes(name, "max-forwards");
    if (name.len == 13) {
        return eqBytes(name, "authorization") || eqBytes(name, "content-range")
            || eqBytes(name, "if-none-match") || eqBytes(name, "last-modified");
    }
    if (name.len == 14) return eqBytes(name, "content-length");
    if (name.len == 16) {
        return eqBytes(name, "content-encoding") || eqBytes(name, "content-language")
            || eqBytes(name, "content-location");
    }
    if (name.len == 17) return eqBytes(name, "if-modified-since");
    if (name.len == 19) {
        return eqBytes(name, "if-unmodified-since") || eqBytes(name, "proxy-authorization");
    }
    if (name.len == 22) {
        return eqBytes(name, "access-control-max-age") || eqBytes(name, "x-content-type-options");
    }
    if (name.len == 25) return eqBytes(name, "upgrade-insecure-requests");
    if (name.len == 29) return eqBytes(name, "access-control-request-method");
    if (name.len == 32) return eqBytes(name, "access-control-allow-credentials");
    return false;
}

/// Owned accumulator for decoded HTTP/2 inbound headers, freed deterministically in `~init()`.
pub struct InboundFields {
    bytes_ptr: ([*]u8!)? = null,
    bytes_len: usize = 0,
    bytes_cap: usize = 0,
    lengths_ptr: ([*]Lengths!)? = null,
    lengths_len: usize = 0,
    lengths_cap: usize = 0,

    fn ensureBytesCap(*_, needed: usize): void!H2InboundError {
        if (needed <= _.bytes_cap) {
            return;
        }
        let new_cap: usize = if (_.bytes_cap == 0) 256 else _.bytes_cap * 2;
        while (new_cap < needed) {
            new_cap *= 2;
        }
        const mem = unsafe { Bun__H2Buf__allocBytes(new_cap) };
        if (mem == null) {
            return error.AllocError;
        }
        let dst = mem.?;
        if (_.bytes_ptr != null && _.bytes_len > 0) {
            const src = _.bytes_ptr.?;
            let i: usize = 0;
            while (i < _.bytes_len) : (i += 1) {
                unsafe { dst[i] = src[i]; }
            }
        }
        if (_.bytes_ptr != null) {
            unsafe { Bun__H2Buf__freeBytes(_.bytes_ptr, _.bytes_cap); }
        }
        _.bytes_ptr = dst;
        _.bytes_cap = new_cap;
    }

    fn ensureLengthsCap(*_, needed: usize): void!H2InboundError {
        if (needed <= _.lengths_cap) {
            return;
        }
        let new_cap: usize = if (_.lengths_cap == 0) 16 else _.lengths_cap * 2;
        while (new_cap < needed) {
            new_cap *= 2;
        }
        const mem = unsafe { Bun__H2Buf__allocLengths(new_cap) };
        if (mem == null) {
            return error.AllocError;
        }
        let dst = mem.?;
        if (_.lengths_ptr != null && _.lengths_len > 0) {
            const src = _.lengths_ptr.?;
            let i: usize = 0;
            while (i < _.lengths_len) : (i += 1) {
                unsafe { dst[i] = src[i]; }
            }
        }
        if (_.lengths_ptr != null) {
            unsafe { Bun__H2Buf__freeLengths(_.lengths_ptr, _.lengths_cap); }
        }
        _.lengths_ptr = dst;
        _.lengths_cap = new_cap;
    }

    fn push(*_, name: []const u8, value: []const u8, is_sensitive: bool): void!H2InboundError {
        if (name.len >= @as(usize, IS_SENSITIVE)) {
            return error.NameTooLong;
        }
        _.ensureBytesCap(_.bytes_len + name.len + value.len)?;
        _.ensureLengthsCap(_.lengths_len + 1)?;
        let dst = _.bytes_ptr.?;
        let i: usize = 0;
        while (i < name.len) : (i += 1) {
            unsafe { dst[_.bytes_len + i] = name[i]; }
        }
        _.bytes_len += name.len;
        let j: usize = 0;
        while (j < value.len) : (j += 1) {
            unsafe { dst[_.bytes_len + j] = value[j]; }
        }
        _.bytes_len += value.len;
        const flag: u32 = if (is_sensitive) IS_SENSITIVE else 0;
        const entry = Lengths{
            name: @as(u32, @intCast(name.len)) | flag,
            value: @as(u32, @intCast(value.len)),
        };
        let ldst = _.lengths_ptr.?;
        unsafe { ldst[_.lengths_len] = entry; }
        _.lengths_len += 1;
    }

    fn clear(*_, max_retained_bytes: usize) {
        if (_.bytes_cap > max_retained_bytes && _.bytes_ptr != null) {
            unsafe { Bun__H2Buf__freeBytes(_.bytes_ptr, _.bytes_cap); }
            _.bytes_ptr = null;
            _.bytes_cap = 0;
        }
        if (_.lengths_cap * @sizeOf(Lengths) > max_retained_bytes && _.lengths_ptr != null) {
            unsafe { Bun__H2Buf__freeLengths(_.lengths_ptr, _.lengths_cap); }
            _.lengths_ptr = null;
            _.lengths_cap = 0;
        }
        _.bytes_len = 0;
        _.lengths_len = 0;
    }

    fn memoryCost(): usize {
        return _.bytes_cap + _.lengths_cap * @sizeOf(Lengths);
    }

    /// `[rawHeaders, headers, sensitiveNames]`. `headers` is what `toHeaderObject()` of Node makes.
    fn toJs(heap: JsHeap): JSValue!H2InboundError {
        let raw: JSArray = null;
        const raw_len = @as(u32, @intCast(_.lengths_len)) * 2;
        if (!unsafe {
            Bun__JsHeap__createArrayOfHoles(heap, raw_len, @intFromEnum(ArrayStorageKind.ForString), &raw)
        }) {
            return error.JsException;
        }
        const headers = unsafe { Bun__JsHeap__createObjectWithoutPrototype(heap) };
        let sensitive: JSArray = null;
        if (!unsafe {
            Bun__JsHeap__createArrayOfHoles(heap, 0, @intFromEnum(ArrayStorageKind.Undecided), &sensitive)
        }) {
            return error.JsException;
        }
        let cookies: JSArray = null;

        let offset: usize = 0;
        let idx: usize = 0;
        while (idx < _.lengths_len) : (idx += 1) {
            const entry = unsafe { _.lengths_ptr.?[idx] };
            const name_len = @as(usize, entry.name & ~IS_SENSITIVE);
            const value_len = @as(usize, entry.value);
            const is_sens = (entry.name & IS_SENSITIVE) != 0;

            const name = if (name_len == 0) "" else unsafe { _.bytes_ptr.?[offset .. offset + name_len] };
            offset += name_len;
            const val_bytes = if (value_len == 0) "" else unsafe { _.bytes_ptr.?[offset .. offset + value_len] };
            offset += value_len;

            let known_id: u16 = 0;
            const is_known = unsafe { Bun__HTTPHeaderName__fromBytes(name.ptr, name.len, &known_id) };
            let js_name: JSString = null;
            if (is_known) {
                js_name = unsafe { Bun__HTTPHeaderName__toJsString(known_id, heap) };
            } else if (pseudo := findPseudoHeader(name)) {
                js_name = unsafe { Bun__H2PseudoHeader__toJsString(@intFromEnum(pseudo), heap) };
            } else {
                js_name = unsafe { Bun__JsHeap__createAtomStringLatin1(heap, name.ptr, name.len) };
            }

            const js_val_str = unsafe { Bun__JsHeap__createLatin1String(heap, val_bytes.ptr, val_bytes.len) };
            const js_name_val = unsafe { Bun__JSString__asValue(js_name) };
            const js_val_val = unsafe { Bun__JSString__asValue(js_val_str) };
            const raw_index = @as(u32, @intCast(idx)) * 2;
            if (!unsafe { Bun__JSArray__putElement(raw, heap, raw_index, js_name_val) }) {
                return error.JsException;
            }
            if (!unsafe { Bun__JSArray__putElement(raw, heap, raw_index + 1, js_val_val) }) {
                return error.JsException;
            }
            if (is_sens) {
                const sens_len = unsafe { Bun__JSArray__length(sensitive) };
                if (!unsafe { Bun__JSArray__putElement(sensitive, heap, sens_len, js_name_val) }) {
                    return error.JsException;
                }
            }

            const ident = unsafe { Bun__JSString__toIdentifier(js_name) };
            let final_val: JSValue = js_val_val;
            if (is_known && unsafe { Bun__HTTPHeaderName__isSetCookie(known_id) }) {
                if (cookies != null) {
                    const clen = unsafe { Bun__JSArray__length(cookies) };
                    if (!unsafe { Bun__JSArray__putElement(cookies, heap, clen, js_val_val) }) {
                        return error.JsException;
                    }
                    continue;
                }
                let first: JSArray = null;
                if (!unsafe {
                    Bun__JsHeap__createArrayOfHoles(heap, 1, @intFromEnum(ArrayStorageKind.ForString), &first)
                }) {
                    return error.JsException;
                }
                if (!unsafe { Bun__JSArray__putElement(first, heap, 0, js_val_val) }) {
                    return error.JsException;
                }
                cookies = first;
                final_val = unsafe { Bun__JSArray__asValue(first) };
            } else {
                let existing_val: JSValue = JS_UNDEFINED;
                const has_existing = unsafe {
                    Bun__JSObject__getByIdentifier(headers, heap, ident, &existing_val)
                };
                if (has_existing) {
                    const existing_str = unsafe { Bun__JSValue__downcastString(existing_val) };
                    if (existing_str == null || takesOneValue(name)) {
                        continue;
                    }
                    const is_cookie = is_known && unsafe { Bun__HTTPHeaderName__isCookie(known_id) };
                    const sep_bytes: []const u8 = if (is_cookie) "; " else ", ";
                    const sep_str = unsafe {
                        Bun__JsHeap__createLatin1String(heap, sep_bytes.ptr, sep_bytes.len)
                    };
                    let joined: JSString = null;
                    if (!unsafe {
                        Bun__JsHeap__concatStrings3(heap, existing_str, sep_str, js_val_str, &joined)
                    }) {
                        return error.JsException;
                    }
                    final_val = unsafe { Bun__JSString__asValue(joined) };
                } else if (eqBytes(name, ":status")) {
                    let status_num: i32 = 0;
                    if (!unsafe { Bun__JSString__toInt32(js_val_str, heap, &status_num) }) {
                        return error.JsException;
                    }
                    if (!unsafe { Bun__JsHeap__toJsI32(heap, status_num, &final_val) }) {
                        return error.JsException;
                    }
                }
            }
            if (!unsafe { Bun__JSObject__putByIdentifier(headers, heap, ident, final_val) }) {
                return error.JsException;
            }
        }

        const sym_key: []const u8 = "nodejs.http2.sensitiveHeaders";
        const sens_val = unsafe { Bun__JSArray__asValue(sensitive) };
        unsafe {
            Bun__JSObject__putUnderRegisteredSymbol(headers, heap, sym_key.ptr, sym_key.len, sens_val);
        }
        const sens_out = if (unsafe { Bun__JSArray__length(sensitive) } == 0)
            JS_UNDEFINED
        else
            sens_val;

        let out_arr: JSValue = JS_UNDEFINED;
        if (!unsafe {
            Bun__JsHeap__createArray3(
                heap,
                Bun__JSArray__asValue(raw),
                Bun__JSObject__asValue(headers),
                sens_out,
                &out_arr,
            )
        }) {
            return error.JsException;
        }
        return out_arr;
    }

    ~init() {
        if (_.bytes_ptr != null) {
            const p = _.bytes_ptr;
            const c = _.bytes_cap;
            _.bytes_ptr = null;
            _.bytes_len = 0;
            _.bytes_cap = 0;
            unsafe { Bun__H2Buf__freeBytes(p, c); }
        }
        if (_.lengths_ptr != null) {
            const lp = _.lengths_ptr;
            const lc = _.lengths_cap;
            _.lengths_ptr = null;
            _.lengths_len = 0;
            _.lengths_cap = 0;
            unsafe { Bun__H2Buf__freeLengths(lp, lc); }
        }
    }
}
