// Source: bun-v1.5.0 src/runtime/webcore/websocket/websocket_client.rs | Eco: bun-only

//! Pure Safe CP implementation of the Bun WebSocket client.
//! Manages RFC 6455 framing, RFC 7692 permessage-deflate, client/server masking,
//! fragmented message reassembly, backpressure send/receive ring buffers,
//! direct TCP/TLS sockets, HTTP proxy tunnels, JS stream transport, and
//! deterministic RAII teardown via `~init()`.

// ── Handle Types & ABI Structs ──

pub type SocketPtr = *!?;
pub type SocketGroupPtr = *!?;
pub type WebSocketOwnerPtr = *!?;
pub type TunnelPtr = *!?;
pub type DeflateHandle = *!?;
pub type SslCtxHandle = *!?;
pub type KeepAliveHandle = *!?;
pub type LoopCtxPtr = *!?;
pub type UwsLoopPtr = *!?;
pub type EventLoopScopePtr = *!?;
pub type BunStringHandle = *!?;
pub type InflateScratchHandle = *!?;

@c pub struct VerifyErrorInfo { error_no: i32, reason_ptr: ([*]const u8!)?, reason_len: usize }
@c pub struct RawSocketAddr { family: u8, port: u16, addr: [16]u8, valid: bool }
@c pub struct RawSlice { ptr: ([*]const u8!)?, len: usize }
@c pub struct RawMutSlice { ptr: ([*]u8!)?, len: usize }
@c pub struct RawU16Slice { ptr: ([*]const u16!)?, len: usize }
@c pub struct RawDecodeResult { status: u8, text: BunStringHandle }

// ── Constants ──

pub const STACK_FRAME_SIZE: usize = 1024;
/// Minimum message size to compress (RFC 7692 recommendation).
pub const MIN_COMPRESS_SIZE: usize = 860;
/// Largest frame length `ws` and undici accept: `Number.MAX_SAFE_INTEGER`.
pub const MAX_PAYLOAD_LENGTH: u64 = (1 << 53) - 1;
pub const MAX_CONTROL_PAYLOAD: usize = 125;
pub const MAX_CONTROL_FRAME_SIZE: usize = 2 + 4 + MAX_CONTROL_PAYLOAD;
pub const AUTO_PONG_BACKPRESSURE_LIMIT: usize = 64 * 1024;
pub const INITIAL_BUFFER_CAPACITY: usize = 2048;
pub const U32_MAX_VAL: u32 = 4294967295;
pub const USIZE_MAX_VAL: usize = 18446744073709551615;

pub const ALLOC_TYPE_NAME_SSL: string = "http.websocket_client.NewWebSocketClient(true)";
pub const ALLOC_TYPE_NAME_PLAIN: string = "http.websocket_client.NewWebSocketClient(false)";

pub const DIRECTION_READ: u8 = 0;
pub const DIRECTION_WRITE: u8 = 1;
pub const TLS_HANDSHAKE_RENEGOTIATION: u8 = 1;
pub const CLOSE_KIND_FAILURE: u8 = 1;
pub const EVENT_STEP_DELIVER_INITIAL_DATA: u8 = 1;

pub const DEFLATE_OK: u8 = 0;
pub const DEFLATE_ERR_CORRUPT: u8 = 1;
pub const DEFLATE_ERR_TOO_LARGE: u8 = 2;
pub const DEFLATE_ERR_OOM: u8 = 3;

pub const DECODE_OK: u8 = 0;
pub const DECODE_INVALID_UTF8: u8 = 1;
pub const DECODE_OOM: u8 = 2;

// ── C-FFI Bindings ──

pub @c {
    fn Bun__WsClient__alloc(size: usize): ([*]u8!)?;
    fn Bun__WsClient__realloc(ptr: ([*]u8!)?, old_cap: usize, new_cap: usize): ([*]u8!)?;
    fn Bun__WsClient__free(ptr: ([*]u8!)?, cap: usize);
    fn Bun__WsClient__handleOom(): noreturn;

    fn Bun__WsClient__envCloseTimeoutSeconds(): i64;
    fn Bun__WsClient__vmLoopCtx(): LoopCtxPtr;
    fn Bun__WsClient__vmUwsLoop(): UwsLoopPtr;
    fn Bun__WsClient__vmEnterEventLoopScopeWithoutCheckpoint(): EventLoopScopePtr;
    fn Bun__WsClient__vmExitEventLoopScope(scope: EventLoopScopePtr);
    fn Bun__WsClient__vmHasPendingTerminationException(): bool;
    fn Bun__WsClient__vmEntropy4(out: ([*]u8!)?);
    fn Bun__WsClient__vmMarkBinding();
    fn Bun__WsClient__scopedLog(msg_ptr: ([*]const u8!)?, msg_len: usize);
    fn Bun__WsClient__allocLog(is_create: bool, name_ptr: ([*]const u8!)?, name_len: usize, ptr: *!?);

    fn Bun__WsClient__keepAliveInit(): KeepAliveHandle;
    fn Bun__WsClient__keepAliveRef(ka: KeepAliveHandle, ctx: LoopCtxPtr);
    fn Bun__WsClient__keepAliveUnref(ka: KeepAliveHandle, ctx: LoopCtxPtr);
    fn Bun__WsClient__keepAliveDrop(ka: KeepAliveHandle);

    fn Bun__WsClient__socketWrite(ssl: bool, sock: SocketPtr, ptr: ([*]const u8!)?, len: usize): isize;
    fn Bun__WsClient__socketCloseNow(ssl: bool, sock: SocketPtr);
    fn Bun__WsClient__socketCloseFailure(ssl: bool, sock: SocketPtr);
    fn Bun__WsClient__socketShutdown(ssl: bool, sock: SocketPtr);
    fn Bun__WsClient__socketSetTimeout(ssl: bool, sock: SocketPtr, seconds: u32);
    fn Bun__WsClient__socketIsClosed(ssl: bool, sock: SocketPtr): bool;
    fn Bun__WsClient__socketIsShutdown(ssl: bool, sock: SocketPtr): bool;
    fn Bun__WsClient__socketIsEstablished(ssl: bool, sock: SocketPtr): bool;
    fn Bun__WsClient__socketPause(ssl: bool, sock: SocketPtr): bool;
    fn Bun__WsClient__socketResume(ssl: bool, sock: SocketPtr): bool;
    fn Bun__WsClient__socketRejectedSendError(ssl: bool, sock: SocketPtr): i32;
    fn Bun__WsClient__socketRemoteEndpoint(ssl: bool, sock: SocketPtr, out: *RawSocketAddr!);
    fn Bun__WsClient__socketLocalEndpoint(ssl: bool, sock: SocketPtr, out: *RawSocketAddr!);
    fn Bun__WsClient__socketAdopt(ssl: bool, groups: SocketGroupPtr, uws_loop: UwsLoopPtr, sock: SocketPtr, client: *!?): bool;

    fn Bun__WsClient__tunnelRef(tunnel: TunnelPtr);
    fn Bun__WsClient__tunnelDeref(tunnel: TunnelPtr);
    fn Bun__WsClient__tunnelHasSocket(tunnel: TunnelPtr): bool;
    fn Bun__WsClient__tunnelCloseSocket(tunnel: TunnelPtr, reset: bool);
    fn Bun__WsClient__tunnelWrite(tunnel: TunnelPtr, ptr: ([*]const u8!)?, len: usize, out_wrote: *usize!): bool;
    fn Bun__WsClient__tunnelEnd(tunnel: TunnelPtr);
    fn Bun__WsClient__tunnelSetTimeout(tunnel: TunnelPtr, seconds: u32);
    fn Bun__WsClient__tunnelHasBackpressure(tunnel: TunnelPtr): bool;
    fn Bun__WsClient__tunnelBufferedAmount(tunnel: TunnelPtr): usize;
    fn Bun__WsClient__tunnelPause(tunnel: TunnelPtr): bool;
    fn Bun__WsClient__tunnelResume(tunnel: TunnelPtr): bool;
    fn Bun__WsClient__tunnelRemoteEndpoint(tunnel: TunnelPtr, out: *RawSocketAddr!);
    fn Bun__WsClient__tunnelLocalEndpoint(tunnel: TunnelPtr, out: *RawSocketAddr!);
    fn Bun__WsClient__tunnelUsSocket(tunnel: TunnelPtr): SocketPtr;

    fn Bun__WsClient__ownerTakesTextAsUtf8(owner: WebSocketOwnerPtr): bool;
    fn Bun__WsClient__ownerIsPaused(owner: WebSocketOwnerPtr): bool;
    fn Bun__WsClient__ownerDidFail(owner: WebSocketOwnerPtr, code: u8, buffered: usize, detail: BunStringHandle);
    fn Bun__WsClient__ownerDidClose(owner: WebSocketOwnerPtr, code: u16, reason: BunStringHandle, was_clean: bool, buffered: usize);
    fn Bun__WsClient__ownerDidError(owner: WebSocketOwnerPtr, code: u8, detail: BunStringHandle);
    fn Bun__WsClient__ownerDidReceiveFrame(owner: WebSocketOwnerPtr, opcode: u8, ptr: ([*]const u8!)?, len: usize);
    fn Bun__WsClient__ownerDidReceiveText(owner: WebSocketOwnerPtr, text: BunStringHandle);
    fn Bun__WsClient__ownerDidStartClosingHandshake(owner: WebSocketOwnerPtr, code: u16, reason: BunStringHandle);
    fn Bun__WsClient__ownerDidDrain(owner: WebSocketOwnerPtr);
    fn Bun__WsClient__ownerDidCloseWithError(owner: WebSocketOwnerPtr, err_code: i32, direction: u8);
    fn Bun__WsClient__ownerDidFailTls(owner: WebSocketOwnerPtr, reason_ptr: ([*]const u8!)?, reason_len: usize);
    fn Bun__WsClient__ownerAcceptsTlsPeer(owner: WebSocketOwnerPtr, handshake: u8, ssl: bool, sock: SocketPtr, ok: bool, host_ptr: ([*]const u8!)?, host_len: usize): bool;
    fn Bun__WsClient__ownerStreamWrite(owner: WebSocketOwnerPtr, ptr: ([*]const u8!)?, len: usize);
    fn Bun__WsClient__ownerStreamEnd(owner: WebSocketOwnerPtr);
    fn Bun__WsClient__ownerStreamDestroy(owner: WebSocketOwnerPtr);
    fn Bun__WsClient__ownerQueueStep(owner: WebSocketOwnerPtr, step: u8);

    fn Bun__WsClient__deflateInit(params_ptr: *const u8!, role: u8): DeflateHandle;
    fn Bun__WsClient__deflateCompress(deflate: DeflateHandle, in_ptr: ([*]const u8!)?, in_len: usize, out_ptr: *([*]u8!)?!, out_len: *usize!, out_cap: *usize!): bool;
    fn Bun__WsClient__deflateDecompress(deflate: DeflateHandle, in_ptr: ([*]const u8!)?, in_len: usize, scratch: InflateScratchHandle, max_len: usize): u8;
    fn Bun__WsClient__deflateDrop(deflate: DeflateHandle);
    fn Bun__WsClient__takeInflateScratch(): InflateScratchHandle;
    fn Bun__WsClient__inflateScratchSlice(scratch: InflateScratchHandle): RawSlice;
    fn Bun__WsClient__putBackInflateScratch(scratch: InflateScratchHandle);

    fn Bun__WsClient__sslCtxDrop(ctx: SslCtxHandle);
    fn Bun__WsClient__bunStringEmpty(): BunStringHandle;
    fn Bun__WsClient__bunStringCloneUtf8(ptr: ([*]const u8!)?, len: usize): BunStringHandle;
    fn Bun__WsClient__bunStringClone(s: BunStringHandle): BunStringHandle;
    fn Bun__WsClient__bunStringFormatUsize(val: usize): BunStringHandle;
    fn Bun__WsClient__bunStringIsUtf16(s: BunStringHandle): bool;
    fn Bun__WsClient__bunStringUtf16Slice(s: BunStringHandle): RawU16Slice;
    fn Bun__WsClient__bunStringLatin1Slice(s: BunStringHandle): RawSlice;
    fn Bun__WsClient__bunStringIsDead(s: BunStringHandle): bool;
    fn Bun__WsClient__bunStringDrop(s: BunStringHandle);

    fn Bun__WsClient__isValidUtf8(ptr: ([*]const u8!)?, len: usize): bool;
    fn Bun__WsClient__decodeUtf8ToBunString(ptr: ([*]const u8!)?, len: usize): RawDecodeResult;
    fn Bun__WsClient__utf16ByteLenAsUtf8(ptr: ([*]const u16!)?, len: usize): usize;
    fn Bun__WsClient__latin1ByteLenAsUtf8(ptr: ([*]const u8!)?, len: usize): usize;
    fn Bun__WsClient__writeUtf16AsUtf8(src_ptr: ([*]const u16!)?, src_len: usize, dst_ptr: ([*]u8!)?, dst_len: usize): usize;
    fn Bun__WsClient__writeLatin1AsUtf8(src_ptr: ([*]const u8!)?, src_len: usize, dst_ptr: ([*]u8!)?, dst_len: usize): usize;
    fn Bun__WsClient__toUtf8AllocFromUtf16(ptr: ([*]const u16!)?, len: usize): RawMutSlice;
    fn Bun__WsClient__toUtf8AllocFromLatin1(ptr: ([*]const u8!)?, len: usize): RawMutSlice;

    fn Bun__WsClient__maskFill(mask: *const [4]u8!, dst_ptr: ([*]u8!)?, src_ptr: ([*]const u8!)?, len: usize, skip_mask: bool);
    fn Bun__WsClient__maskFillInPlace(mask: *const [4]u8!, buf_ptr: ([*]u8!)?, len: usize, skip_mask: bool);
}

