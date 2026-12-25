// Source: bun-v1.5.0 src/runtime/webcore/WebSocket.rs | Eco: bun-only

//! https://websockets.spec.whatwg.org/#the-websocket-interface

pub type JsScopePtr = *!?;
pub type JsHeapPtr = *!?;
pub type JsLocal = *!?;
pub type JsObject = *!?;
pub type JsString = *!?;
pub type JsStructure = *!?;
pub type JsWrapper = *!?;
pub type JsNewTarget = *!?;
pub type JsCallable = *!?;
pub type JsRefHandle = *!?;
pub type WeakDomContext = *!?;
pub type OwnerContext = *!?;
pub type BunStringHandle = *!?;
pub type UpgradeClientHandle = *!?;
pub type ClientHandle = *!?;
pub type UsSocketPtr = *!?;
pub type OptionsHandle = *!?;
pub type RequestHandle = *!?;
pub type PayloadHandle = *!?;
pub type SentRequestHandle = *!?;
pub type AcceptedHandshakeHandle = *!?;
pub type NativeStateHandle = *!?;

pub const MAX_CONTROL_PAYLOAD: usize = 125;
pub const MAX_CLOSE_REASON: usize = MAX_CONTROL_PAYLOAD - 2;
pub const U32_MAX: u32 = 0xffff_ffff;

pub err WebSocketError {
    JsException,
    InvalidState,
    InvalidAccess,
    SyntaxError,
    RangeError,
}

pub enum State: u16 {
    Connecting = 0,
    Open = 1,
    Closing = 2,
    Closed = 3,
}

/// What the bytes go through.
pub enum Route: u8 {
    Plain = 0,
    Tls = 1,
    ProxyPlain = 2,
    ProxyTls = 3,
    Stream = 4,
}

pub enum BinaryType: u8 {
    Blob = 0,
    ArrayBuffer = 1,
    NodeBuffer = 2,
}

pub enum Opcode: u8 {
    Continuation = 0x0,
    Text = 0x1,
    Binary = 0x2,
    Close = 0x8,
    Ping = 0x9,
    Pong = 0xA,
}

pub enum DeflateMode: u8 {
    None = 0,
    IfLargeEnough = 1,
}

pub enum EventName: u8 {
    Open = 0,
    Message = 1,
    Error = 2,
    Close = 3,
}

pub enum ConnectionTag: u8 {
    None = 0,
    Upgrading = 1,
    Plain = 2,
    Tls = 3,
}

pub enum CreatedByTag: u8 {
    Constructor = 0,
    Ws = 1,
}

pub enum StepTag: u8 {
    ConnectFailed = 0,
    DeliverInitialData = 1,
}

pub const FLAG_PAUSED: u8 = 1 << 0;
pub const FLAG_UNREFED: u8 = 1 << 1;
pub const FLAG_DID_SEND_REQUEST: u8 = 1 << 2;
pub const FLAG_REJECTS_UNAUTHORIZED: u8 = 1 << 3;
pub const FLAG_PROXY_REJECTS_UNAUTHORIZED: u8 = 1 << 4;
pub const FLAG_IS_TRACED: u8 = 1 << 5;

@c pub struct Flags {
    bits: u8 = 0,

    fn contains(mask: u8): bool {
        return (_.bits & mask) == mask;
    }

    fn setMask(*_, mask: u8, value: bool): bool {
        const prev = (_.bits & mask) == mask;
        if (value) {
            _.bits = _.bits | mask;
        } else {
            _.bits = _.bits & (~mask);
        }
        return prev;
    }
}

@c pub struct ConnectedOptions {
    ws_mode: bool = false,
}

@c pub struct Frame {
    opcode: u8 = 0,
    fin: bool = true,
    deflate: u8 = 1,

    static fn whole(opcode: Opcode): Frame {
        return Frame{
            opcode: @intFromEnum(opcode),
            fin: true,
            deflate: @intFromEnum(DeflateMode.IfLargeEnough),
        };
    }
}

@c pub struct Handlers {
    owner: JsObject = null,
    table: JsObject = null,
}

@c pub struct CreatedBy {
    tag: u8 = 0,
    structure: JsStructure = null,
    handlers: Handlers = Handlers{},
}

@c pub struct SocketAddrRaw {
    valid: bool = false,
    is_v6: bool = false,
    port: u16 = 0,
    addr: [16]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
}

@c pub struct OpenResultRaw {
    route: u8 = 0,
    rejects_unauthorized: bool = false,
    proxy_rejects_unauthorized: bool = false,
    ws_mode: bool = false,
    url_without_credentials: BunStringHandle = null,
    href: JsLocal = null,
    origin: JsLocal = null,
    check_server_identity: JsLocal = null,
    proxy_check_server_identity: JsLocal = null,
    request: RequestHandle = null,
}

