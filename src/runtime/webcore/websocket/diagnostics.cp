// Source: bun-v1.5.0 src/runtime/webcore/websocket/diagnostics.rs | Eco: bun-only

//! What a socket publishes to `node:diagnostics_channel`. See `internal/undici_channels.ts`.

pub type JsScopeHandle = *!?;
pub type JsHeapHandle = *!?;
pub type JSGlobalObjectHandle = *!?;
pub type JSValueHandle = u64;
pub type WeakDomContextHandle = *!?;
pub type UrlHandle = *!?;
pub type RequestHandle = *!?;
pub type HeadersHandle = *!?;
pub type ResponseHandle = *!?;
pub type SocketTcpHandle = *!?;
pub type WebSocketHandle = *!?;
pub type BunStringHandle = *!?;

pub const JS_UNDEFINED: JSValueHandle = 0;
pub const JS_NULL: JSValueHandle = 1;

/// Keep in sync with `internal/undici_channels.ts`.
pub enum SocketEvent: i32 {
    Open = 0,
    Close = 1,
    SocketError = 2,
    TlsError = 3,
    Ping = 4,
    Pong = 5,
}

pub enum RequestEvent: i32 {
    Create = 0,
    Connecting = 1,
    HeadSent = 2,
    BodySent = 3,
    ResponseHead = 4,
    ResponseEnd = 5,
    Error = 6,
}

/// What the socket was doing when it failed.
pub enum Direction: u8 {
    Read = 0,
    Write = 1,
}

pub enum SocketFailureKind: u8 {
    Io = 0,
    Tls = 1,
}

pub enum Opcode: u8 {
    Ping = 0x9,
    Pong = 0xA,
    Other = 0x0,
}

pub enum Flags: u32 {
    IsTraced = 1 << 0,
    DidSendRequest = 1 << 1,
}

pub err DiagnosticsError {
    JsException,
}

@c pub struct RawSlice {
    ptr: ([*]const u8!)?,
    len: usize,
}

@c pub struct RawOwnedBytes {
    ptr: ([*]u8!)?,
    len: usize,
    cap: usize,
}

@c pub struct SocketAddrView {
    present: bool,
    ip_buf: [64]u8,
    ip_len: usize,
    port: u16,
}

@c pub struct JsAddrPair {
    address: JSValueHandle,
    port: JSValueHandle,
}

@c pub struct JsCallResult {
    ok: bool,
    value: JSValueHandle,
}

@c pub struct FailureInfo {
    is_cancellation: bool,
}

