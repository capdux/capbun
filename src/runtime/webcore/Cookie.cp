// Source: bun-v1.5.0 src/runtime/webcore/Cookie.rs | Eco: decouple

//! `Bun.Cookie` — RFC 6265 cookie parsing, validation, serialization, and JSC bindings.

pub type JsHeapHandle = *!?;
pub type JsScopeHandle = *!?;
pub type JsStructureHandle = *!?;
pub type JsWrapperHandle = *!?;
pub type WTFStringHandle = *!?;
pub type CookieDataHandle = *!?;
pub type CursorHandle = *!?;
pub type JSValue = i64;
pub type JSObject = i64;
pub type JSString = i64;

pub const JSVALUE_NULL: JSValue = 2;
pub const JSVALUE_UNDEFINED: JSValue = 10;
pub const MAX_STRING_LENGTH: usize = 0x7FFF_FFFF;

pub const INVALID_SAME_SITE_MSG: string =
    "Invalid sameSite value. Must be 'strict', 'lax', or 'none'";
pub const INVALID_NAME_MSG: string = "Invalid cookie name: contains invalid characters";
pub const INVALID_PATH_MSG: string = "Invalid cookie path: contains invalid characters";
pub const INVALID_DOMAIN_MSG: string = "Invalid cookie domain: contains invalid characters";

pub err CookieError {
    OutOfMemory,
    InvalidName,
    InvalidPath,
    InvalidDomain,
    InvalidSameSite,
    InvalidCookieString,
    InvalidExpires,
    NotEnoughArguments,
    OptionsMustBeObject,
    NonFiniteMaxAge,
    JsThrown,
}

pub enum CookieSameSite: u8 {
    Strict = 0,
    Lax = 1,
    None = 2,
}

pub enum CookieOption: u8 {
    Name = 0,
    Value = 1,
    Domain = 2,
    Path = 3,
    Expires = 4,
    MaxAge = 5,
    Secure = 6,
    HttpOnly = 7,
    Partitioned = 8,
    SameSite = 9,
}

@c pub struct RawBytes {
    ptr: ([*]u8!)?,
    len: usize,
}

@c pub struct CookieFlagsRaw {
    expires: i64,
    max_age: f64,
    has_expires: bool,
    secure: bool,
    http_only: bool,
    partitioned: bool,
    same_site: u8,
}

pub @c {
    fn Bun__Cookie__allocBytes(len: usize): ([*]u8!)?;
    fn Bun__Cookie__freeBytes(ptr: ([*]u8!)?, len: usize);

    fn Bun__Cookie__wtfEmpty(): WTFStringHandle;
    fn Bun__Cookie__wtfClone(s: WTFStringHandle): WTFStringHandle;
    fn Bun__Cookie__wtfDrop(s: WTFStringHandle);
    fn Bun__Cookie__wtfLen(s: WTFStringHandle): usize;
    fn Bun__Cookie__wtfByteLen(s: WTFStringHandle): usize;
    fn Bun__Cookie__wtfCopyUtf8(s: WTFStringHandle, out: *RawBytes!): bool;
    fn Bun__Cookie__wtfFromBytes(ptr: ([*]const u8!)?, len: usize): WTFStringHandle;
    fn Bun__Cookie__wtfFromAsciiLowercase(ptr: ([*]const u8!)?, len: usize): WTFStringHandle;
    fn Bun__Cookie__wtfTryLatin1With(len: usize, ctx: *!?, write_cb: *!?): WTFStringHandle;

    fn Bun__Cookie__isValidHeaderValue(ptr: ([*]const u8!)?, len: usize): bool;
    fn Bun__Cookie__parseLegacyDate(ptr: ([*]const u8!)?, len: usize): f64;
    fn Bun__Cookie__writeUtcString(buf: [*]u8!, buf_len: usize, millis: i64): usize;
    fn Bun__Cookie__dtoa(buf: [*]u8!, buf_len: usize, value: f64): usize;
    fn Bun__Cookie__uriEncodedLength(ptr: ([*]const u8!)?, len: usize): usize;
    fn Bun__Cookie__uriEncode(
        src_ptr: ([*]const u8!)?,
        src_len: usize,
        dst_ptr: [*]u8!,
        dst_len: usize,
    ): usize;
    fn Bun__Cookie__uriDecode(ptr: ([*]const u8!)?, len: usize): WTFStringHandle;
    fn Bun__Cookie__nanoTimestamp(): i128;

    fn Bun__Cookie__dataNew(
        name: WTFStringHandle,
        value: WTFStringHandle,
        domain: WTFStringHandle,
        path: WTFStringHandle,
        flags: *const CookieFlagsRaw!,
    ): CookieDataHandle;
    fn Bun__Cookie__dataRef(data: CookieDataHandle): CookieDataHandle;
    fn Bun__Cookie__dataUnref(data: CookieDataHandle);
    fn Bun__Cookie__dataGetName(data: CookieDataHandle): WTFStringHandle;
    fn Bun__Cookie__dataGetValue(data: CookieDataHandle): WTFStringHandle;
    fn Bun__Cookie__dataReplaceValue(data: CookieDataHandle, value: WTFStringHandle): WTFStringHandle;
    fn Bun__Cookie__dataGetDomain(data: CookieDataHandle): WTFStringHandle;
    fn Bun__Cookie__dataReplaceDomain(data: CookieDataHandle, domain: WTFStringHandle): WTFStringHandle;
    fn Bun__Cookie__dataGetPath(data: CookieDataHandle): WTFStringHandle;
    fn Bun__Cookie__dataReplacePath(data: CookieDataHandle, path: WTFStringHandle): WTFStringHandle;
    fn Bun__Cookie__dataGetFlags(data: CookieDataHandle, out: *CookieFlagsRaw!);
    fn Bun__Cookie__dataSetFlags(data: CookieDataHandle, flags: *const CookieFlagsRaw!);
    fn Bun__Cookie__dataGetHasParsedValue(data: CookieDataHandle): bool;
    fn Bun__Cookie__dataSetHasParsedValue(data: CookieDataHandle, v: bool);
    fn Bun__Cookie__dataMemoryCost(data: CookieDataHandle): usize;

    fn Bun__Cookie__scopeHeap(cx: JsScopeHandle): JsHeapHandle;
    fn Bun__Cookie__getOption(cx: JsScopeHandle, options: JSObject, option: u8, out_val: *JSValue!): bool;
    fn Bun__Cookie__isUndefinedOrNull(v: JSValue): bool;
    fn Bun__Cookie__isDate(v: JSValue): bool;
    fn Bun__Cookie__isNumber(v: JSValue): bool;
    fn Bun__Cookie__isString(v: JSValue): bool;
    fn Bun__Cookie__isObject(v: JSValue): bool;
    fn Bun__Cookie__getNumber(v: JSValue, out_num: *f64!): bool;
    fn Bun__Cookie__getUnixTimestamp(v: JSValue): f64;
    fn Bun__Cookie__toBoolean(v: JSValue): bool;
    fn Bun__Cookie__toNumber(cx: JsScopeHandle, v: JSValue, out_num: *f64!): bool;
    fn Bun__Cookie__stringConvertUsv(cx: JsScopeHandle, v: JSValue, out_str: *WTFStringHandle!): bool;
    fn Bun__Cookie__textResolve(heap: JsHeapHandle, text: JSString, out_str: *WTFStringHandle!): bool;
    fn Bun__Cookie__textIsEmpty(text: JSString): bool;
    fn Bun__Cookie__heapTypeError(heap: JsHeapHandle, ptr: ([*]const u8!)?, len: usize);
    fn Bun__Cookie__heapRangeError(heap: JsHeapHandle, ptr: ([*]const u8!)?, len: usize);
    fn Bun__Cookie__heapInvalidExpiresError(cx: JsScopeHandle, value: JSValue);
    fn Bun__Cookie__heapNotEnoughArgs(heap: JsHeapHandle);
    fn Bun__Cookie__heapOutOfMemory(heap: JsHeapHandle);
    fn Bun__Cookie__heapCreateStringWithCache(heap: JsHeapHandle, s: WTFStringHandle): JSString;
    fn Bun__Cookie__heapCreateLatin1String(heap: JsHeapHandle, ptr: ([*]const u8!)?, len: usize): JSString;
    fn Bun__Cookie__heapAdoptString(heap: JsHeapHandle, s: WTFStringHandle): JSString;
    fn Bun__Cookie__heapReleaseWtf(heap: JsHeapHandle, s: WTFStringHandle): bool;
    fn Bun__Cookie__heapCreateDate(heap: JsHeapHandle, millis: f64): JSValue;
    fn Bun__Cookie__heapNumber(n: f64): JSValue;
    fn Bun__Cookie__sameSiteToJsString(heap: JsHeapHandle, same_site: u8): JSString;
    fn Bun__Cookie__jsGetCachedExpires(wrapper: JsWrapperHandle, heap: JsHeapHandle, out_val: *JSValue!): bool;
    fn Bun__Cookie__jsSetCachedExpires(wrapper: JsWrapperHandle, heap: JsHeapHandle, date: JSValue);
    fn Bun__Cookie__jsClearCachedExpires(wrapper: JsWrapperHandle);
    fn Bun__Cookie__wrapNew(structure: JsStructureHandle, heap: JsHeapHandle, data: CookieDataHandle): JsWrapperHandle;
    fn Bun__Cookie__wrapIntoJs(heap: JsHeapHandle, data: CookieDataHandle): JsWrapperHandle;
    fn Bun__Cookie__bytesCopy(heap: JsHeapHandle, bytes_val: JSValue, out: *RawBytes!): bool;
}

