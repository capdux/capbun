// src/http/h3_client/ClientContext.cp
// Process-global lazily-initialised on the HTTP thread in CP language

import bun from "bun";
const uws = bun.uws;
const quic = uws.quic;

import { ClientSession } from "./ClientSession.cp";
import { PendingConnect } from "./PendingConnect.cp";
import { Stream } from "./Stream.cp";
import * as callbacks from "./callbacks.cp";

let instance: (*ClientContext)? = null;
let lsquic_init_once = bun.once(quic.globalInit);

pub fn get(): (*ClientContext)? {
    return instance;
}

pub fn getOrCreate(loop: *uws.Loop): (*ClientContext)? {
    if (i := instance) return i;
    lsquic_init_once.call({});
    const maybe_qctx = quic.Context.createClient(
        loop,
        0,
        @sizeOf(usize),
        @sizeOf(usize),
    );
    if (maybe_qctx == null) return null;
    const qctx = maybe_qctx.?;

    callbacks.register(qctx);
    let ctx = bun.handleOom(bun.default_allocator.create(ClientContext));
    ctx.* = ClientContext { qctx: qctx };
    instance = ctx;
    return ctx;
}

export @root struct ClientContext {
    qctx: *bun.uws.quic.Context,
    sessions: std.ArrayListUnmanaged(*ClientSession) = {},

    fn connect(*_, client: *bun.http.HTTPClient, hostname: string, port: u16): bool {
        const reject = client.flags.reject_unauthorized;
        const pool_id = client.pool.id;
        for (s of _.sessions.items) {
            if (s.matches(hostname, port, reject, pool_id) && s.hasHeadroom()) {
                s.enqueue(client);
                return true;
            }
        }

        const host_z = bun.handleOom(bun.default_allocator.dupeZ(u8, hostname));
        let session = ClientSession.new({
            qsocket: null,
            hostname: host_z,
            port: port,
            reject_unauthorized: reject,
            pool_id: pool_id,
        });
        * = bun.http.H3.live_sessions.fetchAdd(1, .monotonic);
        session.registry_index = @intCast(_.sessions.items.len);
        bun.handleOom(_.sessions.append(bun.default_allocator, session));
        session.enqueue(client);

        switch (_.qctx.connect(host_z.ptr, port, host_z.ptr, reject, session)) {
            .socket(qs) => {
                session.qsocket = qs;
                qs.ext(ClientSession).* = session;
            },
            .pending(pending) => {
                PendingConnect.register(session, pending, _.qctx.loop());
            },
            .err => {
                _.unregister(session);
                session.closed = true;
                while (session.pending.items.len > 0) {
                    const stream = session.pending.items[0];
                    session.detach(stream);
                }
                * = bun.http.H3.live_sessions.fetchSub(1, .monotonic);
                session.deref();
                return false;
            },
        }
        return true;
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

    static fn closeIdleSessions(pool_id: u64) {
        if (this_inst := instance) {
            for (s of this_inst.sessions.items) {
                s.closeIfIdle(pool_id);
            }
        }
    }
}
