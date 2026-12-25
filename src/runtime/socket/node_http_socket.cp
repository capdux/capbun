// Source: bun-v1.5.0 src/runtime/socket/node_http_socket.rs | Eco: bun-only

//! `req.socket._handle` of a node:http server: a `TCPSocket` / `TLSSocket` over `InternalSocket::UwsHttp`
//! until `leave_http` adopts the `us_socket_t`.

pub type JSGlobalObjectPtr = *!?;
pub type HandlersHandle = *!?;
pub type SocketPtr = *!?;
pub type UwsSocketPtr = *!?;
pub type ServerHandle = *!?;
pub type WsHandlerHandle = *!?;
pub type WsContextHandle = *!?;
pub type JSValue = i64;

pub const FLAG_REJECT_UNAUTHORIZED: u32 = 1 << 0;
pub const FLAG_NO_DELAY: u32 = 1 << 1;
pub const FLAG_HELD_BY_SERVER: u32 = 1 << 2;
pub const FLAG_BELONGS_TO_NODE_NET: u32 = 1 << 3;
pub const FLAG_IS_PAUSED: u32 = 1 << 4;
pub const FLAG_CLOSED_WITH_ALL_DATA_SENT: u32 = 1 << 5;
pub const FLAG_CLOSED_SILENTLY: u32 = 1 << 6;

pub err SocketError {
    JsThrown,
}

@c pub struct FfiSlice {
    ptr: ([*]const u8!)?,
    len: usize,
}

fn ffiSliceToBytes(s: FfiSlice): []const u8 {
    if (s.len == 0) return "";
    if (p := s.ptr) {
        return unsafe { p[0..s.len] };
    }
    return "";
}

@c pub struct VerifyError {
    error_code: i32,
    code: ([*]const u8!)?,
    reason: ([*]const u8!)?,
}

@c pub struct SocketHandleRef {
    tag: u8,
    _pad: [7]u8 = [0, 0, 0, 0, 0, 0, 0],
    ptr: SocketPtr,
}
@assertLayout(SocketHandleRef, 16, 8);