/// Owned byte buffer with deterministic RAII deallocation.
pub struct OwnedBytes {
    raw: RawBytes = RawBytes{ ptr: null, len: 0 },

    static fn alloc(len: usize): OwnedBytes? {
        if (len == 0) {
            return OwnedBytes{ raw: RawBytes{ ptr: null, len: 0 } };
        }
        const ptr = unsafe { Bun__Cookie__allocBytes(len) };
        if (p := ptr) {
            return OwnedBytes{ raw: RawBytes{ ptr: p, len: len } };
        }
        return null;
    }

    fn slice(): []const u8 {
        if (_.raw.len == 0) return "";
        if (p := _.raw.ptr) {
            return unsafe { p[0.._.raw.len] };
        }
        return "";
    }

    fn writeAt(*_, offset: usize, data: []const u8): usize {
        if (data.len == 0) return offset;
        if (p := _.raw.ptr) {
            if (offset + data.len <= _.raw.len) {
                unsafe { @memcpy(p[offset..offset + data.len], data); }
                return offset + data.len;
            }
        }
        return offset;
    }

    ~init() {
        if (p := _.raw.ptr) {
            const n = _.raw.len;
            _.raw.ptr = null;
            _.raw.len = 0;
            unsafe { Bun__Cookie__freeBytes(p, n); }
        }
    }
}

/// Owned WTFString handle with deterministic RAII deallocation.
pub struct OwnedWtf {
    handle: WTFStringHandle = null,

    static fn empty(): OwnedWtf {
        return OwnedWtf{ handle: unsafe { Bun__Cookie__wtfEmpty() } };
    }

    static fn fromBytes(bytes: []const u8): OwnedWtf? {
        const ptr: ([*]const u8!)? = if (bytes.len == 0) null else bytes.ptr;
        const h = unsafe { Bun__Cookie__wtfFromBytes(ptr, bytes.len) };
        if (h == null) return null;
        return OwnedWtf{ handle: h };
    }

    static fn fromAsciiLowercase(bytes: []const u8): OwnedWtf? {
        const ptr: ([*]const u8!)? = if (bytes.len == 0) null else bytes.ptr;
        const h = unsafe { Bun__Cookie__wtfFromAsciiLowercase(ptr, bytes.len) };
        if (h == null) return null;
        return OwnedWtf{ handle: h };
    }

    fn isNull(): bool {
        return _.handle == null;
    }

    fn length(): usize {
        if (_.handle == null) return 0;
        return unsafe { Bun__Cookie__wtfLen(_.handle) };
    }

    fn byteLength(): usize {
        if (_.handle == null) return 0;
        return unsafe { Bun__Cookie__wtfByteLen(_.handle) };
    }

    fn toUtf8Bytes(): OwnedBytes? {
        if (_.handle == null) {
            return OwnedBytes{ raw: RawBytes{ ptr: null, len: 0 } };
        }
        let raw = RawBytes{ ptr: null, len: 0 };
        const ok = unsafe { Bun__Cookie__wtfCopyUtf8(_.handle, &raw) };
        if (!ok) return null;
        return OwnedBytes{ raw: raw };
    }

    fn take(*_): WTFStringHandle {
        const h = _.handle;
        _.handle = null;
        return h;
    }

    ~init() {
        if (_.handle != null) {
            const h = _.handle;
            _.handle = null;
            unsafe { Bun__Cookie__wtfDrop(h); }
        }
    }
}

/// Pure RFC 6265 byte classification helpers.
pub fn isNameByte(b: u8): bool {
    return (b >= 0x21 && b <= 0x3a) || b == 0x3c || (b >= 0x3e && b <= 0x7e);
}

pub fn isPathByte(b: u8): bool {
    return (b >= 0x20 && b <= 0x3a) || (b >= 0x3d && b <= 0x7e);
}

/// <https://www.rfc-editor.org/rfc/rfc6265#section-4.1.1>
pub fn isCookieOctet(b: u8): bool {
    return b == 0x21
        || (b >= 0x23 && b <= 0x2b)
        || (b >= 0x2d && b <= 0x3a)
        || (b >= 0x3c && b <= 0x5b)
        || (b >= 0x5d && b <= 0x7e);
}

pub fn isDomainByte(b: u8): bool {
    return b == '-' || b == '.' || (b >= '0' && b <= '9') || (b >= 'a' && b <= 'z');
}