pub @c {
    fn Bun__webSocketDiagnosticsHook(global: JSGlobalObjectHandle): JSValueHandle;
    fn Bun__socketReadErrorFromCloseCode(global: JSGlobalObjectHandle, close_code: i32): JSValueHandle;

    fn Bun__WsDiag__freeBytes(ptr: ([*]u8!)?, cap: usize);
    fn Bun__WsDiag__cloneBytes(ptr: ([*]const u8!)?, len: usize): RawOwnedBytes;
    fn Bun__WsDiag__headersDestroy(h: HeadersHandle);
    fn Bun__WsDiag__headersCopyFromResponse(resp: ResponseHandle): HeadersHandle;
    fn Bun__WsDiag__bunStringCloneUtf8(ptr: ([*]const u8!)?, len: usize): BunStringHandle;
    fn Bun__WsDiag__bunStringDestroy(s: BunStringHandle);

    fn Bun__WsDiag__scopeGlobal(cx: JsScopeHandle): JSGlobalObjectHandle;
    fn Bun__WsDiag__scopeHeap(cx: JsScopeHandle): JsHeapHandle;
    fn Bun__WsDiag__scopeDefaultRealm(cx: JsScopeHandle): JsScopeHandle;
    fn Bun__WsDiag__jsInt32(val: i32): JSValueHandle;
    fn Bun__WsDiag__jsBoolean(val: bool): JSValueHandle;
    fn Bun__WsDiag__jsAsCallable(val: JSValueHandle): JSValueHandle;
    fn Bun__WsDiag__jsIsArray(val: JSValueHandle): bool;
    fn Bun__WsDiag__jsArrayLength(val: JSValueHandle): u32;
    fn Bun__WsDiag__createLatin1String(heap: JsHeapHandle, ptr: ([*]const u8!)?, len: usize): JSValueHandle;
    fn Bun__WsDiag__tryCreateLatin1String(heap: JsHeapHandle, ptr: ([*]const u8!)?, len: usize): JsCallResult;
    fn Bun__WsDiag__tryCreateUtf8String(heap: JsHeapHandle, ptr: ([*]const u8!)?, len: usize): JsCallResult;
    fn Bun__WsDiag__tryCreateBunString(heap: JsHeapHandle, s: BunStringHandle): JsCallResult;
    fn Bun__WsDiag__tryCreateBuffer(heap: JsHeapHandle, ptr: ([*]const u8!)?, len: usize): JsCallResult;
    fn Bun__WsDiag__createAbortDomException(heap: JsHeapHandle): JSValueHandle;
    fn Bun__WsDiag__callForRunningScript(callee: JSValueHandle, global: JSGlobalObjectHandle, args_ptr: ([*]const JSValueHandle!)?, args_len: usize): JsCallResult;
    fn Bun__WsDiag__fetchTraceHook(global: JSGlobalObjectHandle): JSValueHandle;
    fn Bun__WsDiag__contextIsStopped(context: WeakDomContextHandle): bool;

    fn Bun__WsDiag__requestEnsureSecWebSocketKey(request: RequestHandle);
    fn Bun__WsDiag__requestBuildFieldsArray(heap: JsHeapHandle, request: RequestHandle): JsCallResult;
    fn Bun__WsDiag__requestBuildOrigin(url: UrlHandle, request: RequestHandle): RawOwnedBytes;
    fn Bun__WsDiag__requestResource(request: RequestHandle): RawSlice;
    fn Bun__WsDiag__requestReplaceHeadersFromJsArray(request: RequestHandle, global: JSGlobalObjectHandle, arr: JSValueHandle): bool;

    fn Bun__WsDiag__responseStatusText(resp: ResponseHandle): RawSlice;
    fn Bun__WsDiag__responseBuildBufferFields(heap: JsHeapHandle, resp: ResponseHandle): JsCallResult;
    fn Bun__WsDiag__headersBuildStringFields(heap: JsHeapHandle, headers: HeadersHandle): JsCallResult;

    fn Bun__WsDiag__socketRemoteEndpoint(socket: SocketTcpHandle): SocketAddrView;
    fn Bun__WsDiag__socketLocalEndpoint(socket: SocketTcpHandle): SocketAddrView;

    fn Bun__WsDiag__wsIsWsModeOrNative(ws: WebSocketHandle): bool;
    fn Bun__WsDiag__wsGlobal(ws: WebSocketHandle): JSGlobalObjectHandle;
    fn Bun__WsDiag__wsCall(ws: WebSocketHandle, this_val: JSValueHandle, cx: JsScopeHandle, callee: JSValueHandle, args_ptr: ([*]const JSValueHandle!)?, args_len: usize): bool;
    fn Bun__WsDiag__wsGetRequestTracer(this_val: JSValueHandle, heap: JsHeapHandle): JSValueHandle;
    fn Bun__WsDiag__wsClearRequestTracer(this_val: JSValueHandle);
    fn Bun__WsDiag__wsHasFlag(ws: WebSocketHandle, flag: u32): bool;
    fn Bun__WsDiag__wsSetFlag(ws: WebSocketHandle, flag: u32, val: bool): bool;
    fn Bun__WsDiag__wsStoreSentRequest(ws: WebSocketHandle, req: *SentRequest!);
    fn Bun__WsDiag__wsTakeSentRequest(ws: WebSocketHandle, out: *SentRequest!): bool;
    fn Bun__WsDiag__wsStoreAcceptedHandshake(ws: WebSocketHandle, hs: *AcceptedHandshake!);
    fn Bun__WsDiag__wsTakeAcceptedHandshake(ws: WebSocketHandle, out: *AcceptedHandshake!): bool;
    fn Bun__WsDiag__wsClientLocalAddress(ws: WebSocketHandle): SocketAddrView;
    fn Bun__WsDiag__wsQueuePublishSentRequest(ws: WebSocketHandle);
    fn Bun__WsDiag__wsQueuePublishSocketFailure(ws: WebSocketHandle, failure: *SocketFailure!);
}

