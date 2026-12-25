// Source: bun-v1.5.0 src/runtime/webcore/websocket/WebSocketUpgradeClient.rs | Eco: bun-only

//! WebSocketUpgradeClient handles the HTTP upgrade process for WebSocket connections.
//!
//! Implements the client-side of the WebSocket protocol handshake (RFC 6455):
//! 1. Client sends an HTTP request with special headers indicating a WebSocket upgrade
//! 2. Server responds with HTTP 101 Switching Protocols
//! 3. After successful handshake, the connection is handed off to the WebSocket implementation
//!
//! Handles both secure (TLS) and non-secure connections, HTTP/HTTPS proxy CONNECT tunnels,
//! connection timeouts, protocol negotiation, permessage-deflate, and error handling.

pub type VirtualMachinePtr = *!?;
pub type WebSocketPtr = *!?;
pub type WebSocketClientPtr = *!?;
pub type SocketPtr = *!?;
pub type SocketGroupPtr = *!?;
pub type SocketTcpPtr = *!?;
pub type ContextId = u32;
pub type LoopCtxPtr = *!?;
pub type KeepAlivePtr = *!?;
pub type ByteVecHandle = *!?;
pub type ResponseParserHandle = *!?;
pub type ResponseHandle = *!?;
pub type StringSetHandle = *!?;
pub type ProxyHandle = *!?;
pub type TunnelPtr = *!?;
pub type SslConfigHandle = *!?;
pub type SslCtxHandle = *!?;
pub type SslPtr = *!?;
pub type ClientTlsPtr = *!?;
pub type RequestHandle = *!?;
pub type HeadersHandle = *!?;
pub type ChunkedDecoderHandle = *!?;
pub type EventLoopScopeHandle = *!?;
pub type BunStringHandle = *!?;
pub type UpgradeClientPtr = *!?;

pub const U32_MAX: u32 = 4294967295;
pub const USIZE_MAX: usize = 18446744073709551615;

pub const HTTP_UPGRADE_TYPE_NAME: string =
    "http.websocket_client.WebSocketUpgradeClient.NewHTTPUpgradeClient(false)";
pub const HTTPS_UPGRADE_TYPE_NAME: string =
    "http.websocket_client.WebSocketUpgradeClient.NewHTTPUpgradeClient(true)";

pub enum State: u8 {
    Reading = 0,
    Failed = 1,
    /// Sent CONNECT, waiting for 200
    ProxyHandshake = 2,
    /// WebSocket upgrade complete, forwarding data through tunnel
    Done = 3,
}

pub enum CloseCode: u8 {
    Normal = 0,
    Failure = 1,
}

pub enum TlsPeer: u8 {
    Target = 0,
    Proxy = 1,
}

pub enum ServerIdentity: u8 {
    Unchecked = 0,
    Matched = 1,
    Rejected = 2,
}

pub enum ErrorCode: u8 {
    Cancel = 0,
    InvalidResponse = 1,
    Expected101StatusCode = 2,
    MissingUpgradeHeader = 3,
    MissingConnectionHeader = 4,
    MissingWebsocketAcceptHeader = 5,
    InvalidUpgradeHeader = 6,
    InvalidConnectionHeader = 7,
    InvalidWebsocketVersion = 8,
    MismatchWebsocketAcceptHeader = 9,
    MissingClientProtocol = 10,
    MismatchClientProtocol = 11,
    Timeout = 12,
    Closed = 13,
    FailedToWrite = 14,
    FailedToConnect = 15,
    HeadersTooLarge = 16,
    Ended = 17,
    FailedToAllocateMemory = 18,
    ControlFrameIsFragmented = 19,
    InvalidControlFrame = 20,
    CompressionUnsupported = 21,
    UnexpectedMaskFromServer = 22,
    ExpectedControlFrame = 23,
    UnsupportedControlFrame = 24,
    UnexpectedOpcode = 25,
    InvalidUtf8 = 26,
    TlsHandshakeFailed = 27,
    MessageTooBig = 28,
    ProtocolError = 29,
    UnsupportedExtension = 30,
    ProxyConnectFailed = 31,
    ProxyAuthenticationRequired = 32,
    ProxyTunnelFailed = 33,
    ResponseHeadersTooLarge = 34,
}

pub enum HttpScheme: u8 {
    Http = 0,
    Https = 1,
    fn defaultPort(): u16 { if (_ == HttpScheme.Https) return 443; return 80; }
}

pub enum Encoding: u8 {
    Identity = 0,
    Chunked = 1,
    Other = 2,
}

pub enum HandshakeVerdictKind: u8 {
    Rejected = 0,
    Accepted = 1,
}

@c pub struct DeflateParams {
    server_max_window_bits: u8 = 15,
    client_max_window_bits: u8 = 15,
    server_no_context_takeover: u8 = 0,
    client_no_context_takeover: u8 = 0,
    static fn defaultParams(): DeflateParams {
        return DeflateParams{ server_max_window_bits: 15, client_max_window_bits: 15, server_no_context_takeover: 0, client_no_context_takeover: 0 };
    }
}

@c pub struct HandshakeVerdict {
    kind: u8 = 0,
    has_deflate: bool = false,
    deflate: DeflateParams = DeflateParams{},
}

@c pub struct UsBunVerifyError {
    error_no: i32 = 0,
    code: ([*:0]const u8!)? = null,
    reason: ([*:0]const u8!)? = null,
}

@c pub struct RawSlice {
    ptr: ([*]const u8!)? = null,
    len: usize = 0,
    fn asSlice(): []const u8 {
        if (_.len == 0) return "";
        if (p := _.ptr) { return unsafe { p[0.._.len] }; }
        return "";
    }
}

@c pub struct RawOwnedBytes {
    ptr: ([*]u8!)? = null,
    len: usize = 0,
}

@c pub struct HeaderSlicePair {
    name: RawSlice = RawSlice{},
    value: RawSlice = RawSlice{},
}

@c pub struct HeadOptionsRaw {
    max_len: u32 = 0,
    max_headers: usize = 0,
    max_interim_len: usize = 0,
    spare_capacity: usize = 0,
}

@c pub struct ConnectResult {
    ok: bool = false,
    client: UpgradeClientPtr = null,
    err_code: BunStringHandle = null,
}

pub err UpgradeValidationError {
    InvalidWebsocketVersion,
    MismatchClientProtocol,
    UnsupportedExtension,
    MissingUpgradeHeader,
    MissingConnectionHeader,
    MissingWebsocketAcceptHeader,
    MissingClientProtocol,
    InvalidConnectionHeader,
    InvalidUpgradeHeader,
    MismatchWebsocketAcceptHeader,
}

