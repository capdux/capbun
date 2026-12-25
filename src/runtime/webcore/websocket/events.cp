// Source: bun-v1.5.0 src/runtime/webcore/websocket/events.rs | Eco: bun-only

//! What the WebSocket connection reports, and how script hears of it.

pub type WebSocketHandle = *!?;
pub type JSGlobalObjectPtr = *!?;
pub type JsScopePtr = *!?;
pub type JsHeapPtr = *!?;
pub type ObjectHandle = *!?;
pub type EventHandle = *!?;
pub type BunStringHandle = *!?;
pub type ClientHandle = *!?;
pub type TunnelHandle = *!?;
pub type ResponseHandle = *!?;
pub type SocketFailureHandle = *!?;
pub type AcceptedHandshakeHandle = *!?;
pub type EventLoopScopeHandle = *!?;
pub type JSValue = i64;

pub const JS_NULL: JSValue = 2;
pub const JS_UNDEFINED: JSValue = 10;
pub const MAX_WINDOW_BITS: u8 = 15;
pub const CLOSE_CODE_NO_STATUS: u16 = 1005;
pub const CLOSE_CODE_ABNORMAL: u16 = 1006;

pub const FLAG_PAUSED: u32 = 1 << 0;
pub const FLAG_UNREFED: u32 = 1 << 1;

pub err StoppedError {
    Stopped,
}

pub enum State: u8 {
    Connecting = 0,
    Open = 1,
    Closing = 2,
    Closed = 3,
}

pub enum BinaryType: u8 {
    NodeBuffer = 0,
    ArrayBuffer = 1,
    Blob = 2,
}

pub enum Route: u8 {
    Direct = 0,
    ProxyPlain = 1,
    ProxyTls = 2,
    Stream = 3,
}

pub enum Opcode: u8 {
    Text = 0x1,
    Binary = 0x2,
    Close = 0x8,
    Ping = 0x9,
    Pong = 0xA,

    fn isControl(): bool {
        return _ == Opcode.Close || _ == Opcode.Ping || _ == Opcode.Pong;
    }
}

pub enum EventName: u8 {
    Open = 0,
    Message = 1,
    Close = 2,
    Error = 3,
    Ping = 4,
    Pong = 5,
    Handshake = 6,
}

pub enum Handler: u8 {
    Open = 0,
    Message = 1,
    Close = 2,
    Error = 3,
    Ping = 4,
    Pong = 5,
    Drain = 6,
    Write = 7,
    End = 8,
    Destroy = 9,
    Handshake = 10,
    Body = 11,
    Conclude = 12,
}

pub enum ErrorCode: u8 {
    FailedToConnect = 0,
    Ended = 1,
    ProtocolError = 2,
    TlsError = 3,
    Other = 4,
}

pub enum StepKind: u8 {
    ConnectFailed = 0,
    DeliverInitialData = 1,
    Open = 2,
    Text = 3,
    Bytes = 4,
    End = 5,
    PublishSentRequest = 6,
    PublishSocketFailure = 7,
}

pub enum BuiltinName: u8 {
    Code = 0,
    Detail = 1,
}

@c pub struct RawSlice {
    ptr: ([*]const u8!)? = null,
    len: usize = 0,
}

@c pub struct RawBytes {
    ptr: ([*]u8!)? = null,
    len: usize = 0,
    cap: usize = 0,
}

@c pub struct DeflateParams {
    server_no_context_takeover: u8 = 0,
    client_no_context_takeover: u8 = 0,
    server_max_window_bits: u8 = MAX_WINDOW_BITS,
    client_max_window_bits: u8 = MAX_WINDOW_BITS,
}

@c pub struct HandshakeVerdict {
    accepted: bool = false,
    has_deflate: bool = false,
    deflate: DeflateParams = DeflateParams{},
}

@c pub struct ErrorCodeInfoRaw {
    message: RawSlice,
    code: RawSlice,
}

@c pub struct JsAllocResult {
    status: u8, // 0 = ok, 1 = caught_alloc_fail, 2 = stopped
    value: JSValue,
}

@c pub struct JsCallResult {
    status: u8, // 0 = none/threw, 1 = some, 2 = stopped
    value: JSValue,
}

pub const ScopeAskCallback = *const fn (ctx: *!?, cx: JsScopePtr, obj: ObjectHandle) callconv(.c) u8;