pub @c {
    fn Bun__WebSocket__alloc(): (*WebSocket!)?;
    fn Bun__WebSocket__free(ws: *WebSocket!);
    fn Bun__WebSocket__isValidCloseCode(code: u16): bool;

    fn Bun__WebSocket__stringEmpty(): BunStringHandle;
    fn Bun__WebSocket__stringClone(s: BunStringHandle): BunStringHandle;
    fn Bun__WebSocket__stringDrop(s: BunStringHandle);
    fn Bun__WebSocket__stringUtf8Len(s: BunStringHandle): usize;
    fn Bun__WebSocket__stringToUtf8Ptr(s: BunStringHandle, out_len: *usize!): ([*]const u8!)?;

    fn Bun__WebSocket__contextCurrent(cx: JsScopePtr): WeakDomContext;
    fn Bun__WebSocket__contextHasStopped(ctx: WeakDomContext): bool;
    fn Bun__WebSocket__contextIsForModuleGraph(ctx: OwnerContext): bool;
    fn Bun__WebSocket__contextIsStopped(ctx: OwnerContext): bool;
    fn Bun__WebSocket__contextId(ctx: OwnerContext, out_id: *u64!): bool;
    fn Bun__WebSocket__contextAttachActive(ctx: WeakDomContext, ws: *WebSocket!): OwnerContext;
    fn Bun__WebSocket__contextDrop(ctx: OwnerContext);

    fn Bun__WebSocket__jsRefEmpty(): JsRefHandle;
    fn Bun__WebSocket__jsRefDrop(r: JsRefHandle);
    fn Bun__WebSocket__jsRefDowngrade(r: JsRefHandle);
    fn Bun__WebSocket__jsRefTryGetObject(r: JsRefHandle, heap: JsHeapPtr): JsWrapper;
    fn Bun__WebSocket__jsRefKeepIf(r: JsRefHandle, keep: bool);

    fn Bun__WebSocket__scopeHeap(cx: JsScopePtr): JsHeapPtr;
    fn Bun__WebSocket__vmGlobalHeap(): JsHeapPtr;
    fn Bun__WebSocket__checkTermination(heap: JsHeapPtr): bool;
    fn Bun__WebSocket__newTargetStructure(cx: JsScopePtr, nt: JsNewTarget, out_s: *JsStructure!): bool;
    fn Bun__WebSocket__createRequestTracer(cx: JsScopePtr, ctx: WeakDomContext, out_t: *JsCallable!): bool;
    fn Bun__WebSocket__optionsFromArg(cx: JsScopePtr, opt_val: JsLocal, out_opts: *OptionsHandle!): bool;
    fn Bun__WebSocket__optionsDrop(opts: OptionsHandle);
    fn Bun__WebSocket__prepareOpen(
        cx: JsScopePtr,
        url: BunStringHandle,
        opts: OptionsHandle,
        tracer: JsCallable,
        out_open: *OpenResultRaw!,
    ): bool;
    fn Bun__WebSocket__requestDrop(req: RequestHandle);

    fn Bun__WebSocket__createJsObject(
        cx: JsScopePtr,
        ws: *WebSocket!,
        ctx: OwnerContext,
        created_by: CreatedBy,
    ): JsWrapper;
    fn Bun__WebSocket__jsSetUrl(this_obj: JsWrapper, heap: JsHeapPtr, url: JsLocal);
    fn Bun__WebSocket__jsSetOrigin(this_obj: JsWrapper, heap: JsHeapPtr, origin: JsLocal);
    fn Bun__WebSocket__jsSetCheckServerIdentity(this_obj: JsWrapper, heap: JsHeapPtr, cb: JsLocal);
    fn Bun__WebSocket__jsSetProxyCheckServerIdentity(this_obj: JsWrapper, heap: JsHeapPtr, cb: JsLocal);
    fn Bun__WebSocket__jsSetRequestTracer(this_obj: JsWrapper, heap: JsHeapPtr, tracer: JsCallable);
    fn Bun__WebSocket__jsClearAsyncContext(this_obj: JsWrapper);
    fn Bun__WebSocket__jsClearRequestTracer(this_obj: JsWrapper);

    fn Bun__WebSocket__upgradeConnect(
        ws: *WebSocket!,
        is_tls: bool,
        ctx_id: u64,
        req: RequestHandle,
        out_client: *UpgradeClientHandle!,
        out_err_code: *i32!,
    ): bool;
    fn Bun__WebSocket__upgradeSetPaused(client: UpgradeClientHandle, paused: bool);
    fn Bun__WebSocket__upgradeCancel(client: UpgradeClientHandle);
    fn Bun__WebSocket__upgradeRetain(client: UpgradeClientHandle);
    fn Bun__WebSocket__upgradeRelease(client: UpgradeClientHandle);
    fn Bun__WebSocket__upgradeMemoryCost(client: UpgradeClientHandle): usize;

    fn Bun__WebSocket__clientRetain(client: ClientHandle, is_tls: bool);
    fn Bun__WebSocket__clientRelease(client: ClientHandle, is_tls: bool);
    fn Bun__WebSocket__clientPause(client: ClientHandle, is_tls: bool): bool;
    fn Bun__WebSocket__clientResume(client: ClientHandle, is_tls: bool): bool;
    fn Bun__WebSocket__clientSetRef(client: ClientHandle, is_tls: bool, keeps_alive: bool);
    fn Bun__WebSocket__clientRemoteAddr(client: ClientHandle, is_tls: bool): SocketAddrRaw;
    fn Bun__WebSocket__clientUsSocket(client: ClientHandle, is_tls: bool): UsSocketPtr;
    fn Bun__WebSocket__clientBufferedAmount(client: ClientHandle, is_tls: bool): usize;
    fn Bun__WebSocket__clientEncodeAndWrite(
        client: ClientHandle,
        is_tls: bool,
        heap: JsHeapPtr,
        payload: PayloadHandle,
        frame: Frame,
    );
    fn Bun__WebSocket__clientClose(client: ClientHandle, is_tls: bool, code: u16, reason_ptr: ([*]const u8!)?, reason_len: usize);
    fn Bun__WebSocket__clientCancel(client: ClientHandle, is_tls: bool);
    fn Bun__WebSocket__clientFinalize(client: ClientHandle, is_tls: bool);
    fn Bun__WebSocket__clientMemoryCost(client: ClientHandle, is_tls: bool): usize;

    fn Bun__WebSocket__queueStep(ws: *WebSocket!, step: u8, err_code: i32);
    fn Bun__WebSocket__finishCancel(ws: *WebSocket!);

    fn Bun__WebSocket__payloadEmpty(): PayloadHandle;
    fn Bun__WebSocket__payloadFromJs(
        cx: JsScopePtr,
        data: JsLocal,
        fn_name_ptr: ([*]const u8!)?,
        fn_name_len: usize,
        out_is_text: *bool!,
    ): PayloadHandle;
    fn Bun__WebSocket__payloadByteLen(payload: PayloadHandle, heap: JsHeapPtr): usize;
    fn Bun__WebSocket__payloadDrop(payload: PayloadHandle);
    fn Bun__WebSocket__isUndefinedOrNull(val: JsLocal): bool;

    fn Bun__WebSocket__eventHandlerGet(this_obj: JsWrapper, heap: JsHeapPtr, name: u8): JsLocal;
    fn Bun__WebSocket__eventHandlerSet(this_obj: JsWrapper, heap: JsHeapPtr, name: u8, val: JsLocal): bool;
    fn Bun__WebSocket__binaryTypeToJsString(heap: JsHeapPtr, bt: u8): JsString;
    fn Bun__WebSocket__parseBinaryType(heap: JsHeapPtr, val: JsString, out_bt: *u8!): bool;

    fn Bun__WebSocket__throwDomInvalidState(heap: JsHeapPtr);
    fn Bun__WebSocket__throwDomInvalidCloseCode(heap: JsHeapPtr, code: u16);
    fn Bun__WebSocket__throwSyntaxCloseReason(heap: JsHeapPtr, len: usize);
    fn Bun__WebSocket__throwRangeControlPayload(heap: JsHeapPtr, len: usize);

    fn Bun__WebSocket__sentRequestDrop(h: SentRequestHandle);
    fn Bun__WebSocket__acceptedHandshakeDrop(h: AcceptedHandshakeHandle);
    fn Bun__WebSocket__nativeReleaseSocket(h: NativeStateHandle);
    fn Bun__WebSocket__nativeDrop(h: NativeStateHandle);
}

