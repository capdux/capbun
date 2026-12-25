// Source: bun-v1.5.0 src/runtime/webcore/websocket/for_ws.rs | Eco: bun-only

//! What `src/js/thirdparty/ws.ts` is built on.

pub type JsScope = *!?;
pub type JsHeap = *!?;
pub type JsGlobalObject = *!?;
pub type JsLocal = *!?;
pub type JSObject = *!?;
pub type JSArrayBufferView = *!?;
pub type BunString = *!?;
pub type WeakDomContext = *!?;
pub type WebSocketRef = *!?;
pub type WebSocketObject = *!?;
pub type ClientRef = *!?;
pub type PinnedArrayBufferHandle = *!?;
pub type OptionsHandle = *!?;
pub type ParsedUrlHandle = *!?;
pub type PayloadHandle = *!?;

pub const MAX_SAFE_INTEGER: usize = 9007199254740991;
pub const DEFAULT_MAX_PAYLOAD_LENGTH: usize = 16 * 1024 * 1024;

pub err ForWsError {
    PendingException,
    InvalidChar,
    InvalidArguments,
    TypeError,
    AllocError,
}

pub enum Role: u8 {
    Client = 0,
    Server = 1,
}

pub enum Deflate: u8 {
    Never = 0,
    Always = 1,
}

pub enum WsAddressFamily: u8 {
    IPv4 = 0,
    IPv6 = 1,
}

pub enum Route: u8 {
    Network = 0,
    Stream = 1,
}

pub enum State: u8 {
    Connecting = 0,
    Open = 1,
    Closing = 2,
    Closed = 3,
}

pub enum Opcode: u8 {
    Continuation = 0x0,
    Text = 0x1,
    Binary = 0x2,
    Close = 0x8,
    Ping = 0x9,
    Pong = 0xA,

    static fn fromRaw(raw: u8): Opcode? {
        return switch (raw) {
            0x0 => Opcode.Continuation,
            0x1 => Opcode.Text,
            0x2 => Opcode.Binary,
            0x8 => Opcode.Close,
            0x9 => Opcode.Ping,
            0xA => Opcode.Pong,
            else => null,
        };
    }
}

@c pub struct DeflateParams {
    server_max_window_bits: i32,
    client_max_window_bits: i32,
    server_no_context_takeover: bool,
    client_no_context_takeover: bool,
}

@c pub struct Params {
    server_max_window_bits: u8,
    client_max_window_bits: u8,
    server_no_context_takeover: bool,
    client_no_context_takeover: bool,

    static fn fromDeflateParams(deflate: DeflateParams): Params {
        return Params{
            server_max_window_bits: u8(deflate.server_max_window_bits),
            client_max_window_bits: u8(deflate.client_max_window_bits),
            server_no_context_takeover: deflate.server_no_context_takeover,
            client_no_context_takeover: deflate.client_no_context_takeover,
        };
    }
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
            role: u8(Role.Client),
        };
    }
}

@c pub struct WsClientOptionsRaw {
    has_max_payload: bool,
    max_payload: f64,
    auto_pong: bool,
    skip_utf8_validation: bool,
    extensions: BunString,
}

pub struct WsClientOptionsGuard {
    raw: WsClientOptionsRaw,

    ~init() {
        if (_.raw.extensions != null) {
            unsafe { Bun__BunString__drop(_.raw.extensions); }
            _.raw.extensions = null;
        }
    }
}

@c pub struct WsStreamOptions {
    url: BunString,
    has_max_payload: bool,
    max_payload: f64,
    auto_pong: bool,
    skip_utf8_validation: bool,
    is_server: bool,
    has_deflate: bool,
    deflate: DeflateParams,
    protocol: JsLocal,
    extensions: JsLocal,
}

@c pub struct WsRemoteAddressRaw {
    has_value: bool,
    address: BunString,
    is_ipv6: bool,
    port: u16,
}

pub struct WsRemoteAddress {
    address: BunString = null,
    family: WsAddressFamily = WsAddressFamily.IPv4,
    port: u16 = 0,

    ~init() {
        if (_.address != null) {
            unsafe { Bun__BunString__drop(_.address); }
            _.address = null;
        }
    }
}

@c pub struct Frame {
    opcode: u8,
    fin: bool,
    deflate: u8,
}

pub struct OptionsGuard {
    handle: OptionsHandle = null,

    fn take(*_): OptionsHandle {
        const h = _.handle;
        _.handle = null;
        return h;
    }