pub @c {
    fn Bun__WsEvents__allocBytes(cap: usize): ([*]u8!)?;
    fn Bun__WsEvents__reallocBytes(ptr: ([*]u8!)?, old_cap: usize, new_cap: usize): ([*]u8!)?;
    fn Bun__WsEvents__freeBytes(ptr: ([*]u8!)?, cap: usize);

    fn Bun__WsEvents__errorCodeInfo(code: u8, out: *ErrorCodeInfoRaw!);
    fn Bun__WsEvents__stringEmpty(): BunStringHandle;
    fn Bun__WsEvents__stringStatic(ptr: ([*]const u8!)?, len: usize): BunStringHandle;
    fn Bun__WsEvents__stringClone(s: BunStringHandle): BunStringHandle;
    fn Bun__WsEvents__stringIsEmpty(s: BunStringHandle): bool;
    fn Bun__WsEvents__stringDrop(s: BunStringHandle);
    fn Bun__WsEvents__formatFailureMessage(
        ws: WebSocketHandle,
        text_ptr: ([*]const u8!)?, text_len: usize,
        detail: BunStringHandle,
    ): BunStringHandle;

    fn Bun__WsEvents__enterEventLoopScope(): EventLoopScopeHandle;
    fn Bun__WsEvents__exitEventLoopScope(scope: EventLoopScopeHandle);
    fn Bun__WsEvents__checkTermination(global: JSGlobalObjectPtr): bool;

    fn Bun__WsEvents__wsIsContextDestroyed(ws: WebSocketHandle): bool;
    fn Bun__WsEvents__wsIsJsExecutionForbidden(ws: WebSocketHandle): bool;
    fn Bun__WsEvents__wsRetain(ws: WebSocketHandle): WebSocketHandle;
    fn Bun__WsEvents__wsRelease(ws: WebSocketHandle);
    fn Bun__WsEvents__wsIncQueuedTasks(ws: WebSocketHandle);
    fn Bun__WsEvents__wsDecQueuedTasks(ws: WebSocketHandle);
    fn Bun__WsEvents__wsKeepObjectIfNeeded(ws: WebSocketHandle);
    fn Bun__WsEvents__wsEnqueueTask(ws: WebSocketHandle, task_ptr: *!?);
    fn Bun__WsEvents__wsAsk(ws: WebSocketHandle, cb: ScopeAskCallback, ctx: *!?): bool;
    fn Bun__WsEvents__wsState(ws: WebSocketHandle): u8;
    fn Bun__WsEvents__wsSetState(ws: WebSocketHandle, state: u8);
    fn Bun__WsEvents__wsReplaceState(ws: WebSocketHandle, state: u8): u8;
    fn Bun__WsEvents__wsHasFlag(ws: WebSocketHandle, flag: u32): bool;
    fn Bun__WsEvents__wsApplyPause(ws: WebSocketHandle);
    fn Bun__WsEvents__wsSetRef(ws: WebSocketHandle, is_ref: bool);
    fn Bun__WsEvents__wsIsWsMode(ws: WebSocketHandle): bool;
    fn Bun__WsEvents__wsDispatchesFrames(ws: WebSocketHandle): bool;
    fn Bun__WsEvents__wsBinaryType(ws: WebSocketHandle): u8;
    fn Bun__WsEvents__wsRoute(ws: WebSocketHandle): u8;
    fn Bun__WsEvents__wsAddNeverSent(ws: WebSocketHandle, unsent: usize);
    fn Bun__WsEvents__wsClearConnection(ws: WebSocketHandle);
    fn Bun__WsEvents__wsReplaceConnection(ws: WebSocketHandle, client: ClientHandle, is_ssl: bool);
    fn Bun__WsEvents__wsCancelClient(ws: WebSocketHandle);
    fn Bun__WsEvents__wsDeliverInitialData(ws: WebSocketHandle);
    fn Bun__WsEvents__wsClientDeliverInitialData(client: ClientHandle, is_ssl: bool);
    fn Bun__WsEvents__wsClientInitWithTunnel(ws: WebSocketHandle, tunnel: TunnelHandle, buf_ptr: ([*]const u8!)?, buf_len: usize, has_deflate: bool, deflate: DeflateParams): ClientHandle;
    fn Bun__WsEvents__wsTunnelSetConnected(tunnel: TunnelHandle, client: ClientHandle);
    fn Bun__WsEvents__wsHasNativeHandlers(ws: WebSocketHandle): bool;
    fn Bun__WsEvents__wsNativeOnOpen(ws: WebSocketHandle);
    fn Bun__WsEvents__wsNativeOnText(ws: WebSocketHandle, ptr: ([*]const u8!)?, len: usize);
    fn Bun__WsEvents__wsNativeOnClose(ws: WebSocketHandle, code: u16);
    fn Bun__WsEvents__wsNativeReleaseSocket(ws: WebSocketHandle);
    fn Bun__WsEvents__wsTakeAcceptedHandshake(ws: WebSocketHandle): AcceptedHandshakeHandle;
    fn Bun__WsEvents__wsDropAcceptedHandshake(h: AcceptedHandshakeHandle);
    fn Bun__WsEvents__wsDropSocketFailure(f: SocketFailureHandle);

    fn Bun__WsEvents__hasListeners(obj: ObjectHandle, cx: JsScopePtr, name: u8): bool;
    fn Bun__WsEvents__fireEvent(obj: ObjectHandle, cx: JsScopePtr, name: u8): u8;
    fn Bun__WsEvents__fireMessage(obj: ObjectHandle, cx: JsScopePtr, name: u8, data: JSValue): u8;
    fn Bun__WsEvents__fireErrorEvent(obj: ObjectHandle, cx: JsScopePtr, message: JSValue, err_val: JSValue): u8;
    fn Bun__WsEvents__fireCloseEvent(obj: ObjectHandle, cx: JsScopePtr, was_clean: bool, code: u16, reason: JSValue): u8;
    fn Bun__WsEvents__createString(cx: JsScopePtr, s: BunStringHandle, out: *JsAllocResult!);
    fn Bun__WsEvents__createEmptyString(cx: JsScopePtr): JSValue;
    fn Bun__WsEvents__createLatin1String(cx: JsScopePtr, ptr: ([*]const u8!)?, len: usize): JSValue;
    fn Bun__WsEvents__createBuffer(cx: JsScopePtr, ptr: ([*]const u8!)?, len: usize, out: *JsAllocResult!);
    fn Bun__WsEvents__createArrayBuffer(cx: JsScopePtr, ptr: ([*]const u8!)?, len: usize, out: *JsAllocResult!);
    fn Bun__WsEvents__createBlob(cx: JsScopePtr, ptr: ([*]const u8!)?, len: usize, out: *JsAllocResult!);
    fn Bun__WsEvents__createErrorInstance(cx: JsScopePtr, message: BunStringHandle): JSValue;
    fn Bun__WsEvents__defineErrorProp(cx: JsScopePtr, err_val: JSValue, prop: u8, val: JSValue);
    fn Bun__WsEvents__jsBoolean(b: bool): JSValue;
    fn Bun__WsEvents__jsInt32(n: i32): JSValue;

    fn Bun__WsEvents__setJsExtensions(obj: ObjectHandle, cx: JsScopePtr, val: JSValue);
    fn Bun__WsEvents__setJsProtocol(obj: ObjectHandle, cx: JsScopePtr, val: JSValue);
    fn Bun__WsEvents__clearAsyncContext(obj: ObjectHandle);
    fn Bun__WsEvents__callHandler(ws: WebSocketHandle, obj: ObjectHandle, cx: JsScopePtr, handler: u8, args_ptr: ([*]const JSValue!)?, args_len: usize, out: *JsCallResult!);

    fn Bun__WsEvents__responseStatusCode(resp: ResponseHandle): u16;
    fn Bun__WsEvents__responseStatusText(resp: ResponseHandle): RawSlice;
    fn Bun__WsEvents__createRawHeadersArray(cx: JsScopePtr, resp: ResponseHandle, out: *JsAllocResult!);
    fn Bun__WsEvents__createHandshakeResponseObj(cx: JsScopePtr, status: u16, status_msg: JSValue, raw_headers: JSValue, body_ptr: ([*]const u8!)?, body_len: usize, out: *JsAllocResult!);
    fn Bun__WsEvents__parseAcceptedUpgrade(cx: JsScopePtr, answer: JSValue, out_verdict: *HandshakeVerdict!): u8;

    fn Bun__WsEvents__publishOpen(ws: WebSocketHandle, obj: ObjectHandle, cx: JsScopePtr, h: AcceptedHandshakeHandle): u8;
    fn Bun__WsEvents__publishClose(ws: WebSocketHandle, obj: ObjectHandle, cx: JsScopePtr, code: u16, reason: JSValue): u8;
    fn Bun__WsEvents__publishPingOrPong(ws: WebSocketHandle, obj: ObjectHandle, cx: JsScopePtr, opcode: u8, ptr: ([*]const u8!)?, len: usize): u8;
    fn Bun__WsEvents__publishResponse(ws: WebSocketHandle, obj: ObjectHandle, cx: JsScopePtr, status: u16, resp: ResponseHandle): u8;
    fn Bun__WsEvents__publishSentRequest(ws: WebSocketHandle, obj: ObjectHandle, cx: JsScopePtr): u8;
    fn Bun__WsEvents__publishSocketFailure(ws: WebSocketHandle, obj: ObjectHandle, cx: JsScopePtr, failure: SocketFailureHandle): u8;
    fn Bun__WsEvents__publishRequestError(ws: WebSocketHandle, obj: ObjectHandle, cx: JsScopePtr, is_cancel: bool, err_val: JSValue): u8;
}

fn rawToSlice(s: RawSlice): []const u8 {
    if (s.len == 0) return "";
    if (p := s.ptr) return unsafe { p[0..s.len] };
    return "";
}

fn slicePtr(s: []const u8): ([*]const u8!)? {
    if (s.len == 0) return null;
    return s.ptr;
}

/// Owned growable byte buffer with deterministic RAII cleanup.
pub struct ByteBuf {
    ptr: ([*]u8!)? = null,
    len: usize = 0,
    cap: usize = 0,