// ── Core Protocol Enums & Options ──

pub fn closeTimeoutSeconds(): u32 {
    const secs = unsafe { Bun__WsClient__envCloseTimeoutSeconds() };
    if (secs < 0) return 30;
    if (secs > i64(U32_MAX_VAL)) return U32_MAX_VAL;
    return u32(secs);
}

/// Which end of the connection this WebSocket is.
pub enum Role: u8 {
    /// Sends masked frames.
    Client = 0,
    /// Expects masked frames and sends unmasked ones.
    Server = 1,
}

/// RFC 6455 WebSocket frame opcode (4 bits).
pub enum Opcode: u8 {
    Continue = 0x0,
    Text = 0x1,
    Binary = 0x2,
    Res3 = 0x3,
    Res4 = 0x4,
    Res5 = 0x5,
    Res6 = 0x6,
    Res7 = 0x7,
    Close = 0x8,
    Ping = 0x9,
    Pong = 0xA,
    ResB = 0xB,
    ResC = 0xC,
    ResD = 0xD,
    ResE = 0xE,
    ResF = 0xF,

    fn isControl(): bool { return @intFromEnum(_) >= 0x8; }

    static fn fromU8(raw: u8): Opcode { return @enumFromInt(raw & 0x0F); }
}

pub struct ConnectedOptions {
    /// Max size of one message in bytes, after reassembly and decompression. 0 = no limit.
    max_payload_length: usize = 128 * 1024 * 1024,
    auto_pong: bool = true,
    /// This client backs a `ws` module WebSocket.
    ws_mode: bool = false,
    /// Only with `ws_mode`: skip UTF-8 validation in text messages and close reasons.
    skip_utf8_validation: bool = false,
    role: Role = .Client,

    static fn defaultOptions(): ConnectedOptions {
        return ConnectedOptions{
            max_payload_length: 128 * 1024 * 1024,
            auto_pong: true,
            ws_mode: false,
            skip_utf8_validation: false,
            role: .Client,
        };
    }
}

/// Underlying connection that frames are sent and received on.
pub enum TransportKind: u8 { Socket = 0, Tunnel = 1, Stream = 2 }

/// What the RSV1 bit of a message's first frame still covers.
pub enum Compressed: u8 { No = 0, Frame = 1, Message = 2 }

/// How to close the underlying socket.
pub enum CloseMode: u8 {
    Fin = 0,
    Reset = 1,

    fn closeSocket(ssl: bool, sock: SocketPtr) {
        if (sock == null) return;
        if (_ == .Fin) {
            unsafe { Bun__WsClient__socketCloseNow(ssl, sock); }
        } else {
            unsafe { Bun__WsClient__socketCloseFailure(ssl, sock); }
        }
    }
}

/// How a connection ended; see `WebSocketClient.finish`.
pub enum OutcomeKind: u8 { Closed = 0, Failed = 1 }

pub struct Outcome {
    kind: OutcomeKind = .Closed,
    error_code: ErrorCode = .Ended,
    detail: BunStringHandle = null,

    static fn closed(): Outcome {
        return Outcome{ kind: .Closed, error_code: .Ended, detail: null };
    }

    static fn failed(code: ErrorCode, detail: BunStringHandle): Outcome {
        return Outcome{ kind: .Failed, error_code: code, detail: detail };
    }
}

// ── ErrorCode & ErrorInfo (36 variants, 1:1 with Rust) ──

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
    FailedToWrite = 13,
    FailedToConnect = 14,
    Ended = 15,
    FailedToAllocateMemory = 16,
    ControlFrameIsFragmented = 17,
    InvalidControlFrame = 18,
    InvalidCompressedData = 19,
    UnexpectedMaskFromServer = 20,
    UnsupportedControlFrame = 21,
    UnexpectedOpcode = 22,
    InvalidUtf8 = 23,
    TlsHandshakeFailed = 24,
    MessageTooBig = 25,
    ProxyConnectFailed = 26,
    ProxyAuthenticationRequired = 27,
    ProxyTunnelFailed = 28,
    UnexpectedRsv1 = 29,
    InvalidCloseCode = 30,
    UnexpectedRsv2Or3 = 31,
    UnsupportedExtension = 32,
    ResponseHeadersTooLarge = 33,
    ExpectedMask = 34,
    UnsupportedPayloadLength = 35,

    fn info(): ErrorInfo {
        switch (_) {
            .Cancel => return ErrorInfo{ message: "Connection cancelled", code: "", close_code: null },
            .InvalidResponse => return ErrorInfo{ message: "Invalid response", code: "HPE_INVALID_CONSTANT", close_code: null },
            .Expected101StatusCode => return ErrorInfo{ message: "Expected 101 status code", code: "", close_code: null },
            .MissingUpgradeHeader => return ErrorInfo{ message: "Missing upgrade header", code: "", close_code: null },
            .MissingConnectionHeader => return ErrorInfo{ message: "Missing connection header", code: "", close_code: null },
            .MissingWebsocketAcceptHeader => return ErrorInfo{ message: "Missing websocket accept header", code: "", close_code: null },
            .InvalidUpgradeHeader => return ErrorInfo{ message: "Invalid upgrade header", code: "", close_code: null },
            .InvalidConnectionHeader => return ErrorInfo{ message: "Invalid connection header", code: "", close_code: null },
            .InvalidWebsocketVersion => return ErrorInfo{ message: "Invalid websocket version", code: "", close_code: null },
            .MismatchWebsocketAcceptHeader => return ErrorInfo{ message: "Mismatch websocket accept header", code: "", close_code: null },
            .MissingClientProtocol => return ErrorInfo{ message: "Missing client protocol", code: "", close_code: null },
            .MismatchClientProtocol => return ErrorInfo{ message: "Mismatch client protocol", code: "", close_code: null },
            .Timeout => return ErrorInfo{ message: "Timeout", code: "", close_code: null },
            .FailedToWrite => return ErrorInfo{ message: "Failed to write", code: "", close_code: null },
            .FailedToConnect => return ErrorInfo{ message: "Failed to connect", code: "", close_code: null },
            .Ended => return ErrorInfo{ message: "Connection ended", code: "ECONNRESET", close_code: null },
            .FailedToAllocateMemory => return ErrorInfo{ message: "Failed to allocate memory", code: "", close_code: null },
            .ControlFrameIsFragmented => return ErrorInfo{ message: "Protocol error - control frame is fragmented", code: "WS_ERR_EXPECTED_FIN", close_code: 1002 },
            .InvalidControlFrame => return ErrorInfo{ message: "Protocol error - invalid control frame", code: "WS_ERR_INVALID_CONTROL_PAYLOAD_LENGTH", close_code: 1002 },
            .InvalidCompressedData => return ErrorInfo{ message: "Invalid compressed data", code: "Z_DATA_ERROR", close_code: 1007 },
            .UnexpectedMaskFromServer => return ErrorInfo{ message: "Protocol error - unexpected mask from server", code: "WS_ERR_UNEXPECTED_MASK", close_code: 1002 },
            .UnsupportedControlFrame => return ErrorInfo{ message: "Protocol error - unsupported control frame", code: "WS_ERR_INVALID_OPCODE", close_code: 1002 },
            .UnexpectedOpcode => return ErrorInfo{ message: "Protocol error - unexpected opcode", code: "WS_ERR_INVALID_OPCODE", close_code: 1002 },
            .InvalidUtf8 => return ErrorInfo{ message: "Server sent invalid UTF8", code: "WS_ERR_INVALID_UTF8", close_code: 1007 },
            .TlsHandshakeFailed => return ErrorInfo{ message: "TLS handshake failed", code: "", close_code: null },
            .MessageTooBig => return ErrorInfo{ message: "Message too big", code: "WS_ERR_UNSUPPORTED_MESSAGE_LENGTH", close_code: 1009 },
            .ProxyConnectFailed => return ErrorInfo{ message: "Proxy connection failed", code: "", close_code: null },
            .ProxyAuthenticationRequired => return ErrorInfo{ message: "Proxy authentication required", code: "", close_code: null },
            .ProxyTunnelFailed => return ErrorInfo{ message: "Proxy tunnel failed", code: "", close_code: null },
            .UnexpectedRsv1 => return ErrorInfo{ message: "Protocol error - RSV1 must be clear", code: "WS_ERR_UNEXPECTED_RSV_1", close_code: 1002 },
            .InvalidCloseCode => return ErrorInfo{ message: "Protocol error - invalid close code", code: "WS_ERR_INVALID_CLOSE_CODE", close_code: 1002 },
            .UnexpectedRsv2Or3 => return ErrorInfo{ message: "Protocol error - RSV2 and RSV3 must be clear", code: "WS_ERR_UNEXPECTED_RSV_2_3", close_code: 1002 },
            .UnsupportedExtension => return ErrorInfo{ message: "Unsupported websocket extension", code: "", close_code: null },
            .ResponseHeadersTooLarge => return ErrorInfo{ message: "Response headers too large", code: "", close_code: null },
            .ExpectedMask => return ErrorInfo{ message: "Protocol error - expected mask from client", code: "WS_ERR_EXPECTED_MASK", close_code: 1002 },
            .UnsupportedPayloadLength => return ErrorInfo{ message: "Payload length over 2^53 - 1", code: "WS_ERR_UNSUPPORTED_DATA_PAYLOAD_LENGTH", close_code: 1009 },
        }
    }

    fn asName(): string {
        switch (_) {
            .Cancel => return "cancel",
            .InvalidResponse => return "invalid_response",
            .Expected101StatusCode => return "expected_101_status_code",
            .MissingUpgradeHeader => return "missing_upgrade_header",
            .MissingConnectionHeader => return "missing_connection_header",
            .MissingWebsocketAcceptHeader => return "missing_websocket_accept_header",
            .InvalidUpgradeHeader => return "invalid_upgrade_header",
            .InvalidConnectionHeader => return "invalid_connection_header",
            .InvalidWebsocketVersion => return "invalid_websocket_version",
            .MismatchWebsocketAcceptHeader => return "mismatch_websocket_accept_header",
            .MissingClientProtocol => return "missing_client_protocol",
            .MismatchClientProtocol => return "mismatch_client_protocol",
            .Timeout => return "timeout",
            .FailedToWrite => return "failed_to_write",
            .FailedToConnect => return "failed_to_connect",
            .Ended => return "ended",
            .FailedToAllocateMemory => return "failed_to_allocate_memory",
            .ControlFrameIsFragmented => return "control_frame_is_fragmented",
            .InvalidControlFrame => return "invalid_control_frame",
            .InvalidCompressedData => return "invalid_compressed_data",
            .UnexpectedMaskFromServer => return "unexpected_mask_from_server",
            .UnsupportedControlFrame => return "unsupported_control_frame",
            .UnexpectedOpcode => return "unexpected_opcode",
            .InvalidUtf8 => return "invalid_utf8",
            .TlsHandshakeFailed => return "tls_handshake_failed",
            .MessageTooBig => return "message_too_big",
            .ProxyConnectFailed => return "proxy_connect_failed",
            .ProxyAuthenticationRequired => return "proxy_authentication_required",
            .ProxyTunnelFailed => return "proxy_tunnel_failed",
            .UnexpectedRsv1 => return "unexpected_rsv1",
            .InvalidCloseCode => return "invalid_close_code",
            .UnexpectedRsv2Or3 => return "unexpected_rsv2_or_3",
            .UnsupportedExtension => return "unsupported_extension",
            .ResponseHeadersTooLarge => return "response_headers_too_large",
            .ExpectedMask => return "expected_mask",
            .UnsupportedPayloadLength => return "unsupported_payload_length",
        }
    }
}

pub struct ErrorInfo {
    message: string,
    code: string,
    close_code: u16?,
}

// ── ReceiveState, RecvCursor, Unmask, Mask ──