pub @c {
    // Environment & HTTP constants
    fn Bun__Env__wsHandshakeTimeout(out_has: *bool!, out_seconds: *u64!);
    fn Bun__Http__maxHttpHeaderSize(): usize;
    fn Bun__Http__isSuccessfulConnectStatus(status_code: u16): bool;
    fn Bun__Http__headerHasToken(val_ptr: ([*]const u8!)?, val_len: usize, tok_ptr: ([*]const u8!)?, tok_len: usize): bool;
    fn Bun__Http__foldTransferEncoding(val_ptr: ([*]const u8!)?, val_len: usize, encoding: *u8!): bool;
    fn Bun__Http__parseContentLengthStrict(val_ptr: ([*]const u8!)?, val_len: usize, out_len: *u64!): bool;
    fn Bun__Http__stripIpv6Brackets(host_ptr: ([*]const u8!)?, host_len: usize, out: *RawSlice!);
    fn Bun__Http__writeConnectRequest(out_vec: ByteVecHandle, host_ptr: ([*]const u8!)?, host_len: usize, port: u16, auth_ptr: ([*]const u8!)?, auth_len: usize, headers: HeadersHandle);
    fn Bun__Http__writeHostHeader(out_vec: ByteVecHandle, default_port: u16, host_ptr: ([*]const u8!)?, host_len: usize, port: u16);
    fn Bun__IpAddress__isIpHost(ptr: ([*]const u8!)?, len: usize): bool;
    // Owned byte buffer & Vec<u8>
    fn Bun__OwnedBytes__clone(ptr: ([*]const u8!)?, len: usize): RawOwnedBytes;
    fn Bun__OwnedBytes__free(ptr: ([*]u8!)?, len: usize);
    fn Bun__ByteVec__create(): ByteVecHandle;
    fn Bun__ByteVec__cloneFromSlice(ptr: ([*]const u8!)?, len: usize): ByteVecHandle;
    fn Bun__ByteVec__destroy(vec: ByteVecHandle);
    fn Bun__ByteVec__len(vec: ByteVecHandle): usize;
    fn Bun__ByteVec__ptr(vec: ByteVecHandle): ([*]const u8!)?;
    fn Bun__ByteVec__truncate(vec: ByteVecHandle, new_len: usize);
    fn Bun__ByteVec__appendSlice(vec: ByteVecHandle, ptr: ([*]const u8!)?, len: usize);
    fn Bun__ByteVec__appendByte(vec: ByteVecHandle, b: u8);
    fn Bun__ByteVec__appendU16(vec: ByteVecHandle, n: u16);
    // BunString
    fn Bun__BunString__empty(): BunStringHandle;
    fn Bun__BunString__fromStatic(ptr: ([*]const u8!)?, len: usize): BunStringHandle;
    fn Bun__BunString__cloneUtf8(ptr: ([*]const u8!)?, len: usize): BunStringHandle;
    fn Bun__BunString__cloneLatin1(ptr: ([*]const u8!)?, len: usize): BunStringHandle;
    fn Bun__BunString__formatReadErrno(name_ptr: ([*]const u8!)?, name_len: usize): BunStringHandle;
    fn Bun__BunString__formatU16(n: u16): BunStringHandle;
    fn Bun__BunString__isEmpty(s: BunStringHandle): bool;
    fn Bun__BunString__deref(s: BunStringHandle);
    // ChunkedDecoder & ResponseParser
    fn Bun__ChunkedDecoder__create(): ChunkedDecoderHandle;
    fn Bun__ChunkedDecoder__destroy(dec_h: ChunkedDecoderHandle);
    fn Bun__ChunkedDecoder__decode(dec_h: ChunkedDecoderHandle, in_ptr: ([*]const u8!)?, in_len: usize, out_vec: ByteVecHandle, out_finished: *bool!): bool;
    fn Bun__ResponseParser__create(): ResponseParserHandle;
    fn Bun__ResponseParser__destroy(parser: ResponseParserHandle);
    fn Bun__ResponseParser__memoryCost(parser: ResponseParserHandle): usize;
    fn Bun__ResponseParser__feed(parser: ResponseParserHandle, data_ptr: ([*]const u8!)?, data_len: usize, options: *const HeadOptionsRaw!, out_response: *ResponseHandle!, out_rest: *RawSlice!): i32;
    fn Bun__Response__statusCode(resp: ResponseHandle): u16;
    fn Bun__Response__statusText(resp: ResponseHandle, out: *RawSlice!);
    fn Bun__Response__headerCount(resp: ResponseHandle): usize;
    fn Bun__Response__headerAt(resp: ResponseHandle, idx: usize, out: *HeaderSlicePair!);
    // StringSet
    fn Bun__StringSet__create(): StringSetHandle;
    fn Bun__StringSet__destroy(set: StringSetHandle);
    fn Bun__StringSet__insert(set: StringSetHandle, ptr: ([*]const u8!)?, len: usize);
    fn Bun__StringSet__contains(set: StringSetHandle, ptr: ([*]const u8!)?, len: usize): bool;
    fn Bun__StringSet__isEmpty(set: StringSetHandle): bool;
    fn Bun__StringSet__clearAndFree(set: StringSetHandle);
    // VirtualMachine & EventLoopScope & KeepAlive & Analytics
    fn Bun__VM__get(): VirtualMachinePtr;
    fn Bun__VM__loopCtx(vm: VirtualMachinePtr): LoopCtxPtr;
    fn Bun__VM__wsUpgradeGroup(vm: VirtualMachinePtr, context: ContextId, is_ssl: bool): SocketGroupPtr;
    fn Bun__VM__clientSocketGroups(vm: VirtualMachinePtr, context: ContextId): *!?;
    fn Bun__VM__defaultClientSslCtx(vm: VirtualMachinePtr): SslCtxHandle;
    fn Bun__VM__sslCtxCacheGetOrCreateFromConfig(vm: VirtualMachinePtr, cfg: SslConfigHandle): SslCtxHandle;
    fn Bun__VM__sslCtxCacheGetOrCreateDefaultClient(vm: VirtualMachinePtr): SslCtxHandle;
    fn Bun__VM__fillEntropy16(vm: VirtualMachinePtr, out: *u8!);
    fn Bun__VM__enterEventLoopScope(vm: VirtualMachinePtr): EventLoopScopeHandle;
    fn Bun__VM__enterEventLoopScopeWithoutCheckpoint(vm: VirtualMachinePtr): EventLoopScopeHandle;
    fn Bun__EventLoopScope__exit(scope: EventLoopScopeHandle);
    fn Bun__KeepAlive__create(): KeepAlivePtr;
    fn Bun__KeepAlive__ref(ka: KeepAlivePtr, loop_ctx: LoopCtxPtr);
    fn Bun__KeepAlive__unref(ka: KeepAlivePtr, loop_ctx: LoopCtxPtr);
    fn Bun__KeepAlive__destroy(ka: KeepAlivePtr);
    fn Bun__Analytics__incWebSocket();
    // Base64 & WebSocket handshake crypto
    fn Bun__Base64__isValid16ByteKey(ptr: ([*]const u8!)?, len: usize): bool;
    fn Bun__Base64__encode16To24(in16: *const u8!, out24: *u8!);
    fn Bun__WebSocket__computeAcceptValue(key_ptr: ([*]const u8!)?, key_len: usize, out28: *u8!);
    // Request & Headers accessors
    fn Bun__WsRequest__hasProxy(req: RequestHandle): bool;
    fn Bun__WsRequest__proxyHost(req: RequestHandle, out: *RawSlice!);
    fn Bun__WsRequest__proxyPort(req: RequestHandle): u16;
    fn Bun__WsRequest__proxyAuth(req: RequestHandle, out: *RawSlice!): bool;
    fn Bun__WsRequest__proxyHeaders(req: RequestHandle): HeadersHandle;
    fn Bun__WsRequest__proxyTlsConfig(req: RequestHandle): SslConfigHandle;
    fn Bun__WsRequest__hasProxyTls(req: RequestHandle): bool;
    fn Bun__WsRequest__sslConfig(req: RequestHandle): SslConfigHandle;
    fn Bun__WsRequest__takeSslConfig(req: RequestHandle): SslConfigHandle;
    fn Bun__WsRequest__host(req: RequestHandle, out: *RawSlice!);
    fn Bun__WsRequest__port(req: RequestHandle): u16;
    fn Bun__WsRequest__scheme(req: RequestHandle): u8;
    fn Bun__WsRequest__resource(req: RequestHandle, out: *RawSlice!);
    fn Bun__WsRequest__protocols(req: RequestHandle, out: *RawSlice!);
    fn Bun__WsRequest__extensions(req: RequestHandle, out: *RawSlice!): bool;
    fn Bun__WsRequest__authorization(req: RequestHandle, out: *RawSlice!): bool;
    fn Bun__WsRequest__unixSocketPath(req: RequestHandle, out: *RawSlice!): bool;
    fn Bun__WsRequest__headers(req: RequestHandle): HeadersHandle;
    fn Bun__Headers__get(headers: HeadersHandle, name_ptr: ([*]const u8!)?, name_len: usize, out: *RawSlice!): bool;
    fn Bun__Headers__count(headers: HeadersHandle): usize;
    fn Bun__Headers__entryAt(headers: HeadersHandle, idx: usize, out: *HeaderSlicePair!);
    // SSLConfig & SslCtx & SSL*
    fn Bun__SslConfig__serverName(cfg: SslConfigHandle, out: *RawSlice!): bool;
    fn Bun__SslConfig__requiresCustomRequestCtx(cfg: SslConfigHandle): bool;
    fn Bun__SslConfig__destroy(cfg: SslConfigHandle);
    fn Bun__SslCtx__clone(ctx: SslCtxHandle): SslCtxHandle;
    fn Bun__SslCtx__drop(ctx: SslCtxHandle);
    fn Bun__Ssl__servername(ssl: SslPtr): RawOwnedBytes;
    // Proxy & Tunnel
    fn Bun__WebSocketProxy__init(target_host_ptr: ([*]const u8!)?, target_host_len: usize, scheme: u8, req_vec: ByteVecHandle): ProxyHandle;
    fn Bun__WebSocketProxy__destroy(proxy: ProxyHandle);
    fn Bun__WebSocketProxy__isTargetHttps(proxy: ProxyHandle): bool;
    fn Bun__WebSocketProxy__targetHost(proxy: ProxyHandle, out: *RawSlice!);
    fn Bun__WebSocketProxy__takeRequestBuf(proxy: ProxyHandle): ByteVecHandle;
    fn Bun__WebSocketProxy__getTunnelClone(proxy: ProxyHandle): TunnelPtr;
    fn Bun__WebSocketProxy__setTunnel(proxy: ProxyHandle, tunnel: TunnelPtr);
    fn Bun__WebSocketProxyTunnel__init(is_ssl: bool, client_ptr: UpgradeClientPtr, host_ptr: ([*]const u8!)?, host_len: usize): TunnelPtr;
    fn Bun__WebSocketProxyTunnel__deref(tunnel: TunnelPtr);
    fn Bun__WebSocketProxyTunnel__start(tunnel: TunnelPtr, ssl_ctx: SslCtxHandle, reject_unauthorized: bool, init_ptr: ([*]const u8!)?, init_len: usize);
    fn Bun__WebSocketProxyTunnel__receive(tunnel: TunnelPtr, data_ptr: ([*]const u8!)?, data_len: usize);
    fn Bun__WebSocketProxyTunnel__write(tunnel: TunnelPtr, data_ptr: ([*]const u8!)?, data_len: usize, out_written: *usize!): bool;
    fn Bun__WebSocketProxyTunnel__onWritable(tunnel: TunnelPtr);
    fn Bun__WebSocketProxyTunnel__connectedWebsocket(tunnel: TunnelPtr): WebSocketClientPtr;
    // Socket & SocketGroup
    fn Bun__SocketGroup__connectHost(group: SocketGroupPtr, ssl_ctx: SslCtxHandle, host_ptr: ([*]const u8!)?, host_len: usize, port: i32, client: UpgradeClientPtr): bool;
    fn Bun__SocketGroup__connectUnix(group: SocketGroupPtr, ssl_ctx: SslCtxHandle, path_ptr: ([*]const u8!)?, path_len: usize, client: UpgradeClientPtr): bool;
    fn Bun__SocketGroup__errnoName(code: i32, out: *RawSlice!): bool;
    fn Bun__Sys__lastErrno(): i32;
    fn Bun__Sys__isWindows(): bool;
    fn Bun__Socket__setTimeout(sock: SocketPtr, is_ssl: bool, seconds: u32);
    fn Bun__Socket__write(sock: SocketPtr, is_ssl: bool, ptr: ([*]const u8!)?, len: usize): isize;
    fn Bun__Socket__close(sock: SocketPtr, is_ssl: bool, code: u8);
    fn Bun__Socket__closeNow(sock: SocketPtr, is_ssl: bool);
    fn Bun__Socket__isClosed(sock: SocketPtr, is_ssl: bool): bool;
    fn Bun__Socket__isDetached(sock: SocketPtr, is_ssl: bool): bool;
    fn Bun__Socket__nativeHandle(sock: SocketPtr, is_ssl: bool): isize;
    fn Bun__Socket__dnsError(sock: SocketPtr, is_ssl: bool): i32;
    fn Bun__Socket__servername(sock: SocketPtr, is_ssl: bool): RawOwnedBytes;
    fn Bun__Socket__configureHttpClientH1(sock: SocketPtr, is_ssl: bool, sni_ptr: ([*]const u8!)?, sni_len: usize);
    fn Bun__Socket__setInlineReject(sock: SocketPtr, is_ssl: bool);
    fn Bun__Socket__pauseStream(sock: SocketPtr, is_ssl: bool);
    fn Bun__Socket__resumeStream(sock: SocketPtr, is_ssl: bool);
    fn Bun__Socket__toTcp(sock: SocketPtr): SocketTcpPtr;
    fn Bun__Socket__takeUnowned(client: UpgradeClientPtr, is_ssl: bool): SocketPtr;
    // WebSocket owner & Client
    fn Bun__WebSocket__isWsMode(ws: WebSocketPtr): bool;
    fn Bun__WebSocket__isPaused(ws: WebSocketPtr): bool;
    fn Bun__WebSocket__rejectUnauthorized(ws: WebSocketPtr, peer: u8): bool;
    fn Bun__WebSocket__willSendRequest(ws: WebSocketPtr, req_ptr: ([*]const u8!)?, req_len: usize, tcp: SocketTcpPtr);
    fn Bun__WebSocket__didFail(ws: WebSocketPtr, code: u8, status: u16, sys_code: BunStringHandle, detail: BunStringHandle);
    fn Bun__WebSocket__didEndResponseBody(ws: WebSocketPtr, aborted: bool, has_sys_code: bool);
    fn Bun__WebSocket__didReceiveHandshakeResponse(ws: WebSocketPtr, resp: ResponseHandle, is_upgrade_flag: bool, body_ptr: ([*]const u8!)?, body_len: usize, out_verdict: *HandshakeVerdict!);
    fn Bun__WebSocket__didReceiveResponseBody(ws: WebSocketPtr, ptr: ([*]const u8!)?, len: usize);
    fn Bun__WebSocket__setProtocol(ws: WebSocketPtr, ptr: ([*]const u8!)?, len: usize);
    fn Bun__WebSocket__acceptsTlsPeerSocket(ws: WebSocketPtr, context: ContextId, peer: u8, sock: SocketPtr, is_ssl: bool, chain_verified: bool, name_ptr: ([*]const u8!)?, name_len: usize): bool;
    fn Bun__WebSocket__acceptsTlsPeerClientTls(ws: WebSocketPtr, context: ContextId, peer: u8, tls: ClientTlsPtr, chain_verified: bool, name_ptr: ([*]const u8!)?, name_len: usize): bool;
    fn Bun__WebSocket__serverIdentity(ws: WebSocketPtr, peer: u8, ssl: SslPtr, name_ptr: ([*]const u8!)?, name_len: usize): u8;
    fn Bun__WebSocket__didConnectWithTunnel(ws: WebSocketPtr, tunnel: TunnelPtr, remain_ptr: ([*]const u8!)?, remain_len: usize, has_deflate: bool, deflate: DeflateParams);
    fn Bun__WebSocket__didConnect(ws: WebSocketPtr, client: WebSocketClientPtr, has_deflate: bool, deflate: DeflateParams);
    fn Bun__WebSocketClient__init(is_ssl: bool, ws: WebSocketPtr, groups: *!?, sock: SocketPtr, remain_ptr: ([*]const u8!)?, remain_len: usize, has_deflate: bool, deflate: DeflateParams, ssl_ctx: SslCtxHandle, host_ptr: ([*]const u8!)?, host_len: usize): WebSocketClientPtr;
    fn Bun__WebSocketClient__reportCloseError(client: WebSocketClientPtr, sock: SocketPtr, is_ssl: bool, code: i32);
    fn Bun__WebSocketClient__reportTlsError(client: WebSocketClientPtr, ssl_error: *const UsBunVerifyError!);
    fn Bun__WebSocketClient__deref(client: WebSocketClientPtr);
    fn Bun__UsBunVerifyError__codeBytes(ssl_error: *const UsBunVerifyError!, out: *RawSlice!);
    fn Bun__UsBunVerifyError__reasonBytes(ssl_error: *const UsBunVerifyError!, out: *RawSlice!);
}