    static fn copyFrom(bytes: []const u8): ByteBuf? {
        if (bytes.len == 0) return ByteBuf{};
        const ptr = unsafe { Bun__WsEvents__allocBytes(bytes.len) };
        if (p := ptr) {
            unsafe { @memcpy(p[0..bytes.len], bytes); }
            return ByteBuf{ ptr: p, len: bytes.len, cap: bytes.len };
        }
        return null;
    }

    fn slice(): []const u8 {
        if (_.len == 0) return "";
        if (p := _.ptr) return unsafe { p[0.._.len] };
        return "";
    }

    fn reserve(*_, additional: usize): bool {
        const needed = _.len + additional;
        if (needed <= _.cap) return true;
        let new_cap: usize = if (_.cap == 0) 64 else _.cap * 2;
        while (new_cap < needed) {
            new_cap *= 2;
        }
        const next = if (_.ptr == null)
            unsafe { Bun__WsEvents__allocBytes(new_cap) }
        else
            unsafe { Bun__WsEvents__reallocBytes(_.ptr, _.cap, new_cap) };
        if (next == null) return false;
        _.ptr = next;
        _.cap = new_cap;
        return true;
    }

    fn append(*_, bytes: []const u8) {
        if (bytes.len == 0) return;
        if (!_.reserve(bytes.len)) return;
        if (p := _.ptr) {
            unsafe { @memcpy(p[_.len.._.len + bytes.len], bytes); }
            _.len += bytes.len;
        }
    }

    fn appendU8(*_, val: u8) {
        let tmp: [4]u8 = undefined;
        let n = val;
        let pos: usize = 4;
        if (n == 0) {
            _.append("0");
            return;
        }
        while (n > 0) {
            pos -= 1;
            tmp[pos] = (n % 10) + '0';
            n /= 10;
        }
        _.append(tmp[pos..4]);
    }

    ~init() {
        if (_.ptr != null && _.cap > 0) {
            unsafe { Bun__WsEvents__freeBytes(_.ptr, _.cap); }
        }
        _.ptr = null;
        _.len = 0;
        _.cap = 0;
    }
}

/// RAII wrapper for an owned `BunStringHandle`.
pub struct OwnedBunString {
    handle: BunStringHandle = null,

    static fn empty(): OwnedBunString {
        return OwnedBunString{ handle: unsafe { Bun__WsEvents__stringEmpty() } };
    }

    static fn staticStr(s: []const u8): OwnedBunString {
        return OwnedBunString{ handle: unsafe { Bun__WsEvents__stringStatic(slicePtr(s), s.len) } };
    }

    fn isEmpty(): bool {
        if (_.handle == null) return true;
        return unsafe { Bun__WsEvents__stringIsEmpty(_.handle) };
    }

    fn clone(): OwnedBunString {
        if (_.handle == null) return OwnedBunString.empty();
        return OwnedBunString{ handle: unsafe { Bun__WsEvents__stringClone(_.handle) } };
    }

    ~init() {
        if (_.handle != null) {
            unsafe { Bun__WsEvents__stringDrop(_.handle); }
        }
        _.handle = null;
    }
}

/// RAII guard for an event loop scope; `drop(scope)` exits deterministically.
pub struct EventLoopScopeGuard {
    handle: EventLoopScopeHandle = null,

    static fn enter(): EventLoopScopeGuard {
        return EventLoopScopeGuard{ handle: unsafe { Bun__WsEvents__enterEventLoopScope() } };
    }

    ~init() {
        if (_.handle != null) {
            unsafe { Bun__WsEvents__exitEventLoopScope(_.handle); }
        }
        _.handle = null;
    }
}

/// RAII guard for an `AcceptedHandshakeHandle`.
pub struct AcceptedHandshakeGuard {
    handle: AcceptedHandshakeHandle = null,

    ~init() {
        if (_.handle != null) {
            unsafe { Bun__WsEvents__wsDropAcceptedHandshake(_.handle); }
        }
        _.handle = null;
    }
}

pub struct Failure {
    text: string = "",
    /// `error.code`
    code: OwnedBunString = OwnedBunString{},
    detail: OwnedBunString = OwnedBunString{},
    is_cancellation: bool = false,

    static fn initNew(text: string): Failure {
        return Failure{
            text: text,
            code: OwnedBunString.empty(),
            detail: OwnedBunString.empty(),
            is_cancellation: false,
        };
    }

    static fn cancellation(): Failure {
        return Failure{
            text: "WebSocket is closed before the connection is established",
            code: OwnedBunString.empty(),
            detail: OwnedBunString.empty(),
            is_cancellation: true,
        };
    }

    static fn of(reason: ErrorCode, move system_code: OwnedBunString, move detail: OwnedBunString): Failure {
        let info = ErrorCodeInfoRaw{ message: RawSlice{}, code: RawSlice{} };
        unsafe { Bun__WsEvents__errorCodeInfo(@intFromEnum(reason), &info); }
        let chosen_code = if (system_code.isEmpty())
            OwnedBunString.staticStr(rawToSlice(info.code))
        else
            move system_code;
        return Failure{
            text: rawToSlice(info.message),
            code: move chosen_code,
            detail: move detail,
            is_cancellation: false,
        };
    }
}

pub struct Ending {
    code: u16 = 0,
    reason: OwnedBunString = OwnedBunString{},
    was_clean: bool = false,
    has_failure: bool = false,
    failure: Failure = Failure{},
}

/// Counts in `queued_tasks` and keeps the JS wrapper alive while queued.
pub struct Queued {
    ws: WebSocketHandle = null,

    static fn acquire(ws: WebSocketHandle): Queued {
        const retained = unsafe { Bun__WsEvents__wsRetain(ws) };
        unsafe {
            Bun__WsEvents__wsIncQueuedTasks(retained);
            Bun__WsEvents__wsKeepObjectIfNeeded(retained);
        }
        return Queued{ ws: retained };
    }

    ~init() {
        if (_.ws != null) {
            unsafe {
                Bun__WsEvents__wsDecQueuedTasks(_.ws);
                Bun__WsEvents__wsKeepObjectIfNeeded(_.ws);
                Bun__WsEvents__wsRelease(_.ws);
            }
        }
        _.ws = null;
    }
}

pub struct Step {
    kind: StepKind = StepKind.Open,
    text: OwnedBunString = OwnedBunString{},
    binary_type: BinaryType = BinaryType.NodeBuffer,
    bytes: ByteBuf = ByteBuf{},
    ending: Ending = Ending{},
    socket_failure: SocketFailureHandle = null,

    ~init() {
        if (_.socket_failure != null) {
            unsafe { Bun__WsEvents__wsDropSocketFailure(_.socket_failure); }
        }
        _.socket_failure = null;
    }
}

pub struct WebSocketTask {
    socket: Queued = Queued{},
    step: Step = Step{},