pub @c {
    fn Bun__NodeHTTPServerSocket__bytesRead(s: UwsSocketPtr, ssl: bool): u64;
    fn Bun__NodeHTTPServerSocket__responseBytesWritten(s: UwsSocketPtr, ssl: bool): u64;
    fn Bun__NodeHTTPServerSocket__writeQueueSize(s: UwsSocketPtr, ssl: bool): u64;
    fn Bun__getNodeHTTPServerSocketThisValue(is_ssl: bool, socket: *!?): JSValue;
    fn Bun__NodeHTTPSocket__prepareForWebSocket(ssl: bool, s: UwsSocketPtr, handle: *!?);

    fn Bun__NodeHTTPSocket__handlersClone(h: HandlersHandle): HandlersHandle;
    fn Bun__NodeHTTPSocket__handlersDrop(h: HandlersHandle);
    fn Bun__NodeHTTPSocket__handlersGlobalObject(h: HandlersHandle): JSGlobalObjectPtr;
    fn Bun__NodeHTTPSocket__protosFree(ptr: ([*]u8!)?, len: usize);

    fn Bun__NodeHTTPSocket__socketNew(ssl: bool, handlers: HandlersHandle): SocketPtr;
    fn Bun__NodeHTTPSocket__socketRef(ssl: bool, sock: SocketPtr): SocketPtr;
    fn Bun__NodeHTTPSocket__socketUnref(ssl: bool, sock: SocketPtr);
    fn Bun__NodeHTTPSocket__socketAttachUwsHttp(ssl: bool, sock: SocketPtr, s: UwsSocketPtr);
    fn Bun__NodeHTTPSocket__socketSetProtos(ssl: bool, sock: SocketPtr, ptr: ([*]const u8!)?, len: usize);
    fn Bun__NodeHTTPSocket__socketSetFlag(ssl: bool, sock: SocketPtr, flag: u32, enabled: bool);
    fn Bun__NodeHTTPSocket__socketHasFlag(ssl: bool, sock: SocketPtr, flag: u32): bool;
    fn Bun__NodeHTTPSocket__socketSetCachedData(ssl: bool, sock: SocketPtr, global: JSGlobalObjectPtr, data: JSValue);

    fn Bun__NodeHTTPSocket__socketUwsHttpPtr(ssl: bool, sock: SocketPtr): UwsSocketPtr;
    fn Bun__NodeHTTPSocket__socketBytesReadGet(ssl: bool, sock: SocketPtr): u64;
    fn Bun__NodeHTTPSocket__socketBytesReadSet(ssl: bool, sock: SocketPtr, v: u64);
    fn Bun__NodeHTTPSocket__socketBytesWrittenGet(ssl: bool, sock: SocketPtr): u64;
    fn Bun__NodeHTTPSocket__socketBytesWrittenSet(ssl: bool, sock: SocketPtr, v: u64);
    fn Bun__NodeHTTPSocket__socketBufferedLen(ssl: bool, sock: SocketPtr): u64;
    fn Bun__NodeHTTPSocket__socketSslSpillLen(ssl: bool, sock: SocketPtr): u64;
    fn Bun__NodeHTTPSocket__socketHandlers(ssl: bool, sock: SocketPtr): HandlersHandle;
    fn Bun__NodeHTTPSocket__socketAdoptClientGroup(ssl: bool, sock: SocketPtr, s: UwsSocketPtr): bool;
    fn Bun__NodeHTTPSocket__socketRefPollRefIfNeeded(ssl: bool, sock: SocketPtr);
    fn Bun__NodeHTTPSocket__socketUnrefPollRef(ssl: bool, sock: SocketPtr);
    fn Bun__NodeHTTPSocket__socketResumeStream(ssl: bool, sock: SocketPtr);
    fn Bun__NodeHTTPSocket__socketAppendUnsent(ssl: bool, sock: SocketPtr, ptr: ([*]const u8!)?, len: usize);
    fn Bun__NodeHTTPSocket__socketDetach(ssl: bool, sock: SocketPtr);
    fn Bun__NodeHTTPSocket__socketForgetWithoutClose(ssl: bool, sock: SocketPtr);
    fn Bun__NodeHTTPSocket__socketOwnConnectedForWs(ssl: bool, sock: SocketPtr, server_handlers: HandlersHandle): UwsSocketPtr;

    fn Bun__NodeHTTPSocket__socketOnOpen(ssl: bool, sock: SocketPtr);
    fn Bun__NodeHTTPSocket__socketOnWritable(ssl: bool, sock: SocketPtr);
    fn Bun__NodeHTTPSocket__socketOnData(ssl: bool, sock: SocketPtr, ptr: ([*]const u8!)?, len: usize);
    fn Bun__NodeHTTPSocket__socketOnEnd(ssl: bool, sock: SocketPtr);
    fn Bun__NodeHTTPSocket__socketOnHandshake(sock: SocketPtr, success: i32, verify_error: VerifyError);
    fn Bun__NodeHTTPSocket__socketOnClose(ssl: bool, sock: SocketPtr, read_error: i32);

    fn Bun__NodeHTTPSocket__serverTerminated(server: ServerHandle): bool;
    fn Bun__NodeHTTPSocket__serverInitWsHandlers(server: ServerHandle, global: JSGlobalObjectPtr, handlers: JSValue): bool;
    fn Bun__NodeHTTPSocket__serverWsHandler(server: ServerHandle): WsHandlerHandle;
    fn Bun__NodeHTTPSocket__serverWsContext(server: ServerHandle, behavior: u32): WsContextHandle;
    fn Bun__NodeHTTPSocket__wsInitAndAdopt(
        handler: WsHandlerHandle,
        context: WsContextHandle,
        websocket: JSValue,
        s: UwsSocketPtr,
        ssl: bool,
        has_deflate: bool,
        deflate_params: u64,
        handshake_ptr: ([*]const u8!)?,
        handshake_len: usize,
    ): JSValue;
    fn Bun__NodeHTTPSocket__jsValueIsEmpty(v: JSValue): bool;
}

