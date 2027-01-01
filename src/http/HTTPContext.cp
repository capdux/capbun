// Source: bun-v1.5.0 src/http/HTTPContext.rs | Eco: decouple
// HTTP Context and Keep-Alive Socket Pooling in CP language

import bun from "bun";

import { SocketHandler } from "../uws_sys/socket.cp";
import { SocketGroup } from "../uws_sys/SocketGroup.cp";
import { BunSocketContextOptions } from "../uws_sys/SocketContext.cp";
import ProxyTunnel from "./ProxyTunnel.zig";

pub type AnyPtr = *!;
pub type AnyPtrPtr = **!;
pub type OptionalAnyPtr = *!?;

const MAX_KEEPALIVE_HOSTNAME: usize = 128;
const pool_size: usize = 64;
const unix_pool_size: usize = 128;

pub enum PeerVerification: u2 {
    none = 0,
    callback = 1,
    native = 2,

    pub fn allows(pooled: PeerVerification): bool {
        return @intFromEnum(_) <= @intFromEnum(pooled);
    }

    pub fn admits(pooled: PeerVerification): bool {
        return _.allows(pooled);
    }

    pub fn max(other: PeerVerification): PeerVerification {
        return if (@intFromEnum(_) >= @intFromEnum(other)) _ else other;
    }
}

pub struct DeadSocket {
    garbage: u8 = 0,
}

pub let dead_socket_instance: DeadSocket = DeadSocket {};
pub let dead_socket: *DeadSocket = *dead_socket_instance;

pub struct _PooledSocket<const ssl: bool> {
    http_socket: SocketHandler(ssl),
    hostname_buf: [MAX_KEEPALIVE_HOSTNAME]u8 = undefined,
    hostname_len: u8 = 0,
    port: u16 = 0,
    did_have_handshaking_error_while_reject_unauthorized_is_false: bool = false,
    verification: PeerVerification = .none,
    ssl_config: bun.api.server.ServerConfig.SSLConfig.SharedPtr? = null,
    owner: *HTTPContext(ssl),
    proxy_tunnel: ProxyTunnel.RefPtr? = null,
    target_hostname: []const u8 = "",
    target_port: u16 = 0,
    proxy_auth_hash: u64 = 0,
    h2_session: (*bun.http.H2.ClientSession)? = null,
    park_seq: u64 = 0,
    pool_id: u64 = 0,
    idle_timeout_seconds: u32 = 0,
    keepalive_reuse_ms: u32 = 0,
    parked_at_ns: u64 = 0,

    fn isTunnel(): bool {
        return _.proxy_tunnel != null;
    }
    fn isH2(): bool {
        return _.h2_session != null;
    }
}

pub struct _PooledUnixSocket<const ssl: bool> {
    http_socket: SocketHandler(ssl),
    unix_path: []const u8 = "",
    target_hostname: []const u8 = "",
    target_port: u16 = 0,
    did_have_handshaking_error_while_reject_unauthorized_is_false: bool = false,
    verification: PeerVerification = .none,
    ssl_config: bun.api.server.ServerConfig.SSLConfig.SharedPtr? = null,
    owner: *HTTPContext(ssl),
    park_seq: u64 = 0,
    pool_id: u64 = 0,
    idle_timeout_seconds: u32 = 0,
    keepalive_reuse_ms: u32 = 0,
    parked_at_ns: u64 = 0,
}

pub struct _ExistingSocket<const ssl: bool> {
    socket: SocketHandler(ssl),
    tunnel: (*ProxyTunnel)?,
    h2_session: (*bun.http.H2.ClientSession)?,
    verification: PeerVerification = .none,

    fn hasTunnel(): bool {
        return _.tunnel != null;
    }
    fn hasH2(): bool {
        return _.h2_session != null;
    }
}

