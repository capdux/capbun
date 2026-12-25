// Source: bun-v1.5.0 src/jsc/webcore/DOMURL.rs | Eco: bun-only

//! https://url.spec.whatwg.org/#url-class

import builtin from "builtin";

pub type JsHeap = *!?;
pub type JsScope = *!?;
pub type JsGlobalObject = *!?;
pub type JsLocal = *!?;
pub type JsStructure = *!?;
pub type JsWrapper = *!?;
pub type JSObject = *!?;
pub type JSString = *!?;
pub type JSValue = i64;
pub type This = *!?;
pub type Text = *!?;
pub type Params = *!?;
pub type ParsedHandle = *!?;
pub type WTFStringHandle = *!?;
pub type WTFStringImplPtr = *!?;
pub type BunStringHandle = *!?;
pub type FreshObjectHandle = *!?;
pub type PrototypeHandle = *!?;

pub const OMITTED: u32 = 0xFFFF_FFFF;

pub enum ToFileSystemPathError: u8 {
    Ok = 0,
    NotFileUrl = 1,
    InvalidPath = 2,
    InvalidHost = 3,
    Js = 4,
}

pub enum InvalidURLWord: u8 {
    Code = 0,
    Input = 1,
    Base = 2,
    ErrInvalidUrl = 3,
}

pub err DOMURLError {
    InvalidUrl,
    OutOfMemory,
    JsException,
    InvalidUrlScheme,
    InvalidFileUrlHost,
    InvalidFileUrlPath,
}

pub struct URLOrText {
    is_url: bool = false,
    url: This = null,
    text: Text = null,
}

pub struct FileSystemPathResult {
    status: ToFileSystemPathError = .Ok,
    path: BunStringHandle = null,
}

/// Latin1 or UTF-16 encoded string slice view over a WTFString or URL component.
pub struct EncodedSlice {
    ptr: *!? = null,
    len: usize = 0,
    is_utf16: bool = false,

    static fn empty(): EncodedSlice {
        return EncodedSlice{ ptr: null, len: 0, is_utf16: false };
    }

    static fn latin1(s: string): EncodedSlice {
        return EncodedSlice{
            ptr: unsafe { @ptrCast(@constCast(s.ptr)) },
            len: s.len,
            is_utf16: false,
        };
    }

    fn charAt(idx: usize): u16 {
        if (idx >= _.len || _.ptr == null) return 0;
        if (_.is_utf16) {
            const p: [*]const u16! = unsafe { @ptrCast(@alignCast(_.ptr)) };
            return unsafe { p[idx] };
        }
        const p: [*]const u8! = unsafe { @ptrCast(_.ptr) };
        return unsafe { p[idx] };
    }

    fn get(idx: usize): u16? {
        if (idx >= _.len) return null;
        return _.charAt(idx);
    }

    fn substring(start: usize): EncodedSlice {
        if (start >= _.len) return EncodedSlice.empty();
        if (_.is_utf16) {
            const p: [*]const u16! = unsafe { @ptrCast(@alignCast(_.ptr)) };
            return EncodedSlice{
                ptr: unsafe { @ptrCast(@constCast(&p[start])) },
                len: _.len - start,
                is_utf16: true,
            };
        }
        const p: [*]const u8! = unsafe { @ptrCast(_.ptr) };
        return EncodedSlice{
            ptr: unsafe { @ptrCast(@constCast(&p[start])) },
            len: _.len - start,
            is_utf16: false,
        };
    }

    fn trunc(new_len: usize): EncodedSlice {
        const clamped = if (new_len < _.len) new_len else _.len;
        return EncodedSlice{
            ptr: _.ptr,
            len: clamped,
            is_utf16: _.is_utf16,
        };
    }

    fn hasPrefixAscii(prefix: string): bool {
        if (_.len < prefix.len) return false;
        let i: usize = 0;
        while (i < prefix.len) : (i += 1) {
            if (_.charAt(i) != prefix[i]) return false;
        }
        return true;
    }

    fn eqAscii(other: string): bool {
        if (_.len != other.len) return false;
        let i: usize = 0;
        while (i < other.len) : (i += 1) {
            if (_.charAt(i) != other[i]) return false;
        }
        return true;
    }

    fn indexOfAscii(byte: u8): usize? {
        let i: usize = 0;
        while (i < _.len) : (i += 1) {
            if (_.charAt(i) == byte) return i;
        }
        return null;
    }

    fn lastIndexOfAscii(byte: u8): usize? {
        let i: usize = _.len;
        while (i > 0) {
            i -= 1;
            if (_.charAt(i) == byte) return i;
        }
        return null;
    }

    fn containsAscii(byte: u8): bool {
        return _.indexOfAscii(byte) != null;
    }

    fn containsIgnoreAsciiCase(needle: string): bool {
        if (needle.len == 0) return true;
        if (_.len < needle.len) return false;
        let i: usize = 0;
        const limit = _.len - needle.len;
        while (i <= limit) : (i += 1) {
            let matched = true;
            let j: usize = 0;
            while (j < needle.len) : (j += 1) {
                const c = _.charAt(i + j);
                if (c > 0x7F) {
                    matched = false;
                    break;
                }
                const lc = toLowerAscii(@intCast(c));
                const ln = toLowerAscii(needle[j]);
                if (lc != ln) {
                    matched = false;
                    break;
                }
            }
            if (matched) return true;
        }
        return false;
    }
}