pub enum ReceiveState: u8 {
    NeedHeader = 0,
    NeedBody = 1,
    ExtendedPayloadLength16 = 2,
    ExtendedPayloadLength64 = 3,
    Ping = 4,
    Pong = 5,
    Close = 6,
    MaskKey = 7,
    MaskedBody = 8,
    Closed = 9,

    fn asName(): string {
        switch (_) {
            .NeedHeader => return "need_header",
            .NeedBody => return "need_body",
            .ExtendedPayloadLength16 => return "extended_payload_length_16",
            .ExtendedPayloadLength64 => return "extended_payload_length_64",
            .Ping => return "ping",
            .Pong => return "pong",
            .Close => return "close",
            .MaskKey => return "mask_key",
            .MaskedBody => return "masked_body",
            .Closed => return "closed",
        }
    }
}

/// Per-`handleDataLoop` parse cursor; epilogue persists it across socket reads.
pub struct RecvCursor {
    data: []const u8,
    state: ReceiveState,
    body_remain: usize,
    is_final: bool,
    last_data_type: Opcode,
}

/// Outcome of one frame-loop step.
pub enum ParseStep: u8 { Continue = 0, NeedMoreData = 1, Terminated = 2 }

/// Unmasking state for the frame being read (Server only).
pub struct Unmask {
    key: [4]u8 = [ 0, 0, 0, 0 ],
    key_len: u8 = 0,
    payload_state: ReceiveState = .NeedHeader,

    static fn init(payload_state: ReceiveState): Unmask {
        return Unmask{ key: [ 0, 0, 0, 0 ], key_len: 0, payload_state: payload_state };
    }

    fn rotateLeft(*_, count: usize) {
        const shift = count % 4;
        if (shift == 0) return;
        const k = _.key;
        _.key[0] = k[shift % 4];
        _.key[1] = k[(shift + 1) % 4];
        _.key[2] = k[(shift + 2) % 4];
        _.key[3] = k[(shift + 3) % 4];
    }

    fn unmaskInto(*_, dst: []u8, input: []const u8) {
        if (input.len == 0) return;
        const k = _.key;
        unsafe { Bun__WsClient__maskFill(&k, dst.ptr, input.ptr, input.len, false); }
        _.rotateLeft(input.len);
    }
}

pub struct Mask {
    static fn generate(): [4]u8 {
        let out: [4]u8 = [ 0, 0, 0, 0 ];
        unsafe { Bun__WsClient__vmEntropy4(&out[0]); }
        return out;
    }

    static fn isZero(mask: [4]u8): bool { return mask[0] == 0 && mask[1] == 0 && mask[2] == 0 && mask[3] == 0; }

    static fn fill(mask: [4]u8, dst: []u8, input: []const u8) {
        if (input.len == 0) return;
        const skip = Mask.isZero(mask);
        const m = mask;
        unsafe { Bun__WsClient__maskFill(&m, dst.ptr, input.ptr, input.len, skip); }
    }

    static fn fillInPlace(mask: [4]u8, buf: []u8) {
        if (buf.len == 0) return;
        const skip = Mask.isZero(mask);
        const m = mask;
        unsafe { Bun__WsClient__maskFillInPlace(&m, buf.ptr, buf.len, skip); }
    }
}

// ── RFC 6455 Header Codec & Validation ──

pub fn isValidCloseCode(code: u16): bool {
    if (code < 1000) return false;
    if (code >= 1000 && code <= 1014) { return code != 1004 && code != 1005 && code != 1006; }
    return code >= 3000 && code <= 4999;
}

pub struct WebsocketHeader {
    b0: u8 = 0,
    b1: u8 = 0,

    static fn fromSlice(bytes: [2]u8): WebsocketHeader {
        return WebsocketHeader{ b0: bytes[0], b1: bytes[1] };
    }

    static fn init(packed_len: u8, masked: bool, op: Opcode): WebsocketHeader {
        const mask_bit: u8 = if (masked) 0x80 else 0x00;
        return WebsocketHeader{
            b0: @intFromEnum(op) & 0x0F,
            b1: mask_bit | (packed_len & 0x7F),
        };
    }

    static fn packLength(byte_len: usize): u8 {
        if (byte_len <= 125) return u8(byte_len);
        if (byte_len <= 65535) return 126;
        return 127;
    }

    static fn lengthByteCount(byte_len: usize): usize {
        if (byte_len <= 125) return 0;
        if (byte_len <= 65535) return 2;
        return 8;
    }

    static fn frameSize(byte_len: usize, masked: bool): usize {
        const mask_size: usize = if (masked) 4 else 0;
        return 2 + WebsocketHeader.lengthByteCount(byte_len) + mask_size + byte_len;
    }

    fn isFinal(): bool { return (_.b0 & 0x80) != 0; }
    fn isCompressed(): bool { return (_.b0 & 0x40) != 0; }
    fn rsv23(): u8 { return (_.b0 >> 4) & 0x03; }
    fn opcode(): Opcode { return Opcode.fromU8(_.b0 & 0x0F); }
    fn isMasked(): bool { return (_.b1 & 0x80) != 0; }
    fn payloadLen(): usize { return usize(_.b1 & 0x7F); }

    fn setFinal(*_, val: bool) {
        if (val) { _.b0 |= 0x80; } else { _.b0 &= 0x7F; }
    }

    fn setCompressed(*_, val: bool) {
        if (val) { _.b0 |= 0x40; } else { _.b0 &= 0xBF; }
    }

    fn toBytes(): [2]u8 {
        const out: [2]u8 = [ _.b0, _.b1 ];
        return out;
    }
}

pub struct ParsedHeader {
    opcode: Opcode,
    payload_len: usize,
    is_final: bool,
    compressed: bool,
    next: ReceiveState,
}

pub struct HeaderParseResult {
    ok: bool,
    header: ParsedHeader,
    error_code: ErrorCode,
}

pub fn parseWebsocketHeader(bytes: [2]u8, role: Role): HeaderParseResult {
    const header = WebsocketHeader.fromSlice(bytes);
    const opcode = header.opcode();
    const payload_len = header.payloadLen();
    const dummy = ParsedHeader{
        opcode: .Continue,
        payload_len: 0,
        is_final: false,
        compressed: false,
        next: .Closed,
    };

    // RSV2 and RSV3 must always be 0 per RFC 6455 (RSV1 is checked by caller).
    if (header.rsv23() != 0) {
        return HeaderParseResult{ ok: false, header: dummy, error_code: .UnexpectedRsv2Or3 };
    }

    // RFC 6455 §5.1: client must mask every frame, server must not mask any.
    const expect_mask = role == .Server;
    if (header.isMasked() != expect_mask) {
        const err_code: ErrorCode = if (role == .Server) .ExpectedMask else .UnexpectedMaskFromServer;
        return HeaderParseResult{ ok: false, header: dummy, error_code: err_code };
    }

    let next: ReceiveState = .Closed;
    switch (opcode) {
        .Text, .Continue, .Binary => {
            if (payload_len <= 125) {
                next = .NeedBody;
            } else if (payload_len == 126) {
                next = .ExtendedPayloadLength16;
            } else { next = .ExtendedPayloadLength64; }
        },
        .Close => next = .Close,
        .Ping => next = .Ping,
        .Pong => next = .Pong,
        else => return HeaderParseResult{ ok: false, header: dummy, error_code: .UnsupportedControlFrame },
    }

    return HeaderParseResult{
        ok: true,
        header: ParsedHeader{
            opcode: opcode,
            payload_len: payload_len,
            is_final: header.isFinal(),
            compressed: header.isCompressed(),
            next: next,
        },
        error_code: .Ended,
    };
}

// ── Outgoing Framing: DeflateMode, FrameSpec, FrameKind, OutgoingCopy, EncodedResult ──

pub enum DeflateMode: u8 { Never = 0, IfLargeEnough = 1, Always = 2 }

pub struct FrameSpec {
    opcode: Opcode,
    fin: bool,
    deflate: DeflateMode,
}

pub struct FrameKind {
    opcode: Opcode,
    fin: bool,
    deflate: DeflateMode,
    masked: bool,

    /// Fragmented messages are never compressed.
    static fn init(frame: FrameSpec, masked: bool): FrameKind {
        const is_whole = frame.fin && (frame.opcode == .Text || frame.opcode == .Binary);
        return FrameKind{
            opcode: frame.opcode,
            fin: frame.fin,
            deflate: if (is_whole) frame.deflate else .Never,
            masked: masked,
        };
    }
}

pub enum OutgoingCopyKind: u8 { Utf16 = 0, Latin1 = 1, Bytes = 2 }

pub struct FrameAndContentLen { frame_len: usize, content_len: usize }

pub struct OutgoingCopy {
    kind: OutgoingCopyKind,
    bytes: []const u8 = "",
    utf16: []const u16 = [],

    static fn fromBytes(b: []const u8): OutgoingCopy {
        return OutgoingCopy{ kind: .Bytes, bytes: b, utf16: [] };
    }

    static fn fromLatin1(b: []const u8): OutgoingCopy {
        return OutgoingCopy{ kind: .Latin1, bytes: b, utf16: [] };
    }

    static fn fromUtf16(u: []const u16): OutgoingCopy {
        return OutgoingCopy{ kind: .Utf16, bytes: "", utf16: u };
    }

    static fn fromBunString(text: BunStringHandle): OutgoingCopy {
        if (unsafe { Bun__WsClient__bunStringIsUtf16(text) }) {
            const raw = unsafe { Bun__WsClient__bunStringUtf16Slice(text) };
            if (raw.len == 0) return OutgoingCopy.fromUtf16([]);
            if (p := raw.ptr) {
                return OutgoingCopy.fromUtf16(unsafe { p[0..raw.len] });
            }
            return OutgoingCopy.fromUtf16([]);
        }
        const raw = unsafe { Bun__WsClient__bunStringLatin1Slice(text) };
        if (raw.len == 0) return OutgoingCopy.fromLatin1("");
        if (p := raw.ptr) {
            return OutgoingCopy.fromLatin1(unsafe { p[0..raw.len] });
        }
        return OutgoingCopy.fromLatin1("");
    }

    fn contentLen(): usize {
        switch (_.kind) {
            .Utf16 => return unsafe { Bun__WsClient__utf16ByteLenAsUtf8(_.utf16.ptr, _.utf16.len) },
            .Latin1 => return unsafe { Bun__WsClient__latin1ByteLenAsUtf8(_.bytes.ptr, _.bytes.len) },
            .Bytes => return _.bytes.len,
        }
    }

    fn frameAndContentLen(masked: bool): FrameAndContentLen {
        const byte_len = _.contentLen();
        return FrameAndContentLen{
            frame_len: WebsocketHeader.frameSize(byte_len, masked),
            content_len: byte_len,
        };
    }

    fn copyInto(dst: []u8, content_byte_len: usize, kind: FrameKind) {
        _.copyWithRsv1(dst, content_byte_len, kind, false);
    }

    static fn copyCompressedInto(dst: []u8, compressed_data: []const u8, kind: FrameKind) {
        const c = OutgoingCopy.fromBytes(compressed_data);
        c.copyWithRsv1(dst, compressed_data.len, kind, true);
    }

    fn copyWithRsv1(dst: []u8, content_byte_len: usize, kind: FrameKind, compressed: bool) {
        let header = WebsocketHeader.init(
            WebsocketHeader.packLength(content_byte_len),
            kind.masked,
            kind.opcode,
        );
        header.setFinal(kind.fin);
        header.setCompressed(compressed);

        let pos: usize = 0;
        const hbytes = header.toBytes();
        dst[pos] = hbytes[0];
        dst[pos + 1] = hbytes[1];
        pos += 2;

        const len_bytes = WebsocketHeader.lengthByteCount(content_byte_len);
        if (len_bytes == 2) {
            dst[pos] = u8((content_byte_len >> 8) & 0xFF);
            dst[pos + 1] = u8(content_byte_len & 0xFF);
            pos += 2;
        } else if (len_bytes == 8) {
            const v: u64 = u64(content_byte_len);
            dst[pos] = u8((v >> 56) & 0xFF);
            dst[pos + 1] = u8((v >> 48) & 0xFF);
            dst[pos + 2] = u8((v >> 40) & 0xFF);
            dst[pos + 3] = u8((v >> 32) & 0xFF);
            dst[pos + 4] = u8((v >> 24) & 0xFF);
            dst[pos + 5] = u8((v >> 16) & 0xFF);
            dst[pos + 6] = u8((v >> 8) & 0xFF);
            dst[pos + 7] = u8(v & 0xFF);
            pos += 8;
        }

        let mask: [4]u8 = [ 0, 0, 0, 0 ];
        if (kind.masked) {
            mask = Mask.generate();
            dst[pos] = mask[0];
            dst[pos + 1] = mask[1];
            dst[pos + 2] = mask[2];
            dst[pos + 3] = mask[3];
            pos += 4;
        }

        const payload_dst = dst[pos..pos + content_byte_len];
        switch (_.kind) {
            .Utf16 => {
                * = unsafe { Bun__WsClient__writeUtf16AsUtf8(_.utf16.ptr, _.utf16.len, payload_dst.ptr, content_byte_len) };
                if (kind.masked) { Mask.fillInPlace(mask, payload_dst); }
            },
            .Latin1 => {
                if (_.bytes.len != content_byte_len) {
                    * = unsafe { Bun__WsClient__writeLatin1AsUtf8(_.bytes.ptr, _.bytes.len, payload_dst.ptr, content_byte_len) };
                    if (kind.masked) { Mask.fillInPlace(mask, payload_dst); }
                } else if (kind.masked) {
                    Mask.fill(mask, payload_dst, _.bytes);
                } else if (content_byte_len > 0) {
                    @memcpy(payload_dst, _.bytes);
                }
            },
            .Bytes => {
                if (kind.masked) {
                    Mask.fill(mask, payload_dst, _.bytes);
                } else if (content_byte_len > 0) {
                    @memcpy(payload_dst, _.bytes);
                }
            },
        }
    }
}

