// Source: bun-v1.5.0 src/runtime/webcore/fetch/FetchTrace.rs | Eco: bun-only

//! Publishes a `fetch()` to the `undici:*` channels of `node:diagnostics_channel`. See `internal/undici_channels.ts`.

pub type JSGlobalObject = *!?;
pub type JSValue = i64;
pub type RequestTraceHandle = *!?;
pub type StrongHandle = *!?;
pub type WeakHandle = *!?;
pub type AsyncHTTPHandle = *!?;
pub type HopHandle = *!?;
pub type HeadersHandle = *!?;
pub type ResponseHeadHandle = *!?;
pub type BunStringHandle = *!?;
pub type ChunkBoxHandle = *!?;

pub const JSVALUE_EMPTY: JSValue = 0;
pub const JSVALUE_UNDEFINED: JSValue = 0x0a;
pub const JSVALUE_NULL: JSValue = 0x02;
pub const JSVALUE_TRUE: JSValue = 0x07;

pub err TraceError {
    JsException,
    OutOfMemory,
}

/// Keep in sync with internal/undici_channels.ts
pub enum RequestEvent: i32 {
    WantedChunks = 0,
    Create = 1,
    Connecting = 2,
    HeadSent = 3,
    BodyChunkSent = 4,
    BodySent = 5,
    ResponseHead = 6,
    BodyChunkReceived = 7,
    ResponseEnd = 8,
    Error = 9,
    Abort = 10,
}

pub enum Protocol: u8 {
    Http1_1 = 1,
    Http2 = 2,
    Http3 = 3,
}

@c pub struct SocketEndpoint {
    has_value: bool = false,
    is_ipv6: bool = false,
    addr_bytes: [16]u8 = undefined,
    port: u16 = 0,
}

@c pub struct Endpoints {
    local: SocketEndpoint = SocketEndpoint{},
    remote: SocketEndpoint = SocketEndpoint{},
}

pub enum TraceEventKind: u8 {
    Connecting = 0,
    HeadSent = 1,
    BodyChunkSent = 2,
    BodySent = 3,
    DeclaredLengthSent = 4,
    ResponseHead = 5,
    BodyChunkReceived = 6,
    ResponseEnd = 7,
    Redirect = 8,
}

pub struct TraceEvent {
    kind: TraceEventKind = .Connecting,
    head_ptr: ([*]u8!)? = null,
    head_len: usize = 0,
    head_cap: usize = 0,
    protocol: Protocol = .Http1_1,
    has_endpoints: bool = false,
    endpoints: Endpoints = Endpoints{},
    chunk_ptr: ([*]const u8!)? = null,
    chunk_len: usize = 0,
    response_head: ResponseHeadHandle = null,
    chunk_box: ChunkBoxHandle = null,
}

pub struct TakenError {
    value: JSValue = JSVALUE_UNDEFINED,
    is_abort: bool = false,
}