pub fn isMadeOfName(bytes: []const u8): bool {
    for (b of bytes) {
        if (!isNameByte(b)) return false;
    }
    return true;
}

pub fn isMadeOfPath(bytes: []const u8): bool {
    for (b of bytes) {
        if (!isPathByte(b)) return false;
    }
    return true;
}

pub fn isMadeOfDomain(bytes: []const u8): bool {
    for (b of bytes) {
        if (!isDomainByte(b)) return false;
    }
    return true;
}

/// Whether `value` is a `cookie-value`, which can be wrapped in double quotes.
pub fn isCookieValue(value: []const u8): bool {
    const is_quoted = value.len >= 2 && value[0] == 0x22 && value[value.len - 1] == 0x22;
    const octets = if (is_quoted) value[1..value.len - 1] else value;
    for (b of octets) {
        if (!isCookieOctet(b)) return false;
    }
    return true;
}

pub fn hasAsciiUppercase(bytes: []const u8): bool {
    for (b of bytes) {
        if (b >= 'A' && b <= 'Z') return true;
    }
    return false;
}

pub fn eqIgnoreAsciiCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        const la = if (a[i] >= 'A' && a[i] <= 'Z') a[i] + 32 else a[i];
        const lb = if (b[i] >= 'A' && b[i] <= 'Z') b[i] + 32 else b[i];
        if (la != lb) return false;
    }
    return true;
}

pub fn startsWithIgnoreAsciiCase(text: []const u8, prefix: []const u8): bool {
    if (text.len < prefix.len) return false;
    return eqIgnoreAsciiCase(text[0..prefix.len], prefix);
}

fn isCookieWhitespace(b: u8): bool {
    return b == 0x09 || b == 0x0a || b == 0x0c || b == 0x0d || b == 0x20;
}

pub fn trimCookieText(text: []const u8): []const u8 {
    let start: usize = 0;
    let end: usize = text.len;
    while (start < end && isCookieWhitespace(text[start])) : (start += 1) {}
    while (end > start && isCookieWhitespace(text[end - 1])) : (end -= 1) {}
    return text[start..end];
}

/// Case-insensitive `SameSite` parser.
pub fn sameSiteFrom(text: []const u8): CookieSameSite? {
    if (text.len == 3 && eqIgnoreAsciiCase(text, "lax")) return .Lax;
    if (text.len == 4 && eqIgnoreAsciiCase(text, "none")) return .None;
    if (text.len == 6 && eqIgnoreAsciiCase(text, "strict")) return .Strict;
    return null;
}

pub fn parseDate(text: []const u8): i64? {
    if (text.len == 0) return null;
    const ptr: ([*]const u8!)? = text.ptr;
    const millis = unsafe { Bun__Cookie__parseLegacyDate(ptr, text.len) };
    if (!std.math.isFinite(millis)) return null;
    const out = @as(i64, @intFromFloat(millis));
    return out;
}

/// Parse Max-Age integer seconds; trailing non-digits are ignored per RFC 6265.
pub fn parseMaxAge(text: []const u8): f64? {
    let start: usize = 0;
    while (start < text.len && ((text[start] >= 0x09 && text[start] <= 0x0d) || text[start] == 0x20)) : (start += 1) {}
    if (start >= text.len) return null;
    let pos = start;
    let negative = false;
    if (text[pos] == '+' || text[pos] == '-') {
        negative = text[pos] == '-';
        pos += 1;
    }
    const digit_start = pos;
    while (pos < text.len && text[pos] >= '0' && text[pos] <= '9') : (pos += 1) {}
    if (pos == digit_start) return null;
    let acc: i64 = 0;
    let i = digit_start;
    while (i < pos) : (i += 1) {
        const d: i64 = i64(text[i] - '0');
        const mul = @mulWithOverflow(acc, 10);
        if (mul[1] != 0) return null;
        if (negative) {
            const sub = @subWithOverflow(mul[0], d);
            if (sub[1] != 0) return null;
            acc = sub[0];
        } else {
            const add = @addWithOverflow(mul[0], d);
            if (add[1] != 0) return null;
            acc = add[0];
        }
    }
    const result = @as(f64, @floatFromInt(acc));
    return result;
}

fn findByte(haystack: []const u8, needle: u8): usize? {
    let i: usize = 0;
    while (i < haystack.len) : (i += 1) {
        if (haystack[i] == needle) return i;
    }
    return null;
}

pub struct InvalidError {
    message: string? = null,

    fn emitToHeap(heap: JsHeapHandle) {
        if (msg := _.message) {
            const ptr: ([*]const u8!)? = if (msg.len == 0) null else msg.ptr;
            unsafe { Bun__Cookie__heapTypeError(heap, ptr, msg.len); }
        } else {
            unsafe { Bun__Cookie__heapOutOfMemory(heap); }
        }
    }
}

pub struct Flags {
    expires: i64 = 0,
    max_age: f64 = 0.0,
    has_expires: bool = false,
    has_max_age: bool = false,
    secure: bool = false,
    http_only: bool = false,
    partitioned: bool = false,
    same_site: CookieSameSite = .Lax,

    static fn defaultFlags(): Flags {
        return Flags{
            expires: 0,
            max_age: std.math.nan(f64),
            has_expires: false,
            has_max_age: false,
            secure: false,
            http_only: false,
            partitioned: false,
            same_site: .Lax,
        };
    }

    static fn fromRaw(raw: CookieFlagsRaw): Flags {
        const ss: CookieSameSite = if (raw.same_site == 0)
            .Strict
        else if (raw.same_site == 2)
            .None
        else
            .Lax;
        return Flags{
            expires: raw.expires,
            max_age: raw.max_age,
            has_expires: raw.has_expires,
            has_max_age: !std.math.isNan(raw.max_age),
            secure: raw.secure,
            http_only: raw.http_only,
            partitioned: raw.partitioned,
            same_site: ss,
        };
    }

    fn toRaw(): CookieFlagsRaw {
        const ss: u8 = switch (_.same_site) {
            .Strict => 0,
            .Lax => 1,
            .None => 2,
        };
        return CookieFlagsRaw{
            expires: _.expires,
            max_age: if (_.has_max_age) _.max_age else std.math.nan(f64),
            has_expires: _.has_expires,
            secure: _.secure,
            http_only: _.http_only,
            partitioned: _.partitioned,
            same_site: ss,
        };
    }

    fn getExpires(): i64? {
        if (_.has_expires) return _.expires;
        return null;
    }

    fn setExpires(*_, expires: i64?) {
        if (e := expires) {
            _.has_expires = true;
            _.expires = e;
        } else {
            _.has_expires = false;
            _.expires = 0;
        }
    }

    fn getMaxAge(): f64? {
        if (_.has_max_age && !std.math.isNan(_.max_age)) return _.max_age;
        return null;
    }