/// Owned `BunString` handle with deterministic RAII release.
pub struct OwnedBunString {
    handle: BunStringHandle = null,

    static fn empty(): OwnedBunString {
        return OwnedBunString{ handle: unsafe { Bun__WebSocket__stringEmpty() } };
    }

    static fn fromOwned(h: BunStringHandle): OwnedBunString {
        return OwnedBunString{ handle: h };
    }

    ~init() {
        if (_.handle != null) {
            unsafe { Bun__WebSocket__stringDrop(_.handle); }
            _.handle = null;
        }
    }
}

/// Owned `Payload` handle with deterministic RAII release.
pub struct OwnedPayload {
    handle: PayloadHandle = null,

    fn byteLength(heap: JsHeapPtr): usize {
        if (_.handle == null) return 0;
        return unsafe { Bun__WebSocket__payloadByteLen(_.handle, heap) };
    }

    ~init() {
        if (_.handle != null) {
            unsafe { Bun__WebSocket__payloadDrop(_.handle); }
            _.handle = null;
        }
    }
}

/// Owned `Options` handle with deterministic RAII release.
pub struct OwnedOptions {
    handle: OptionsHandle = null,

    ~init() {
        if (_.handle != null) {
            unsafe { Bun__WebSocket__optionsDrop(_.handle); }
            _.handle = null;
        }
    }
}

/// Reference-counted WebSocket connection handle with RAII cleanup.
pub struct Connection {
    tag: ConnectionTag = ConnectionTag.None,
    upgrade: UpgradeClientHandle = null,
    client: ClientHandle = null,

    static fn none(): Connection {
        return Connection{};
    }

    static fn fromUpgrading(h: UpgradeClientHandle): Connection {
        return Connection{ tag: ConnectionTag.Upgrading, upgrade: h };
    }

    static fn fromPlain(h: ClientHandle): Connection {
        return Connection{ tag: ConnectionTag.Plain, client: h };
    }

    static fn fromTls(h: ClientHandle): Connection {
        return Connection{ tag: ConnectionTag.Tls, client: h };
    }