pub @c {
    fn Bun__requestDiagnosticsHook(global: JSGlobalObject): JSValue;
    fn Bun__currentAsyncLocalStores(global: JSGlobalObject): JSValue;
    fn Bun__addToWeakMap(
        global: JSGlobalObject,
        root: JSValue,
        key: JSValue,
        value: JSValue,
    ): JSValue;
    fn Bun__callInAsyncLocalStores(
        global: JSGlobalObject,
        func: JSValue,
        stores: JSValue,
        args_ptr: [*]const JSValue!,
        args_len: usize,
        out_res: *JSValue!,
    ): bool;

    fn Bun__JSValue__isEmpty(v: JSValue): bool;
    fn Bun__JSValue__isObject(v: JSValue): bool;
    fn Bun__JSValue__isArray(v: JSValue): bool;
    fn Bun__JSValue__toInt32(v: JSValue): i32;
    fn Bun__JSValue__fromInt32(n: i32): JSValue;
    fn Bun__JSValue__fromUInt64(n: u64): JSValue;
    fn Bun__JSValue__fromBool(b: bool): JSValue;
    fn Bun__JSValue__callMayHaveBeenDropped(v: JSValue, global: JSGlobalObject): bool;
    fn Bun__JSValue__callForRunningScript(
        func: JSValue,
        global: JSGlobalObject,
        this_val: JSValue,
        args_ptr: [*]const JSValue!,
        args_len: usize,
        out_res: *JSValue!,
    ): bool;
    fn Bun__JSValue__createEmptyArray(
        global: JSGlobalObject,
        len: usize,
        out_arr: *JSValue!,
    ): bool;
    fn Bun__JSValue__putIndex(
        arr: JSValue,
        global: JSGlobalObject,
        index: u32,
        val: JSValue,
    ): bool;
    fn Bun__JSValue__createBufferFromBox(
        global: JSGlobalObject,
        box: ChunkBoxHandle,
        out_val: *JSValue!,
    ): bool;
    fn Bun__JSUint8Array__fromBytes(
        global: JSGlobalObject,
        ptr: [*]const u8!,
        len: usize,
        out_val: *JSValue!,
    ): bool;
    fn Bun__ArrayBuffer__createBuffer(
        global: JSGlobalObject,
        ptr: [*]const u8!,
        len: usize,
        out_val: *JSValue!,
    ): bool;

    fn Bun__StringJsc__ownedLatin1IntoJs(
        global: JSGlobalObject,
        ptr: ([*]u8!)?,
        len: usize,
        cap: usize,
        out_val: *JSValue!,
    ): bool;
    fn Bun__StringJsc__cloneLatin1IntoJs(
        global: JSGlobalObject,
        ptr: [*]const u8!,
        len: usize,
        out_val: *JSValue!,
    ): bool;
    fn Bun__StringJsc__createUtf8ForJs(
        global: JSGlobalObject,
        ptr: [*]const u8!,
        len: usize,
        out_val: *JSValue!,
    ): bool;
    fn Bun__StringJsc__ipToJs(
        global: JSGlobalObject,
        endpoint: *const SocketEndpoint!,
        out_val: *JSValue!,
    ): bool;

    fn Bun__RequestTrace__create(want_sent: bool, want_received: bool): RequestTraceHandle;
    fn Bun__RequestTrace__deref(trace: RequestTraceHandle);

    fn Bun__Strong__create(val: JSValue, global: JSGlobalObject): StrongHandle;
    fn Bun__Strong__get(s: StrongHandle): JSValue;
    fn Bun__Strong__set(s: *StrongHandle!, global: JSGlobalObject, val: JSValue);
    fn Bun__Strong__take(s: *StrongHandle!): JSValue;
    fn Bun__Strong__destroy(s: StrongHandle);

    fn Bun__Weak__createPassive(val: JSValue, global: JSGlobalObject): WeakHandle;
    fn Bun__Weak__get(w: WeakHandle): JSValue;
    fn Bun__Weak__destroy(w: WeakHandle);

    fn Bun__AsyncHTTP__firstHop(req: AsyncHTTPHandle): HopHandle;
    fn Bun__Hop__destroy(hop: HopHandle);
    fn Bun__Hop__method(hop: HopHandle, out_len: *usize!): ([*]const u8!)?;
    fn Bun__Hop__origin(hop: HopHandle, out_len: *usize!): ([*]const u8!)?;
    fn Bun__Hop__path(hop: HopHandle, out_len: *usize!): ([*]const u8!)?;
    fn Bun__Hop__headers(hop: HopHandle): HeadersHandle;
    fn Bun__Hop__hasBody(hop: HopHandle): bool;
    fn Bun__Hop__contentLength(hop: HopHandle, out_has: *bool!): u64;

    fn Bun__ResponseHead__statusCode(resp: ResponseHeadHandle): u16;
    fn Bun__ResponseHead__statusText(resp: ResponseHeadHandle, out_len: *usize!): ([*]const u8!)?;
    fn Bun__ResponseHead__headers(resp: ResponseHeadHandle): HeadersHandle;

    fn Bun__Headers__len(headers: HeadersHandle): usize;
    fn Bun__Headers__entryAt(
        headers: HeadersHandle,
        index: usize,
        out_name_ptr: *([*]const u8!)?!,
        out_name_len: *usize!,
        out_val_ptr: *([*]const u8!)?!,
        out_val_len: *usize!,
    );
    fn Bun__Headers__createWithCapacity(cap: usize): HeadersHandle;
    fn Bun__Headers__append(
        headers: HeadersHandle,
        name_ptr: [*]const u8!,
        name_len: usize,
        val_ptr: [*]const u8!,
        val_len: usize,
    );
    fn Bun__Headers__destroy(headers: HeadersHandle);

    fn Bun__FetchTrace__arrayIterInit(
        arr: JSValue,
        global: JSGlobalObject,
        out_iter: *(*!?)!,
        out_len: *u32!,
    ): bool;
    fn Bun__FetchTrace__arrayIterNext(
        iter: *!?,
        out_has: *bool!,
        out_item: *JSValue!,
    ): bool;
    fn Bun__FetchTrace__arrayIterDestroy(iter: *!?);

    fn Bun__FetchTrace__toNarrowBytes(
        val: JSValue,
        global: JSGlobalObject,
        out_ptr: *([*]u8!)?!,
        out_len: *usize!,
        out_cap: *usize!,
    ): bool;
    fn Bun__FetchTrace__freeBytes(ptr: ([*]u8!)?, cap: usize);
}

