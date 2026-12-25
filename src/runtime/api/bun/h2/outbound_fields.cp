// Source: bun-v1.5.0 src/runtime/api/bun/h2/outbound_fields.rs | Eco: bun-only

//! The one walk over the headers JS hands to `node:http2`: validates them and stages them for the HPACK encoder.

pub type JSGlobalObject = *!?;
pub type JSValue = i64;
pub type JSObject = *!?;
pub type JSStringViewHandle = *!?;
pub type JSArrayIterHandle = *!?;
pub type JSPropIterHandle = *!?;
pub type HeaderFieldsHandle = *!?;

pub const SINGLE_VALUE_HEADERS_LEN: usize = 40;
pub const MAX_NAME_LEN: usize = 4096;

pub err H2OutboundError {
    JsException,
    AllocError,
}

/// Which pseudo-headers a block may have.
pub enum BlockRole: u8 {
    /// A request, or the promised request of a PUSH_PROMISE.
    Request = 0,
    Response = 1,
    Trailers = 2,

    fn allowsPseudoHeader(header_name: string): bool {
        return switch (_) {
            .Request => std.mem.eql(u8, header_name, ":path")
                || std.mem.eql(u8, header_name, ":method")
                || std.mem.eql(u8, header_name, ":scheme")
                || std.mem.eql(u8, header_name, ":protocol")
                || std.mem.eql(u8, header_name, ":authority"),
            .Response => std.mem.eql(u8, header_name, ":status"),
            .Trailers => false,
        };
    }
}

pub enum Pass: u8 {
    Pseudo = 0,
    Regular = 1,
    /// Trailers have no pseudo-headers to put first.
    All = 2,
}

pub enum ErrorCode: u16 {
    HTTP2_INVALID_PSEUDOHEADER = 1,
    INVALID_HTTP_TOKEN = 2,
    HTTP2_HEADER_SINGLE_VALUE = 3,
    HTTP2_INVALID_HEADER_VALUE = 4,
}

pub @c {
    fn Bun__H2Out__allocBytes(cap: usize): ([*]u8!)?;
    fn Bun__H2Out__freeBytes(ptr: ([*]u8!)?, cap: usize);

    fn Bun__JSValue__isArray(value: JSValue): bool;
    fn Bun__JSValue__isUndefined(value: JSValue): bool;
    fn Bun__JSValue__isEmptyOrUndefinedOrNull(value: JSValue): bool;
    fn Bun__JSValue__getObject(value: JSValue): JSObject;
    fn Bun__JSValue__getTruthyByBytes(
        value: JSValue,
        global: JSGlobalObject,
        name_ptr: [*]const u8!,
        name_len: usize,
        out_truthy: *bool!,
    ): bool;
    fn Bun__JSValue__toStringView(
        value: JSValue,
        global: JSGlobalObject,
        out_view: *JSStringViewHandle!,
    ): bool;

    fn Bun__JSStringView__destroy(view: JSStringViewHandle);
    fn Bun__JSStringView__isUtf16(view: JSStringViewHandle): bool;
    fn Bun__JSStringView__latin1(view: JSStringViewHandle, out_len: *usize!): ([*]const u8!)?;
    fn Bun__JSStringView__utf16(view: JSStringViewHandle, out_len: *usize!): ([*]const u16!)?;
    fn Bun__JSStringView__toUtf8Alloc(
        view: JSStringViewHandle,
        out_len: *usize!,
        out_cap: *usize!,
    ): ([*]u8!)?;

    fn Bun__JSArrayIter__init(
        value: JSValue,
        global: JSGlobalObject,
        out_iter: *JSArrayIterHandle!,
        out_len: *u32!,
    ): bool;
    fn Bun__JSArrayIter__next(
        iter: JSArrayIterHandle,
        out_has: *bool!,
        out_item: *JSValue!,
    ): bool;
    fn Bun__JSArrayIter__destroy(iter: JSArrayIterHandle);

    fn Bun__JSPropIter__init(
        global: JSGlobalObject,
        object: JSObject,
        out_iter: *JSPropIterHandle!,
    ): bool;
    fn Bun__JSPropIter__next(
        iter: JSPropIterHandle,
        out_has: *bool!,
        out_name_ptr: *([*]u8!)?!,
        out_name_len: *usize!,
        out_name_cap: *usize!,
        out_value: *JSValue!,
    ): bool;
    fn Bun__JSPropIter__destroy(iter: JSPropIterHandle);

    fn Bun__H2HeaderFields__push(
        block: HeaderFieldsHandle,
        name_ptr: [*]const u8!,
        name_len: usize,
        val_ptr: [*]const u8!,
        val_len: usize,
        never_index: bool,
    ): bool;

    fn Bun__H2Out__throwCodeWithName(
        global: JSGlobalObject,
        code: u16,
        name_ptr: [*]const u8!,
        name_len: usize,
    );
    fn Bun__H2Out__throwAllocError(global: JSGlobalObject);
}