    ~init() {
        if (_.handle != null) {
            unsafe { Bun__WSOptions__drop(_.handle); }
            _.handle = null;
        }
    }
}

pub struct ParsedUrlGuard {
    handle: ParsedUrlHandle = null,

    ~init() {
        if (_.handle != null) {
            unsafe { Bun__ParsedUrl__drop(_.handle); }
            _.handle = null;
        }
    }
}

pub struct BunStringGuard {
    handle: BunString = null,

    fn take(*_): BunString {
        const h = _.handle;
        _.handle = null;
        return h;
    }

    ~init() {
        if (_.handle != null) {
            unsafe { Bun__BunString__drop(_.handle); }
            _.handle = null;
        }
    }
}

pub struct WebSocketGuard {
    handle: WebSocketRef = null,

    ~init() {
        if (_.handle != null) {
            unsafe { Bun__WebSocket__drop(_.handle); }
            _.handle = null;
        }
    }
}

pub struct ClientGuard {
    handle: ClientRef = null,

    fn take(*_): ClientRef {
        const h = _.handle;
        _.handle = null;
        return h;
    }

    ~init() {
        if (_.handle != null) {
            unsafe { Bun__WSClient__drop(_.handle); }
            _.handle = null;
        }
    }
}

pub struct PayloadGuard {
    handle: PayloadHandle = null,

    ~init() {
        if (_.handle != null) {
            unsafe { Bun__WSPayload__drop(_.handle); }
            _.handle = null;
        }
    }
}

pub struct PinnedBufferGuard {
    handle: PinnedArrayBufferHandle = null,

    ~init() {
        if (_.handle != null) {
            unsafe { Bun__PinnedArrayBuffer__drop(_.handle); }
            _.handle = null;
        }
    }
}