pub struct RequestTraceRef {
    raw: RequestTraceHandle = null,

    ~init() {
        if (_.raw != null) {
            unsafe {
                Bun__RequestTrace__deref(_.raw);
            }
            _.raw = null;
        }
    }
}

pub struct StrongRef {
    raw: StrongHandle = null,

    fn get(): JSValue {
        if (_.raw == null) {
            return JSVALUE_EMPTY;
        }
        return unsafe { Bun__Strong__get(_.raw) };
    }

    fn set(*_, global: JSGlobalObject, val: JSValue) {
        unsafe {
            Bun__Strong__set(&_.raw, global, val);
        }
    }

    fn take(*_): JSValue {
        if (_.raw == null) {
            return JSVALUE_EMPTY;
        }
        return unsafe { Bun__Strong__take(&_.raw) };
    }

    ~init() {
        if (_.raw != null) {
            unsafe {
                Bun__Strong__destroy(_.raw);
            }
            _.raw = null;
        }
    }
}

pub struct WeakRef {
    raw: WeakHandle = null,

    fn get(): JSValue {
        if (_.raw == null) {
            return JSVALUE_EMPTY;
        }
        return unsafe { Bun__Weak__get(_.raw) };
    }

    ~init() {
        if (_.raw != null) {
            unsafe {
                Bun__Weak__destroy(_.raw);
            }
            _.raw = null;
        }
    }
}

pub struct HeadersGuard {
    raw: HeadersHandle = null,

    ~init() {
        if (_.raw != null) {
            unsafe {
                Bun__Headers__destroy(_.raw);
            }
            _.raw = null;
        }
    }
}

struct HopGuard {
    raw: HopHandle = null,

    ~init() {
        if (_.raw != null) {
            unsafe {
                Bun__Hop__destroy(_.raw);
            }
            _.raw = null;
        }
    }
}

struct ArrayIterGuard {
    raw: *!? = null,
    len: u32 = 0,

    ~init() {
        if (_.raw != null) {
            unsafe {
                Bun__FetchTrace__arrayIterDestroy(_.raw);
            }
            _.raw = null;
        }
    }
}

struct NarrowBytesGuard {
    ptr: ([*]u8!)? = null,
    len: usize = 0,
    cap: usize = 0,

    fn asSlice(): string {
        if (_.ptr == null || _.len == 0) {
            return "";
        }
        return unsafe { _.ptr.?[0.._.len] };
    }

    ~init() {
        if (_.ptr != null && _.cap > 0) {
            unsafe {
                Bun__FetchTrace__freeBytes(_.ptr, _.cap);
            }
        }
        _.ptr = null;
        _.len = 0;
        _.cap = 0;
    }
}

struct TracedFailure {
    has_failure: bool = false,
    err_ref: StrongRef = StrongRef{},
    is_abort: bool = false,

    ~init() {}
}

/// What a `FetchTrace` is made from, while the channels have subscribers.
pub fn hook(global: JSGlobalObject): JSValue? {
    const h = unsafe { Bun__requestDiagnosticsHook(global) };
    if (unsafe { Bun__JSValue__isEmpty(h) }) {
        return null;
    }
    return h;
}

pub struct FetchTrace {
    events: RequestTraceRef = RequestTraceRef{},
    publish: StrongRef = StrongRef{},
    /// Of `AsyncLocalStorage`, as `fetch()` returned.
    stores: WeakRef = WeakRef{},
    /// `stores`, or a `WeakMap` whose keys keep them alive.
    root_of_stores: StrongRef = StrongRef{},
    failure: TracedFailure = TracedFailure{},

