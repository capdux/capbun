// Source: bun-v1.5.0 src/runtime/webcore/websocket/options.rs | Eco: bun-only

//! The second argument of `new WebSocket()`.

pub type JsScope = *!?;
pub type JsHeap = *!?;
pub type JsGlobalObject = *!?;
pub type JsLocal = *!?;
pub type JSObject = *!?;
pub type Callable = *!?;
pub type DOMURL = *!?;
pub type BunString = *!?;
pub type HeadersInitHandle = *!?;
pub type HeadersHandle = *!?;
pub type HeadersRefHandle = *!?;
pub type SSLConfigHandle = *!?;
pub type ProxyHandle = *!?;
pub type VirtualMachine = *!?;

pub const DEFAULT_EXTENSIONS: string = "permessage-deflate; client_max_window_bits";
pub const DEFAULT_MAX_PAYLOAD_LENGTH: usize = 16 * 1024 * 1024;
pub const TLS_ROLE_CLIENT: u8 = 0;

pub err OptionsError {
    PendingException,
    OutOfMemory,
    InvalidArgType,
    SyntaxError,
}

@c pub struct ConnectedOptions {
    max_payload_length: usize,
    auto_pong: bool,
    ws_mode: bool,
    skip_utf8_validation: bool,
    role: u8,

    static fn defaultOptions(): ConnectedOptions {
        return ConnectedOptions{
            max_payload_length: DEFAULT_MAX_PAYLOAD_LENGTH,
            auto_pong: true,
            ws_mode: false,
            skip_utf8_validation: false,
            role: 0,
        };
    }
}

/// `tls` or `proxy.tls`.
pub struct TlsOptions {
    config: SSLConfigHandle = null,
    has_rejects_unauthorized: bool = false,
    rejects_unauthorized: bool = false,

    static fn defaultOptions(): TlsOptions {
        return TlsOptions{
            config: null,
            has_rejects_unauthorized: false,
            rejects_unauthorized: false,
        };
    }

    fn takeConfig(*_): SSLConfigHandle {
        const c = _.config;
        _.config = null;
        return c;
    }

    ~init() {
        if (_.config != null) {
            unsafe { Bun__SSLConfig__drop(_.config); }
            _.config = null;
        }
    }
}

pub struct ProxyOptions {
    url: BunString = null,
    headers: HeadersInitHandle = null,
    has_tls: bool = false,
    tls: TlsOptions = TlsOptions.defaultOptions(),

    static fn empty(): ProxyOptions {
        return ProxyOptions{
            url: null,
            headers: null,
            has_tls: false,
            tls: TlsOptions.defaultOptions(),
        };
    }

    fn validate(move _, cx: JsScope): ProxyHandle!OptionsError {
        const heap = unsafe { Bun__JsScope__heap(cx) };
        const tls_cfg = if (_.has_tls) _.tls.config else null;
        const has_reject = if (_.has_tls) _.tls.has_rejects_unauthorized else false;
        const reject_unauth = if (_.has_tls) _.tls.rejects_unauthorized else false;
        let proxy = unsafe {
            Bun__WSProxy__new(
                heap,
                _.url,
                _.has_tls,
                tls_cfg,
                has_reject,
                reject_unauth,
            )
        };
        if (proxy == null) {
            return error.SyntaxError;
        }
        // Ownership of tls_cfg transferred into Proxy on success.
        const validated = validateHeaders(cx, _.headers) catch |e| {
            unsafe { Bun__WSProxy__drop(proxy); }
            return e;
        };
        unsafe {
            Bun__WSProxy__setHeaders(proxy, validated);
            // It wins over the credentials in the URL, as in `fetch()`.
            const key = "proxy-authorization";
            if (Bun__Headers__has(validated, key.ptr, key.len)) {
                Bun__WSProxy__clearAuthorization(proxy);
            }
        }
        return proxy;
    }

    ~init() {
        if (_.url != null) {
            unsafe { Bun__BunString__drop(_.url); }
            _.url = null;
        }
        if (_.headers != null) {
            unsafe { Bun__HeadersInit__drop(_.headers); }
            _.headers = null;
        }
    }
}

/// Owned dynamic list of `BunString` protocols with deterministic RAII cleanup.
pub struct ProtocolList {
    ptr: ([*]BunString!)? = null,
    len: usize = 0,
    cap: usize = 0,