    fn cloneRef(): Connection {
        if (_.tag == ConnectionTag.Upgrading && _.upgrade != null) {
            unsafe { Bun__WebSocket__upgradeRetain(_.upgrade); }
            return Connection{ tag: ConnectionTag.Upgrading, upgrade: _.upgrade };
        }
        if (_.tag == ConnectionTag.Plain && _.client != null) {
            unsafe { Bun__WebSocket__clientRetain(_.client, false); }
            return Connection{ tag: ConnectionTag.Plain, client: _.client };
        }
        if (_.tag == ConnectionTag.Tls && _.client != null) {
            unsafe { Bun__WebSocket__clientRetain(_.client, true); }
            return Connection{ tag: ConnectionTag.Tls, client: _.client };
        }
        return Connection{};
    }

    fn take(*_): Connection {
        const out = Connection{ tag: _.tag, upgrade: _.upgrade, client: _.client };
        _.tag = ConnectionTag.None;
        _.upgrade = null;
        _.client = null;
        return out;
    }

    fn hasClient(): bool {
        return (_.tag == ConnectionTag.Plain || _.tag == ConnectionTag.Tls) && _.client != null;
    }

    fn isTls(): bool {
        return _.tag == ConnectionTag.Tls;
    }

    fn memoryCost(): usize {
        if (_.tag == ConnectionTag.Upgrading && _.upgrade != null) {
            return unsafe { Bun__WebSocket__upgradeMemoryCost(_.upgrade) };
        }
        if (_.tag == ConnectionTag.Plain && _.client != null) {
            return unsafe { Bun__WebSocket__clientMemoryCost(_.client, false) };
        }
        if (_.tag == ConnectionTag.Tls && _.client != null) {
            return unsafe { Bun__WebSocket__clientMemoryCost(_.client, true) };
        }
        return 0;
    }

    ~init() {
        if (_.tag == ConnectionTag.Upgrading && _.upgrade != null) {
            unsafe { Bun__WebSocket__upgradeRelease(_.upgrade); }
            _.upgrade = null;
        } else if (_.tag == ConnectionTag.Plain && _.client != null) {
            unsafe { Bun__WebSocket__clientRelease(_.client, false); }
            _.client = null;
        } else if (_.tag == ConnectionTag.Tls && _.client != null) {
            unsafe { Bun__WebSocket__clientRelease(_.client, true); }
            _.client = null;
        }
        _.tag = ConnectionTag.None;
    }
}

/// Weak owner reference held by an underlying client.
pub struct Owner {
    socket: (*WebSocket!)? = null,

    fn isSet(): bool {
        return _.socket != null;
    }

    fn get(): (*WebSocket!)? {
        return _.socket;
    }

    fn take(*_): (*WebSocket!)? {
        const s = _.socket;
        _.socket = null;
        return s;
    }

    fn set(*_, socket: *WebSocket!) {
        _.socket = socket;
    }

    fn clear(*_) {
        _.socket = null;
    }
}

pub fn saturatingAdd(sum: u32, more: usize): u32 {
    const clamped: u32 = if (more > @as(usize, U32_MAX)) U32_MAX else @intCast(more);
    const space = U32_MAX - sum;
    if (clamped >= space) return U32_MAX;
    return sum + clamped;
}

pub struct WebSocket {
    context: OwnerContext = null,
    this_value: JsRefHandle = null,
    state: State = State.Connecting,
    flags: Flags = Flags{},
    binary_type: BinaryType = BinaryType.NodeBuffer,
    route: Route = Route.Plain,
    options: ConnectedOptions = ConnectedOptions{},
    url_without_credentials: OwnedBunString = OwnedBunString{},
    /// What was left when the connection closed, and what `send()` was given since.
    never_sent: u32 = 0,
    queued_tasks: u32 = 0,
    connection: Connection = Connection{},
    sent_request: SentRequestHandle = null,
    accepted_handshake: AcceptedHandshakeHandle = null,
    native: NativeStateHandle = null,

    static fn newInstance(
        context: WeakDomContext,
        state: State,
        route: Route,
        flags: Flags,
        options: ConnectedOptions,
        move url_without_credentials: OwnedBunString,
    ): (*WebSocket!)? {
        const ws_opt = unsafe { Bun__WebSocket__alloc() };
        if (ws_opt == null) return null;
        const ws = ws_opt.?;
        unsafe {
            ws.context = Bun__WebSocket__contextAttachActive(context, ws);
            ws.this_value = Bun__WebSocket__jsRefEmpty();
            ws.state = state;
            ws.flags = flags;
            ws.binary_type = BinaryType.NodeBuffer;
            ws.route = route;
            ws.options = options;
            ws.url_without_credentials = move url_without_credentials;
            ws.never_sent = 0;
            ws.queued_tasks = 0;
            ws.connection = Connection.none();
            ws.sent_request = null;
            ws.accepted_handshake = null;
            ws.native = null;
        }
        return ws;
    }

    static fn newClosed(context: WeakDomContext): (*WebSocket!)? {
        return WebSocket.newInstance(
            context,
            State.Closed,
            Route.Plain,
            Flags{},
            ConnectedOptions{},
            OwnedBunString.empty(),
        );
    }