    fn setMaxAge(*_, max_age: f64?) {
        if (m := max_age) {
            _.has_max_age = !std.math.isNan(m);
            _.max_age = m;
        } else {
            _.has_max_age = false;
            _.max_age = std.math.nan(f64);
        }
    }
}

pub struct Scope {
    domain: OwnedWtf = OwnedWtf{ handle: null },
    path: OwnedWtf = OwnedWtf{ handle: null },
}

pub fn getOption(cx: JsScopeHandle, options: JSObject, option: CookieOption): (JSValue?)!CookieError {
    let out: JSValue = JSVALUE_UNDEFINED;
    const ok = unsafe { Bun__Cookie__getOption(cx, options, @intFromEnum(option), &out) };
    if (!ok) return error.JsThrown;
    if (out == 0) return null;
    return out;
}

fn getStringOption(cx: JsScopeHandle, options: JSObject, option: CookieOption): OwnedWtf!CookieError {
    const opt = getOption(cx, options, option)?;
    if (v := opt) {
        if (unsafe { Bun__Cookie__isUndefinedOrNull(v) }) {
            return OwnedWtf{ handle: null };
        }
        let h: WTFStringHandle = null;
        if (!unsafe { Bun__Cookie__stringConvertUsv(cx, v, &h) }) {
            return error.JsThrown;
        }
        return OwnedWtf{ handle: h };
    }
    return OwnedWtf{ handle: null };
}

fn parseExpires(cx: JsScopeHandle, value: JSValue): i64!CookieError {
    const heap = unsafe { Bun__Cookie__scopeHeap(cx) };
    if (unsafe { Bun__Cookie__isDate(value) }) {
        const msg = "expires must be a valid Date (or Number)";
        unsafe { Bun__Cookie__heapRangeError(heap, msg.ptr, msg.len); }
        return error.InvalidExpires;
    }
    if (unsafe { Bun__Cookie__isNumber(value) }) {
        const msg = "expires must be a valid Number (or Date)";
        unsafe { Bun__Cookie__heapRangeError(heap, msg.ptr, msg.len); }
        return error.InvalidExpires;
    }
    if (unsafe { Bun__Cookie__isString(value) }) {
        let h: WTFStringHandle = null;
        if (!unsafe { Bun__Cookie__textResolve(heap, value, &h) }) {
            return error.JsThrown;
        }
        const owned = OwnedWtf{ handle: h };
        if (bytes := owned.toUtf8Bytes()) {
            if (ts := parseDate(bytes.slice())) {
                return ts;
            }
        }
        const msg = "Invalid cookie expiration date";
        unsafe { Bun__Cookie__heapTypeError(heap, msg.ptr, msg.len); }
        return error.InvalidExpires;
    }
    unsafe { Bun__Cookie__heapInvalidExpiresError(cx, value); }
    return error.InvalidExpires;
}

fn convertExpires(cx: JsScopeHandle, value: JSValue): (i64?)!CookieError {
    let num: f64 = 0.0;
    if (unsafe { Bun__Cookie__getNumber(value, &num) }) {
        if (std.math.isFinite(num)) {
            const max_date_ms: f64 = 8_640_000_000_000_000.0;
            const ms = num * 1000.0;
            if (ms > max_date_ms) return @as(i64, 8_640_000_000_000_001);
            if (ms < -max_date_ms) return @as(i64, -8_640_000_000_000_001);
            const out = @as(i64, @intFromFloat(ms));
            return out;
        }
        const parsed = parseExpires(cx, value)?;
        return parsed;
    }
    if (unsafe { Bun__Cookie__isUndefinedOrNull(value) }) {
        return null;
    }
    const ts = unsafe { Bun__Cookie__getUnixTimestamp(value) };
    if (std.math.isNan(ts)) {
        const parsed = parseExpires(cx, value)?;
        return parsed;
    }
    const out = @as(i64, @intFromFloat(ts));
    return out;
}

fn scopeFromOptions(cx: JsScopeHandle, options: JSObject): Scope!CookieError {
    let domain = getStringOption(cx, options, .Domain)?;
    let path = getStringOption(cx, options, .Path)?;
    return Scope{ domain: move domain, path: move path };
}

fn flagsFromOptions(cx: JsScopeHandle, options: JSObject): Flags!CookieError {
    const heap = unsafe { Bun__Cookie__scopeHeap(cx) };
    const exp_opt = getOption(cx, options, .Expires)?;
    const exp_val = exp_opt ?? JSVALUE_UNDEFINED;
    const expires = convertExpires(cx, exp_val)?;

    let max_age: f64? = null;
    const ma_opt = getOption(cx, options, .MaxAge)?;
    if (v := ma_opt) {
        let num: f64 = 0.0;
        if (unsafe { Bun__Cookie__getNumber(v, &num) }) {
            max_age = num;
        }
    }

    const sec_opt = getOption(cx, options, .Secure)?;
    const secure = if (v := sec_opt) unsafe { Bun__Cookie__toBoolean(v) } else false;
    const ho_opt = getOption(cx, options, .HttpOnly)?;
    const http_only = if (v := ho_opt) unsafe { Bun__Cookie__toBoolean(v) } else false;
    const part_opt = getOption(cx, options, .Partitioned)?;
    const partitioned = if (v := part_opt) unsafe { Bun__Cookie__toBoolean(v) } else false;

    let same_site: CookieSameSite = .Lax;
    const ss_wtf = getStringOption(cx, options, .SameSite)?;
    if (!ss_wtf.isNull()) {
        if (ss_bytes := ss_wtf.toUtf8Bytes()) {
            const s = ss_bytes.slice();
            if (hasAsciiUppercase(s)) {
                const err_info = InvalidError{ message: INVALID_SAME_SITE_MSG };
                err_info.emitToHeap(heap);
                return error.InvalidSameSite;
            }
            if (parsed := sameSiteFrom(s)) {
                same_site = parsed;
            } else {
                const err_info = InvalidError{ message: INVALID_SAME_SITE_MSG };
                err_info.emitToHeap(heap);
                return error.InvalidSameSite;
            }
        }
    }

    let flags = Flags.defaultFlags();
    flags.setExpires(expires);
    flags.setMaxAge(max_age);
    flags.secure = secure;
    flags.http_only = http_only;
    flags.partitioned = partitioned;
    flags.same_site = same_site;
    return flags;
}

/// Reference-counted `CookieData` handle with deterministic RAII release.
pub struct CookieRef {
    handle: CookieDataHandle = null,