/// Deterministic RAII wrapper for `RawOwnedBytes`.
pub struct OwnedBytes {
    ptr: ([*]u8!)? = null,
    len: usize = 0,
    static fn empty(): OwnedBytes { return OwnedBytes{ ptr: null, len: 0 }; }
    static fn fromRaw(raw: RawOwnedBytes): OwnedBytes { return OwnedBytes{ ptr: raw.ptr, len: raw.len }; }
    static fn cloneSlice(s: []const u8): OwnedBytes {
        if (s.len == 0) return OwnedBytes.empty();
        const raw = unsafe { Bun__OwnedBytes__clone(s.ptr, s.len) };
        return OwnedBytes.fromRaw(raw);
    }
    fn asSlice(): []const u8 {
        if (_.len == 0) return "";
        if (p := _.ptr) { return unsafe { p[0.._.len] }; }
        return "";
    }
    fn isEmpty(): bool { return _.len == 0; }
    fn clear(*_) {
        if (p := _.ptr) {
            const n = _.len;
            _.ptr = null;
            _.len = 0;
            unsafe { Bun__OwnedBytes__free(p, n); }
        }
    }
    ~init() { _.clear(); }
}

/// Deterministic RAII wrapper for `Vec<u8>`.
pub struct OwnedByteVec {
    handle: ByteVecHandle = null,
    static fn empty(): OwnedByteVec { return OwnedByteVec{ handle: null }; }
    static fn create(): OwnedByteVec { return OwnedByteVec{ handle: unsafe { Bun__ByteVec__create() } }; }
    static fn fromRaw(h: ByteVecHandle): OwnedByteVec { return OwnedByteVec{ handle: h }; }
    static fn cloneFromSlice(s: []const u8): OwnedByteVec { return OwnedByteVec{ handle: unsafe { Bun__ByteVec__cloneFromSlice(s.ptr, s.len) } }; }
    fn len(): usize {
        if (_.handle == null) return 0;
        return unsafe { Bun__ByteVec__len(_.handle) };
    }
    fn isEmpty(): bool { return _.len() == 0; }
    fn asSlice(): []const u8 {
        if (_.handle == null) return "";
        const n = unsafe { Bun__ByteVec__len(_.handle) };
        if (n == 0) return "";
        const p_opt = unsafe { Bun__ByteVec__ptr(_.handle) };
        if (p := p_opt) { return unsafe { p[0..n] }; }
        return "";
    }
    fn appendSlice(*_, s: []const u8) {
        if (s.len == 0) return;
        if (_.handle == null) { _.handle = unsafe { Bun__ByteVec__create() }; }
        unsafe { Bun__ByteVec__appendSlice(_.handle, s.ptr, s.len); }
    }
    fn appendByte(*_, b: u8) {
        if (_.handle == null) { _.handle = unsafe { Bun__ByteVec__create() }; }
        unsafe { Bun__ByteVec__appendByte(_.handle, b); }
    }
    fn truncate(*_, n: usize) {
        if (_.handle == null) return;
        unsafe { Bun__ByteVec__truncate(_.handle, n); }
    }
    fn releaseRaw(*_): ByteVecHandle {
        const h = _.handle;
        _.handle = null;
        return h;
    }
    fn clear(*_) {
        if (h := _.handle) {
            _.handle = null;
            unsafe { Bun__ByteVec__destroy(h); }
        }
    }
    ~init() { _.clear(); }
}

/// Deterministic RAII wrapper for `OwnedSslCtx`.
pub struct OwnedSslCtx {
    handle: SslCtxHandle = null,
    static fn empty(): OwnedSslCtx { return OwnedSslCtx{ handle: null }; }
    static fn fromRaw(h: SslCtxHandle): OwnedSslCtx { return OwnedSslCtx{ handle: h }; }
    fn isPresent(): bool { return _.handle != null; }
    fn cloneRef(): OwnedSslCtx {
        if (_.handle == null) return OwnedSslCtx.empty();
        return OwnedSslCtx{ handle: unsafe { Bun__SslCtx__clone(_.handle) } };
    }
    fn releaseRaw(*_): SslCtxHandle {
        const h = _.handle;
        _.handle = null;
        return h;
    }
    fn clear(*_) {
        if (h := _.handle) {
            _.handle = null;
            unsafe { Bun__SslCtx__drop(h); }
        }
    }
    ~init() { _.clear(); }
}

/// Deterministic RAII wrapper for `RefPtr<WebSocketProxyTunnel>`.
pub struct TunnelGuard {
    ptr: TunnelPtr = null,
    static fn fromRaw(p: TunnelPtr): TunnelGuard { return TunnelGuard{ ptr: p }; }
    fn releaseRaw(*_): TunnelPtr {
        const p = _.ptr;
        _.ptr = null;
        return p;
    }
    ~init() {
        if (p := _.ptr) {
            _.ptr = null;
            unsafe { Bun__WebSocketProxyTunnel__deref(p); }
        }
    }
}

/// Deterministic RAII wrapper for `RefPtr<Client<false>>` (tunneled WebSocket).
pub struct TunneledClientGuard {
    ptr: WebSocketClientPtr = null,
    ~init() {
        if (p := _.ptr) {
            _.ptr = null;
            unsafe { Bun__WebSocketClient__deref(p); }
        }
    }
}

/// Deterministic RAII wrapper for `EventLoopScope`.
pub struct EventLoopScopeGuard {
    handle: EventLoopScopeHandle = null,
    static fn enter(vm: VirtualMachinePtr): EventLoopScopeGuard { return EventLoopScopeGuard{ handle: unsafe { Bun__VM__enterEventLoopScope(vm) } }; }
    static fn enterWithoutCheckpoint(vm: VirtualMachinePtr): EventLoopScopeGuard {
        return EventLoopScopeGuard{
            handle: unsafe { Bun__VM__enterEventLoopScopeWithoutCheckpoint(vm) },
        };
    }
    ~init() {
        if (h := _.handle) {
            _.handle = null;
            unsafe { Bun__EventLoopScope__exit(h); }
        }
    }
}

/// Opening-handshake timeout in seconds. 0 disables.
pub fn handshakeTimeoutSeconds(): u32 {
    let has_env = false;
    let seconds: u64 = 0;
    unsafe { Bun__Env__wsHandshakeTimeout(&has_env, &seconds); }
    if (!has_env) return 120;
    if (seconds > (U32_MAX as u64)) return U32_MAX;
    return seconds as u32;
}

/// Max raw size of a response head. `--max-http-header-size` only counts header names, values and
/// the status text (like llhttp), so allow 1 KiB extra for separators and line endings.
pub fn maxResponseHeadLen(): usize {
    const base = unsafe { Bun__Http__maxHttpHeaderSize() };
    if (base > USIZE_MAX - 1024) return USIZE_MAX;
    return base + 1024;
}

fn asciiLower(b: u8): u8 { if (b >= 'A' && b <= 'Z') return b + 32; return b; }

fn eqlAsciiIgnoreCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) { if (asciiLower(a[i]) != asciiLower(b[i])) return false; }
    return true;
}

fn eqlBytes(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) { if (a[i] != b[i]) return false; }
    return true;
}

fn trimSpacesTabs(s: []const u8): []const u8 {
    let start: usize = 0;
    let end: usize = s.len;
    while (start < end && (s[start] == ' ' || s[start] == '\t')) : (start += 1) {}
    while (end > start && (s[end - 1] == ' ' || s[end - 1] == '\t')) : (end -= 1) {}
    return s[start..end];
}

fn parseWindowBits(val: []const u8): u8? {
    if (val.len == 0 || val.len > 2) return null;
    let acc: u16 = 0;
    let i: usize = 0;
    while (i < val.len) : (i += 1) {
        const ch = val[i];
        if (ch < '0' || ch > '9') return null;
        acc = acc * 10 + ((ch - '0') as u16);
    }
    if (acc < 8 || acc > 15) return null;
    return acc as u8;
}

/// Matches node:http's (and so `ws`'s) definition of an upgrade response: status 101, a non-empty
/// `Upgrade` header, and `upgrade` listed in `Connection`. The result is passed to ws.ts.
pub fn isUpgradeResponse(resp: ResponseHandle): bool {
    let has_upgrade = false;
    let connection_has_upgrade = false;
    const count = unsafe { Bun__Response__headerCount(resp) };
    let i: usize = 0;
    while (i < count) : (i += 1) {
        let pair = HeaderSlicePair{};
        unsafe { Bun__Response__headerAt(resp, i, &pair); }
        const name = pair.name.asSlice();
        const val = pair.value.asSlice();
        if (eqlAsciiIgnoreCase(name, "upgrade")) {
            if (val.len > 0) has_upgrade = true;
        } else if (eqlAsciiIgnoreCase(name, "connection")) {
            const tok = "upgrade";
            if (unsafe { Bun__Http__headerHasToken(val.ptr, val.len, tok.ptr, tok.len) }) { connection_has_upgrade = true; }
        }
    }
    const status_code = unsafe { Bun__Response__statusCode(resp) };
    return status_code == 101 && has_upgrade && connection_has_upgrade;
}

pub enum ResponseBodyKind: u8 {
    Length = 0,
    Chunked = 1,
    UntilClose = 2,
}