pub @c {
    fn Bun__URLContext__call(cx: JsScope): JsLocal;
    fn Bun__URLContext__hasPort(heap: JsHeap, receiver: JsLocal): bool;
    fn Bun__URLContext__hasSearch(heap: JsHeap, receiver: JsLocal): bool;
    fn Bun__URLContext__hasHash(heap: JsHeap, receiver: JsLocal): bool;

    fn bun_idna__has_punycode_prefix(slice: *const EncodedSlice!): bool;
    fn bun_idna__has_valid_punycode(slice: *const EncodedSlice!): bool;

    fn bun_url__file_url_from_string(path: BunStringHandle): BunStringHandle;
    fn bun_url__resolve_in_working_directory(path: BunStringHandle): BunStringHandle;

    fn bun_string__from_wtf(wtf: WTFStringHandle): BunStringHandle;
    fn bun_string__to_encoded_slice(s: BunStringHandle, out: *EncodedSlice!);
    fn bun_string__release(s: BunStringHandle);

    fn wtf_string__empty(): WTFStringHandle;
    fn wtf_string__from_impl(impl_ptr: WTFStringImplPtr): WTFStringHandle;
    fn wtf_string__try_from_bun_string(s: BunStringHandle): WTFStringHandle;
    fn wtf_string__try_from_latin1(ptr: [*]const u8!, len: usize): WTFStringHandle;
    fn wtf_string__try_copy(slice: *const EncodedSlice!): WTFStringHandle;
    fn wtf_string__try_concat_colon(slice: *const EncodedSlice!): WTFStringHandle;
    fn wtf_string__try_copy_expanding(
        slice: *const EncodedSlice!,
        needle: u8,
        repl_ptr: [*]const u8!,
        repl_len: usize,
    ): WTFStringHandle;
    fn wtf_string__to_impl(s: WTFStringHandle): WTFStringImplPtr;
    fn wtf_string__eq_code_units(a: WTFStringHandle, b: WTFStringImplPtr): bool;
    fn wtf_string__impl_eq_code_units(a: WTFStringImplPtr, b: WTFStringImplPtr): bool;
    fn wtf_string__impl_to_encoded_slice(impl_ptr: WTFStringImplPtr, out: *EncodedSlice!);
    fn wtf_string__impl_byte_length(impl_ptr: WTFStringImplPtr): usize;
    fn wtf_string__impl_cost_during_gc(impl_ptr: WTFStringImplPtr): usize;
    fn wtf_string__length(s: WTFStringHandle): usize;
    fn wtf_string__release(s: WTFStringHandle);

    fn whatwg_url__parse_from_wtf(input: WTFStringImplPtr, base: ParsedHandle): ParsedHandle;
    fn whatwg_url__clone(url: ParsedHandle): ParsedHandle;
    fn whatwg_url__release(url: ParsedHandle);
    fn whatwg_url__is_valid(url: ParsedHandle): bool;
    fn whatwg_url__has_special_scheme(url: ParsedHandle): bool;
    fn whatwg_url__has_opaque_path(url: ParsedHandle): bool;
    fn whatwg_url__is_http_or_https(url: ParsedHandle): bool;
    fn whatwg_url__is_default_port(url: ParsedHandle, port_num: u16): bool;
    fn whatwg_url__port(url: ParsedHandle): i32;
    fn whatwg_url__string(url: ParsedHandle): WTFStringImplPtr;
    fn whatwg_url__href(url: ParsedHandle): BunStringHandle;
    fn whatwg_url__file_system_path(url: ParsedHandle): BunStringHandle;
    fn whatwg_url__protocol(url: ParsedHandle, out: *EncodedSlice!);
    fn whatwg_url__host(url: ParsedHandle, out: *EncodedSlice!);
    fn whatwg_url__hostname(url: ParsedHandle): BunStringHandle;
    fn whatwg_url__protocol_host_and_port(url: ParsedHandle): BunStringHandle;
    fn whatwg_url__encoded_username(url: ParsedHandle, out: *EncodedSlice!);
    fn whatwg_url__encoded_password(url: ParsedHandle, out: *EncodedSlice!);
    fn whatwg_url__pathname(url: ParsedHandle, out: *EncodedSlice!);
    fn whatwg_url__query_with_question_mark(url: ParsedHandle, out: *EncodedSlice!);
    fn whatwg_url__fragment_with_hash(url: ParsedHandle, out: *EncodedSlice!);
    fn whatwg_url__set_protocol(url: ParsedHandle, val: *const EncodedSlice!);
    fn whatwg_url__set_username(url: ParsedHandle, val: *const EncodedSlice!);
    fn whatwg_url__set_password(url: ParsedHandle, val: *const EncodedSlice!);
    fn whatwg_url__set_host(url: ParsedHandle, val: *const EncodedSlice!);
    fn whatwg_url__set_host_and_port(url: ParsedHandle, val: *const EncodedSlice!);
    fn whatwg_url__set_port(url: ParsedHandle, has_port: bool, port_val: u16);
    fn whatwg_url__set_pathname(url: ParsedHandle, val: *const EncodedSlice!);
    fn whatwg_url__set_query(url: ParsedHandle, val: *const EncodedSlice!);
    fn whatwg_url__remove_query(url: ParsedHandle);
    fn whatwg_url__set_fragment(url: ParsedHandle, val: *const EncodedSlice!);
    fn whatwg_url__remove_fragment(url: ParsedHandle);

    fn js_URL__href(wrapper: This, heap: JsHeap): Text;
    fn js_URL__set_href(wrapper: This, heap: JsHeap, href: Text);
    fn js_URL__clear_href(wrapper: This);
    fn js_URL__search_params(wrapper: This, heap: JsHeap): Params;
    fn js_URL__set_search_params(wrapper: This, heap: JsHeap, params: Params);
    fn js_URL__create(structure: JsStructure, heap: JsHeap, parsed: ParsedHandle): This;
    fn js_URL__into_js(heap: JsHeap, parsed: ParsedHandle): This;
    fn js_URL__payload(wrapper: This): *DOMURL!;
    fn js_URL__realm(wrapper: This, heap: JsHeap): JsHeap;

    fn js_URLSearchParams__has_changed(params: Params): bool;
    fn js_URLSearchParams__set_has_changed(params: Params, changed: bool);
    fn js_URLSearchParams__serialize(params: Params): WTFStringHandle;
    fn js_URLSearchParams__set_search(params: Params, slice: *const EncodedSlice!): bool;
    fn js_URLSearchParams__from_search_into_js(realm: JsHeap, slice: *const EncodedSlice!): Params;

    fn js_VM__last_base_url(): *LastBaseURL!;

    fn js_JsScope__heap(cx: JsScope): JsHeap;
    fn js_JsScope__global(cx: JsScope): JsGlobalObject;
    fn js_JsHeap__from_global(global: JsGlobalObject): JsHeap;
    fn js_JsHeap__default_realm(heap: JsHeap): JsHeap;
    fn js_JsHeap__adopt_string(heap: JsHeap, wtf: WTFStringHandle): Text;
    fn js_JsHeap__create_string_from_bun(heap: JsHeap, s: BunStringHandle): Text;
    fn js_JsHeap__copy_encoded_slice(heap: JsHeap, slice: *const EncodedSlice!): Text;
    fn js_JsHeap__create_atom_latin1(heap: JsHeap, ptr: [*]const u8!, len: usize): JsLocal;
    fn js_JsHeap__throw_invalid_url(heap: JsHeap, input: Text, base: Text);
    fn js_JsHeap__throw_url_error(heap: JsHeap, code: u32, msg_ptr: [*]const u8!, msg_len: usize);
    fn js_JsHeap__create_object_with_room(heap: JsHeap, cap: usize): FreshObjectHandle;
    fn js_JsHeap__create_url_context_prototype(heap: JsHeap): PrototypeHandle;
    fn js_JsHeap__create_object_with_prototype(heap: JsHeap, proto: PrototypeHandle): FreshObjectHandle;
    fn js_FreshObject__put_latin1(
        obj: FreshObjectHandle,
        heap: JsHeap,
        key_ptr: [*]const u8!,
        key_len: usize,
        val: JsLocal,
    ): bool;
    fn js_FreshObject__put_new_symbol(
        obj: FreshObjectHandle,
        heap: JsHeap,
        name_ptr: [*]const u8!,
        name_len: usize,
        val: JsLocal,
    );
    fn js_FreshObject__as_value(obj: FreshObjectHandle): JsLocal;

    fn js_JSString__resolve(text: Text, heap: JsHeap): WTFStringImplPtr;
    fn js_JSString__resolved(text: Text, heap: JsHeap): WTFStringImplPtr;
    fn js_JsLocal__boolean(val: bool): JsLocal;
    fn js_JsLocal__number(val: f64): JsLocal;
    fn js_JsLocal__as_url_wrapper(val: JsLocal): This;
    fn js_JsLocal__downcast_object(val: JsLocal): JSObject;
    fn js_JsLocal__from_value(heap: JsHeap, val: JSValue): JsLocal;
    fn js_JsLocal__get_number(val: JsLocal, out: *f64!): bool;
    fn js_JsLocal__to_number(val: JsLocal, global: JsGlobalObject, out: *f64!): bool;
    fn js_JSObject__get_named_bool(obj: JSObject, cx: JsScope, name_ptr: [*]const u8!, name_len: usize, out: *bool!): bool;
    fn js_JSObject__get_direct(obj: JSObject, heap: JsHeap, key: JsLocal): JsLocal;

    fn js_Inspect__constructor_name(cx: JsScope, obj: This, fallback_ptr: [*]const u8!, fallback_len: usize): WTFStringHandle;
    fn js_Inspect__named_data(cx: JsScope, name: WTFStringHandle, data: JsLocal, options: JsLocal): JsLocal;
}

pub const ERR_INVALID_URL_SCHEME: u32 = 1;
pub const ERR_INVALID_FILE_URL_HOST: u32 = 2;
pub const ERR_INVALID_FILE_URL_PATH: u32 = 3;

/// Owned `WTFString` handle released deterministically in `~init()`.
pub struct WTFString {
    raw: WTFStringHandle = null,

    static fn empty(): WTFString {
        return WTFString{ raw: unsafe { wtf_string__empty() } };
    }

    static fn fromImpl(impl_ptr: WTFStringImplPtr): WTFString {
        return WTFString{ raw: unsafe { wtf_string__from_impl(impl_ptr) } };
    }

    static fn tryFromBunString(s: BunStringHandle): WTFString! {
        const raw = unsafe { wtf_string__try_from_bun_string(s) };
        if (raw == null) return error.OutOfMemory;
        return WTFString{ raw: raw };
    }

    static fn tryFromLatin1(s: string): WTFString! {
        const raw = unsafe { wtf_string__try_from_latin1(s.ptr, s.len) };
        if (raw == null) return error.OutOfMemory;
        return WTFString{ raw: raw };
    }