/// Deterministic RAII byte buffer.
pub struct OwnedBytes {
    ptr: ([*]u8!)? = null,
    len: usize = 0,
    cap: usize = 0,

    static fn empty(): OwnedBytes {
        return OwnedBytes{};
    }

    static fn fromRaw(ptr: ([*]u8!)?, len: usize, cap: usize): OwnedBytes {
        return OwnedBytes{ ptr: ptr, len: len, cap: cap };
    }

    fn asSlice(): string {
        if (_.ptr == null || _.len == 0) {
            return "";
        }
        return unsafe { _.ptr.?[0.._.len] };
    }

    ~init() {
        if (_.ptr != null && _.cap > 0) {
            unsafe {
                Bun__H2Out__freeBytes(_.ptr, _.cap);
            }
        }
        _.ptr = null;
        _.len = 0;
        _.cap = 0;
    }
}

/// Cow-like wire bytes for a header value: borrowed Latin-1 or owned UTF-8/narrowed bytes.
pub struct HeaderValueBytes {
    borrowed: string = "",
    owned: OwnedBytes = OwnedBytes{},
    is_owned: bool = false,

    fn asSlice(): string {
        if (_.is_owned) {
            return _.owned.asSlice();
        }
        return _.borrowed;
    }

    ~init() {}
}

pub struct JSStringViewGuard {
    raw: JSStringViewHandle = null,

    ~init() {
        if (_.raw != null) {
            unsafe {
                Bun__JSStringView__destroy(_.raw);
            }
            _.raw = null;
        }
    }
}

pub struct JSArrayIterGuard {
    raw: JSArrayIterHandle = null,
    len: u32 = 0,

    ~init() {
        if (_.raw != null) {
            unsafe {
                Bun__JSArrayIter__destroy(_.raw);
            }
            _.raw = null;
        }
    }
}

pub struct JSPropIterGuard {
    raw: JSPropIterHandle = null,

    ~init() {
        if (_.raw != null) {
            unsafe {
                Bun__JSPropIter__destroy(_.raw);
            }
            _.raw = null;
        }
    }
}