    static fn empty(): ProtocolList {
        return ProtocolList{
            ptr: null,
            len: 0,
            cap: 0,
        };
    }

    fn push(*_, cx: JsScope, protocol: BunString): void!OptionsError {
        if (_.len == _.cap) {
            const new_cap: usize = if (_.cap == 0) 4 else _.cap * 2;
            const next = if (p := _.ptr)
                unsafe { Bun__ProtocolList__realloc(p, _.cap, new_cap) }
            else
                unsafe { Bun__ProtocolList__alloc(new_cap) };
            if (next == null) {
                unsafe {
                    Bun__BunString__drop(protocol);
                    Bun__JsGlobal__throwOutOfMemory(Bun__JsScope__global(cx));
                }
                return error.OutOfMemory;
            }
            _.ptr = next;
            _.cap = new_cap;
        }
        if (_.ptr != null) {
            let p = _.ptr.?;
            unsafe { p[_.len] = protocol; }
            _.len += 1;
        }
    }

    ~init() {
        if (p := _.ptr) {
            let i: usize = 0;
            while (i < _.len) : (i += 1) {
                const s = unsafe { p[i] };
                if (s != null) {
                    unsafe { Bun__BunString__drop(s); }
                }
            }
            unsafe { Bun__ProtocolList__free(p, _.cap); }
            _.ptr = null;
            _.len = 0;
            _.cap = 0;
        }
    }
}

pub struct TlsReadResult {
    tls: TlsOptions = TlsOptions.defaultOptions(),
    callback: Callable = null,
}

pub struct Options {
    protocols: ProtocolList = ProtocolList.empty(),
    headers: HeadersInitHandle = null,
    tls: TlsOptions = TlsOptions.defaultOptions(),
    check_server_identity: Callable = null,
    has_proxy: bool = false,
    proxy: ProxyOptions = ProxyOptions.empty(),
    proxy_check_server_identity: Callable = null,
    /// `Sec-WebSocket-Extensions` of the request.
    has_extensions: bool = true,
    extensions: BunString = null,
    connected: ConnectedOptions = ConnectedOptions.defaultOptions(),

    static fn defaultOptions(): Options {
        return Options{
            protocols: ProtocolList.empty(),
            headers: null,
            tls: TlsOptions.defaultOptions(),
            check_server_identity: null,
            has_proxy: false,
            proxy: ProxyOptions.empty(),
            proxy_check_server_identity: null,
            has_extensions: true,
            extensions: unsafe {
                Bun__BunString__static(DEFAULT_EXTENSIONS.ptr, DEFAULT_EXTENSIONS.len)
            },
            connected: ConnectedOptions.defaultOptions(),
        };
    }

    /// `optional (DOMString or sequence<DOMString> or WebSocketOptions)`
    static fn fromArgument(cx: JsScope, value: JsLocal): Options!OptionsError {
        let is_sequence: bool = false;
        if (!unsafe { Bun__JsLocal__isIterable(value, cx, &is_sequence) }) {
            return error.PendingException;
        }
        const object = unsafe { Bun__JsLocal__downcastObject(value) };
        if (object != null && !is_sequence) {
            return Options.fromObject(cx, object);
        }
        if (unsafe { Bun__JsLocal__isUndefined(value) }) {
            return Options.defaultOptions();
        }
        let opts = Options.defaultOptions();
        opts.protocols = readProtocols(cx, value)?;
        return opts;
    }