    static fn tryCopy(slice: EncodedSlice): WTFString! {
        const raw = unsafe { wtf_string__try_copy(&slice) };
        if (raw == null) return error.OutOfMemory;
        return WTFString{ raw: raw };
    }

    fn toImpl(): WTFStringImplPtr {
        return unsafe { wtf_string__to_impl(_.raw) };
    }

    fn length(): usize {
        if (_.raw == null) return 0;
        return unsafe { wtf_string__length(_.raw) };
    }

    fn eqCodeUnits(other: WTFStringImplPtr): bool {
        if (_.raw == null) return false;
        return unsafe { wtf_string__eq_code_units(_.raw, other) };
    }

    fn toEncodedSlice(): EncodedSlice {
        let out = EncodedSlice.empty();
        if (_.raw != null) {
            const impl_ptr = _.toImpl();
            unsafe { wtf_string__impl_to_encoded_slice(impl_ptr, &out); }
        }
        return out;
    }

    fn intoRaw(*_): WTFStringHandle {
        const ptr = _.raw;
        _.raw = null;
        return ptr;
    }

    fn clear(*_) {
        if (_.raw != null) {
            unsafe { wtf_string__release(_.raw); }
            _.raw = null;
        }
    }

    ~init() {
        _.clear();
    }
}

/// Owned WHATWG `Parsed` URL handle; released deterministically in `~init()`.
pub struct ParsedURL {
    raw: ParsedHandle = null,

    static fn fromWtf(input: WTFStringImplPtr, base: ParsedHandle): ParsedURL {
        return ParsedURL{
            raw: unsafe { whatwg_url__parse_from_wtf(input, base) },
        };
    }

    fn clone(): ParsedURL {
        if (_.raw == null) return ParsedURL{};
        return ParsedURL{
            raw: unsafe { whatwg_url__clone(_.raw) },
        };
    }

    fn isValid(): bool {
        if (_.raw == null) return false;
        return unsafe { whatwg_url__is_valid(_.raw) };
    }

    fn hasSpecialScheme(): bool {
        if (_.raw == null) return false;
        return unsafe { whatwg_url__has_special_scheme(_.raw) };
    }

    fn hasOpaquePath(): bool {
        if (_.raw == null) return false;
        return unsafe { whatwg_url__has_opaque_path(_.raw) };
    }

    fn isHttpOrHttps(): bool {
        if (_.raw == null) return false;
        return unsafe { whatwg_url__is_http_or_https(_.raw) };
    }

    fn isDefaultPort(port_num: u16): bool {
        if (_.raw == null) return false;
        return unsafe { whatwg_url__is_default_port(_.raw, port_num) };
    }

    fn portRaw(): i32 {
        if (_.raw == null) return -1;
        return unsafe { whatwg_url__port(_.raw) };
    }

    fn stringImpl(): WTFStringImplPtr {
        return unsafe { whatwg_url__string(_.raw) };
    }

    fn protocolSlice(): EncodedSlice {
        let out = EncodedSlice.empty();
        unsafe { whatwg_url__protocol(_.raw, &out); }
        return out;
    }

    fn hostSlice(): EncodedSlice {
        let out = EncodedSlice.empty();
        unsafe { whatwg_url__host(_.raw, &out); }
        return out;
    }

    fn usernameSlice(): EncodedSlice {
        let out = EncodedSlice.empty();
        unsafe { whatwg_url__encoded_username(_.raw, &out); }
        return out;
    }

    fn passwordSlice(): EncodedSlice {
        let out = EncodedSlice.empty();
        unsafe { whatwg_url__encoded_password(_.raw, &out); }
        return out;
    }

    fn pathnameSlice(): EncodedSlice {
        let out = EncodedSlice.empty();
        unsafe { whatwg_url__pathname(_.raw, &out); }
        return out;
    }

    fn querySlice(): EncodedSlice {
        let out = EncodedSlice.empty();
        unsafe { whatwg_url__query_with_question_mark(_.raw, &out); }
        return out;
    }

    fn fragmentSlice(): EncodedSlice {
        let out = EncodedSlice.empty();
        unsafe { whatwg_url__fragment_with_hash(_.raw, &out); }
        return out;
    }

    fn intoRaw(*_): ParsedHandle {
        const ptr = _.raw;
        _.raw = null;
        return ptr;
    }

    fn replace(*_, move next: ParsedURL) {
        const old = _.raw;
        _.raw = next.intoRaw();
        if (old != null) {
            unsafe { whatwg_url__release(old); }
        }
    }

    fn clear(*_) {
        if (_.raw != null) {
            unsafe { whatwg_url__release(_.raw); }
            _.raw = null;
        }
    }

    ~init() {
        _.clear();
    }
}

/// Cache of the last valid base URL used across `new URL(input, base)` calls.
pub struct LastBaseURL {
    has_value: bool = false,
    text: WTFString = WTFString{},
    parsed: ParsedURL = ParsedURL{},

    fn clear(*_) {
        _.has_value = false;
        _.text.clear();
        _.parsed.clear();
    }

    ~init() {
        _.clear();
    }
}

/// WebIDL `URL` (`DOMURL`) payload.
pub struct DOMURL {
    url: ParsedURL = ParsedURL{},
    initial_cost: u16 = 0,

    static fn new(move parsed: ParsedURL): DOMURL {
        const impl_ptr = parsed.stringImpl();
        const raw_cost = unsafe { wtf_string__impl_cost_during_gc(impl_ptr) };
        const clamped: u16 = if (raw_cost > 0xFFFF) 0xFFFF else @intCast(raw_cost);
        return DOMURL{
            url: move parsed,
            initial_cost: clamped,
        };
    }

    fn estimatedSize(): usize {
        return _.initial_cost;
    }

    fn memoryCost(): usize {
        return unsafe { wtf_string__impl_byte_length(_.url.stringImpl()) };
    }

    fn catchUp(*_, wrapper: This, heap: JsHeap)! {
        const params = changedParams(wrapper, heap);
        if (params != null) {
            _.takeQueryFrom(wrapper, params)?;
        }
    }

    fn takeQueryFrom(*_, wrapper: This, params: Params)! {
        const query_raw = unsafe { js_URLSearchParams__serialize(params) };
        if (query_raw == null) return error.OutOfMemory;
        let query = WTFString{ raw: query_raw };
        let cloned = _.url.clone();
        if (query.length() == 0) {
            unsafe { whatwg_url__remove_query(cloned.raw); }
        } else {
            const slice = query.toEncodedSlice();
            unsafe { whatwg_url__set_query(cloned.raw, &slice); }
        }
        unsafe {
            js_URLSearchParams__set_has_changed(params, false);
            js_URL__clear_href(wrapper);
        }
        _.url.replace(move cloned);
    }

    fn replace(*_, wrapper: This, heap: JsHeap, move next_url: ParsedURL)! {
        const params = unsafe { js_URL__search_params(wrapper, heap) };
        let params_ok = true;
        if (params != null) {
            const s = searchSlice(next_url.raw);
            params_ok = unsafe { js_URLSearchParams__set_search(params, &s) };
        }
        unsafe { js_URL__clear_href(wrapper); }
        _.url.replace(move next_url);
        if (!params_ok) return error.OutOfMemory;
    }

    fn part(*_, wrapper: This, heap: JsHeap, slice: EncodedSlice): Text! {
        const text = unsafe { js_JsHeap__copy_encoded_slice(heap, &slice) };
        if (text == null) return error.OutOfMemory;
        return text;
    }

    static fn constructor(heap: JsHeap, structure: JsStructure, input: Text, base: Text): This! {
        let parsed = parseInputs(heap, input, base)?;
        if (!parsed.isValid()) {
            invalidUrl(heap, input, base);
            return error.InvalidUrl;
        }
        const resolved = unsafe { js_JSString__resolved(input, heap) };
        const is_href = resolved != null && resolved == parsed.stringImpl();
        const wrapper = unsafe { js_URL__create(structure, heap, parsed.intoRaw()) };
        if (is_href) {
            unsafe { js_URL__set_href(wrapper, heap, input); }
        }
        return wrapper;
    }