    fn run(move _, global: JSGlobalObjectPtr): bool {
        const ws = _.socket.ws;
        if (_.step.kind == StepKind.ConnectFailed) {
            let info = ErrorCodeInfoRaw{ message: RawSlice{}, code: RawSlice{} };
            unsafe { Bun__WsEvents__errorCodeInfo(@intFromEnum(ErrorCode.FailedToConnect), &info); }
            let failure = Failure{
                text: rawToSlice(info.message),
                code: move _.step.text,
                detail: OwnedBunString.empty(),
                is_cancellation: false,
            };
            wsFinish(ws, 0, CLOSE_CODE_ABNORMAL, OwnedBunString.empty(), false, true, move failure);
        } else if (_.step.kind == StepKind.DeliverInitialData) {
            unsafe { Bun__WsEvents__wsDeliverInitialData(ws); }
        } else if (_.step.kind == StepKind.Open) {
            let ctx = OpenTaskCtx{};
            * = unsafe { Bun__WsEvents__wsAsk(ws, openTaskCallback, &ctx as *!?) };
        } else if (_.step.kind == StepKind.Text) {
            let ctx = TextTaskCtx{ text: _.step.text.handle };
            * = unsafe { Bun__WsEvents__wsAsk(ws, textTaskCallback, &ctx as *!?) };
        } else if (_.step.kind == StepKind.Bytes) {
            let ctx = BytesTaskCtx{ kind: _.step.binary_type, bytes: _.step.bytes.slice() };
            * = unsafe { Bun__WsEvents__wsAsk(ws, bytesTaskCallback, &ctx as *!?) };
        } else if (_.step.kind == StepKind.End) {
            wsEnd(ws, move _.step.ending);
        } else if (_.step.kind == StepKind.PublishSentRequest) {
            let ctx = WsOnlyCtx{ ws: ws };
            * = unsafe { Bun__WsEvents__wsAsk(ws, publishSentReqCallback, &ctx as *!?) };
        } else if (_.step.kind == StepKind.PublishSocketFailure) {
            let ctx = PublishFailureCtx{ ws: ws, failure: _.step.socket_failure };
            * = unsafe { Bun__WsEvents__wsAsk(ws, publishSocketFailureCallback, &ctx as *!?) };
        }
        return unsafe { Bun__WsEvents__checkTermination(global) };
    }
}

/// Formats `permessage-deflate` extension header value from negotiated `DeflateParams`.
pub fn extensionsFor(params: DeflateParams): OwnedBunString {
    let out = ByteBuf{};
    out.append("permessage-deflate");
    if (params.server_no_context_takeover != 0) {
        out.append("; server_no_context_takeover");
    }
    if (params.client_no_context_takeover != 0) {
        out.append("; client_no_context_takeover");
    }
    if (params.server_max_window_bits != MAX_WINDOW_BITS) {
        out.append("; server_max_window_bits=");
        out.appendU8(params.server_max_window_bits);
    }
    if (params.client_max_window_bits != MAX_WINDOW_BITS) {
        out.append("; client_max_window_bits=");
        out.appendU8(params.client_max_window_bits);
    }
    return OwnedBunString.staticStr(out.slice());
}

fn fireAllocationFailure(obj: ObjectHandle, cx: JsScopePtr): u8 {
    const msg_str = "Failed to allocate memory for binary data";
    const msg = unsafe { Bun__WsEvents__createLatin1String(cx, msg_str.ptr, msg_str.len) };
    return unsafe { Bun__WsEvents__fireErrorEvent(obj, cx, msg, JS_NULL) };
}

fn fireText(obj: ObjectHandle, cx: JsScopePtr, text: BunStringHandle): u8 {
    let res = JsAllocResult{ status: 0, value: JS_UNDEFINED };
    unsafe { Bun__WsEvents__createString(cx, text, &res); }
    if (res.status == 2) return 1;
    if (res.status == 1) return 0;
    return unsafe { Bun__WsEvents__fireMessage(obj, cx, @intFromEnum(EventName.Message), res.value) };
}

fn fireBytes(obj: ObjectHandle, cx: JsScopePtr, name: EventName, kind: BinaryType, bytes: []const u8): u8 {
    let res = JsAllocResult{ status: 0, value: JS_UNDEFINED };
    if (kind == BinaryType.NodeBuffer) {
        unsafe { Bun__WsEvents__createBuffer(cx, slicePtr(bytes), bytes.len, &res); }
    } else if (kind == BinaryType.ArrayBuffer) {
        unsafe { Bun__WsEvents__createArrayBuffer(cx, slicePtr(bytes), bytes.len, &res); }
    } else {
        unsafe { Bun__WsEvents__createBlob(cx, slicePtr(bytes), bytes.len, &res); }
    }
    if (res.status == 2) return 1;
    if (res.status == 1) return fireAllocationFailure(obj, cx);
    return unsafe { Bun__WsEvents__fireMessage(obj, cx, @intFromEnum(name), res.value) };
}

fn reportFailure(ws: WebSocketHandle, obj: ObjectHandle, cx: JsScopePtr, failure: Failure): u8 {
    const msg_owned = OwnedBunString{
        handle: unsafe {
            Bun__WsEvents__formatFailureMessage(
                ws,
                slicePtr(failure.text), failure.text.len,
                failure.detail.handle,
            )
        },
    };
    const err_val = unsafe { Bun__WsEvents__createErrorInstance(cx, msg_owned.handle) };

    if (!failure.code.isEmpty()) {
        let code_res = JsAllocResult{ status: 0, value: JS_UNDEFINED };
        unsafe { Bun__WsEvents__createString(cx, failure.code.handle, &code_res); }
        if (code_res.status == 2) return 1;
        if (code_res.status == 0) {
            unsafe { Bun__WsEvents__defineErrorProp(cx, err_val, @intFromEnum(BuiltinName.Code), code_res.value); }
        }
    }
    if (!failure.detail.isEmpty()) {
        let detail_res = JsAllocResult{ status: 0, value: JS_UNDEFINED };
        unsafe { Bun__WsEvents__createString(cx, failure.detail.handle, &detail_res); }
        if (detail_res.status == 2) return 1;
        if (detail_res.status == 0) {
            unsafe { Bun__WsEvents__defineErrorProp(cx, err_val, @intFromEnum(BuiltinName.Detail), detail_res.value); }
        }
    }

    if (unsafe { Bun__WsEvents__wsIsWsMode(ws) }) {
        const route: Route = @enumFromInt(unsafe { Bun__WsEvents__wsRoute(ws) });
        const is_proxied = route == Route.ProxyPlain || route == Route.ProxyTls;
        const args: [2]JSValue = [err_val, unsafe { Bun__WsEvents__jsBoolean(is_proxied) }];
        let call_res = JsCallResult{ status: 0, value: JS_UNDEFINED };
        unsafe { Bun__WsEvents__callHandler(ws, obj, cx, @intFromEnum(Handler.Error), &args[0], 2, &call_res); }
        return if (call_res.status == 2) 1 else 0;
    }

    if (unsafe { Bun__WsEvents__publishRequestError(ws, obj, cx, failure.is_cancellation, err_val) } != 0) {
        return 1;
    }
    let msg_res = JsAllocResult{ status: 0, value: JS_UNDEFINED };
    unsafe { Bun__WsEvents__createString(cx, msg_owned.handle, &msg_res); }
    if (msg_res.status == 2) return 1;
    const msg_js = if (msg_res.status == 0) msg_res.value else unsafe { Bun__WsEvents__createEmptyString(cx) };
    return unsafe { Bun__WsEvents__fireErrorEvent(obj, cx, msg_js, err_val) };
}

