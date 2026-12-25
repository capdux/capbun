// Source: bun-v1.5.0 src/runtime/webcore/websocket/WebSocketProxyTunnel.rs | Eco: bun-only

//! TLS inside an HTTP CONNECT tunnel for `wss://` through an HTTP/HTTPS proxy.
//!
//! Flow:
//! 1. HTTP CONNECT request to proxy (handled by WebSocketUpgradeClient)
//! 2. Proxy responds with 200 Connection Established
//! 3. TLS handshake inside the tunnel (handled here via SSLWrapper)
//! 4. WebSocket upgrade request through the TLS tunnel
//! 5. WebSocket 101 response
//! 6. Hand off to WebSocket client

pub type UpgradeClientPtr = *!?;
pub type WebSocketClientPtr = *!?;
pub type SslWrapperPtr = *!?;
pub type SslCtxPtr = *!?;
pub type SslPtr = *!?;
pub type UsSocketPtr = *!?;
pub type SocketTcpPtr = *!?;

pub err TunnelError {
    ConnectionClosed,
}

pub enum UpgradeClientKind: u8 {
    None = 0,
    Http = 1,
    Https = 2,
}

pub enum ServerIdentity: u8 {
    Unchecked = 0,
    Matched = 1,
    Rejected = 2,
}

pub enum CloseMode: u8 {
    Normal = 0,
    Failure = 1,
    Shutdown = 2,
}

pub enum ErrorCode: u8 {
    Ended = 0,
    Failed = 1,
    TlsFailed = 2,
}

@c pub struct UsBunVerifyError {
    error_no: i32,
    code: ([*:0]const u8!)?,
    reason: ([*:0]const u8!)?,
}

@c pub struct SocketAddrRaw {
    valid: bool,
    is_ipv6: bool,
    port: u16,
    addr: [16]u8,
}

@c pub struct OwnedBytesRaw {
    ptr: ([*]u8!)?,
    len: usize,
}

