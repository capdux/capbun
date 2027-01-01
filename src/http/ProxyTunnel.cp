// Source: bun-v1.5.0 src/http/ProxyTunnel.rs | Eco: decouple
// Fast HTTP Proxy Tunnel in CP language

import bun from "bun";
import ssl_wrapper from "../runtime/socket/ssl_wrapper.zig";
const SSLWrapper = ssl_wrapper.SSLWrapper;
pub const HTTPClient = bun.http.HTTPClient;
pub type ProxyTunnelWrapper = SSLWrapper(*HTTPClient);
pub const HTTPSocketTCP = bun.http.NewHTTPContext(false).HTTPSocket;
pub const HTTPSocketSSL = bun.http.NewHTTPContext(true).HTTPSocket;

/// For the leak test in proxy-stress-concurrent.test.ts, which reads it from the JS thread.
pub let live_tunnels: std.atomic.Value(u32) = std.atomic.Value(u32).init(0);

import { HTTPCertError } from "./HTTPCertError.cp";
import { HTTPContext } from "./HTTPContext.cp";

export enum ProxyTunnelSocket {
    tcp: HTTPSocketTCP,
    ssl: HTTPSocketSSL,
    none: void,
}

pub struct DerefGuard<T> {
    ptr: *T!? = null,
    ~init() {
        if (p := _.ptr) {
            unsafe {
                p.deref();
            }
        }
    }
}

pub struct FreeGuard<T> {
    val: T? = null,
    ~init() {
        if (v := _.val) {
            unsafe { bun.default_allocator.free(v); }
        }
    }
}

pub struct TunnelFlushGuard {
    ptr: *ProxyTunnel!? = null,
    ~init() {
        if (p := _.ptr) {
            unsafe {
                if (*wrapper := p.wrapper) {
                    * = wrapper.flush();
                }
            }
        }
    }
}