    /// Runs no subscriber.
    static fn create(global: JSGlobalObject, hook_fn: JSValue): FetchTrace!TraceError {
        let empty_args: [0]JSValue = undefined;
        let publish_val: JSValue = JSVALUE_UNDEFINED;
        if (!unsafe {
            Bun__JSValue__callForRunningScript(
                hook_fn,
                global,
                JSVALUE_UNDEFINED,
                empty_args[0..0].ptr,
                0,
                &publish_val,
            )
        }) {
            return error.JsException;
        }
        const wanted_args: [1]JSValue = [ftEventNumber(.WantedChunks)];
        let wanted_val: JSValue = JSVALUE_UNDEFINED;
        if (!unsafe {
            Bun__JSValue__callForRunningScript(
                publish_val,
                global,
                JSVALUE_UNDEFINED,
                wanted_args[0..1].ptr,
                1,
                &wanted_val,
            )
        }) {
            return error.JsException;
        }
        const wanted = unsafe { Bun__JSValue__toInt32(wanted_val) };
        const trace_handle = unsafe {
            Bun__RequestTrace__create((wanted & 1) != 0, (wanted & 2) != 0)
        };
        const strong_publish = unsafe { Bun__Strong__create(publish_val, global) };
        return FetchTrace{
            events: RequestTraceRef{ raw: trace_handle },
            publish: StrongRef{ raw: strong_publish },
            stores: WeakRef{},
            root_of_stores: StrongRef{},
            failure: TracedFailure{},
        };
    }

    fn publisher(): Publisher {
        const stores_val = _.stores.get();
        const effective_stores = if (unsafe { Bun__JSValue__isEmpty(stores_val) })
            JSVALUE_UNDEFINED
        else
            stores_val;
        return Publisher{
            publish: _.publish.get(),
            stores: effective_stores,
        };
    }

    fn captureStores(*_, global: JSGlobalObject) {
        const stores = unsafe { Bun__currentAsyncLocalStores(global) };
        if (unsafe { Bun__JSValue__isObject(stores) }) {
            _.stores = WeakRef{ raw: unsafe { Bun__Weak__createPassive(stores, global) } };
            _.rootStores(global);
        }
    }

    fn rootStores(*_, global: JSGlobalObject) {
        const stores = _.stores.get();
        if (!unsafe { Bun__JSValue__isEmpty(stores) }) {
            _.root_of_stores.set(global, stores);
        }
    }

    /// For a `reader` whose collection ends the request: the stores may lead to it.
    fn tieStoresTo(*_, global: JSGlobalObject, reader: JSValue) {
        const stores = _.stores.get();
        const root = _.root_of_stores.get();
        if (!unsafe { Bun__JSValue__isEmpty(stores) } && !unsafe { Bun__JSValue__isEmpty(root) }) {
            const map = unsafe { Bun__addToWeakMap(global, root, reader, stores) };
            _.root_of_stores.set(global, map);
        }
    }

    /// The first one counts.
    fn rememberError(*_, global: JSGlobalObject, err_val: JSValue, is_abort: bool) {
        if (!_.failure.has_failure) {
            _.failure.has_failure = true;
            _.failure.err_ref.set(global, err_val);
            _.failure.is_abort = is_abort;
        }
    }

    fn hasFailed(): bool {
        return _.failure.has_failure;
    }

    fn takeError(*_): TakenError? {
        if (!_.failure.has_failure) {
            return null;
        }
        const val = _.failure.err_ref.take();
        if (unsafe { Bun__JSValue__isEmpty(val) }) {
            return null;
        }
        return TakenError{
            value: val,
            is_abort: _.failure.is_abort,
        };
    }

    ~init() {}
}

/// A copy, because a subscriber can reach the tasklet that owns the `FetchTrace`.
pub struct Publisher {
    publish: JSValue = JSVALUE_UNDEFINED,
    stores: JSValue = JSVALUE_UNDEFINED,

    /// In the context of the caller of `fetch()`, which keeps what a subscriber enters.
    fn firstHop(global: JSGlobalObject, request: AsyncHTTPHandle): HeadersGuard?!TraceError {
        const hop = HopGuard{ raw: unsafe { Bun__AsyncHTTP__firstHop(request) } };
        const arguments = ftArgumentsOfHop(global, hop.raw)?;
        let fields: JSValue = JSVALUE_UNDEFINED;
        if (!unsafe {
            Bun__JSValue__callForRunningScript(
                _.publish,
                global,
                JSVALUE_UNDEFINED,
                arguments[0..7].ptr,
                7,
                &fields,
            )
        }) {
            return error.JsException;
        }
        return ftHeadersFromJs(global, fields);
    }

