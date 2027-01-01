// Source: bun-v1.5.0 src/uws_sys/quic/Socket.rs | Eco: decouple

@c {
    fn us_quic_socket_make_stream(s: *Socket);
    fn us_quic_socket_streams_avail(s: *Socket): c_uint;
    fn us_quic_socket_status(s: *Socket, buf: [*]u8!, len: c_uint): c_int;
    fn us_quic_socket_peer_refused(s: *Socket): c_int;
    fn us_quic_socket_close(s: *Socket);
    fn us_quic_socket_ext(s: *Socket): *!;
}

pub const LSCONN_ST_CONNECTED: i32 = 1;

@opaque pub struct Socket {
    fn status(*_, buf: []u8): i32 {
        return unsafe { us_quic_socket_status(_, buf.ptr, @intCast(buf.len)) };
    }

    fn isConnected(*_): bool {
        let empty: [0]u8 = undefined;
        return _.status(empty[0..0]) == LSCONN_ST_CONNECTED;
    }

    fn peerRefused(*_): bool {
        return unsafe { us_quic_socket_peer_refused(_) != 0 };
    }

    pub const makeStream = us_quic_socket_make_stream;
    pub const streamsAvail = us_quic_socket_streams_avail;
    pub const close = us_quic_socket_close;

    fn ext(*_, comptime T: type): *((*T)?) {
        return unsafe { @ptrCast(@alignCast(us_quic_socket_ext(_))) };
    }

    fn extRaw(*_): *(*!?) {
        return unsafe { @ptrCast(@alignCast(us_quic_socket_ext(_))) };
    }
}