/// What the handle of each connection of one node:http server starts with.
pub struct AcceptedSocketConfig {
    handlers: HandlersHandle = null,
    protos_ptr: ([*]u8!)? = null,
    protos_len: usize = 0,
    data: JSValue = 0,

    ~init() {
        if (_.handlers != null) {
            const h = _.handlers;
            _.handlers = null;
            unsafe { Bun__NodeHTTPSocket__handlersDrop(h); }
        }
        if (p := _.protos_ptr) {
            const n = _.protos_len;
            _.protos_ptr = null;
            _.protos_len = 0;
            unsafe { Bun__NodeHTTPSocket__protosFree(p, n); }
        }
    }
}

/// What the `ws` package negotiated for one connection. `handshake` is the whole 101 response head.
pub struct WebSocketUpgrade {
    websocket: JSValue,
    handlers: JSValue,
    handshake: []const u8,
    behavior: u32,
    has_deflate_params: bool = false,
    deflate_params: u64 = 0,
}

/// RAII temporary ref-count guard so script callbacks cannot free a socket mid-dispatch.
struct SocketRefGuard {
    ssl: bool,
    ptr: SocketPtr = null,

    static fn cloneFrom(ssl: bool, ptr: SocketPtr): SocketRefGuard {
        const cloned = unsafe { Bun__NodeHTTPSocket__socketRef(ssl, ptr) };
        return SocketRefGuard{ ssl: ssl, ptr: cloned };
    }

    static fn adopt(ssl: bool, ptr: SocketPtr): SocketRefGuard {
        return SocketRefGuard{ ssl: ssl, ptr: ptr };
    }

    ~init() {
        if (_.ptr != null) {
            const p = _.ptr;
            _.ptr = null;
            unsafe { Bun__NodeHTTPSocket__socketUnref(_.ssl, p); }
        }
    }
}

/// View over a `NewSocket<SSL>` instance.
pub struct NewSocketView {
    ssl: bool,
    ptr: SocketPtr,

    static fn acceptFromHttp(
        ssl: bool,
        config: AcceptedSocketConfig,
        s: UwsSocketPtr,
        reject_unauthorized: bool,
    ): *!? {
        const cloned_handlers = unsafe { Bun__NodeHTTPSocket__handlersClone(config.handlers) };
        const sock = unsafe { Bun__NodeHTTPSocket__socketNew(ssl, cloned_handlers) };
        unsafe {
            Bun__NodeHTTPSocket__socketAttachUwsHttp(ssl, sock, s);
            if (p := config.protos_ptr) {
                Bun__NodeHTTPSocket__socketSetProtos(ssl, sock, p, config.protos_len);
            }
            Bun__NodeHTTPSocket__socketSetFlag(ssl, sock, FLAG_REJECT_UNAUTHORIZED, reject_unauthorized);
            Bun__NodeHTTPSocket__socketSetFlag(
                ssl,
                sock,
                FLAG_NO_DELAY | FLAG_HELD_BY_SERVER | FLAG_BELONGS_TO_NODE_NET,
                true,
            );
            const global = Bun__NodeHTTPSocket__handlersGlobalObject(config.handlers);
            Bun__NodeHTTPSocket__socketSetCachedData(ssl, sock, global, config.data);
        }
        return sock;
    }

    fn totalBytesRead(): u64 {
        const uws_s = unsafe { Bun__NodeHTTPSocket__socketUwsHttpPtr(_.ssl, _.ptr) };
        if (uws_s != null) {
            return unsafe { Bun__NodeHTTPServerSocket__bytesRead(uws_s, _.ssl) };
        }
        return unsafe { Bun__NodeHTTPSocket__socketBytesReadGet(_.ssl, _.ptr) };
    }

