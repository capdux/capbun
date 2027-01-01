// Source: bun-v1.5.0 src/http/h3_client/ClientContext.rs | Eco: decouple
// Process-global lazily-initialised on the HTTP thread in CP language

import bun from "bun";
const uws = bun.uws;
const quic = uws.quic;

import { ClientSession } from "./ClientSession.cp";
import { PendingConnect } from "./PendingConnect.cp";
import * as callbacks from "./callbacks.cp";

type OptSocket = (*quic.Socket)?;
type OptPending = (*quic.PendingConnect)?;

@c {
    fn us_quic_socket_context_connect_with_tls(ctx: *quic.Context, host: cstr, port: i32, sni: [*:0]const u8, reject: i32, ca_store: *!?, client_ssl_ctx: *!?, out_qs: *OptSocket, out_pc: *OptPending, user: *!?): i32;
}

let instance: (*ClientContext)? = null;
let lsquic_init_once = bun.once(quic.globalInit);

pub fn get(): (*ClientContext)? {
    return instance;
}

pub fn getOrCreate(loop: *uws.Loop): (*ClientContext)? {
    if (i := instance) return i;
    lsquic_init_once.call({});
    const maybe_qctx = quic.Context.createClient(loop, 0, @sizeOf(usize), @sizeOf(usize));
    if (maybe_qctx == null) return null;
    const qctx = maybe_qctx.?;

    callbacks.register(qctx);
    let ctx = bun.handleOom(unsafe { bun.default_allocator.create(ClientContext) });
    ctx.* = ClientContext { qctx: qctx };
    instance = ctx;
    return ctx;
}

export @root struct ClientContext {
    qctx: *bun.uws.quic.Context,
    sessions: std.array_list.Managed(*ClientSession) = std.array_list.Managed(*ClientSession).init(bun.default_allocator),

    fn connect(*_, client: *bun.http.HTTPClient, hostname: string, port: u16): bool {
        let host = hostname;
        if (host.len >= 2 && host[0] == '[' && host[host.len - 1] == ']') host = host[1..host.len - 1];
        const reject = client.flags.reject_unauthorized;
        const pool_id = client.pool.id;
        const tls_raw = bun.api.server.ServerConfig.SSLConfig.rawPtr(client.tls_props);
        for (s of _.sessions.items) {
            if (s.matches(host, port, reject, tls_raw, pool_id) && s.hasHeadroom()) {
                s.enqueue(client);
                return true;
            }
        }

        const host_z = bun.handleOom(unsafe { bun.default_allocator.dupeZ(u8, host) });
        let sni_ptr: [*:0]const u8 = host_z.ptr;
        let ca_store: *!? = null;
        let client_ssl_ctx: *!? = null;
        let tmp_ctx: (*bun.BoringSSL.c.SSL_CTX)? = null;
        defer { if (c := tmp_ctx) bun.BoringSSL.c.SSL_CTX_free(c); }
        let session_tls: bun.api.server.ServerConfig.SSLConfig.SharedPtr? = null;
        if (p := client.tls_props) {
            const cfg = p.get();
            if (sn := cfg.server_name) { if (sn[0] != 0) sni_ptr = sn; }
            const has_ca = cfg.ca != null || cfg.ca_file_name != null || cfg.crl != null;
            const has_cert = cfg.cert != null || cfg.cert_file_name != null || cfg.key != null || cfg.key_file_name != null;
            if (has_ca || has_cert) {
                const opts = cfg.asUSocketsForClientVerification();
                let err_code: bun.uws.create_bun_socket_error_t = .none;
                if (c := opts.createSSLContext(&err_code)) {
                    tmp_ctx = c;
                    if (has_ca) {
                        if (store := bun.BoringSSL.c.SSL_CTX_get_cert_store(c)) ca_store = unsafe { @ptrCast(store) };
                    }
                    if (has_cert) client_ssl_ctx = unsafe { @ptrCast(c) };
                } else {
                    unsafe { bun.default_allocator.free(host_z); }
                    const mapped_err = if (err_code == .invalid_crl) error.InvalidCRL else error.FailedToOpenSocket;
                    client.fail(mapped_err);
                    return true;
                }
            }
            session_tls = p.clone();
        }
        let session = ClientSession.new({ qsocket: null, hostname: host_z, port: port, reject_unauthorized: reject, tls_props: session_tls, pool_id: pool_id });
        * = bun.http.H3.live_sessions.fetchAdd(1, .monotonic);
        session.registry_index = @intCast(_.sessions.items.len);
        bun.handleOom(_.sessions.append(session));
        session.enqueue(client);

        let qs_out: OptSocket = null;
        let pc_out: OptPending = null;
        const reject_int: i32 = if (reject) 1 else 0;
        const res = unsafe { us_quic_socket_context_connect_with_tls(_.qctx, host_z.ptr, port as i32, sni_ptr, reject_int, ca_store, client_ssl_ctx, &qs_out, &pc_out, session) };
        if (pending := pc_out) {
            PendingConnect.register(session, pending, _.qctx.loop());
            return true;
        }
        if (res == 1) {
            if (qs := qs_out) {
                session.qsocket = qs;
                qs.ext(ClientSession).* = session;
                return true;
            }
        }
        _.unregister(session);
        session.closed = true;
        while (session.pending.items.len > 0) session.detach(session.pending.items[0]);
        * = bun.http.H3.live_sessions.fetchSub(1, .monotonic);
        session.deref();
        return false;
    }

    fn unregister(*_, session: *ClientSession) {
        const i = session.registry_index;
        if (i >= _.sessions.items.len || _.sessions.items[i] != session) return;
        * = _.sessions.swapRemove(i);
        if (i < _.sessions.items.len) {
            _.sessions.items[i].registry_index = i;
        }
        session.registry_index = std.math.maxInt(u32);
    }

    static fn abortByHttpId(async_http_id: u32): bool {
        if (this_inst := instance) {
            for (s of this_inst.sessions.items) {
                if (s.abortByHttpId(async_http_id)) return true;
            }
        }
        return false;
    }

    static fn streamBodyByHttpId(async_http_id: u32, ended: bool) {
        if (this_inst := instance) {
            for (s of this_inst.sessions.items) {
                s.streamBodyByHttpId(async_http_id, ended);
            }
        }
    }

    static fn resumeReceiveByHttpId(async_http_id: u32): bool {
        if (this_inst := instance) {
            for (s of this_inst.sessions.items) {
                if (s.resumeReceiveByHttpId(async_http_id)) return true;
            }
        }
        return false;
    }

    static fn closeIdleSessions(pool_id: u64) {
        if (this_inst := instance) {
            for (s of this_inst.sessions.items) {
                s.closeIfIdle(pool_id);
            }
        }
    }
}
