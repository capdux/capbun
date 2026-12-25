// Source: bun-v1.5.0 src/runtime/webcore/websocket/WebSocketProxy.rs | Eco: bun-only

//! Proxy state for WebSocket connections established through HTTP/HTTPS proxies.

pub type TunnelPtr = *!?;

/// Target scheme for the proxied WebSocket endpoint.
pub enum HttpScheme: u8 {
    Http = 0,
    Https = 1,
}

pub @c {
    fn Bun__OwnedBytes__free(ptr: ([*]u8!)?, len: usize);
    fn Bun__WebSocketProxyTunnel__detachUpgradeClient(tunnel: TunnelPtr);
    fn Bun__WebSocketProxyTunnel__shutdown(tunnel: TunnelPtr);
    fn Bun__WebSocketProxyTunnel__deref(tunnel: TunnelPtr);
}

/// Owned heap byte slice (`Box<[u8]>`) with deterministic RAII deallocation.
pub struct OwnedBytes {
    ptr: ([*]u8!)? = null,
    len: usize = 0,

    static fn empty(): OwnedBytes {
        return OwnedBytes{ ptr: null, len: 0 };
    }

    static fn fromRaw(ptr: ([*]u8!)?, len: usize): OwnedBytes {
        return OwnedBytes{ ptr: ptr, len: len };
    }

    fn asSlice(): []const u8 {
        if (p := _.ptr) {
            if (_.len > 0) {
                return unsafe { p[0.._.len] };
            }
        }
        return "";
    }

    /// Take ownership of the byte buffer, leaving `self` empty.
    fn take(*_): OwnedBytes {
        const out = OwnedBytes{ ptr: _.ptr, len: _.len };
        _.ptr = null;
        _.len = 0;
        return out;
    }

    ~init() {
        if (p := _.ptr) {
            const len = _.len;
            _.ptr = null;
            _.len = 0;
            if (len > 0) {
                unsafe { Bun__OwnedBytes__free(p, len); }
            }
        }
    }
}

/// Owning `RefPtr<WebSocketProxyTunnel>` handle with deterministic teardown.
pub struct TunnelRef {
    ptr: TunnelPtr = null,

    static fn empty(): TunnelRef {
        return TunnelRef{ ptr: null };
    }

    static fn fromRaw(ptr: TunnelPtr): TunnelRef {
        return TunnelRef{ ptr: ptr };
    }

    fn isPresent(): bool {
        return _.ptr != null;
    }

    fn raw(): TunnelPtr {
        return _.ptr;
    }

    fn detachAndShutdown(*_) {
        if (_.ptr != null) {
            unsafe {
                Bun__WebSocketProxyTunnel__detachUpgradeClient(_.ptr);
                Bun__WebSocketProxyTunnel__shutdown(_.ptr);
            }
        }
    }

    ~init() {
        if (_.ptr != null) {
            const p = _.ptr;
            _.ptr = null;
            unsafe { Bun__WebSocketProxyTunnel__deref(p); }
        }
    }
}

/// WebSocketProxy encapsulates proxy state for WebSocket connections through HTTP/HTTPS proxies.
/// Holds only the fields needed after the initial CONNECT request.
pub struct WebSocketProxy {
    /// Target hostname for SNI during TLS handshake.
    target_host: OwnedBytes = OwnedBytes.empty(),
    target_scheme: HttpScheme = .Http,
    /// WebSocket upgrade request to send after CONNECT succeeds.
    websocket_request_buf: OwnedBytes = OwnedBytes.empty(),
    /// TLS tunnel for wss:// through HTTP proxy.
    tunnel: TunnelRef = TunnelRef.empty(),

    /// Initialize a new WebSocketProxy taking ownership of `target_host` and `websocket_request_buf`.
    static fn init(
        move target_host: OwnedBytes,
        target_scheme: HttpScheme,
        move websocket_request_buf: OwnedBytes,
    ): WebSocketProxy {
        return WebSocketProxy{
            target_host: move target_host,
            target_scheme: target_scheme,
            websocket_request_buf: move websocket_request_buf,
            tunnel: TunnelRef.empty(),
        };
    }

    /// Get the target hostname for SNI during TLS handshake.
    fn getTargetHost(): []const u8 {
        return _.target_host.asSlice();
    }

    /// Check if the target uses HTTPS (wss://).
    fn isTargetHttps(): bool {
        return _.target_scheme == .Https;
    }

    /// Get the TLS tunnel for wss:// through HTTP proxy.
    fn getTunnel(): TunnelPtr {
        return _.tunnel.raw();
    }

    /// Store the TLS tunnel, taking over the caller's ref.
    fn setTunnel(*_, move new_tunnel: TunnelRef) {
        std.debug.assert(!_.tunnel.isPresent());
        _.tunnel = move new_tunnel;
    }

    /// Take ownership of the WebSocket request buffer, clearing the internal reference.
    /// The caller is responsible for freeing the returned buffer via its `~init()`.
    fn takeWebsocketRequestBuf(*_): OwnedBytes {
        return _.websocket_request_buf.take();
    }

    /// Clean up all allocated resources: detach/shutdown tunnel first, then drop owned buffers.
    ~init() {
        _.tunnel.detachAndShutdown();
        _.tunnel.~init();
        _.websocket_request_buf.~init();
        _.target_host.~init();
    }
}