pub enum EncodedKind: u8 { Nothing = 0, Inline = 1, Queued = 2 }

pub struct EncodedResult {
    kind: EncodedKind = .Nothing,
    inline_len: usize = 0,

    static fn nothing(): EncodedResult { return EncodedResult{ kind: .Nothing, inline_len: 0 }; }
    static fn inlineLen(len: usize): EncodedResult { return EncodedResult{ kind: .Inline, inline_len: len }; }
    static fn queued(): EncodedResult { return EncodedResult{ kind: .Queued, inline_len: 0 }; }
}

// ── Deterministic RAII Buffers & Guards ──

/// Owned contiguous byte buffer with deterministic `~init()` deallocation.
pub struct OwnedBytes {
    ptr: ([*]u8!)? = null,
    len: usize = 0,
    cap: usize = 0,

    static fn init(): OwnedBytes { return OwnedBytes{ ptr: null, len: 0, cap: 0 }; }

    static fn fromRaw(raw: RawMutSlice): OwnedBytes {
        return OwnedBytes{ ptr: raw.ptr, len: raw.len, cap: raw.len };
    }

    static fn fromSlice(data: []const u8): OwnedBytes {
        let b = OwnedBytes.init();
        b.append(data);
        return b;
    }

    fn isEmpty(): bool { return _.len == 0; }
    fn byteLen(): usize { return _.len; }

    fn slice(): []const u8 {
        if (_.len == 0) return "";
        if (p := _.ptr) return unsafe { p[0.._.len] };
        return "";
    }

    fn ensureCapacity(*_, additional: usize) {
        const needed = _.len + additional;
        if (needed <= _.cap) return;
        let new_cap: usize = if (_.cap == 0) 64 else _.cap * 2;
        while (new_cap < needed) { new_cap = new_cap * 2; }
        const next = unsafe { Bun__WsClient__realloc(_.ptr, _.cap, new_cap) };
        if (next == null) { unsafe { Bun__WsClient__handleOom(); } }
        _.ptr = next;
        _.cap = new_cap;
    }

    fn append(*_, data: []const u8) {
        if (data.len == 0) return;
        _.ensureCapacity(data.len);
        if (_.ptr != null) {
            let p = _.ptr.?;
            unsafe { @memcpy(p[_.len.._.len + data.len], data); }
            _.len += data.len;
        }
    }

    fn prepend(*_, prefix: []const u8) {
        if (prefix.len == 0) return;
        let merged = OwnedBytes.init();
        merged.ensureCapacity(prefix.len + _.len);
        merged.append(prefix);
        merged.append(_.slice());
        _.~init();
        _.ptr = merged.ptr;
        _.len = merged.len;
        _.cap = merged.cap;
        merged.ptr = null;
        merged.len = 0;
        merged.cap = 0;
    }

    fn take(*_): OwnedBytes {
        const out = OwnedBytes{ ptr: _.ptr, len: _.len, cap: _.cap };
        _.ptr = null;
        _.len = 0;
        _.cap = 0;
        return out;
    }

    fn clear(*_) { _.len = 0; }

    ~init() {
        if (p := _.ptr) {
            if (_.cap > 0) { unsafe { Bun__WsClient__free(p, _.cap); } }
        }
        _.ptr = null;
        _.len = 0;
        _.cap = 0;
    }
}

/// Dynamic linear FIFO ring buffer mirroring `LinearFifo<u8, DynamicBuffer<u8>>` with `~init()`.
pub struct LinearRingBuffer {
    ptr: ([*]u8!)? = null,
    head: usize = 0,
    count: usize = 0,
    cap: usize = 0,

    static fn init(): LinearRingBuffer {
        return LinearRingBuffer{ ptr: null, head: 0, count: 0, cap: 0 };
    }

    fn readableLength(): usize { return _.count; }
    fn capacity(): usize { return _.cap; }

    fn readableSlice(offset: usize): []const u8 {
        if (offset >= _.count || _.cap == 0) return "";
        if (p := _.ptr) {
            const start = (_.head + offset) % _.cap;
            const avail = _.count - offset;
            const contiguous = _.cap - start;
            const n = if (avail < contiguous) avail else contiguous;
            return unsafe { p[start..start + n] };
        }
        return "";
    }

    fn discard(*_, n: usize) {
        const drop_n = if (n < _.count) n else _.count;
        if (_.cap > 0) { _.head = (_.head + drop_n) % _.cap; }
        _.count -= drop_n;
    }

    fn resetHeadIfEmpty(*_) { if (_.count == 0) _.head = 0; }

    fn ensureTotalCapacity(*_, min_cap: usize): bool {
        if (min_cap <= _.cap) return true;
        let new_cap: usize = if (_.cap == 0) 256 else _.cap * 2;
        while (new_cap < min_cap) { new_cap = new_cap * 2; }
        const new_ptr = unsafe { Bun__WsClient__alloc(new_cap) };
        if (new_ptr == null) return false;
        let dst = new_ptr.?;
        if (_.count > 0 && _.ptr != null) {
            const first = _.readableSlice(0);
            unsafe { @memcpy(dst[0..first.len], first); }
            if (first.len < _.count) {
                const second = _.readableSlice(first.len);
                unsafe { @memcpy(dst[first.len..first.len + second.len], second); }
            }
        }
        if (old_p := _.ptr) {
            if (_.cap > 0) { unsafe { Bun__WsClient__free(old_p, _.cap); } }
        }
        _.ptr = new_ptr;
        _.head = 0;
        _.cap = new_cap;
        return true;
    }

    fn ensureContiguousTail(*_, needed: usize): bool {
        if (_.count == 0) _.head = 0;
        if (_.head + _.count + needed <= _.cap) return true;
        // Realign in-place if total capacity is sufficient, otherwise grow.
        if (_.count + needed <= _.cap && _.ptr != null) {
            let new_ptr = unsafe { Bun__WsClient__alloc(_.cap) };
            if (new_ptr == null) return false;
            let dst = new_ptr.?;
            if (_.count > 0) {
                const first = _.readableSlice(0);
                unsafe { @memcpy(dst[0..first.len], first); }
                if (first.len < _.count) {
                    const second = _.readableSlice(first.len);
                    unsafe { @memcpy(dst[first.len..first.len + second.len], second); }
                }
            }
            if (old_p := _.ptr) { unsafe { Bun__WsClient__free(old_p, _.cap); } }
            _.ptr = new_ptr;
            _.head = 0;
            return true;
        }
        return _.ensureTotalCapacity(_.count + needed);
    }

    fn writeBytes(*_, data: []const u8): bool {
        if (data.len == 0) return true;
        if (!_.ensureContiguousTail(data.len)) return false;
        if (_.ptr != null) {
            let p = _.ptr.?;
            const write_pos = _.head + _.count;
            unsafe { @memcpy(p[write_pos..write_pos + data.len], data); }
            _.count += data.len;
        }
        return true;
    }

    fn reserveWritable(*_, n: usize): ([]u8)? {
        if (!_.ensureContiguousTail(n)) return null;
        if (_.ptr != null) {
            let p = _.ptr.?;
            const start = _.head + _.count;
            _.count += n;
            return unsafe { p[start..start + n] };
        }
        return null;
    }

    fn replaceWithEmpty(*_): LinearRingBuffer {
        const out = LinearRingBuffer{ ptr: _.ptr, head: _.head, count: _.count, cap: _.cap };
        _.ptr = null;
        _.head = 0;
        _.count = 0;
        _.cap = 0;
        return out;
    }

    fn restoreFrom(*_, move other: LinearRingBuffer) {
        _.~init();
        let src = move other;
        _.ptr = src.ptr;
        _.head = src.head;
        _.count = src.count;
        _.cap = src.cap;
        src.ptr = null;
        src.head = 0;
        src.count = 0;
        src.cap = 0;
    }

    ~init() {
        if (p := _.ptr) {
            if (_.cap > 0) { unsafe { Bun__WsClient__free(p, _.cap); } }
        }
        _.ptr = null;
        _.head = 0;
        _.count = 0;
        _.cap = 0;
    }
}

/// RAII guard for entering/exiting the VM event-loop scope without checkpoint.
pub struct EventLoopScopeGuard {
    scope: EventLoopScopePtr = null,

    static fn enter(): EventLoopScopeGuard {
        return EventLoopScopeGuard{
            scope: unsafe { Bun__WsClient__vmEnterEventLoopScopeWithoutCheckpoint() },
        };
    }

    ~init() {
        if (_.scope != null) {
            unsafe { Bun__WsClient__vmExitEventLoopScope(_.scope); }
            _.scope = null;
        }
    }
}

/// RAII guard for owned permessage-deflate context.
pub struct OwnedDeflate {
    handle: DeflateHandle = null,

    static fn none(): OwnedDeflate { return OwnedDeflate{ handle: null }; }

    static fn create(params_ptr: *const u8!, role: Role): OwnedDeflate {
        return OwnedDeflate{ handle: unsafe { Bun__WsClient__deflateInit(params_ptr, @intFromEnum(role)) } };
    }

    fn isPresent(): bool { return _.handle != null; }

    fn reset(*_) { _.~init(); }

    ~init() {
        if (_.handle != null) {
            unsafe { Bun__WsClient__deflateDrop(_.handle); }
            _.handle = null;
        }
    }
}

/// RAII guard for `OwnedSslCtx` inherited from upgrade client.
pub struct OwnedSslCtx {
    handle: SslCtxHandle = null,

    static fn none(): OwnedSslCtx { return OwnedSslCtx{ handle: null }; }
    static fn fromHandle(h: SslCtxHandle): OwnedSslCtx { return OwnedSslCtx{ handle: h }; }

    fn reset(*_) { _.~init(); }

    ~init() {
        if (_.handle != null) {
            unsafe { Bun__WsClient__sslCtxDrop(_.handle); }
            _.handle = null;
        }
    }
}

/// RAII guard for `KeepAlive` handle.
pub struct OwnedKeepAlive {
    handle: KeepAliveHandle = null,

    static fn init(): OwnedKeepAlive {
        return OwnedKeepAlive{ handle: unsafe { Bun__WsClient__keepAliveInit() } };
    }

    fn refLoop(ctx: LoopCtxPtr) {
        if (_.handle != null) { unsafe { Bun__WsClient__keepAliveRef(_.handle, ctx); } }
    }

    fn unrefLoop(ctx: LoopCtxPtr) {
        if (_.handle != null) { unsafe { Bun__WsClient__keepAliveUnref(_.handle, ctx); } }
    }

    ~init() {
        if (_.handle != null) {
            unsafe { Bun__WsClient__keepAliveDrop(_.handle); }
            _.handle = null;
        }
    }
}

// ── Helper Functions ──

fn rawToSlice(raw: RawSlice): []const u8 {
    if (raw.len == 0) return "";
    if (p := raw.ptr) return unsafe { p[0..raw.len] };
    return "";
}

fn logClient(msg: string) {
    unsafe { Bun__WsClient__scopedLog(msg.ptr, msg.len); }
}

pub struct ControlPayloadResult {
    ready: bool,
    payload: [MAX_CONTROL_PAYLOAD]u8,
    len: usize,
}

pub struct CloseReceivedState {
    has_value: bool = false,
    code: u16 = 1006,
    reason: BunStringHandle = null,

    static fn none(): CloseReceivedState {
        return CloseReceivedState{ has_value: false, code: 1006, reason: null };
    }

    fn set(*_, code: u16, reason: BunStringHandle) {
        if (_.reason != null) { unsafe { Bun__WsClient__bunStringDrop(_.reason); } }
        _.has_value = true;
        _.code = code;
        _.reason = reason;
    }

    fn take(*_): CloseReceivedState {
        const out = CloseReceivedState{
            has_value: _.has_value,
            code: _.code,
            reason: _.reason,
        };
        _.has_value = false;
        _.code = 1006;
        _.reason = null;
        return out;
    }