fn ptrOrNull(s: []const u8): ([*]const u8!)? {
    return if (s.len == 0) null else s.ptr;
}

/// Owned heap bytes with deterministic RAII cleanup.
pub struct OwnedBytes {
    raw: RawOwnedBytes = RawOwnedBytes{ ptr: null, len: 0, cap: 0 },

    fn slice(): []const u8 {
        if (_.raw.len == 0) return "";
        if (p := _.raw.ptr) return unsafe { p[0.._.raw.len] };
        return "";
    }

    ~init() {
        if (p := _.raw.ptr) {
            const c = _.raw.cap;
            _.raw.ptr = null;
            _.raw.len = 0;
            _.raw.cap = 0;
            unsafe { Bun__WsDiag__freeBytes(p, c); }
        }
    }
}

/// Captured outgoing HTTP upgrade request head and socket endpoints.
@c pub struct SentRequest {
    head: RawOwnedBytes,
    remote: SocketAddrView,
    local: SocketAddrView,

    ~init() {
        if (p := _.head.ptr) {
            const c = _.head.cap;
            _.head.ptr = null;
            _.head.len = 0;
            _.head.cap = 0;
            unsafe { Bun__WsDiag__freeBytes(p, c); }
        }
    }
}

/// Captured 101 Switching Protocols handshake response.
@c pub struct AcceptedHandshake {
    status_text: RawOwnedBytes,
    headers: HeadersHandle,
    local: SocketAddrView,

    ~init() {
        if (p := _.status_text.ptr) {
            const c = _.status_text.cap;
            _.status_text.ptr = null;
            _.status_text.len = 0;
            _.status_text.cap = 0;
            unsafe { Bun__WsDiag__freeBytes(p, c); }
        }
        if (_.headers != null) {
            const h = _.headers;
            _.headers = null;
            unsafe { Bun__WsDiag__headersDestroy(h); }
        }
    }
}

/// Queued socket I/O or TLS failure payload.
@c pub struct SocketFailure {
    kind: u8,
    close_code: i32,
    direction: u8,
    tls_reason: BunStringHandle,

    ~init() {
        if (_.tls_reason != null) {
            const s = _.tls_reason;
            _.tls_reason = null;
            unsafe { Bun__WsDiag__bunStringDestroy(s); }
        }
    }
}

fn step(event: RequestEvent): JSValueHandle {
    return unsafe { Bun__WsDiag__jsInt32(@intFromEnum(event)) };
}

fn addressToJs(heap: JsHeapHandle, addr: SocketAddrView): JsAddrPair {
    if (!addr.present) {
        return JsAddrPair{ address: JS_UNDEFINED, port: JS_UNDEFINED };
    }
    const ip = unsafe { Bun__WsDiag__createLatin1String(heap, &addr.ip_buf[0], addr.ip_len) };
    const port = unsafe { Bun__WsDiag__jsInt32(i32(addr.port)) };
    return JsAddrPair{ address: ip, port: port };
}

fn callForConstructor(
    cx: JsScopeHandle,
    callee: JSValueHandle,
    args_ptr: ([*]const JSValueHandle!)?,
    args_len: usize,
): JSValueHandle! {
    const global = unsafe { Bun__WsDiag__scopeGlobal(cx) };
    const res = unsafe { Bun__WsDiag__callForRunningScript(callee, global, args_ptr, args_len) };
    if (!res.ok) return error.JsException;
    return res.value;
}