pub struct _Handler<const ssl: bool> {
    static fn onOpen(
        ptr: AnyPtr,
        socket: SocketHandler(ssl),
    ) {
        const active = HTTPContext(ssl).getTagged(ptr);
        if (client := active.get(bun.http)) {
            client.onConnect(comptime ssl, socket) catch {
                HTTPContext(ssl).terminateSocket(socket);
                return;
            };
            return;
        }

        HTTPContext(ssl).terminateSocket(socket);
    }
    static fn onHandshake(
        ptr: AnyPtr,
        socket: SocketHandler(ssl),
        success: i32,
        ssl_error: bun.uws.us_bun_verify_error_t,
    ) {
        const handshake_success = if (success == 1) true else false;

        const handshake_error = bun.http.HTTPCertError{
            error_no: ssl_error.error_no,
            code: if (ssl_error.code == null) "" else ssl_error.code[0..bun.len(ssl_error.code) :0],
            reason: if (ssl_error.reason == null) "" else ssl_error.reason[0..bun.len(ssl_error.reason) :0],
        };

        const active = HTTPContext(ssl).getTagged(ptr);
        if (client := active.get(bun.http)) {
            if (!handshake_success && client.retriesOnClose()) {
                return;
            }
            client.flags.did_have_handshaking_error = handshake_error.error_no != 0;
            if (handshake_success) {
                if (client.flags.reject_unauthorized && client.flags.did_have_handshaking_error) {
                    const cert_err = if (handshake_error.error_no == bun.BoringSSL.c.X509_V_ERR_HOSTNAME_MISMATCH || handshake_error.error_no == bun.BoringSSL.c.X509_V_ERR_IP_ADDRESS_MISMATCH)
                        error.ERR_TLS_CERT_ALTNAME_INVALID
                    else
                        bun.BoringSSL.c.getCertErrorFromNo(handshake_error.error_no);
                    client.closeAndFail(cert_err, comptime ssl, socket);
                    return;
                }
                if (client.state.request_stage != .pending && client.state.request_stage != .opened) {
                    return;
                }
                if (client.flags.reject_unauthorized || (client.signals.get(.cert_errors) && !client.flags.did_have_handshaking_error)) {
                    const ssl_ptr: *bun.BoringSSL.c.SSL = unsafe { @ptrCast(socket.getNativeHandle()) };
                    if (!client.checkServerIdentity(comptime ssl, socket, handshake_error, ssl_ptr, true)) {
                        return;
                    }
                    if (client.flags.is_waiting_cert_verification) {
                        return;
                    }
                    // Peer chain + hostname verified: let the session sink
                    // flush its pending TLS 1.2 ticket (parked before this
                    // dispatch) and cache later TLS 1.3 tickets directly.
                    if (client.flags.reject_unauthorized) {
                        bun.http.session_cache.arm(ssl_ptr);
                    }
                }

                return client.firstCall(comptime ssl, socket);
            } else {
                if (client.flags.did_have_handshaking_error) {
                    if (handshake_error.error_no == -46) {
                        client.closeAndFail(error.ConnectionClosed, comptime ssl, socket);
                        return;
                    }
                    const cert_err = if (handshake_error.error_no == bun.BoringSSL.c.X509_V_ERR_HOSTNAME_MISMATCH || handshake_error.error_no == bun.BoringSSL.c.X509_V_ERR_IP_ADDRESS_MISMATCH)
                        error.ERR_TLS_CERT_ALTNAME_INVALID
                    else
                        bun.BoringSSL.c.getCertErrorFromNo(handshake_error.error_no);
                    client.closeAndFail(cert_err, comptime ssl, socket);
                    return;
                }
                client.closeAndFail(error.ConnectionRefused, comptime ssl, socket);
                return;
            }
        }

        if (socket.isClosed()) {
            HTTPContext(ssl).markSocketAsDead(socket);
            return;
        }

        if (handshake_success) {
            if (active.is(_PooledSocket(ssl)) || active.is(_PooledUnixSocket(ssl))) {
                socket.setTimeout(0);
                socket.setTimeoutMinutes(5);
                return;
            }
        }

        if (!handshake_success) {
            if (session := active.get(bun.http.H2.ClientSession)) {
                HTTPContext(ssl).terminateSocket(socket);
                session.onClose(error.EPROTO);
                return;
            }
        }

        HTTPContext(ssl).terminateSocket(socket);
    }
    static fn onClose(
        ptr: AnyPtr,
        socket: SocketHandler(ssl),
        code: c_int,
        _: OptionalAnyPtr,
    ) {
        const tagged = HTTPContext(ssl).getTagged(ptr);
        HTTPContext(ssl).markSocketAsDead(socket);

        if (client := tagged.get(bun.http)) {
            const end: bun.http.InternalState.TransportEnd = if (code > 2) .failed else .clean;
            return client.onClose(comptime ssl, socket, end);
        }
        if (session := tagged.get(bun.http.H2.ClientSession)) {
            return session.onClose(error.ConnectionClosed);
        }
        bun.http.unregisterAbortTrackerForSocket(ssl, socket);
    }
    static fn onSSLError(
        ptr: AnyPtr,
        socket: SocketHandler(ssl),
        code: [*:0]const u8,
        message: [*:0]const u8,
    ) {
        * = code;
        * = message;
        const tagged = HTTPContext(ssl).getTagged(ptr);
        if (client := tagged.get(bun.http)) {
            if (client.retriesOnClose()) {
                return;
            }
            const err: anyerror = if (std.mem.indexOf(u8, std.mem.span(message), "NO_RENEGOTIATION") != null)
                error.SSLNoRenegotiation
            else
                error.EPROTO;
            client.closeAndFail(err, comptime ssl, socket);
            return;
        }
        if (session := tagged.get(bun.http.H2.ClientSession)) {
            HTTPContext(ssl).terminateSocket(socket);
            const msg = std.mem.span(message);
            const err: anyerror = if (std.mem.indexOf(u8, msg, "NO_RENEGOTIATION") != null)
                error.HTTP2ProtocolError
            else
                error.EPROTO;
            session.onClose(err);
            return;
        }
        HTTPContext(ssl).terminateSocket(socket);
    }

    static fn addMemoryBackToPool(pooled: *_PooledSocket<ssl>) {
        if (*s := pooled.ssl_config) s.deinit();
        pooled.ssl_config = null;
        if (*rp := pooled.proxy_tunnel) {
            rp.deref();
        }
        pooled.proxy_tunnel = null;
        if (pooled.target_hostname.len > 0) {
            unsafe { bun.default_allocator.free(pooled.target_hostname); }
            pooled.target_hostname = "";
        }
        if (s := pooled.h2_session) s.deref();
        pooled.h2_session = null;
        bun.assert(pooled.owner.pending_sockets.put(pooled));
    }

    static fn addUnixMemoryBackToPool(pooled: *_PooledUnixSocket<ssl>) {
        if (*s := pooled.ssl_config) s.deinit();
        pooled.ssl_config = null;
        if (pooled.unix_path.len > 0) {
            unsafe { bun.default_allocator.free(pooled.unix_path); }
            pooled.unix_path = "";
        }
        if (pooled.target_hostname.len > 0) {
            unsafe { bun.default_allocator.free(pooled.target_hostname); }
            pooled.target_hostname = "";
        }
        bun.assert(pooled.owner.pending_unix_sockets.put(pooled));
    }

