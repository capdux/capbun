// Source: bun-v1.5.0 src/runtime/webcore/websocket/tls.rs | Eco: bun-only

//! Whether the peer of a TLS session is who script asked for.

pub type JSGlobalObject = *!?;
pub type JSValue = i64;
pub type JsHeap = *!?;
pub type VirtualMachinePtr = *!?;
pub type WebSocketPtr = *!?;
pub type SslPtr = *!?;
pub type ClientTlsPtr = *!?;
pub type PeerCertPtr = *!?;
pub type ContextGuardPtr = *!?;
pub type EventLoopScopePtr = *!?;
pub type ContextId = u32;

pub const JSVALUE_UNDEFINED: JSValue = 0x0a;

pub err JsError {
    PendingException,
}

/// WebSocket TLS configuration flag bits.
pub enum Flags: u32 {
    RejectsUnauthorized = 1 << 0,
    ProxyRejectsUnauthorized = 1 << 1,
}

/// WebSocket connection routing mode.
pub enum Route: u8 {
    Direct = 0,
    ProxyTunnel = 1,
    ProxyTls = 2,
}

/// Whose certificate a TLS handshake presented.
pub enum TlsPeer: u8 {
    /// The WebSocket server, reached directly or inside a proxy tunnel.
    Target = 0,
    /// An HTTPS proxy. `tls.checkServerIdentity` is for the target only, as in fetch.
    /// The proxy has `proxy.tls.checkServerIdentity`.
    Proxy = 1,
}

/// Result of in-handshake BoringSSL server identity configuration.
pub enum ServerIdentity: u8 {
    Unchecked = 0,
    Checked = 1,
    Failed = 2,
}

pub struct CallbackCheck {
    callback: JSValue = JSVALUE_UNDEFINED,
    enforce: bool = true,
}

/// Who decides whether a certificate whose chain verified names the server.
pub union(enum) NameCheck {
    /// `rejectUnauthorized: false` and no callback.
    nobody,
    built_in,
    /// The peer's `checkServerIdentity`. Without `enforce` it still runs, as in Node, and its verdict is dropped.
    callback: CallbackCheck,
}

pub struct FirstHandshake {
    context: ContextId = 0,
    peer: TlsPeer = TlsPeer.Target,
}

pub union(enum) TlsHandshake {
    /// `checkServerIdentity` runs in the context of the script that made the WebSocket.
    first: FirstHandshake,
    /// On the connected client's socket. BoringSSL refuses a changed certificate here.
    renegotiation,
}

pub @c {
    fn Bun__VirtualMachine__get(): VirtualMachinePtr;
    fn Bun__VirtualMachine__global(vm: VirtualMachinePtr): JSGlobalObject;
    fn Bun__VirtualMachine__enterContext(vm: VirtualMachinePtr, context: ContextId): ContextGuardPtr;
    fn Bun__VirtualMachine__exitContext(guard: ContextGuardPtr);
    fn Bun__VirtualMachine__enterEventLoopScope(vm: VirtualMachinePtr): EventLoopScopePtr;
    fn Bun__VirtualMachine__exitEventLoopScope(scope: EventLoopScopePtr);
    fn Bun__JsHeap__fromGlobal(global: JSGlobalObject): JsHeap;
    fn Bun__WebSocket__hasFlag(ws: WebSocketPtr, flag: u32): bool;
    fn Bun__WebSocket__route(ws: WebSocketPtr): u8;
    fn Bun__WebSocket__object(ws: WebSocketPtr, heap: JsHeap, out: *JSValue!): bool;
    fn Bun__WebSocket__jsCheckServerIdentity(this_val: JSValue, heap: JsHeap, out: *JSValue!): bool;
    fn Bun__WebSocket__jsProxyCheckServerIdentity(this_val: JSValue, heap: JsHeap, out: *JSValue!): bool;
    fn Bun__BoringSSL__serverIdentity(ssl: SslPtr, host_ptr: [*]const u8!, host_len: usize): u8;
    fn Bun__ClientTls__peerIs(tls: ClientTlsPtr, host_ptr: [*]const u8!, host_len: usize): bool;
    fn Bun__ClientTls__hasRenegotiated(tls: ClientTlsPtr): bool;
    fn Bun__ClientTls__peerCertificate(tls: ClientTlsPtr): PeerCertPtr;
    fn Bun__PeerCert__drop(cert: PeerCertPtr);
    fn Bun__X509__toJS(cert: PeerCertPtr, global: JSGlobalObject, out: *JSValue!): bool;
    fn Bun__String__createUtf8ForJS(global: JSGlobalObject, ptr: [*]const u8!, len: usize, out: *JSValue!): bool;
    fn Bun__JSValue__call2(
        callback: JSValue,
        global: JSGlobalObject,
        this_val: JSValue,
        arg0: JSValue,
        arg1: JSValue,
        out: *JSValue!,
    ): bool;
    fn Bun__JSValue__ensureStillAlive(value: JSValue);
    fn Bun__JSValue__callMayHaveBeenDropped(callback: JSValue, global: JSGlobalObject): bool;
    fn Bun__JSValue__isTruthy(value: JSValue): bool;
    fn Bun__Task__reportErrorOrTerminate(global: JSGlobalObject);
}