    ~init() {
        if (_.reason != null) {
            unsafe { Bun__WsClient__bunStringDrop(_.reason); }
            _.reason = null;
        }
        _.has_value = false;
    }
}

// ── WebSocketClient (Unified SSL / Non-SSL State Machine) ──

pub struct WebSocketClient {
    ssl: bool = false,
    ref_count: usize = 1,

    tcp: SocketPtr = null,
    owner: WebSocketOwnerPtr = null,

    receive_state: ReceiveState = .NeedHeader,
    receiving_type: Opcode = .ResB,
    // Start with final=true so we validate the first frame (RFC 6455 §5.4).
    receiving_is_final: bool = true,

    /// Payload of the control frame being read.
    control_payload: [MAX_CONTROL_PAYLOAD]u8 = [0; MAX_CONTROL_PAYLOAD],
    control_payload_len: u8 = 0,
    /// A Ping/Pong/Close payload is partially buffered in `control_payload`.
    control_frame_started: bool = false,
    /// Server only.
    unmask: Unmask = Unmask{ key: [ 0, 0, 0, 0 ], key_len: 0, payload_state: .NeedHeader },
    /// We wrote or queued our Close frame. No frame may follow it (RFC 6455 §5.5.1).
    close_sent: bool = false,
    /// Code and reason from the peer's Close frame, reported by `close` event (RFC 6455 §7.1.5).
    close_received: CloseReceivedState,
    /// We flushed our Close frame, stopped reading and half-closed the connection.
    sent_fin: bool = false,

    receive_body_remain: usize = 0,
    receive_buffer: LinearRingBuffer,
    send_buffer: LinearRingBuffer,
    poll_ref: OwnedKeepAlive,

    has_header_fragment: bool = false,
    header_fragment: u8 = 0,

    payload_length_frame_bytes: [8]u8 = [ 0, 0, 0, 0, 0, 0, 0, 0 ],
    payload_length_frame_len: u8 = 0,

    /// Bytes not parsed yet (arrived with 101, re-entrant `feed`, or cut-off remainder).
    initial_data: OwnedBytes,
    /// A `feed` call is on the stack.
    parsing: bool = false,
    options: ConnectedOptions,
    deflate: OwnedDeflate,
    compressed: Compressed = .No,

    /// `us_ssl_ctx_t` inherited from the upgrade client when built with a custom CA.
    secure: OwnedSslCtx,
    /// Hostname the upgrade client verified (re-checked on TLS renegotiation).
    verified_hostname: OwnedBytes,

    transport_kind: TransportKind = .Socket,
    tunnel: TunnelPtr = null,

    // ── Identity & Accessors ──

    fn allocTypeName(): string {
        if (_.ssl) return ALLOC_TYPE_NAME_SSL;
        return ALLOC_TYPE_NAME_PLAIN;
    }

    fn tunnelHandle(): *!? {
        if (_.transport_kind == .Tunnel) return _.tunnel;
        return null;
    }

    fn maxPayloadLength(): usize {
        if (_.options.max_payload_length == 0) return USIZE_MAX_VAL;
        return _.options.max_payload_length;
    }

    // ── Lifecycle & Teardown ──

    fn clearData(*_) {
        logClient("clearData");
        _.poll_ref.unrefLoop(unsafe { Bun__WsClient__vmLoopCtx() });
        _.clearReceiveBuffers(true);
        _.clearSendBuffers(true);
        let dropped_initial = _.initial_data.take();
        drop(dropped_initial);
        _.control_frame_started = false;
        _.control_payload_len = 0;
        _.compressed = .No;
        _.deflate.reset();
        _.secure.reset();
        if (_.transport_kind == .Tunnel && _.tunnel != null) {
            unsafe { Bun__WsClient__tunnelDeref(_.tunnel); }
            _.tunnel = null;
        }
        _.transport_kind = .Socket;
    }

    /// Implements `terminate()`. In `ws_mode` this only closes the socket so `handleClose` /
    /// `handleTunnelClose` still parse `initial_data`, though replies can no longer be sent.
    fn cancel(*_) {
        logClient("cancel");
        if (_.transport_kind == .Stream) {
            const scope = EventLoopScopeGuard.enter();
            * = scope.scope;
            _.finish(Outcome.closed());
            return;
        }
        if (_.transport_kind == .Socket && _.options.ws_mode) {
            const scope = EventLoopScopeGuard.enter();
            * = scope.scope;
            if (_.tcp != null) { unsafe { Bun__WsClient__socketCloseNow(_.ssl, _.tcp); } }
            return;
        }
        if (_.transport_kind == .Tunnel && _.options.ws_mode) {
            if (_.tunnel != null && unsafe { Bun__WsClient__tunnelHasSocket(_.tunnel) }) {
                const scope = EventLoopScopeGuard.enter();
                * = scope.scope;
                _.handleTunnelClose();
            }
            return;
        }
        _.finish(Outcome.closed());
    }

    /// Closes underlying Socket/Tunnel without invoking JS callbacks.
    fn dropConnection(*_, mode: CloseMode) {
        const tunnel_ptr = _.tunnelHandle();
        if (tunnel_ptr != null) { unsafe { Bun__WsClient__tunnelRef(tunnel_ptr); } }
        defer {
            if (tunnel_ptr != null) { unsafe { Bun__WsClient__tunnelDeref(tunnel_ptr); } }
        }
        _.receive_state = .Closed;
        const tcp_sock = _.tcp;
        _.clearData();
        if (tunnel_ptr != null) {
            unsafe { Bun__WsClient__tunnelCloseSocket(tunnel_ptr, mode == .Reset); }
        } else { mode.closeSocket(_.ssl, tcp_sock); }
    }

    /// The single teardown path. Reports outcome to owner; clean close iff both Close frames exchanged.
    fn finish(*_, outcome: Outcome) {
        const ws = _.owner;
        if (ws == null) {
            if (outcome.kind == .Failed && outcome.detail != null) {
                unsafe { Bun__WsClient__bunStringDrop(outcome.detail); }
            }
            return;
        }
        _.owner = null;
        unsafe { Bun__WsClient__vmMarkBinding(); }
        const buffered = _.bufferedAmount();
        let received = _.close_received.take();
        const is_stream = _.transport_kind == .Stream;
        _.dropConnection(.Fin);
        if (is_stream) {
            unsafe { Bun__WsClient__ownerStreamDestroy(ws); }
        }
        if (outcome.kind == .Failed) {
            unsafe { Bun__WsClient__ownerDidFail(ws, @intFromEnum(outcome.error_code), buffered, outcome.detail); }
        } else {
            const was_clean = received.has_value && _.sent_fin;
            const code: u16 = if (received.has_value) received.code else 1006;
            const reason: BunStringHandle = if (received.has_value && received.reason != null)
                received.reason
            else
                unsafe { Bun__WsClient__bunStringEmpty() };
            // Ownership of `reason` transfers to ownerDidClose; clear so `~init` won't double-drop.
            received.reason = null;
            unsafe { Bun__WsClient__ownerDidClose(ws, code, reason, was_clean, buffered); }
        }
    }

    /// Ignore everything received after a Close frame (RFC 6455 §5.5.1) or after a failure.
    fn stopReading(*_) {
        _.receive_state = .Closed;
        _.clearReceiveBuffers(true);
    }

    fn fail(*_, code: ErrorCode) {
        _.failWithDetail(code, unsafe { Bun__WsClient__bunStringEmpty() });
    }

    /// Fail the connection (RFC 6455 §7.1.7): send a best-effort Close frame with the reason.
    fn failWithDetail(*_, code: ErrorCode, detail: BunStringHandle) {
        const ws = _.owner;
        if (ws == null) {
            if (detail != null) { unsafe { Bun__WsClient__bunStringDrop(detail); } }
            return;
        }
        logClient(code.asName());
        const err_info = code.info();
        if (close_code := err_info.close_code) {
            const be: [2]u8 = [ u8((close_code >> 8) & 0xFF), u8(close_code & 0xFF) ];
            _.sendClose(be[0..2]);
            if (!_.options.ws_mode) {
                _.finish(Outcome.failed(code, detail));
                return;
            }
            _.stopReading();
            unsafe { Bun__WsClient__ownerDidError(ws, @intFromEnum(code), detail); }
            _.sendFinIfDone();
        } else { _.finish(Outcome.failed(code, detail)); }
    }

    // ── TLS Handshake & Socket Close Events ──

    fn handleHandshake(*_, socket: SocketPtr, success: i32, ssl_error: VerifyErrorInfo) {
        unsafe { Bun__WsClient__vmMarkBinding(); }
        logClient("onHandshake");
        const ws = _.owner;
        if (ws == null) return;
        if (success == 0) { _.reportTlsError(ssl_error); }
        const host = _.verified_hostname.slice();
        const accepted = unsafe {
            Bun__WsClient__ownerAcceptsTlsPeer(
                ws,
                TLS_HANDSHAKE_RENEGOTIATION,
                _.ssl,
                socket,
                success == 1 && ssl_error.error_no == 0,
                host.ptr,
                host.len,
            )
        };
        if (!accepted) {
            _.parseInitialData();
            _.fail(.TlsHandshakeFailed);
        }
    }

    fn reportCloseError(tls: bool, socket: SocketPtr, code: i32) {
        const send_err = unsafe { Bun__WsClient__socketRejectedSendError(tls, socket) };
        const direction: u8 = if (send_err == 0) DIRECTION_READ else DIRECTION_WRITE;
        const err_val: i32 = if (send_err == 0) code else send_err;
        const is_over = _.sent_fin && _.close_received.has_value;
        if (code > 2 && !(direction == DIRECTION_WRITE && is_over) && _.owner != null) {
            unsafe { Bun__WsClient__ownerDidCloseWithError(_.owner, err_val, direction); }
        }
    }

    fn reportTlsError(ssl_error: VerifyErrorInfo) {
        if (_.owner != null) {
            unsafe { Bun__WsClient__ownerDidFailTls(_.owner, ssl_error.reason_ptr, ssl_error.reason_len); }
        }
    }

    fn handleClose(*_, socket: SocketPtr, code: i32) {
        logClient("onClose");
        _.reportCloseError(_.ssl, socket, code);
        _.parseInitialData();
        _.finish(Outcome.closed());
    }

    // ── Receive & Send Buffer Management ──

    fn clearReceiveBuffers(*_, free_mem: bool) {
        const len = _.receive_buffer.readableLength();
        _.receive_buffer.discard(len);
        _.receive_buffer.resetHeadIfEmpty();
        if (free_mem) { _.receive_buffer.~init(); }
        _.receive_body_remain = 0;
    }

    fn clearSendBuffers(*_, free_mem: bool) {
        const len = _.send_buffer.readableLength();
        _.send_buffer.discard(len);
        if (free_mem) { _.send_buffer.~init(); }
    }

    fn dispatchCompressedData(*_, data: []const u8, kind: Opcode) {
        const scratch = unsafe { Bun__WsClient__takeInflateScratch() };
        defer { unsafe { Bun__WsClient__putBackInflateScratch(scratch); } }

        let status: u8 = 255;
        if (_.deflate.isPresent()) {
            status = unsafe {
                Bun__WsClient__deflateDecompress(
                    _.deflate.handle,
                    data.ptr,
                    data.len,
                    scratch,
                    _.maxPayloadLength(),
                )
            };
        }

        if (status == 255) {
            _.fail(.UnexpectedRsv1);
        } else if (status == DEFLATE_OK) {
            const decompressed = rawToSlice(unsafe { Bun__WsClient__inflateScratchSlice(scratch) });
            _.dispatchData(decompressed, kind);
        } else if (status == DEFLATE_ERR_CORRUPT) {
            _.fail(.InvalidCompressedData);
        } else if (status == DEFLATE_ERR_TOO_LARGE) {
            _.fail(.MessageTooBig);
        } else { _.fail(.FailedToAllocateMemory); }
    }