    static fn create(
        move name: OwnedWtf,
        move value: OwnedWtf,
        move scope: Scope,
        flags: Flags,
    ): CookieRef!CookieError {
        if (name.length() == 0) return error.InvalidName;
        if (nb := name.toUtf8Bytes()) {
            if (!isMadeOfName(nb.slice())) return error.InvalidName;
        } else {
            return error.OutOfMemory;
        }
        if (!scope.path.isNull()) {
            if (pb := scope.path.toUtf8Bytes()) {
                if (!isMadeOfPath(pb.slice())) return error.InvalidPath;
            } else {
                return error.OutOfMemory;
            }
        }
        if (!scope.domain.isNull()) {
            if (db := scope.domain.toUtf8Bytes()) {
                if (!isMadeOfDomain(db.slice())) return error.InvalidDomain;
            } else {
                return error.OutOfMemory;
            }
        }
        let mut_name = move name;
        let mut_value = move value;
        let mut_scope = move scope;
        const raw_flags = flags.toRaw();
        const h = unsafe {
            Bun__Cookie__dataNew(
                mut_name.take(),
                mut_value.take(),
                mut_scope.domain.take(),
                mut_scope.path.take(),
                &raw_flags,
            )
        };
        if (h == null) return error.OutOfMemory;
        return CookieRef{ handle: h };
    }

    static fn deletion(move name: OwnedWtf, move scope: Scope): CookieRef!CookieError {
        let is_secure = false;
        if (nb := name.toUtf8Bytes()) {
            const s = nb.slice();
            is_secure = startsWithIgnoreAsciiCase(s, "__Secure-") || startsWithIgnoreAsciiCase(s, "__Host-");
        }
        let flags = Flags.defaultFlags();
        flags.expires = 1;
        flags.has_expires = true;
        flags.secure = is_secure;
        let empty_val = OwnedWtf.empty();
        return CookieRef.create(move name, move empty_val, move scope, flags);
    }

    static fn withOptions(
        cx: JsScopeHandle,
        move name: OwnedWtf,
        move value: OwnedWtf,
        options: JSValue,
    ): CookieRef!CookieError {
        const heap = unsafe { Bun__Cookie__scopeHeap(cx) };
        let scope = Scope{};
        let flags = Flags.defaultFlags();
        if (unsafe { Bun__Cookie__isObject(options) }) {
            scope = scopeFromOptions(cx, options)?;
            flags = flagsFromOptions(cx, options)?;
        } else if (!unsafe { Bun__Cookie__isUndefinedOrNull(options) }) {
            const msg = "Options must be an object";
            unsafe { Bun__Cookie__heapTypeError(heap, msg.ptr, msg.len); }
            return error.OptionsMustBeObject;
        }
        return CookieRef.create(move name, move value, move scope, flags);
    }

    static fn fromInit(cx: JsScopeHandle, init_obj: JSObject): CookieRef!CookieError {
        const heap = unsafe { Bun__Cookie__scopeHeap(cx) };
        let name = getStringOption(cx, init_obj, .Name)?;
        if (name.isNull() || name.length() == 0) {
            const msg = "name is required";
            unsafe { Bun__Cookie__heapTypeError(heap, msg.ptr, msg.len); }
            return error.InvalidName;
        }
        let value = getStringOption(cx, init_obj, .Value)?;
        if (value.isNull()) {
            value = OwnedWtf.empty();
        }
        return CookieRef.withOptions(cx, move name, move value, init_obj);
    }

    /// RFC 6265 §5.2 cookie string parser.
    static fn parse(text: []const u8): CookieRef!CookieError {
        const ptr: ([*]const u8!)? = if (text.len == 0) null else text.ptr;
        if (!unsafe { Bun__Cookie__isValidHeaderValue(ptr, text.len) }) {
            return error.InvalidCookieString;
        }
        if (text.len < 2) {
            return error.InvalidCookieString;
        }
        let pair = text;
        let attributes: []const u8 = "";
        if (semi := findByte(text, ';')) {
            pair = text[0..semi];
            attributes = text[semi + 1..];
        }
        const eq_opt = findByte(pair, '=');
        let eq_pos: usize = 0;
        if (pos := eq_opt) {
            eq_pos = pos;
        } else {
            return error.InvalidCookieString;
        }
        const name_slice = trimCookieText(pair[0..eq_pos]);
        const value_slice = trimCookieText(pair[eq_pos + 1..]);
        if (name_slice.len == 0) {
            return error.InvalidCookieString;
        }

        let has_domain = false;
        let domain_start: usize = 0;
        let domain_end: usize = 0;
        let has_path = false;
        let path_start: usize = 0;
        let path_end: usize = 0;
        let expires: i64? = null;
        let max_age: f64? = null;
        let flags = Flags.defaultFlags();

        let cursor: usize = 0;
        while (cursor < attributes.len) {
            let next_semi = attributes.len;
            if (rel := findByte(attributes[cursor..], ';')) {
                next_semi = cursor + rel;
            }
            const part_start = cursor;
            const part_end = next_semi;
            cursor = if (next_semi < attributes.len) next_semi + 1 else attributes.len;
            if (part_end <= part_start) continue;

            const part = attributes[part_start..part_end];
            let name_start = part_start;
            let name_end = part_end;
            let val_start = part_end;
            let val_end = part_end;
            if (aeq := findByte(part, '=')) {
                name_end = part_start + aeq;
                val_start = part_start + aeq + 1;
            }
            while (name_start < name_end && isCookieWhitespace(attributes[name_start])) : (name_start += 1) {}
            while (name_end > name_start && isCookieWhitespace(attributes[name_end - 1])) : (name_end -= 1) {}
            while (val_start < val_end && isCookieWhitespace(attributes[val_start])) : (val_start += 1) {}
            while (val_end > val_start && isCookieWhitespace(attributes[val_end - 1])) : (val_end -= 1) {}

            const attr_name = attributes[name_start..name_end];
            const attr_val = attributes[val_start..val_end];

            if (eqIgnoreAsciiCase(attr_name, "domain")) {
                if (val_end > val_start) {
                    has_domain = true;
                    domain_start = val_start;
                    domain_end = val_end;
                }
            } else if (eqIgnoreAsciiCase(attr_name, "path")) {
                if (val_end > val_start && attributes[val_start] == '/') {
                    has_path = true;
                    path_start = val_start;
                    path_end = val_end;
                }
            } else if (eqIgnoreAsciiCase(attr_name, "expires")) {
                if (d := parseDate(attr_val)) expires = d;
            } else if (eqIgnoreAsciiCase(attr_name, "max-age")) {
                if (m := parseMaxAge(attr_val)) max_age = m;
            } else if (eqIgnoreAsciiCase(attr_name, "secure")) {
                flags.secure = true;
            } else if (eqIgnoreAsciiCase(attr_name, "httponly")) {
                flags.http_only = true;
            } else if (eqIgnoreAsciiCase(attr_name, "partitioned")) {
                flags.partitioned = true;
            } else if (eqIgnoreAsciiCase(attr_name, "samesite")) {
                if (ss := sameSiteFrom(attr_val)) flags.same_site = ss;
            }
        }

        flags.setExpires(expires);
        flags.setMaxAge(max_age);

        let domain_wtf = OwnedWtf{ handle: null };
        if (has_domain) {
            if (w := OwnedWtf.fromAsciiLowercase(attributes[domain_start..domain_end])) {
                domain_wtf = move w;
            } else {
                return error.OutOfMemory;
            }
        }
        let path_wtf = OwnedWtf{ handle: null };
        if (has_path && (path_end - path_start) > 1) {
            if (w := OwnedWtf.fromBytes(attributes[path_start..path_end])) {
                path_wtf = move w;
            } else {
                return error.OutOfMemory;
            }
        }
        let name_wtf = OwnedWtf{ handle: null };
        if (w := OwnedWtf.fromBytes(name_slice)) {
            name_wtf = move w;
        } else {
            return error.OutOfMemory;
        }
        let value_wtf = OwnedWtf{ handle: null };
        if (w := OwnedWtf.fromBytes(value_slice)) {
            value_wtf = move w;
        } else {
            return error.OutOfMemory;
        }
        let scope = Scope{ domain: move domain_wtf, path: move path_wtf };
        const cookie = CookieRef.create(move name_wtf, move value_wtf, move scope, flags)?;
        unsafe { Bun__Cookie__dataSetHasParsedValue(cookie.handle, true); }
        return cookie;
    }

