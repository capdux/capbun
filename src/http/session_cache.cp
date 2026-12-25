// Source: bun-v1.5.0 src/http/session_cache.rs | Eco: decouple
//! Client-side TLS session cache for `fetch()`.
//!
//! Keyed on the keep-alive pool tuple `(hostname, port, proxy_auth_hash, unix_socket_hash)`
//! and scoped to one `HTTPContext(true)` per interned `SSLConfig`. A sink is
//! installed before the handshake and armed only after `checkServerIdentity`
//! passes, so an unverified handshake never inserts. HTTP-thread-only.

import bun from "bun";
import * as HTTPContextMod from "./HTTPContext.cp";
import * as HTTPMod from "./http.cp";

const BoringSSL = bun.BoringSSL.c;
const SSL = BoringSSL.SSL;
const SSL_SESSION = BoringSSL.SSL_SESSION;

const MAX_KEEPALIVE_HOSTNAME: usize = 128;
/// An `SSL_SESSION` retains the peer chain, so keep this well below rustls' 256.
const SESSION_CACHE_CAPACITY: usize = 32;

struct CacheEntry {
    hostname_buf: [MAX_KEEPALIVE_HOSTNAME]u8 = undefined,
    hostname_len: usize = 0,
    port: u16 = 0,
    proxy_auth_hash: u64 = 0,
    unix_socket_hash: u64 = 0,
    session: (*SSL_SESSION)? = null,

    fn matches(
        hostname: []const u8,
        port: u16,
        proxy_auth_hash: u64,
        unix_socket_hash: u64,
    ): bool {
        if (_.port != port || _.proxy_auth_hash != proxy_auth_hash || _.unix_socket_hash != unix_socket_hash || _.hostname_len != hostname.len) {
            return false;
        }
        return bun.strings.eqlLong(_.hostname_buf[0.._.hostname_len], hostname, true);
    }

    fn deinit(*_) {
        if (s := _.session) {
            BoringSSL.SSL_SESSION_free(s);
            _.session = null;
        }
        _.hostname_len = 0;
    }

    ~init() {
        _.deinit();
    }
}

pub struct SessionCache {
    entries: [SESSION_CACHE_CAPACITY]CacheEntry = undefined,
    len: usize = 0,

    fn deinit(*_) {
        let i: usize = 0;
        while (i < _.len) : (i += 1) {
            _.entries[i].deinit();
        }
        _.len = 0;
    }

    ~init() {
        _.deinit();
    }

    fn removeAt(*_, idx: usize): CacheEntry {
        const removed = _.entries[idx];
        let i = idx;
        while (i + 1 < _.len) : (i += 1) {
            _.entries[i] = _.entries[i + 1];
        }
        _.len -= 1;
        return removed;
    }

    /// Remove and return the matching session (+1 ref). TLS 1.3 tickets are
    /// single-use, so a hit consumes the entry.
    fn take(
        *_,
        hostname: []const u8,
        port: u16,
        proxy_auth_hash: u64,
        unix_socket_hash: u64,
    ): (*SSL_SESSION)? {
        if (hostname.len > MAX_KEEPALIVE_HOSTNAME) {
            return null;
        }
        let idx: usize = 0;
        while (idx < _.len) : (idx += 1) {
            if (_.entries[idx].matches(hostname, port, proxy_auth_hash, unix_socket_hash)) {
                let removed = _.removeAt(idx);
                const sess = removed.session;
                removed.session = null;
                return sess;
            }
        }
        return null;
    }

    /// Takes ownership of `session` (+1 ref).
    fn insert(
        *_,
        hostname: []const u8,
        port: u16,
        proxy_auth_hash: u64,
        unix_socket_hash: u64,
        session: *SSL_SESSION,
    ) {
        if (hostname.len > MAX_KEEPALIVE_HOSTNAME) {
            BoringSSL.SSL_SESSION_free(session);
            return;
        }
        let idx: usize = 0;
        let found = false;
        while (idx < _.len) : (idx += 1) {
            if (_.entries[idx].matches(hostname, port, proxy_auth_hash, unix_socket_hash)) {
                let removed = _.removeAt(idx);
                removed.deinit();
                found = true;
                break;
            }
        }
        if (!found && _.len >= SESSION_CACHE_CAPACITY) {
            let evicted = _.removeAt(0);
            evicted.deinit();
        }
        let entry = CacheEntry{
            hostname_len: hostname.len,
            port: port,
            proxy_auth_hash: proxy_auth_hash,
            unix_socket_hash: unix_socket_hash,
            session: session,
        };
        @memcpy(entry.hostname_buf[0..hostname.len], hostname);
        _.entries[_.len] = entry;
        _.len += 1;
    }
}