    static fn open(
        cx: JsScopePtr,
        context: WeakDomContext,
        created_by: CreatedBy,
        url: BunStringHandle,
        opts: OptionsHandle,
        tracer: JsCallable,
    ): JsWrapper!WebSocketError {
        if (unsafe { Bun__WebSocket__contextHasStopped(context) }) {
            const closed_opt = WebSocket.newClosed(context);
            if (closed_opt == null) return error.JsException;
            return unsafe { closed_opt.?.createObject(cx, created_by) };
        }

        let open_res = OpenResultRaw{};
        if (!unsafe { Bun__WebSocket__prepareOpen(cx, url, opts, tracer, &open_res) }) {
            return error.JsException;
        }

        let flags = Flags{};
        * = flags.setMask(FLAG_REJECTS_UNAUTHORIZED, open_res.rejects_unauthorized);
        * = flags.setMask(FLAG_PROXY_REJECTS_UNAUTHORIZED, open_res.proxy_rejects_unauthorized);

        const route = routeFromU8(open_res.route);
        const conn_opts = ConnectedOptions{ ws_mode: open_res.ws_mode };
        let url_clean = OwnedBunString.fromOwned(open_res.url_without_credentials);

        const ws_opt = WebSocket.newInstance(context, State.Connecting, route, flags, conn_opts, move url_clean);
        if (ws_opt == null) {
            if (open_res.request != null) {
                unsafe { Bun__WebSocket__requestDrop(open_res.request); }
            }
            return error.JsException;
        }
        const ws = ws_opt.?;
        const this_obj = unsafe { ws.createObject(cx, created_by) };
        const heap = unsafe { Bun__WebSocket__scopeHeap(cx) };
        unsafe {
            Bun__WebSocket__jsSetUrl(this_obj, heap, open_res.href);
            Bun__WebSocket__jsSetOrigin(this_obj, heap, open_res.origin);
            if (open_res.check_server_identity != null) {
                Bun__WebSocket__jsSetCheckServerIdentity(this_obj, heap, open_res.check_server_identity);
            }
            if (open_res.proxy_check_server_identity != null) {
                Bun__WebSocket__jsSetProxyCheckServerIdentity(this_obj, heap, open_res.proxy_check_server_identity);
            }
            if (tracer != null) {
                Bun__WebSocket__jsSetRequestTracer(this_obj, heap, tracer);
                * = ws.setFlag(FLAG_IS_TRACED, true);
            }
            ws.connect(open_res.request);
        }
        return this_obj;
    }

    static fn constructor(
        cx: JsScopePtr,
        new_target: JsNewTarget,
        url: BunStringHandle,
        options_val: JsLocal,
    ): JsWrapper!WebSocketError {
        const context = unsafe { Bun__WebSocket__contextCurrent(cx) };
        let opts_handle: OptionsHandle = null;
        if (!unsafe { Bun__WebSocket__optionsFromArg(cx, options_val, &opts_handle) }) {
            return error.JsException;
        }
        let owned_opts = OwnedOptions{ handle: opts_handle };

        let structure: JsStructure = null;
        if (!unsafe { Bun__WebSocket__newTargetStructure(cx, new_target, &structure) }) {
            return error.JsException;
        }

        let tracer: JsCallable = null;
        if (!unsafe { Bun__WebSocket__createRequestTracer(cx, context, &tracer) }) {
            return error.JsException;
        }

        const created_by = CreatedBy{
            tag: @intFromEnum(CreatedByTag.Constructor),
            structure: structure,
        };
        return WebSocket.open(cx, context, created_by, url, owned_opts.handle, tracer);
    }

    fn createObject(*_, cx: JsScopePtr, created_by: CreatedBy): JsWrapper {
        const this_obj = unsafe { Bun__WebSocket__createJsObject(cx, _, _.context, created_by) };
        _.keepObjectIfNeeded();
        return this_obj;
    }

    fn connect(*_, request: RequestHandle) {
        const stopped_graph = unsafe { Bun__WebSocket__contextIsForModuleGraph(_.context) } &&
            unsafe { Bun__WebSocket__contextIsStopped(_.context) };
        if (_.state == State.Closed || stopped_graph) {
            if (request != null) unsafe { Bun__WebSocket__requestDrop(request); }
            return;
        }
        let ctx_id: u64 = 0;
        if (!unsafe { Bun__WebSocket__contextId(_.context, &ctx_id) }) {
            if (request != null) unsafe { Bun__WebSocket__requestDrop(request); }
            return;
        }

        const is_tls = _.route == Route.Tls || _.route == Route.ProxyTls;
        let client: UpgradeClientHandle = null;
        let err_code: i32 = 0;
        if (unsafe { Bun__WebSocket__upgradeConnect(_, is_tls, ctx_id, request, &client, &err_code) }) {
            _.connection = Connection.fromUpgrading(client);
        } else {
            unsafe { Bun__WebSocket__queueStep(_, @intFromEnum(StepTag.ConnectFailed), err_code); }
        }
    }

    fn hasFlag(mask: u8): bool {
        return _.flags.contains(mask);
    }

    fn setFlag(*_, mask: u8, value: bool): bool {
        return _.flags.setMask(mask, value);
    }