/// Remaining body of a non-upgrade response, framed per RFC 9112 §6.3.
pub struct ResponseBody {
    kind: ResponseBodyKind = ResponseBodyKind.UntilClose,
    remaining: u64 = 0,
    chunked: ChunkedDecoderHandle = null,
    static fn lengthZero(): ResponseBody { return ResponseBody{ kind: ResponseBodyKind.Length, remaining: 0, chunked: null }; }
    static fn untilClose(): ResponseBody { return ResponseBody{ kind: ResponseBodyKind.UntilClose, remaining: 0, chunked: null }; }
    static fn fromResponse(resp: ResponseHandle): ResponseBody {
        const status_code = unsafe { Bun__Response__statusCode(resp) };
        if (status_code == 101 || status_code == 204 || status_code == 304) { return ResponseBody.lengthZero(); }
        let has_te = false;
        let te_val: u8 = 0;
        let has_cl = false;
        let cl_val: u64 = 0;
        const count = unsafe { Bun__Response__headerCount(resp) };
        let i: usize = 0;
        while (i < count) : (i += 1) {
            let pair = HeaderSlicePair{};
            unsafe { Bun__Response__headerAt(resp, i, &pair); }
            const name = pair.name.asSlice();
            const val = pair.value.asSlice();
            if (eqlAsciiIgnoreCase(name, "transfer-encoding")) {
                if (!has_te) { has_te = true; te_val = 0; }
                if (!unsafe { Bun__Http__foldTransferEncoding(val.ptr, val.len, &te_val) }) { return ResponseBody.untilClose(); }
            } else if (eqlAsciiIgnoreCase(name, "content-length")) {
                let parsed: u64 = 0;
                if (unsafe { Bun__Http__parseContentLengthStrict(val.ptr, val.len, &parsed) }) {
                    has_cl = true;
                    cl_val = parsed;
                } else { has_cl = false; }
            }
        }
        if (has_te) {
            if (te_val == 1) {
                return ResponseBody{
                    kind: ResponseBodyKind.Chunked,
                    remaining: 0,
                    chunked: unsafe { Bun__ChunkedDecoder__create() },
                };
            }
            return ResponseBody.untilClose();
        }
        if (has_cl) { return ResponseBody{ kind: ResponseBodyKind.Length, remaining: cl_val, chunked: null }; }
        return ResponseBody.untilClose();
    }
    /// Strips `data` down to body bytes. Returns true once the body has ended.
    fn decode(*_, data: *OwnedByteVec): bool {
        if (_.kind == ResponseBodyKind.Length) {
            let max_take: usize = USIZE_MAX;
            if (_.remaining < (USIZE_MAX as u64)) { max_take = _.remaining as usize; }
            if (data.len() > max_take) { data.truncate(max_take); }
            const taken = data.len() as u64;
            if (taken >= _.remaining) {
                _.remaining = 0;
            } else { _.remaining = _.remaining - taken; }
            return _.remaining == 0;
        }
        if (_.kind == ResponseBodyKind.Chunked) {
            let encoded = OwnedByteVec.fromRaw(data.releaseRaw());
            let decoded = OwnedByteVec.create();
            let finished = false;
            const src = encoded.asSlice();
            const ok = unsafe {
                Bun__ChunkedDecoder__decode(_.chunked, src.ptr, src.len, decoded.handle, &finished)
            };
            data.* = move decoded;
            if (!ok) {
                // Stop here and leave the body incomplete.
                return true;
            }
            if (finished) { _.resetToLengthZero(); return true; }
            return false;
        }
        return false;
    }
    fn resetToLengthZero(*_) {
        if (c := _.chunked) {
            _.chunked = null;
            unsafe { Bun__ChunkedDecoder__destroy(c); }
        }
        _.kind = ResponseBodyKind.Length;
        _.remaining = 0;
    }
    /// Whether the body counts as fully received if the peer closes the connection now.
    fn isComplete(): bool { if (_.kind == ResponseBodyKind.UntilClose) return true; return _.kind == ResponseBodyKind.Length && _.remaining == 0; }
    ~init() {
        if (c := _.chunked) {
            _.chunked = null;
            unsafe { Bun__ChunkedDecoder__destroy(c); }
        }
    }
}

/// Iterator over comma-separated header values (matching `HeaderValueIterator`).
pub struct HeaderTokenIter {
    src: []const u8 = "",
    pos: usize = 0,
    static fn create(src: []const u8): HeaderTokenIter { return HeaderTokenIter{ src: src, pos: 0 }; }
    fn next(*_): ([]const u8)? {
        while (_.pos < _.src.len) {
            let start = _.pos;
            while (_.pos < _.src.len && _.src[_.pos] != ',') : (_.pos += 1) {}
            const seg = trimSpacesTabs(_.src[start.._.pos]);
            if (_.pos < _.src.len && _.src[_.pos] == ',') { _.pos += 1; }
            if (seg.len > 0) return seg;
        }
        return null;
    }
}

pub struct BuildRequestResult {
    body: OwnedByteVec = OwnedByteVec{},
    expected_accept: [28]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
}

fn writeHeaderLine(buf: *OwnedByteVec, name: []const u8, value: []const u8) {
    buf.appendSlice(name);
    buf.appendSlice(": ");
    buf.appendSlice(value);
    buf.appendSlice("\r\n");
}

fn isReservedUpgradeHeader(name: []const u8): bool {
    return eqlAsciiIgnoreCase(name, "host")
        || eqlAsciiIgnoreCase(name, "connection")
        || eqlAsciiIgnoreCase(name, "upgrade")
        || eqlAsciiIgnoreCase(name, "sec-websocket-version")
        || eqlAsciiIgnoreCase(name, "sec-websocket-extensions")
        || eqlAsciiIgnoreCase(name, "sec-websocket-key")
        || eqlAsciiIgnoreCase(name, "sec-websocket-protocol");
}

pub fn buildRequestBody(vm: VirtualMachinePtr, request: RequestHandle, protocols: []const u8): BuildRequestResult {
    const extra_headers = unsafe { Bun__WsRequest__headers(request) };
    let encoded_buf: [24]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
    let key_slice: []const u8 = "";
    let user_key = RawSlice{};
    const key_hdr = "sec-websocket-key";
    if (unsafe { Bun__Headers__get(extra_headers, key_hdr.ptr, key_hdr.len, &user_key) }) {
        const candidate = user_key.asSlice();
        if (unsafe { Bun__Base64__isValid16ByteKey(candidate.ptr, candidate.len) }) { key_slice = candidate; }
    }
    if (key_slice.len == 0) {
        let entropy: [16]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
        unsafe { Bun__VM__fillEntropy16(vm, &entropy[0]); Bun__Base64__encode16To24(&entropy[0], &encoded_buf[0]); }
        key_slice = encoded_buf[0..24];
    }
    // Compute expected Sec-WebSocket-Accept per RFC 6455 §4.2.2
    let expected_accept: [28]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
    unsafe { Bun__WebSocket__computeAcceptValue(key_slice.ptr, key_slice.len, &expected_accept[0]); }
    let body = OwnedByteVec.create();
    body.appendSlice("GET ");
    let resource_raw = RawSlice{};
    unsafe { Bun__WsRequest__resource(request, &resource_raw); }
    body.appendSlice(resource_raw.asSlice());
    body.appendSlice(" HTTP/1.1\r\n");
    let user_host = RawSlice{};
    const host_hdr = "host";
    if (unsafe { Bun__Headers__get(extra_headers, host_hdr.ptr, host_hdr.len, &user_host) }) {
        writeHeaderLine(*body, "Host", user_host.asSlice());
    } else {
        let host_raw = RawSlice{};
        unsafe { Bun__WsRequest__host(request, &host_raw); }
        const scheme_raw = unsafe { Bun__WsRequest__scheme(request) };
        const default_port: u16 = if (scheme_raw == 1) 443 else 80;
        const port = unsafe { Bun__WsRequest__port(request) };
        const host_s = host_raw.asSlice();
        unsafe { Bun__Http__writeHostHeader(body.handle, default_port, host_s.ptr, host_s.len, port); }
    }
    body.appendSlice("Connection: Upgrade\r\nUpgrade: websocket\r\nSec-WebSocket-Version: 13\r\n");
    let ext_raw = RawSlice{};
    if (unsafe { Bun__WsRequest__extensions(request, &ext_raw) }) { writeHeaderLine(*body, "Sec-WebSocket-Extensions", ext_raw.asSlice()); }
    writeHeaderLine(*body, "Sec-WebSocket-Key", key_slice);
    if (protocols.len > 0) { writeHeaderLine(*body, "Sec-WebSocket-Protocol", protocols); }
    // Add Authorization header from URL credentials if user didn't provide one
    let auth_raw = RawSlice{};
    if (unsafe { Bun__WsRequest__authorization(request, &auth_raw) }) {
        let existing_auth = RawSlice{};
        const auth_hdr = "authorization";
        if (!unsafe { Bun__Headers__get(extra_headers, auth_hdr.ptr, auth_hdr.len, &existing_auth) }) { writeHeaderLine(*body, "Authorization", auth_raw.asSlice()); }
    }
    const hdr_count = unsafe { Bun__Headers__count(extra_headers) };
    let idx: usize = 0;
    while (idx < hdr_count) : (idx += 1) {
        let entry = HeaderSlicePair{};
        unsafe { Bun__Headers__entryAt(extra_headers, idx, &entry); }
        const name = entry.name.asSlice();
        if (isReservedUpgradeHeader(name)) continue;
        writeHeaderLine(*body, name, entry.value.asSlice());
    }
    body.appendSlice("\r\n");
    return BuildRequestResult{ body: move body, expected_accept: expected_accept };
}

/// Validates the server's response to the global `WebSocket`'s offer (`permessage-deflate; client_max_window_bits`)
/// and returns the negotiated params (RFC 7692 §7.1).
pub fn parseDeflateResponse(response: []const u8): DeflateParams? {
    let pos: usize = 0;
    let first_end: usize = 0;
    while (first_end < response.len && response[first_end] != ';') : (first_end += 1) {}
    const ext_name = trimSpacesTabs(response[0..first_end]);
    if (!eqlBytes(ext_name, "permessage-deflate")) { return null; }
    pos = first_end;
    if (pos < response.len && response[pos] == ';') { pos += 1; }
    let params = DeflateParams.defaultParams();
    let has_server_bits = false;
    let server_bits: u8 = 15;
    let has_client_bits = false;
    let client_bits: u8 = 15;
    while (pos < response.len) {
        let seg_end = pos;
        while (seg_end < response.len && response[seg_end] != ';') : (seg_end += 1) {}
        const part = trimSpacesTabs(response[pos..seg_end]);
        pos = seg_end;
        if (pos < response.len && response[pos] == ';') { pos += 1; }
        let eq_pos: usize = 0;
        let has_eq = false;
        while (eq_pos < part.len) : (eq_pos += 1) {
            if (part[eq_pos] == '=') { has_eq = true; break; }
        }
        if (has_eq) {
            const key = part[0..eq_pos];
            const val = part[(eq_pos + 1)..part.len];
            const bits_opt = parseWindowBits(val);
            if (bits := bits_opt) {
                if (eqlBytes(key, "server_max_window_bits") && !has_server_bits) {
                    has_server_bits = true;
                    server_bits = bits;
                } else if (eqlBytes(key, "client_max_window_bits") && !has_client_bits) {
                    has_client_bits = true;
                    client_bits = bits;
                } else { return null; }
            } else { return null; }
        } else {
            if (eqlBytes(part, "server_no_context_takeover") && params.server_no_context_takeover == 0) {
                params.server_no_context_takeover = 1;
            } else if (eqlBytes(part, "client_no_context_takeover") && params.client_no_context_takeover == 0) {
                params.client_no_context_takeover = 1;
            } else { return null; }
        }
    }
    if (has_server_bits) params.server_max_window_bits = server_bits;
    if (has_client_bits) params.client_max_window_bits = client_bits;
    return params;
}