/// Each header that takes one value, with its slot in `Walk.seen_single_value`.
fn h2SingleValueSlot(name: string): usize? {
    if (name.len == 2) {
        if (std.mem.eql(u8, name, "tk")) return 36;
        return null;
    }
    if (name.len == 3) {
        if (std.mem.eql(u8, name, "age")) return 9;
        if (std.mem.eql(u8, name, "dnt")) return 19;
        return null;
    }
    if (name.len == 4) {
        if (std.mem.eql(u8, name, "date")) return 18;
        if (std.mem.eql(u8, name, "etag")) return 20;
        if (std.mem.eql(u8, name, "from")) return 22;
        if (std.mem.eql(u8, name, "host")) return 23;
        return null;
    }
    if (name.len == 5) {
        if (std.mem.eql(u8, name, ":path")) return 4;
        if (std.mem.eql(u8, name, "range")) return 33;
        return null;
    }
    if (name.len == 7) {
        if (std.mem.eql(u8, name, ":status")) return 0;
        if (std.mem.eql(u8, name, ":method")) return 1;
        if (std.mem.eql(u8, name, ":scheme")) return 3;
        if (std.mem.eql(u8, name, "expires")) return 21;
        if (std.mem.eql(u8, name, "referer")) return 34;
        return null;
    }
    if (name.len == 8) {
        if (std.mem.eql(u8, name, "if-match")) return 24;
        if (std.mem.eql(u8, name, "if-range")) return 27;
        if (std.mem.eql(u8, name, "location")) return 30;
        return null;
    }
    if (name.len == 9) {
        if (std.mem.eql(u8, name, ":protocol")) return 5;
        return null;
    }
    if (name.len == 10) {
        if (std.mem.eql(u8, name, ":authority")) return 2;
        if (std.mem.eql(u8, name, "user-agent")) return 38;
        return null;
    }
    if (name.len == 11) {
        if (std.mem.eql(u8, name, "content-md5")) return 15;
        if (std.mem.eql(u8, name, "retry-after")) return 35;
        return null;
    }
    if (name.len == 12) {
        if (std.mem.eql(u8, name, "content-type")) return 17;
        if (std.mem.eql(u8, name, "max-forwards")) return 31;
        return null;
    }
    if (name.len == 13) {
        if (std.mem.eql(u8, name, "authorization")) return 10;
        if (std.mem.eql(u8, name, "content-range")) return 16;
        if (std.mem.eql(u8, name, "if-none-match")) return 26;
        if (std.mem.eql(u8, name, "last-modified")) return 29;
        return null;
    }
    if (name.len == 14) {
        if (std.mem.eql(u8, name, "content-length")) return 13;
        return null;
    }
    if (name.len == 16) {
        if (std.mem.eql(u8, name, "content-encoding")) return 11;
        if (std.mem.eql(u8, name, "content-language")) return 12;
        if (std.mem.eql(u8, name, "content-location")) return 14;
        return null;
    }
    if (name.len == 17) {
        if (std.mem.eql(u8, name, "if-modified-since")) return 25;
        return null;
    }
    if (name.len == 19) {
        if (std.mem.eql(u8, name, "if-unmodified-since")) return 28;
        if (std.mem.eql(u8, name, "proxy-authorization")) return 32;
        return null;
    }
    if (name.len == 22) {
        if (std.mem.eql(u8, name, "access-control-max-age")) return 7;
        if (std.mem.eql(u8, name, "x-content-type-options")) return 39;
        return null;
    }
    if (name.len == 25) {
        if (std.mem.eql(u8, name, "upgrade-insecure-requests")) return 37;
        return null;
    }
    if (name.len == 29) {
        if (std.mem.eql(u8, name, "access-control-request-method")) return 8;
        return null;
    }
    if (name.len == 32) {
        if (std.mem.eql(u8, name, "access-control-allow-credentials")) return 6;
        return null;
    }
    return null;
}

pub fn takesOneValue(lowercase_name: string): bool {
    return h2SingleValueSlot(lowercase_name) != null;
}

fn h2IsTokenChar(c: u8): bool {
    if (c >= 'a' && c <= 'z') return true;
    if (c >= 'A' && c <= 'Z') return true;
    if (c >= '0' && c <= '9') return true;
    return switch (c) {
        '!', '#', '$', '%', '&', '\'', '*', '+', '-', '.', '^', '_', '`', '|', '~' => true,
        else => false,
    };
}

