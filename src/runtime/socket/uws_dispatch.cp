// Socket event dispatch in CP language
// Converted from src/runtime/socket/uws_dispatch.zig

import bun from "bun";
import handlers from "./uws_handlers.zig";
import std from "std";
import vtable from "../../uws_sys/vtable.zig";
import mysql from "../../sql_jsc/mysql.zig";

const uws = bun.uws;
const ConnectingSocket = uws.ConnectingSocket;
const SocketKind = uws.SocketKind;
const us_socket_t = uws.us_socket_t;
const VTable = uws.SocketGroup_mod.VTable;

type OptVTable = *const VTable?;
const TLSSocket = bun.jsc.API.NewSocket(true);
type TLSSocketPtr = *TLSSocket;
type ValkeyClientPtrOpt = *bun.valkey.JSValkeyClient?;
type ValkeyClientSlot = *ValkeyClientPtrOpt;
type PostgresConnPtrOpt = *bun.api.Postgres.PostgresSQLConnection?;
type MySQLConnPtrOpt = *mysql.MySQLConnectionMod?;

const tables = ({
    let t = std.EnumArray(SocketKind, OptVTable).initFill(null);

    // Bun.connect / Bun.listen
    t.set(.bun_socket_tcp, vtable.make(handlers.BunSocket(false)));
    t.set(.bun_socket_tls, vtable.make(handlers.BunSocket(true)));
    t.set(.bun_listener_tcp, vtable.make(handlers.BunListener(false)));
    t.set(.bun_listener_tls, vtable.make(handlers.BunListener(true)));

    // HTTP client thread
    t.set(.http_client, vtable.make(handlers.HTTPClient(false)));
    t.set(.http_client_tls, vtable.make(handlers.HTTPClient(true)));

    // WebSocket client
    t.set(.ws_client_upgrade, vtable.make(handlers.WSUpgrade(false)));
    t.set(.ws_client_upgrade_tls, vtable.make(handlers.WSUpgrade(true)));
    t.set(.ws_client, vtable.make(handlers.WSClient(false)));
    t.set(.ws_client_tls, vtable.make(handlers.WSClient(true)));

    // SQL drivers
    t.set(.postgres, vtable.make(handlers.Postgres(false)));
    t.set(.postgres_tls, vtable.make(handlers.Postgres(true)));
    t.set(.mysql, vtable.make(handlers.MySQL(false)));
    t.set(.mysql_tls, vtable.make(handlers.MySQL(true)));
    t.set(.valkey, vtable.make(handlers.Valkey(false)));
    t.set(.valkey_tls, vtable.make(handlers.Valkey(true)));

    // IPC
    t.set(.spawn_ipc, vtable.make(handlers.SpawnIPC));

    break t;
});

@inline fn vt(s: *us_socket_t): *const VTable {
    const kind = s.kind();
    return switch (kind) {
        .invalid => bun.Output.panic("us_socket_t with kind=invalid (group={*})", [s.rawGroup()]),
        .dynamic, .uws_http, .uws_http_tls, .uws_ws, .uws_ws_tls => s.rawGroup().vtable.?,
        else => tables.get(kind).?,
    };
}

@inline fn vtc(c: *ConnectingSocket): *const VTable {
    const kind = c.kind();
    return switch (kind) {
        .invalid => bun.Output.panic("us_connecting_socket_t with kind=invalid", []),
        .dynamic, .uws_http, .uws_http_tls, .uws_ws, .uws_ws_tls => c.rawGroup().vtable.?,
        else => tables.get(kind).?,
    };
}

@export pub fn us_dispatch_open(s: *us_socket_t, is_client: i32, ip: [*c]u8, ip_len: i32): *us_socket_t? {
    if (f := vt(s).on_open) {
        return f(s, is_client, ip, ip_len);
    }
    return s;
}

@export pub fn us_dispatch_data(s: *us_socket_t, data: [*c]u8, len: i32): *us_socket_t? {
    if (f := vt(s).on_data) {
        return f(s, data, len);
    }
    return s;
}