fn socketErrnoName(code: i32): ([]const u8)? {
    let out = RawSlice{};
    if (unsafe { Bun__SocketGroup__errnoName(code, &out) }) { return out.asSlice(); }
    return null;
}

fn lastConnectErrorCode(): BunStringHandle {
    if (unsafe { Bun__Sys__isWindows() }) { return unsafe { Bun__BunString__empty() }; }
    const code = unsafe { Bun__Sys__lastErrno() };
    if (name := socketErrnoName(code)) { return unsafe { Bun__BunString__fromStatic(name.ptr, name.len) }; }
    return unsafe { Bun__BunString__empty() };
}

fn serverNameOf(cfg: SslConfigHandle): OwnedBytes {
    if (cfg == null) return OwnedBytes.empty();
    let raw = RawSlice{};
    if (!unsafe { Bun__SslConfig__serverName(cfg, &raw) }) { return OwnedBytes.empty(); }
    let stripped = RawSlice{};
    const s = raw.asSlice();
    unsafe { Bun__Http__stripIpv6Brackets(s.ptr, s.len, &stripped); }
    const clean = stripped.asSlice();
    if (clean.len == 0) return OwnedBytes.empty();
    return OwnedBytes.cloneSlice(clean);
}

fn validationErrorToCode(e: UpgradeValidationError): ErrorCode {
    if (e == error.InvalidWebsocketVersion) return ErrorCode.InvalidWebsocketVersion;
    if (e == error.MismatchClientProtocol) return ErrorCode.MismatchClientProtocol;
    if (e == error.UnsupportedExtension) return ErrorCode.UnsupportedExtension;
    if (e == error.MissingUpgradeHeader) return ErrorCode.MissingUpgradeHeader;
    if (e == error.MissingConnectionHeader) return ErrorCode.MissingConnectionHeader;
    if (e == error.MissingWebsocketAcceptHeader) return ErrorCode.MissingWebsocketAcceptHeader;
    if (e == error.MissingClientProtocol) return ErrorCode.MissingClientProtocol;
    if (e == error.InvalidConnectionHeader) return ErrorCode.InvalidConnectionHeader;
    if (e == error.InvalidUpgradeHeader) return ErrorCode.InvalidUpgradeHeader;
    return ErrorCode.MismatchWebsocketAcceptHeader;
}