/// The wire bytes of a header value, an ALTSVC field or an origin: one byte per code unit like Node, or UTF-8 if a unit is above 0xFF.
pub fn headerValueBytes(view: JSStringViewHandle): HeaderValueBytes!H2OutboundError {
    if (!unsafe { Bun__JSStringView__isUtf16(view) }) {
        let len: usize = 0;
        const ptr = unsafe { Bun__JSStringView__latin1(view, &len) };
        const slice: string = if (ptr != null && len > 0) unsafe { ptr.?[0..len] } else "";
        return HeaderValueBytes{
            borrowed: slice,
            owned: OwnedBytes.empty(),
            is_owned: false,
        };
    }
    let len: usize = 0;
    const ptr = unsafe { Bun__JSStringView__utf16(view, &len) };
    if (ptr == null || len == 0) {
        return HeaderValueBytes{
            borrowed: "",
            owned: OwnedBytes.empty(),
            is_owned: false,
        };
    }
    let has_non_latin1 = false;
    let i: usize = 0;
    while (i < len) : (i += 1) {
        const unit = unsafe { ptr.?[i] };
        if (unit > 0xFF) {
            has_non_latin1 = true;
            break;
        }
    }
    if (has_non_latin1) {
        let utf8_len: usize = 0;
        let utf8_cap: usize = 0;
        const utf8_ptr = unsafe { Bun__JSStringView__toUtf8Alloc(view, &utf8_len, &utf8_cap) };
        return HeaderValueBytes{
            borrowed: "",
            owned: OwnedBytes.fromRaw(utf8_ptr, utf8_len, utf8_cap),
            is_owned: true,
        };
    }
    const buf = unsafe { Bun__H2Out__allocBytes(len) };
    if (buf == null) {
        return error.AllocError;
    }
    i = 0;
    while (i < len) : (i += 1) {
        unsafe {
            buf.?[i] = u8(ptr.?[i]);
        }
    }
    return HeaderValueBytes{
        borrowed: "",
        owned: OwnedBytes.fromRaw(buf, len, len),
        is_owned: true,
    };
}

/// The lowercase form of `name`, or `null` unless it's a token, after the ":" of a pseudo-header.
fn h2LowercaseName(name: string, buffer: *[4096]u8): string? {
    if (name.len > MAX_NAME_LEN) {
        return null;
    }
    const token: string = if (name.len > 0 && name[0] == ':') name[1..] else name;
    let i: usize = 0;
    let has_upper = false;
    while (i < token.len) : (i += 1) {
        const c = token[i];
        if (!h2IsTokenChar(c)) {
            return null;
        }
        if (c >= 'A' && c <= 'Z') {
            has_upper = true;
        }
    }
    if (!has_upper) {
        return name;
    }
    i = 0;
    while (i < name.len) : (i += 1) {
        let c = name[i];
        if (c >= 'A' && c <= 'Z') {
            c += 32;
        }
        buffer[i] = c;
    }
    return buffer[0..name.len];
}

fn h2AllAsciiDigits(s: string): bool {
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        if (s[i] < '0' || s[i] > '9') {
            return false;
        }
    }
    return true;
}

fn h2ContainsInvalidValueByte(s: string): bool {
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (c == 0 || c == '\n' || c == '\r') {
            return true;
        }
    }
    return false;
}

pub struct Staging {
    block: HeaderFieldsHandle = null,
    /// An object whose keys are the lowercase names that are never indexed.
    sensitive: JSValue = 0,
}

struct Walk {
    global: JSGlobalObject = null,
    role: BlockRole = .Request,
    strict_single_value: bool = false,
    seen_single_value: [40]bool = undefined,
    name_buffer: [4096]u8 = undefined,
    has_staging: bool = false,
    staging: Staging = Staging{},