    static fn fromObject(cx: JsScope, object: JSObject): Options!OptionsError {
        let options = Options.defaultOptions();

        const headers_val = getProp(cx, object, "headers")?;
        if (headers_val != null) {
            const parsed = unsafe { Bun__HeadersInit__fromJs(cx, headers_val) };
            if (parsed == null) {
                return error.PendingException;
            }
            options.headers = parsed;
        }

        let protocols_val = getProp(cx, object, "protocols")?;
        if (protocols_val == null) {
            protocols_val = getProp(cx, object, "protocol")?;
        }
        if (protocols_val != null) {
            options.protocols = readProtocols(cx, protocols_val)?;
        }

        const tls_val = getProp(cx, object, "tls")?;
        if (tls_val != null) {
            const tls_obj = unsafe { Bun__JsLocal__downcastObject(tls_val) };
            if (tls_obj != null) {
                const tls_res = readTls(cx, tls_obj, "tls.checkServerIdentity")?;
                options.tls = move tls_res.tls;
                options.check_server_identity = tls_res.callback;
            }
        }

        // As in the `ws` package, `undefined` turns it off too.
        let has_pmd: bool = false;
        const pmd_name = "perMessageDeflate";
        const pmd_val = unsafe {
            Bun__JSObject__getOption(object, cx, pmd_name.ptr, pmd_name.len, &has_pmd)
        };
        if (!has_pmd) {
            return error.PendingException;
        }
        if (pmd_val != null && !unsafe { Bun__JsLocal__toBoolean(pmd_val) }) {
            if (options.extensions != null) {
                unsafe { Bun__BunString__drop(options.extensions); }
                options.extensions = null;
            }
            options.has_extensions = false;
        }

        const proxy_val = getProp(cx, object, "proxy")?;
        if (proxy_val != null) {
            options.readProxy(cx, proxy_val)?;
        }

        return options;
    }

    /// A string, a `URL` or `{ url, headers, tls }`.
    fn readProxy(*_, cx: JsScope, value: JsLocal): void!OptionsError {
        const heap = unsafe { Bun__JsScope__heap(cx) };
        const global = unsafe { Bun__JsScope__global(cx) };
        let proxy = ProxyOptions.empty();

        if (unsafe { Bun__JsLocal__asString(value) } != null) {
            const s = unsafe { Bun__JsLocal__toBunString(value, global) };
            if (s == null) {
                return error.PendingException;
            }
            proxy.url = s;
        } else {
            const dom_url = unsafe { Bun__JsLocal__asDOMURL(value) };
            if (dom_url != null) {
                let threw: bool = false;
                const href = unsafe { Bun__DOMURL__validHref(dom_url, heap, &threw) };
                if (threw) {
                    return error.PendingException;
                }
                if (href == null) {
                    const msg = "Invalid proxy URL: ";
                    unsafe { Bun__JsHeap__throwSyntaxError(heap, global, msg.ptr, msg.len); }
                    return error.SyntaxError;
                }
                proxy.url = href;
            } else {
                const object = unsafe { Bun__JsLocal__downcastObject(value) };
                if (object != null) {
                    const url_val = getProp(cx, object, "url")?;
                    if (url_val != null) {
                        const usv = unsafe { Bun__JsLocal__toUsvBunString(url_val, cx, global) };
                        if (usv == null) {
                            return error.PendingException;
                        }
                        proxy.url = usv;
                    }
                    const headers_val = getProp(cx, object, "headers")?;
                    if (headers_val != null) {
                        const list = unsafe { Bun__HeadersRef__castAsInit(global, headers_val) };
                        if (list != null) {
                            proxy.headers = unsafe { Bun__HeadersInit__copyOf(list) };
                        } else {
                            const parsed = unsafe { Bun__HeadersInit__fromJs(cx, headers_val) };
                            if (parsed == null) {
                                return error.PendingException;
                            }
                            proxy.headers = parsed;
                        }
                    }
                    const tls_val = getProp(cx, object, "tls")?;
                    if (tls_val != null) {
                        const tls_obj = unsafe { Bun__JsLocal__downcastObject(tls_val) };
                        if (tls_obj != null) {
                            const tls_res = readTls(cx, tls_obj, "proxy.tls.checkServerIdentity")?;
                            proxy.tls = move tls_res.tls;
                            proxy.has_tls = true;
                            _.proxy_check_server_identity = tls_res.callback;
                        } else if (unsafe { Bun__JsLocal__isTrue(tls_val) }) {
                            proxy.tls = TlsOptions.defaultOptions();
                            proxy.has_tls = true;
                        } else if (unsafe { Bun__JsLocal__toBoolean(tls_val) }) {
                            const arg_name = "proxy.tls";
                            const expected = "object";
                            unsafe {
                                Bun__JsScope__throwInvalidArgType(
                                    cx,
                                    arg_name.ptr,
                                    arg_name.len,
                                    expected.ptr,
                                    expected.len,
                                    tls_val,
                                );
                            }
                            return error.InvalidArgType;
                        }
                    }
                }
            }
        }

        if (proxy.url != null && !unsafe { Bun__BunString__isEmpty(proxy.url) }) {
            _.proxy = move proxy;
            _.has_proxy = true;
        }
    }