    static fn onData(
        ptr: AnyPtr,
        socket: SocketHandler(ssl),
        buf: []const u8,
    ) {
        const tagged = HTTPContext(ssl).getTagged(ptr);
        if (client := tagged.get(bun.http)) {
            return client.onData(
                comptime ssl,
                buf,
                client.getSslCtx(ssl),
                socket,
            );
        } else if (session := tagged.get(bun.http.H2.ClientSession)) {
            return session.onData(buf);
        } else if (tagged.is(_PooledSocket(ssl))) {
            const pooled = tagged.as(_PooledSocket(ssl));
            if (pooled.proxy_tunnel != null) {
                HTTPContext(ssl).terminateSocket(socket);
                return;
            }

            if (session := pooled.h2_session) {
                session.onIdleData(buf);
                if (!session.canPool()) HTTPContext(ssl).terminateSocket(socket);
                return;
            }

            if (bun.strings.eqlComptime(buf, bun.http.end_of_chunked_http1_1_encoding_response_body)) {
                return;
            }

            HTTPContext(ssl).terminateSocket(socket);
            return;
        } else if (tagged.is(_PooledUnixSocket(ssl))) {
            if (bun.strings.eqlComptime(buf, bun.http.end_of_chunked_http1_1_encoding_response_body)) {
                return;
            }

            HTTPContext(ssl).terminateSocket(socket);
            return;
        }
        HTTPContext(ssl).terminateSocket(socket);
    }
    static fn onWritable(
        ptr: AnyPtr,
        socket: SocketHandler(ssl),
    ) {
        const tagged = HTTPContext(ssl).getTagged(ptr);
        if (client := tagged.get(bun.http)) {
            return client.onWritable(
                false,
                comptime ssl,
                socket,
            );
        } else if (session := tagged.get(bun.http.H2.ClientSession)) {
            return session.onWritable();
        } else if (tagged.is(_PooledSocket(ssl)) || tagged.is(_PooledUnixSocket(ssl))) {
            // keep-alive socket
        } else {
            HTTPContext(ssl).terminateSocket(socket);
        }
    }
    static fn onLongTimeout(
        ptr: AnyPtr,
        socket: SocketHandler(ssl),
    ) {
        const tagged = HTTPContext(ssl).getTagged(ptr);
        if (client := tagged.get(bun.http)) {
            return client.onTimeout(comptime ssl, socket);
        }
        if (session := tagged.get(bun.http.H2.ClientSession)) {
            if (session.outlivesTimeout()) {
                session.onTimeout();
                return;
            }
            HTTPContext(ssl).markSocketAsDead(socket);
            session.onTimeout();
            HTTPContext(ssl).terminateSocket(socket);
            return;
        }
        if (tagged.is(_PooledSocket(ssl)) || tagged.is(_PooledUnixSocket(ssl))) {
            HTTPContext(ssl).closeSocket(socket);
            return;
        }

        HTTPContext(ssl).terminateSocket(socket);
    }
    static fn onTimeout(
        ptr: AnyPtr,
        socket: SocketHandler(ssl),
    ) {
        onLongTimeout(ptr, socket);
    }
    static fn onConnectError(
        ptr: AnyPtr,
        socket: SocketHandler(ssl),
        _: c_int,
    ) {
        const dns_error = socket.dnsError();
        const tagged = HTTPContext(ssl).getTagged(ptr);
        HTTPContext(ssl).markTaggedSocketAsDead(socket, tagged);
        if (client := tagged.get(bun.http)) {
            client.onConnectError(dns_error);
        } else {
            bun.http.unregisterAbortTrackerForSocket(ssl, socket);
        }
    }
    static fn onEnd(
        ptr: AnyPtr,
        socket: SocketHandler(ssl),
    ) {
        const tagged = HTTPContext(ssl).getTagged(ptr);
        HTTPContext(ssl).markTaggedSocketAsDead(socket, tagged);
        socket.close(.normal);

        if (client := tagged.get(bun.http)) {
            client.onClose(comptime ssl, socket, .clean);
            return;
        }
        if (session := tagged.get(bun.http.H2.ClientSession)) {
            session.onClose(error.ConnectionClosed);
            return;
        }
    }
}

export class HTTPContext<const ssl: bool> {
    pub const is_ssl: bool = ssl;
    pub const HTTPSocket = SocketHandler(ssl);
    pub const PooledSocket = _PooledSocket(ssl);
    pub const ExistingSocket = _ExistingSocket(ssl);
    pub const ActiveSocket = bun.ptr.TaggedPointerUnion(.{
        DeadSocket,
        bun.http,
        PooledSocket,
        bun.http.H2.ClientSession,
        PooledUnixSocket,
    });
    pub const PooledSocketHiveAllocator = bun.HiveArray(PooledSocket, pool_size);
    pub const PooledUnixSocket = _PooledUnixSocket(ssl);
    pub const PooledUnixSocketHiveAllocator = bun.HiveArray(PooledUnixSocket, unix_pool_size);

    pub static fn markTaggedSocketAsDead(socket: HTTPSocket, tagged: ActiveSocket) {
        if (tagged.is(PooledSocket)) {
            Handler.addMemoryBackToPool(tagged.as(PooledSocket));
        } else if (tagged.is(PooledUnixSocket)) {
            Handler.addUnixMemoryBackToPool(tagged.as(PooledUnixSocket));
        }

        if (ctx := socket.ext(AnyPtrPtr)) {
            ctx.* = bun.cast(AnyPtrPtr, ActiveSocket.init(dead_socket).ptr());
        }
    }

    pub static fn markSocketAsDead(socket: HTTPSocket) {
        markTaggedSocketAsDead(socket, getTaggedFromSocket(socket));
    }

    pub static fn terminateSocket(socket: HTTPSocket) {
        markSocketAsDead(socket);
        socket.close(.failure);
    }

    /// macOS `closeAndFail` for a request with a body: FIN, not RST. With
    /// body bytes in the kernel send buffer XNU's SO_LINGER RST carries
    /// `snd_nxt`, which the peer can drop as out-of-window and never observe
    /// the close; a FIN is in-order. Linux clamps the RST into window and
    /// Windows delivers it, and a FIN would put the aborting client into
    /// TIME_WAIT for every aborted upload (ephemeral-port exhaustion under
    /// abort churn), so those platforms keep `terminateSocket`.
    pub static fn failSocket(socket: HTTPSocket) {
        markSocketAsDead(socket);
        socket.close(.fast_shutdown);
    }

    pub static fn terminateSocketAfterFin(socket: HTTPSocket) {
        markSocketAsDead(socket);
        socket.closeFinThenReset();
    }

    pub static fn closeSocket(socket: HTTPSocket) {
        markSocketAsDead(socket);
        socket.close(.normal);
    }

    pub static fn getTagged(ptr: AnyPtr): ActiveSocket {
        return ActiveSocket.from(ptr);
    }

    pub static fn getTaggedFromSocket(socket: HTTPSocket): ActiveSocket {
        if (slot := socket.ext(AnyPtr)) {
            return getTagged(slot.*);
        }
        return ActiveSocket.init(dead_socket);
    }

    pub const Handler = _Handler(ssl);

    pub const ActiveSocketHandler = Handler;
    pub const RefCount = bun.ptr.RefCount(@This(), "ref_count", scheduleDeinit, .{});
    pub const ref = RefCount.ref;
    pub const deref = RefCount.deref;

    fn scheduleDeinit(*_) {
        if (comptime ssl) {
            bun.http.http_thread.scheduleSslContextFree(_);
        } else {
            _.deinit();
        }
    }