    fn dispatchData(*_, data: []const u8, kind: Opcode) {
        const out = _.owner;
        if (out == null) {
            _.clearData();
            return;
        }

        if (kind == .Text && unsafe { Bun__WsClient__ownerTakesTextAsUtf8(out) }) {
            if (!_.options.skip_utf8_validation && !unsafe { Bun__WsClient__isValidUtf8(data.ptr, data.len) }) {
                _.fail(.InvalidUtf8);
                return;
            }
            unsafe { Bun__WsClient__vmMarkBinding(); }
            unsafe { Bun__WsClient__ownerDidReceiveFrame(out, @intFromEnum(kind), data.ptr, data.len); }
            return;
        }

        if (kind == .Text) {
            const decoded = unsafe { Bun__WsClient__decodeUtf8ToBunString(data.ptr, data.len) };
            if (decoded.status == DECODE_INVALID_UTF8) {
                _.fail(.InvalidUtf8);
                return;
            }
            if (decoded.status == DECODE_OOM || unsafe { Bun__WsClient__bunStringIsDead(decoded.text) }) {
                if (decoded.text != null) { unsafe { Bun__WsClient__bunStringDrop(decoded.text); } }
                _.fail(.FailedToAllocateMemory);
                return;
            }
            unsafe { Bun__WsClient__vmMarkBinding(); }
            unsafe { Bun__WsClient__ownerDidReceiveText(out, decoded.text); }
            return;
        }

        if (kind == .Binary || kind == .Ping || kind == .Pong) {
            unsafe { Bun__WsClient__vmMarkBinding(); }
            unsafe { Bun__WsClient__ownerDidReceiveFrame(out, @intFromEnum(kind), data.ptr, data.len); }
            return;
        }

        _.fail(.UnexpectedOpcode);
    }

    fn bufferPayload(*_, data: []const u8): bool { return _.receive_buffer.writeBytes(data); }

    fn consume(*_, data: []const u8, left_in_fragment: usize, kind: Opcode, is_final: bool): usize {
        // Compressed fragments are always buffered: only the complete message can be inflated.
        if (_.compressed != .No) { return _.consumeCompressed(data, left_in_fragment, kind, is_final); }
        const frame_complete = data.len == left_in_fragment;

        if (is_final && frame_complete) {
            if (_.receive_buffer.readableLength() == 0) {
                _.dispatchData(data, kind);
                _.endUncompressedMessage();
                return data.len;
            }
            if (data.len == 0) {
                _.dispatchBufferedMessage(kind, false);
                return 0;
            }
        }

        if (data.len == 0) return 0;

        if (!_.bufferPayload(data)) { unsafe { Bun__WsClient__handleOom(); } }
        if (frame_complete) {
            _.receive_body_remain = 0;
            if (is_final) { _.dispatchBufferedMessage(kind, false); }
        }
        return data.len;
    }

    fn consumeCompressed(*_, data: []const u8, left_in_fragment: usize, kind: Opcode, is_final: bool): usize {
        if (data.len > 0) {
            if (!_.bufferPayload(data)) { unsafe { Bun__WsClient__handleOom(); } }
        }
        if (data.len == left_in_fragment) {
            _.receive_body_remain = 0;
            if (is_final) { _.dispatchBufferedMessage(kind, true); }
        }
        return data.len;
    }

    fn dispatchBufferedMessage(*_, kind: Opcode, is_compressed: bool) {
        // Take the ring buffer first: `dispatch*` can re-enter `clearReceiveBuffers(true)`.
        let buf = _.receive_buffer.replaceWithEmpty();
        const slice = buf.readableSlice(0);
        if (is_compressed) {
            _.dispatchCompressedData(slice, kind);
        } else { _.dispatchData(slice, kind); }
        _.receive_buffer.restoreFrom(move buf);
        _.clearReceiveBuffers(false);
        if (is_compressed) {
            _.compressed = .No;
        } else { _.endUncompressedMessage(); }
    }

    fn endUncompressedMessage(*_) {
        if (_.compressed == .Message) { _.compressed = .Frame; }
    }

    // ── Incoming Frame Parser Loop ──

    fn handleData(*_, data: []const u8) {
        _.parseInitialData();
        _.handleDataLoop(data);
    }

    fn deliverInitialData(*_) {
        if (_.transport_kind == .Stream) {
            _.parseFed("");
        } else if (_.owner != null && !unsafe { Bun__WsClient__ownerIsPaused(_.owner) }) {
            _.parseInitialData();
        }
    }

    fn parseInitialData(*_) {
        const initial = _.initial_data.take();
        if (!initial.isEmpty()) { _.handleDataLoop(initial.slice()); }
    }

    fn isCutOff(): bool {
        return _.parsing && unsafe { Bun__WsClient__vmHasPendingTerminationException() };
    }

    fn putBack(*_, data: []const u8) { _.initial_data.prepend(data); }

    fn handleDataLoop(*_, data: []const u8) {
        let cursor = RecvCursor{
            data: data,
            state: _.receive_state,
            body_remain: _.receive_body_remain,
            is_final: _.receiving_is_final,
            last_data_type: _.receiving_type,
        };

        while (true) {
            if (_.receive_state == .Closed) return;
            logClient(cursor.state.asName());

            let step: ParseStep = .Terminated;
            switch (cursor.state) {
                .NeedHeader => step = _.recvFrameHeader(*cursor),
                .ExtendedPayloadLength16 => step = _.recvExtendedPayloadLength(*cursor, 2),
                .ExtendedPayloadLength64 => step = _.recvExtendedPayloadLength(*cursor, 8),
                .Ping => step = _.recvPingOrPong(*cursor, .Ping),
                .Pong => step = _.recvPingOrPong(*cursor, .Pong),
                .NeedBody => step = _.recvBody(*cursor),
                .Close => step = _.recvClose(*cursor),
                .MaskKey => step = _.recvMaskKey(*cursor),
                .MaskedBody => step = _.recvMaskedBody(*cursor),
                .Closed => step = .Terminated,
            }

            if (step == .Continue && cursor.state == .NeedHeader && _.isCutOff()) {
                _.putBack(cursor.data);
                break;
            }
            if (step == .NeedMoreData) break;
            if (step == .Terminated) return;
        }

        if (_.receive_state == .Closed) return;
        _.receive_state = cursor.state;
        _.receiving_type = cursor.last_data_type;
        _.receive_body_remain = cursor.body_remain;
    }

    fn recvFailed(*_, code: ErrorCode): ParseStep {
        _.fail(code);
        return .Terminated;
    }

    fn recvFailedWithValue(*_, code: ErrorCode, value: usize): ParseStep {
        const detail = unsafe { Bun__WsClient__bunStringFormatUsize(value) };
        _.failWithDetail(code, detail);
        return .Terminated;
    }

    fn recvFrameHeader(*_, cursor: *RecvCursor): ParseStep {
        if (cursor.data.len < 2) {
            if (cursor.data.len == 0) return .NeedMoreData;
            if (!_.has_header_fragment) {
                _.has_header_fragment = true;
                _.header_fragment = cursor.data[0];
                return .NeedMoreData;
            }
        }

        let header_bytes: [2]u8 = [ 0, 0 ];
        if (_.has_header_fragment) {
            header_bytes[0] = _.header_fragment;
            header_bytes[1] = cursor.data[0];
            _.has_header_fragment = false;
            cursor.data = cursor.data[1..cursor.data.len];
        } else {
            header_bytes[0] = cursor.data[0];
            header_bytes[1] = cursor.data[1];
            cursor.data = cursor.data[2..cursor.data.len];
        }

        const parsed = parseWebsocketHeader(header_bytes, _.options.role);
        if (!parsed.ok) {
            if (parsed.error_code == .UnsupportedControlFrame) {
                return _.recvFailedWithValue(parsed.error_code, usize(header_bytes[0] & 0x0F));
            }
            return _.recvFailed(parsed.error_code);
        }

        const header = parsed.header;
        cursor.state = header.next;
        cursor.body_remain = header.payload_len;
        cursor.is_final = header.is_final;

        if (header.opcode == .Continue) {
            if (_.receiving_is_final) {
                return _.recvFailedWithValue(.UnexpectedOpcode, usize(@intFromEnum(header.opcode)));
            }
            _.receiving_is_final = header.is_final;
        } else if (header.opcode == .Text || header.opcode == .Binary) {
            if (!_.receiving_is_final) {
                return _.recvFailedWithValue(.UnexpectedOpcode, usize(@intFromEnum(header.opcode)));
            }
            _.receiving_is_final = header.is_final;
            cursor.last_data_type = header.opcode;
        } else if (header.opcode.isControl() && !header.is_final) {
            return _.recvFailed(.ControlFrameIsFragmented);
        }

        // RFC 7692 §6.1: RSV1 only allowed on first frame of a data message when deflate negotiated.
        const is_data_start = header.opcode == .Text || header.opcode == .Binary;
        if (header.compressed && (!is_data_start || !_.deflate.isPresent())) { return _.recvFailed(.UnexpectedRsv1); }

        if (is_data_start) {
            _.compressed = if (header.compressed) .Message else .No;
        } else if (header.opcode == .Continue && _.compressed == .Frame) {
            _.compressed = .No;
        }

        if (_.validatePayloadLength(cursor) == .Terminated) { return .Terminated; }

        // An empty final message still dispatches ("", ArrayBuffer(0), ...).
        if (cursor.body_remain == 0 && cursor.state == .NeedBody && cursor.is_final) {
            * = _.consume("", 0, cursor.last_data_type, true);
            cursor.state = .NeedHeader;
            _.compressed = .No;
            if (cursor.data.len == 0) return .NeedMoreData;
        }
        return .Continue;
    }

    fn recvExtendedPayloadLength(*_, cursor: *RecvCursor, byte_size: usize): ParseStep {
        if (cursor.data.len == 0) return .NeedMoreData;

        const start = usize(_.payload_length_frame_len);
        const rem = byte_size - start;
        const total_received = if (rem < cursor.data.len) rem else cursor.data.len;
        let i: usize = 0;
        while (i < total_received) : (i += 1) {
            _.payload_length_frame_bytes[start + i] = cursor.data[i];
        }
        _.payload_length_frame_len = u8(start + total_received);
        cursor.data = cursor.data[total_received..cursor.data.len];

        if (usize(_.payload_length_frame_len) < byte_size) { return .NeedMoreData; }

        let length: u64 = 0;
        if (byte_size == 2) {
            length = (u64(_.payload_length_frame_bytes[0]) << 8) | u64(_.payload_length_frame_bytes[1]);
        } else {
            length = (u64(_.payload_length_frame_bytes[0]) << 56)
                | (u64(_.payload_length_frame_bytes[1]) << 48)
                | (u64(_.payload_length_frame_bytes[2]) << 40)
                | (u64(_.payload_length_frame_bytes[3]) << 32)
                | (u64(_.payload_length_frame_bytes[4]) << 24)
                | (u64(_.payload_length_frame_bytes[5]) << 16)
                | (u64(_.payload_length_frame_bytes[6]) << 8)
                | u64(_.payload_length_frame_bytes[7]);
        }
        if (length > MAX_PAYLOAD_LENGTH) { return _.recvFailed(.UnsupportedPayloadLength); }

        cursor.body_remain = usize(length);
        _.payload_length_frame_len = 0;
        cursor.state = .NeedBody;
        return _.validatePayloadLength(cursor);
    }

    fn validatePayloadLength(*_, cursor: *RecvCursor): ParseStep {
        const length = cursor.body_remain;
        if (cursor.state == .NeedBody) {
            const buffered_len = _.receive_buffer.readableLength();
            const max_len = _.maxPayloadLength();
            if (length > max_len || buffered_len > max_len - length) { return _.recvFailed(.MessageTooBig); }
        } else if (cursor.state == .Ping || cursor.state == .Pong || cursor.state == .Close) {
            if (length > MAX_CONTROL_PAYLOAD || (length == 1 && cursor.state == .Close)) {
                return _.recvFailedWithValue(.InvalidControlFrame, length);
            }
        }

        if (_.options.role == .Server) { cursor.state = _.expectMaskKey(cursor.state); }
        return .Continue;
    }

    fn expectMaskKey(*_, next: ReceiveState): ReceiveState {
        if (next == .ExtendedPayloadLength16 || next == .ExtendedPayloadLength64) { return next; }
        const payload_state: ReceiveState = if (next == .NeedBody) .MaskedBody else next;
        _.unmask = Unmask.init(payload_state);
        return .MaskKey;
    }

    fn recvMaskKey(*_, cursor: *RecvCursor): ParseStep {
        const start = usize(_.unmask.key_len);
        const need = 4 - start;
        const take = if (need < cursor.data.len) need else cursor.data.len;
        let i: usize = 0;
        while (i < take) : (i += 1) {
            _.unmask.key[start + i] = cursor.data[i];
        }
        _.unmask.key_len = u8(start + take);
        cursor.data = cursor.data[take..cursor.data.len];

        if (_.unmask.key_len < 4) return .NeedMoreData;
        cursor.state = _.unmask.payload_state;
        return .Continue;
    }

    fn recvMaskedBody(*_, cursor: *RecvCursor): ParseStep {
        const chunk_len = if (cursor.body_remain < cursor.data.len) cursor.body_remain else cursor.data.len;
        const chunk = cursor.data[0..chunk_len];
        const rest = cursor.data[chunk_len..cursor.data.len];

        if (chunk.len > 0) {
            if (dst := _.receive_buffer.reserveWritable(chunk.len)) {
                _.unmask.unmaskInto(dst, chunk);
            } else {
                unsafe { Bun__WsClient__handleOom(); }
            }
        }

        cursor.body_remain -= chunk.len;
        cursor.data = rest;
        if (cursor.body_remain == 0) {
            cursor.state = .NeedHeader;
            if (cursor.is_final) { _.dispatchBufferedMessage(cursor.last_data_type, _.compressed != .No); }
        }
        if (cursor.data.len == 0) return .NeedMoreData;
        return .Continue;
    }