    fn totalBytesWritten(): u64 {
        const own = unsafe { Bun__NodeHTTPSocket__socketBytesWrittenGet(_.ssl, _.ptr) };
        const uws_s = unsafe { Bun__NodeHTTPSocket__socketUwsHttpPtr(_.ssl, _.ptr) };
        if (uws_s != null) {
            return own + unsafe { Bun__NodeHTTPServerSocket__responseBytesWritten(uws_s, _.ssl) };
        }
        return own;
    }

    fn writeQueueSize(): u64 {
        const uws_s = unsafe { Bun__NodeHTTPSocket__socketUwsHttpPtr(_.ssl, _.ptr) };
        if (uws_s != null) {
            return unsafe { Bun__NodeHTTPServerSocket__writeQueueSize(uws_s, _.ssl) };
        }
        return unsafe { Bun__NodeHTTPSocket__socketBufferedLen(_.ssl, _.ptr) }
            + unsafe { Bun__NodeHTTPSocket__socketSslSpillLen(_.ssl, _.ptr) };
    }

    fn leaveHttp(
        s: UwsSocketPtr,
        unsent: []const u8,
        reads_paused: bool,
        bytes_read: u64,
        response_bytes_written: u64,
    ) {
        unsafe {
            Bun__NodeHTTPSocket__socketBytesReadSet(_.ssl, _.ptr, bytes_read);
            const prev_written = Bun__NodeHTTPSocket__socketBytesWrittenGet(_.ssl, _.ptr);
            Bun__NodeHTTPSocket__socketBytesWrittenSet(_.ssl, _.ptr, prev_written + response_bytes_written);
            * = Bun__NodeHTTPSocket__socketAdoptClientGroup(_.ssl, _.ptr, s);
            Bun__NodeHTTPSocket__socketSetFlag(_.ssl, _.ptr, FLAG_HELD_BY_SERVER, false);
            Bun__NodeHTTPSocket__socketRefPollRefIfNeeded(_.ssl, _.ptr);
            if (reads_paused && !Bun__NodeHTTPSocket__socketHasFlag(_.ssl, _.ptr, FLAG_IS_PAUSED)) {
                Bun__NodeHTTPSocket__socketResumeStream(_.ssl, _.ptr);
            }
            if (unsent.len > 0) {
                Bun__NodeHTTPSocket__socketAppendUnsent(_.ssl, _.ptr, unsent.ptr, unsent.len);
                Bun__NodeHTTPSocket__socketOnWritable(_.ssl, _.ptr);
            }
        }
    }

    fn socketForWebSocket(server_handlers: HandlersHandle): UwsSocketPtr {
        if (server_handlers == null) {
            const empty: UwsSocketPtr = null;
            return empty;
        }
        return unsafe { Bun__NodeHTTPSocket__socketOwnConnectedForWs(_.ssl, _.ptr, server_handlers) };
    }

    fn becomeWebSocket(
        global: JSGlobalObjectPtr,
        server: ServerHandle,
        server_handlers: HandlersHandle,
        upgrade: WebSocketUpgrade,
    ): (JSValue?)!SocketError {
        if (unsafe { Bun__NodeHTTPSocket__serverTerminated(server) } || _.socketForWebSocket(server_handlers) == null) {
            return null;
        }
        if (!unsafe { Bun__NodeHTTPSocket__serverInitWsHandlers(server, global, upgrade.handlers) }) {
            return error.JsThrown;
        }
        const s = _.socketForWebSocket(server_handlers);
        if (s == null) return null;
        const adopted = adoptIntoWebSocket(_.ssl, s, _.ptr, server, upgrade);
        if (ws := adopted) {
            unsafe {
                Bun__NodeHTTPSocket__socketSetFlag(_.ssl, _.ptr, FLAG_HELD_BY_SERVER, true);
                const prev = Bun__NodeHTTPSocket__socketBytesWrittenGet(_.ssl, _.ptr);
                Bun__NodeHTTPSocket__socketBytesWrittenSet(_.ssl, _.ptr, prev + u64(upgrade.handshake.len));
                Bun__NodeHTTPSocket__socketUnrefPollRef(_.ssl, _.ptr);
                if (Bun__NodeHTTPSocket__socketHasFlag(_.ssl, _.ptr, FLAG_IS_PAUSED)) {
                    Bun__NodeHTTPSocket__socketSetFlag(_.ssl, _.ptr, FLAG_IS_PAUSED, false);
                    Bun__NodeHTTPSocket__socketResumeStream(_.ssl, _.ptr);
                }
            }
            return ws;
        }
        return null;
    }