    fn getFlags(): Flags {
        let raw = CookieFlagsRaw{
            expires: 0,
            max_age: 0.0,
            has_expires: false,
            secure: false,
            http_only: false,
            partitioned: false,
            same_site: 1,
        };
        unsafe { Bun__Cookie__dataGetFlags(_.handle, &raw); }
        return Flags.fromRaw(raw);
    }

    fn setFlags(flags: Flags) {
        const raw = flags.toRaw();
        unsafe { Bun__Cookie__dataSetFlags(_.handle, &raw); }
    }

    fn hasValue(): bool {
        const val_h = unsafe { Bun__Cookie__dataGetValue(_.handle) };
        if (val_h == null) return false;
        return unsafe { Bun__Cookie__wtfLen(val_h) } > 0;
    }

    /// Serialize `Set-Cookie` header value into an owned byte buffer.
    fn serialize(): OwnedBytes!CookieError {
        const flags = _.getFlags();
        let date_buf: [32]u8 = undefined;
        let date_len: usize = 0;
        if (exp := flags.getExpires()) {
            if (exp >= -8_640_000_000_000_000 && exp <= 8_640_000_000_000_000) {
                date_len = unsafe { Bun__Cookie__writeUtcString(&date_buf[0], 32, exp) };
            }
        }
        let num_buf: [124]u8 = undefined;
        let num_len: usize = 0;
        if (ma := flags.getMaxAge()) {
            num_len = unsafe { Bun__Cookie__dtoa(&num_buf[0], 124, ma) };
        }
        const same_site_str: string = switch (flags.same_site) {
            .Strict => "Strict",
            .Lax => "Lax",
            .None => "None",
        };

        const name_h = unsafe { Bun__Cookie__dataGetName(_.handle) };
        const val_h = unsafe { Bun__Cookie__dataGetValue(_.handle) };
        const dom_h = unsafe { Bun__Cookie__dataGetDomain(_.handle) };
        const path_h = unsafe { Bun__Cookie__dataGetPath(_.handle) };

        let name_raw = RawBytes{ ptr: null, len: 0 };
        if (!unsafe { Bun__Cookie__wtfCopyUtf8(name_h, &name_raw) }) return error.OutOfMemory;
        const name_buf = OwnedBytes{ raw: name_raw };

        let val_raw = RawBytes{ ptr: null, len: 0 };
        if (!unsafe { Bun__Cookie__wtfCopyUtf8(val_h, &val_raw) }) return error.OutOfMemory;
        const val_buf = OwnedBytes{ raw: val_raw };

        let dom_buf = OwnedBytes{ raw: RawBytes{ ptr: null, len: 0 } };
        if (dom_h != null) {
            let dr = RawBytes{ ptr: null, len: 0 };
            if (!unsafe { Bun__Cookie__wtfCopyUtf8(dom_h, &dr) }) return error.OutOfMemory;
            dom_buf = OwnedBytes{ raw: dr };
        }

        let path_buf = OwnedBytes{ raw: RawBytes{ ptr: null, len: 0 } };
        if (path_h != null) {
            let pr = RawBytes{ ptr: null, len: 0 };
            if (!unsafe { Bun__Cookie__wtfCopyUtf8(path_h, &pr) }) return error.OutOfMemory;
            path_buf = OwnedBytes{ raw: pr };
        }

        const name_s = name_buf.slice();
        const val_s = val_buf.slice();
        const dom_s = dom_buf.slice();
        const path_s = if (path_buf.slice().len > 0) path_buf.slice() else "/";

        const is_verbatim = unsafe { Bun__Cookie__dataGetHasParsedValue(_.handle) } && isCookieValue(val_s);
        let val_enc_len: usize = val_s.len;
        if (!is_verbatim) {
            const vp: ([*]const u8!)? = if (val_s.len == 0) null else val_s.ptr;
            val_enc_len = unsafe { Bun__Cookie__uriEncodedLength(vp, val_s.len) };
        }

        let total_len: usize = name_s.len + 1 + val_enc_len;
        if (dom_s.len > 0) total_len += 9 + dom_s.len;
        if (path_s.len > 0) total_len += 7 + path_s.len;
        if (date_len > 0) total_len += 10 + date_len;
        if (num_len > 0) total_len += 10 + num_len;
        if (flags.secure) total_len += 8;
        if (flags.http_only) total_len += 10;
        if (flags.partitioned) total_len += 13;
        total_len += 11 + same_site_str.len;

        if (total_len > MAX_STRING_LENGTH) return error.OutOfMemory;

        let out_opt = OwnedBytes.alloc(total_len);
        let out = OwnedBytes{ raw: RawBytes{ ptr: null, len: 0 } };
        if (o := out_opt) {
            out = move o;
        } else {
            return error.OutOfMemory;
        }

        let pos: usize = 0;
        pos = out.writeAt(pos, name_s);
        pos = out.writeAt(pos, "=");
        if (is_verbatim) {
            pos = out.writeAt(pos, val_s);
        } else if (val_enc_len > 0) {
            if (p := out.raw.ptr) {
                const vp: ([*]const u8!)? = if (val_s.len == 0) null else val_s.ptr;
                const written = unsafe { Bun__Cookie__uriEncode(vp, val_s.len, p + pos, val_enc_len) };
                pos += written;
            }
        }
        if (dom_s.len > 0) {
            pos = out.writeAt(pos, "; Domain=");
            pos = out.writeAt(pos, dom_s);
        }
        if (path_s.len > 0) {
            pos = out.writeAt(pos, "; Path=");
            pos = out.writeAt(pos, path_s);
        }
        if (date_len > 0) {
            pos = out.writeAt(pos, "; Expires=");
            pos = out.writeAt(pos, date_buf[0..date_len]);
        }
        if (num_len > 0) {
            pos = out.writeAt(pos, "; Max-Age=");
            pos = out.writeAt(pos, num_buf[0..num_len]);
        }
        if (flags.secure) pos = out.writeAt(pos, "; Secure");
        if (flags.http_only) pos = out.writeAt(pos, "; HttpOnly");
        if (flags.partitioned) pos = out.writeAt(pos, "; Partitioned");
        pos = out.writeAt(pos, "; SameSite=");
        * = out.writeAt(pos, same_site_str);
        return out;
    }