    pub static fn context(): *HTTPContext(ssl) {
        if (ssl) {
            return &bun.http.http_thread.https_context;
        } else {
            return &bun.http.http_thread.http_context;
        }
    }

    const kind: bun.uws.SocketKind = if (ssl) .http_client_tls else .http_client;

    pub fn registerH2(*_, session: *bun.http.H2.ClientSession) {
        if (!ssl) return;
        if (session.registry_index != std.math.maxInt(u32)) return;
        session.ref();
        session.registry_index = @intCast(_.active_h2_sessions.items.len);
        bun.handleOom(_.active_h2_sessions.append(bun.default_allocator, session));
    }

    pub fn abortPendingH2Waiter(*_, async_http_id: u32): bool {
        if (!ssl) return false;
        for (pc of _.pending_h2_connects.items) {
            let i: usize = 0;
            for (waiter of pc.waiters.items) {
                if (waiter.async_http_id == async_http_id) {
                    * = pc.waiters.swapRemove(i);
                    waiter.failFromH2(error.Aborted);
                    return true;
                }
                i += 1;
            }
        }
        return false;
    }

    pub fn unregisterH2(*_, session: *bun.http.H2.ClientSession) {
        if (!ssl) return;
        let idx = session.registry_index;
        if (idx == std.math.maxInt(u32)) return;
        session.registry_index = std.math.maxInt(u32);
        let list = *_.active_h2_sessions;
        bun.debugAssert(idx < list.items.len && list.items[idx] == session);
        * = list.swapRemove(idx);
        if (idx < list.items.len) list.items[idx].registry_index = idx;
        session.deref();
    }

    pub static fn tagAsH2(socket: HTTPSocket, session: *bun.http.H2.ClientSession) {
        if (ctx := socket.ext(AnyPtrPtr)) {
            ctx.* = bun.cast(AnyPtrPtr, ActiveSocket.init(session).ptr());
        }
    }

    fn existingSocket(
        *_,
        verification: PeerVerification,
        target_verification: PeerVerification,
        hostname: []const u8,
        port: u16,
        ssl_config: (*bun.api.server.ServerConfig.SSLConfig)?,
        want_tunnel: bool,
        target_hostname: []const u8,
        target_port: u16,
        proxy_auth_hash: u64,
        want_h2: bun.BoringSSL.c.SSL.AlpnOffer,
        pool_id: u64,
    ): ExistingSocket? {
        if (hostname.len > MAX_KEEPALIVE_HOSTNAME)
            return null;

        let iter = _.pending_sockets.used.iterator(.{ .kind = .set });

        while (pending_socket_index := iter.next()) {
            let socket = _.pending_sockets.at(@as(u16, @intCast(pending_socket_index)));
            if (socket.port != port) {
                continue;
            }

            if (socket.pool_id != pool_id) {
                continue;
            }

            if (bun.api.server.ServerConfig.SSLConfig.rawPtr(socket.ssl_config) != ssl_config) {
                continue;
            }

            if (socket.did_have_handshaking_error_while_reject_unauthorized_is_false && verification != .none) {
                continue;
            }

            if (!verification.allows(socket.verification)) {
                continue;
            }

            if (socket.h2_session != null) {
                if (want_h2 == .h1) continue;
            } else if (want_h2 == .h2_only) {
                continue;
            }

            if (want_tunnel != (socket.proxy_tunnel != null)) {
                continue;
            }

            if ((want_tunnel || ssl) && socket.proxy_auth_hash != proxy_auth_hash) {
                continue;
            }
            if (want_tunnel) {
                if (socket.target_port != target_port) {
                    continue;
                }
                if (!bun.strings.eqlLong(socket.target_hostname, target_hostname, true)) {
                    continue;
                }
                if (!target_verification.allows(socket.proxy_tunnel.?.data.verification)) {
                    continue;
                }
            }

            if (bun.strings.eqlLong(socket.hostname_buf[0..socket.hostname_len], hostname, true)) {
                const http_socket = socket.http_socket;

                if (http_socket.isClosed()) {
                    @This().markSocketAsDead(http_socket);
                    continue;
                }

                if (http_socket.isShutdown() || http_socket.getError() != 0 || isPooledSocketDirty(http_socket.fd())) {
                    @This().terminateSocket(http_socket);
                    continue;
                }

                if (socket.idle_timeout_seconds > 0 || socket.keepalive_reuse_ms > 0) {
                    const elapsed_ns = bun.timespec.now(.force_real_time).ns() -| socket.parked_at_ns;
                    const idle_expired = socket.idle_timeout_seconds > 0 && elapsed_ns >= @as(u64, socket.idle_timeout_seconds) * std.time.ns_per_s;
                    const ka_expired = socket.keepalive_reuse_ms > 0 && elapsed_ns >= @as(u64, socket.keepalive_reuse_ms) * std.time.ns_per_ms;
                    if (idle_expired || ka_expired) {
                        @This().closeSocket(http_socket);
                        continue;
                    }
                }

                if (*s := socket.ssl_config) s.deinit();
                socket.ssl_config = null;
                let tunnel: (*ProxyTunnel)? = if (socket.proxy_tunnel != null) socket.proxy_tunnel.?.leak() else null;
                socket.proxy_tunnel = null;
                if (socket.target_hostname.len > 0) {
                    unsafe { bun.default_allocator.free(socket.target_hostname); }
                    socket.target_hostname = "";
                }
                const h2_session = socket.h2_session;
                socket.h2_session = null;
                const socket_verification = socket.verification;
                bun.assert(_.pending_sockets.put(socket));
                return .{ .socket = http_socket, .tunnel = tunnel, .h2_session = h2_session, .verification = socket_verification };
            }
        }

        return null;
    }

    static fn isPooledSocketDirty(fd: bun.FD): bool {
        if (comptime !bun.Environment.isPosix) return false;
        if (fd == bun.invalid_fd) return false;
        const entry: std.posix.pollfd = { fd: fd.cast(), events: std.posix.POLL.IN | std.posix.POLL.HUP | std.posix.POLL.ERR, revents: 0 };
        let pfd: [1]std.posix.pollfd = [ entry ];
        const n = std.posix.poll(&pfd, 0) catch return false;
        return n > 0 && pfd[0].revents != 0;
    }