    /// While `control_frame_started`, `cursor.body_remain` counts bytes buffered so far.
    fn bufferControlPayload(*_, cursor: *RecvCursor): ControlPayloadResult {
        if (!_.control_frame_started) {
            _.control_payload_len = u8(cursor.body_remain);
            cursor.body_remain = 0;
            _.control_frame_started = true;
        }
        const payload_len = usize(_.control_payload_len);

        if (cursor.data.len > 0) {
            const avail = cursor.body_remain + cursor.data.len;
            const total_received = if (payload_len < avail) payload_len else avail;
            const copied = total_received - cursor.body_remain;
            let i: usize = 0;
            while (i < copied) : (i += 1) {
                _.control_payload[cursor.body_remain + i] = cursor.data[i];
            }
            cursor.body_remain = total_received;
            cursor.data = cursor.data[copied..cursor.data.len];
        }

        if (payload_len > cursor.body_remain) {
            return ControlPayloadResult{ ready: false, payload: [0; MAX_CONTROL_PAYLOAD], len: 0 };
        }

        let payload = _.control_payload;
        if (_.options.role == .Server && payload_len > 0) {
            const k = _.unmask.key;
            unsafe { Bun__WsClient__maskFillInPlace(&k, &payload[0], payload_len, false); }
        }
        _.control_frame_started = false;
        return ControlPayloadResult{ ready: true, payload: payload, len: payload_len };
    }

    fn recvPingOrPong(*_, cursor: *RecvCursor, opcode: Opcode): ParseStep {
        const res = _.bufferControlPayload(cursor);
        if (!res.ready) return .NeedMoreData;
        const payload = res.payload[0..res.len];

        // Send Pong before dispatching `ping` so a listener calling close() won't precede the Pong.
        if (opcode == .Ping && _.options.auto_pong && _.bufferedAmount() <= AUTO_PONG_BACKPRESSURE_LIMIT) {
            _.sendPong(payload);
        }
        _.dispatchData(payload, opcode);

        cursor.state = .NeedHeader;
        cursor.body_remain = 0;
        if (cursor.data.len == 0) return .NeedMoreData;
        return .Continue;
    }

    fn recvBody(*_, cursor: *RecvCursor): ParseStep {
        const chunk_len = if (cursor.body_remain < cursor.data.len) cursor.body_remain else cursor.data.len;
        const chunk = cursor.data[0..chunk_len];
        const rest = cursor.data[chunk_len..cursor.data.len];
        const consumed = _.consume(chunk, cursor.body_remain, cursor.last_data_type, cursor.is_final);

        cursor.body_remain -= consumed;
        cursor.data = rest;
        if (cursor.body_remain == 0) { cursor.state = .NeedHeader; }
        if (cursor.data.len == 0) return .NeedMoreData;
        return .Continue;
    }

    /// Record peer's Close frame, echo it unless we already sent ours, and stop reading.
    fn recvClose(*_, cursor: *RecvCursor): ParseStep {
        const res = _.bufferControlPayload(cursor);
        if (!res.ready) return .NeedMoreData;
        const payload = res.payload[0..res.len];

        let code: u16 = 1005;
        let reason_for_state: BunStringHandle = null;
        let reason_for_cb: BunStringHandle = null;

        if (payload.len < 2) {
            code = 1005;
            reason_for_state = unsafe { Bun__WsClient__bunStringEmpty() };
            reason_for_cb = unsafe { Bun__WsClient__bunStringEmpty() };
        } else {
            code = (u16(payload[0]) << 8) | u16(payload[1]);
            const reason_bytes = payload[2..payload.len];
            if (!isValidCloseCode(code)) { return _.recvFailedWithValue(.InvalidCloseCode, usize(code)); }
            if (!_.options.skip_utf8_validation && !unsafe { Bun__WsClient__isValidUtf8(reason_bytes.ptr, reason_bytes.len) }) {
                return _.recvFailed(.InvalidUtf8);
            }
            reason_for_state = unsafe { Bun__WsClient__bunStringCloneUtf8(reason_bytes.ptr, reason_bytes.len) };
            reason_for_cb = unsafe { Bun__WsClient__bunStringClone(reason_for_state) };
        }

        _.close_received.set(code, reason_for_state);
        _.stopReading();
        _.sendClose(payload);
        if (_.owner != null) {
            unsafe { Bun__WsClient__ownerDidStartClosingHandshake(_.owner, code, reason_for_cb); }
        } else if (reason_for_cb != null) {
            unsafe { Bun__WsClient__bunStringDrop(reason_for_cb); }
        }
        _.sendFinIfDone();
        return .Terminated;
    }

    // ── Outgoing Frame Encoding, Compression & Transport Writes ──

    fn enqueueEncodedBytes(*_, bytes: []const u8) {
        if (_.hasBackpressure()) {
            _.copyToSendBuffer(bytes);
            if (_.tunnelHandle() == null) { _.sendBufferOut(); }
            return;
        }
        if (wrote := _.writeToTransport(bytes)) {
            if (wrote < bytes.len) { _.copyToSendBuffer(bytes[wrote..bytes.len]); }
        } else { _.finish(Outcome.closed()); }
    }

    /// Returns bytes written, or `null` if the write failed.
    fn writeToTransport(*_, bytes: []const u8): usize? {
        if (_.transport_kind == .Socket) {
            const n = unsafe { Bun__WsClient__socketWrite(_.ssl, _.tcp, bytes.ptr, bytes.len) };
            if (n < 0) return null;
            return usize(n);
        }
        if (_.transport_kind == .Tunnel) {
            if (_.tunnel == null) return null;
            let wrote: usize = 0;
            const ok = unsafe { Bun__WsClient__tunnelWrite(_.tunnel, bytes.ptr, bytes.len, &wrote) };
            if (ok) return wrote;
            // Tunnel that refuses a write took 0 bytes; writable/close callback follows.
            return 0;
        }
        if (_.owner == null) return null;
        unsafe { Bun__WsClient__ownerStreamWrite(_.owner, bytes.ptr, bytes.len); }
        return bytes.len;
    }

    fn copyToSendBuffer(*_, bytes: []const u8) {
        if (!_.send_buffer.writeBytes(bytes)) {
            unsafe { Bun__WsClient__handleOom(); }
        }
    }

    fn queueData(*_, bytes: OutgoingCopy, kind: FrameKind) {
        if (kind.deflate == .Never || !_.deflate.isPresent()) {
            _.queueDataUncompressed(bytes, kind);
            return;
        }

        const lens = bytes.frameAndContentLen(kind.masked);
        if (kind.deflate == .IfLargeEnough && lens.content_len < MIN_COMPRESS_SIZE) {
            _.queueDataUncompressed(bytes, kind);
            return;
        }

        // Transcode UTF-16 or non-ASCII Latin-1 into UTF-8 before compressing.
        let utf8_owned = OwnedBytes.init();
        let content_to_compress: []const u8 = "";
        switch (bytes.kind) {
            .Utf16 => {
                utf8_owned = OwnedBytes.fromRaw(unsafe {
                    Bun__WsClient__toUtf8AllocFromUtf16(bytes.utf16.ptr, bytes.utf16.len)
                });
                content_to_compress = utf8_owned.slice();
            },
            .Latin1 => {
                if (lens.content_len == bytes.bytes.len) {
                    content_to_compress = bytes.bytes;
                } else {
                    utf8_owned = OwnedBytes.fromRaw(unsafe {
                        Bun__WsClient__toUtf8AllocFromLatin1(bytes.bytes.ptr, bytes.bytes.len)
                    });
                    content_to_compress = utf8_owned.slice();
                }
            },
            .Bytes => content_to_compress = bytes.bytes,
        }

        let comp_ptr: ([*]u8!)? = null;
        let comp_len: usize = 0;
        let comp_cap: usize = 0;
        const ok = unsafe {
            Bun__WsClient__deflateCompress(
                _.deflate.handle,
                content_to_compress.ptr,
                content_to_compress.len,
                &comp_ptr,
                &comp_len,
                &comp_cap,
            )
        };
        const compressed = OwnedBytes{ ptr: comp_ptr, len: comp_len, cap: comp_cap };
        if (!ok) {
            _.queueDataUncompressed(bytes, kind);
            return;
        }

        const frame_size = WebsocketHeader.frameSize(compressed.byteLen(), kind.masked);
        if (dst := _.send_buffer.reserveWritable(frame_size)) {
            OutgoingCopy.copyCompressedInto(dst, compressed.slice(), kind);
        } else {
            unsafe { Bun__WsClient__handleOom(); }
        }
    }

    fn queueDataUncompressed(*_, bytes: OutgoingCopy, kind: FrameKind) {
        const lens = bytes.frameAndContentLen(kind.masked);
        if (dst := _.send_buffer.reserveWritable(lens.frame_len)) {
            bytes.copyInto(dst, lens.content_len, kind);
        } else {
            unsafe { Bun__WsClient__handleOom(); }
        }
    }

    fn debugAssertSocketWritable() {
        if (_.transport_kind == .Socket && _.tcp != null) {
            * = unsafe { Bun__WsClient__socketIsEstablished(_.ssl, _.tcp) };
        }
    }

    fn sendBufferOut(*_) {
        let buf = _.send_buffer.replaceWithEmpty();
        let write_failed = false;
        while (buf.readableLength() > 0) {
            const out_buf = buf.readableSlice(0);
            if (out_buf.len == 0) break;
            const slice_len = out_buf.len;
            if (wrote := _.writeToTransport(out_buf)) {
                buf.discard(wrote);
                if (wrote < slice_len) break;
            } else {
                write_failed = true;
                break;
            }
        }
        _.send_buffer.restoreFrom(move buf);
        if (write_failed) { _.finish(Outcome.closed()); }
    }

    fn sendPong(*_, payload: []const u8) {
        if (_.canSend()) { _.sendControlFrame(.Pong, payload); }
    }

    fn sendClose(*_, payload: []const u8) {
        if (!_.canSend()) return;
        logClient("Sending close");
        _.close_sent = true;
        if (!_.options.ws_mode) {
            * = _.resumeStream();
            _.armCloseTimeout();
        }
        _.sendControlFrame(.Close, payload);
    }

    fn armCloseTimeout() {
        const secs = closeTimeoutSeconds();
        if (_.transport_kind == .Socket) {
            if (_.tcp != null) { unsafe { Bun__WsClient__socketSetTimeout(_.ssl, _.tcp, secs); } }
        } else if (_.transport_kind == .Tunnel) {
            if (_.tunnel != null) { unsafe { Bun__WsClient__tunnelSetTimeout(_.tunnel, secs); } }
        }
    }

    fn sendControlFrame(*_, opcode: Opcode, payload: []const u8) {
        const kind = FrameKind{
            opcode: opcode,
            fin: true,
            deflate: .Never,
            masked: _.options.role == .Client,
        };
        const frame_size = WebsocketHeader.frameSize(payload.len, kind.masked);
        let frame_buf: [MAX_CONTROL_FRAME_SIZE]u8 = undefined;
        const c = OutgoingCopy.fromBytes(payload);
        c.copyInto(frame_buf[0..frame_size], payload.len, kind);
        _.enqueueEncodedBytes(frame_buf[0..frame_size]);
    }

    fn sendFinIfDone(*_) {
        if (_.sent_fin || !_.close_sent || _.hasBackpressure() || _.receive_state != .Closed) { return; }
        _.sent_fin = true;
        if (_.transport_kind == .Socket) {
            if (_.tcp != null) { unsafe { Bun__WsClient__socketShutdown(_.ssl, _.tcp); } }
        } else if (_.transport_kind == .Tunnel) {
            if (_.tunnel != null) { unsafe { Bun__WsClient__tunnelEnd(_.tunnel); } }
        } else if (_.owner != null) {
            unsafe { Bun__WsClient__ownerStreamEnd(_.owner); }
        }
    }

    fn restartCloseTimeoutWhileSending() {
        if (_.close_sent && !_.options.ws_mode && _.hasBackpressure()) { _.armCloseTimeout(); }
    }

    fn flushSendQueue(*_) {
        _.restartCloseTimeoutWhileSending();
        if (_.send_buffer.readableLength() != 0) { _.sendBufferOut(); }
        if (_.hasBackpressure()) return;
        if (_.options.ws_mode && _.owner != null) {
            unsafe { Bun__WsClient__ownerDidDrain(_.owner); }
        }
        _.sendFinIfDone();
    }

    // ── Socket / Backpressure / Stream Control API ──

    fn isSameSocket(socket: SocketPtr): bool { return socket == _.tcp; }