/// WebSocket HTTP/HTTPS upgrade client. Handles both plain (`is_ssl = false`) and TLS (`is_ssl = true`).
pub struct HTTPClient {
    is_ssl: bool = false,
    tcp: SocketPtr = null,
    owner: WebSocketPtr = null,
    /// Owned request bytes. Freed via `clearInput`.
    input_body_buf: OwnedByteVec = OwnedByteVec{},
    /// Suffix length of unsent bytes in `input_body_buf`.
    to_send_len: usize = 0,
    response_parser: ResponseParserHandle = null,
    /// Created by the `ws` module, which runs its own handshake timer, validates the 101 itself,
    /// and reads the body of a non-upgrade response.
    ws_mode: bool = false,
    has_response_body: bool = false,
    response_body: ResponseBody = ResponseBody{},
    /// Hostname used for SNI and certificate verification: `tls.serverName`, or the URL's host.
    hostname: OwnedBytes = OwnedBytes{},
    context: ContextId = 0,
    poll_ref: KeepAlivePtr = null,
    state: State = State.Reading,
    subprotocols: StringSetHandle = null,
    /// Proxy state (null when not using proxy)
    proxy: ProxyHandle = null,
    /// TLS options (full SSLConfig for complete TLS customization)
    ssl_config: SslConfigHandle = null,
    /// `SslCtx` built from `ssl_config` when it carries a custom CA.
    secure: OwnedSslCtx = OwnedSslCtx{},
    /// Expected Sec-WebSocket-Accept value per RFC 6455 §4.2.2.
    expected_accept: [28]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
    /// False when opted out via `perMessageDeflate: false`.
    offered_deflate: bool = false,
    static fn typeName(is_ssl: bool): string { if (is_ssl) return HTTPS_UPGRADE_TYPE_NAME; return HTTP_UPGRADE_TYPE_NAME; }
    /// Initializes and connects an upgrade client for `websocket`.
    static fn connect(is_ssl: bool, client_out: *HTTPClient, client_raw: UpgradeClientPtr, websocket: WebSocketPtr, context: ContextId, request: RequestHandle): BunStringHandle? {
        const vm = unsafe { Bun__VM__get() };
        const has_proxy = unsafe { Bun__WsRequest__hasProxy(request) };
        const has_proxy_tls = has_proxy && unsafe { Bun__WsRequest__hasProxyTls(request) };
        const req_ssl_cfg = unsafe { Bun__WsRequest__sslConfig(request) };
        const proxy_tls_cfg = if (has_proxy_tls) unsafe { Bun__WsRequest__proxyTlsConfig(request) } else null;
        const server_name = serverNameOf(req_ssl_cfg);
        const proxy_server_name = serverNameOf(proxy_tls_cfg);
        // A user-supplied `Sec-WebSocket-Protocol` header overrides the `protocols` argument.
        const extra_headers = unsafe { Bun__WsRequest__headers(request) };
        let proto_raw = RawSlice{};
        const proto_hdr = "sec-websocket-protocol";
        if (!unsafe { Bun__Headers__get(extra_headers, proto_hdr.ptr, proto_hdr.len, &proto_raw) }) { unsafe { Bun__WsRequest__protocols(request, &proto_raw); } }
        const protocols = proto_raw.asSlice();
        let req_res = buildRequestBody(vm, request, protocols);
        let proxy_handle: ProxyHandle = null;
        let input_buf = OwnedByteVec.empty();
        if (has_proxy) {
            let connect_req = OwnedByteVec.create();
            let req_host = RawSlice{};
            unsafe { Bun__WsRequest__host(request, &req_host); }
            const req_host_s = req_host.asSlice();
            const req_port = unsafe { Bun__WsRequest__port(request) };
            let proxy_auth = RawSlice{};
            const has_pauth = unsafe { Bun__WsRequest__proxyAuth(request, &proxy_auth) };
            const pauth_s = if (has_pauth) proxy_auth.asSlice() else "";
            const proxy_headers = unsafe { Bun__WsRequest__proxyHeaders(request) };
            unsafe { Bun__Http__writeConnectRequest(connect_req.handle, req_host_s.ptr, req_host_s.len, req_port, pauth_s.ptr, pauth_s.len, proxy_headers); }
            const target_host = if (!server_name.isEmpty()) server_name.asSlice() else req_host_s;
            const scheme = unsafe { Bun__WsRequest__scheme(request) };
            proxy_handle = unsafe {
                Bun__WebSocketProxy__init(target_host.ptr, target_host.len, scheme, req_res.body.releaseRaw())
            };
            input_buf = move connect_req;
        } else { input_buf = move req_res.body; }
        const subprotocols = unsafe { Bun__StringSet__create() };
        let proto_iter = HeaderTokenIter.create(protocols);
        while (proto := proto_iter.next()) { unsafe { Bun__StringSet__insert(subprotocols, proto.ptr, proto.len); } }
        let display_host_raw = RawSlice{};
        let connect_port: u16 = 0;
        if (has_proxy) {
            unsafe { Bun__WsRequest__proxyHost(request, &display_host_raw); }
            connect_port = unsafe { Bun__WsRequest__proxyPort(request) };
        } else {
            unsafe { Bun__WsRequest__host(request, &display_host_raw); }
            connect_port = unsafe { Bun__WsRequest__port(request) };
        }
        const display_host = display_host_raw.asSlice();
        const group = unsafe { Bun__VM__wsUpgradeGroup(vm, context, is_ssl) };
        const socket_config = if (has_proxy_tls) proxy_tls_cfg else req_ssl_cfg;
        let secure = OwnedSslCtx.empty();
        if (is_ssl && socket_config != null && unsafe { Bun__SslConfig__requiresCustomRequestCtx(socket_config) }) {
            const ctx_h = unsafe { Bun__VM__sslCtxCacheGetOrCreateFromConfig(vm, socket_config) };
            if (ctx_h == null) {
                unsafe { Bun__StringSet__destroy(subprotocols); if (proxy_handle != null) Bun__WebSocketProxy__destroy(proxy_handle); }
                return unsafe { Bun__BunString__empty() };
            }
            secure = OwnedSslCtx.fromRaw(ctx_h);
        }
        let ssl_ctx = OwnedSslCtx.empty();
        if (is_ssl) {
            if (secure.isPresent()) {
                ssl_ctx = secure.cloneRef();
            } else { ssl_ctx = OwnedSslCtx.fromRaw(unsafe { Bun__VM__defaultClientSslCtx(vm) }); }
        }
        const poll_ref = unsafe { Bun__KeepAlive__create() };
        unsafe { Bun__KeepAlive__ref(poll_ref, Bun__VM__loopCtx(vm)); }
        let ext_check = RawSlice{};
        const offered_deflate = unsafe { Bun__WsRequest__extensions(request, &ext_check) };
        const owned_ssl_cfg = unsafe { Bun__WsRequest__takeSslConfig(request) };
        client_out.* = HTTPClient{
            is_ssl: is_ssl,
            tcp: null,
            owner: null,
            input_body_buf: move input_buf,
            to_send_len: 0,
            response_parser: unsafe { Bun__ResponseParser__create() },
            ws_mode: unsafe { Bun__WebSocket__isWsMode(websocket) },
            has_response_body: false,
            response_body: ResponseBody{},
            hostname: OwnedBytes.empty(),
            context: context,
            poll_ref: poll_ref,
            state: State.Reading,
            subprotocols: subprotocols,
            proxy: proxy_handle,
            ssl_config: owned_ssl_cfg,
            secure: move secure,
            expected_accept: req_res.expected_accept,
            offered_deflate: offered_deflate,
        };
        let unix_path_raw = RawSlice{};
        let connected = false;
        if (unsafe { Bun__WsRequest__unixSocketPath(request, &unix_path_raw) }) {
            const up = unix_path_raw.asSlice();
            connected = unsafe {
                Bun__SocketGroup__connectUnix(group, ssl_ctx.handle, up.ptr, up.len, client_raw)
            };
        } else {
            connected = unsafe {
                Bun__SocketGroup__connectHost(group, ssl_ctx.handle, display_host.ptr, display_host.len, connect_port as i32, client_raw)
            };
        }
        if (!connected) { return lastConnectErrorCode(); }
        unsafe { Bun__Analytics__incWebSocket(); }
        if (is_ssl) {
            const has_peer = if (has_proxy) !proxy_server_name.isEmpty() else !server_name.isEmpty();
            let sni: []const u8 = "";
            if (has_peer) {
                sni = if (has_proxy) proxy_server_name.asSlice() else server_name.asSlice();
            } else {
                let stripped = RawSlice{};
                unsafe { Bun__Http__stripIpv6Brackets(display_host.ptr, display_host.len, &stripped); }
                sni = stripped.asSlice();
            }
            if (sni.len > 0) { client_out.hostname = OwnedBytes.cloneSlice(sni); }
        }
        const timeout_secs = client_out.handshakeTimeout();
        unsafe { Bun__Socket__setTimeout(client_out.tcp, is_ssl, timeout_secs); }
        client_out.owner = websocket;
        return null;
    }
    /// Disabled for `ws`, which implements `handshakeTimeout` with its own timer.
    fn handshakeTimeout(): u32 { if (_.ws_mode) return 0; return handshakeTimeoutSeconds(); }
    /// Write unsent suffix of `input_body_buf` directly to `socket`.
    fn writePendingToSocket(*_, socket: SocketPtr): bool {
        let buf = OwnedByteVec.fromRaw(_.input_body_buf.releaseRaw());
        const buf_len = buf.len();
        const pending = if (_.to_send_len < buf_len) _.to_send_len else buf_len;
        const slice = buf.asSlice();
        const suffix = slice[(buf_len - pending)..buf_len];
        const wrote_raw = unsafe { Bun__Socket__write(socket, _.is_ssl, suffix.ptr, suffix.len) };
        if (wrote_raw < 0) {
            drop(buf);
            _.terminate(ErrorCode.FailedToWrite);
            return false;
        }
        const wrote = wrote_raw as usize;
        const clamped = if (wrote < pending) wrote else pending;
        _.to_send_len = pending - clamped;
        _.input_body_buf = move buf;
        return true;
    }
    /// Write unsent suffix of `input_body_buf` through the active proxy `tun`.
    fn writePendingToTunnel(*_, tun: TunnelPtr): bool {
        let buf = OwnedByteVec.fromRaw(_.input_body_buf.releaseRaw());
        const buf_len = buf.len();
        const pending = if (_.to_send_len < buf_len) _.to_send_len else buf_len;
        const slice = buf.asSlice();
        const suffix = slice[(buf_len - pending)..buf_len];
        let wrote: usize = 0;
        const ok = unsafe {
            Bun__WebSocketProxyTunnel__write(tun, suffix.ptr, suffix.len, &wrote)
        };
        if (!ok) {
            drop(buf);
            _.terminate(ErrorCode.FailedToWrite);
            return false;
        }
        const clamped = if (wrote < pending) wrote else pending;
        _.to_send_len = pending - clamped;
        _.input_body_buf = move buf;
        return true;
    }
    fn tunnel(): TunnelGuard? {
        if (_.proxy == null) return null;
        const ptr = unsafe { Bun__WebSocketProxy__getTunnelClone(_.proxy) };
        if (ptr == null) return null;
        return TunnelGuard.fromRaw(ptr);
    }
    fn tunneledWebsocket(): TunneledClientGuard? {
        const t_opt = _.tunnel();
        if (t := t_opt) {
            const ws_ptr = unsafe { Bun__WebSocketProxyTunnel__connectedWebsocket(t.ptr) };
            if (ws_ptr == null) return null;
            return TunneledClientGuard{ ptr: ws_ptr };
        }
        return null;
    }
    /// The caller holds a ref.
    fn cancel(*_) {
        _.clearData();
        _.owner = null;
        unsafe { Bun__Socket__close(_.tcp, _.is_ssl, 0); }
    }
    /// `system_code` becomes `error.code`; `detail` is appended to `error.message`.
    fn fail(*_, code: ErrorCode, system_code: BunStringHandle, detail: BunStringHandle) {
        const tcp = _.tcp;
        _.reportFailure(code, system_code, detail);
        // Graceful FIN close like Node's ws client.
        unsafe { Bun__Socket__close(tcp, _.is_ssl, 0); }
    }
    /// Notifies the owner at most once.
    fn reportFailure(*_, code: ErrorCode, system_code: BunStringHandle, detail: BunStringHandle) {
        if (ws := _.owner) {
            _.owner = null;
            if (_.has_response_body) {
                const aborted = code == ErrorCode.Timeout || !_.response_body.isComplete();
                const has_sys = !unsafe { Bun__BunString__isEmpty(system_code) };
                _.has_response_body = false;
                _.response_body = ResponseBody{};
                unsafe {
                    Bun__BunString__deref(system_code);
                    Bun__BunString__deref(detail);
                    Bun__WebSocket__didEndResponseBody(ws, aborted, has_sys);
                }
            } else { unsafe { Bun__WebSocket__didFail(ws, code as u8, 0, system_code, detail); } }
        } else { unsafe { Bun__BunString__deref(system_code); Bun__BunString__deref(detail); } }
    }
    fn handleClose(*_, socket: SocketPtr, code: i32) {
        const tws_opt = _.tunneledWebsocket();
        if (tws := tws_opt) { unsafe { Bun__WebSocketClient__reportCloseError(tws.ptr, socket, _.is_ssl, code); } }
        _.clearData();
        let sys_code = unsafe { Bun__BunString__empty() };
        let detail = unsafe { Bun__BunString__empty() };
        if (code > 2) {
            if (name := socketErrnoName(code)) {
                unsafe { Bun__BunString__deref(sys_code); Bun__BunString__deref(detail); }
                sys_code = unsafe { Bun__BunString__fromStatic(name.ptr, name.len) };
                detail = unsafe { Bun__BunString__formatReadErrno(name.ptr, name.len) };
            }
        }
        _.reportFailure(ErrorCode.Ended, sys_code, detail);
    }
    fn terminate(*_, code: ErrorCode) {
        const empty1 = unsafe { Bun__BunString__empty() };
        const empty2 = unsafe { Bun__BunString__empty() };
        _.fail(code, empty1, empty2);
    }
    /// `completed`: the TLS handshake succeeded but `acceptsTlsPeer` rejected the peer.
    fn failTls(*_, ssl_error: UsBunVerifyError, completed: bool) {
        let code_str: BunStringHandle = null;
        let reason_str: BunStringHandle = null;
        if (completed && ssl_error.error_no == 0) {
            const c = "ERR_TLS_CERT_ALTNAME_INVALID";
            const r = "Hostname/IP does not match certificate's altnames";
            code_str = unsafe { Bun__BunString__fromStatic(c.ptr, c.len) };
            reason_str = unsafe { Bun__BunString__fromStatic(r.ptr, r.len) };
        } else {
            let c_raw = RawSlice{};
            let r_raw = RawSlice{};
            unsafe { Bun__UsBunVerifyError__codeBytes(&ssl_error, &c_raw); Bun__UsBunVerifyError__reasonBytes(&ssl_error, &r_raw); }
            const cs = c_raw.asSlice();
            const rs = r_raw.asSlice();
            code_str = unsafe { Bun__BunString__cloneUtf8(cs.ptr, cs.len) };
            reason_str = unsafe { Bun__BunString__cloneUtf8(rs.ptr, rs.len) };
        }
        _.fail(ErrorCode.TlsHandshakeFailed, code_str, reason_str);
    }
    fn handleHandshake(*_, socket: SocketPtr, success: i32, ssl_error: UsBunVerifyError) {
        if (success == 1) {
            const ws = _.owner;
            if (ws == null) return;
            // Move hostname out while `acceptsTlsPeer` runs because `checkServerIdentity` may close the WebSocket.
            const saved_hostname = move _.hostname;
            _.hostname = OwnedBytes.empty();
            let fallback_name = OwnedBytes.empty();
            let name_slice = saved_hostname.asSlice();
            if (name_slice.len == 0) {
                fallback_name = OwnedBytes.fromRaw(unsafe { Bun__Socket__servername(socket, _.is_ssl) });
                name_slice = fallback_name.asSlice();
            }
            const peer = _.tlsPeer();
            const accepted = unsafe {
                Bun__WebSocket__acceptsTlsPeerSocket(ws, _.context, peer as u8, socket, _.is_ssl, ssl_error.error_no == 0, name_slice.ptr, name_slice.len)
            };
            if (_.owner == null) return;
            _.hostname = move saved_hostname;
            if (!accepted) {
                _.failTls(ssl_error, true);
            } else if (_.proxy == null) { _.reportRequest(); }
        } else {
            const tws_opt = _.tunneledWebsocket();
            if (tws := tws_opt) { unsafe { Bun__WebSocketClient__reportTlsError(tws.ptr, &ssl_error); } }
            _.failTls(ssl_error, false);
        }
    }
    /// The name check inside the handshake. See `WebSocket::server_identity`.
    fn serverIdentity(ssl: SslPtr): ServerIdentity {
        const ws = _.owner;
        if (ws == null) return ServerIdentity.Unchecked;
        let fallback_name = OwnedBytes.empty();
        let name_slice = _.hostname.asSlice();
        if (name_slice.len == 0) {
            fallback_name = OwnedBytes.fromRaw(unsafe { Bun__Ssl__servername(ssl) });
            name_slice = fallback_name.asSlice();
        }
        const peer = _.tlsPeer();
        const res = unsafe {
            Bun__WebSocket__serverIdentity(ws, peer as u8, ssl, name_slice.ptr, name_slice.len)
        };
        if (res == 1) return ServerIdentity.Matched;
        if (res == 2) return ServerIdentity.Rejected;
        return ServerIdentity.Unchecked;
    }
    /// Through a proxy this socket's peer is the proxy. The tunnel handshakes with the target.
    fn tlsPeer(): TlsPeer { if (_.proxy != null) return TlsPeer.Proxy; return TlsPeer.Target; }
    /// `serverIdentity` for the tunnel, whose peer is the target.
    fn tunnelServerIdentity(ssl: SslPtr, hostname: []const u8): ServerIdentity {
        const ws = _.owner;
        if (ws == null) return ServerIdentity.Unchecked;
        const res = unsafe {
            Bun__WebSocket__serverIdentity(ws, TlsPeer.Target as u8, ssl, hostname.ptr, hostname.len)
        };
        if (res == 1) return ServerIdentity.Matched;
        if (res == 2) return ServerIdentity.Rejected;
        return ServerIdentity.Unchecked;
    }
    /// `acceptsTlsPeer` for the tunnel, whose peer is the target.
    fn acceptsTunnelPeer(tls: ClientTlsPtr, chain_verified: bool, hostname: []const u8): bool {
        const ws = _.owner;
        if (ws == null) return false;
        return unsafe {
            Bun__WebSocket__acceptsTlsPeerClientTls(ws, _.context, TlsPeer.Target as u8, tls, chain_verified, hostname.ptr, hostname.len)
        };
    }
    fn handleOpen(*_, socket: SocketPtr) {
        // Re-arm timeout after `us_internal_socket_after_open` zeroes it.
        unsafe { Bun__Socket__setTimeout(socket, _.is_ssl, _.handshakeTimeout()); }
        if (_.is_ssl) {
            const host_s = _.hostname.asSlice();
            if (host_s.len > 0) {
                if (unsafe { Bun__IpAddress__isIpHost(host_s.ptr, host_s.len) }) {
                    unsafe { Bun__Socket__configureHttpClientH1(socket, true, null, 0); }
                } else { unsafe { Bun__Socket__configureHttpClientH1(socket, true, host_s.ptr, host_s.len); } }
            }
            if (ws := _.owner) {
                const peer = _.tlsPeer();
                if (unsafe { Bun__WebSocket__rejectUnauthorized(ws, peer as u8) }) { unsafe { Bun__Socket__setInlineReject(socket, true); } }
            }
        }
        if (_.proxy != null) {
            _.state = State.ProxyHandshake;
        } else if (!_.is_ssl) { _.reportRequest(); }
        _.to_send_len = _.input_body_buf.len();
        * = _.writePendingToSocket(socket);
    }
    /// `input_body_buf` is the upgrade request, and the way to the server is open.
    fn reportRequest() {
        if (ws := _.owner) {
            const req_slice = _.input_body_buf.asSlice();
            const tcp_sock = unsafe { Bun__Socket__toTcp(_.tcp) };
            unsafe { Bun__WebSocket__willSendRequest(ws, req_slice.ptr, req_slice.len, tcp_sock); }
        }
    }
    fn isSameSocket(socket: SocketPtr): bool {
        const a = unsafe { Bun__Socket__nativeHandle(socket, _.is_ssl) };
        const b = unsafe { Bun__Socket__nativeHandle(_.tcp, _.is_ssl) };
        return a == b;
    }
    fn feedResponseHead(*_, data: []const u8, out_resp: *ResponseHandle, out_rest: *RawSlice): bool {
        const cap = maxResponseHeadLen();
        const max_len: u32 = if (cap > (U32_MAX as usize)) U32_MAX else (cap as u32);
        const options = HeadOptionsRaw{ max_len: max_len, max_headers: USIZE_MAX, max_interim_len: cap, spare_capacity: 0 };
        let resp: ResponseHandle = null;
        let rest = RawSlice{};
        const status = unsafe {
            Bun__ResponseParser__feed(_.response_parser, data.ptr, data.len, &options, &resp, &rest)
        };
        if (status == 1) {
            out_resp.* = resp;
            out_rest.* = rest;
            return true;
        }
        if (status == -2) { _.terminate(ErrorCode.ResponseHeadersTooLarge); return false; }
        if (status < 0) { _.terminate(ErrorCode.InvalidResponse); return false; }
        return false;
    }
    fn handleData(*_, self_raw: UpgradeClientPtr, socket: SocketPtr, data: []const u8) {
        // For tunnel mode after successful upgrade, forward all data to the tunnel.
        if (_.state == State.Done) {
            const t_opt = _.tunnel();
            if (t := t_opt) { unsafe { Bun__WebSocketProxyTunnel__receive(t.ptr, data.ptr, data.len); } }
            return;
        }
        if (_.owner == null) {
            _.state = State.Failed;
            _.clearData();
            unsafe { Bun__Socket__close(socket, _.is_ssl, 1); }
            return;
        }
        if (_.state == State.ProxyHandshake) { _.handleProxyResponse(self_raw, socket, data); return; }
        const t_opt = _.tunnel();
        if (t := t_opt) {
            unsafe { Bun__WebSocketProxyTunnel__receive(t.ptr, data.ptr, data.len); }
            return;
        }
        _.handleUpgradeResponseData(self_raw, data);
    }
    fn handleUpgradeResponseData(*_, self_raw: UpgradeClientPtr, data: []const u8) {
        if (_.has_response_body) { _.handleResponseBody(data); return; }
        let resp: ResponseHandle = null;
        let rest = RawSlice{};
        if (_.feedResponseHead(data, *resp, *rest)) { _.processWebsocketUpgradeResponse(self_raw, resp, rest.asSlice()); }
    }
    fn processWebsocketUpgradeResponse(*_, self_raw: UpgradeClientPtr, resp: ResponseHandle, rest: []const u8) {
        const ws = _.owner;
        if (ws == null) { _.terminate(ErrorCode.Cancel); return; }
        const vm = unsafe { Bun__VM__get() };
        const status_code = unsafe { Bun__Response__statusCode(resp) };
        const is_101 = status_code == 101;
        const should_read_body = _.ws_mode && !isUpgradeResponse(resp);
        if (should_read_body) {
            _.response_body = ResponseBody.fromResponse(resp);
            _.has_response_body = true;
            const scope = EventLoopScopeGuard.enter(vm);
            * = scope;
            let dummy_verdict = HandshakeVerdict{};
            unsafe { Bun__WebSocket__didReceiveHandshakeResponse(ws, resp, false, null, 0, &dummy_verdict); }
            _.handleResponseBody(rest);
            return;
        }
        let verdict = HandshakeVerdict{};
        if (is_101) {
            const scope = EventLoopScopeGuard.enterWithoutCheckpoint(vm);
            * = scope;
            unsafe { Bun__WebSocket__didReceiveHandshakeResponse(ws, resp, true, null, 0, &verdict); }
        } else { unsafe { Bun__WebSocket__didReceiveHandshakeResponse(ws, resp, true, rest.ptr, rest.len, &verdict); } }
        if (_.owner == null) {
            const drain = EventLoopScopeGuard.enter(vm);
            * = drain;
            return;
        }
        let has_deflate = false;
        let deflate_params = DeflateParams.defaultParams();
        if (_.ws_mode) {
            if (verdict.kind != 1) {
                _.response_body = ResponseBody.untilClose();
                _.has_response_body = true;
                const drain = EventLoopScopeGuard.enter(vm);
                * = drain;
                return;
            }
            has_deflate = verdict.has_deflate;
            deflate_params = verdict.deflate;
        } else if (!is_101) {
            const empty_sys = unsafe { Bun__BunString__empty() };
            const status_str = unsafe { Bun__BunString__formatU16(status_code) };
            _.fail(ErrorCode.Expected101StatusCode, empty_sys, status_str);
            return;
        } else {
            const validated = _.validateUpgrade(resp) catch |e| {
                _.terminate(validationErrorToCode(e));
                return;
            };
            if (dp := validated) { has_deflate = true; deflate_params = dp; }
        }
        _.completeUpgrade(self_raw, has_deflate, deflate_params, rest);
    }
    fn handleResponseBody(*_, data: []const u8) {
        if (!_.has_response_body) return;
        const ws = _.owner;
        if (ws == null) return;
        let chunk = OwnedByteVec.cloneFromSlice(data);
        const ended = _.response_body.decode(*chunk);
        if (!unsafe { Bun__WebSocket__isPaused(ws) }) { unsafe { Bun__Socket__setTimeout(_.tcp, _.is_ssl, handshakeTimeoutSeconds()); } }
        if (!chunk.isEmpty()) {
            const s = chunk.asSlice();
            unsafe { Bun__WebSocket__didReceiveResponseBody(ws, s.ptr, s.len); }
        }
        if (ended) { _.terminate(ErrorCode.Ended); }
    }
    /// `pause()` / `resume()` while CONNECTING only apply to a non-upgrade response's body.
    fn setPaused(*_, paused: bool) {
        if (!_.has_response_body) return;
        const vm = unsafe { Bun__VM__get() };
        const loop_ctx = unsafe { Bun__VM__loopCtx(vm) };
        if (paused) {
            unsafe {
                Bun__Socket__setTimeout(_.tcp, _.is_ssl, 0);
                Bun__KeepAlive__unref(_.poll_ref, loop_ctx);
                Bun__Socket__pauseStream(_.tcp, _.is_ssl);
            }
        } else {
            unsafe {
                Bun__Socket__setTimeout(_.tcp, _.is_ssl, handshakeTimeoutSeconds());
                Bun__KeepAlive__ref(_.poll_ref, loop_ctx);
                Bun__Socket__resumeStream(_.tcp, _.is_ssl);
            }
        }
    }
    fn handleProxyResponse(*_, self_raw: UpgradeClientPtr, socket: SocketPtr, data: []const u8) {
        let resp: ResponseHandle = null;
        let remain = RawSlice{};
        if (_.feedResponseHead(data, *resp, *remain)) { _.processProxyResponse(self_raw, socket, resp, remain.asSlice()); }
    }
    fn processProxyResponse(*_, self_raw: UpgradeClientPtr, socket: SocketPtr, resp: ResponseHandle, remain_buf: []const u8) {
        const status_code = unsafe { Bun__Response__statusCode(resp) };
        if (!unsafe { Bun__Http__isSuccessfulConnectStatus(status_code) }) {
            const code = if (status_code == 407) ErrorCode.ProxyAuthenticationRequired else ErrorCode.ProxyConnectFailed;
            let status_line = OwnedByteVec.create();
            unsafe { Bun__ByteVec__appendU16(status_line.handle, status_code); }
            let status_text = RawSlice{};
            unsafe { Bun__Response__statusText(resp, &status_text); }
            const st = status_text.asSlice();
            if (st.len > 0) { status_line.appendByte(' '); status_line.appendSlice(st); }
            const sl = status_line.asSlice();
            const detail = unsafe { Bun__BunString__cloneLatin1(sl.ptr, sl.len) };
            const empty_sys = unsafe { Bun__BunString__empty() };
            _.fail(code, empty_sys, detail);
            return;
        }
        if (_.proxy == null) { _.terminate(ErrorCode.ProxyTunnelFailed); return; }
        if (unsafe { Bun__WebSocketProxy__isTargetHttps(_.proxy) }) { _.startProxyTlsHandshake(self_raw, remain_buf); return; }
        // For ws:// through proxy, send the WebSocket upgrade request.
        const req_buf = OwnedByteVec.fromRaw(unsafe { Bun__WebSocketProxy__takeRequestBuf(_.proxy) });
        _.state = State.Reading;
        _.to_send_len = req_buf.len();
        _.input_body_buf = move req_buf;
        _.reportRequest();
        if (!_.writePendingToSocket(socket)) { return; }
        if (remain_buf.len > 0) { _.handleData(self_raw, socket, remain_buf); }
    }
    /// Start TLS handshake inside the proxy tunnel for wss:// connections.
    fn startProxyTlsHandshake(*_, self_raw: UpgradeClientPtr, initial_data: []const u8) {
        let reject_unauthorized = true;
        if (ws := _.owner) { reject_unauthorized = unsafe { Bun__WebSocket__rejectUnauthorized(ws, TlsPeer.Target as u8) }; }
        if (_.proxy == null) { _.terminate(ErrorCode.ProxyTunnelFailed); return; }
        let target_host = RawSlice{};
        unsafe { Bun__WebSocketProxy__targetHost(_.proxy, &target_host); }
        const th = target_host.asSlice();
        let tunnel_guard = TunnelGuard.fromRaw(unsafe {
            Bun__WebSocketProxyTunnel__init(_.is_ssl, self_raw, th.ptr, th.len)
        });
        if (tunnel_guard.ptr == null) { _.terminate(ErrorCode.ProxyTunnelFailed); return; }
        const vm = unsafe { Bun__VM__get() };
        let ctx_raw: SslCtxHandle = null;
        if (_.ssl_config != null) {
            ctx_raw = unsafe { Bun__VM__sslCtxCacheGetOrCreateFromConfig(vm, _.ssl_config) };
        } else { ctx_raw = unsafe { Bun__VM__sslCtxCacheGetOrCreateDefaultClient(vm) }; }
        if (ctx_raw == null) {
            drop(tunnel_guard);
            _.terminate(ErrorCode.ProxyTunnelFailed);
            return;
        }
        let ctx_guard = OwnedSslCtx.fromRaw(ctx_raw);
        unsafe { Bun__WebSocketProxyTunnel__start(tunnel_guard.ptr, ctx_guard.releaseRaw(), reject_unauthorized, initial_data.ptr, initial_data.len); }
        // Re-check proxy state: `start` dispatches SSLWrapper callbacks that can fail the client and clear `proxy`.
        if (_.proxy == null) {
            drop(tunnel_guard);
            _.terminate(ErrorCode.ProxyTunnelFailed);
            return;
        }
        unsafe { Bun__WebSocketProxy__setTunnel(_.proxy, tunnel_guard.releaseRaw()); }
        _.state = State.Reading;
    }
    /// Called by WebSocketProxyTunnel when TLS handshake completes successfully.
    fn onProxyTlsHandshakeComplete(*_) {
        if (_.proxy == null) { _.terminate(ErrorCode.ProxyTunnelFailed); return; }
        const req_buf = OwnedByteVec.fromRaw(unsafe { Bun__WebSocketProxy__takeRequestBuf(_.proxy) });
        const t_opt = _.tunnel();
        // This is a TLS renegotiation. The request was already sent after the first handshake.
        if (req_buf.isEmpty()) { return; }
        _.state = State.Reading;
        _.clearInput();
        _.to_send_len = req_buf.len();
        _.input_body_buf = move req_buf;
        if (t := t_opt) {
            _.reportRequest();
            * = _.writePendingToTunnel(t.ptr);
        } else { _.terminate(ErrorCode.ProxyTunnelFailed); }
    }
    /// Called by WebSocketProxyTunnel with decrypted data from the TLS tunnel.
    fn handleDecryptedData(*_, self_raw: UpgradeClientPtr, data: []const u8) { _.handleUpgradeResponseData(self_raw, data); }
    fn handleEnd(*_) { _.terminate(ErrorCode.Ended); }
    /// The global `WebSocket`'s checks on a 101 (RFC 6455 §4.1).
    fn validateUpgrade(resp: ResponseHandle): (DeflateParams?)!UpgradeValidationError {
        let upgrade_name: []const u8 = "";
        let upgrade_val: []const u8 = "";
        let connection_header_seen = false;
        let connection_has_upgrade = false;
        let accept_name: []const u8 = "";
        let accept_val: []const u8 = "";
        let protocol_header_seen = false;
        let has_deflate = false;
        let deflate_params = DeflateParams.defaultParams();
        const count = unsafe { Bun__Response__headerCount(resp) };
        let i: usize = 0;
        while (i < count) : (i += 1) {
            let pair = HeaderSlicePair{};
            unsafe { Bun__Response__headerAt(resp, i, &pair); }
            const name = pair.name.asSlice();
            const val = pair.value.asSlice();
            if (name.len == 10 && eqlAsciiIgnoreCase(name, "Connection")) {
                connection_header_seen = true;
                const tok = "upgrade";
                if (unsafe { Bun__Http__headerHasToken(val.ptr, val.len, tok.ptr, tok.len) }) { connection_has_upgrade = true; }
            } else if (name.len == 7 && eqlAsciiIgnoreCase(name, "Upgrade")) {
                if (upgrade_name.len == 0) { upgrade_name = name; upgrade_val = val; }
            } else if (name.len == 21 && eqlAsciiIgnoreCase(name, "Sec-WebSocket-Version")) {
                if (!eqlBytes(val, "13")) { return error.InvalidWebsocketVersion; }
            } else if (name.len == 20 && eqlAsciiIgnoreCase(name, "Sec-WebSocket-Accept")) {
                if (accept_name.len == 0) { accept_name = name; accept_val = val; }
            } else if (name.len == 22 && eqlAsciiIgnoreCase(name, "Sec-WebSocket-Protocol")) {
                if (protocol_header_seen) { return error.MismatchClientProtocol; }
                protocol_header_seen = true;
                let iter = HeaderTokenIter.create(val);
                const first_opt = iter.next();
                if (protocol := first_opt) {
                    if (iter.next() != null) { return error.MismatchClientProtocol; }
                    if (!unsafe { Bun__StringSet__contains(_.subprotocols, protocol.ptr, protocol.len) }) { return error.MismatchClientProtocol; }
                    if (ws := _.owner) { unsafe { Bun__WebSocket__setProtocol(ws, protocol.ptr, protocol.len); } }
                } else { return error.MismatchClientProtocol; }
            } else if (name.len == 24 && eqlAsciiIgnoreCase(name, "Sec-WebSocket-Extensions")) {
                if (!_.offered_deflate || has_deflate) { return error.UnsupportedExtension; }
                const parsed = parseDeflateResponse(val);
                if (dp := parsed) {
                    has_deflate = true;
                    deflate_params = dp;
                } else { return error.UnsupportedExtension; }
            }
        }
        if (upgrade_name.len == 0 || upgrade_val.len == 0) { return error.MissingUpgradeHeader; }
        if (!connection_header_seen) { return error.MissingConnectionHeader; }
        if (accept_name.len == 0 || accept_val.len == 0) { return error.MissingWebsocketAcceptHeader; }
        if (!protocol_header_seen && !unsafe { Bun__StringSet__isEmpty(_.subprotocols) }) { return error.MissingClientProtocol; }
        if (!connection_has_upgrade) { return error.InvalidConnectionHeader; }
        if (!eqlAsciiIgnoreCase(upgrade_val, "websocket")) { return error.InvalidUpgradeHeader; }
        const expected_copy: [28]u8 = _.expected_accept;
        if (!eqlBytes(accept_val, expected_copy[0..28])) { return error.MismatchWebsocketAcceptHeader; }
        if (has_deflate) return deflate_params;
        return null;
    }
    /// The 101 passed validation: hand the socket to the connected client.
    fn completeUpgrade(*_, self_raw: UpgradeClientPtr, has_deflate: bool, deflate_params: DeflateParams, remain_buf: []const u8) {
        const vm = unsafe { Bun__VM__get() };
        const t_opt = _.tunnel();
        if (t := t_opt) {
            const tcp = _.tcp;
            if (unsafe { Bun__Socket__isClosed(tcp, _.is_ssl) }) { _.terminate(ErrorCode.Cancel); return; }
            if (ws := _.owner) {
                _.owner = null;
                unsafe { Bun__Socket__setTimeout(tcp, _.is_ssl, 0); }
                _.state = State.Done;
                unsafe { Bun__KeepAlive__unref(_.poll_ref, Bun__VM__loopCtx(vm)); }
                unsafe { Bun__WebSocket__didConnectWithTunnel(ws, t.ptr, remain_buf.ptr, remain_buf.len, has_deflate, deflate_params); }
            } else { unsafe { Bun__Socket__close(tcp, _.is_ssl, 1); } }
            return;
        }
        // Normal (non-tunnel) mode: transfer custom `OwnedSslCtx` and verified hostname.
        let saved_secure = move _.secure;
        _.secure = OwnedSslCtx.empty();
        const verified_hostname = move _.hostname;
        _.hostname = OwnedBytes.empty();
        _.clearData();
        const tcp = _.tcp;
        if (unsafe { Bun__Socket__isClosed(tcp, _.is_ssl) }) { _.terminate(ErrorCode.Cancel); return; }
        const ws = _.owner;
        if (ws == null) {
            unsafe { Bun__Socket__close(tcp, _.is_ssl, 1); }
            return;
        }
        unsafe { Bun__Socket__setTimeout(tcp, _.is_ssl, 0); }
        const sock = unsafe { Bun__Socket__takeUnowned(self_raw, _.is_ssl) };
        if (sock == null) { _.terminate(ErrorCode.FailedToConnect); return; }
        _.owner = null;
        const groups = unsafe { Bun__VM__clientSocketGroups(vm, _.context) };
        const vh = verified_hostname.asSlice();
        const client = unsafe {
            Bun__WebSocketClient__init(_.is_ssl, ws, groups, sock, remain_buf.ptr, remain_buf.len, has_deflate, deflate_params, saved_secure.releaseRaw(), vh.ptr, vh.len)
        };
        unsafe { Bun__WebSocket__didConnect(ws, client, has_deflate, deflate_params); }
    }
    fn memoryCost(): usize {
        let cost: usize = @sizeOf(HTTPClient);
        if (_.response_parser != null) { cost += unsafe { Bun__ResponseParser__memoryCost(_.response_parser) }; }
        cost += _.to_send_len;
        return cost;
    }
    fn handleWritable(*_, socket: SocketPtr) {
        const t_opt = _.tunnel();
        if (t := t_opt) {
            unsafe { Bun__WebSocketProxyTunnel__onWritable(t.ptr); }
            if (_.state == State.Done) return;
            if (_.to_send_len == 0) return;
            * = _.writePendingToTunnel(t.ptr);
            return;
        }
        if (_.to_send_len == 0) return;
        * = _.writePendingToSocket(socket);
    }
    fn handleTimeout(*_) {
        if (_.state == State.Done) {
            unsafe { Bun__Socket__closeNow(_.tcp, _.is_ssl); }
            return;
        }
        _.terminate(ErrorCode.Timeout);
    }
    fn handleConnectError(*_, socket: SocketPtr, errno: i32) {
        let code_slice: []const u8 = "ECONNREFUSED";
        if (unsafe { Bun__Socket__dnsError(socket, _.is_ssl) } != 0) {
            code_slice = "ENOTFOUND";
        } else { if (name := socketErrnoName(errno)) { code_slice = name; } }
        const sys_code = unsafe { Bun__BunString__fromStatic(code_slice.ptr, code_slice.len) };
        const empty_detail = unsafe { Bun__BunString__empty() };
        _.fail(ErrorCode.FailedToConnect, sys_code, empty_detail);
    }
    fn clearInput(*_) { _.input_body_buf.clear(); _.to_send_len = 0; }
    fn clearData(*_) {
        if (_.poll_ref != null) {
            const vm = unsafe { Bun__VM__get() };
            unsafe { Bun__KeepAlive__unref(_.poll_ref, Bun__VM__loopCtx(vm)); }
        }
        if (_.subprotocols != null) { unsafe { Bun__StringSet__clearAndFree(_.subprotocols); } }
        _.clearInput();
        if (_.response_parser != null) {
            unsafe { Bun__ResponseParser__destroy(_.response_parser); }
            _.response_parser = unsafe { Bun__ResponseParser__create() };
        }
        _.hostname.clear();
        if (_.proxy != null) {
            unsafe { Bun__WebSocketProxy__destroy(_.proxy); }
            _.proxy = null;
        }
        if (_.ssl_config != null) {
            unsafe { Bun__SslConfig__destroy(_.ssl_config); }
            _.ssl_config = null;
        }
        _.secure.clear();
    }
    ~init() {
        _.clearData();
        if (_.response_parser != null) {
            unsafe { Bun__ResponseParser__destroy(_.response_parser); }
            _.response_parser = null;
        }
        if (_.subprotocols != null) {
            unsafe { Bun__StringSet__destroy(_.subprotocols); }
            _.subprotocols = null;
        }
        if (_.poll_ref != null) {
            unsafe { Bun__KeepAlive__destroy(_.poll_ref); }
            _.poll_ref = null;
        }
        if (_.has_response_body) {
            _.has_response_body = false;
            _.response_body = ResponseBody{};
        }
    }
}