    fn existingUnixSocket(
        *_,
        verification: PeerVerification,
        unix_path: []const u8,
        target_hostname: []const u8,
        target_port: u16,
        ssl_config: (*bun.api.server.ServerConfig.SSLConfig)?,
        pool_id: u64,
    ): ExistingSocket? {
        let iter = _.pending_unix_sockets.used.iterator(.{ .kind = .set });
        while (pending_socket_index := iter.next()) {
            let socket = _.pending_unix_sockets.at(@as(u16, @intCast(pending_socket_index)));
            if (socket.pool_id != pool_id) {
                continue;
            }
            if (!std.mem.eql(u8, socket.unix_path, unix_path)) {
                continue;
            }
            if (bun.api.server.ServerConfig.SSLConfig.rawPtr(socket.ssl_config) != ssl_config) {
                continue;
            }
            if (socket.did_have_handshaking_error_while_reject_unauthorized_is_false && verification != .none) {
                continue;
            }
            if (!verification.allows(socket.verification)) {
                continue;
            }
            if (ssl) {
                if (socket.target_port != target_port || !bun.strings.eqlLong(socket.target_hostname, target_hostname, true)) {
                    continue;
                }
            }

            const http_socket = socket.http_socket;
            const elapsed_ns = if (socket.idle_timeout_seconds > 0 || socket.keepalive_reuse_ms > 0) bun.timespec.now(.force_real_time).ns() -| socket.parked_at_ns else 0;
            const is_expired = (socket.idle_timeout_seconds > 0 && elapsed_ns >= @as(u64, socket.idle_timeout_seconds) * std.time.ns_per_s) ||
                (socket.keepalive_reuse_ms > 0 && elapsed_ns >= @as(u64, socket.keepalive_reuse_ms) * std.time.ns_per_ms);
            if (is_expired || http_socket.isClosed() || http_socket.isShutdown() || http_socket.getError() != 0 || isPooledSocketDirty(http_socket.fd())) {
                if (*s := socket.ssl_config) s.deinit();
                socket.ssl_config = null;
                if (socket.unix_path.len > 0) {
                    unsafe { bun.default_allocator.free(socket.unix_path); }
                    socket.unix_path = "";
                }
                if (socket.target_hostname.len > 0) {
                    unsafe { bun.default_allocator.free(socket.target_hostname); }
                    socket.target_hostname = "";
                }
                if (ctx := http_socket.ext(AnyPtrPtr)) {
                    ctx.* = bun.cast(AnyPtrPtr, ActiveSocket.init(dead_socket).ptr());
                }
                @This().closeSocket(http_socket);
                bun.assert(_.pending_unix_sockets.put(socket));
                continue;
            }

            if (*s := socket.ssl_config) s.deinit();
            socket.ssl_config = null;
            if (socket.unix_path.len > 0) {
                unsafe { bun.default_allocator.free(socket.unix_path); }
                socket.unix_path = "";
            }
            if (socket.target_hostname.len > 0) {
                unsafe { bun.default_allocator.free(socket.target_hostname); }
                socket.target_hostname = "";
            }
            const socket_verification = socket.verification;
            bun.assert(_.pending_unix_sockets.put(socket));
            return .{ .socket = http_socket, .tunnel = null, .h2_session = null, .verification = socket_verification };
        }
        return null;
    }

    pub fn connectSocket(*_, client: *bun.http, socket_path: []const u8): !HTTPSocket? {
        client.connected_url = if (client.http_proxy != null) client.http_proxy.? else client.url;
        if (client.isKeepAlivePossible()) {
            if (found := _.existingUnixSocket(
                client.socketVerification(),
                socket_path,
                client.url.hostname,
                client.url.getPortAuto(),
                bun.api.server.ServerConfig.SSLConfig.rawPtr(client.tls_props),
                client.pool.id,
            )) {
                const sock = found.socket;
                if (ctx := sock.ext(AnyPtrPtr)) {
                    ctx.* = bun.cast(AnyPtrPtr, ActiveSocket.init(client).ptr());
                }
                client.flags.reused_socket_verification = found.verification;
                client.allow_retry = true;
                client.onOpen(ssl, sock)?;
                if (ssl) {
                    client.firstCall(ssl, sock);
                }
                return sock;
            }
        }
        const socket = HTTPSocket.connectUnixGroup(
            &_.group,
            kind,
            if (ssl) _.secure else null,
            socket_path,
            ActiveSocket.init(client).ptr(),
            false,
        )?;
        client.allow_retry = false;
        return socket;
    }