/// RAII guard for entering a VM script execution context.
pub struct ContextGuard {
    ptr: ContextGuardPtr = null,

    static fn enter(vm: VirtualMachinePtr, context: ContextId): ContextGuard {
        return ContextGuard{ ptr: unsafe { Bun__VirtualMachine__enterContext(vm, context) } };
    }

    ~init() {
        if (p := _.ptr) {
            _.ptr = null;
            unsafe { Bun__VirtualMachine__exitContext(p); }
        }
    }
}

/// RAII guard for entering a VM event-loop scope.
pub struct EventLoopScopeGuard {
    ptr: EventLoopScopePtr = null,

    static fn enter(vm: VirtualMachinePtr): EventLoopScopeGuard {
        return EventLoopScopeGuard{ ptr: unsafe { Bun__VirtualMachine__enterEventLoopScope(vm) } };
    }

    ~init() {
        if (p := _.ptr) {
            _.ptr = null;
            unsafe { Bun__VirtualMachine__exitEventLoopScope(p); }
        }
    }
}

/// Owning handle for a peer X.509 certificate retrieved from `ClientTls`.
pub struct PeerCert {
    ptr: PeerCertPtr = null,

    static fn fromTls(tls: ClientTlsPtr): PeerCert? {
        const cert_ptr = unsafe { Bun__ClientTls__peerCertificate(tls) };
        if (cert_ptr == null) return null;
        return PeerCert{ ptr: cert_ptr };
    }

    fn raw(): PeerCertPtr {
        return _.ptr;
    }

    ~init() {
        if (p := _.ptr) {
            _.ptr = null;
            unsafe { Bun__PeerCert__drop(p); }
        }
    }
}

/// TLS peer verification methods on `WebSocket`.
pub struct WebSocketTls {
    socket: WebSocketPtr = null,

    /// `proxy.tls` sets it for the proxy and `tls` for the target. Without `proxy.tls`, `tls` sets both.
    fn rejectUnauthorized(peer: TlsPeer): bool {
        const flag = if (peer == TlsPeer.Target)
            @intFromEnum(Flags.RejectsUnauthorized)
        else
            @intFromEnum(Flags.ProxyRejectsUnauthorized);
        return unsafe { Bun__WebSocket__hasFlag(_.socket, flag) };
    }

    /// Rooted through the JS object, which is alive while the socket is.
    fn checkServerIdentity(peer: TlsPeer): JSValue? {
        const vm = unsafe { Bun__VirtualMachine__get() };
        const global = unsafe { Bun__VirtualMachine__global(vm) };
        const heap = unsafe { Bun__JsHeap__fromGlobal(global) };
        let this_val: JSValue = JSVALUE_UNDEFINED;
        if (!unsafe { Bun__WebSocket__object(_.socket, heap, &this_val) }) {
            return null;
        }
        let cb: JSValue = JSVALUE_UNDEFINED;
        const found = if (peer == TlsPeer.Target)
            unsafe { Bun__WebSocket__jsCheckServerIdentity(this_val, heap, &cb) }
        else
            unsafe { Bun__WebSocket__jsProxyCheckServerIdentity(this_val, heap, &cb) };
        if (!found) return null;
        return cb;
    }

    fn nameCheck(peer: TlsPeer): NameCheck {
        const enforce = _.rejectUnauthorized(peer);
        if (cb := _.checkServerIdentity(peer)) {
            return NameCheck{ callback: CallbackCheck{ callback: cb, enforce: enforce } };
        }
        if (enforce) return NameCheck.built_in;
        return NameCheck.nobody;
    }

