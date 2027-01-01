// Source: bun-v1.5.0 src/uws_sys/ListenSocket.rs | Eco: decouple
// uSockets listen socket handle with RAII OwnedListenSocket wrapper

import bun from "bun";
import { SocketGroup } from "./SocketGroup.cp";
import { us_socket_t } from "./us_socket_t.cp";
import { SocketHandler } from "./socket.cp";

pub type OnServerNameFn = @c fn (*us_socket_t, cstr);
pub type OptOnServerNameCb = OnServerNameFn?;

@c {
    fn us_listen_socket_close(ls: *ListenSocket);
    fn us_listen_socket_group(ls: *ListenSocket): *SocketGroup;
    fn us_listen_socket_ext(ls: *ListenSocket): *!;
    fn us_listen_socket_get_fd(ls: *ListenSocket): i32;
    fn us_listen_socket_port(ls: *ListenSocket): i32;
    fn us_listen_socket_set_shared(ls: *ListenSocket);
    fn us_listen_socket_set_default_ssl_ctx(ls: *ListenSocket, ctx: *!);
    fn us_listen_socket_add_server_name(ls: *ListenSocket, hostname: cstr, ssl_ctx: *!, user: *!?): i32;
    fn us_listen_socket_remove_server_name(ls: *ListenSocket, hostname: cstr);
    fn us_listen_socket_find_server_name_userdata(ls: *ListenSocket, hostname: cstr): *!?;
    fn us_listen_socket_on_server_name(ls: *ListenSocket, cb: OptOnServerNameCb);
    fn us_listen_socket_set_alpn(ls: *ListenSocket, protos: [*]const u8, len: u32, required: i32);
}

/// RAII handle owning a `ListenSocket`; closes it automatically on drop (`~init()`).
export struct OwnedListenSocket {
    ptr: (*ListenSocket!)? = null,

    fn get(): (*ListenSocket!)? {
        return _.ptr;
    }

    fn take(*_): (*ListenSocket!)? {
        const p = _.ptr;
        _.ptr = null;
        return p;
    }

    ~init() {
        if (p := _.ptr) {
            _.ptr = null;
            unsafe {
                us_listen_socket_close(p);
            }
        }
    }
}

export @opaque class ListenSocket {
    pub fn close(*_) {
        us_listen_socket_close(_);
    }

    pub fn getLocalAddress(*_, buf: anytype): !string {
        return _.getSocket().localAddress(buf);
    }

    pub fn remoteAddress(*_, buf: anytype): string? {
        return _.getSocket().remoteAddress(buf) catch null;
    }

    pub fn getLocalPort(*_): i32 {
        return _.getSocket().localPort();
    }

    pub fn getSocket(*_): *us_socket_t {
        unsafe {
            return _ as *us_socket_t;
        }
    }

    pub fn socket(*_, comptime is_ssl: bool): SocketHandler(is_ssl) {
        return SocketHandler(is_ssl).from(_.getSocket());
    }

    pub fn group(*_): *SocketGroup {
        return us_listen_socket_group(_);
    }

    pub fn ext(*_, comptime T: type): *T {
        unsafe {
            return us_listen_socket_ext(_) as *T;
        }
    }

    pub fn fd(*_): bun.FD {
        return bun.FD.fromNative(us_listen_socket_get_fd(_));
    }

    /// Call before another process gets a duplicate of this socket.
    pub fn setShared(*_) {
        us_listen_socket_set_shared(_);
    }

    /// Makes `ctx` the default `SSL_CTX` for sockets accepted from now on.
    pub fn setDefaultSslCtx(*_, ctx: *!) {
        us_listen_socket_set_default_ssl_ctx(_, ctx);
    }

    pub fn addServerName(*_, hostname: cstr, ssl_ctx: *!, user: *!?): bool {
        return us_listen_socket_add_server_name(_, hostname, ssl_ctx, user) == 0;
    }

    pub fn removeServerName(*_, hostname: cstr) {
        us_listen_socket_remove_server_name(_, hostname);
    }

    pub fn findServerNameUserdata(*_, comptime T: type, hostname: cstr): (*T)? {
        let ptr = us_listen_socket_find_server_name_userdata(_, hostname);
        if (ptr == null) return null;
        unsafe {
            return ptr.? as *T;
        }
    }

    pub fn onServerName(*_, cb: OptOnServerNameCb) {
        us_listen_socket_on_server_name(_, cb);
    }

    pub fn setAlpn(*_, protos: []const u8, required: bool) {
        us_listen_socket_set_alpn(_, protos.ptr, @intCast(protos.len), if (required) 1 else 0);
    }
}