pub @c {
    fn Bun__OwnedBytes__free(ptr: ([*]u8!)?, len: usize);
    fn Bun__Http__stripIpv6BracketsClone(ptr: ([*]const u8!)?, len: usize): OwnedBytesRaw;
    fn Bun__IpAddress__isIpHost(ptr: ([*]const u8!)?, len: usize): bool;

    fn Bun__UpgradeClient__ref(kind: u8, ptr: UpgradeClientPtr);
    fn Bun__UpgradeClient__deref(kind: u8, ptr: UpgradeClientPtr);
    fn Bun__UpgradeClient__cancel(kind: u8, ptr: UpgradeClientPtr);
    fn Bun__UpgradeClient__setPaused(kind: u8, ptr: UpgradeClientPtr, paused: bool);
    fn Bun__UpgradeClient__memoryCost(kind: u8, ptr: UpgradeClientPtr): usize;
    fn Bun__UpgradeClient__socket(kind: u8, ptr: UpgradeClientPtr): SocketTcpPtr;
    fn Bun__UpgradeClient__handleDecryptedData(kind: u8, ptr: UpgradeClientPtr, data_ptr: ([*]const u8!)?, data_len: usize);
    fn Bun__UpgradeClient__terminate(kind: u8, ptr: UpgradeClientPtr, code: u8);
    fn Bun__UpgradeClient__failTls(kind: u8, ptr: UpgradeClientPtr, ssl_error: UsBunVerifyError, completed: bool);
    fn Bun__UpgradeClient__onProxyTlsHandshakeComplete(kind: u8, ptr: UpgradeClientPtr);
    fn Bun__UpgradeClient__tunnelServerIdentity(
        kind: u8,
        ptr: UpgradeClientPtr,
        ssl: SslPtr,
        host_ptr: ([*]const u8!)?,
        host_len: usize,
    ): u8;
    fn Bun__UpgradeClient__acceptsTunnelPeer(
        kind: u8,
        ptr: UpgradeClientPtr,
        wrapper: SslWrapperPtr,
        chain_verified: bool,
        host_ptr: ([*]const u8!)?,
        host_len: usize,
    ): bool;

    fn Bun__WebSocketClient__ref(ptr: WebSocketClientPtr);
    fn Bun__WebSocketClient__deref(ptr: WebSocketClientPtr);
    fn Bun__WebSocketClient__handleData(ptr: WebSocketClientPtr, data_ptr: ([*]const u8!)?, data_len: usize);
    fn Bun__WebSocketClient__reportTlsError(ptr: WebSocketClientPtr, ssl_error: *const UsBunVerifyError!);
    fn Bun__WebSocketClient__handleTunnelClose(ptr: WebSocketClientPtr);
    fn Bun__WebSocketClient__restartCloseTimeoutWhileSending(ptr: WebSocketClientPtr);
    fn Bun__WebSocketClient__handleTunnelWritable(ptr: WebSocketClientPtr);

    fn Bun__SslWrapper__initClientWithCtx(ctx: SslCtxPtr): SslWrapperPtr;
    fn Bun__SslWrapper__deinit(wrapper: SslWrapperPtr);
    fn Bun__SslWrapper__enableServerIdentityCheck(wrapper: SslWrapperPtr);
    fn Bun__SslWrapper__setInlineReject(wrapper: SslWrapperPtr);
    fn Bun__SslWrapper__configureHttpClientH1(wrapper: SslWrapperPtr, host_ptr: ([*]const u8!)?, host_len: usize);
    fn Bun__SslWrapper__start(wrapper: SslWrapperPtr, tunnel: *!);
    fn Bun__SslWrapper__startWithPayload(wrapper: SslWrapperPtr, tunnel: *!, data_ptr: ([*]const u8!)?, data_len: usize);
    fn Bun__SslWrapper__flush(wrapper: SslWrapperPtr, tunnel: *!);
    fn Bun__SslWrapper__receiveData(wrapper: SslWrapperPtr, tunnel: *!, data_ptr: ([*]const u8!)?, data_len: usize);
    fn Bun__SslWrapper__writeData(wrapper: SslWrapperPtr, tunnel: *!, data_ptr: ([*]const u8!)?, data_len: usize, written_out: *usize!): bool;
    fn Bun__SslWrapper__shutdown(wrapper: SslWrapperPtr, tunnel: *!, fast: bool): bool;
    fn Bun__SslWrapper__refusedCiphertext(wrapper: SslWrapperPtr): usize;

    fn Bun__SocketTcp__isDetached(sock: SocketTcpPtr): bool;
    fn Bun__SocketTcp__write(sock: SocketTcpPtr, data_ptr: ([*]const u8!)?, data_len: usize): isize;
    fn Bun__SocketTcp__remoteEndpoint(sock: SocketTcpPtr): SocketAddrRaw;
    fn Bun__SocketTcp__localEndpoint(sock: SocketTcpPtr): SocketAddrRaw;
    fn Bun__SocketTcp__usSocket(sock: SocketTcpPtr): UsSocketPtr;
    fn Bun__SocketTcp__pauseStream(sock: SocketTcpPtr): bool;
    fn Bun__SocketTcp__resumeStream(sock: SocketTcpPtr): bool;
    fn Bun__SocketTcp__setTimeout(sock: SocketTcpPtr, seconds: u32);
    fn Bun__SocketTcp__closeWithMode(sock: SocketTcpPtr, mode: u8);
}

/// Owned heap byte slice (`Box<[u8]>`) with deterministic RAII deallocation.
pub struct OwnedBytes {
    ptr: ([*]u8!)? = null,
    len: usize = 0,

    static fn empty(): OwnedBytes {
        return OwnedBytes{ ptr: null, len: 0 }
    }

    static fn fromRaw(raw: OwnedBytesRaw): OwnedBytes {
        return OwnedBytes{ ptr: raw.ptr, len: raw.len }
    }

    fn asSlice(): string {
        if (p := _.ptr) {
            if (_.len > 0) return unsafe { p[0.._.len] }
        }
        return "";
    }

    fn isPresent(): bool {
        return _.ptr != null;
    }

    ~init() {
        if (p := _.ptr) {
            const n = _.len;
            _.ptr = null;
            _.len = 0;
            if (n > 0) {
                unsafe { Bun__OwnedBytes__free(p, n); }
            }
        }
    }
}

/// Reference-counted handle to either `HttpUpgradeClient` or `HttpsUpgradeClient`.
pub struct UpgradeClientRef {
    kind: UpgradeClientKind = .None,
    ptr: UpgradeClientPtr = null,

    static fn empty(): UpgradeClientRef {
        return UpgradeClientRef{ kind: .None, ptr: null }
    }

    static fn fromHttp(ptr: UpgradeClientPtr): UpgradeClientRef {
        if (ptr != null) unsafe { Bun__UpgradeClient__ref(@intFromEnum(UpgradeClientKind.Http), ptr); }
        return UpgradeClientRef{ kind: .Http, ptr: ptr }
    }