    static fn parse(heap: JsHeap, input: Text, base: Text): This?! {
        let parsed = parseInputs(heap, input, base)?;
        if (!parsed.isValid()) return null;
        return unsafe { js_URL__into_js(heap, parsed.intoRaw()) };
    }

    static fn canParse(heap: JsHeap, input: Text, base: Text): bool! {
        const parsed = parseInputs(heap, input, base)?;
        return parsed.isValid();
    }

    /// `new URL(href)`
    static fn create(heap: JsHeap, href_str: BunStringHandle): This! {
        let wtf = WTFString.tryFromBunString(href_str)?;
        const parsed_opt = parseAlone(wtf.toImpl());
        if (parsed := parsed_opt) {
            let owned = move parsed;
            const realm = unsafe { js_JsHeap__default_realm(heap) };
            return unsafe { js_URL__into_js(realm, owned.intoRaw()) };
        }
        const js_text = unsafe { js_JsHeap__adopt_string(heap, wtf.intoRaw()) };
        invalidUrl(heap, js_text, null);
        return error.InvalidUrl;
    }

    static fn cast(value: JSValue, global: JsGlobalObject): This {
        const heap = unsafe { js_JsHeap__from_global(global) };
        const local = unsafe { js_JsLocal__from_value(heap, value) };
        return unsafe { js_JsLocal__as_url_wrapper(local) };
    }

    fn getHref(*_, wrapper: This, heap: JsHeap): Text! {
        const cached = unsafe { js_URL__href(wrapper, heap) };
        if (cached != null && changedParams(wrapper, heap) == null) {
            return cached;
        }
        return _.createHref(wrapper, heap);
    }

    fn createHref(*_, wrapper: This, heap: JsHeap): Text! {
        _.catchUp(wrapper, heap)?;
        let href = WTFString.fromImpl(_.url.stringImpl());
        const js_href = unsafe { js_JsHeap__adopt_string(heap, href.intoRaw()) };
        unsafe { js_URL__set_href(wrapper, heap, js_href); }
        return js_href;
    }

    fn hasSameHrefAs(*_, wrapper: This, heap: JsHeap, other_val: JsLocal): JsLocal! {
        const other = unsafe { js_JsLocal__as_url_wrapper(other_val) };
        if (other == null) {
            return unsafe { js_JsLocal__boolean(false) };
        }
        const other_payload = unsafe { js_URL__payload(other) };
        unsafe { other_payload.catchUp(other, heap)?; }
        _.catchUp(wrapper, heap)?;
        const is_same = unsafe {
            wtf_string__impl_eq_code_units(_.url.stringImpl(), other_payload.url.stringImpl())
        };
        return unsafe { js_JsLocal__boolean(is_same) };
    }

    fn setHref(*_, wrapper: This, heap: JsHeap, value: Text)! {
        let parsed = parseInputs(heap, value, null)?;
        if (!parsed.isValid()) {
            invalidUrl(heap, value, null);
            return error.InvalidUrl;
        }
        _.replace(wrapper, heap, move parsed)?;
    }

    fn getOrigin(*_, wrapper: This, heap: JsHeap): Text! {
        _.catchUp(wrapper, heap)?;
        let s = originString(_.url.raw)?;
        return unsafe { js_JsHeap__adopt_string(heap, s.intoRaw()) };
    }

    fn getProtocol(*_, wrapper: This, heap: JsHeap): Text! {
        _.catchUp(wrapper, heap)?;
        let s = protocolString(_.url.raw)?;
        return unsafe { js_JsHeap__adopt_string(heap, s.intoRaw()) };
    }

    fn setProtocol(*_, wrapper: This, heap: JsHeap, value: Text)! {
        const resolved = unsafe { js_JSString__resolve(value, heap) };
        if (resolved == null) return error.JsException;
        _.catchUp(wrapper, heap)?;
        let val_slice = EncodedSlice.empty();
        unsafe { wtf_string__impl_to_encoded_slice(resolved, &val_slice); }
        let cloned = _.url.clone();
        unsafe { whatwg_url__set_protocol(cloned.raw, &val_slice); }
        if (accepted := parseAlone(cloned.stringImpl())) {
            _.replace(wrapper, heap, move accepted)?;
        }
    }

    fn getUsername(*_, wrapper: This, heap: JsHeap): Text! {
        _.catchUp(wrapper, heap)?;
        return _.part(wrapper, heap, _.url.usernameSlice());
    }

    fn setUsername(*_, wrapper: This, heap: JsHeap, value: Text)! {
        const resolved = unsafe { js_JSString__resolve(value, heap) };
        if (resolved == null) return error.JsException;
        _.catchUp(wrapper, heap)?;
        let val_slice = EncodedSlice.empty();
        unsafe { wtf_string__impl_to_encoded_slice(resolved, &val_slice); }
        let cloned = _.url.clone();
        if (!cannotHaveCredentialsOrPort(cloned.raw)) {
            unsafe { whatwg_url__set_username(cloned.raw, &val_slice); }
            if (accepted := parseAlone(cloned.stringImpl())) {
                _.replace(wrapper, heap, move accepted)?;
            }
        }
    }

    fn getPassword(*_, wrapper: This, heap: JsHeap): Text! {
        _.catchUp(wrapper, heap)?;
        return _.part(wrapper, heap, _.url.passwordSlice());
    }

    fn setPassword(*_, wrapper: This, heap: JsHeap, value: Text)! {
        const resolved = unsafe { js_JSString__resolve(value, heap) };
        if (resolved == null) return error.JsException;
        _.catchUp(wrapper, heap)?;
        let val_slice = EncodedSlice.empty();
        unsafe { wtf_string__impl_to_encoded_slice(resolved, &val_slice); }
        let cloned = _.url.clone();
        if (!cannotHaveCredentialsOrPort(cloned.raw)) {
            unsafe { whatwg_url__set_password(cloned.raw, &val_slice); }
            if (accepted := parseAlone(cloned.stringImpl())) {
                _.replace(wrapper, heap, move accepted)?;
            }
        }
    }

    fn getHost(*_, wrapper: This, heap: JsHeap): Text! {
        _.catchUp(wrapper, heap)?;
        let s = hostString(_.url.raw)?;
        return unsafe { js_JsHeap__adopt_string(heap, s.intoRaw()) };
    }

    fn setHost(*_, wrapper: This, heap: JsHeap, value: Text)! {
        const resolved = unsafe { js_JSString__resolve(value, heap) };
        if (resolved == null) return error.JsException;
        _.catchUp(wrapper, heap)?;
        let val_slice = EncodedSlice.empty();
        unsafe { wtf_string__impl_to_encoded_slice(resolved, &val_slice); }
        let cloned = _.url.clone();
        if (setHostAndPort(cloned.raw, val_slice)) {
            if (accepted := parseAlone(cloned.stringImpl())) {
                _.replace(wrapper, heap, move accepted)?;
            }
        }
    }

    fn getHostname(*_, wrapper: This, heap: JsHeap): Text! {
        _.catchUp(wrapper, heap)?;
        return _.part(wrapper, heap, _.url.hostSlice());
    }

    fn setHostname(*_, wrapper: This, heap: JsHeap, value: Text)! {
        const resolved = unsafe { js_JSString__resolve(value, heap) };
        if (resolved == null) return error.JsException;
        _.catchUp(wrapper, heap)?;
        let val_slice = EncodedSlice.empty();
        unsafe { wtf_string__impl_to_encoded_slice(resolved, &val_slice); }
        let cloned = _.url.clone();
        if (!((val_slice.len == 0 && needsHost(cloned.raw)) || cloned.hasOpaquePath())) {
            unsafe { whatwg_url__set_host(cloned.raw, &val_slice); }
            if (hasAcceptableHost(cloned.raw)) {
                if (accepted := parseAlone(cloned.stringImpl())) {
                    _.replace(wrapper, heap, move accepted)?;
                }
            }
        }
    }

    fn getPort(*_, wrapper: This, heap: JsHeap): Text! {
        _.catchUp(wrapper, heap)?;
        let s = portString(_.url.raw)?;
        return unsafe { js_JsHeap__adopt_string(heap, s.intoRaw()) };
    }