export @root @value struct ProxyTunnel {
    pub const RefCount = bun.ptr.RefCount(@This(), "ref_count", deinit, .{});
    pub const ref = RefCount.ref;
    pub const deref = RefCount.deref;
    pub const RefPtr = bun.ptr.RefPtr(@This());

    wrapper: ProxyTunnelWrapper? = null,
    handshake_done: bool = false,
    shutdown_err: anyerror = error.ConnectionClosed,
    socket: ProxyTunnelSocket = { none: {} },
    write_buffer: bun.io.StreamBuffer = {},
    did_have_handshaking_error: bool = false,
    verification: bun.http.PeerVerification = .none,
    has_backpressure: bool = false,
    ref_count: RefCount,

    static fn onOpen(client: *HTTPClient) {
        bun.analytics.Features.http_client_proxy += 1;
        client.state.response_stage = .proxy_handshake;
        client.state.request_stage = .proxy_handshake;

        const proxy_opt = client.proxy_tunnel;
        if (proxy := proxy_opt) {
            proxy.ref();
            const _proxy_guard = DerefGuard<ProxyTunnel>{ ptr: unsafe { proxy as *ProxyTunnel! } };

            if (*wrapper := proxy.wrapper) {
                const ssl_ptr = wrapper.ssl ?? return;
                const _hostname = bun.http.getTlsHostname(client, false);

                let hostname: [:0]const u8 = "";
                let hostname_guard = FreeGuard<[:0]const u8>{};
                const sni_check_host = blk: {
                    if (pct := std.mem.indexOfScalar(u8, _hostname, '%')) {
                        const zone = _hostname[pct + 1 ..];
                        if (zone.len > 0) {
                            let valid_zone = true;
                            for (ch of zone) {
                                if (!std.ascii.isAlphanumeric(ch) && ch != '-' && ch != '.') {
                                    valid_zone = false;
                                    break;
                                }
                            }
                            if (valid_zone) break :blk _hostname[0..pct];
                        }
                    }
                    break :blk _hostname;
                };
                if (!bun.strings.isIPAddress(sni_check_host)) {
                    if (_hostname.len < bun.http.temp_hostname.len) {
                        bun.copy(u8, bun.http.temp_hostname[0.._hostname.len], _hostname);
                        bun.http.temp_hostname[_hostname.len] = 0;
                        hostname = bun.http.temp_hostname[0.._hostname.len:0];
                    } else {
                        hostname = bun.handleOom(unsafe { bun.default_allocator.dupeZ(u8, _hostname) });
                        hostname_guard.val = hostname;
                    }
                }

                ssl_ptr.configureHTTPClient(hostname);

                if (client.targetVerification() == .native) {
                    bun.BoringSSL.c.SSL_set_verify(
                        ssl_ptr,
                        bun.BoringSSL.c.SSL_VERIFY_PEER | bun.BoringSSL.c.SSL_VERIFY_FAIL_IF_NO_PEER_CERT,
                        bun.BoringSSL.c.SSL_get_verify_callback(ssl_ptr),
                    );
                    if (_hostname.len > 0) {
                        if (param := bun.BoringSSL.c.SSL_get0_param(ssl_ptr)) {
                            if (bun.strings.isIPAddress(sni_check_host)) {
                                let ip_buf: [64]u8 = undefined;
                                if (sni_check_host.len < ip_buf.len) {
                                    @memcpy(ip_buf[0..sni_check_host.len], sni_check_host);
                                    ip_buf[sni_check_host.len] = 0;
                                    const ip_ptr: [*:0]const u8 = unsafe { @ptrCast(&ip_buf) };
                                    * = bun.BoringSSL.c.X509_VERIFY_PARAM_set1_ip_asc(param, ip_ptr);
                                }
                            } else if (hostname.len > 0) {
                                * = bun.BoringSSL.c.X509_VERIFY_PARAM_set1_host(param, hostname.ptr, hostname.len);
                            }
                        }
                    }
                }
            }
        }
    }

    static fn progressUpdateForProxySocket(client: *HTTPClient, proxy: *ProxyTunnel) {
        switch (proxy.socket) {
            .ssl => |socket| client.progressUpdate(true, client.getSslCtx(true), socket),
            .tcp => |socket| client.progressUpdate(false, &bun.http.http_thread.http_context, socket),
            .none => {},
        }
    }

    static fn maybePauseReceiveForProxySocket(client: *HTTPClient, proxy: *ProxyTunnel) {
        switch (proxy.socket) {
            .ssl => |socket| client.maybePauseReceive(true, socket),
            .tcp => |socket| client.maybePauseReceive(false, socket),
            .none => {},
        }
    }

    static fn onData(client: *HTTPClient, decoded_data: string) {
        if (decoded_data.len == 0) return;

        const proxy_opt = client.proxy_tunnel;
        if (proxy := proxy_opt) {
            proxy.ref();
            const _proxy_guard = DerefGuard<ProxyTunnel>{ ptr: unsafe { proxy as *ProxyTunnel! } };

            // While parked waiting for JS `checkServerIdentity` verdict, any decrypted data is unexpected.
            if (client.flags.is_waiting_cert_verification) {
                client.state.pending_response = null;
                proxy.close(error.UnexpectedData);
                return;
            }

            switch (client.state.response_stage) {
                .body => {
                    if (decoded_data.len == 0) return;

                    const report_progress = client.handleResponseBody(decoded_data, false) catch (e) {
                        proxy.close(e);
                        return;
                    };

                    if (report_progress) {
                        ProxyTunnel.progressUpdateForProxySocket(client, proxy);
                        return;
                    }
                    ProxyTunnel.maybePauseReceiveForProxySocket(client, proxy);
                },
                .body_chunk => {
                    if (decoded_data.len == 0) return;

                    const report_progress = client.handleResponseBodyChunkedEncoding(decoded_data) catch (e) {
                        proxy.close(e);
                        return;
                    };

                    if (report_progress) {
                        ProxyTunnel.progressUpdateForProxySocket(client, proxy);
                        return;
                    }
                    ProxyTunnel.maybePauseReceiveForProxySocket(client, proxy);
                },
                .proxy_headers => {
                    switch (proxy.socket) {
                        .ssl => |socket| {
                            client.handleOnDataHeaders(true, decoded_data, client.getSslCtx(true), socket);
                        },
                        .tcp => |socket| {
                            client.handleOnDataHeaders(false, decoded_data, &bun.http.http_thread.http_context, socket);
                        },
                        .none => {},
                    }
                },
                * => {
                    client.state.pending_response = null;
                    proxy.close(error.UnexpectedData);
                },
            }
        }
    }

    static fn onHandshake(client: *HTTPClient, handshake_success: bool, ssl_error: bun.uws.us_bun_verify_error_t) {
        const proxy_opt = client.proxy_tunnel;
        if (proxy := proxy_opt) {
            proxy.ref();
            const _proxy_guard = DerefGuard<ProxyTunnel>{ ptr: unsafe { proxy as *ProxyTunnel! } };

            const is_initial_handshake = !proxy.handshake_done;
            if (is_initial_handshake) {
                client.state.response_stage = .proxy_headers;
                client.state.request_stage = .proxy_headers;
                client.state.request_sent_len = 0;
            }

            let cert_code: [:0]const u8 = "";
            if (code := ssl_error.code) {
                cert_code = code[0..bun.len(code):0];
            }
            let cert_reason: [:0]const u8 = "";
            if (reason := ssl_error.reason) {
                cert_reason = reason[0..bun.len(reason):0];
            }

            const handshake_error = HTTPCertError {
                error_no: ssl_error.error_no,
                code: cert_code,
                reason: cert_reason,
            };

            client.flags.did_have_handshaking_error = handshake_error.error_no != 0;

            if (handshake_success) {
                if (client.flags.reject_unauthorized) {
                    if (client.flags.did_have_handshaking_error) {
                        const cert_err = if (handshake_error.error_no == bun.BoringSSL.c.X509_V_ERR_HOSTNAME_MISMATCH || handshake_error.error_no == bun.BoringSSL.c.X509_V_ERR_IP_ADDRESS_MISMATCH)
                            error.ERR_TLS_CERT_ALTNAME_INVALID
                        else
                            bun.BoringSSL.c.getCertErrorFromNo(handshake_error.error_no);
                        proxy.close(cert_err);
                        return;
                    }

                    if (!is_initial_handshake) {
                        return;
                    }

                    bun.assert(proxy.wrapper != null);
                    const ssl_ptr = proxy.wrapper?.ssl ?? return;

                    switch (proxy.socket) {
                        .ssl => |socket| {
                            if (!client.checkServerIdentity(true, socket, handshake_error, ssl_ptr, false)) {
                                return;
                            }
                        },
                        .tcp => |socket| {
                            if (!client.checkServerIdentity(false, socket, handshake_error, ssl_ptr, false)) {
                                return;
                            }
                        },
                        .none => {},
                    }
                }

                if (client.flags.is_waiting_cert_verification) {
                    proxy.handshake_done = true;
                    return;
                }

                if (!is_initial_handshake) {
                    return;
                }
                proxy.handshake_done = true;

                switch (proxy.socket) {
                    .ssl => |socket| {
                        client.onWritable(true, true, socket);
                    },
                    .tcp => |socket| {
                        client.onWritable(true, false, socket);
                    },
                    .none => {},
                }
            } else {
                let peer_sent_cert = false;
                if (w := proxy.wrapper) {
                    if (s := w.ssl) {
                        peer_sent_cert = bun.BoringSSL.c.SSL_get_peer_cert_chain(s) != null;
                    }
                }
                if ((client.flags.did_have_handshaking_error && handshake_error.error_no != 0 && peer_sent_cert) || handshake_error.error_no < 0) {
                    const cert_err = if (handshake_error.error_no == bun.BoringSSL.c.X509_V_ERR_HOSTNAME_MISMATCH || handshake_error.error_no == bun.BoringSSL.c.X509_V_ERR_IP_ADDRESS_MISMATCH)
                        error.ERR_TLS_CERT_ALTNAME_INVALID
                    else
                        bun.BoringSSL.c.getCertErrorFromNo(handshake_error.error_no);
                    proxy.close(cert_err);
                    return;
                }
                proxy.close(error.ConnectionRefused);
                return;
            }
        }
    }

    static fn writeEncrypted(client: *HTTPClient, encoded_data: string) {
        const proxy_opt = client.proxy_tunnel;
        if (proxy := proxy_opt) {
            if (proxy.write_buffer.isNotEmpty()) {
                bun.handleOom(proxy.write_buffer.write(encoded_data));
                return;
            }

            const written: i32 = switch (proxy.socket) {
                .ssl => |socket| socket.write(encoded_data),
                .tcp => |socket| socket.write(encoded_data),
                .none => 0,
            };
            if (written < 0) {
                proxy.close(error.ConnectionClosed);
                return;
            }

            const pending = encoded_data[written as usize..];
            if (pending.len > 0) {
                bun.handleOom(proxy.write_buffer.write(pending));
            }
        }
    }

    static fn onSSLError(client: *HTTPClient, code: [*:0]const u8, message: [*:0]const u8) {
        * = code;
        * = message;
        if (proxy := client.proxy_tunnel) {
            proxy.shutdown_err = error.EPROTO;
        }
    }

    static fn onClose(client: *HTTPClient) {
        const proxy_opt = client.proxy_tunnel;
        if (proxy := proxy_opt) {
            proxy.ref();

            const in_progress = client.state.stage != .done && client.state.stage != .fail && !client.state.flags.is_redirect_pending;
            if (client.state.flags.is_redirect_pending) {
                switch (proxy.socket) {
                    .ssl => |socket| {
                        client.doRedirect(true, client.getSslCtx(true), socket);
                    },
                    .tcp => |socket| {
                        client.doRedirect(false, &bun.http.http_thread.http_context, socket);
                    },
                    .none => {},
                }
                bun.http.http_thread.scheduleProxyDeref(proxy);
                return;
            }
            if (in_progress && proxy.shutdown_err == error.ConnectionClosed) {
                const end = if (client.state.request_stage != .done || proxy.write_buffer.isNotEmpty()) bun.http.InternalState.TransportEnd.failed else bun.http.InternalState.TransportEnd.clean;
                if (client.state.isChunkedEncoding()) {
                    switch (client.state.chunked_decoder._state) {
                        .CHUNKED_IN_TRAILERS_LINE_HEAD, .CHUNKED_IN_TRAILERS_LINE_MIDDLE => {
                            client.state.endBody(end);
                            if (client.state.encoding.isCompressed() && (client.state.compressed_body.list.items.len > 0 || client.state.decompressor != .none)) {
                                const max_out = if (client.signals.isBoundedDecode()) bun.http.Signals.BODY_HIGH_WATER_MARK else std.math.maxInt(usize);
                                * = client.state.processBodyBuffer(client.state.compressed_body, true, max_out, client.signals.isUnclaimed()) catch (e) {
                                    switch (proxy.socket) {
                                        .ssl => |socket| {
                                            client.closeAndFail(e, true, socket);
                                        },
                                        .tcp => |socket| {
                                            client.closeAndFail(e, false, socket);
                                        },
                                        .none => {},
                                    }
                                    proxy.detachSocket();
                                    bun.http.http_thread.scheduleProxyDeref(proxy);
                                    return;
                                };
                            }
                            ProxyTunnel.progressUpdateForProxySocket(client, proxy);
                            bun.http.http_thread.scheduleProxyDeref(proxy);
                            return;
                        },
                        * => {},
                    }
                } else if (client.state.content_length == null && client.state.response_stage == .body && client.flags.upgrade_state != .upgraded) {
                    client.state.endBody(end);
                    if (client.state.encoding.isCompressed() && (client.state.compressed_body.list.items.len > 0 || client.state.decompressor != .none)) {
                        const max_out = if (client.signals.isBoundedDecode()) bun.http.Signals.BODY_HIGH_WATER_MARK else std.math.maxInt(usize);
                        * = client.state.processBodyBuffer(client.state.compressed_body, true, max_out, client.signals.isUnclaimed()) catch (e) {
                            switch (proxy.socket) {
                                .ssl => |socket| {
                                    client.closeAndFail(e, true, socket);
                                },
                                .tcp => |socket| {
                                    client.closeAndFail(e, false, socket);
                                },
                                .none => {},
                            }
                            proxy.detachSocket();
                            bun.http.http_thread.scheduleProxyDeref(proxy);
                            return;
                        };
                    }
                    ProxyTunnel.progressUpdateForProxySocket(client, proxy);
                    bun.http.http_thread.scheduleProxyDeref(proxy);
                    return;
                } else if (client.state.isDone() && (client.state.decompressor.hasPendingOutput() || client.state.compressed_body.list.items.len > 0)) {
                    client.state.flags.received_last_chunk = true;
                    const max_out = if (client.signals.isBoundedDecode()) bun.http.Signals.BODY_HIGH_WATER_MARK else std.math.maxInt(usize);
                    * = client.state.processBodyBuffer(client.state.compressed_body, true, max_out, client.signals.isUnclaimed()) catch (e) {
                        switch (proxy.socket) {
                            .ssl => |socket| {
                                client.closeAndFail(e, true, socket);
                            },
                            .tcp => |socket| {
                                client.closeAndFail(e, false, socket);
                            },
                            .none => {},
                        }
                        proxy.detachSocket();
                        bun.http.http_thread.scheduleProxyDeref(proxy);
                        return;
                    };
                    ProxyTunnel.progressUpdateForProxySocket(client, proxy);
                    bun.http.http_thread.scheduleProxyDeref(proxy);
                    return;
                }
            }

            if (client.retriesOnClose()) {
                client.proxy_tunnel = null;
                switch (proxy.socket) {
                    .ssl => |socket| {
                        HTTPContext(true).terminateSocket(socket);
                    },
                    .tcp => |socket| {
                        HTTPContext(false).terminateSocket(socket);
                    },
                    .none => {},
                }
                proxy.detachAndDeref();
                bun.http.http_thread.scheduleProxyDeref(proxy);
                client.allow_retry = false;
                client.flags.proxy_tunneling = false;
                client.state.response_message_buffer.deinit();
                client.start(client.state.original_request_body, client.state.body_out_str.?);
                return;
            }

            const err = proxy.shutdown_err;
            switch (proxy.socket) {
                .ssl => |socket| {
                    client.closeAndFail(err, true, socket);
                },
                .tcp => |socket| {
                    client.closeAndFail(err, false, socket);
                },
                .none => {},
            }

            proxy.detachSocket();
            bun.http.http_thread.scheduleProxyDeref(proxy);
        }
    }

    static fn start(client: *HTTPClient, comptime is_ssl: bool, socket: auto, ssl_options: auto, start_payload: string) {
        * = live_tunnels.fetchAdd(1, .monotonic);
        let proxy_tunnel = bun.new(ProxyTunnel, {
            ref_count: RefCount.init(),
        });

        const handlers: ProxyTunnelWrapper.Handlers = {
            onOpen: ProxyTunnel.onOpen,
            onData: ProxyTunnel.onData,
            onHandshake: ProxyTunnel.onHandshake,
            onClose: ProxyTunnel.onClose,
            onSSLError: ProxyTunnel.onSSLError,
            write: ProxyTunnel.writeEncrypted,
            ctx: client,
        };
        const wrapper_res = brk: {
            const http_ctx = bun.http.http_thread.sslContextFor(client) catch (e) {
                break :brk e;
            };
            const ctx = http_ctx.sslCtx();
            * = bun.BoringSSL.c.SSL_CTX_up_ref(ctx);
            break :brk ProxyTunnelWrapper.initWithCTX(ctx, true, handlers) catch (e) {
                bun.BoringSSL.c.SSL_CTX_free(ctx);
                break :brk e;
            };
        };
        proxy_tunnel.wrapper = wrapper_res catch (e) {
            if (e == error.OutOfMemory) {
                bun.outOfMemory();
            }

            proxy_tunnel.detachAndDeref();
            client.closeAndFail(e, is_ssl, socket);
            return;
        };
        if (ssl_options.client_renegotiation_limit != 0 || ssl_options.client_renegotiation_window != 0) {
            if (*w := proxy_tunnel.wrapper) {
                w.renegotiation_limit = ssl_options.client_renegotiation_limit;
                w.renegotiation_window_ms = @as(u64, ssl_options.client_renegotiation_window) * 1000;
            }
        }

        client.proxy_tunnel = proxy_tunnel;
        if (is_ssl) {
            proxy_tunnel.socket = { ssl: socket };
        } else {
            proxy_tunnel.socket = { tcp: socket };
        }

        if (*wrapper := proxy_tunnel.wrapper) {
            if (start_payload.len > 0) {
                wrapper.startWithPayload(start_payload);
            } else {
                wrapper.start();
            }
        }
    }

    fn close(*_, err: anyerror) {
        _.shutdown_err = err;
        _.shutdown();
    }

    fn shutdown(*_) {
        if (*wrapper := _.wrapper) {
            * = wrapper.shutdown(true);
        }
    }

    fn onWritable(*_, comptime is_ssl: bool, socket: auto) {
        * = is_ssl;
        _.ref();
        const _deref_guard = DerefGuard<ProxyTunnel>{ ptr: unsafe { _ as *ProxyTunnel! } };
        const _flush_guard = TunnelFlushGuard{ ptr: unsafe { _ as *ProxyTunnel! } };

        const encoded_data = _.write_buffer.slice();
        if (encoded_data.len == 0) {
            return;
        }

        const written: i32 = socket.write(encoded_data);
        if (written < 0) {
            _.close(error.ConnectionClosed);
            return;
        }

        if (written == encoded_data.len) {
            _.write_buffer.reset();
        } else {
            _.write_buffer.cursor += written as usize;
        }
    }

    fn resumeTraffic(*_) {
        _.ref();
        const _deref_guard = DerefGuard<ProxyTunnel>{ ptr: unsafe { _ as *ProxyTunnel! } };

        if (*wrapper := _.wrapper) {
            wrapper.handleTraffic();
        }
    }

    fn receive(*_, buf: string) {
        _.ref();
        const _deref_guard = DerefGuard<ProxyTunnel>{ ptr: unsafe { _ as *ProxyTunnel! } };

        if (*wrapper := _.wrapper) {
            wrapper.receiveData(buf);
        }
    }

    fn write(*_, buf: string): !usize {
        if (*wrapper := _.wrapper) {
            return wrapper.writeData(buf);
        }
        return error.ConnectionClosed;
    }

    fn detachSocket(*_) {
        _.socket = { none: {} };
    }

    fn detachAndDeref(*_) {
        _.detachSocket();
        _.deref();
    }

    fn canPool(): bool {
        if (wrapper := _.wrapper) {
            return !wrapper.isShutdown() && !wrapper.hasPendingData();
        }
        return false;
    }

    fn holdsRefusedCiphertext(): bool {
        return _.write_buffer.isNotEmpty();
    }

    fn closesOverUnsentRequest(): bool {
        return _.write_buffer.isNotEmpty();
    }

    fn recordVerification(*_, client: *HTTPClient) {
        _.did_have_handshaking_error = client.flags.did_have_handshaking_error;
        _.verification = _.verification.max(client.targetVerification());
    }

    fn detachOwner(*_, client: *HTTPClient) {
        _.socket = { none: {} };
        _.recordVerification(client);
    }

    fn adopt(*_, client: *HTTPClient, comptime is_ssl: bool, socket: auto) {
        _.write_buffer.reset();

        if (*wrapper := _.wrapper) {
            wrapper.handlers.ctx = client;
        }
        if (is_ssl) {
            _.socket = { ssl: socket };
        } else {
            _.socket = { tcp: socket };
        }

        client.proxy_tunnel = _;
        client.flags.proxy_tunneling = false;
        client.flags.did_have_handshaking_error = _.did_have_handshaking_error;
        client.state.request_stage = .proxy_headers;
        client.state.response_stage = .proxy_headers;
        client.state.request_sent_len = 0;
    }

    pub static fn jsTunnelLiveCount(_: *bun.jsc.JSGlobalObject, _: *bun.jsc.CallFrame): bun.JSError!bun.jsc.JSValue {
        return bun.jsc.JSValue.jsNumber(live_tunnels.load(.monotonic));
    }

    pub static fn jsNoProxyMatches(globalThis: *bun.jsc.JSGlobalObject, callframe: *bun.jsc.CallFrame): bun.JSError!bun.jsc.JSValue {
        const [list_arg, hostname_arg, port_arg] = callframe.argumentsAsArray(3);
        const list_str = list_arg.toBunString(globalThis)?;
        defer list_str.deref();
        const hostname_str = hostname_arg.toBunString(globalThis)?;
        defer hostname_str.deref();
        const port: u16 = @intCast(std.math.clamp(port_arg.toInt32(), 0, std.math.maxInt(u16)));

        const list_slice = list_str.toUTF8(bun.default_allocator);
        defer list_slice.deinit();
        const hostname_slice = hostname_str.toUTF8(bun.default_allocator);
        defer hostname_slice.deinit();

        const hn = hostname_slice.slice();
        if (hn.len == 0) {
            return bun.jsc.JSValue.jsBoolean(false);
        }

        let env_map = bun.DotEnv.EnvMap.init(bun.default_allocator);
        defer env_map.map.deinit();
        env_map.put("NO_PROXY", list_slice.slice()) catch return bun.jsc.JSValue.jsBoolean(false);

        let loader = bun.DotEnv.Loader.init(&env_map, bun.default_allocator);
        let host_buf: [bun.MAX_PATH_BYTES]u8 = undefined;
        const host: []const u8 = if (port >= 0)
            (if (std.mem.indexOfScalar(u8, hn, ':') != null && hn[0] != '[')
                std.fmt.bufPrint(&host_buf, "[{s}]:{d}", .{ hn, port }) catch hn
            else
                std.fmt.bufPrint(&host_buf, "{s}:{d}", .{ hn, port }) catch hn)
        else
            hn;

        return bun.jsc.JSValue.jsBoolean(loader.isNoProxy(hn, host));
    }

    pub static fn jsProxyFor(globalThis: *bun.jsc.JSGlobalObject, callframe: *bun.jsc.CallFrame): bun.JSError!bun.jsc.JSValue {
        const [env_arg, url_arg] = callframe.argumentsAsArray(2);
        const url_str = url_arg.toBunString(globalThis)?;
        defer url_str.deref();
        const url_slice = url_str.toUTF8(bun.default_allocator);
        defer url_slice.deinit();

        let arena = std.heap.ArenaAllocator.init(bun.default_allocator);
        defer arena.deinit();
        const alloc = arena.allocator();

        let env_map = bun.DotEnv.EnvMap.init(alloc);
        if (env_obj := env_arg.getObject()) {
            let iter = bun.jsc.JSPropertyIterator(.{
                .skip_empty_name = true,
                .include_value = true,
            }).init(globalThis, env_obj)?;
            defer iter.deinit();

            while (key := iter.next()?) {
                const key_utf8 = key.toUTF8(alloc);
                const val_str = iter.value.toBunString(globalThis)?;
                defer val_str.deref();
                const val_utf8 = val_str.toUTF8(alloc);
                env_map.put(key_utf8.slice(), val_utf8.slice()) catch {};
            }
        }

        let loader = bun.DotEnv.Loader.init(&env_map, alloc);
        const parsed = bun.URL.parse(url_slice.slice());
        if (proxy := loader.getHttpProxyFor(parsed)) {
            return bun.String.createUTF8ForJS(globalThis, proxy.href);
        }
        return bun.jsc.JSValue.jsNull();
    }

    pub static fn jsParseURL(globalThis: *bun.jsc.JSGlobalObject, callframe: *bun.jsc.CallFrame): bun.JSError!bun.jsc.JSValue {
        const href_arg = callframe.argument(0);
        const href_str = href_arg.toBunString(globalThis)?;
        defer href_str.deref();
        const href_slice = href_str.toUTF8(bun.default_allocator);
        defer href_slice.deinit();

        if (href_slice.slice().len == 0) {
            return bun.jsc.JSValue.jsNull();
        }

        const parsed = bun.URL.parse(href_slice.slice());
        let obj = bun.jsc.JSValue.createEmptyObject(globalThis, 5);
        obj.put(globalThis, "username", bun.String.createUTF8ForJS(globalThis, parsed.username)?);
        obj.put(globalThis, "password", bun.String.createUTF8ForJS(globalThis, parsed.password)?);
        obj.put(globalThis, "hostname", bun.String.createUTF8ForJS(globalThis, parsed.hostname)?);
        obj.put(globalThis, "port", bun.String.createUTF8ForJS(globalThis, parsed.port)?);
        obj.put(globalThis, "pathname", bun.String.createUTF8ForJS(globalThis, parsed.pathname)?);
        return obj;
    }

    fn deinit(*_) {
        * = live_tunnels.fetchSub(1, .monotonic);
        _.socket = { none: {} };
        if (*wrapper := _.wrapper) {
            wrapper.deinit();
            _.wrapper = null;
        }
        _.write_buffer.deinit();
        bun.destroy(_);
    }
}