    static fn fromHttps(ptr: UpgradeClientPtr): UpgradeClientRef {
        if (ptr != null) unsafe { Bun__UpgradeClient__ref(@intFromEnum(UpgradeClientKind.Https), ptr); }
        return UpgradeClientRef{ kind: .Https, ptr: ptr }
    }

    fn isPresent(): bool {
        return _.kind != .None && _.ptr != null;
    }

    fn cloneRef(): UpgradeClientRef {
        if (!_.isPresent()) return UpgradeClientRef.empty();
        unsafe { Bun__UpgradeClient__ref(@intFromEnum(_.kind), _.ptr); }
        return UpgradeClientRef{ kind: _.kind, ptr: _.ptr }
    }

    fn take(*_): UpgradeClientRef {
        const out = UpgradeClientRef{ kind: _.kind, ptr: _.ptr }
        _.kind = .None;
        _.ptr = null;
        return out;
    }

    fn clear(*_) {
        if (_.isPresent()) {
            const k = @intFromEnum(_.kind);
            const p = _.ptr;
            _.kind = .None;
            _.ptr = null;
            unsafe { Bun__UpgradeClient__deref(k, p); }
        }
    }

    fn cancel() {
        if (_.isPresent()) {
            unsafe { Bun__UpgradeClient__cancel(@intFromEnum(_.kind), _.ptr); }
        }
    }

    fn setPaused(paused: bool) {
        if (_.isPresent()) {
            unsafe { Bun__UpgradeClient__setPaused(@intFromEnum(_.kind), _.ptr, paused); }
        }
    }

    fn memoryCost(): usize {
        if (!_.isPresent()) return 0;
        return unsafe { Bun__UpgradeClient__memoryCost(@intFromEnum(_.kind), _.ptr) }
    }

    fn socket(): *!? {
        if (!_.isPresent()) return null;
        return unsafe { Bun__UpgradeClient__socket(@intFromEnum(_.kind), _.ptr) }
    }

    fn handleDecryptedData(data: string) {
        if (_.isPresent()) {
            unsafe { Bun__UpgradeClient__handleDecryptedData(@intFromEnum(_.kind), _.ptr, data.ptr, data.len); }
        }
    }

    fn terminate(code: ErrorCode) {
        if (_.isPresent()) {
            unsafe { Bun__UpgradeClient__terminate(@intFromEnum(_.kind), _.ptr, @intFromEnum(code)); }
        }
    }

    fn failTls(ssl_error: UsBunVerifyError, completed: bool) {
        if (_.isPresent()) {
            unsafe { Bun__UpgradeClient__failTls(@intFromEnum(_.kind), _.ptr, ssl_error, completed); }
        }
    }

    fn onProxyTlsHandshakeComplete() {
        if (_.isPresent()) {
            unsafe { Bun__UpgradeClient__onProxyTlsHandshakeComplete(@intFromEnum(_.kind), _.ptr); }
        }
    }

    fn tunnelServerIdentity(ssl: SslPtr, hostname: string): ServerIdentity {
        if (!_.isPresent()) return .Unchecked;
        const raw = unsafe {
            Bun__UpgradeClient__tunnelServerIdentity(@intFromEnum(_.kind), _.ptr, ssl, hostname.ptr, hostname.len)
        }
        if (raw == @intFromEnum(ServerIdentity.Matched)) return .Matched;
        if (raw == @intFromEnum(ServerIdentity.Rejected)) return .Rejected;
        return .Unchecked;
    }

    fn acceptsTunnelPeer(wrapper: SslWrapperPtr, chain_verified: bool, hostname: string): bool {
        if (!_.isPresent()) return false;
        return unsafe {
            Bun__UpgradeClient__acceptsTunnelPeer(
                @intFromEnum(_.kind),
                _.ptr,
                wrapper,
                chain_verified,
                hostname.ptr,
                hostname.len,
            )
        }
    }

    ~init() {
        _.clear();
    }
}

/// Reference-counted handle to `WebSocketClient`.
pub struct WebSocketClientRef {
    ptr: WebSocketClientPtr = null,

    static fn empty(): WebSocketClientRef {
        return WebSocketClientRef{ ptr: null }
    }

    static fn fromRaw(ptr: WebSocketClientPtr): WebSocketClientRef {
        if (ptr != null) unsafe { Bun__WebSocketClient__ref(ptr); }
        return WebSocketClientRef{ ptr: ptr }
    }