    fn object(heap: JsHeapPtr): JsWrapper {
        return unsafe { Bun__WebSocket__jsRefTryGetObject(_.this_value, heap) };
    }

    fn keepObjectIfNeeded(*_) {
        const is_busy = _.queued_tasks > 0 || (_.state != State.Closed && _.route != Route.Stream);
        const active = is_busy && !unsafe { Bun__WebSocket__contextIsStopped(_.context) };
        unsafe { Bun__WebSocket__jsRefKeepIf(_.this_value, active); }
    }

    fn isWsMode(): bool {
        return _.options.ws_mode;
    }

    fn dispatchesFrames(): bool {
        return _.state == State.Open || (_.state == State.Closing && _.isWsMode());
    }

    fn canPause(): bool {
        return _.state == State.Connecting || _.dispatchesFrames();
    }

    fn isPaused(): bool {
        return _.hasFlag(FLAG_PAUSED) && _.canPause();
    }

    fn applyPause(*_): bool {
        const paused = _.hasFlag(FLAG_PAUSED);
        let conn = _.connection.cloneRef();
        if (conn.tag == ConnectionTag.Upgrading && conn.upgrade != null) {
            unsafe { Bun__WebSocket__upgradeSetPaused(conn.upgrade, paused); }
        }
        if (conn.hasClient()) {
            if (paused) {
                return unsafe { Bun__WebSocket__clientPause(conn.client, conn.isTls()) };
            }
            return unsafe { Bun__WebSocket__clientResume(conn.client, conn.isTls()) };
        }
        return _.state == State.Connecting;
    }

    fn setRef(*_, keeps_alive: bool) {
        * = _.setFlag(FLAG_UNREFED, !keeps_alive);
        let conn = _.connection.cloneRef();
        if (conn.hasClient()) {
            unsafe { Bun__WebSocket__clientSetRef(conn.client, conn.isTls(), keeps_alive); }
        }
    }

    fn remoteAddress(): SocketAddrRaw {
        let conn = _.connection.cloneRef();
        if (conn.hasClient()) {
            return unsafe { Bun__WebSocket__clientRemoteAddr(conn.client, conn.isTls()) };
        }
        return SocketAddrRaw{};
    }

    fn usSocket(): *!? {
        let conn = _.connection.cloneRef();
        if (conn.hasClient()) {
            return unsafe { Bun__WebSocket__clientUsSocket(conn.client, conn.isTls()) };
        }
        return null;
    }

    fn sendFrame(*_, cx: JsScopePtr, payload: PayloadHandle, frame: Frame)!WebSocketError {
        const heap = unsafe { Bun__WebSocket__scopeHeap(cx) };
        if (_.state == State.Connecting) {
            unsafe { Bun__WebSocket__throwDomInvalidState(heap); }
            return error.InvalidState;
        }
        const is_control = frame.opcode == @intFromEnum(Opcode.Ping) || frame.opcode == @intFromEnum(Opcode.Pong);
        if (_.state != State.Open) {
            if (!is_control) {
                const length = unsafe { Bun__WebSocket__payloadByteLen(payload, heap) };
                _.never_sent = saturatingAdd(_.never_sent, length);
            }
            return;
        }
        if (is_control) {
            const length = unsafe { Bun__WebSocket__payloadByteLen(payload, heap) };
            if (length > MAX_CONTROL_PAYLOAD) {
                unsafe { Bun__WebSocket__throwRangeControlPayload(heap, length); }
                return error.RangeError;
            }
        }
        let conn = _.connection.cloneRef();
        if (conn.hasClient()) {
            unsafe { Bun__WebSocket__clientEncodeAndWrite(conn.client, conn.isTls(), heap, payload, frame); }
        }
        if (!unsafe { Bun__WebSocket__checkTermination(heap) }) {
            return error.JsException;
        }
    }

    fn sendControlFrame(*_, cx: JsScopePtr, data: JsLocal, opcode: Opcode, fn_name: []const u8)!WebSocketError {
        let payload = OwnedPayload{};
        if (unsafe { Bun__WebSocket__isUndefinedOrNull(data) }) {
            payload.handle = unsafe { Bun__WebSocket__payloadEmpty() };
        } else {
            let is_text = false;
            const h = unsafe { Bun__WebSocket__payloadFromJs(cx, data, fn_name.ptr, fn_name.len, &is_text) };
            if (h == null) return error.JsException;
            payload.handle = h;
        }
        _.sendFrame(cx, payload.handle, Frame.whole(opcode))?;
    }

    fn close(*_, has_code: bool, code_in: u16, reason: []const u8) {
        if (_.state == State.Closing || _.state == State.Closed) return;
        if (_.state == State.Connecting) {
            _.terminate();
            return;
        }
        // For 1005 the Close frame has no payload.
        const code: u16 = if (has_code) code_in else (if (reason.len == 0) @as(u16, 1005) else @as(u16, 1000));
        const was_paused = _.isPaused();
        _.state = State.Closing;
        let conn = _.connection.cloneRef();
        if (conn.hasClient()) {
            unsafe { Bun__WebSocket__clientClose(conn.client, conn.isTls(), code, reason.ptr, reason.len); }
        }
        if (was_paused && !_.isPaused()) {
            unsafe { Bun__WebSocket__queueStep(_, @intFromEnum(StepTag.DeliverInitialData), 0); }
        }
    }