    fn httpConnectionOf(): JSValue? {
        const uws_s = unsafe { Bun__NodeHTTPSocket__socketUwsHttpPtr(_.ssl, _.ptr) };
        if (uws_s == null) return null;
        const val = unsafe { Bun__getNodeHTTPServerSocketThisValue(_.ssl, uws_s) };
        if (unsafe { Bun__NodeHTTPSocket__jsValueIsEmpty(val) }) return null;
        return val;
    }
}

fn adoptIntoWebSocket(
    ssl: bool,
    s: UwsSocketPtr,
    handle: *!?,
    server: ServerHandle,
    upgrade: WebSocketUpgrade,
): JSValue? {
    const handler = unsafe { Bun__NodeHTTPSocket__serverWsHandler(server) };
    if (handler == null) return null;
    const context = unsafe { Bun__NodeHTTPSocket__serverWsContext(server, upgrade.behavior) };
    if (context == null) return null;
    unsafe { Bun__NodeHTTPSocket__prepareForWebSocket(ssl, s, handle); }
    const hs_ptr: ([*]const u8!)? = if (upgrade.handshake.len == 0) null else upgrade.handshake.ptr;
    const ws = unsafe {
        Bun__NodeHTTPSocket__wsInitAndAdopt(
            handler,
            context,
            upgrade.websocket,
            s,
            ssl,
            upgrade.has_deflate_params,
            upgrade.deflate_params,
            hs_ptr,
            upgrade.handshake.len,
        )
    };
    return ws;
}

fn isTlsHandle(handle: SocketHandleRef): bool {
    return handle.tag == 1;
}

pub export fn Bun__NodeHTTPSocket__create(
    config: *const AcceptedSocketConfig!,
    s: UwsSocketPtr,
    ssl: bool,
    reject_unauthorized: bool,
): *!? {
    const cfg = unsafe { config.* };
    if (ssl) {
        return NewSocketView.acceptFromHttp(true, cfg, s, reject_unauthorized);
    }
    return NewSocketView.acceptFromHttp(false, cfg, s, false);
}

pub export fn Bun__NodeHTTPSocket__onOpen(handle: *const SocketHandleRef!) {
    const h = unsafe { handle.* };
    const ssl = isTlsHandle(h);
    const guard = SocketRefGuard.cloneFrom(ssl, h.ptr);
    unsafe { Bun__NodeHTTPSocket__socketOnOpen(ssl, guard.ptr); }
}

pub export fn Bun__NodeHTTPSocket__onWritable(handle: *const SocketHandleRef!) {
    const h = unsafe { handle.* };
    const ssl = isTlsHandle(h);
    const guard = SocketRefGuard.cloneFrom(ssl, h.ptr);
    unsafe { Bun__NodeHTTPSocket__socketOnWritable(ssl, guard.ptr); }
}

pub export fn Bun__NodeHTTPSocket__globalObject(handle: *const SocketHandleRef!): JSGlobalObjectPtr {
    const h = unsafe { handle.* };
    const ssl = isTlsHandle(h);
    const handlers = unsafe { Bun__NodeHTTPSocket__socketHandlers(ssl, h.ptr) };
    return unsafe { Bun__NodeHTTPSocket__handlersGlobalObject(handlers) };
}

pub export fn Bun__NodeHTTPSocket__onData(handle: *const SocketHandleRef!, data: FfiSlice) {
    const h = unsafe { handle.* };
    const ssl = isTlsHandle(h);
    const guard = SocketRefGuard.cloneFrom(ssl, h.ptr);
    const bytes = ffiSliceToBytes(data);
    const ptr: ([*]const u8!)? = if (bytes.len == 0) null else bytes.ptr;
    unsafe { Bun__NodeHTTPSocket__socketOnData(ssl, guard.ptr, ptr, bytes.len); }
}