    fn isPresent(): bool {
        return _.ptr != null;
    }

    fn cloneRef(): WebSocketClientRef {
        return WebSocketClientRef.fromRaw(_.ptr);
    }

    fn clear(*_) {
        if (_.ptr != null) {
            const p = _.ptr;
            _.ptr = null;
            unsafe { Bun__WebSocketClient__deref(p); }
        }
    }

    fn handleData(data: string) {
        if (_.ptr != null) unsafe { Bun__WebSocketClient__handleData(_.ptr, data.ptr, data.len); }
    }

    fn reportTlsError(ssl_error: *const UsBunVerifyError!) {
        if (_.ptr != null) unsafe { Bun__WebSocketClient__reportTlsError(_.ptr, ssl_error); }
    }

    fn handleTunnelClose() {
        if (_.ptr != null) unsafe { Bun__WebSocketClient__handleTunnelClose(_.ptr); }
    }

    fn restartCloseTimeoutWhileSending() {
        if (_.ptr != null) unsafe { Bun__WebSocketClient__restartCloseTimeoutWhileSending(_.ptr); }
    }

    fn handleTunnelWritable() {
        if (_.ptr != null) unsafe { Bun__WebSocketClient__handleTunnelWritable(_.ptr); }
    }

    ~init() {
        _.clear();
    }
}

/// Owned `SSLWrapper` handle set once in `start()`.
pub struct OwnedSslWrapper {
    ptr: SslWrapperPtr = null,

    static fn empty(): OwnedSslWrapper {
        return OwnedSslWrapper{ ptr: null }
    }

    fn isSet(): bool {
        return _.ptr != null;
    }

    fn setOnce(*_, ptr: SslWrapperPtr) {
        if (_.ptr == null) {
            _.ptr = ptr;
        }
    }

    ~init() {
        if (_.ptr != null) {
            const p = _.ptr;
            _.ptr = null;
            unsafe { Bun__SslWrapper__deinit(p); }
        }
    }
}

/// TLS-over-HTTP-CONNECT proxy tunnel with deterministic RAII lifecycle.
pub struct WebSocketProxyTunnel {
    ref_count: u32 = 1,
    upgrade_client: UpgradeClientRef = UpgradeClientRef.empty(),
    connected_websocket: WebSocketClientRef = WebSocketClientRef.empty(),
    wrapper: OwnedSslWrapper = OwnedSslWrapper.empty(),
    socket_owner: UpgradeClientRef = UpgradeClientRef.empty(),
    sni_hostname: OwnedBytes = OwnedBytes.empty(),
    renegotiation_ended: bool = false,

    static fn create(move upgrade_client: UpgradeClientRef, sni_hostname: string): WebSocketProxyTunnel {
        const owner = upgrade_client.cloneRef();
        const stripped = unsafe { Bun__Http__stripIpv6BracketsClone(sni_hostname.ptr, sni_hostname.len) }
        return WebSocketProxyTunnel{
            ref_count: 1,
            upgrade_client: move upgrade_client,
            connected_websocket: WebSocketClientRef.empty(),
            wrapper: OwnedSslWrapper.empty(),
            socket_owner: move owner,
            sni_hostname: OwnedBytes.fromRaw(stripped),
            renegotiation_ended: false,
        }
    }

    fn ref(*_) {
        _.ref_count += 1;
    }

    fn deref(*_): bool {
        if (_.ref_count > 1) {
            _.ref_count -= 1;
            return false;
        }
        _.ref_count = 0;
        return true;
    }

    /// Start TLS handshake inside the tunnel.
    fn start(*_, ctx: SslCtxPtr, reject_unauthorized: bool, initial_data: string) {
        const w = unsafe { Bun__SslWrapper__initClientWithCtx(ctx) }
        _.wrapper.setOnce(w);
        const active = _.wrapper.ptr;
        if (active == null) return;

        unsafe { Bun__SslWrapper__enableServerIdentityCheck(active); }
        if (reject_unauthorized) {
            unsafe { Bun__SslWrapper__setInlineReject(active); }
        }

        if (_.sni_hostname.isPresent()) {
            const host = _.sni_hostname.asSlice();
            if (!unsafe { Bun__IpAddress__isIpHost(host.ptr, host.len) }) {
                unsafe { Bun__SslWrapper__configureHttpClientH1(active, host.ptr, host.len); }
            }
        }

        const self_ptr: *! = unsafe { @ptrCast(_) }
        if (initial_data.len > 0) {
            unsafe { Bun__SslWrapper__startWithPayload(active, self_ptr, initial_data.ptr, initial_data.len); }
        } else {
            unsafe { Bun__SslWrapper__start(active, self_ptr); }
        }
    }