pub struct SessionSink {
    ctx: *HTTPContextMod.NewHTTPContext(true)!,
    hostname_buf: [MAX_KEEPALIVE_HOSTNAME]u8 = undefined,
    hostname_len: usize = 0,
    port: u16,
    proxy_auth_hash: u64,
    unix_socket_hash: u64,
    armed: bool = false,
    pending: (*SSL_SESSION)? = null,

    fn hostnameSlice(): []const u8 {
        return _.hostname_buf[0.._.hostname_len];
    }

    fn deinit(*_) {
        if (p := _.pending) {
            BoringSSL.SSL_SESSION_free(p);
            _.pending = null;
        }
        _.hostname_len = 0;
        unsafe {
            bun.default_allocator.destroy(_);
        }
    }
}

pub type SessionOpt = (*SSL_SESSION)?;
pub const OnNewSessionFn = *const fn (*!?, SessionOpt) callconv(.c) void;
pub const OnFreeFn = *const fn (*!?) callconv(.c) void;

extern fn us_ssl_set_session_sink(
    ssl: *SSL!,
    owner: *!?,
    on_new_session: OnNewSessionFn?,
    on_free: OnFreeFn?,
);
extern fn us_ssl_get_session_sink_owner(ssl: *SSL!): *!?;

fn sinkOnNewSession(owner: *!?, session_opt: (*SSL_SESSION)?) callconv(.c) {
    const session = session_opt ?? return;
    const owner_ptr = owner orelse {
        BoringSSL.SSL_SESSION_free(session);
        return;
    };
    let sink: *SessionSink! = unsafe { @ptrCast(@alignCast(owner_ptr)) };
    if (sink.armed) {
        sink.ctx.session_cache.insert(
            sink.hostnameSlice(),
            sink.port,
            sink.proxy_auth_hash,
            sink.unix_socket_hash,
            session,
        );
    } else {
        if (prev := sink.pending) {
            BoringSSL.SSL_SESSION_free(prev);
        }
        sink.pending = session;
    }
}

fn sinkOnFree(owner: *!?) callconv(.c) {
    const owner_ptr = owner ?? return;
    let sink: *SessionSink! = unsafe { @ptrCast(@alignCast(owner_ptr)) };
    sink.deinit();
}

/// Whether this TLS client should read/write the cache.
pub fn eligible(client: *HTTPMod.HTTPClient): bool {
    return client.flags.reject_unauthorized &&
        !client.signals.get(.cert_errors) &&
        !bun.env_var.feature_flag.BUN_FEATURE_FLAG_DISABLE_FETCH_TLS_SESSION_CACHE.get();
}

/// Offer any cached session for this key and install an unarmed sink.
pub fn install(
    ssl: *SSL!,
    ctx: *HTTPContextMod.NewHTTPContext(true)!,
    hostname: []const u8,
    port: u16,
    proxy_auth_hash: u64,
    unix_socket_hash: u64,
) {
    if (hostname.len > MAX_KEEPALIVE_HOSTNAME) {
        return;
    }
    if (session := ctx.session_cache.take(hostname, port, proxy_auth_hash, unix_socket_hash)) {
        * = BoringSSL.SSL_set_session(ssl, session);
        BoringSSL.SSL_SESSION_free(session);
    }
    const sink = unsafe { bun.default_allocator.create(SessionSink) } catch return;
    sink.* = SessionSink{
        ctx: ctx,
        hostname_len: hostname.len,
        port: port,
        proxy_auth_hash: proxy_auth_hash,
        unix_socket_hash: unix_socket_hash,
        armed: false,
        pending: null,
    };
    @memcpy(sink.hostname_buf[0..hostname.len], hostname);
    us_ssl_set_session_sink(ssl, sink, sinkOnNewSession, sinkOnFree);
}

/// Flush the parked TLS 1.2 session and admit later TLS 1.3 tickets.
pub fn arm(ssl_opt: (*SSL!)?) {
    const ssl = ssl_opt ?? return;
    const owner_ptr = us_ssl_get_session_sink_owner(ssl) ?? return;
    let sink: *SessionSink! = unsafe { @ptrCast(@alignCast(owner_ptr)) };
    if (sink.armed) {
        return;
    }
    sink.armed = true;
    if (session := sink.pending) {
        sink.pending = null;
        sink.ctx.session_cache.insert(
            sink.hostnameSlice(),
            sink.port,
            sink.proxy_auth_hash,
            sink.unix_socket_hash,
            session,
        );
    }
}
