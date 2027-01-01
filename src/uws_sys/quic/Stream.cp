// Source: bun-v1.5.0 src/uws_sys/quic/Stream.rs | Eco: decouple

import HeaderMod from "./Header.cp";
import SocketMod from "./Socket.cp";

pub const Header = HeaderMod.Header;
pub const Socket = SocketMod.Socket;

pub const H3_REQUEST_CANCELLED: u64 = 0x10C;

@c {
    fn us_quic_stream_socket(s: *Stream): (*Socket)?;
    fn us_quic_stream_shutdown(s: *Stream);
    fn us_quic_stream_flush(s: *Stream);
    fn us_quic_stream_close(s: *Stream);
    fn us_quic_stream_reset(s: *Stream, error_code: u64);
    fn us_quic_stream_reset_code(s: *Stream): u64;
    fn us_quic_stream_reset_received(s: *Stream): c_int;
    fn us_quic_stream_connection_failed(s: *Stream): c_int;
    fn us_quic_stream_refused_by_goaway(s: *Stream): c_int;
    fn us_quic_stream_header_count(s: *Stream): c_uint;
    fn us_quic_stream_header(s: *Stream, i: c_uint): (*const Header)?;
    fn us_quic_stream_headers_too_large(s: *Stream): c_int;
    fn us_quic_stream_ext(s: *Stream): *!;
    fn us_quic_stream_write(s: *Stream, data: [*]const u8!, len: usize): c_int;
    fn us_quic_stream_want_write(s: *Stream, want: c_int);
    fn us_quic_stream_hold_window(s: *Stream, hold: c_int);
    fn us_quic_stream_send_headers(s: *Stream, h: [*]const Header!, n: c_uint, end_stream: c_int): c_int;
}

@opaque pub struct Stream {
    fn write(*_, data: []const u8): i32 {
        return unsafe { us_quic_stream_write(_, data.ptr, data.len) };
    }

    fn holdWindow(*_, hold: bool) {
        us_quic_stream_hold_window(_, @intFromBool(hold));
    }

    fn wantRead(*_, want: bool) {
        _.holdWindow(!want);
    }

    fn requestWrite(*_): i32 {
        us_quic_stream_want_write(_, 1);
        return 0;
    }

    fn wantWrite(*_, want: bool) {
        us_quic_stream_want_write(_, @intFromBool(want));
    }

    fn sendHeaders(*_, headers: auto, end_stream: bool): i32 {
        return unsafe { us_quic_stream_send_headers(_, headers.ptr, @intCast(headers.len), @intFromBool(end_stream)) };
    }

    fn reset(*_) {
        us_quic_stream_reset(_, H3_REQUEST_CANCELLED);
    }

    fn resetWithCode(*_, error_code: u64) {
        us_quic_stream_reset(_, error_code);
    }

    pub const socket = us_quic_stream_socket;
    pub const shutdown = us_quic_stream_shutdown;
    pub const flush = us_quic_stream_flush;
    pub const close = us_quic_stream_close;
    pub const headerCount = us_quic_stream_header_count;
    pub const header = us_quic_stream_header;
    pub const resetCode = us_quic_stream_reset_code;

    fn resetReceived(*_): bool {
        return us_quic_stream_reset_received(_) != 0;
    }

    fn connectionFailed(*_): bool {
        return us_quic_stream_connection_failed(_) != 0;
    }

    fn refusedByGoaway(*_): bool {
        return us_quic_stream_refused_by_goaway(_) != 0;
    }

    fn headersTooLarge(*_): bool {
        return us_quic_stream_headers_too_large(_) != 0;
    }

    fn ext(*_, comptime T: type): *((*T)?) {
        return unsafe { @ptrCast(@alignCast(us_quic_stream_ext(_))) };
    }

    fn extRaw(*_): *(*!?) {
        return unsafe { @ptrCast(@alignCast(us_quic_stream_ext(_))) };
    }
}