    /// SSLWrapper callback: name check inside handshake.
    fn serverIdentity(ssl: SslPtr): ServerIdentity {
        const client = _.upgrade_client.cloneRef();
        if (!client.isPresent() || !_.sni_hostname.isPresent()) {
            return .Unchecked;
        }
        return client.tunnelServerIdentity(ssl, _.sni_hostname.asSlice());
    }

    /// SSLWrapper callback: called before TLS handshake starts.
    fn onOpen() {
        // SNI configuration is hoisted into `start()` before the wrapper is driven.
    }

    /// SSLWrapper callback: called with decrypted data from the network.
    fn onData(decrypted_data: string) {
        if (decrypted_data.len == 0) return;

        const ws = _.connected_websocket.cloneRef();
        if (ws.isPresent()) {
            ws.handleData(decrypted_data);
            return;
        }

        const client = _.upgrade_client.cloneRef();
        if (client.isPresent()) {
            client.handleDecryptedData(decrypted_data);
        }
    }

    /// SSLWrapper callback: called after TLS handshake completes.
    fn onHandshake(*_, success: bool, ssl_error: UsBunVerifyError) {
        const client = _.upgrade_client.cloneRef();
        if (!client.isPresent()) {
            _.renegotiation_ended = success;
            if (!success) {
                const ws = _.connected_websocket.cloneRef();
                if (ws.isPresent()) {
                    const err_copy = ssl_error;
                    ws.reportTlsError(unsafe { &err_copy });
                }
            }
            return;
        }

        if (!success) {
            client.failTls(ssl_error, false);
            return;
        }

        let accepted = false;
        if (_.wrapper.isSet()) {
            accepted = client.acceptsTunnelPeer(
                _.wrapper.ptr,
                ssl_error.error_no == 0,
                _.sni_hostname.asSlice(),
            );
        }

        // `tls.checkServerIdentity` may have closed the WebSocket, detaching the client.
        const client_after = _.upgrade_client.cloneRef();
        if (!client_after.isPresent()) return;
        if (!accepted) {
            client_after.failTls(ssl_error, true);
            return;
        }
        client_after.onProxyTlsHandshakeComplete();
    }

    /// SSLWrapper callback: called when connection is closing.
    fn onClose() {
        const ws = _.connected_websocket.cloneRef();
        if (ws.isPresent()) {
            ws.handleTunnelClose();
            return;
        }

        const client = _.upgrade_client.cloneRef();
        if (!client.isPresent()) return;
        client.terminate(.Ended);
    }

    /// SSLWrapper callback: called with encrypted data to send to network.
    fn writeEncrypted(encrypted_data: string): usize {
        const sock = _.currentSocket();
        if (sock == null) return 0;
        const wrote = unsafe { Bun__SocketTcp__write(sock, encrypted_data.ptr, encrypted_data.len) }
        if (wrote <= 0) return 0;
        return @intCast(wrote);
    }

    /// Clear connected WebSocket reference before tunnel shutdown.
    fn detach(*_) {
        _.connected_websocket.clear();
        _.shutdown();
    }

    fn currentSocket(): *!? {
        const owner = _.socket_owner.cloneRef();
        if (!owner.isPresent()) return null;
        return owner.socket();
    }

    fn setConnectedWebSocket(*_, move ws: WebSocketClientRef) {
        _.connected_websocket.clear();
        _.connected_websocket = move ws;
        _.upgrade_client.clear();
    }

    fn connectedWebSocket(): WebSocketClientRef {
        return _.connected_websocket.cloneRef();
    }

    /// Clear upgrade client reference before shutdown during cleanup.
    fn detachUpgradeClient(*_) {
        _.upgrade_client.clear();
        _.socket_owner.clear();
    }

    /// Flush buffered encrypted data when the socket becomes writable.
    fn onWritable(*_) {
        if (_.wrapper.isSet()) {
            const self_ptr: *! = unsafe { @ptrCast(_) }
            unsafe { Bun__SslWrapper__flush(_.wrapper.ptr, self_ptr); }
        }
        if (_.hasBackpressure()) {
            const ws = _.connected_websocket.cloneRef();
            if (ws.isPresent()) {
                ws.restartCloseTimeoutWhileSending();
            }
            return;
        }
        const ws = _.connected_websocket.cloneRef();
        if (ws.isPresent()) {
            ws.handleTunnelWritable();
        }
    }

