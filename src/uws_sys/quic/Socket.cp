@c {
    fn us_quic_socket_make_stream(s: *Socket);
    fn us_quic_socket_streams_avail(s: *Socket): c_uint;
    fn us_quic_socket_status(s: *Socket, buf: [*]u8, len: c_uint): c_int;
    fn us_quic_socket_close(s: *Socket);
    fn us_quic_socket_ext(s: *Socket): *!;
}

@opaque pub struct Socket {
    fn status(*_, buf: []u8): i32 {
        return us_quic_socket_status(_, buf.ptr, @intCast(buf.len));
    }
    fn isConnected(*_): bool {
        let empty: [0]u8 = [];
        return _.status(empty[0..0]) == 1;
    }
    pub const makeStream = us_quic_socket_make_stream;
    pub const streamsAvail = us_quic_socket_streams_avail;
    pub const close = us_quic_socket_close;
    fn ext(*_, comptime T: type): *(*T)? {
        return unsafe { @ptrCast(@alignCast(us_quic_socket_ext(_))) };
    }
}