    /// The name check inside the handshake. `Unchecked` leaves the name to `acceptsTlsPeer`.
    fn serverIdentity(peer: TlsPeer, ssl: SslPtr, hostname: string): ServerIdentity {
        switch (_.nameCheck(peer)) {
            .built_in => {
                const raw = unsafe { Bun__BoringSSL__serverIdentity(ssl, hostname.ptr, hostname.len) };
                return @enumFromInt(raw);
            },
            .nobody => return ServerIdentity.Unchecked,
            .callback => return ServerIdentity.Unchecked,
        }
    }

    /// The one verdict on a completed TLS handshake. May run JS that closes the WebSocket.
    fn acceptsTlsPeer(
        handshake: TlsHandshake,
        tls: ClientTlsPtr,
        chain_verified: bool,
        hostname: string,
    ): bool {
        let peer = TlsPeer.Target;
        switch (handshake) {
            .first f => peer = f.peer,
            .renegotiation => {
                // Without a tunnel, that socket goes to the target or to the HTTPS proxy of a ws:// target.
                const route: Route = @enumFromInt(unsafe { Bun__WebSocket__route(_.socket) });
                if (route == Route.ProxyTls) {
                    peer = TlsPeer.Proxy;
                } else {
                    peer = TlsPeer.Target;
                }
            },
        }
        if (!chain_verified) {
            // As in Node, the callback never sees a chain that did not verify.
            return !_.rejectUnauthorized(peer);
        }
        switch (_.nameCheck(peer)) {
            .nobody => return true,
            .built_in => {
                if (hostname.len == 0) return false;
                return unsafe { Bun__ClientTls__peerIs(tls, hostname.ptr, hostname.len) };
            },
            .callback cb => {
                switch (handshake) {
                    .renegotiation => return true,
                    .first f => {
                        // Before the 101 the upgrade client hears of a renegotiation too.
                        if (unsafe { Bun__ClientTls__hasRenegotiated(tls) }) return true;
                        if (runCheckServerIdentity(f.context, cb.callback, tls, hostname)) return true;
                        return !cb.enforce;
                    },
                }
            },
        }
    }
}

/// Enter VM context and event loop scope, then execute `checkServerIdentity`.
pub fn runCheckServerIdentity(
    context: ContextId,
    callback: JSValue,
    tls: ClientTlsPtr,
    hostname: string,
): bool {
    const vm = unsafe { Bun__VirtualMachine__get() };
    const ctx_guard = ContextGuard.enter(vm, context);
    const scope_guard = EventLoopScopeGuard.enter(vm);
    * = ctx_guard;
    * = scope_guard;
    const global = unsafe { Bun__VirtualMachine__global(vm) };
    const approved = callCheckServerIdentity(global, callback, tls, hostname) catch {
        unsafe { Bun__Task__reportErrorOrTerminate(global); }
        return false;
    };
    return approved;
}

/// Returns `true` only if the callback ran and returned a falsy value.
pub fn callCheckServerIdentity(
    global: JSGlobalObject,
    callback: JSValue,
    tls: ClientTlsPtr,
    hostname: string,
): bool!JsError {
    const cert_opt = PeerCert.fromTls(tls);
    if (cert := cert_opt) {
        let js_cert: JSValue = JSVALUE_UNDEFINED;
        if (!unsafe { Bun__X509__toJS(cert.raw(), global, &js_cert) }) {
            return error.PendingException;
        }
        let js_hostname: JSValue = JSVALUE_UNDEFINED;
        if (!unsafe { Bun__String__createUtf8ForJS(global, hostname.ptr, hostname.len, &js_hostname) }) {
            return error.PendingException;
        }
        let verdict: JSValue = JSVALUE_UNDEFINED;
        if (!unsafe { Bun__JSValue__call2(callback, global, JSVALUE_UNDEFINED, js_hostname, js_cert, &verdict) }) {
            return error.PendingException;
        }
        unsafe {
            Bun__JSValue__ensureStillAlive(js_hostname);
            Bun__JSValue__ensureStillAlive(js_cert);
        }
        if (unsafe { Bun__JSValue__callMayHaveBeenDropped(callback, global) }) {
            return false;
        }
        // As in `tls.connect()` (src/js/node/net.ts), any truthy verdict rejects: an async callback's Promise too.
        return !unsafe { Bun__JSValue__isTruthy(verdict) };
    }
    return false;
}