/// `JS_UNDEFINED` if nobody is subscribed to the steps of the opening handshake.
pub fn createRequestTracer(cx: JsScopeHandle, context: WeakDomContextHandle): JSValueHandle! {
    const global = unsafe { Bun__WsDiag__scopeGlobal(cx) };
    const hook = unsafe { Bun__WsDiag__fetchTraceHook(global) };
    if (hook == JS_UNDEFINED || unsafe { Bun__WsDiag__contextIsStopped(context) }) {
        return JS_UNDEFINED;
    }
    const default_realm = unsafe { Bun__WsDiag__scopeDefaultRealm(cx) };
    const created = callForConstructor(default_realm, hook, null, 0)?;
    return unsafe { Bun__WsDiag__jsAsCallable(created) };
}

/// Subscribers can change the headers.
pub fn publishRequest(
    cx: JsScopeHandle,
    tracer: JSValueHandle,
    url: UrlHandle,
    request: RequestHandle,
)! {
    unsafe { Bun__WsDiag__requestEnsureSecWebSocketKey(request); }
    const heap = unsafe { Bun__WsDiag__scopeHeap(cx) };
    const fields_res = unsafe { Bun__WsDiag__requestBuildFieldsArray(heap, request) };
    if (!fields_res.ok) return error.JsException;

    const origin_owned = OwnedBytes{ raw: unsafe { Bun__WsDiag__requestBuildOrigin(url, request) } };
    const origin_slice = origin_owned.slice();
    const origin_js = unsafe {
        Bun__WsDiag__tryCreateLatin1String(heap, ptrOrNull(origin_slice), origin_slice.len)
    };
    if (!origin_js.ok) return error.JsException;

    const res_raw = unsafe { Bun__WsDiag__requestResource(request) };
    const resource_js = unsafe { Bun__WsDiag__tryCreateLatin1String(heap, res_raw.ptr, res_raw.len) };
    if (!resource_js.ok) return error.JsException;

    const get_str = "GET";
    const arguments: [7]JSValueHandle = [
        step(.Create),
        unsafe { Bun__WsDiag__createLatin1String(heap, ptrOrNull(get_str), get_str.len) },
        origin_js.value,
        resource_js.value,
        fields_res.value,
        unsafe { Bun__WsDiag__jsBoolean(false) },
        JS_NULL,
    ];
    const changed = callForConstructor(cx, tracer, &arguments[0], 7)?;
    // `writeFields()` has validated them.
    if (unsafe { Bun__WsDiag__jsIsArray(changed) }) {
        const global = unsafe { Bun__WsDiag__scopeGlobal(cx) };
        if (!unsafe { Bun__WsDiag__requestReplaceHeadersFromJsArray(request, global, changed) }) {
            return error.JsException;
        }
    }
    const conn_args: [1]JSValueHandle = [step(.Connecting)];
    * = callForConstructor(cx, tracer, &conn_args[0], 1)?;
}

/// WebSocket diagnostics publisher bound to a `WebSocketHandle`.
pub struct WebSocketDiagnostics {
    ws: WebSocketHandle = null,

    /// `JS_UNDEFINED` if nobody is subscribed.
    fn hook(): JSValueHandle {
        if (unsafe { Bun__WsDiag__wsIsWsModeOrNative(_.ws) }) {
            return JS_UNDEFINED;
        }
        const global = unsafe { Bun__WsDiag__wsGlobal(_.ws) };
        if (global == null) return JS_UNDEFINED;
        return unsafe { Bun__webSocketDiagnosticsHook(global) };
    }

    fn publish(
        this_val: JSValueHandle,
        cx: JsScopeHandle,
        callee: JSValueHandle,
        args_ptr: ([*]const JSValueHandle!)?,
        args_len: usize,
    )! {
        if (!unsafe { Bun__WsDiag__wsCall(_.ws, this_val, cx, callee, args_ptr, args_len) }) {
            return error.JsException;
        }
    }