fn reportEnding(ws: WebSocketHandle, obj: ObjectHandle, cx: JsScopePtr, ending: Ending): u8 {
    if (ending.has_failure) {
        if (reportFailure(ws, obj, cx, ending.failure) != 0) return 1;
    }
    let reason_res = JsAllocResult{ status: 0, value: JS_UNDEFINED };
    unsafe { Bun__WsEvents__createString(cx, ending.reason.handle, &reason_res); }
    if (reason_res.status == 2) return 1;
    const reason_js = if (reason_res.status == 0) reason_res.value else unsafe { Bun__WsEvents__createEmptyString(cx) };

    if (unsafe { Bun__WsEvents__wsIsWsMode(ws) }) {
        const args: [3]JSValue = [
            unsafe { Bun__WsEvents__jsInt32(@as(i32, ending.code)) },
            reason_js,
            unsafe { Bun__WsEvents__jsBoolean(ending.was_clean) },
        ];
        let call_res = JsCallResult{ status: 0, value: JS_UNDEFINED };
        unsafe { Bun__WsEvents__callHandler(ws, obj, cx, @intFromEnum(Handler.Close), &args[0], 3, &call_res); }
        return if (call_res.status == 2) 1 else 0;
    }
    if (unsafe { Bun__WsEvents__fireCloseEvent(obj, cx, ending.was_clean, ending.code, reason_js) } != 0) {
        return 1;
    }
    return unsafe { Bun__WsEvents__publishClose(ws, obj, cx, ending.code, reason_js) };
}

// --- Scope callback trampolines ---

struct OpenTaskCtx {}
@callconv(.c) fn openTaskCallback(ctx_ptr: *!?, cx: JsScopePtr, obj: ObjectHandle): u8 {
    * = ctx_ptr;
    return unsafe { Bun__WsEvents__fireEvent(obj, cx, @intFromEnum(EventName.Open)) };
}

struct TextTaskCtx {
    text: BunStringHandle,
}
@callconv(.c) fn textTaskCallback(ctx_ptr: *!?, cx: JsScopePtr, obj: ObjectHandle): u8 {
    const ctx = unsafe { ctx_ptr.? as *TextTaskCtx! };
    if (unsafe { Bun__WsEvents__hasListeners(obj, cx, @intFromEnum(EventName.Message)) }) {
        return fireText(obj, cx, ctx.text);
    }
    return 0;
}

struct BytesTaskCtx {
    kind: BinaryType,
    bytes: []const u8,
}
@callconv(.c) fn bytesTaskCallback(ctx_ptr: *!?, cx: JsScopePtr, obj: ObjectHandle): u8 {
    const ctx = unsafe { ctx_ptr.? as *BytesTaskCtx! };
    if (unsafe { Bun__WsEvents__hasListeners(obj, cx, @intFromEnum(EventName.Message)) }) {
        return fireBytes(obj, cx, EventName.Message, ctx.kind, ctx.bytes);
    }
    return 0;
}

struct WsOnlyCtx {
    ws: WebSocketHandle,
}
@callconv(.c) fn publishSentReqCallback(ctx_ptr: *!?, cx: JsScopePtr, obj: ObjectHandle): u8 {
    const ctx = unsafe { ctx_ptr.? as *WsOnlyCtx! };
    return unsafe { Bun__WsEvents__publishSentRequest(ctx.ws, obj, cx) };
}

struct PublishFailureCtx {
    ws: WebSocketHandle,
    failure: SocketFailureHandle,
}
@callconv(.c) fn publishSocketFailureCallback(ctx_ptr: *!?, cx: JsScopePtr, obj: ObjectHandle): u8 {
    const ctx = unsafe { ctx_ptr.? as *PublishFailureCtx! };
    return unsafe { Bun__WsEvents__publishSocketFailure(ctx.ws, obj, cx, ctx.failure) };
}

struct TellHandlerCtx {
    ws: WebSocketHandle,
    handler: Handler,
}
@callconv(.c) fn tellHandlerCallback(ctx_ptr: *!?, cx: JsScopePtr, obj: ObjectHandle): u8 {
    const ctx = unsafe { ctx_ptr.? as *TellHandlerCtx! };
    let res = JsCallResult{ status: 0, value: JS_UNDEFINED };
    unsafe { Bun__WsEvents__callHandler(ctx.ws, obj, cx, @intFromEnum(ctx.handler), null, 0, &res); }
    return if (res.status == 2) 1 else 0;
}

struct GiveHandlerCtx {
    ws: WebSocketHandle,
    handler: Handler,
    bytes: []const u8,
    has_is_binary: bool,
    is_binary: bool,
}
@callconv(.c) fn giveHandlerCallback(ctx_ptr: *!?, cx: JsScopePtr, obj: ObjectHandle): u8 {
    const ctx = unsafe { ctx_ptr.? as *GiveHandlerCtx! };
    let buf_res = JsAllocResult{ status: 0, value: JS_UNDEFINED };
    unsafe { Bun__WsEvents__createBuffer(cx, slicePtr(ctx.bytes), ctx.bytes.len, &buf_res); }
    if (buf_res.status == 2) return 1;
    if (buf_res.status == 1) {
        const fail = Failure.initNew("Failed to allocate memory");
        return reportFailure(ctx.ws, obj, cx, fail);
    }
    let call_res = JsCallResult{ status: 0, value: JS_UNDEFINED };
    if (ctx.has_is_binary) {
        const args: [2]JSValue = [buf_res.value, unsafe { Bun__WsEvents__jsBoolean(ctx.is_binary) }];
        unsafe { Bun__WsEvents__callHandler(ctx.ws, obj, cx, @intFromEnum(ctx.handler), &args[0], 2, &call_res); }
    } else {
        const args: [1]JSValue = [buf_res.value];
        unsafe { Bun__WsEvents__callHandler(ctx.ws, obj, cx, @intFromEnum(ctx.handler), &args[0], 1, &call_res); }
    }
    return if (call_res.status == 2) 1 else 0;
}

struct SetExtCtx {
    ext: BunStringHandle,
}
@callconv(.c) fn setExtCallback(ctx_ptr: *!?, cx: JsScopePtr, obj: ObjectHandle): u8 {
    const ctx = unsafe { ctx_ptr.? as *SetExtCtx! };
    let res = JsAllocResult{ status: 0, value: JS_UNDEFINED };
    unsafe { Bun__WsEvents__createString(cx, ctx.ext, &res); }
    if (res.status == 2) return 1;
    if (res.status == 0) {
        unsafe { Bun__WsEvents__setJsExtensions(obj, cx, res.value); }
    }
    return 0;
}

struct SetProtoCtx {
    protocol: []const u8,
}
@callconv(.c) fn setProtoCallback(ctx_ptr: *!?, cx: JsScopePtr, obj: ObjectHandle): u8 {
    const ctx = unsafe { ctx_ptr.? as *SetProtoCtx! };
    const val = unsafe { Bun__WsEvents__createLatin1String(cx, slicePtr(ctx.protocol), ctx.protocol.len) };
    unsafe { Bun__WsEvents__setJsProtocol(obj, cx, val); }
    return 0;
}