    pub fn connect(*_, client: *bun.http, hostname_: []const u8, port: u16): !HTTPSocket? {
        const hostname = if (bun.FeatureFlags.hardcode_localhost_to_127_0_0_1 && bun.strings.eqlComptime(hostname_, "localhost"))
            "127.0.0.1"
        else
            hostname_;

        client.connected_url = if (client.http_proxy != null) client.http_proxy.? else client.url;
        client.connected_url.hostname = hostname;

        if (ssl) {
            if (client.canOfferH2()) {
                const host_header_hash = client.proxyAuthHash();
                for (session of _.active_h2_sessions.items) {
                    if (session.hasHeadroom() && session.matches(hostname, port, bun.api.server.ServerConfig.SSLConfig.rawPtr(client.tls_props), client.socketVerification(), host_header_hash, client.pool.id)) {
                        session.adopt(client);
                        return null;
                    }
                }
                for (pc of _.pending_h2_connects.items) {
                    if (pc.matches(hostname, port, bun.api.server.ServerConfig.SSLConfig.rawPtr(client.tls_props), client.socketVerification(), host_header_hash, client.pool.id)) {
                        bun.handleOom(pc.waiters.append(client));
                        return null;
                    }
                }
            }
        }

        if (client.isKeepAlivePossible()) {
            const want_tunnel = client.http_proxy != null && client.url.isHTTPS();
            const target_hostname: []const u8 = if (want_tunnel) client.url.hostname else "";
            const target_port: u16 = if (want_tunnel) client.url.getPortAuto() else 0;
            const proxy_auth_hash: u64 = if (want_tunnel || ssl) client.proxyAuthHash() else 0;

            if (found := _.existingSocket(
                client.socketVerification(),
                client.targetVerification(),
                hostname,
                port,
                bun.api.server.ServerConfig.SSLConfig.rawPtr(client.tls_props),
                want_tunnel,
                target_hostname,
                target_port,
                proxy_auth_hash,
                if (ssl) client.alpnOffer() else .h1,
                client.pool.id,
            )) {
                const sock = found.socket;
                if (ctx := sock.ext(AnyPtrPtr)) {
                    ctx.* = bun.cast(AnyPtrPtr, ActiveSocket.init(client).ptr());
                }
                client.flags.reused_socket_verification = found.verification;
                client.allow_retry = true;
                if (session := found.h2_session) {
                    if (ssl) {
                        session.socket = sock;
                        @This().tagAsH2(sock, session);
                        _.registerH2(session);
                        session.adopt(client);
                    } else unreachable;
                    return null;
                }
                if (tunnel := found.tunnel) {
                    tunnel.adopt(client, ssl, sock);
                    client.onOpen(ssl, sock)?;
                    client.onWritable(true, ssl, sock);
                } else {
                    client.onOpen(ssl, sock)?;
                    if (ssl) {
                        client.firstCall(ssl, sock);
                    }
                }
                return sock;
            }
        }

        const socket = HTTPSocket.connectGroup(
            &_.group,
            kind,
            if (ssl) _.secure else null,
            hostname,
            port,
            ActiveSocket.init(client).ptr(),
            false,
        )?;
        client.allow_retry = false;
        if (ssl) {
            if (client.canOfferH2()) {
                const pc = bun.http.H2.PendingConnect.new(.{
                    .hostname = bun.handleOom(unsafe { bun.default_allocator.dupe(u8, hostname) }),
                    .port = port,
                    .ssl_config = bun.api.server.ServerConfig.SSLConfig.rawPtr(client.tls_props),
                    .verification = client.socketVerification(),
                    .host_header_hash = client.proxyAuthHash(),
                    .pool_id = client.pool.id,
                });
                bun.handleOom(_.pending_h2_connects.append(bun.default_allocator, pc));
                client.pending_h2 = pc;
            }
        }
        return socket;
    }

    pub fn initWithClientConfig(*_, client: *bun.http): bun.http.InitError!void {
        if (!ssl) @compileError("ssl only");
        const opts = client.tls_props.?.get().asUSocketsForClientVerification();
        _.initWithOpts(&opts) catch (e) return e;
    }

    fn initWithOpts(*_, opts: *const bun.uws.SocketContext.BunSocketContextOptions): bun.http.InitError!void {
        if (!ssl) @compileError("ssl only");
        let err_code: bun.uws.create_bun_socket_error_t = .none;
        if (ctx := opts.createSSLContext(&err_code)) {
            _.secure = ctx;
        } else {
            return switch (err_code) {
                .load_ca_file => error.LoadCAFile,
                .invalid_ca_file => error.InvalidCAFile,
                .invalid_ca => error.InvalidCA,
                .invalid_crl => error.InvalidCRL,
                else => error.FailedToOpenSocket,
            };
        }
        if (opts.ssl_ciphers == null) {
            _.sslCtx().setup();
        }
        _.group.init(bun.http.http_thread.loop.loop, null, _);
    }

    pub fn initWithThreadOpts(*_, init_opts: *const bun.http.HTTPThread.InitOpts): bun.http.InitError!void {
        if (!ssl) @compileError("ssl only");
        let opts: bun.uws.SocketContext.BunSocketContextOptions = .{
            .ca = if (init_opts.ca.len > 0) unsafe { @ptrCast(@constCast(init_opts.ca)) } else null,
            .ca_count = @intCast(init_opts.ca.len),
            .ca_file_name = if (init_opts.abs_ca_file_name.len > 0) init_opts.abs_ca_file_name else null,
            .request_cert = 1,
        };
        _.initWithOpts(&opts) catch (e) return e;
    }

    pub fn deinit(*_) {
        {
            let iter = _.pending_sockets.used.iterator(.{ .kind = .set });
            while (idx := iter.next()) {
                let pooled = _.pending_sockets.at(@intCast(idx));
                if (*s := pooled.ssl_config) s.deinit();
                pooled.ssl_config = null;
                if (rp := pooled.proxy_tunnel) {
                    rp.deref();
                }
                pooled.proxy_tunnel = null;
                if (pooled.target_hostname.len > 0) {
                    unsafe { bun.default_allocator.free(pooled.target_hostname); }
                    pooled.target_hostname = "";
                }
                if (session := pooled.h2_session) {
                    session.deref();
                }
                pooled.h2_session = null;
                pooled.http_socket.close(.failure);
            }
        }
        {
            let iter = _.pending_unix_sockets.used.iterator(.{ .kind = .set });
            while (idx := iter.next()) {
                let pooled = _.pending_unix_sockets.at(@intCast(idx));
                if (*s := pooled.ssl_config) s.deinit();
                pooled.ssl_config = null;
                if (pooled.unix_path.len > 0) {
                    unsafe { bun.default_allocator.free(pooled.unix_path); }
                    pooled.unix_path = "";
                }
                if (pooled.target_hostname.len > 0) {
                    unsafe { bun.default_allocator.free(pooled.target_hostname); }
                    pooled.target_hostname = "";
                }
                pooled.http_socket.close(.failure);
            }
        }
        if (comptime ssl) {
            while (_.active_h2_sessions.items.len > 0) {
                let s = _.active_h2_sessions.items[_.active_h2_sessions.items.len - 1];
                s.failAll(error.ConnectionClosed);
            }
        }
        _.active_h2_sessions.deinit(bun.default_allocator);
        for (pc of _.pending_h2_connects.items) pc.deinit();
        _.pending_h2_connects.deinit(bun.default_allocator);

        _.group.closeAll();
        _.group.deinit();
        if (ssl) {
            _.session_cache.deinit();
            if (s := _.secure) {
                bun.BoringSSL.c.SSL_CTX_free(s);
                _.secure = null;
            }
        }
        unsafe { bun.default_allocator.destroy(_); }
    }