    fn toWtfString(): OwnedWtf!CookieError {
        const bytes = _.serialize()?;
        if (w := OwnedWtf.fromBytes(bytes.slice())) {
            return w;
        }
        return error.OutOfMemory;
    }

    fn take(*_): CookieDataHandle {
        const h = _.handle;
        _.handle = null;
        return h;
    }

    ~init() {
        if (_.handle != null) {
            const h = _.handle;
            _.handle = null;
            unsafe { Bun__Cookie__dataUnref(h); }
        }
    }
}

pub struct Cookie {
    data: CookieRef,

    fn memoryCost(): usize {
        return unsafe { Bun__Cookie__dataMemoryCost(_.data.handle) };
    }

    static fn constructor(
        cx: JsScopeHandle,
        structure: JsStructureHandle,
        first: JSValue,
        has_value: bool,
        value_arg: JSValue,
        options: JSValue,
    ): JsWrapperHandle!CookieError {
        const heap = unsafe { Bun__Cookie__scopeHeap(cx) };
        let cookie_ref = CookieRef{ handle: null };
        if (has_value) {
            let name_h: WTFStringHandle = null;
            if (!unsafe { Bun__Cookie__stringConvertUsv(cx, first, &name_h) }) return error.JsThrown;
            let name = OwnedWtf{ handle: name_h };
            if (name.length() == 0) {
                const msg = "name is required";
                unsafe { Bun__Cookie__heapTypeError(heap, msg.ptr, msg.len); }
                return error.InvalidName;
            }
            let val_h: WTFStringHandle = null;
            if (!unsafe { Bun__Cookie__stringConvertUsv(cx, value_arg, &val_h) }) return error.JsThrown;
            let val = OwnedWtf{ handle: val_h };
            cookie_ref = CookieRef.withOptions(cx, move name, move val, options)?;
        } else if (unsafe { Bun__Cookie__isString(first) }) {
            let text_h: WTFStringHandle = null;
            if (!unsafe { Bun__Cookie__textResolve(heap, first, &text_h) }) return error.JsThrown;
            const owned = OwnedWtf{ handle: text_h };
            if (bytes := owned.toUtf8Bytes()) {
                cookie_ref = CookieRef.parse(bytes.slice())?;
            } else {
                return error.OutOfMemory;
            }
        } else if (unsafe { Bun__Cookie__isObject(first) }) {
            cookie_ref = CookieRef.fromInit(cx, first)?;
        } else {
            unsafe { Bun__Cookie__heapNotEnoughArgs(heap); }
            return error.NotEnoughArguments;
        }
        return unsafe { Bun__Cookie__wrapNew(structure, heap, cookie_ref.take()) };
    }

    static fn parseFromJs(heap: JsHeapHandle, text: JSString): JsWrapperHandle!CookieError {
        let cookie_ref = CookieRef{ handle: null };
        if (unsafe { Bun__Cookie__textIsEmpty(text) }) {
            let n = OwnedWtf.empty();
            let v = OwnedWtf.empty();
            let s = Scope{};
            cookie_ref = CookieRef.create(move n, move v, move s, Flags.defaultFlags())?;
        } else {
            let text_h: WTFStringHandle = null;
            if (!unsafe { Bun__Cookie__textResolve(heap, text, &text_h) }) return error.JsThrown;
            const owned = OwnedWtf{ handle: text_h };
            if (bytes := owned.toUtf8Bytes()) {
                cookie_ref = CookieRef.parse(bytes.slice())?;
            } else {
                return error.OutOfMemory;
            }
        }
        return unsafe { Bun__Cookie__wrapIntoJs(heap, cookie_ref.take()) };
    }

    static fn fromJs(
        cx: JsScopeHandle,
        move name: OwnedWtf,
        value_arg: JSValue,
        options: JSValue,
    ): JsWrapperHandle!CookieError {
        const heap = unsafe { Bun__Cookie__scopeHeap(cx) };
        if (name.length() == 0) {
            const msg = "name is required";
            unsafe { Bun__Cookie__heapTypeError(heap, msg.ptr, msg.len); }
            return error.InvalidName;
        }
        let val_h: WTFStringHandle = null;
        if (!unsafe { Bun__Cookie__stringConvertUsv(cx, value_arg, &val_h) }) return error.JsThrown;
        let val = OwnedWtf{ handle: val_h };
        const opts = if (unsafe { Bun__Cookie__isObject(options) }) options else JSVALUE_UNDEFINED;
        let cookie_ref = CookieRef.withOptions(cx, move name, move val, opts)?;
        return unsafe { Bun__Cookie__wrapIntoJs(heap, cookie_ref.take()) };
    }

    fn getName(heap: JsHeapHandle): JSString {
        const h = unsafe { Bun__Cookie__dataGetName(_.data.handle) };
        return unsafe { Bun__Cookie__heapCreateStringWithCache(heap, h) };
    }

    fn getValue(heap: JsHeapHandle): JSString {
        const h = unsafe { Bun__Cookie__dataGetValue(_.data.handle) };
        return unsafe { Bun__Cookie__heapCreateStringWithCache(heap, h) };
    }

    fn setValue(heap: JsHeapHandle, value: JSString)!CookieError {
        let h: WTFStringHandle = null;
        if (!unsafe { Bun__Cookie__textResolve(heap, value, &h) }) return error.JsThrown;
        unsafe { Bun__Cookie__dataSetHasParsedValue(_.data.handle, false); }
        const old = unsafe { Bun__Cookie__dataReplaceValue(_.data.handle, h) };
        if (old != null) {
            if (!unsafe { Bun__Cookie__heapReleaseWtf(heap, old) }) return error.JsThrown;
        }
    }

    fn getDomain(heap: JsHeapHandle): JSValue {
        const h = unsafe { Bun__Cookie__dataGetDomain(_.data.handle) };
        if (h == null) return JSVALUE_NULL;
        return unsafe { Bun__Cookie__heapCreateStringWithCache(heap, h) };
    }

    fn setDomain(cx: JsScopeHandle, domain: JSValue)!CookieError {
        const heap = unsafe { Bun__Cookie__scopeHeap(cx) };
        let h: WTFStringHandle = null;
        if (!unsafe { Bun__Cookie__stringConvertUsv(cx, domain, &h) }) return error.JsThrown;
        let owned = OwnedWtf{ handle: h };
        if (db := owned.toUtf8Bytes()) {
            if (!isMadeOfDomain(db.slice())) {
                const err_info = InvalidError{ message: INVALID_DOMAIN_MSG };
                err_info.emitToHeap(heap);
                return error.InvalidDomain;
            }
        } else {
            return error.OutOfMemory;
        }
        const old = unsafe { Bun__Cookie__dataReplaceDomain(_.data.handle, owned.take()) };
        if (old != null) {
            if (!unsafe { Bun__Cookie__heapReleaseWtf(heap, old) }) return error.JsThrown;
        }
    }