    fn nextHop(global: JSGlobalObject, hop: HopHandle): HeadersGuard?!TraceError {
        const arguments = ftArgumentsOfHop(global, hop)?;
        const fields = _.call(global, arguments[0..7])?;
        return ftHeadersFromJs(global, fields);
    }

    fn emitError(global: JSGlobalObject, err_val: JSValue, is_abort: bool)!TraceError {
        const arguments: [3]JSValue = [
            ftEventNumber(.Error),
            err_val,
            unsafe { Bun__JSValue__fromBool(is_abort) },
        ];
        * = _.call(global, arguments[0..3])?;
    }

    /// Runs no subscriber. They hear of it in a microtask.
    fn abort(global: JSGlobalObject, reason: JSValue)!TraceError {
        const arguments: [2]JSValue = [ftEventNumber(.Abort), reason];
        * = _.call(global, arguments[0..2])?;
    }

    fn event(global: JSGlobalObject, ev: TraceEvent)!TraceError {
        switch (ev.kind) {
            .Connecting => {
                const args: [1]JSValue = [ftEventNumber(.Connecting)];
                * = _.call(global, args[0..1])?;
            },
            .HeadSent => {
                const version: i32 = switch (ev.protocol) {
                    .Http1_1 => 1,
                    .Http2 => 2,
                    .Http3 => 3,
                };
                let head_js: JSValue = JSVALUE_UNDEFINED;
                if (!unsafe {
                    Bun__StringJsc__ownedLatin1IntoJs(
                        global,
                        ev.head_ptr,
                        ev.head_len,
                        ev.head_cap,
                        &head_js,
                    )
                }) {
                    return error.JsException;
                }
                const local_ep = if (ev.has_endpoints) ev.endpoints.local else SocketEndpoint{};
                const remote_ep = if (ev.has_endpoints) ev.endpoints.remote else SocketEndpoint{};
                const args: [7]JSValue = [
                    ftEventNumber(.HeadSent),
                    head_js,
                    unsafe { Bun__JSValue__fromInt32(version) },
                    ftIpToJs(global, &remote_ep)?,
                    ftPortToJs(&remote_ep),
                    ftIpToJs(global, &local_ep)?,
                    ftPortToJs(&local_ep),
                ];
                * = _.call(global, args[0..7])?;
            },
            .BodyChunkSent => {
                let chunk_js: JSValue = JSVALUE_UNDEFINED;
                const chunk_ptr: [*]const u8! = if (ev.chunk_ptr != null) ev.chunk_ptr.? else "".ptr;
                if (!unsafe {
                    Bun__JSUint8Array__fromBytes(global, chunk_ptr, ev.chunk_len, &chunk_js)
                }) {
                    return error.JsException;
                }
                const args: [2]JSValue = [ftEventNumber(.BodyChunkSent), chunk_js];
                * = _.call(global, args[0..2])?;
            },
            .BodySent => {
                const args: [1]JSValue = [ftEventNumber(.BodySent)];
                * = _.call(global, args[0..1])?;
            },
            .DeclaredLengthSent => {
                const args: [2]JSValue = [ftEventNumber(.BodySent), JSVALUE_TRUE];
                * = _.call(global, args[0..2])?;
            },
            .ResponseHead => {
                const status_code = unsafe { Bun__ResponseHead__statusCode(ev.response_head) };
                let text_len: usize = 0;
                const text_ptr = unsafe {
                    Bun__ResponseHead__statusText(ev.response_head, &text_len)
                };
                let status_text_js: JSValue = JSVALUE_UNDEFINED;
                const safe_ptr: [*]const u8! = if (text_ptr != null) text_ptr.? else "".ptr;
                if (!unsafe {
                    Bun__StringJsc__createUtf8ForJs(global, safe_ptr, text_len, &status_text_js)
                }) {
                    return error.JsException;
                }
                const resp_headers = unsafe { Bun__ResponseHead__headers(ev.response_head) };
                const headers_js = ftHeadersToJs(global, resp_headers, true)?;
                const args: [4]JSValue = [
                    ftEventNumber(.ResponseHead),
                    unsafe { Bun__JSValue__fromUInt64(u64(status_code)) },
                    status_text_js,
                    headers_js,
                ];
                * = _.call(global, args[0..4])?;
            },
            .BodyChunkReceived => {
                let chunk_js: JSValue = JSVALUE_UNDEFINED;
                if (!unsafe {
                    Bun__JSValue__createBufferFromBox(global, ev.chunk_box, &chunk_js)
                }) {
                    return error.JsException;
                }
                const args: [2]JSValue = [ftEventNumber(.BodyChunkReceived), chunk_js];
                * = _.call(global, args[0..2])?;
            },
            .ResponseEnd => {
                const args: [1]JSValue = [ftEventNumber(.ResponseEnd)];
                * = _.call(global, args[0..1])?;
            },
            .Redirect => unreachable,
        }
    }