    fn pushItem(*_, lowered: string, item: JSValue, never_index: bool)!H2OutboundError {
        let view_handle: JSStringViewHandle = null;
        if (!unsafe { Bun__JSValue__toStringView(item, _.global, &view_handle) }) {
            return error.JsException;
        }
        const view = JSStringViewGuard{ raw: view_handle };
        const value_bytes = headerValueBytes(view.raw)?;
        const val = value_bytes.asSlice();
        if (h2ContainsInvalidValueByte(val)) {
            unsafe {
                Bun__H2Out__throwCodeWithName(
                    _.global,
                    @intFromEnum(ErrorCode.HTTP2_INVALID_HEADER_VALUE),
                    lowered.ptr,
                    lowered.len,
                );
            }
            return error.JsException;
        }
        if (!unsafe {
            Bun__H2HeaderFields__push(
                _.staging.block,
                lowered.ptr,
                lowered.len,
                val.ptr,
                val.len,
                never_index,
            )
        }) {
            unsafe {
                Bun__H2Out__throwAllocError(_.global);
            }
            return error.JsException;
        }
    }

    fn field(*_, pass: Pass, name: string, js_value: JSValue)!H2OutboundError {
        const lowered_opt = h2LowercaseName(name, &_.name_buffer);
        const is_pseudo = name.len > 0 && name[0] == ':';
        const pseudo_ok = if (n := lowered_opt) _.role.allowsPseudoHeader(n) else false;
        if (is_pseudo && !pseudo_ok) {
            unsafe {
                Bun__H2Out__throwCodeWithName(
                    _.global,
                    @intFromEnum(ErrorCode.HTTP2_INVALID_PSEUDOHEADER),
                    name.ptr,
                    name.len,
                );
            }
            return error.JsException;
        }
        if (lowered_opt == null) {
            unsafe {
                Bun__H2Out__throwCodeWithName(
                    _.global,
                    @intFromEnum(ErrorCode.INVALID_HTTP_TOKEN),
                    name.ptr,
                    name.len,
                );
            }
            return error.JsException;
        }
        const lowered = lowered_opt.?;
        if ((pass == .Pseudo && !is_pseudo) || (pass == .Regular && is_pseudo)) {
            return;
        }

        // An array is one field per element. Like Node, an empty one is no field at all.
        let iter_guard = JSArrayIterGuard{};
        let is_array = false;
        let field_count: u32 = 1;
        if (unsafe { Bun__JSValue__isArray(js_value) }) {
            let iter_raw: JSArrayIterHandle = null;
            let iter_len: u32 = 0;
            if (!unsafe { Bun__JSArrayIter__init(js_value, _.global, &iter_raw, &iter_len) }) {
                return error.JsException;
            }
            iter_guard = JSArrayIterGuard{ raw: iter_raw, len: iter_len };
            is_array = true;
            field_count = iter_len;
        }
        if (field_count == 0) {
            return;
        }
        if (_.strict_single_value) {
            if (slot := h2SingleValueSlot(lowered)) {
                if (field_count > 1 || _.seen_single_value[slot]) {
                    unsafe {
                        Bun__H2Out__throwCodeWithName(
                            _.global,
                            @intFromEnum(ErrorCode.HTTP2_HEADER_SINGLE_VALUE),
                            lowered.ptr,
                            lowered.len,
                        );
                    }
                    return error.JsException;
                }
                _.seen_single_value[slot] = true;
            }
        }
        // Validation stops here, before a value's toString() runs.
        if (!_.has_staging) {
            return;
        }

        // A property lookup by an index-like name asserts, and such a name is never sensitive.
        let never_index = false;
        if (!h2AllAsciiDigits(lowered)) {
            if (!unsafe {
                Bun__JSValue__getTruthyByBytes(
                    _.staging.sensitive,
                    _.global,
                    lowered.ptr,
                    lowered.len,
                    &never_index,
                )
            }) {
                return error.JsException;
            }
        }

        if (is_array) {
            while (true) {
                let has_next = false;
                let item: JSValue = 0;
                if (!unsafe { Bun__JSArrayIter__next(iter_guard.raw, &has_next, &item) }) {
                    return error.JsException;
                }
                if (!has_next) {
                    break;
                }
                _.pushItem(lowered, item, never_index)?;
            }
            return;
        }
        _.pushItem(lowered, js_value, never_index)?;
    }
}