    fn hookIn(): JSValueHandle {
        const h = _.hook();
        if (h == JS_UNDEFINED) return JS_UNDEFINED;
        return unsafe { Bun__WsDiag__jsAsCallable(h) };
    }

    fn takeTracer(this_val: JSValueHandle, heap: JsHeapHandle): JSValueHandle {
        const tracer = unsafe { Bun__WsDiag__wsGetRequestTracer(this_val, heap) };
        unsafe {
            Bun__WsDiag__wsClearRequestTracer(this_val);
            * = Bun__WsDiag__wsSetFlag(_.ws, @intFromEnum(Flags.IsTraced), false);
        }
        return tracer;
    }

    /// It runs no script.
    fn willSendRequest(request: []const u8, socket: SocketTcpHandle) {
        if (request.len < 2) return;
        const head_len = request.len - 2;
        // The end of a TLS renegotiation gets here too.
        if (!unsafe { Bun__WsDiag__wsHasFlag(_.ws, @intFromEnum(Flags.IsTraced)) }) return;
        if (unsafe { Bun__WsDiag__wsSetFlag(_.ws, @intFromEnum(Flags.DidSendRequest), true) }) return;

        let sent = SentRequest{
            head: unsafe { Bun__WsDiag__cloneBytes(ptrOrNull(request), head_len) },
            remote: unsafe { Bun__WsDiag__socketRemoteEndpoint(socket) },
            local: unsafe { Bun__WsDiag__socketLocalEndpoint(socket) },
        };
        unsafe { Bun__WsDiag__wsStoreSentRequest(_.ws, &sent); }
        sent.head.ptr = null;
        sent.head.cap = 0;
        unsafe { Bun__WsDiag__wsQueuePublishSentRequest(_.ws); }
    }

    fn publishSentRequest(this_val: JSValueHandle, cx: JsScopeHandle)! {
        const heap = unsafe { Bun__WsDiag__scopeHeap(cx) };
        let req = SentRequest{
            head: RawOwnedBytes{ ptr: null, len: 0, cap: 0 },
            remote: SocketAddrView{ present: false, ip_buf: undefined, ip_len: 0, port: 0 },
            local: SocketAddrView{ present: false, ip_buf: undefined, ip_len: 0, port: 0 },
        };
        if (!unsafe { Bun__WsDiag__wsTakeSentRequest(_.ws, &req) }) return;
        const tracer = unsafe { Bun__WsDiag__wsGetRequestTracer(this_val, heap) };
        if (tracer == JS_UNDEFINED) return;

        const remote_js = addressToJs(heap, req.remote);
        const local_js = addressToJs(heap, req.local);
        const head_str = unsafe { Bun__WsDiag__createLatin1String(heap, req.head.ptr, req.head.len) };
        const arguments: [7]JSValueHandle = [
            step(.HeadSent),
            head_str,
            unsafe { Bun__WsDiag__jsInt32(1) },
            remote_js.address,
            remote_js.port,
            local_js.address,
            local_js.port,
        ];
        _.publish(this_val, cx, tracer, &arguments[0], 7)?;
        const body_args: [1]JSValueHandle = [step(.BodySent)];
        _.publish(this_val, cx, tracer, &body_args[0], 1)?;
    }