    fn call(global: JSGlobalObject, arguments: []const JSValue): JSValue!TraceError {
        if (unsafe { Bun__JSValue__callMayHaveBeenDropped(_.publish, global) }) {
            return JSVALUE_UNDEFINED;
        }
        let result: JSValue = JSVALUE_UNDEFINED;
        if (!unsafe {
            Bun__callInAsyncLocalStores(
                global,
                _.publish,
                _.stores,
                arguments.ptr,
                arguments.len,
                &result,
            )
        }) {
            return error.JsException;
        }
        return result;
    }
}

fn ftEventNumber(ev: RequestEvent): JSValue {
    return unsafe { Bun__JSValue__fromInt32(@intFromEnum(ev)) };
}

fn ftIpToJs(global: JSGlobalObject, ep: *const SocketEndpoint!): JSValue!TraceError {
    if (!unsafe { ep.has_value }) {
        return JSVALUE_UNDEFINED;
    }
    let out: JSValue = JSVALUE_UNDEFINED;
    if (!unsafe { Bun__StringJsc__ipToJs(global, ep, &out) }) {
        return error.JsException;
    }
    return out;
}

fn ftPortToJs(ep: *const SocketEndpoint!): JSValue {
    if (!unsafe { ep.has_value }) {
        return JSVALUE_UNDEFINED;
    }
    return unsafe { Bun__JSValue__fromInt32(i32(ep.port)) };
}

fn ftArgumentsOfHop(global: JSGlobalObject, hop: HopHandle): [7]JSValue!TraceError {
    let method_len: usize = 0;
    const method_ptr = unsafe { Bun__Hop__method(hop, &method_len) };
    let method_js: JSValue = JSVALUE_UNDEFINED;
    const safe_method: [*]const u8! = if (method_ptr != null) method_ptr.? else "".ptr;
    if (!unsafe { Bun__StringJsc__cloneLatin1IntoJs(global, safe_method, method_len, &method_js) }) {
        return error.JsException;
    }

    let origin_len: usize = 0;
    const origin_ptr = unsafe { Bun__Hop__origin(hop, &origin_len) };
    let origin_js: JSValue = JSVALUE_UNDEFINED;
    const safe_origin: [*]const u8! = if (origin_ptr != null) origin_ptr.? else "".ptr;
    if (!unsafe { Bun__StringJsc__createUtf8ForJs(global, safe_origin, origin_len, &origin_js) }) {
        return error.JsException;
    }

    let path_len: usize = 0;
    const path_ptr = unsafe { Bun__Hop__path(hop, &path_len) };
    let path_js: JSValue = JSVALUE_UNDEFINED;
    const safe_path: [*]const u8! = if (path_ptr != null) path_ptr.? else "".ptr;
    if (!unsafe { Bun__StringJsc__createUtf8ForJs(global, safe_path, path_len, &path_js) }) {
        return error.JsException;
    }

    const hop_headers = unsafe { Bun__Hop__headers(hop) };
    const headers_js = ftHeadersToJs(global, hop_headers, false)?;
    const has_body = unsafe { Bun__Hop__hasBody(hop) };
    let has_cl = false;
    const cl = unsafe { Bun__Hop__contentLength(hop, &has_cl) };
    const cl_js = if (has_cl) unsafe { Bun__JSValue__fromUInt64(cl) } else JSVALUE_NULL;

    const result: [7]JSValue = [
        ftEventNumber(.Create),
        method_js,
        origin_js,
        path_js,
        headers_js,
        unsafe { Bun__JSValue__fromBool(has_body) },
        cl_js,
    ];
    return result;
}