    fn handleWritable(*_, socket: SocketPtr) {
        * = _.isSameSocket(socket);
        _.flushSendQueue();
    }

    fn handleTimeout(*_) { _.finish(Outcome.closed()); }

    fn hasBackpressure(): bool {
        if (_.send_buffer.readableLength() > 0) return true;
        if (_.transport_kind == .Tunnel && _.tunnel != null) {
            return unsafe { Bun__WsClient__tunnelHasBackpressure(_.tunnel) };
        }
        return false;
    }

    fn bufferedAmount(): usize {
        let total = _.send_buffer.readableLength();
        if (_.transport_kind == .Tunnel && _.tunnel != null) {
            total += unsafe { Bun__WsClient__tunnelBufferedAmount(_.tunnel) };
        }
        return total;
    }

    fn setRef(keep_alive: bool) {
        if (_.owner == null || _.transport_kind == .Stream) return;
        const ctx = unsafe { Bun__WsClient__vmLoopCtx() };
        if (keep_alive) {
            _.poll_ref.refLoop(ctx);
        } else { _.poll_ref.unrefLoop(ctx); }
    }

    fn remoteAddress(): RawSocketAddr {
        let out = RawSocketAddr{ family: 0, port: 0, addr: [0; 16], valid: false };
        if (_.transport_kind == .Tunnel && _.tunnel != null) {
            unsafe { Bun__WsClient__tunnelRemoteEndpoint(_.tunnel, &out); }
        } else if (_.tcp != null) {
            unsafe { Bun__WsClient__socketRemoteEndpoint(_.ssl, _.tcp, &out); }
        }
        return out;
    }

    fn localAddress(): RawSocketAddr {
        let out = RawSocketAddr{ family: 0, port: 0, addr: [0; 16], valid: false };
        if (_.transport_kind == .Tunnel && _.tunnel != null) {
            unsafe { Bun__WsClient__tunnelLocalEndpoint(_.tunnel, &out); }
        } else if (_.tcp != null) {
            unsafe { Bun__WsClient__socketLocalEndpoint(_.ssl, _.tcp, &out); }
        }
        return out;
    }

    fn usSocket(): *!? {
        if (_.transport_kind == .Tunnel && _.tunnel != null) {
            return unsafe { Bun__WsClient__tunnelUsSocket(_.tunnel) };
        }
        if (_.transport_kind == .Stream) return null;
        return _.tcp;
    }

    fn pause(): bool {
        if (_.transport_kind == .Tunnel && _.tunnel != null) {
            return unsafe { Bun__WsClient__tunnelPause(_.tunnel) };
        }
        if (_.tcp != null) {
            return unsafe { Bun__WsClient__socketPause(_.ssl, _.tcp) };
        }
        return false;
    }

    fn resumeStream(): bool {
        if (_.transport_kind == .Tunnel && _.tunnel != null) {
            return unsafe { Bun__WsClient__tunnelResume(_.tunnel) };
        }
        if (_.tcp != null) {
            return unsafe { Bun__WsClient__socketResume(_.ssl, _.tcp) };
        }
        return false;
    }

    /// Frames small unbackpressured sends into `inline_buf`, others into the send queue.
    fn encode(*_, payload: OutgoingCopy, frame: FrameSpec, inline_buf: []u8): EncodedResult {
        if (!_.canSend()) return EncodedResult.nothing();
        const kind = FrameKind.init(frame, _.options.role == .Client);

        let may_fit = false;
        if (payload.kind == .Utf16) {
            may_fit = payload.utf16.len * 4 < STACK_FRAME_SIZE;
        } else { may_fit = payload.bytes.len < STACK_FRAME_SIZE; }

        const bp = _.hasBackpressure();
        if (may_fit && kind.deflate != .Always && !bp) {
            const lens = payload.frameAndContentLen(kind.masked);
            if (lens.frame_len < STACK_FRAME_SIZE && lens.frame_len <= inline_buf.len) {
                payload.copyInto(inline_buf[0..lens.frame_len], lens.content_len, kind);
                return EncodedResult.inlineLen(lens.frame_len);
            }
        }

        _.queueData(payload, kind);
        if (bp) return EncodedResult.nothing();
        return EncodedResult.queued();
    }

    fn writeEncoded(*_, encoded: EncodedResult, inline_buf: []const u8) {
        if (encoded.kind == .Nothing) return;
        if (encoded.kind == .Inline) {
            _.enqueueEncodedBytes(inline_buf[0..encoded.inline_len]);
            return;
        }
        _.debugAssertSocketWritable();
        _.sendBufferOut();
    }

    fn hasTcp(): bool {
        if (_.transport_kind == .Socket) {
            if (_.tcp == null) return false;
            return !unsafe { Bun__WsClient__socketIsClosed(_.ssl, _.tcp) }
                && !unsafe { Bun__WsClient__socketIsShutdown(_.ssl, _.tcp) };
        }
        if (_.transport_kind == .Tunnel) {
            return _.tunnel != null && unsafe { Bun__WsClient__tunnelHasSocket(_.tunnel) };
        }
        return true;
    }

    fn canSend(): bool { return !_.close_sent && _.hasTcp(); }

    /// `code` 1005 ("no status received") sends a Close frame with an empty payload.
    fn close(*_, code: u16, reason: []const u8) {
        let payload: [MAX_CONTROL_PAYLOAD]u8 = [0; MAX_CONTROL_PAYLOAD];
        let payload_len: usize = 0;
        if (code != 1005) {
            payload[0] = u8((code >> 8) & 0xFF);
            payload[1] = u8(code & 0xFF);
            payload_len = 2;
            if (2 + reason.len <= MAX_CONTROL_PAYLOAD) {
                if (reason.len > 0) { @memcpy(payload[2..2 + reason.len], reason); }
                payload_len += reason.len;
            }
        }
        _.sendClose(payload[0..payload_len]);
    }

    // ── Constructors & Stream / Tunnel Entry Points ──

    static fn newRaw(
        ssl: bool,
        deflate_params_ptr: (*const u8!)?,
        secure_ctx: SslCtxHandle,
        verified_hostname: []const u8,
        transport_kind: TransportKind,
        tunnel_ptr: TunnelPtr,
        options: ConnectedOptions,
    ): WebSocketClient {
        let deflate = OwnedDeflate.none();
        if (p := deflate_params_ptr) { deflate = OwnedDeflate.create(p, options.role); }
        if (transport_kind == .Tunnel && tunnel_ptr != null) {
            unsafe { Bun__WsClient__tunnelRef(tunnel_ptr); }
        }
        return WebSocketClient{
            ssl: ssl,
            ref_count: 1,
            tcp: null,
            owner: null,
            receive_state: .NeedHeader,
            receiving_type: .ResB,
            receiving_is_final: true,
            control_payload: [0; MAX_CONTROL_PAYLOAD],
            control_payload_len: 0,
            control_frame_started: false,
            unmask: Unmask.init(.NeedHeader),
            close_sent: false,
            close_received: CloseReceivedState.none(),
            sent_fin: false,
            receive_body_remain: 0,
            receive_buffer: LinearRingBuffer.init(),
            send_buffer: LinearRingBuffer.init(),
            poll_ref: OwnedKeepAlive.init(),
            has_header_fragment: false,
            header_fragment: 0,
            payload_length_frame_bytes: [ 0, 0, 0, 0, 0, 0, 0, 0 ],
            payload_length_frame_len: 0,
            initial_data: OwnedBytes.init(),
            parsing: false,
            options: options,
            deflate: move deflate,
            compressed: .No,
            secure: OwnedSslCtx.fromHandle(secure_ctx),
            verified_hostname: OwnedBytes.fromSlice(verified_hostname),
            transport_kind: transport_kind,
            tunnel: tunnel_ptr,
        };
    }

    fn finishInit(*_, owner: WebSocketOwnerPtr, buffered_data: []const u8) {
        _.owner = owner;
        if (!_.send_buffer.ensureTotalCapacity(INITIAL_BUFFER_CAPACITY)) {
            unsafe { Bun__WsClient__handleOom(); }
        }
        if (!_.receive_buffer.ensureTotalCapacity(INITIAL_BUFFER_CAPACITY)) {
            unsafe { Bun__WsClient__handleOom(); }
        }
        _.poll_ref.refLoop(unsafe { Bun__WsClient__vmLoopCtx() });
        _.initial_data = OwnedBytes.fromSlice(buffered_data);
    }

    static fn initSocket(
        ssl: bool,
        owner: WebSocketOwnerPtr,
        groups: SocketGroupPtr,
        input_socket: SocketPtr,
        buffered_data: []const u8,
        deflate_params_ptr: (*const u8!)?,
        secure_ctx: SslCtxHandle,
        verified_hostname: []const u8,
        options: ConnectedOptions,
    ): WebSocketClient? {
        let ws = WebSocketClient.newRaw(ssl, deflate_params_ptr, secure_ctx, verified_hostname, .Socket, null, options);
        const uws_loop = unsafe { Bun__WsClient__vmUwsLoop() };
        const adopted = unsafe {
            Bun__WsClient__socketAdopt(ssl, groups, uws_loop, input_socket, @ptrCast(&ws))
        };
        if (!adopted) {
            CloseMode.Fin.closeSocket(ssl, input_socket);
            return null;
        }
        ws.tcp = input_socket;
        ws.finishInit(owner, buffered_data);
        return move ws;
    }

    static fn initWithTunnel(
        owner: WebSocketOwnerPtr,
        tunnel_ptr: TunnelPtr,
        buffered_data: []const u8,
        deflate_params_ptr: (*const u8!)?,
        options: ConnectedOptions,
    ): WebSocketClient {
        let ws = WebSocketClient.newRaw(false, deflate_params_ptr, null, "", .Tunnel, tunnel_ptr, options);
        ws.finishInit(owner, buffered_data);
        return ws;
    }

    static fn initOverStream(
        owner: WebSocketOwnerPtr,
        deflate_params_ptr: (*const u8!)?,
        options: ConnectedOptions,
    ): WebSocketClient {
        let ws = WebSocketClient.newRaw(false, deflate_params_ptr, null, "", .Stream, null, options);
        ws.owner = owner;
        return ws;
    }

    /// Parse bytes read from the JS stream. Re-entrant bytes are queued and parsed in order.
    fn feed(*_, data: []const u8) {
        const scope = EventLoopScopeGuard.enter();
        * = scope.scope;
        _.parseFed(data);
    }

    fn parseFed(*_, input_data: []const u8) {
        let data = input_data;
        let pending = _.initial_data.take();
        if (_.parsing || !pending.isEmpty()) {
            pending.append(data);
            data = "";
            _.initial_data = move pending;
        }
        if (_.parsing) return;

        _.parsing = true;
        defer { _.parsing = false; }

        if (data.len > 0) { _.handleDataLoop(data); }
        while (true) {
            let next_pending = _.initial_data.take();
            if (next_pending.isEmpty()) break;
            if (_.isCutOff()) {
                _.initial_data = move next_pending;
                if (_.owner != null) {
                    unsafe { Bun__WsClient__ownerQueueStep(_.owner, EVENT_STEP_DELIVER_INITIAL_DATA); }
                }
                return;
            } else { _.handleDataLoop(next_pending.slice()); }
        }
    }

    /// The JS stream was closed or destroyed.
    fn streamClosed(*_) {
        if (_.transport_kind == .Stream) { _.transport_kind = .Socket; }
        const scope = EventLoopScopeGuard.enter();
        * = scope.scope;
        _.parseFed("");
        _.finish(Outcome.closed());
    }

    /// Called by `WebSocketProxyTunnel` when its TLS session or proxy connection closes.
    fn handleTunnelClose(*_) {
        if (_.transport_kind == .Tunnel && _.tunnel != null) {
            unsafe { Bun__WsClient__tunnelCloseSocket(_.tunnel, false); }
        }
        _.parseInitialData();
        _.finish(Outcome.closed());
    }

    /// Called by `WebSocketProxyTunnel` when underlying socket drains or renegotiation ends.
    fn handleTunnelWritable(*_) { _.flushSendQueue(); }

    /// JS wrapper collected or context tearing down: forget owner and reset-close connection.
    fn finalize(*_) {
        logClient("finalize");
        _.owner = null;
        _.dropConnection(.Reset);
    }

    fn memoryCost(): usize {
        return @sizeOf(WebSocketClient)
            + _.send_buffer.capacity()
            + _.receive_buffer.capacity();
    }

    ~init() {
        const name = _.allocTypeName();
        _.clearData();
        _.close_received.~init();
        _.receive_buffer.~init();
        _.send_buffer.~init();
        _.poll_ref.~init();
        _.initial_data.~init();
        _.deflate.~init();
        _.secure.~init();
        _.verified_hostname.~init();
        unsafe { Bun__WsClient__allocLog(false, name.ptr, name.len, null); }
    }
}