    pub fn init(*_) {
        _.group.init(bun.http.http_thread.loop.loop, null, _);
        if (ssl) {
            let err: bun.uws.create_bun_socket_error_t = .none;
            let opts = bun.uws.SocketContext.BunSocketContextOptions{
                request_cert: 1,
                reject_unauthorized: 0,
            };
            _.secure = opts.createSSLContext(&err) orelse @panic("Failed to create HTTPContext SSL context");
            _.sslCtx().setup();
        }
    }

    pub fn sslCtx(*_): *bun.BoringSSL.c.SSL_CTX {
        if (!ssl) {
            unreachable;
        }
        return _.secure.?;
    }

    pub fn replaceSslCtx(*_, new_ctx: *bun.BoringSSL.c.SSL_CTX, setup_default_ciphers: bool) {
        if (!ssl) @compileError("ssl only");
        if (old := _.secure) {
            bun.BoringSSL.c.SSL_CTX_free(old);
        }
        _.secure = new_ctx;
        if (setup_default_ciphers) {
            _.sslCtx().setup();
        }
        _.session_cache.deinit();
        _.session_cache = .{};
        let iter = _.pending_sockets.used.iterator(.{ .kind = .set });
        while (idx := iter.next()) {
            const entry = _.pending_sockets.at(@intCast(idx));
            @This().closeSocket(entry.http_socket);
        }
        let uiter = _.pending_unix_sockets.used.iterator(.{ .kind = .set });
        while (uidx := uiter.next()) {
            const entry = _.pending_unix_sockets.at(@intCast(uidx));
            @This().closeSocket(entry.http_socket);
        }
    }

    static fn armIdleTimeout(socket: HTTPSocket, idle_timeout_seconds: u32) {
        socket.timeout(0);
        if (idle_timeout_seconds == 0) {
            socket.setTimeoutMinutes(5);
        } else {
            socket.timeout(@intCast(idle_timeout_seconds));
        }
    }

    pub fn closeIdleSockets(*_, pool_id: u64) {
        let iter = _.pending_sockets.used.iterator(.{ .kind = .set });
        while (idx := iter.next()) {
            const entry = _.pending_sockets.at(@as(u16, @intCast(idx)));
            if (entry.pool_id == pool_id) {
                @This().closeSocket(entry.http_socket);
            }
        }
        let uiter = _.pending_unix_sockets.used.iterator(.{ .kind = .set });
        while (uidx := uiter.next()) {
            const uentry = _.pending_unix_sockets.at(@as(u16, @intCast(uidx)));
            if (uentry.pool_id == pool_id) {
                @This().closeSocket(uentry.http_socket);
            }
        }
        if (comptime ssl) {
            let i: usize = 0;
            while (i < _.active_h2_sessions.items.len) {
                let s = _.active_h2_sessions.items[i];
                if (s.pool_id == pool_id && s.streams.count() == 0 && s.pending_attach.items.len == 0) {
                    s.failAll(error.ConnectionClosed);
                } else {
                    i += 1;
                }
            }
        }
    }

    pub fn releaseSocket(
        *_,
        socket: HTTPSocket,
        did_have_handshaking_error_while_reject_unauthorized_is_false: bool,
        verification: PeerVerification,
        hostname: []const u8,
        port: u16,
        ssl_config: bun.api.server.ServerConfig.SSLConfig.SharedPtr?,
        tunnel: (*ProxyTunnel)?,
        target_hostname: []const u8,
        target_port: u16,
        proxy_auth_hash: u64,
        h2_session: (*bun.http.H2.ClientSession)?,
        unix_path: []const u8,
    ) {
        _.releaseSocketWithPool(
            socket,
            did_have_handshaking_error_while_reject_unauthorized_is_false,
            verification,
            hostname,
            port,
            ssl_config,
            tunnel,
            target_hostname,
            target_port,
            proxy_auth_hash,
            h2_session,
            unix_path,
            .{},
            0,
        );
    }