struct DidOpenCtx {
    ws: WebSocketHandle,
    handshake: AcceptedHandshakeHandle,
}
@callconv(.c) fn didOpenCallback(ctx_ptr: *!?, cx: JsScopePtr, obj: ObjectHandle): u8 {
    const ctx = unsafe { ctx_ptr.? as *DidOpenCtx! };
    if (unsafe { Bun__WsEvents__wsIsWsMode(ctx.ws) }) {
        let res = JsCallResult{ status: 0, value: JS_UNDEFINED };
        unsafe { Bun__WsEvents__callHandler(ctx.ws, obj, cx, @intFromEnum(Handler.Open), null, 0, &res); }
        if (res.status == 2) return 1;
    } else if (unsafe { Bun__WsEvents__hasListeners(obj, cx, @intFromEnum(EventName.Open)) }) {
        if (unsafe { Bun__WsEvents__fireEvent(obj, cx, @intFromEnum(EventName.Open)) } != 0) return 1;
    } else {
        wsQueueStep(ctx.ws, Step{ kind: StepKind.Open });
    }
    if (ctx.handshake != null) {
        return unsafe { Bun__WsEvents__publishOpen(ctx.ws, obj, cx, ctx.handshake) };
    }
    return 0;
}

struct DidReceiveTextCtx {
    ws: WebSocketHandle,
    text: BunStringHandle,
    queued: bool,
}
@callconv(.c) fn didReceiveTextCallback(ctx_ptr: *!?, cx: JsScopePtr, obj: ObjectHandle): u8 {
    let ctx = unsafe { ctx_ptr.? as *DidReceiveTextCtx! };
    if (unsafe { Bun__WsEvents__hasListeners(obj, cx, @intFromEnum(EventName.Message)) }) {
        return fireText(obj, cx, ctx.text);
    }
    ctx.queued = true;
    return 0;
}

struct DidReceiveFrameCtx {
    ws: WebSocketHandle,
    name: EventName,
    opcode: Opcode,
    payload: []const u8,
}
@callconv(.c) fn didReceiveFrameCallback(ctx_ptr: *!?, cx: JsScopePtr, obj: ObjectHandle): u8 {
    const ctx = unsafe { ctx_ptr.? as *DidReceiveFrameCtx! };
    const kind: BinaryType = @enumFromInt(unsafe { Bun__WsEvents__wsBinaryType(ctx.ws) });
    const is_heard = unsafe { Bun__WsEvents__hasListeners(obj, cx, @intFromEnum(ctx.name)) };
    if (is_heard) {
        if (fireBytes(obj, cx, ctx.name, kind, ctx.payload) != 0) return 1;
    }
    // Control frames are not queued: a peer that sends many would grow the queue without limit.
    if (ctx.opcode.isControl()) {
        return unsafe { Bun__WsEvents__publishPingOrPong(ctx.ws, obj, cx, @intFromEnum(ctx.opcode), slicePtr(ctx.payload), ctx.payload.len) };
    }
    if (!is_heard) {
        if (copy := ByteBuf.copyFrom(ctx.payload)) {
            wsQueueStep(ctx.ws, Step{ kind: StepKind.Bytes, binary_type: kind, bytes: move copy });
        } else {
            return fireAllocationFailure(obj, cx);
        }
    }
    return 0;
}

struct HandshakeRespCtx {
    ws: WebSocketHandle,
    resp: ResponseHandle,
    status: u16,
    is_upgrade: bool,
    body: []const u8,
    verdict: HandshakeVerdict,
}
@callconv(.c) fn handshakeRespCallback(ctx_ptr: *!?, cx: JsScopePtr, obj: ObjectHandle): u8 {
    let ctx = unsafe { ctx_ptr.? as *HandshakeRespCtx! };
    if (unsafe { Bun__WsEvents__publishResponse(ctx.ws, obj, cx, ctx.status, ctx.resp) } != 0) return 1;
    const st: State = @enumFromInt(unsafe { Bun__WsEvents__wsState(ctx.ws) });
    const is_ws = unsafe { Bun__WsEvents__wsIsWsMode(ctx.ws) };
    if (st != State.Connecting || !(is_ws || unsafe { Bun__WsEvents__hasListeners(obj, cx, @intFromEnum(EventName.Handshake)) })) {
        return 0;
    }

    let hdrs_res = JsAllocResult{ status: 0, value: JS_UNDEFINED };
    unsafe { Bun__WsEvents__createRawHeadersArray(cx, ctx.resp, &hdrs_res); }
    if (hdrs_res.status == 2) return 1;
    if (hdrs_res.status == 1) return 0;

    const st_text = rawToSlice(unsafe { Bun__WsEvents__responseStatusText(ctx.resp) });
    const status_msg = unsafe { Bun__WsEvents__createLatin1String(cx, slicePtr(st_text), st_text.len) };

    if (!is_ws) {
        let obj_res = JsAllocResult{ status: 0, value: JS_UNDEFINED };
        unsafe {
            Bun__WsEvents__createHandshakeResponseObj(
                cx, ctx.status, status_msg, hdrs_res.value,
                slicePtr(ctx.body), ctx.body.len, &obj_res,
            );
        }
        if (obj_res.status == 2) return 1;
        if (obj_res.status == 0) {
            return unsafe { Bun__WsEvents__fireMessage(obj, cx, @intFromEnum(EventName.Handshake), obj_res.value) };
        }
        return 0;
    }

    const args: [4]JSValue = [
        unsafe { Bun__WsEvents__jsInt32(@as(i32, ctx.status)) },
        status_msg,
        hdrs_res.value,
        unsafe { Bun__WsEvents__jsBoolean(ctx.is_upgrade) },
    ];
    let call_res = JsCallResult{ status: 0, value: JS_UNDEFINED };
    unsafe { Bun__WsEvents__callHandler(ctx.ws, obj, cx, @intFromEnum(Handler.Handshake), &args[0], 4, &call_res); }
    if (call_res.status == 2) return 1;
    if (call_res.status == 0) return 0;

    let v = HandshakeVerdict{};
    const parse_st = unsafe { Bun__WsEvents__parseAcceptedUpgrade(cx, call_res.value, &v) };
    if (parse_st == 2) return 1;
    if (parse_st == 0) ctx.verdict = v;
    return 0;
}

struct EndRespBodyCtx {
    ws: WebSocketHandle,
    was_aborted: bool,
    was_reset: bool,
}
@callconv(.c) fn endRespBodyCallback(ctx_ptr: *!?, cx: JsScopePtr, obj: ObjectHandle): u8 {
    const ctx = unsafe { ctx_ptr.? as *EndRespBodyCtx! };
    const args: [3]JSValue = [
        JS_NULL,
        unsafe { Bun__WsEvents__jsBoolean(ctx.was_aborted) },
        unsafe { Bun__WsEvents__jsBoolean(ctx.was_reset) },
    ];
    let res = JsCallResult{ status: 0, value: JS_UNDEFINED };
    unsafe {
        Bun__WsEvents__callHandler(ctx.ws, obj, cx, @intFromEnum(Handler.Body), &args[0], 3, &res);
        Bun__WsEvents__clearAsyncContext(obj);
    }
    return if (res.status == 2) 1 else 0;
}

struct StartClosingCtx {
    ws: WebSocketHandle,
    code: u16,
    reason: BunStringHandle,
}
@callconv(.c) fn startClosingCallback(ctx_ptr: *!?, cx: JsScopePtr, obj: ObjectHandle): u8 {
    const ctx = unsafe { ctx_ptr.? as *StartClosingCtx! };
    let res = JsAllocResult{ status: 0, value: JS_UNDEFINED };
    unsafe { Bun__WsEvents__createString(cx, ctx.reason, &res); }
    if (res.status == 2) return 1;
    if (res.status == 0) {
        const args: [2]JSValue = [unsafe { Bun__WsEvents__jsInt32(@as(i32, ctx.code)) }, res.value];
        let call_res = JsCallResult{ status: 0, value: JS_UNDEFINED };
        unsafe { Bun__WsEvents__callHandler(ctx.ws, obj, cx, @intFromEnum(Handler.Conclude), &args[0], 2, &call_res); }
        if (call_res.status == 2) return 1;
    }
    return 0;
}