    fn setPort(*_, wrapper: This, heap: JsHeap, value: Text)! {
        const resolved = unsafe { js_JSString__resolve(value, heap) };
        if (resolved == null) return error.JsException;
        _.catchUp(wrapper, heap)?;
        let val_slice = EncodedSlice.empty();
        unsafe { wtf_string__impl_to_encoded_slice(resolved, &val_slice); }
        let cloned = _.url.clone();
        if (!cannotHaveCredentialsOrPort(cloned.raw)) {
            const parsed_port = parsePort(val_slice, cloned.raw);
            if (parsed_port.valid) {
                unsafe { whatwg_url__set_port(cloned.raw, parsed_port.has_port, parsed_port.port); }
                if (accepted := parseAlone(cloned.stringImpl())) {
                    _.replace(wrapper, heap, move accepted)?;
                }
            }
        }
    }

    fn getPathname(*_, wrapper: This, heap: JsHeap): Text! {
        _.catchUp(wrapper, heap)?;
        return _.part(wrapper, heap, _.url.pathnameSlice());
    }

    fn setPathname(*_, wrapper: This, heap: JsHeap, value: Text)! {
        const resolved = unsafe { js_JSString__resolve(value, heap) };
        if (resolved == null) return error.JsException;
        _.catchUp(wrapper, heap)?;
        let val_slice = EncodedSlice.empty();
        unsafe { wtf_string__impl_to_encoded_slice(resolved, &val_slice); }
        let cloned = _.url.clone();
        if (!cloned.hasOpaquePath()) {
            unsafe { whatwg_url__set_pathname(cloned.raw, &val_slice); }
            if (accepted := parseAlone(cloned.stringImpl())) {
                _.replace(wrapper, heap, move accepted)?;
            }
        }
    }

    fn getHash(*_, wrapper: This, heap: JsHeap): Text! {
        _.catchUp(wrapper, heap)?;
        return _.part(wrapper, heap, hashSlice(_.url.raw));
    }

    fn setHash(*_, wrapper: This, heap: JsHeap, value: Text)! {
        const resolved = unsafe { js_JSString__resolve(value, heap) };
        if (resolved == null) return error.JsException;
        _.catchUp(wrapper, heap)?;
        let val_slice = EncodedSlice.empty();
        unsafe { wtf_string__impl_to_encoded_slice(resolved, &val_slice); }
        let cloned = _.url.clone();
        if (val_slice.len == 0) {
            unsafe { whatwg_url__remove_fragment(cloned.raw); }
        } else {
            const start: usize = if (val_slice.hasPrefixAscii("#")) 1 else 0;
            const sub = val_slice.substring(start);
            unsafe { whatwg_url__set_fragment(cloned.raw, &sub); }
        }
        if (accepted := parseAlone(cloned.stringImpl())) {
            _.replace(wrapper, heap, move accepted)?;
        }
    }

    fn getSearch(*_, wrapper: This, heap: JsHeap): Text! {
        _.catchUp(wrapper, heap)?;
        return _.part(wrapper, heap, searchSlice(_.url.raw));
    }

    fn setSearch(*_, wrapper: This, heap: JsHeap, value: Text)! {
        const resolved = unsafe { js_JSString__resolve(value, heap) };
        if (resolved == null) return error.JsException;
        _.catchUp(wrapper, heap)?;
        let val_slice = EncodedSlice.empty();
        unsafe { wtf_string__impl_to_encoded_slice(resolved, &val_slice); }
        let cloned = _.url.clone();
        if (val_slice.len == 0) {
            unsafe { whatwg_url__remove_query(cloned.raw); }
        } else if (!val_slice.containsAscii('#')) {
            unsafe { whatwg_url__set_query(cloned.raw, &val_slice); }
        } else {
            const repl = "%23";
            const escaped_raw = unsafe {
                wtf_string__try_copy_expanding(&val_slice, '#', repl.ptr, repl.len)
            };
            if (escaped_raw == null) return error.OutOfMemory;
            let escaped = WTFString{ raw: escaped_raw };
            const esc_slice = escaped.toEncodedSlice();
            unsafe { whatwg_url__set_query(cloned.raw, &esc_slice); }
        }
        if (accepted := parseAlone(cloned.stringImpl())) {
            _.replace(wrapper, heap, move accepted)?;
        }
    }

    fn getSearchParams(*_, wrapper: This, heap: JsHeap): Params! {
        const existing = unsafe { js_URL__search_params(wrapper, heap) };
        if (existing != null) return existing;
        return _.createSearchParams(wrapper, heap);
    }

    fn createSearchParams(*_, wrapper: This, heap: JsHeap): Params! {
        const s = searchSlice(_.url.raw);
        const realm = unsafe { js_URL__realm(wrapper, heap) };
        const params = unsafe { js_URLSearchParams__from_search_into_js(realm, &s) };
        if (params == null) return error.OutOfMemory;
        unsafe { js_URL__set_search_params(wrapper, heap, params); }
        return params;
    }

    fn validHref(*_, wrapper: This, heap: JsHeap): BunStringHandle?! {
        _.catchUp(wrapper, heap)?;
        if (!_.url.isValid()) return null;
        return unsafe { whatwg_url__href(_.url.raw) };
    }

    fn fileSystemPath(*_, wrapper: This, heap: JsHeap): FileSystemPathResult {
        _.catchUp(wrapper, heap) catch {
            return FileSystemPathResult{ status: .Js, path: null };
        };
        if (!isFile(_.url.raw)) {
            return FileSystemPathResult{ status: .NotFileUrl, path: null };
        }
        if (builtin.os.tag != .windows && _.url.hostSlice().len > 0) {
            return FileSystemPathResult{ status: .InvalidHost, path: null };
        }
        if (hasEncodedSeparator(_.url.raw)) {
            return FileSystemPathResult{ status: .InvalidPath, path: null };
        }
        return FileSystemPathResult{
            status: .Ok,
            path: unsafe { whatwg_url__file_system_path(_.url.raw) },
        };
    }

    static fn inspectCustom(
        receiver: JsLocal,
        cx: JsScope,
        depth: JsLocal,
        options: JsLocal,
    ): JsLocal! {
        const wrapper = unsafe { js_JsLocal__as_url_wrapper(receiver) };
        if (wrapper == null) return receiver;
        const heap = unsafe { js_JsScope__heap(cx) };
        const payload = unsafe { js_URL__payload(wrapper) };
        unsafe { payload.catchUp(wrapper, heap)?; }
        const cloned = unsafe { payload.url.clone() };
        const params = unsafe { payload.getSearchParams(wrapper, heap)? };

        let href_s = WTFString.fromImpl(cloned.stringImpl());
        let origin_s = originString(cloned.raw)?;
        let proto_s = protocolString(cloned.raw)?;
        let user_s = WTFString.tryCopy(cloned.usernameSlice())?;
        let pass_s = WTFString.tryCopy(cloned.passwordSlice())?;
        let host_s = hostString(cloned.raw)?;
        let hostname_s = WTFString.tryCopy(cloned.hostSlice())?;
        let port_s = portString(cloned.raw)?;
        let path_s = WTFString.tryCopy(cloned.pathnameSlice())?;
        let search_s = WTFString.tryCopy(searchSlice(cloned.raw))?;
        let hash_s = WTFString.tryCopy(hashSlice(cloned.raw))?;

        let context_val: JsLocal = null;
        const opts_obj = unsafe { js_JsLocal__downcast_object(options) };
        if (opts_obj != null) {
            const key = "showHidden";
            let show_hidden = false;
            if (!unsafe { js_JSObject__get_named_bool(opts_obj, cx, key.ptr, key.len, &show_hidden) }) {
                return error.JsException;
            }
            if (show_hidden) {
                unsafe { payload.catchUp(wrapper, heap)?; }
                const ctx_url = unsafe { payload.url.clone() };
                context_val = createContext(heap, ctx_url.raw)?;
            }
        }

        const data = unsafe { js_JsHeap__create_object_with_room(heap, 12) };
        putProp(data, heap, "href", unsafe { js_JsHeap__adopt_string(heap, href_s.intoRaw()) })?;
        putProp(data, heap, "origin", unsafe { js_JsHeap__adopt_string(heap, origin_s.intoRaw()) })?;
        putProp(data, heap, "protocol", unsafe { js_JsHeap__adopt_string(heap, proto_s.intoRaw()) })?;
        putProp(data, heap, "username", unsafe { js_JsHeap__adopt_string(heap, user_s.intoRaw()) })?;
        putProp(data, heap, "password", unsafe { js_JsHeap__adopt_string(heap, pass_s.intoRaw()) })?;
        putProp(data, heap, "host", unsafe { js_JsHeap__adopt_string(heap, host_s.intoRaw()) })?;
        putProp(data, heap, "hostname", unsafe { js_JsHeap__adopt_string(heap, hostname_s.intoRaw()) })?;
        putProp(data, heap, "port", unsafe { js_JsHeap__adopt_string(heap, port_s.intoRaw()) })?;
        putProp(data, heap, "pathname", unsafe { js_JsHeap__adopt_string(heap, path_s.intoRaw()) })?;
        putProp(data, heap, "search", unsafe { js_JsHeap__adopt_string(heap, search_s.intoRaw()) })?;
        putProp(data, heap, "searchParams", params)?;
        putProp(data, heap, "hash", unsafe { js_JsHeap__adopt_string(heap, hash_s.intoRaw()) })?;

        if (context_val != null) {
            const sym_name = "context";
            unsafe { js_FreshObject__put_new_symbol(data, heap, sym_name.ptr, sym_name.len, context_val); }
        }
        const data_val = unsafe { js_FreshObject__as_value(data) };
        const fallback = "URL";
        const name_raw = unsafe { js_Inspect__constructor_name(cx, wrapper, fallback.ptr, fallback.len) };
        if (name_raw == null) return error.JsException;
        let name = WTFString{ raw: name_raw };
        let depth_num: f64 = 0.0;
        const global = unsafe { js_JsScope__global(cx) };
        if (!unsafe { js_JsLocal__to_number(depth, global, &depth_num) }) {
            return error.JsException;
        }
        if (depth_num < 0.0) {
            return receiver;
        }
        const inspected = unsafe { js_Inspect__named_data(cx, name.raw, data_val, options) };
        if (inspected == null) return error.JsException;
        return inspected;
    }
}