pub export fn Bun__NodeHTTPSocket__onEnd(handle: *const SocketHandleRef!) {
    const h = unsafe { handle.* };
    const ssl = isTlsHandle(h);
    const guard = SocketRefGuard.cloneFrom(ssl, h.ptr);
    unsafe { Bun__NodeHTTPSocket__socketOnEnd(ssl, guard.ptr); }
}

pub export fn Bun__NodeHTTPSocket__addBytesWritten(handle: *const SocketHandleRef!, bytes: u64) {
    const h = unsafe { handle.* };
    const ssl = isTlsHandle(h);
    unsafe {
        const prev = Bun__NodeHTTPSocket__socketBytesWrittenGet(ssl, h.ptr);
        Bun__NodeHTTPSocket__socketBytesWrittenSet(ssl, h.ptr, prev + bytes);
    }
}

pub export fn Bun__NodeHTTPSocket__forgetConnection(handle: *const SocketHandleRef!) {
    const h = unsafe { handle.* };
    const ssl = isTlsHandle(h);
    const view = NewSocketView{ ssl: ssl, ptr: h.ptr };
    const read_total = view.totalBytesRead();
    const written_total = view.totalBytesWritten();
    unsafe {
        Bun__NodeHTTPSocket__socketBytesReadSet(ssl, h.ptr, read_total);
        Bun__NodeHTTPSocket__socketBytesWrittenSet(ssl, h.ptr, written_total);
        Bun__NodeHTTPSocket__socketDetach(ssl, h.ptr);
    }
}

pub export fn Bun__NodeHTTPSocket__forgetWebSocket(handle: *const SocketHandleRef!, sent_everything: bool) {
    const h = unsafe { handle.* };
    const ssl = isTlsHandle(h);
    unsafe {
        Bun__NodeHTTPSocket__socketSetFlag(ssl, h.ptr, FLAG_CLOSED_WITH_ALL_DATA_SENT, sent_everything);
        Bun__NodeHTTPSocket__socketDetach(ssl, h.ptr);
        Bun__NodeHTTPSocket__socketForgetWithoutClose(ssl, h.ptr);
    }
}

pub export fn Bun__NodeHTTPSocket__onHandshake(
    handle: SocketPtr,
    success: i32,
    verify_error: VerifyError,
) {
    const guard = SocketRefGuard.cloneFrom(true, handle);
    unsafe { Bun__NodeHTTPSocket__socketOnHandshake(guard.ptr, success, verify_error); }
}

pub export fn Bun__NodeHTTPSocket__onClose(
    handle: SocketHandleRef,
    read_error: i32,
    run_script: bool,
) {
    const ssl = isTlsHandle(handle);
    const guard = SocketRefGuard.adopt(ssl, handle.ptr);
    unsafe {
        Bun__NodeHTTPSocket__socketDetach(ssl, guard.ptr);
        Bun__NodeHTTPSocket__socketSetFlag(ssl, guard.ptr, FLAG_HELD_BY_SERVER, false);
        if (!run_script) {
            Bun__NodeHTTPSocket__socketSetFlag(ssl, guard.ptr, FLAG_CLOSED_SILENTLY, true);
        }
        Bun__NodeHTTPSocket__socketOnClose(ssl, guard.ptr, read_error);
    }
}

pub export fn Bun__NodeHTTPSocket__leaveHttp(
    handle: SocketHandleRef,
    s: UwsSocketPtr,
    unsent: FfiSlice,
    reads_paused: bool,
    bytes_read: u64,
    response_bytes_written: u64,
) {
    const ssl = isTlsHandle(handle);
    const guard = SocketRefGuard.adopt(ssl, handle.ptr);
    const view = NewSocketView{ ssl: ssl, ptr: guard.ptr };
    view.leaveHttp(s, ffiSliceToBytes(unsent), reads_paused, bytes_read, response_bytes_written);
}