    fn getPath(heap: JsHeapHandle): JSString {
        const h = unsafe { Bun__Cookie__dataGetPath(_.data.handle) };
        if (h == null) {
            const slash = "/";
            return unsafe { Bun__Cookie__heapCreateLatin1String(heap, slash.ptr, 1) };
        }
        return unsafe { Bun__Cookie__heapCreateStringWithCache(heap, h) };
    }

    fn setPath(heap: JsHeapHandle, path: JSString)!CookieError {
        let h: WTFStringHandle = null;
        if (!unsafe { Bun__Cookie__textResolve(heap, path, &h) }) return error.JsThrown;
        let owned = OwnedWtf{ handle: h };
        if (pb := owned.toUtf8Bytes()) {
            if (!isMadeOfPath(pb.slice())) {
                const err_info = InvalidError{ message: INVALID_PATH_MSG };
                err_info.emitToHeap(heap);
                return error.InvalidPath;
            }
        } else {
            return error.OutOfMemory;
        }
        const old = unsafe { Bun__Cookie__dataReplacePath(_.data.handle, owned.take()) };
        if (old != null) {
            if (!unsafe { Bun__Cookie__heapReleaseWtf(heap, old) }) return error.JsThrown;
        }
    }

    fn getExpires(wrapper: JsWrapperHandle, heap: JsHeapHandle): JSValue {
        const flags = _.data.getFlags();
        const exp_opt = flags.getExpires();
        if (exp := exp_opt) {
            const exp_f = @as(f64, @floatFromInt(exp));
            let cached: JSValue = JSVALUE_UNDEFINED;
            if (unsafe { Bun__Cookie__jsGetCachedExpires(wrapper, heap, &cached) }) {
                if (unsafe { Bun__Cookie__getUnixTimestamp(cached) } == exp_f) {
                    return cached;
                }
            }
            const date = unsafe { Bun__Cookie__heapCreateDate(heap, exp_f) };
            unsafe { Bun__Cookie__jsSetCachedExpires(wrapper, heap, date); }
            return date;
        }
        return JSVALUE_UNDEFINED;
    }

    fn setExpires(wrapper: JsWrapperHandle, cx: JsScopeHandle, expires: JSValue)!CookieError {
        const exp = convertExpires(cx, expires)?;
        let flags = _.data.getFlags();
        flags.setExpires(exp);
        _.data.setFlags(flags);
        unsafe { Bun__Cookie__jsClearCachedExpires(wrapper); }
    }

    fn getMaxAge(): JSValue {
        const flags = _.data.getFlags();
        if (ma := flags.getMaxAge()) {
            return unsafe { Bun__Cookie__heapNumber(ma) };
        }
        return JSVALUE_UNDEFINED;
    }

    fn setMaxAge(cx: JsScopeHandle, max_age: JSValue)!CookieError {
        const heap = unsafe { Bun__Cookie__scopeHeap(cx) };
        let parsed: f64? = null;
        if (!unsafe { Bun__Cookie__isUndefinedOrNull(max_age) }) {
            let num: f64 = 0.0;
            if (!unsafe { Bun__Cookie__toNumber(cx, max_age, &num) }) return error.JsThrown;
            if (!std.math.isFinite(num)) {
                const msg = "The provided value is non-finite";
                unsafe { Bun__Cookie__heapTypeError(heap, msg.ptr, msg.len); }
                return error.NonFiniteMaxAge;
            }
            parsed = num;
        }
        let flags = _.data.getFlags();
        flags.setMaxAge(parsed);
        _.data.setFlags(flags);
    }

    fn getSecure(): bool {
        return _.data.getFlags().secure;
    }

    fn setSecure(secure: bool) {
        let flags = _.data.getFlags();
        flags.secure = secure;
        _.data.setFlags(flags);
    }

    fn getHttpOnly(): bool {
        return _.data.getFlags().http_only;
    }

    fn setHttpOnly(http_only: bool) {
        let flags = _.data.getFlags();
        flags.http_only = http_only;
        _.data.setFlags(flags);
    }

    fn getPartitioned(): bool {
        return _.data.getFlags().partitioned;
    }

    fn setPartitioned(partitioned: bool) {
        let flags = _.data.getFlags();
        flags.partitioned = partitioned;
        _.data.setFlags(flags);
    }

    fn getSameSite(heap: JsHeapHandle): JSString {
        const ss: u8 = switch (_.data.getFlags().same_site) {
            .Strict => 0,
            .Lax => 1,
            .None => 2,
        };
        return unsafe { Bun__Cookie__sameSiteToJsString(heap, ss) };
    }

    fn setSameSite(heap: JsHeapHandle, text: JSString)!CookieError {
        let h: WTFStringHandle = null;
        if (!unsafe { Bun__Cookie__textResolve(heap, text, &h) }) return error.JsThrown;
        const owned = OwnedWtf{ handle: h };
        if (tb := owned.toUtf8Bytes()) {
            if (ss := sameSiteFrom(tb.slice())) {
                let flags = _.data.getFlags();
                flags.same_site = ss;
                _.data.setFlags(flags);
                return;
            }
        }
        const err_info = InvalidError{ message: INVALID_SAME_SITE_MSG };
        err_info.emitToHeap(heap);
        return error.InvalidSameSite;
    }

    /// RFC 6265 §5.3: `Max-Age` takes precedence over `Expires`.
    fn isExpired(): bool {
        const flags = _.data.getFlags();
        if (ma := flags.getMaxAge()) {
            return ma <= 0.0;
        }
        if (exp := flags.getExpires()) {
            const now = unsafe { Bun__Cookie__nanoTimestamp() };
            return now > i128(exp) * 1_000_000;
        }
        return false;
    }

    fn toJsString(heap: JsHeapHandle): JSString!CookieError {
        let wtf = _.data.toWtfString()?;
        return unsafe { Bun__Cookie__heapAdoptString(heap, wtf.take()) };
    }
}

pub fn decodeUriComponent(
    heap: JsHeapHandle,
    is_bytes: bool,
    str_handle: WTFStringHandle,
    bytes_val: JSValue,
): JSString!CookieError {
    let raw = RawBytes{ ptr: null, len: 0 };
    if (is_bytes) {
        if (!unsafe { Bun__Cookie__bytesCopy(heap, bytes_val, &raw) }) return error.OutOfMemory;
    } else {
        if (!unsafe { Bun__Cookie__wtfCopyUtf8(str_handle, &raw) }) return error.OutOfMemory;
    }
    const buf = OwnedBytes{ raw: raw };
    const s = buf.slice();
    const ptr: ([*]const u8!)? = if (s.len == 0) null else s.ptr;
    const decoded = unsafe { Bun__Cookie__uriDecode(ptr, s.len) };
    if (decoded == null) return error.OutOfMemory;
    return unsafe { Bun__Cookie__heapAdoptString(heap, decoded) };
}