/// Stages the fields of `headers`, an object or a flat `[name, value, ...]` array, pseudo-headers first. Without `staging` it only checks the names.
pub fn collectFields(
    global: JSGlobalObject,
    headers: JSValue,
    role: BlockRole,
    strict_single_value: bool,
    staging: Staging?,
)!H2OutboundError {
    let walk = Walk{
        global: global,
        role: role,
        strict_single_value: strict_single_value,
        has_staging: staging != null,
        staging: if (s := staging) s else Staging{},
    };
    let z: usize = 0;
    while (z < SINGLE_VALUE_HEADERS_LEN) : (z += 1) {
        walk.seen_single_value[z] = false;
    }

    const object = unsafe { Bun__JSValue__getObject(headers) };
    if (object == null) {
        return;
    }

    const is_trailers = role == .Trailers;
    const pass_count: usize = if (is_trailers) 1 else 2;
    let p_idx: usize = 0;
    while (p_idx < pass_count) : (p_idx += 1) {
        const pass: Pass = if (is_trailers) .All else if (p_idx == 0) .Pseudo else .Regular;
        if (unsafe { Bun__JSValue__isArray(headers) }) {
            let pairs_raw: JSArrayIterHandle = null;
            let pairs_len: u32 = 0;
            if (!unsafe { Bun__JSArrayIter__init(headers, global, &pairs_raw, &pairs_len) }) {
                return error.JsException;
            }
            const pairs = JSArrayIterGuard{ raw: pairs_raw, len: pairs_len };
            while (true) {
                let has_name = false;
                let name_js: JSValue = 0;
                if (!unsafe { Bun__JSArrayIter__next(pairs.raw, &has_name, &name_js) }) {
                    return error.JsException;
                }
                if (!has_name) {
                    break;
                }
                let has_val = false;
                let value_js: JSValue = 0;
                if (!unsafe { Bun__JSArrayIter__next(pairs.raw, &has_val, &value_js) }) {
                    return error.JsException;
                }
                if (!has_val) {
                    break;
                }
                if (unsafe { Bun__JSValue__isEmptyOrUndefinedOrNull(name_js) }
                    || unsafe { Bun__JSValue__isUndefined(value_js) })
                {
                    continue;
                }
                let view_raw: JSStringViewHandle = null;
                if (!unsafe { Bun__JSValue__toStringView(name_js, global, &view_raw) }) {
                    return error.JsException;
                }
                const view = JSStringViewGuard{ raw: view_raw };
                let name_len: usize = 0;
                let name_cap: usize = 0;
                const name_ptr = unsafe {
                    Bun__JSStringView__toUtf8Alloc(view.raw, &name_len, &name_cap)
                };
                const name_buf = OwnedBytes.fromRaw(name_ptr, name_len, name_cap);
                const name_slice = name_buf.asSlice();
                if (name_slice.len > 0) {
                    walk.field(pass, name_slice, value_js)?;
                }
            }
            continue;
        }

        let prop_raw: JSPropIterHandle = null;
        if (!unsafe { Bun__JSPropIter__init(global, object, &prop_raw) }) {
            return error.JsException;
        }
        const prop_iter = JSPropIterGuard{ raw: prop_raw };
        while (true) {
            let has_next = false;
            let name_ptr: ([*]u8!)? = null;
            let name_len: usize = 0;
            let name_cap: usize = 0;
            let value_js: JSValue = 0;
            if (!unsafe {
                Bun__JSPropIter__next(
                    prop_iter.raw,
                    &has_next,
                    &name_ptr,
                    &name_len,
                    &name_cap,
                    &value_js,
                )
            }) {
                return error.JsException;
            }
            if (!has_next) {
                break;
            }
            const name_buf = OwnedBytes.fromRaw(name_ptr, name_len, name_cap);
            if (name_len == 0 || unsafe { Bun__JSValue__isUndefined(value_js) }) {
                continue;
            }
            walk.field(pass, name_buf.asSlice(), value_js)?;
        }
    }
}