pub @c {
    fn Bun__JsScope__heap(cx: JsScope): JsHeap;
    fn Bun__JsScope__global(cx: JsScope): JsGlobalObject;
    fn Bun__JsHeap__checkTermination(heap: JsHeap): bool;
    fn Bun__JsHeap__errorInvalidChar(heap: JsHeap, msg_ptr: [*]const u8!, msg_len: usize);
    fn Bun__JsHeap__typeError(heap: JsHeap, msg_ptr: [*]const u8!, msg_len: usize);
    fn Bun__JsGlobal__throwInvalidArguments(global: JsGlobalObject, msg_ptr: [*]const u8!, msg_len: usize);
    fn Bun__JsHeap__createString(heap: JsHeap, s: BunString): JsLocal;

    fn Bun__WeakDomContext__current(heap: JsHeap): WeakDomContext;
    fn Bun__WeakDomContext__hasStoppedActiveObjects(ctx: WeakDomContext): bool;

    fn Bun__BunString__clone(s: BunString): BunString;
    fn Bun__BunString__drop(s: BunString);
    fn Bun__FetchHeaders__isValidHeaderValue(s: BunString): bool;

    fn Bun__WSOptions__fromObject(cx: JsScope, obj: JSObject): OptionsHandle;
    fn Bun__WSOptions__setConnected(opts: OptionsHandle, connected: *const ConnectedOptions!);
    fn Bun__WSOptions__setExtensions(opts: OptionsHandle, ext: BunString);
    fn Bun__WSOptions__drop(opts: OptionsHandle);

    fn Bun__WsClientOptions__fromJs(global: JsGlobalObject, obj: JSObject, out: *WsClientOptionsRaw!): bool;

    fn Bun__ParsedUrl__fromString(s: BunString): ParsedUrlHandle;
    fn Bun__ParsedUrl__href(parsed: ParsedUrlHandle): BunString;
    fn Bun__ParsedUrl__withoutCredentials(parsed: ParsedUrlHandle): BunString;
    fn Bun__ParsedUrl__drop(parsed: ParsedUrlHandle);

    fn Bun__WebSocket__openWs(
        cx: JsScope,
        ctx: WeakDomContext,
        owner: JSObject,
        table: JSObject,
        url: BunString,
        options: OptionsHandle,
    ): WebSocketObject;
    fn Bun__WebSocket__newClosedObject(
        cx: JsScope,
        ctx: WeakDomContext,
        owner: JSObject,
        table: JSObject,
    ): WebSocketObject;
    fn Bun__WebSocket__newStream(
        ctx: WeakDomContext,
        state: u8,
        route: u8,
        connected: *const ConnectedOptions!,
        shown: BunString,
    ): WebSocketRef;
    fn Bun__WebSocket__replacePlainConnection(socket: WebSocketRef, client: ClientRef);
    fn Bun__WebSocket__createWsObject(
        socket: WebSocketRef,
        cx: JsScope,
        owner: JSObject,
        table: JSObject,
    ): WebSocketObject;
    fn Bun__WebSocket__drop(socket: WebSocketRef);
    fn Bun__WebSocket__state(socket: WebSocketRef): u8;
    fn Bun__WebSocket__route(socket: WebSocketRef): u8;
    fn Bun__WebSocket__sendFrame(
        socket: WebSocketRef,
        cx: JsScope,
        payload: PayloadHandle,
        frame: *const Frame!,
    ): bool;
    fn Bun__WebSocket__setRef(socket: WebSocketRef, keeps_alive: bool);
    fn Bun__WebSocket__remoteAddress(socket: WebSocketRef, out: *WsRemoteAddressRaw!);
    fn Bun__WebSocket__plainClient(socket: WebSocketRef): ClientRef;

    fn Bun__WSClient__initOverStream(socket: WebSocketRef, has_params: bool, params: *const Params!): ClientRef;
    fn Bun__WSClient__feed(client: ClientRef, ptr: ([*]const u8!)?, len: usize);
    fn Bun__WSClient__streamClosed(client: ClientRef);
    fn Bun__WSClient__drop(client: ClientRef);

    fn Bun__WSJs__setUrl(obj: WebSocketObject, heap: JsHeap, href: JsLocal);
    fn Bun__WSJs__setProtocol(obj: WebSocketObject, heap: JsHeap, protocol: JsLocal);
    fn Bun__WSJs__setExtensions(obj: WebSocketObject, heap: JsHeap, extensions: JsLocal);
    fn Bun__WSJs__clearOwner(obj: WebSocketObject);
    fn Bun__WSJs__clearHandlers(obj: WebSocketObject);

    fn Bun__WSPayload__fromJsAnyBuffer(cx: JsScope, data: JsLocal): PayloadHandle;
    fn Bun__WSPayload__drop(payload: PayloadHandle);

    fn Bun__JsLocal__downcastArrayBufferView(chunk: JsLocal): JSArrayBufferView;
    fn Bun__JSArrayBufferView__isShared(view: JSArrayBufferView): bool;
    fn Bun__JSArrayBufferView__isResizable(view: JSArrayBufferView): bool;
    fn Bun__JSArrayBufferView__ensureBuffer(view: JSArrayBufferView, cx: JsScope): bool;
    fn Bun__PinnedArrayBuffer__pinAndCopyIfFreeable(
        global: JsGlobalObject,
        view: JSArrayBufferView,
    ): PinnedArrayBufferHandle;
    fn Bun__PinnedArrayBuffer__ptr(pinned: PinnedArrayBufferHandle): ([*]const u8!)?;
    fn Bun__PinnedArrayBuffer__len(pinned: PinnedArrayBufferHandle): usize;
    fn Bun__PinnedArrayBuffer__drop(pinned: PinnedArrayBufferHandle);
}

pub fn connectedOptions(
    has_max_payload: bool,
    max_payload: f64,
    auto_pong: bool,
    skip_utf8_validation: bool,
    role: Role,
): ConnectedOptions {
    const default_len = ConnectedOptions.defaultOptions().max_payload_length;
    let max_payload_length = default_len;
    if (has_max_payload) {
        if (max_payload <= 0.0) {
            max_payload_length = 0;
        } else if (max_payload >= 9007199254740991.0) {
            max_payload_length = MAX_SAFE_INTEGER;
        } else {
            const clamped = @as(usize, @intFromFloat(max_payload));
            max_payload_length = if (clamped < MAX_SAFE_INTEGER) clamped else MAX_SAFE_INTEGER;
        }
    }
    return ConnectedOptions{
        max_payload_length: max_payload_length,
        auto_pong: auto_pong,
        ws_mode: true,
        skip_utf8_validation: skip_utf8_validation,
        role: u8(role),
    };
}