    fn publishResponse(
        this_val: JSValueHandle,
        cx: JsScopeHandle,
        status: u16,
        response: ResponseHandle,
    )! {
        const status_raw = unsafe { Bun__WsDiag__responseStatusText(response) };
        if (status == 101 && _.hook() != JS_UNDEFINED) {
            let hs = AcceptedHandshake{
                status_text: unsafe { Bun__WsDiag__cloneBytes(status_raw.ptr, status_raw.len) },
                headers: unsafe { Bun__WsDiag__headersCopyFromResponse(response) },
                local: SocketAddrView{ present: false, ip_buf: undefined, ip_len: 0, port: 0 },
            };
            unsafe { Bun__WsDiag__wsStoreAcceptedHandshake(_.ws, &hs); }
            hs.status_text.ptr = null;
            hs.status_text.cap = 0;
            hs.headers = null;
        }
        // The response can arrive in the read that ends the TLS handshake.
        _.publishSentRequest(this_val, cx)?;
        const heap = unsafe { Bun__WsDiag__scopeHeap(cx) };
        const tracer = _.takeTracer(this_val, heap);
        if (tracer == JS_UNDEFINED) return;

        const status_text_res = unsafe { Bun__WsDiag__tryCreateUtf8String(heap, status_raw.ptr, status_raw.len) };
        if (!status_text_res.ok) return;
        const fields_res = unsafe { Bun__WsDiag__responseBuildBufferFields(heap, response) };
        if (!fields_res.ok) return;

        const arguments: [4]JSValueHandle = [
            step(.ResponseHead),
            unsafe { Bun__WsDiag__jsInt32(i32(status)) },
            status_text_res.value,
            fields_res.value,
        ];
        _.publish(this_val, cx, tracer, &arguments[0], 4)?;
        const end_args: [1]JSValueHandle = [step(.ResponseEnd)];
        _.publish(this_val, cx, tracer, &end_args[0], 1)?;
    }

    fn publishRequestError(
        this_val: JSValueHandle,
        cx: JsScopeHandle,
        failure: FailureInfo,
        err_val: JSValueHandle,
    )! {
        const heap = unsafe { Bun__WsDiag__scopeHeap(cx) };
        const tracer = _.takeTracer(this_val, heap);
        if (tracer == JS_UNDEFINED) return;
        const final_err = if (failure.is_cancellation)
            unsafe { Bun__WsDiag__createAbortDomException(heap) }
        else
            err_val;
        const arguments: [3]JSValueHandle = [
            step(.Error),
            final_err,
            unsafe { Bun__WsDiag__jsBoolean(failure.is_cancellation) },
        ];
        _.publish(this_val, cx, tracer, &arguments[0], 3)?;
    }

    /// Before a listener can close the socket.
    fn takeAcceptedHandshake(): AcceptedHandshake? {
        let hs = AcceptedHandshake{
            status_text: RawOwnedBytes{ ptr: null, len: 0, cap: 0 },
            headers: null,
            local: SocketAddrView{ present: false, ip_buf: undefined, ip_len: 0, port: 0 },
        };
        if (!unsafe { Bun__WsDiag__wsTakeAcceptedHandshake(_.ws, &hs) }) {
            return null;
        }
        hs.local = unsafe { Bun__WsDiag__wsClientLocalAddress(_.ws) };
        return hs;
    }

    fn publishOpen(
        this_val: JSValueHandle,
        cx: JsScopeHandle,
        handshake: *const AcceptedHandshake!,
    )! {
        const diag_hook = _.hookIn();
        if (diag_hook == JS_UNDEFINED) return;
        const heap = unsafe { Bun__WsDiag__scopeHeap(cx) };
        const st_res = unsafe {
            Bun__WsDiag__tryCreateUtf8String(heap, handshake.status_text.ptr, handshake.status_text.len)
        };
        if (!st_res.ok) return;
        const fields_res = unsafe { Bun__WsDiag__headersBuildStringFields(heap, handshake.headers) };
        if (!fields_res.ok) return;

        const addr_js = addressToJs(heap, unsafe { handshake.local });
        const arguments: [7]JSValueHandle = [
            unsafe { Bun__WsDiag__jsInt32(@intFromEnum(SocketEvent.Open)) },
            this_val,
            unsafe { Bun__WsDiag__jsInt32(101) },
            st_res.value,
            fields_res.value,
            addr_js.address,
            addr_js.port,
        ];
        _.publish(this_val, cx, diag_hook, &arguments[0], 7)?;
    }

