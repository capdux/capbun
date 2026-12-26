// Source: bun-v1.5.0 src/uws_sys/quic/Context.rs | Eco: decouple

import bun from "bun";
import { Loop } from "../Loop.cp";
import { PendingConnect, OwnedPendingConnect } from "./PendingConnect.cp";
import { Socket } from "./Socket.cp";
import { Stream } from "./Stream.cp";

type OptSocket = (*Socket)?;
type OptPending = (*PendingConnect)?;

@c {
    fn us_create_quic_client_context(loop: *Loop, ext_size: u32, conn_ext: u32, stream_ext: u32): (*Context)?;
    fn us_quic_socket_context_loop(ctx: *Context): *Loop;
    fn us_quic_socket_context_connect(
        ctx: *Context,
        host: cstr,
        port: i32,
        sni: cstr,
        reject_unauthorized: i32,
        out_qs: *OptSocket,
        out_pending: *OptPending,
        user: *!?,
    ): i32;
    fn us_quic_prepare_client_ssl_ctx(ssl_ctx: *bun.uws.SslCtx);
    fn us_quic_socket_context_on_hsk_done(ctx: *Context, cb: @c fn(*Socket, i32));
    fn us_quic_socket_context_on_goaway(ctx: *Context, cb: @c fn(*Socket));
    fn us_quic_socket_context_on_close(ctx: *Context, cb: @c fn(*Socket));
    fn us_quic_socket_context_on_stream_open(ctx: *Context, cb: @c fn(*Stream, i32));
    fn us_quic_socket_context_on_stream_headers(ctx: *Context, cb: @c fn(*Stream));
    fn us_quic_socket_context_on_stream_data(ctx: *Context, cb: @c fn(*Stream, [*]const u8!, u32, i32));
    fn us_quic_socket_context_on_stream_writable(ctx: *Context, cb: @c fn(*Stream));
    fn us_quic_socket_context_on_stream_close(ctx: *Context, cb: @c fn(*Stream));
}

pub union(enum) QuicConnectResult { socket: *Socket, pending: *PendingConnect, @"err": void }

pub union(enum) QuicOwnedConnectResult { socket: *Socket, pending: OwnedPendingConnect, @"err": void }

/// Prepares an SSL_CTX for `Context.connect`: TLS 1.3 only + per-connection verify step.
pub fn prepareClientSslCtx(ssl_ctx: *bun.uws.SslCtx) {
    us_quic_prepare_client_ssl_ctx(ssl_ctx);
}

export @opaque class Context {
    pub const ConnectResult = QuicConnectResult;
    pub const OwnedConnectResult = QuicOwnedConnectResult;

    pub static fn createClient(event_loop: *Loop, ext_size: u32, conn_ext: u32, stream_ext: u32): (*Context)? {
        return us_create_quic_client_context(event_loop, ext_size, conn_ext, stream_ext);
    }

    pub static fn createClientDefault(event_loop: *Loop): (*Context)? {
        const ext_size: u32 = @sizeOf(*!) as u32;
        return us_create_quic_client_context(event_loop, 0, ext_size, ext_size);
    }

    pub fn loop(*_): *Loop { return us_quic_socket_context_loop(_); }
    pub fn onHskDone(*_, cb: @c fn(*Socket, i32)) { us_quic_socket_context_on_hsk_done(_, cb); }
    pub fn onGoaway(*_, cb: @c fn(*Socket)) { us_quic_socket_context_on_goaway(_, cb); }
    pub fn onClose(*_, cb: @c fn(*Socket)) { us_quic_socket_context_on_close(_, cb); }
    pub fn onStreamOpen(*_, cb: @c fn(*Stream, i32)) { us_quic_socket_context_on_stream_open(_, cb); }
    pub fn onStreamHeaders(*_, cb: @c fn(*Stream)) { us_quic_socket_context_on_stream_headers(_, cb); }
    pub fn onStreamData(*_, cb: @c fn(*Stream, [*]const u8!, u32, i32)) { us_quic_socket_context_on_stream_data(_, cb); }
    pub fn onStreamWritable(*_, cb: @c fn(*Stream)) { us_quic_socket_context_on_stream_writable(_, cb); }
    pub fn onStreamClose(*_, cb: @c fn(*Stream)) { us_quic_socket_context_on_stream_close(_, cb); }

    pub fn connectWithSslCtx(
        *_,
        host: cstr,
        port: u16,
        sni: cstr,
        reject_unauthorized: bool,
        ssl_ctx: (*bun.uws.SslCtx)?,
    ): QuicConnectResult {
        let qs: OptSocket = null;
        let pc: OptPending = null;
        let reject_int: i32 = if (reject_unauthorized) 1 else 0;
        let res = unsafe { us_quic_socket_context_connect(_, host, port as i32, sni, reject_int, &qs, &pc, ssl_ctx) };
        if (p := pc) {
            return QuicConnectResult{ pending: p };
        }
        if (res == 1) {
            if (s := qs) {
                return QuicConnectResult{ socket: s };
            }
        }
        return .@"err";
    }

    pub fn connectOwned(
        *_,
        host: cstr,
        port: u16,
        sni: cstr,
        reject_unauthorized: bool,
        ssl_ctx: (*bun.uws.SslCtx)?,
    ): QuicOwnedConnectResult {
        let qs: OptSocket = null;
        let pc: OptPending = null;
        let reject_int: i32 = if (reject_unauthorized) 1 else 0;
        let res = unsafe { us_quic_socket_context_connect(_, host, port as i32, sni, reject_int, &qs, &pc, ssl_ctx) };
        if (p := pc) {
            return QuicOwnedConnectResult{ pending: OwnedPendingConnect.fromRaw(p) };
        }
        if (res == 1) {
            if (s := qs) {
                return QuicOwnedConnectResult{ socket: s };
            }
        }
        return .@"err";
    }

    /// Legacy-compatible connect entrypoint accepting an opaque pointer as ssl_ctx.
    pub fn connect(*_, host: cstr, port: u16, sni: cstr, reject_unauthorized: bool, user: *!): QuicConnectResult {
        let ssl_ctx: (*bun.uws.SslCtx)? = unsafe { @ptrCast(@alignCast(user)) };
        return _.connectWithSslCtx(host, port, sni, reject_unauthorized, ssl_ctx);
    }
}