pub fn createWebSocket(
    cx: JsScope,
    url: BunString,
    object: JSObject,
    owner: JSObject,
    table: JSObject,
): WebSocketObject!ForWsError {
    const heap = unsafe { Bun__JsScope__heap(cx) };
    const global = unsafe { Bun__JsScope__global(cx) };
    const context = unsafe { Bun__WeakDomContext__current(heap) };

    let options = OptionsGuard{
        handle: unsafe { Bun__WSOptions__fromObject(cx, object) },
    };
    if (options.handle == null) {
        return error.PendingException;
    }

    let ws_raw = WsClientOptionsRaw{
        has_max_payload: false,
        max_payload: 0.0,
        auto_pong: true,
        skip_utf8_validation: false,
        extensions: null,
    };
    const ok = unsafe { Bun__WsClientOptions__fromJs(global, object, &ws_raw) };
    let ws = WsClientOptionsGuard{ raw: ws_raw };
    if (!ok) {
        return error.PendingException;
    }

    if (ws.raw.extensions != null) {
        if (!unsafe { Bun__FetchHeaders__isValidHeaderValue(ws.raw.extensions) }) {
            const msg = "Invalid character in header content [\"Sec-WebSocket-Extensions\"]";
            unsafe { Bun__JsHeap__errorInvalidChar(heap, msg.ptr, msg.len); }
            return error.InvalidChar;
        }
    }

    const connected = connectedOptions(
        ws.raw.has_max_payload,
        ws.raw.max_payload,
        ws.raw.auto_pong,
        ws.raw.skip_utf8_validation,
        Role.Client,
    );
    unsafe {
        Bun__WSOptions__setConnected(options.handle, &connected);
        Bun__WSOptions__setExtensions(options.handle, ws.raw.extensions);
    }
    ws.raw.extensions = null;

    const result = unsafe {
        Bun__WebSocket__openWs(cx, context, owner, table, url, options.take())
    };
    if (result == null) {
        return error.PendingException;
    }
    return result;
}

pub fn createWebSocketOverStream(
    cx: JsScope,
    options: WsStreamOptions,
    owner: JSObject,
    table: JSObject,
): WebSocketObject!ForWsError {
    const heap = unsafe { Bun__JsScope__heap(cx) };
    const context = unsafe { Bun__WeakDomContext__current(heap) };
    if (unsafe { Bun__WeakDomContext__hasStoppedActiveObjects(context) }) {
        return unsafe { Bun__WebSocket__newClosedObject(cx, context, owner, table) };
    }

    let parsed = ParsedUrlGuard{
        handle: unsafe { Bun__ParsedUrl__fromString(options.url) },
    };
    let href_str = BunStringGuard{};
    let shown_str = BunStringGuard{};
    if (parsed.handle != null) {
        href_str.handle = unsafe { Bun__ParsedUrl__href(parsed.handle) };
        shown_str.handle = unsafe { Bun__ParsedUrl__withoutCredentials(parsed.handle) };
    } else {
        href_str.handle = unsafe { Bun__BunString__clone(options.url) };
        shown_str.handle = unsafe { Bun__BunString__clone(options.url) };
    }

    const href_js = unsafe { Bun__JsHeap__createString(heap, href_str.take()) };
    if (href_js == null) {
        return error.PendingException;
    }

    const role = if (options.is_server) Role.Server else Role.Client;
    const connected = connectedOptions(
        options.has_max_payload,
        options.max_payload,
        options.auto_pong,
        options.skip_utf8_validation,
        role,
    );

    let socket = WebSocketGuard{
        handle: unsafe {
            Bun__WebSocket__newStream(
                context,
                u8(State.Open),
                u8(Route.Stream),
                &connected,
                shown_str.take(),
            )
        },
    };
    if (socket.handle == null) {
        return error.AllocError;
    }

    const params = Params.fromDeflateParams(options.deflate);
    let client = ClientGuard{
        handle: unsafe {
            Bun__WSClient__initOverStream(socket.handle, options.has_deflate, &params)
        },
    };
    unsafe { Bun__WebSocket__replacePlainConnection(socket.handle, client.take()); }

    const ws_obj = unsafe { Bun__WebSocket__createWsObject(socket.handle, cx, owner, table) };
    unsafe { Bun__WSJs__setUrl(ws_obj, heap, href_js); }
    if (options.protocol != null) {
        unsafe { Bun__WSJs__setProtocol(ws_obj, heap, options.protocol); }
    }
    if (options.extensions != null) {
        unsafe { Bun__WSJs__setExtensions(ws_obj, heap, options.extensions); }
    }
    return ws_obj;
}