    fn publishClose(
        this_val: JSValueHandle,
        cx: JsScopeHandle,
        code: u16,
        reason: JSValueHandle,
    )! {
        const diag_hook = _.hookIn();
        if (diag_hook == JS_UNDEFINED) return;
        const arguments: [4]JSValueHandle = [
            unsafe { Bun__WsDiag__jsInt32(@intFromEnum(SocketEvent.Close)) },
            this_val,
            unsafe { Bun__WsDiag__jsInt32(i32(code)) },
            reason,
        ];
        _.publish(this_val, cx, diag_hook, &arguments[0], 4)?;
    }

    fn publishPingOrPong(
        this_val: JSValueHandle,
        cx: JsScopeHandle,
        opcode: Opcode,
        payload: []const u8,
    )! {
        const diag_hook = _.hookIn();
        if (diag_hook == JS_UNDEFINED) return;
        const heap = unsafe { Bun__WsDiag__scopeHeap(cx) };
        const buf_res = unsafe { Bun__WsDiag__tryCreateBuffer(heap, ptrOrNull(payload), payload.len) };
        if (!buf_res.ok) return;
        const ev = if (opcode == .Ping) SocketEvent.Ping else SocketEvent.Pong;
        const arguments: [3]JSValueHandle = [
            unsafe { Bun__WsDiag__jsInt32(@intFromEnum(ev)) },
            this_val,
            buf_res.value,
        ];
        _.publish(this_val, cx, diag_hook, &arguments[0], 3)?;
    }

    /// It runs no script.
    fn didCloseWithError(close_code: i32, direction: Direction) {
        if (_.hook() != JS_UNDEFINED) {
            let failure = SocketFailure{
                kind: @intFromEnum(SocketFailureKind.Io),
                close_code: close_code,
                direction: @intFromEnum(direction),
                tls_reason: null,
            };
            unsafe { Bun__WsDiag__wsQueuePublishSocketFailure(_.ws, &failure); }
        }
    }

    /// It runs no script.
    fn didFailTls(reason: []const u8) {
        if (_.hook() != JS_UNDEFINED) {
            let failure = SocketFailure{
                kind: @intFromEnum(SocketFailureKind.Tls),
                close_code: 0,
                direction: 0,
                tls_reason: unsafe { Bun__WsDiag__bunStringCloneUtf8(ptrOrNull(reason), reason.len) },
            };
            unsafe { Bun__WsDiag__wsQueuePublishSocketFailure(_.ws, &failure); }
            failure.tls_reason = null;
        }
    }

    fn publishSocketFailure(
        this_val: JSValueHandle,
        cx: JsScopeHandle,
        move failure: SocketFailure,
    )! {
        const diag_hook = _.hookIn();
        if (diag_hook == JS_UNDEFINED) return;
        const heap = unsafe { Bun__WsDiag__scopeHeap(cx) };
        const global = unsafe { Bun__WsDiag__scopeGlobal(cx) };
        if (failure.kind == @intFromEnum(SocketFailureKind.Io)) {
            const err_val = unsafe { Bun__socketReadErrorFromCloseCode(global, failure.close_code) };
            const syscall = if (failure.direction == @intFromEnum(Direction.Write)) "write" else "read";
            const arguments: [4]JSValueHandle = [
                unsafe { Bun__WsDiag__jsInt32(@intFromEnum(SocketEvent.SocketError)) },
                this_val,
                err_val,
                unsafe { Bun__WsDiag__createLatin1String(heap, ptrOrNull(syscall), syscall.len) },
            ];
            _.publish(this_val, cx, diag_hook, &arguments[0], 4)?;
        } else {
            const reason_res = unsafe { Bun__WsDiag__tryCreateBunString(heap, failure.tls_reason) };
            if (!reason_res.ok) return;
            const arguments: [3]JSValueHandle = [
                unsafe { Bun__WsDiag__jsInt32(@intFromEnum(SocketEvent.TlsError)) },
                this_val,
                reason_res.value,
            ];
            _.publish(this_val, cx, diag_hook, &arguments[0], 3)?;
        }
    }
}