    /// Feed encrypted data from the network to SSLWrapper for decryption.
    fn receive(*_, data: string) {
        if (_.wrapper.isSet()) {
            const self_ptr: *! = unsafe { @ptrCast(_) }
            unsafe { Bun__SslWrapper__receiveData(_.wrapper.ptr, self_ptr, data.ptr, data.len); }
        }
        if (_.renegotiation_ended) {
            _.renegotiation_ended = false;
            const ws = _.connected_websocket.cloneRef();
            if (ws.isPresent()) {
                ws.handleTunnelWritable();
            }
        }
    }

    /// Write application data through the tunnel (will be encrypted).
    fn write(*_, data: string): usize! {
        if (!_.wrapper.isSet()) {
            return TunnelError.ConnectionClosed;
        }
        let written: usize = 0;
        const self_ptr: *! = unsafe { @ptrCast(_) }
        const ok = unsafe {
            Bun__SslWrapper__writeData(_.wrapper.ptr, self_ptr, data.ptr, data.len, &written)
        }
        if (!ok) return TunnelError.ConnectionClosed;
        return written;
    }

    /// Gracefully shutdown the TLS connection (fast shutdown).
    fn shutdown(*_) {
        if (_.wrapper.isSet()) {
            const self_ptr: *! = unsafe { @ptrCast(_) }
            * = unsafe { Bun__SslWrapper__shutdown(_.wrapper.ptr, self_ptr, true) }
        }
    }

    /// Half-close the TLS session inside the tunnel (send close_notify, keep reading).
    fn end(*_) {
        if (_.wrapper.isSet()) {
            const self_ptr: *! = unsafe { @ptrCast(_) }
            * = unsafe { Bun__SslWrapper__shutdown(_.wrapper.ptr, self_ptr, false) }
        }
    }

    fn hasSocket(): bool {
        const sock = _.currentSocket();
        if (sock == null) return false;
        return !unsafe { Bun__SocketTcp__isDetached(sock) }
    }

    fn remoteAddress(): SocketAddrRaw? {
        const sock = _.currentSocket();
        if (sock == null) return null;
        const addr = unsafe { Bun__SocketTcp__remoteEndpoint(sock) }
        if (!addr.valid) return null;
        return addr;
    }

    fn localAddress(): SocketAddrRaw? {
        const sock = _.currentSocket();
        if (sock == null) return null;
        const addr = unsafe { Bun__SocketTcp__localEndpoint(sock) }
        if (!addr.valid) return null;
        return addr;
    }

    fn usSocket(): *!? {
        const sock = _.currentSocket();
        if (sock == null) return null;
        return unsafe { Bun__SocketTcp__usSocket(sock) }
    }

    fn bufferedAmount(): usize {
        if (!_.wrapper.isSet()) return 0;
        return unsafe { Bun__SslWrapper__refusedCiphertext(_.wrapper.ptr) }
    }

    fn hasBackpressure(): bool {
        return _.bufferedAmount() > 0;
    }

    fn pauseStream(): bool {
        const sock = _.currentSocket();
        if (sock == null) return false;
        if (unsafe { Bun__SocketTcp__isDetached(sock) }) return false;
        return unsafe { Bun__SocketTcp__pauseStream(sock) }
    }

    fn resumeStream(): bool {
        const sock = _.currentSocket();
        if (sock == null) return false;
        if (unsafe { Bun__SocketTcp__isDetached(sock) }) return false;
        return unsafe { Bun__SocketTcp__resumeStream(sock) }
    }

    fn setTimeout(seconds: u32) {
        const sock = _.currentSocket();
        if (sock != null) {
            unsafe { Bun__SocketTcp__setTimeout(sock, seconds); }
        }
    }

    fn closeSocket(*_, mode: CloseMode) {
        const owner = _.socket_owner.take();
        if (owner.isPresent()) {
            const sock = owner.socket();
            if (sock != null) {
                unsafe { Bun__SocketTcp__closeWithMode(sock, @intFromEnum(mode)); }
            }
        }
    }

    ~init() {
        _.connected_websocket.clear();
        _.upgrade_client.clear();
        _.socket_owner.clear();
    }
}