fn ftHeadersToJs(
    global: JSGlobalObject,
    headers: HeadersHandle,
    as_buffer: bool,
): JSValue!TraceError {
    const count = unsafe { Bun__Headers__len(headers) };
    let fields: JSValue = JSVALUE_UNDEFINED;
    if (!unsafe { Bun__JSValue__createEmptyArray(global, count * 2, &fields) }) {
        return error.JsException;
    }
    let i: usize = 0;
    while (i < count) : (i += 1) {
        let name_ptr: ([*]const u8!)? = null;
        let name_len: usize = 0;
        let val_ptr: ([*]const u8!)? = null;
        let val_len: usize = 0;
        unsafe {
            Bun__Headers__entryAt(headers, i, &name_ptr, &name_len, &val_ptr, &val_len);
        }
        const safe_name: [*]const u8! = if (name_ptr != null) name_ptr.? else "".ptr;
        const safe_val: [*]const u8! = if (val_ptr != null) val_ptr.? else "".ptr;

        let name_js: JSValue = JSVALUE_UNDEFINED;
        let val_js: JSValue = JSVALUE_UNDEFINED;
        if (as_buffer) {
            if (!unsafe { Bun__ArrayBuffer__createBuffer(global, safe_name, name_len, &name_js) }) {
                return error.JsException;
            }
            if (!unsafe { Bun__ArrayBuffer__createBuffer(global, safe_val, val_len, &val_js) }) {
                return error.JsException;
            }
        } else {
            if (!unsafe { Bun__StringJsc__cloneLatin1IntoJs(global, safe_name, name_len, &name_js) }) {
                return error.JsException;
            }
            if (!unsafe { Bun__StringJsc__cloneLatin1IntoJs(global, safe_val, val_len, &val_js) }) {
                return error.JsException;
            }
        }
        if (!unsafe { Bun__JSValue__putIndex(fields, global, u32(i * 2), name_js) }) {
            return error.JsException;
        }
        if (!unsafe { Bun__JSValue__putIndex(fields, global, u32(i * 2 + 1), val_js) }) {
            return error.JsException;
        }
    }
    return fields;
}

/// `writeFields()` has validated them.
fn ftHeadersFromJs(global: JSGlobalObject, fields: JSValue): HeadersGuard?!TraceError {
    if (!unsafe { Bun__JSValue__isArray(fields) }) {
        return null;
    }
    let iter_raw: *!? = null;
    let iter_len: u32 = 0;
    if (!unsafe { Bun__FetchTrace__arrayIterInit(fields, global, &iter_raw, &iter_len) }) {
        return error.JsException;
    }
    const iter = ArrayIterGuard{ raw: iter_raw, len: iter_len };
    const headers = HeadersGuard{
        raw: unsafe { Bun__Headers__createWithCapacity(usize(iter.len) / 2) },
    };
    while (true) {
        let has_name = false;
        let name_js: JSValue = JSVALUE_UNDEFINED;
        if (!unsafe { Bun__FetchTrace__arrayIterNext(iter.raw, &has_name, &name_js) }) {
            return error.JsException;
        }
        if (!has_name) {
            break;
        }
        let has_val = false;
        let val_js: JSValue = JSVALUE_UNDEFINED;
        if (!unsafe { Bun__FetchTrace__arrayIterNext(iter.raw, &has_val, &val_js) }) {
            return error.JsException;
        }
        if (!has_val) {
            break;
        }
        let n_ptr: ([*]u8!)? = null;
        let n_len: usize = 0;
        let n_cap: usize = 0;
        if (!unsafe { Bun__FetchTrace__toNarrowBytes(name_js, global, &n_ptr, &n_len, &n_cap) }) {
            return error.JsException;
        }
        const name_bytes = NarrowBytesGuard{ ptr: n_ptr, len: n_len, cap: n_cap };

        let v_ptr: ([*]u8!)? = null;
        let v_len: usize = 0;
        let v_cap: usize = 0;
        if (!unsafe { Bun__FetchTrace__toNarrowBytes(val_js, global, &v_ptr, &v_len, &v_cap) }) {
            return error.JsException;
        }
        const val_bytes = NarrowBytesGuard{ ptr: v_ptr, len: v_len, cap: v_cap };

        const ns = name_bytes.asSlice();
        const vs = val_bytes.asSlice();
        unsafe {
            Bun__Headers__append(headers.raw, ns.ptr, ns.len, vs.ptr, vs.len);
        }
    }
    return move headers;
}