pub fn sendFrame(
    cx: JsScope,
    socket: WebSocketRef,
    data: JsLocal,
    opcode_raw: u8,
    fin: bool,
    compress: bool,
): bool!ForWsError {
    const opcode_opt = Opcode.fromRaw(opcode_raw);
    if (opcode_opt == null) {
        const global = unsafe { Bun__JsScope__global(cx) };
        const msg = "Invalid opcode";
        unsafe { Bun__JsGlobal__throwInvalidArguments(global, msg.ptr, msg.len); }
        return error.InvalidArguments;
    }
    const opcode = opcode_opt.?;

    let payload = PayloadGuard{
        handle: unsafe { Bun__WSPayload__fromJsAnyBuffer(cx, data) },
    };
    if (payload.handle == null) {
        return error.PendingException;
    }

    if (unsafe { Bun__WebSocket__state(socket) } != u8(State.Open)) {
        return false;
    }

    const frame = Frame{
        opcode: u8(opcode),
        fin: fin,
        deflate: if (compress) u8(Deflate.Always) else u8(Deflate.Never),
    };
    if (!unsafe { Bun__WebSocket__sendFrame(socket, cx, payload.handle, &frame) }) {
        return error.PendingException;
    }
    return true;
}

pub fn setRef(socket: WebSocketRef, keeps_alive: bool) {
    unsafe { Bun__WebSocket__setRef(socket, keeps_alive); }
}

pub fn detach(socket: WebSocketObject) {
    unsafe {
        Bun__WSJs__clearOwner(socket);
        Bun__WSJs__clearHandlers(socket);
    }
}

pub fn remoteAddress(socket: WebSocketRef): WsRemoteAddress? {
    let raw = WsRemoteAddressRaw{
        has_value: false,
        address: null,
        is_ipv6: false,
        port: 0,
    };
    unsafe { Bun__WebSocket__remoteAddress(socket, &raw); }
    if (!raw.has_value) {
        return null;
    }
    return WsRemoteAddress{
        address: raw.address,
        family: if (raw.is_ipv6) WsAddressFamily.IPv6 else WsAddressFamily.IPv4,
        port: raw.port,
    };
}

fn streamClient(socket: WebSocketRef): ClientRef {
    if (unsafe { Bun__WebSocket__route(socket) } != u8(Route.Stream)) {
        const empty: ClientRef = null;
        return empty;
    }
    return unsafe { Bun__WebSocket__plainClient(socket) };
}

fn isFixed(view: JSArrayBufferView): bool {
    return !unsafe { Bun__JSArrayBufferView__isShared(view) }
        && !unsafe { Bun__JSArrayBufferView__isResizable(view) };
}

pub fn feed(
    cx: JsScope,
    socket: WebSocketRef,
    chunk: JsLocal,
): void!ForWsError {
    const heap = unsafe { Bun__JsScope__heap(cx) };
    const view = unsafe { Bun__JsLocal__downcastArrayBufferView(chunk) };
    if (view == null || !isFixed(view)) {
        const msg = "Expected a Uint8Array";
        unsafe { Bun__JsHeap__typeError(heap, msg.ptr, msg.len); }
        return error.TypeError;
    }
    // Handlers run while it is being parsed. Only a view that has its buffer can be pinned.
    if (!unsafe { Bun__JSArrayBufferView__ensureBuffer(view, cx) }) {
        return error.PendingException;
    }
    const global = unsafe { Bun__JsScope__global(cx) };
    let pinned = PinnedBufferGuard{
        handle: unsafe { Bun__PinnedArrayBuffer__pinAndCopyIfFreeable(global, view) },
    };
    if (pinned.handle == null) {
        return error.AllocError;
    }
    let client = ClientGuard{ handle: streamClient(socket) };
    if (client.handle != null) {
        const ptr = unsafe { Bun__PinnedArrayBuffer__ptr(pinned.handle) };
        const len = unsafe { Bun__PinnedArrayBuffer__len(pinned.handle) };
        unsafe { Bun__WSClient__feed(client.handle, ptr, len); }
    }
    if (!unsafe { Bun__JsHeap__checkTermination(heap) }) {
        return error.PendingException;
    }
}

pub fn streamClosed(cx: JsScope, socket: WebSocketRef): void!ForWsError {
    let client = ClientGuard{ handle: streamClient(socket) };
    if (client.handle != null) {
        unsafe { Bun__WSClient__streamClosed(client.handle); }
    }
    const heap = unsafe { Bun__JsScope__heap(cx) };
    if (!unsafe { Bun__JsHeap__checkTermination(heap) }) {
        return error.PendingException;
    }
}