    ~init() {
        if (_.headers != null) {
            unsafe { Bun__HeadersInit__drop(_.headers); }
            _.headers = null;
        }
        if (_.extensions != null) {
            unsafe { Bun__BunString__drop(_.extensions); }
            _.extensions = null;
        }
    }
}

pub @c {
    fn Bun__JsScope__heap(cx: JsScope): JsHeap;
    fn Bun__JsScope__global(cx: JsScope): JsGlobalObject;
    fn Bun__JsGlobal__throwOutOfMemory(global: JsGlobalObject);
    fn Bun__JsHeap__throwSyntaxError(heap: JsHeap, global: JsGlobalObject, msg_ptr: [*]const u8!, msg_len: usize);
    fn Bun__JsScope__throwInvalidArgType(
        cx: JsScope,
        name_ptr: [*]const u8!,
        name_len: usize,
        expected_ptr: [*]const u8!,
        expected_len: usize,
        actual: JsLocal,
    );

    fn Bun__VirtualMachine__get(): VirtualMachine;

    fn Bun__JSObject__getOption(
        obj: JSObject,
        cx: JsScope,
        name_ptr: [*]const u8!,
        name_len: usize,
        out_ok: *bool!,
    ): JsLocal;

    fn Bun__JsLocal__isUndefinedOrNull(val: JsLocal): bool;
    fn Bun__JsLocal__isUndefined(val: JsLocal): bool;
    fn Bun__JsLocal__isTrue(val: JsLocal): bool;
    fn Bun__JsLocal__toBoolean(val: JsLocal): bool;
    fn Bun__JsLocal__getBoolean(val: JsLocal, out_val: *bool!): bool;
    fn Bun__JsLocal__isIterable(val: JsLocal, cx: JsScope, out_val: *bool!): bool;
    fn Bun__JsLocal__downcastObject(val: JsLocal): JSObject;
    fn Bun__JsLocal__asString(val: JsLocal): JsLocal;
    fn Bun__JsLocal__asCallable(val: JsLocal): Callable;
    fn Bun__JsLocal__asDOMURL(val: JsLocal): DOMURL;
    fn Bun__JsLocal__toBunString(val: JsLocal, global: JsGlobalObject): BunString;
    fn Bun__JsLocal__toUsvBunString(val: JsLocal, cx: JsScope, global: JsGlobalObject): BunString;

    fn Bun__JsLocal__iterNext(
        iter_state: *!?,
        cx: JsScope,
        out_done: *bool!,
        out_item: *JsLocal!,
    ): bool;
    fn Bun__JsLocal__iterBegin(val: JsLocal, cx: JsScope): *!?;
    fn Bun__JsLocal__iterEnd(iter_state: *!?);

    fn Bun__DOMURL__validHref(url: DOMURL, heap: JsHeap, out_threw: *bool!): BunString;

    fn Bun__BunString__static(ptr: [*]const u8!, len: usize): BunString;
    fn Bun__BunString__isEmpty(s: BunString): bool;
    fn Bun__BunString__drop(s: BunString);

    fn Bun__ParsedTls__fromJs(
        vm: VirtualMachine,
        global: JsGlobalObject,
        tls: JSObject,
        role: u8,
        out_ok: *bool!,
    ): SSLConfigHandle;
    fn Bun__SSLConfig__drop(cfg: SSLConfigHandle);

    fn Bun__HeadersInit__fromJs(cx: JsScope, val: JsLocal): HeadersInitHandle;
    fn Bun__HeadersInit__copyOf(list: HeadersRefHandle): HeadersInitHandle;
    fn Bun__HeadersInit__validateAndConvert(
        heap: JsHeap,
        global: JsGlobalObject,
        init: HeadersInitHandle,
    ): HeadersHandle;
    fn Bun__HeadersInit__drop(init: HeadersInitHandle);
    fn Bun__HeadersRef__castAsInit(global: JsGlobalObject, val: JsLocal): HeadersRefHandle;
    fn Bun__Headers__has(headers: HeadersHandle, key_ptr: [*]const u8!, key_len: usize): bool;

    fn Bun__WSProxy__new(
        heap: JsHeap,
        url: BunString,
        has_tls: bool,
        tls_cfg: SSLConfigHandle,
        has_reject: bool,
        reject_unauth: bool,
    ): ProxyHandle;
    fn Bun__WSProxy__setHeaders(proxy: ProxyHandle, headers: HeadersHandle);
    fn Bun__WSProxy__clearAuthorization(proxy: ProxyHandle);
    fn Bun__WSProxy__drop(proxy: ProxyHandle);

    fn Bun__ProtocolList__alloc(cap: usize): ([*]BunString!)?;
    fn Bun__ProtocolList__realloc(ptr: ([*]BunString!)?, old_cap: usize, new_cap: usize): ([*]BunString!)?;
    fn Bun__ProtocolList__free(ptr: ([*]BunString!)?, cap: usize);
}