    fn terminate(*_) {
        if (_.state == State.Closed) return;
        if (_.state == State.Connecting) {
            let conn = _.connection.take();
            if (conn.tag == ConnectionTag.Upgrading && conn.upgrade != null) {
                unsafe { Bun__WebSocket__upgradeCancel(conn.upgrade); }
            }
            unsafe { Bun__WebSocket__finishCancel(_); }
            return;
        }
        _.state = State.Closing;
        let conn = _.connection.cloneRef();
        if (conn.hasClient()) {
            unsafe { Bun__WebSocket__clientCancel(conn.client, conn.isTls()); }
        }
    }

    /// Without a closing handshake, and nobody is told.
    fn dropConnection(*_) {
        let conn = _.connection.take();
        if (conn.tag == ConnectionTag.Upgrading && conn.upgrade != null) {
            unsafe { Bun__WebSocket__upgradeCancel(conn.upgrade); }
        } else if (conn.hasClient()) {
            unsafe { Bun__WebSocket__clientFinalize(conn.client, conn.isTls()); }
        }
    }

    // --- ActiveObject interface ---

    fn stop(*_) {
        const heap = unsafe { Bun__WebSocket__vmGlobalHeap() };
        const this_obj = _.object(heap);
        if (this_obj != null) {
            unsafe {
                Bun__WebSocket__jsClearAsyncContext(this_obj);
                Bun__WebSocket__jsClearRequestTracer(this_obj);
            }
        }
        _.contextDestroyed();
    }

    fn contextDestroyed(*_) {
        _.state = State.Closed;
        * = _.setFlag(FLAG_IS_TRACED, false);
        _.dropConnection();
        unsafe { Bun__WebSocket__jsRefDowngrade(_.this_value); }
        if (_.native != null) {
            unsafe { Bun__WebSocket__nativeReleaseSocket(_.native); }
        }
    }

    // --- JS-facing WebSocket methods ---

    fn getReadyState(): u16 {
        return @intFromEnum(_.state);
    }

    fn getBufferedAmount(): u32 {
        let queued: usize = 0;
        let conn = _.connection.cloneRef();
        if (conn.hasClient()) {
            queued = unsafe { Bun__WebSocket__clientBufferedAmount(conn.client, conn.isTls()) };
        }
        return saturatingAdd(_.never_sent, queued);
    }

    fn getOnopen(this_obj: JsWrapper, heap: JsHeapPtr): JsLocal {
        return unsafe { Bun__WebSocket__eventHandlerGet(this_obj, heap, @intFromEnum(EventName.Open)) };
    }

    fn setOnopen(this_obj: JsWrapper, heap: JsHeapPtr, value: JsLocal)!WebSocketError {
        if (!unsafe { Bun__WebSocket__eventHandlerSet(this_obj, heap, @intFromEnum(EventName.Open), value) }) {
            return error.JsException;
        }
    }

    fn getOnmessage(this_obj: JsWrapper, heap: JsHeapPtr): JsLocal {
        return unsafe { Bun__WebSocket__eventHandlerGet(this_obj, heap, @intFromEnum(EventName.Message)) };
    }

    fn setOnmessage(this_obj: JsWrapper, heap: JsHeapPtr, value: JsLocal)!WebSocketError {
        if (!unsafe { Bun__WebSocket__eventHandlerSet(this_obj, heap, @intFromEnum(EventName.Message), value) }) {
            return error.JsException;
        }
    }

    fn getOnerror(this_obj: JsWrapper, heap: JsHeapPtr): JsLocal {
        return unsafe { Bun__WebSocket__eventHandlerGet(this_obj, heap, @intFromEnum(EventName.Error)) };
    }

    fn setOnerror(this_obj: JsWrapper, heap: JsHeapPtr, value: JsLocal)!WebSocketError {
        if (!unsafe { Bun__WebSocket__eventHandlerSet(this_obj, heap, @intFromEnum(EventName.Error), value) }) {
            return error.JsException;
        }
    }

    fn getOnclose(this_obj: JsWrapper, heap: JsHeapPtr): JsLocal {
        return unsafe { Bun__WebSocket__eventHandlerGet(this_obj, heap, @intFromEnum(EventName.Close)) };
    }

    fn setOnclose(this_obj: JsWrapper, heap: JsHeapPtr, value: JsLocal)!WebSocketError {
        if (!unsafe { Bun__WebSocket__eventHandlerSet(this_obj, heap, @intFromEnum(EventName.Close), value) }) {
            return error.JsException;
        }
    }

    fn getBinaryType(heap: JsHeapPtr): JsString {
        return unsafe { Bun__WebSocket__binaryTypeToJsString(heap, @intFromEnum(_.binary_type)) };
    }