struct DidErrorCtx {
    ws: WebSocketHandle,
    failure: *const Failure!,
}
@callconv(.c) fn didErrorCallback(ctx_ptr: *!?, cx: JsScopePtr, obj: ObjectHandle): u8 {
    const ctx = unsafe { ctx_ptr.? as *DidErrorCtx! };
    const f = unsafe { ctx.failure.* };
    return reportFailure(ctx.ws, obj, cx, f);
}

struct EndCtx {
    ws: WebSocketHandle,
    ending: *Ending!,
}
@callconv(.c) fn endCallback(ctx_ptr: *!?, cx: JsScopePtr, obj: ObjectHandle): u8 {
    const ctx = unsafe { ctx_ptr.? as *EndCtx! };
    const e = unsafe { ctx.ending.* };
    const res = reportEnding(ctx.ws, obj, cx, e);
    unsafe { Bun__WsEvents__clearAsyncContext(obj); }
    return res;
}

// --- Public WebSocket event lifecycle functions ---

pub fn wsQueueStep(ws: WebSocketHandle, move step: Step) {
    if (unsafe { Bun__WsEvents__wsIsContextDestroyed(ws) }) return;
    let task = WebSocketTask{
        socket: Queued.acquire(ws),
        step: move step,
    };
    unsafe { Bun__WsEvents__wsEnqueueTask(ws, &task as *!?); }
}

fn wsTellHandler(ws: WebSocketHandle, handler: Handler) {
    let ctx = TellHandlerCtx{ ws: ws, handler: handler };
    * = unsafe { Bun__WsEvents__wsAsk(ws, tellHandlerCallback, &ctx as *!?) };
}

fn wsGiveHandler(ws: WebSocketHandle, handler: Handler, bytes: []const u8, has_is_binary: bool, is_binary: bool) {
    let ctx = GiveHandlerCtx{
        ws: ws,
        handler: handler,
        bytes: bytes,
        has_is_binary: has_is_binary,
        is_binary: is_binary,
    };
    * = unsafe { Bun__WsEvents__wsAsk(ws, giveHandlerCallback, &ctx as *!?) };
}

fn wsSetExtensions(ws: WebSocketHandle, has_deflate: bool, deflate: DeflateParams) {
    if (!has_deflate) return;
    const ext = extensionsFor(deflate);
    let ctx = SetExtCtx{ ext: ext.handle };
    * = unsafe { Bun__WsEvents__wsAsk(ws, setExtCallback, &ctx as *!?) };
}

pub fn wsSetProtocol(ws: WebSocketHandle, protocol: []const u8) {
    let ctx = SetProtoCtx{ protocol: protocol };
    * = unsafe { Bun__WsEvents__wsAsk(ws, setProtoCallback, &ctx as *!?) };
}

/// `client == null`: the socket was closed or shut down by the time the 101 was parsed.
pub fn wsDidConnect(ws: WebSocketHandle, client: ClientHandle, is_ssl: bool, has_deflate: bool, deflate: DeflateParams) {
    let scope = EventLoopScopeGuard.enter();
    wsSetExtensions(ws, has_deflate, deflate);
    if (client == null) {
        wsDidFail(ws, ErrorCode.Ended, 0, OwnedBunString.empty(), OwnedBunString.empty());
        return;
    }
    unsafe { Bun__WsEvents__wsReplaceConnection(ws, client, is_ssl); }
    wsDidOpen(ws);
    // What came with the 101 is parsed after the microtasks of `open`.
    drop(scope);
    unsafe { Bun__WsEvents__wsClientDeliverInitialData(client, is_ssl); }
}

pub fn wsDidConnectWithTunnel(
    ws: WebSocketHandle,
    tunnel: TunnelHandle,
    buffered_data: []const u8,
    has_deflate: bool,
    deflate: DeflateParams,
) {
    const client = unsafe {
        Bun__WsEvents__wsClientInitWithTunnel(
            ws, tunnel, slicePtr(buffered_data), buffered_data.len, has_deflate, deflate,
        )
    };
    unsafe { Bun__WsEvents__wsTunnelSetConnected(tunnel, client); }
    wsDidConnect(ws, client, true, has_deflate, deflate);
}

fn wsDidOpen(ws: WebSocketHandle) {
    const st: State = @enumFromInt(unsafe { Bun__WsEvents__wsState(ws) });
    if (st != State.Connecting) {
        unsafe { Bun__WsEvents__wsCancelClient(ws); }
        return;
    }
    if (unsafe { Bun__WsEvents__wsHasFlag(ws, FLAG_PAUSED) }) {
        unsafe { Bun__WsEvents__wsApplyPause(ws); }
    }
    if (unsafe { Bun__WsEvents__wsHasFlag(ws, FLAG_UNREFED) }) {
        unsafe { Bun__WsEvents__wsSetRef(ws, false); }
    }
    unsafe { Bun__WsEvents__wsSetState(ws, @intFromEnum(State.Open)); }
    if (unsafe { Bun__WsEvents__wsHasNativeHandlers(ws) }) {
        unsafe { Bun__WsEvents__wsNativeOnOpen(ws); }
        return;
    }
    const handshake = AcceptedHandshakeGuard{ handle: unsafe { Bun__WsEvents__wsTakeAcceptedHandshake(ws) } };
    let ctx = DidOpenCtx{ ws: ws, handshake: handshake.handle };
    * = unsafe { Bun__WsEvents__wsAsk(ws, didOpenCallback, &ctx as *!?) };
}

pub fn wsTakesTextAsUtf8(ws: WebSocketHandle): bool {
    return unsafe { Bun__WsEvents__wsIsWsMode(ws) } || unsafe { Bun__WsEvents__wsHasNativeHandlers(ws) };
}

pub fn wsDidReceiveText(ws: WebSocketHandle, move text: OwnedBunString) {
    const scope = EventLoopScopeGuard.enter();
    * = scope;
    const st: State = @enumFromInt(unsafe { Bun__WsEvents__wsState(ws) });
    if (st != State.Open) return;
    let ctx = DidReceiveTextCtx{ ws: ws, text: text.handle, queued: false };
    * = unsafe { Bun__WsEvents__wsAsk(ws, didReceiveTextCallback, &ctx as *!?) };
    if (ctx.queued) {
        wsQueueStep(ws, Step{ kind: StepKind.Text, text: move text });
    }
}

pub fn wsDidReceiveFrame(ws: WebSocketHandle, opcode: Opcode, payload: []const u8) {
    const scope = EventLoopScopeGuard.enter();
    * = scope;
    if (!unsafe { Bun__WsEvents__wsDispatchesFrames(ws) }) return;

    let name = EventName.Message;
    let handler = Handler.Message;
    if (opcode == Opcode.Ping) {
        name = EventName.Ping;
        handler = Handler.Ping;
    } else if (opcode == Opcode.Pong) {
        name = EventName.Pong;
        handler = Handler.Pong;
    }

    if (unsafe { Bun__WsEvents__wsIsWsMode(ws) }) {
        const has_bin = !opcode.isControl();
        wsGiveHandler(ws, handler, payload, has_bin, opcode == Opcode.Binary);
        return;
    }
    if (unsafe { Bun__WsEvents__wsHasNativeHandlers(ws) }) {
        if (opcode == Opcode.Text) {
            unsafe { Bun__WsEvents__wsNativeOnText(ws, slicePtr(payload), payload.len); }
        }
        return;
    }
    let ctx = DidReceiveFrameCtx{
        ws: ws,
        name: name,
        opcode: opcode,
        payload: payload,
    };
    * = unsafe { Bun__WsEvents__wsAsk(ws, didReceiveFrameCallback, &ctx as *!?) };
}