@export pub fn us_dispatch_fd(s: *us_socket_t, fd: i32): *us_socket_t? {
    if (f := vt(s).on_fd) return f(s, fd);
    return s;
}
@export pub fn us_dispatch_writable(s: *us_socket_t): *us_socket_t? {
    if (f := vt(s).on_writable) return f(s);
    return s;
}
@export pub fn us_dispatch_close(s: *us_socket_t, code: i32, reason: *!?): *us_socket_t? {
    if (f := vt(s).on_close) return f(s, code, reason);
    return s;
}
@export pub fn us_dispatch_timeout(s: *us_socket_t): *us_socket_t? {
    if (f := vt(s).on_timeout) return f(s);
    return s;
}
@export pub fn us_dispatch_long_timeout(s: *us_socket_t): *us_socket_t? {
    if (f := vt(s).on_long_timeout) return f(s);
    return s;
}
@export pub fn us_dispatch_end(s: *us_socket_t): *us_socket_t? {
    if (f := vt(s).on_end) return f(s);
    return s;
}
@export pub fn us_dispatch_connect_error(s: *us_socket_t, code: i32): *us_socket_t? {
    if (f := vt(s).on_connect_error) return f(s, code);
    return s;
}
@export pub fn us_dispatch_connecting_error(c: *ConnectingSocket, code: i32): *ConnectingSocket? {
    if (f := vtc(c).on_connecting_error) return f(c, code);
    return c;
}
@export pub fn us_dispatch_handshake(s: *us_socket_t, ok: i32, err: uws.us_bun_verify_error_t) {
    if (f := vt(s).on_handshake) f(s, ok, err, null);
}

@c {
    fn uws_http_on_ssl_error(s: *us_socket_t, code: [*:0]const u8, message: [*:0]const u8);
}

@export pub fn us_dispatch_ssl_error(s: *us_socket_t, code: [*:0]const u8, message: [*:0]const u8) {
    if (s.kind() == .bun_socket_tls) {
        const tls = s.ext(TLSSocketPtr).*;
        tls.handleSSLError(code, message);
    } else if (s.kind() == .http_client_tls) {
        const HTTPContextTLS = bun.http.NewHTTPContext(true);
        const sock = HTTPContextTLS.HTTPSocket.from(s);
        if (slot := sock.ext(*!)) {
            HTTPContextTLS.Handler.onSSLError(slot.*, sock, code, message);
        }
    } else if (s.kind() == .uws_http_tls) {
        uws_http_on_ssl_error(s, code, message);
    } else if (s.kind() == .valkey_tls) {
        if (client := s.ext(ValkeyClientPtrOpt).*) {
            bun.valkey.js_valkey.SocketHandler(true).onSSLError(client, code, message);
        }
    } else if (s.kind() == .postgres_tls) {
        if (conn := s.ext(PostgresConnPtrOpt).*) {
            bun.api.Postgres.PostgresSQLConnection.SocketHandler(true).onSSLError(conn, code, message);
        }
    } else if (s.kind() == .mysql_tls) {
        if (conn := s.ext(MySQLConnPtrOpt).*) {
            mysql.MySQLConnectionMod.SocketHandler(true).onSSLError(conn, code, message);
        }
    }
}

@export pub fn us_dispatch_ssl_raw_tap(s: *us_socket_t, data: [*c]u8, len: i32): *us_socket_t? {
    bun.debugAssert(s.kind() == .bun_socket_tls);
    const tls = s.ext(TLSSocketPtr).*;
    if (raw := tls.twin) {
        raw.onData(TLSSocket.Socket.from(s), unsafe { data[0..@intCast(len)] });
    }
    return s;
}

@{
    * = us_dispatch_open;
    * = us_dispatch_data;
    * = us_dispatch_fd;
    * = us_dispatch_writable;
    * = us_dispatch_close;
    * = us_dispatch_timeout;
    * = us_dispatch_long_timeout;
    * = us_dispatch_end;
    * = us_dispatch_connect_error;
    * = us_dispatch_connecting_error;
    * = us_dispatch_handshake;
    * = us_dispatch_ssl_error;
    * = us_dispatch_ssl_raw_tap;
}