    fn setBinaryType(*_, heap: JsHeapPtr, value: JsString)!WebSocketError {
        let bt: u8 = 0;
        if (!unsafe { Bun__WebSocket__parseBinaryType(heap, value, &bt) }) {
            return error.JsException;
        }
        if (bt == @intFromEnum(BinaryType.Blob)) {
            _.binary_type = BinaryType.Blob;
        } else if (bt == @intFromEnum(BinaryType.ArrayBuffer)) {
            _.binary_type = BinaryType.ArrayBuffer;
        } else if (bt == @intFromEnum(BinaryType.NodeBuffer)) {
            _.binary_type = BinaryType.NodeBuffer;
        }
    }

    fn send(*_, cx: JsScopePtr, data: JsLocal)!WebSocketError {
        let is_text = false;
        const fn_name = "send";
        const h = unsafe { Bun__WebSocket__payloadFromJs(cx, data, fn_name.ptr, fn_name.len, &is_text) };
        if (h == null) return error.JsException;
        let payload = OwnedPayload{ handle: h };
        const opcode = if (is_text) Opcode.Text else Opcode.Binary;
        _.sendFrame(cx, payload.handle, Frame.whole(opcode))?;
    }

    fn doClose(*_, cx: JsScopePtr, has_code: bool, code: u16, reason_handle: BunStringHandle)!WebSocketError {
        const heap = unsafe { Bun__WebSocket__scopeHeap(cx) };
        if (has_code && !unsafe { Bun__WebSocket__isValidCloseCode(code) }) {
            unsafe { Bun__WebSocket__throwDomInvalidCloseCode(heap, code); }
            return error.InvalidAccess;
        }
        let reason_len: usize = 0;
        let reason_ptr: ([*]const u8!)? = null;
        if (reason_handle != null) {
            const utf8_len = unsafe { Bun__WebSocket__stringUtf8Len(reason_handle) };
            if (utf8_len > MAX_CLOSE_REASON) {
                unsafe { Bun__WebSocket__throwSyntaxCloseReason(heap, utf8_len); }
                return error.SyntaxError;
            }
            reason_ptr = unsafe { Bun__WebSocket__stringToUtf8Ptr(reason_handle, &reason_len) };
        }
        const reason_slice = if (reason_ptr != null && reason_len > 0) unsafe { reason_ptr.?[0..reason_len] } else "";
        _.close(has_code, code, reason_slice);
        if (!unsafe { Bun__WebSocket__checkTermination(heap) }) {
            return error.JsException;
        }
    }

    fn ping(*_, cx: JsScopePtr, data: JsLocal)!WebSocketError {
        _.sendControlFrame(cx, data, Opcode.Ping, "ping")?;
    }

    fn pong(*_, cx: JsScopePtr, data: JsLocal)!WebSocketError {
        _.sendControlFrame(cx, data, Opcode.Pong, "pong")?;
    }

    fn doTerminate(*_, cx: JsScopePtr)!WebSocketError {
        _.terminate();
        const heap = unsafe { Bun__WebSocket__scopeHeap(cx) };
        if (!unsafe { Bun__WebSocket__checkTermination(heap) }) {
            return error.JsException;
        }
    }

    /// Frames that have been read are still dispatched. Before the socket opens, it is remembered.
    fn pause(*_): bool {
        if (!_.canPause()) return false;
        * = _.setFlag(FLAG_PAUSED, true);
        return _.applyPause();
    }

    fn @"resume"(*_, cx: JsScopePtr): bool!WebSocketError {
        if (!_.canPause()) return false;
        const was_paused = _.setFlag(FLAG_PAUSED, false);
        const did_apply = _.applyPause();
        if (was_paused && _.dispatchesFrames()) {
            unsafe { Bun__WebSocket__queueStep(_, @intFromEnum(StepTag.DeliverInitialData), 0); }
        }
        const heap = unsafe { Bun__WebSocket__scopeHeap(cx) };
        if (!unsafe { Bun__WebSocket__checkTermination(heap) }) {
            return error.JsException;
        }
        return did_apply;
    }

    fn getIsPaused(): bool {
        return _.isPaused();
    }

    fn memoryCost(): usize {
        return @sizeOf(WebSocket) + _.connection.memoryCost();
    }

    ~init() {
        _.dropConnection();
        if (_.sent_request != null) {
            unsafe { Bun__WebSocket__sentRequestDrop(_.sent_request); }
            _.sent_request = null;
        }
        if (_.accepted_handshake != null) {
            unsafe { Bun__WebSocket__acceptedHandshakeDrop(_.accepted_handshake); }
            _.accepted_handshake = null;
        }
        if (_.native != null) {
            unsafe { Bun__WebSocket__nativeDrop(_.native); }
            _.native = null;
        }
        if (_.this_value != null) {
            unsafe { Bun__WebSocket__jsRefDrop(_.this_value); }
            _.this_value = null;
        }
        if (_.context != null) {
            unsafe { Bun__WebSocket__contextDrop(_.context); }
            _.context = null;
        }
    }
}

fn routeFromU8(v: u8): Route {
    if (v == @intFromEnum(Route.Tls)) return Route.Tls;
    if (v == @intFromEnum(Route.ProxyPlain)) return Route.ProxyPlain;
    if (v == @intFromEnum(Route.ProxyTls)) return Route.ProxyTls;
    if (v == @intFromEnum(Route.Stream)) return Route.Stream;
    return Route.Plain;
}