struct IterGuard {
    state: *!? = null,

    ~init() {
        if (_.state != null) {
            unsafe { Bun__JsLocal__iterEnd(_.state); }
            _.state = null;
        }
    }
}

fn getProp(cx: JsScope, object: JSObject, name: string): JsLocal!OptionsError {
    let ok: bool = false;
    const val = unsafe { Bun__JSObject__getOption(object, cx, name.ptr, name.len, &ok) };
    if (!ok) {
        return error.PendingException;
    }
    if (val == null || unsafe { Bun__JsLocal__isUndefinedOrNull(val) }) {
        const empty: JsLocal = null;
        return empty;
    }
    return val;
}

/// `(DOMString or sequence<DOMString>)`
fn readProtocols(cx: JsScope, value: JsLocal): ProtocolList!OptionsError {
    const global = unsafe { Bun__JsScope__global(cx) };
    let protocols = ProtocolList.empty();

    if (unsafe { Bun__JsLocal__downcastObject(value) } == null) {
        const single = unsafe { Bun__JsLocal__toBunString(value, global) };
        if (single == null) {
            return error.PendingException;
        }
        protocols.push(cx, single)?;
        return protocols;
    }

    let iter = IterGuard{
        state: unsafe { Bun__JsLocal__iterBegin(value, cx) },
    };
    if (iter.state == null) {
        return error.PendingException;
    }

    while (true) {
        let done: bool = false;
        let item: JsLocal = null;
        if (!unsafe { Bun__JsLocal__iterNext(iter.state, cx, &done, &item) }) {
            return error.PendingException;
        }
        if (done) {
            break;
        }
        const protocol = unsafe { Bun__JsLocal__toBunString(item, global) };
        if (protocol == null) {
            return error.PendingException;
        }
        protocols.push(cx, protocol)?;
    }

    return protocols;
}

fn readTls(
    cx: JsScope,
    tls: JSObject,
    name_of_callback: string,
): TlsReadResult!OptionsError {
    let has_reject: bool = false;
    let reject_val: bool = false;
    const reject_prop = getProp(cx, tls, "rejectUnauthorized")?;
    if (reject_prop != null) {
        has_reject = unsafe { Bun__JsLocal__getBoolean(reject_prop, &reject_val) };
    }

    let parsed_ok: bool = false;
    const config = unsafe {
        Bun__ParsedTls__fromJs(
            Bun__VirtualMachine__get(),
            Bun__JsScope__global(cx),
            tls,
            TLS_ROLE_CLIENT,
            &parsed_ok,
        )
    };
    if (!parsed_ok) {
        return error.PendingException;
    }

    let options = TlsOptions{
        config: config,
        has_rejects_unauthorized: has_reject,
        rejects_unauthorized: reject_val,
    };

    let callable: Callable = null;
    const callback_val = getProp(cx, tls, "checkServerIdentity")?;
    if (callback_val != null) {
        callable = unsafe { Bun__JsLocal__asCallable(callback_val) };
        if (callable == null) {
            const expected = "function";
            unsafe {
                Bun__JsScope__throwInvalidArgType(
                    cx,
                    name_of_callback.ptr,
                    name_of_callback.len,
                    expected.ptr,
                    expected.len,
                    callback_val,
                );
            }
            return error.InvalidArgType;
        }
    }

    return TlsReadResult{
        tls: move options,
        callback: callable,
    };
}

pub fn validateHeaders(cx: JsScope, init: HeadersInitHandle): HeadersHandle!OptionsError {
    const heap = unsafe { Bun__JsScope__heap(cx) };
    const global = unsafe { Bun__JsScope__global(cx) };
    const headers = unsafe { Bun__HeadersInit__validateAndConvert(heap, global, init) };
    if (headers == null) {
        return error.PendingException;
    }
    return headers;
}