pub fn wsDidDrain(ws: WebSocketHandle) {
    const scope = EventLoopScopeGuard.enter();
    * = scope;
    const st: State = @enumFromInt(unsafe { Bun__WsEvents__wsState(ws) });
    if (st != State.Closed) {
        wsTellHandler(ws, Handler.Drain);
    }
}

pub fn wsStreamWrite(ws: WebSocketHandle, bytes: []const u8) {
    wsGiveHandler(ws, Handler.Write, bytes, false, false);
}

pub fn wsStreamEnd(ws: WebSocketHandle) {
    wsTellHandler(ws, Handler.End);
}

pub fn wsStreamDestroy(ws: WebSocketHandle) {
    wsTellHandler(ws, Handler.Destroy);
}

pub fn wsDidReceiveHandshakeResponse(
    ws: WebSocketHandle,
    resp: ResponseHandle,
    is_upgrade: bool,
    body: []const u8,
): HandshakeVerdict {
    const scope = EventLoopScopeGuard.enter();
    * = scope;
    const status = unsafe { Bun__WsEvents__responseStatusCode(resp) };
    let ctx = HandshakeRespCtx{
        ws: ws,
        resp: resp,
        status: status,
        is_upgrade: is_upgrade,
        body: body,
        verdict: HandshakeVerdict{},
    };
    * = unsafe { Bun__WsEvents__wsAsk(ws, handshakeRespCallback, &ctx as *!?) };
    return ctx.verdict;
}

pub fn wsDidReceiveResponseBody(ws: WebSocketHandle, chunk: []const u8) {
    const scope = EventLoopScopeGuard.enter();
    * = scope;
    wsGiveHandler(ws, Handler.Body, chunk, false, false);
}

pub fn wsDidEndResponseBody(ws: WebSocketHandle, was_aborted: bool, was_reset: bool) {
    const scope = EventLoopScopeGuard.enter();
    * = scope;
    unsafe { Bun__WsEvents__wsClearConnection(ws); }
    const prev: State = @enumFromInt(unsafe { Bun__WsEvents__wsReplaceState(ws, @intFromEnum(State.Closed)) });
    if (prev == State.Closed) return;
    let ctx = EndRespBodyCtx{ ws: ws, was_aborted: was_aborted, was_reset: was_reset };
    * = unsafe { Bun__WsEvents__wsAsk(ws, endRespBodyCallback, &ctx as *!?) };
    unsafe { Bun__WsEvents__wsKeepObjectIfNeeded(ws); }
}

/// `code` is 1005 if the Close frame of the peer has none.
pub fn wsDidStartClosingHandshake(ws: WebSocketHandle, code: u16, move reason: OwnedBunString) {
    const scope = EventLoopScopeGuard.enter();
    * = scope;
    const st: State = @enumFromInt(unsafe { Bun__WsEvents__wsState(ws) });
    if (st == State.Closed) return;
    unsafe { Bun__WsEvents__wsSetState(ws, @intFromEnum(State.Closing)); }
    if (!unsafe { Bun__WsEvents__wsIsWsMode(ws) }) return;
    let ctx = StartClosingCtx{ ws: ws, code: code, reason: reason.handle };
    * = unsafe { Bun__WsEvents__wsAsk(ws, startClosingCallback, &ctx as *!?) };
}

pub fn wsDidClose(ws: WebSocketHandle, code: u16, move reason: OwnedBunString, was_clean: bool, unsent: usize) {
    const scope = EventLoopScopeGuard.enter();
    * = scope;
    wsFinish(ws, unsent, code, move reason, was_clean, false, Failure{});
}

/// The connection is closed already. `system_code` wins over the code of `reason`.
pub fn wsDidFail(
    ws: WebSocketHandle,
    reason: ErrorCode,
    unsent: usize,
    move system_code: OwnedBunString,
    move detail: OwnedBunString,
) {
    const scope = EventLoopScopeGuard.enter();
    * = scope;
    let failure = Failure.of(reason, move system_code, move detail);
    wsFinish(ws, unsent, CLOSE_CODE_ABNORMAL, OwnedBunString.empty(), false, true, move failure);
}

/// For the `ws` module. `wsDidClose` follows.
pub fn wsDidError(ws: WebSocketHandle, reason: ErrorCode, move detail: OwnedBunString) {
    const scope = EventLoopScopeGuard.enter();
    * = scope;
    const st: State = @enumFromInt(unsafe { Bun__WsEvents__wsState(ws) });
    if (st == State.Closed) return;
    unsafe { Bun__WsEvents__wsSetState(ws, @intFromEnum(State.Closing)); }
    const failure = Failure.of(reason, OwnedBunString.empty(), move detail);
    let ctx = DidErrorCtx{ ws: ws, failure: unsafe { &failure } };
    * = unsafe { Bun__WsEvents__wsAsk(ws, didErrorCallback, &ctx as *!?) };
}

pub fn wsFinish(
    ws: WebSocketHandle,
    unsent: usize,
    code: u16,
    move reason: OwnedBunString,
    was_clean: bool,
    has_failure: bool,
    move failure: Failure,
) {
    unsafe { Bun__WsEvents__wsClearConnection(ws); }
    const st: State = @enumFromInt(unsafe { Bun__WsEvents__wsState(ws) });
    if (st == State.Closed) return;
    unsafe {
        Bun__WsEvents__wsAddNeverSent(ws, unsent);
        Bun__WsEvents__wsSetState(ws, @intFromEnum(State.Closing));
    }
    let ending = Ending{
        code: code,
        reason: move reason,
        was_clean: was_clean,
        has_failure: has_failure,
        failure: move failure,
    };
    const route: Route = @enumFromInt(unsafe { Bun__WsEvents__wsRoute(ws) });
    if (route == Route.Stream) {
        // The stream closes a tick later, and needs the code by then.
        wsEnd(ws, move ending);
    } else {
        wsQueueStep(ws, Step{ kind: StepKind.End, ending: move ending });
    }
    unsafe { Bun__WsEvents__wsNativeReleaseSocket(ws); }
}

fn wsEnd(ws: WebSocketHandle, move ending: Ending) {
    const prev: State = @enumFromInt(unsafe { Bun__WsEvents__wsReplaceState(ws, @intFromEnum(State.Closed)) });
    if (prev == State.Closed) return;
    if (unsafe { Bun__WsEvents__wsHasNativeHandlers(ws) }) {
        unsafe { Bun__WsEvents__wsNativeOnClose(ws, ending.code); }
        return;
    }
    let mut_ending = move ending;
    let ctx = EndCtx{ ws: ws, ending: unsafe { &mut_ending } };
    * = unsafe { Bun__WsEvents__wsAsk(ws, endCallback, &ctx as *!?) };
}