pub struct ParsePortResult {
    valid: bool = false,
    has_port: bool = false,
    port: u16 = 0,
}

fn toLowerAscii(c: u8): u8 {
    if (c >= 'A' && c <= 'Z') return c + 32;
    return c;
}

fn isAsciiAlpha(c: u16): bool {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

fn isAsciiDigit(c: u16): bool {
    return c >= '0' && c <= '9';
}

fn isAsciiAlnum(c: u16): bool {
    return isAsciiAlpha(c) || isAsciiDigit(c);
}

fn isSlash(c: u16): bool {
    return c == '/' || c == '\\';
}

fn isSchemeChar(c: u16): bool {
    return isAsciiAlnum(c) || c == '+' || c == '-' || c == '.';
}

fn isAuthorityEnd(c: u16): bool {
    return c == '/' || c == '\\' || c == '?' || c == '#';
}

fn changedParams(wrapper: This, heap: JsHeap): Params {
    const params = unsafe { js_URL__search_params(wrapper, heap) };
    if (params != null && unsafe { js_URLSearchParams__has_changed(params) }) {
        return params;
    }
    return @as(Params, null);
}

pub fn isAcceptable(url: ParsedHandle, input: WTFStringImplPtr): bool {
    if (!unsafe { whatwg_url__is_valid(url) }) return false;
    let host_s = EncodedSlice.empty();
    unsafe { whatwg_url__host(url, &host_s); }
    if (!unsafe { bun_idna__has_punycode_prefix(&host_s) }) return true;
    return hasValidLabels(url, input);
}

fn hasValidLabels(url: ParsedHandle, input: WTFStringImplPtr): bool {
    if (!unsafe { whatwg_url__has_special_scheme(url) }) return true;
    let slice = EncodedSlice.empty();
    unsafe { wtf_string__impl_to_encoded_slice(input, &slice); }
    if (!maySpellPunycodeLabel(slice)) return true;
    let host_s = EncodedSlice.empty();
    unsafe { whatwg_url__host(url, &host_s); }
    return unsafe { bun_idna__has_valid_punycode(&host_s) };
}

fn maySpellPunycodeLabel(input: EncodedSlice): bool {
    let i: usize = 0;
    while (i < input.len) : (i += 1) {
        const c = input.charAt(i);
        if (c == 0x09 || c == 0x0A || c == 0x0D) return true;
    }
    let start: usize = 0;
    while (start < input.len && input.charAt(start) <= ' ') : (start += 1) {}
    let rest = input.substring(start);
    if (rest.len > 0 && isAsciiAlpha(rest.charAt(0))) {
        let s: usize = 0;
        while (s < rest.len && isSchemeChar(rest.charAt(s))) : (s += 1) {}
        const after = rest.substring(s);
        if (after.hasPrefixAscii(":")) {
            rest = after.substring(1);
        }
    }
    let slash_skip: usize = 0;
    while (slash_skip < rest.len && isSlash(rest.charAt(slash_skip))) : (slash_skip += 1) {}
    rest = rest.substring(slash_skip);
    let auth_len: usize = 0;
    while (auth_len < rest.len && !isAuthorityEnd(rest.charAt(auth_len))) : (auth_len += 1) {}
    const authority = rest.trunc(auth_len);
    if (authority.containsAscii('%')) return true;
    return unsafe { bun_idna__has_punycode_prefix(&authority) };
}

fn parseAlone(input: WTFStringImplPtr): ParsedURL? {
    let parsed = ParsedURL.fromWtf(input, null);
    if (isAcceptable(parsed.raw, input)) {
        return move parsed;
    }
    return null;
}

fn parseAgainst(input: WTFStringImplPtr, base: WTFStringImplPtr): ParsedURL {
    const last = unsafe { js_VM__last_base_url() };
    if (unsafe { last.has_value && last.text.eqCodeUnits(base) }) {
        return ParsedURL.fromWtf(input, unsafe { last.parsed.raw });
    }
    let parsed_base = ParsedURL.fromWtf(base, null);
    if (!parsed_base.isValid()) {
        return parsed_base;
    }
    if (!isAcceptable(parsed_base.raw, base)) {
        const empty_wtf = WTFString.empty();
        return ParsedURL.fromWtf(empty_wtf.toImpl(), null);
    }
    const out_url = ParsedURL.fromWtf(input, parsed_base.raw);
    unsafe {
        last.text.clear();
        last.text = WTFString.fromImpl(base);
        last.parsed.replace(move parsed_base);
        last.has_value = true;
    }
    return out_url;
}

fn parseInputs(heap: JsHeap, input: Text, base: Text): ParsedURL! {
    const input_impl = unsafe { js_JSString__resolve(input, heap) };
    if (input_impl == null) return error.JsException;
    let url = ParsedURL{};
    if (base == null) {
        url = ParsedURL.fromWtf(input_impl, null);
    } else {
        const base_impl = unsafe { js_JSString__resolve(base, heap) };
        if (base_impl == null) return error.JsException;
        url = parseAgainst(input_impl, base_impl);
    }
    if (!isAcceptable(url.raw, input_impl)) {
        url.clear();
    }
    return url;
}

fn invalidUrl(heap: JsHeap, input: Text, base: Text) {
    unsafe { js_JsHeap__throw_invalid_url(heap, input, base); }
}

fn portOf(url: ParsedHandle): u16? {
    const p = unsafe { whatwg_url__port(url) };
    if (p < 0 || p > 0xFFFF) return null;
    return @intCast(p);
}

fn protocolEq(url: ParsedHandle, expected: string): bool {
    let proto = EncodedSlice.empty();
    unsafe { whatwg_url__protocol(url, &proto); }
    return proto.eqAscii(expected);
}

fn isFile(url: ParsedHandle): bool {
    return protocolEq(url, "file");
}

fn cannotHaveCredentialsOrPort(url: ParsedHandle): bool {
    let host_s = EncodedSlice.empty();
    unsafe { whatwg_url__host(url, &host_s); }
    return host_s.len == 0 || isFile(url);
}

fn hasEncodedSeparator(url: ParsedHandle): bool {
    let path = EncodedSlice.empty();
    unsafe { whatwg_url__pathname(url, &path); }
    if (first := path.indexOfAscii('%')) {
        const tail = path.substring(first);
        if (tail.containsIgnoreAsciiCase("%2f")) return true;
        if (builtin.os.tag == .windows && tail.containsIgnoreAsciiCase("%5c")) return true;
    }
    return false;
}

fn hasOrigin(url: ParsedHandle): bool {
    if (unsafe { whatwg_url__is_http_or_https(url) }) return true;
    return protocolEq(url, "wss")
        || protocolEq(url, "ws")
        || protocolEq(url, "ftp")
        || protocolEq(url, "ftps");
}

fn originString(url: ParsedHandle): WTFString! {
    if (hasOrigin(url)) {
        const bun_s = unsafe { whatwg_url__protocol_host_and_port(url) };
        return WTFString.tryFromBunString(bun_s);
    }
    if (protocolEq(url, "blob")) {
        let path = EncodedSlice.empty();
        unsafe { whatwg_url__pathname(url, &path); }
        const path_wtf = WTFString.tryCopy(path)?;
        const inner = ParsedURL.fromWtf(path_wtf.toImpl(), null);
        if (hasOrigin(inner.raw) || isFile(inner.raw)) {
            const inner_origin = unsafe { whatwg_url__protocol_host_and_port(inner.raw) };
            return WTFString.tryFromBunString(inner_origin);
        }
    }
    return WTFString.tryFromLatin1("null");
}

fn protocolString(url: ParsedHandle): WTFString! {
    let proto = EncodedSlice.empty();
    unsafe { whatwg_url__protocol(url, &proto); }
    const raw = unsafe { wtf_string__try_concat_colon(&proto) };
    if (raw == null) return error.OutOfMemory;
    return WTFString{ raw: raw };
}

fn hostString(url: ParsedHandle): WTFString! {
    const bun_s = unsafe { whatwg_url__hostname(url) };
    return WTFString.tryFromBunString(bun_s);
}

fn formatU16(val: u16, buf: *[8]u8): string {
    if (val == 0) {
        buf[0] = '0';
        return buf[0..1];
    }
    let tmp: [8]u8 = undefined;
    let n = val;
    let len: usize = 0;
    while (n > 0) {
        tmp[len] = @intCast('0' + (n % 10));
        n /= 10;
        len += 1;
    }
    let i: usize = 0;
    while (i < len) : (i += 1) {
        buf[i] = tmp[len - 1 - i];
    }
    return buf[0..len];
}

fn portString(url: ParsedHandle): WTFString! {
    if (p := portOf(url)) {
        let buf: [8]u8 = undefined;
        const formatted = formatU16(p, *buf);
        return WTFString.tryFromLatin1(formatted);
    }
    return WTFString.empty();
}

fn searchSlice(url: ParsedHandle): EncodedSlice {
    let q = EncodedSlice.empty();
    unsafe { whatwg_url__query_with_question_mark(url, &q); }
    if (q.len > 1) return q;
    return EncodedSlice.empty();
}

fn hashSlice(url: ParsedHandle): EncodedSlice {
    let h = EncodedSlice.empty();
    unsafe { whatwg_url__fragment_with_hash(url, &h); }
    if (h.len > 1) return h;
    return EncodedSlice.empty();
}

/// https://url.spec.whatwg.org/#port-state with a state override.
pub fn parsePort(text: EncodedSlice, url: ParsedHandle): ParsePortResult {
    let port_acc: u32 = 0;
    let has_digit = false;
    let i: usize = 0;
    while (i < text.len) : (i += 1) {
        const c = text.charAt(i);
        if (c == '\t' || c == '\n' || c == '\r') continue;
        if (c >= '0' && c <= '9' && port_acc <= 0xFFFF) {
            port_acc = port_acc * 10 + @as(u32, c - '0');
            has_digit = true;
        } else if (has_digit) {
            break;
        } else {
            return ParsePortResult{ valid: false, has_port: false, port: 0 };
        }
    }
    if (port_acc > 0xFFFF) {
        return ParsePortResult{ valid: false, has_port: false, port: 0 };
    }
    const port_u16: u16 = @intCast(port_acc);
    const keep_port = has_digit && !unsafe { whatwg_url__is_default_port(url, port_u16) };
    return ParsePortResult{
        valid: true,
        has_port: keep_port,
        port: if (keep_port) port_u16 else 0,
    };
}

fn needsHost(url: ParsedHandle): bool {
    return !isFile(url) && unsafe { whatwg_url__has_special_scheme(url) };
}

fn hasAcceptableHost(url: ParsedHandle): bool {
    if (!unsafe { whatwg_url__is_valid(url) }) return false;
    let host_s = EncodedSlice.empty();
    unsafe { whatwg_url__host(url, &host_s); }
    if (!unsafe { bun_idna__has_punycode_prefix(&host_s) }) return true;
    if (!unsafe { whatwg_url__has_special_scheme(url) }) return true;
    return unsafe { bun_idna__has_valid_punycode(&host_s) };
}

fn setHostAndPort(url: ParsedHandle, value: EncodedSlice): bool {
    const colon_opt = value.lastIndexOfAscii(':');
    if ((value.len == 0 && needsHost(url))
        || (colon_opt != null && colon_opt.? == 0)
        || unsafe { whatwg_url__has_opaque_path(url) })
    {
        return false;
    }
    const bracket_opt = value.lastIndexOfAscii(']');
    let colon: usize = 0;
    let has_port_colon = false;
    if (c := colon_opt) {
        if (bracket_opt == null || bracket_opt.? < c) {
            colon = c;
            has_port_colon = true;
        }
    }
    if (!has_port_colon) {
        unsafe { whatwg_url__set_host(url, &value); }
        return hasAcceptableHost(url);
    }
    if (bracket_opt == null) {
        const first_colon = value.indexOfAscii(':');
        if (first_colon == null || first_colon.? != colon) {
            return false;
        }
    }
    const after = value.substring(colon + 1);
    let digit_len: usize = 0;
    while (digit_len < after.len && isAsciiDigit(after.charAt(digit_len))) : (digit_len += 1) {}
    const digits = after.trunc(digit_len);
    if (digits.len == 0) {
        const host_only = value.trunc(colon);
        unsafe { whatwg_url__set_host(url, &host_only); }
    } else {
        const parsed_port = parsePort(digits, url);
        if (parsed_port.valid && !parsed_port.has_port) {
            const host_only = value.trunc(colon);
            unsafe { whatwg_url__set_host_and_port(url, &host_only); }
        } else {
            const host_and_port = value.trunc(colon + 1 + digits.len);
            unsafe { whatwg_url__set_host_and_port(url, &host_and_port); }
        }
    }
    return hasAcceptableHost(url);
}

fn putProp(obj: FreshObjectHandle, heap: JsHeap, name: string, val: JsLocal)! {
    if (!unsafe { js_FreshObject__put_latin1(obj, heap, name.ptr, name.len, val) }) {
        return error.JsException;
    }
}

/// `URLContext` of Node's `lib/internal/url.js`: component offsets inside `href`.
pub fn createContext(heap: JsHeap, url: ParsedHandle): JsLocal! {
    let href = EncodedSlice.empty();
    unsafe { wtf_string__impl_to_encoded_slice(whatwg_url__string(url), &href); }

    let proto = EncodedSlice.empty();
    let user = EncodedSlice.empty();
    let pass = EncodedSlice.empty();
    let host_s = EncodedSlice.empty();
    let path = EncodedSlice.empty();
    unsafe {
        whatwg_url__protocol(url, &proto);
        whatwg_url__encoded_username(url, &user);
        whatwg_url__encoded_password(url, &pass);
        whatwg_url__host(url, &host_s);
        whatwg_url__pathname(url, &path);
    }

    const protocol_end = proto.len + 1;
    const after_protocol = href.substring(protocol_end);
    const has_slashes = after_protocol.hasPrefixAscii("//");
    const username_end = protocol_end + (if (has_slashes) @as(usize, 2) else 0) + user.len;
    const host_start = username_end + (if (pass.len > 0) 1 + pass.len else 0);
    const cred_at: usize = if (user.len + pass.len > 0) 1 else 0;
    const host_end = host_start + cred_at + host_s.len;

    let port_length: usize = 0;
    const port_opt = portOf(url);
    if (p := port_opt) {
        let buf: [8]u8 = undefined;
        port_length = 1 + formatU16(p, *buf).len;
    }

    const has_dot_before_path = !has_slashes
        && path.hasPrefixAscii("//")
        && after_protocol.hasPrefixAscii("/.");
    const pathname_start = host_end + port_length + (if (has_dot_before_path) @as(usize, 2) else 0);
    const pathname_end = pathname_start + path.len;
    const hash_start = href.indexOfAscii('#');
    let before_hash_len: usize = href.len;
    if (hs := hash_start) {
        before_hash_len = hs;
    }
    const before_hash = href.trunc(before_hash_len);
    let has_search = false;
    if (ch := before_hash.get(pathname_end)) {
        has_search = ch == '?';
    }

    let scheme_type: usize = 1;
    if (proto.eqAscii("http")) {
        scheme_type = 0;
    } else if (proto.eqAscii(":")) {
        scheme_type = 1;
    } else if (proto.eqAscii("https")) {
        scheme_type = 2;
    } else if (proto.eqAscii("ws")) {
        scheme_type = 3;
    } else if (proto.eqAscii("ftp")) {
        scheme_type = 4;
    } else if (proto.eqAscii("wss")) {
        scheme_type = 5;
    } else if (proto.eqAscii("file")) {
        scheme_type = 6;
    }

    const prototype = unsafe { js_JsHeap__create_url_context_prototype(heap) };
    const ctx_obj = unsafe { js_JsHeap__create_object_with_prototype(heap, prototype) };

    let href_wtf = WTFString.fromImpl(unsafe { whatwg_url__string(url) });
    putProp(ctx_obj, heap, "href", unsafe { js_JsHeap__adopt_string(heap, href_wtf.intoRaw()) })?;
    putProp(ctx_obj, heap, "protocol_end", unsafe { js_JsLocal__number(@floatFromInt(protocol_end)) })?;
    putProp(ctx_obj, heap, "username_end", unsafe { js_JsLocal__number(@floatFromInt(username_end)) })?;
    putProp(ctx_obj, heap, "host_start", unsafe { js_JsLocal__number(@floatFromInt(host_start)) })?;
    putProp(ctx_obj, heap, "host_end", unsafe { js_JsLocal__number(@floatFromInt(host_end)) })?;
    putProp(ctx_obj, heap, "pathname_start", unsafe { js_JsLocal__number(@floatFromInt(pathname_start)) })?;
    const search_num: usize = if (has_search) pathname_end else OMITTED;
    putProp(ctx_obj, heap, "search_start", unsafe { js_JsLocal__number(@floatFromInt(search_num)) })?;
    let hash_num: usize = OMITTED;
    if (hs := hash_start) {
        hash_num = hs;
    }
    putProp(ctx_obj, heap, "hash_start", unsafe { js_JsLocal__number(@floatFromInt(hash_num)) })?;
    let port_num: usize = OMITTED;
    if (p := port_opt) {
        port_num = @as(usize, p);
    }
    putProp(ctx_obj, heap, "port", unsafe { js_JsLocal__number(@floatFromInt(port_num)) })?;
    putProp(ctx_obj, heap, "scheme_type", unsafe { js_JsLocal__number(@floatFromInt(scheme_type)) })?;

    return unsafe { js_FreshObject__as_value(ctx_obj) };
}

pub fn urlContext() {}

fn contextHas(heap: JsHeap, context: JsLocal, part: string): bool {
    const key = unsafe { js_JsHeap__create_atom_latin1(heap, part.ptr, part.len) };
    const obj = unsafe { js_JsLocal__downcast_object(context) };
    if (obj == null) return false;
    const val = unsafe { js_JSObject__get_direct(obj, heap, key) };
    if (val == null) return false;
    let num: f64 = 0.0;
    if (!unsafe { js_JsLocal__get_number(val, &num) }) return false;
    return num != @as(f64, @floatFromInt(OMITTED));
}

pub fn hasPort(heap: JsHeap, receiver: JsLocal): bool {
    return contextHas(heap, receiver, "port");
}

pub fn hasSearch(heap: JsHeap, receiver: JsLocal): bool {
    return contextHas(heap, receiver, "search_start");
}

pub fn hasHash(heap: JsHeap, receiver: JsLocal): bool {
    return contextHas(heap, receiver, "hash_start");
}

fn isAbsolutePath(path: EncodedSlice): bool {
    if (builtin.os.tag != .windows) {
        return path.hasPrefixAscii("/");
    }
    if (c0 := path.get(0)) {
        if (isSlash(c0)) return true;
        if (isAsciiAlpha(c0)) {
            if (c1 := path.get(1)) {
                if (c1 == ':') {
                    if (c2 := path.get(2)) {
                        return isSlash(c2);
                    }
                }
            }
        }
    }
    return false;
}

pub fn pathToFileUrl(heap: JsHeap, path_wtf: WTFStringHandle): This! {
    const path = unsafe { bun_string__from_wtf(path_wtf) };
    let slice = EncodedSlice.empty();
    unsafe { bun_string__to_encoded_slice(path, &slice); }
    let href: BunStringHandle = null;
    if (isAbsolutePath(slice)) {
        href = unsafe { bun_url__file_url_from_string(path) };
    } else {
        const resolved = unsafe { bun_url__resolve_in_working_directory(path) };
        href = unsafe { bun_url__file_url_from_string(resolved) };
        unsafe { bun_string__release(resolved); }
    }
    unsafe { bun_string__release(path); }
    return DOMURL.create(heap, href);
}

pub fn fileUrlToPath(heap: JsHeap, input: URLOrText): Text! {
    let url = ParsedURL{};
    if (input.is_url) {
        const payload = unsafe { js_URL__payload(input.url) };
        unsafe { payload.catchUp(input.url, heap)?; }
        url = unsafe { payload.url.clone() };
    } else {
        const resolved = unsafe { js_JSString__resolve(input.text, heap) };
        if (resolved == null) return error.JsException;
        url = ParsedURL.fromWtf(resolved, null);
    }

    if (!isFile(url.raw)) {
        const msg = "The URL must be of scheme file";
        unsafe { js_JsHeap__throw_url_error(heap, ERR_INVALID_URL_SCHEME, msg.ptr, msg.len); }
        return error.InvalidUrlScheme;
    }

    const host_s = url.hostSlice();
    if (builtin.os.tag != .windows && host_s.len > 0 && !host_s.eqAscii("localhost")) {
        const msg = if (builtin.os.tag == .macos)
            "File URL host must be \"localhost\" or empty on darwin"
        else
            "File URL host must be \"localhost\" or empty on linux";
        unsafe { js_JsHeap__throw_url_error(heap, ERR_INVALID_FILE_URL_HOST, msg.ptr, msg.len); }
        return error.InvalidFileUrlHost;
    }

    if (hasEncodedSeparator(url.raw)) {
        const msg = if (builtin.os.tag == .windows)
            "File URL path must not include encoded \\ or / characters"
        else
            "File URL path must not include encoded / characters";
        unsafe { js_JsHeap__throw_url_error(heap, ERR_INVALID_FILE_URL_PATH, msg.ptr, msg.len); }
        return error.InvalidFileUrlPath;
    }

    const path = unsafe { whatwg_url__file_system_path(url.raw) };
    if (builtin.os.tag == .windows) {
        let path_slice = EncodedSlice.empty();
        unsafe { bun_string__to_encoded_slice(path, &path_slice); }
        if (!isAbsolutePath(path_slice)) {
            unsafe { bun_string__release(path); }
            const msg = "File URL path must be an absolute path";
            unsafe { js_JsHeap__throw_url_error(heap, ERR_INVALID_FILE_URL_PATH, msg.ptr, msg.len); }
            return error.InvalidFileUrlPath;
        }
    }
    const text = unsafe { js_JsHeap__create_string_from_bun(heap, path) };
    if (text == null) return error.OutOfMemory;
    return text;
}