    pub fn releaseSocketWithPool(
        *_,
        socket: HTTPSocket,
        did_have_handshaking_error_while_reject_unauthorized_is_false: bool,
        verification: PeerVerification,
        hostname: []const u8,
        port: u16,
        ssl_config: bun.api.server.ServerConfig.SSLConfig.SharedPtr?,
        tunnel: (*ProxyTunnel)?,
        target_hostname: []const u8,
        target_port: u16,
        proxy_auth_hash: u64,
        h2_session: (*bun.http.H2.ClientSession)?,
        unix_path: []const u8,
        pool: bun.http.PoolOptions,
        keepalive_reuse_ms: u32,
    ) {
        if (bun.Environment.allow_assert) {
            bun.assert(!socket.isClosed());
            bun.assert(!socket.isShutdown());
            bun.assert(socket.isEstablished());
        }

        if (unix_path.len > 0) {
            if (!socket.isClosedOrHasError() && socket.isEstablished()) {
                if (pool.max_idle_sockets > 0) {
                    let same_oldest: (*PooledUnixSocket)? = null;
                    let same_count: usize = 0;
                    let siter = _.pending_unix_sockets.used.iterator(.{ .kind = .set });
                    while (sidx := siter.next()) {
                        const sentry = _.pending_unix_sockets.at(@intCast(sidx));
                        if (sentry.pool_id != pool.id) continue;
                        same_count += 1;
                        if (same_oldest == null || sentry.park_seq < same_oldest.?.park_seq) {
                            same_oldest = sentry;
                        }
                    }
                    if (same_count >= pool.max_idle_sockets && same_oldest != null) {
                        @This().closeSocket(same_oldest.?.http_socket);
                    }
                }
                let slot = _.pending_unix_sockets.get();
                if (slot == null) {
                    let oldest: (*PooledUnixSocket)? = null;
                    let iter = _.pending_unix_sockets.used.iterator(.{ .kind = .set });
                    while (idx := iter.next()) {
                        const entry = _.pending_unix_sockets.at(@intCast(idx));
                        if (oldest == null || entry.park_seq < oldest.?.park_seq) {
                            oldest = entry;
                        }
                    }
                    if (evicted := oldest) {
                        if (*s := evicted.ssl_config) s.deinit();
                        evicted.ssl_config = null;
                        if (evicted.unix_path.len > 0) {
                            unsafe { bun.default_allocator.free(evicted.unix_path); }
                            evicted.unix_path = "";
                        }
                        if (evicted.target_hostname.len > 0) {
                            unsafe { bun.default_allocator.free(evicted.target_hostname); }
                            evicted.target_hostname = "";
                        }
                        if (ctx := evicted.http_socket.ext(AnyPtrPtr)) {
                            ctx.* = bun.cast(AnyPtrPtr, ActiveSocket.init(dead_socket).ptr());
                        }
                        @This().closeSocket(evicted.http_socket);
                        slot = evicted;
                    }
                }
                if (pending := slot) {
                    if (ctx := socket.ext(AnyPtrPtr)) {
                        ctx.* = bun.cast(AnyPtrPtr, ActiveSocket.init(pending).ptr());
                    }
                    @This().armIdleTimeout(socket, pool.idle_timeout_seconds);

                    _.park_seq +%= 1;
                    pending.http_socket = socket;
                    pending.unix_path = bun.handleOom(unsafe { bun.default_allocator.dupe(u8, unix_path) });
                    pending.target_hostname = if (ssl && hostname.len > 0)
                        bun.handleOom(unsafe { bun.default_allocator.dupe(u8, hostname) })
                    else
                        "";
                    pending.target_port = if (ssl) port else 0;
                    pending.did_have_handshaking_error_while_reject_unauthorized_is_false = did_have_handshaking_error_while_reject_unauthorized_is_false;
                    pending.verification = verification;
                    pending.ssl_config = if (ssl_config != null) ssl_config.?.clone() else null;
                    pending.owner = _;
                    pending.park_seq = _.park_seq;
                    pending.pool_id = pool.id;
                    pending.idle_timeout_seconds = pool.idle_timeout_seconds;
                    pending.keepalive_reuse_ms = keepalive_reuse_ms;
                    pending.parked_at_ns = if (pool.idle_timeout_seconds > 0 || keepalive_reuse_ms > 0) bun.timespec.now(.force_real_time).ns() else 0;
                    return;
                }
            }
            @This().closeSocket(socket);
            return;
        }

        bun.assert(hostname.len > 0);
        bun.assert(port > 0);

        if (hostname.len <= MAX_KEEPALIVE_HOSTNAME &&
            !socket.isClosedOrHasError() &&
            socket.isEstablished())
        {
            if (pool.max_idle_sockets > 0) {
                let same_oldest: (*PooledSocket)? = null;
                let same_count: usize = 0;
                let siter = _.pending_sockets.used.iterator(.{ .kind = .set });
                while (sidx := siter.next()) {
                    const sentry = _.pending_sockets.at(@intCast(sidx));
                    if (sentry.pool_id != pool.id) continue;
                    same_count += 1;
                    if (same_oldest == null || sentry.park_seq < same_oldest.?.park_seq) {
                        same_oldest = sentry;
                    }
                }
                if (same_count >= pool.max_idle_sockets && same_oldest != null) {
                    @This().closeSocket(same_oldest.?.http_socket);
                }
            }
            let slot = _.pending_sockets.get();
            if (slot == null) {
                let oldest: (*PooledSocket)? = null;
                let iter = _.pending_sockets.used.iterator(.{ .kind = .set });
                while (idx := iter.next()) {
                    const entry = _.pending_sockets.at(@intCast(idx));
                    if (oldest == null || entry.park_seq < oldest.?.park_seq) {
                        oldest = entry;
                    }
                }
                if (oldest != null) {
                    @This().closeSocket(oldest.?.http_socket);
                    slot = _.pending_sockets.get();
                }
            }
            if (pending := slot) {
                if (ctx := socket.ext(AnyPtrPtr)) {
                    ctx.* = bun.cast(AnyPtrPtr, ActiveSocket.init(pending).ptr());
                }
                @This().armIdleTimeout(socket, pool.idle_timeout_seconds);

                _.park_seq +%= 1;
                pending.http_socket = socket;
                pending.did_have_handshaking_error_while_reject_unauthorized_is_false = did_have_handshaking_error_while_reject_unauthorized_is_false;
                pending.verification = verification;
                bun.assert(hostname.len <= @min(pending.hostname_buf.len, std.math.maxInt(u8)));
                @memcpy(pending.hostname_buf[0..hostname.len], hostname);
                pending.hostname_len = @as(u8, @intCast(hostname.len));
                pending.port = port;
                pending.owner = _;
                pending.park_seq = _.park_seq;
                pending.ssl_config = if (ssl_config != null) ssl_config.?.clone() else null;
                pending.proxy_tunnel = if (tunnel != null) ProxyTunnel.RefPtr.takeRef(tunnel.?) else null;
                pending.proxy_auth_hash = proxy_auth_hash;
                pending.target_hostname = if (tunnel != null && target_hostname.len > 0)
                    bun.handleOom(unsafe { bun.default_allocator.dupe(u8, target_hostname) })
                else
                    "";
                pending.target_port = target_port;
                pending.h2_session = h2_session;
                pending.pool_id = pool.id;
                pending.idle_timeout_seconds = pool.idle_timeout_seconds;
                pending.keepalive_reuse_ms = keepalive_reuse_ms;
                pending.parked_at_ns = if (pool.idle_timeout_seconds > 0 || keepalive_reuse_ms > 0) bun.timespec.now(.force_real_time).ns() else 0;
                return;
            }
        }
        if (tunnel != null) {
            tunnel.?.shutdown();
            tunnel.?.detachAndDeref();
        }
        if (s := h2_session) {
            s.deref();
            @This().terminateSocket(socket);
        } else {
            @This().closeSocket(socket);
        }
    }

    ref_count: RefCount,
    pending_sockets: PooledSocketHiveAllocator,
    pending_unix_sockets: PooledUnixSocketHiveAllocator = PooledUnixSocketHiveAllocator.init(),
    park_seq: u64 = 0,
    group: SocketGroup = .{},
    secure: (*bun.BoringSSL.c.SSL_CTX)? = null,
    active_h2_sessions: bun.collections.ArrayListDefault(*bun.http.H2.ClientSession).Unmanaged = .{},
    pending_h2_connects: bun.collections.ArrayListDefault(*bun.http.H2.PendingConnect).Unmanaged = .{},
    /// Client-side TLS session cache; populated only when `ssl`.
    session_cache: bun.http.session_cache.SessionCache = .{},
}

pub const NewHTTPContext = HTTPContext;
