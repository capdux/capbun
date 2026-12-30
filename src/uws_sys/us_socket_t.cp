// Source: bun-v1.5.0 src/uws_sys/us_socket_t.rs | Eco: decouple

import bun from "bun";
import { SocketGroup } from "./SocketGroup.cp";
import { SocketKind } from "./SocketKind.cp";
import { SocketBuffer } from "./udp.cp";

const MAX_I32: usize = 2147483647;

pub const LIBUS_QUEUED_INPUT_NONE: i32 = 0;
pub const LIBUS_QUEUED_INPUT_DATA: i32 = 1;
pub const LIBUS_QUEUED_INPUT_EOF: i32 = 2;
pub const LIBUS_QUEUED_INPUT_ERROR: i32 = 3;

pub enum SocketCloseCode: i32 {
    normal = 0,
    failure = 1,
    fast_shutdown = 2,
}

pub enum QueuedInput: i32 {
    None = 0,
    Data = 1,
    Eof = 2,
    Error = 3,
}

pub struct WriteCheckResult {
    written: i32,
    fatal: i32,
}

/// Layout-compatible with `struct us_iovec_t` in libusockets.h (== POSIX iovec).
@c pub struct UsIoVec {
    base: [*]const u8!,
    len: usize,

    static fn init(bytes: []const u8): UsIoVec {
        return UsIoVec{ base: bytes.ptr, len: bytes.len };
    }

    fn asSlice(): []const u8 {
        return unsafe { _.base[0.._.len] };
    }
}

@c {
    fn us_socket_get_native_handle(s: *us_socket_t): *!?;
    fn us_socket_local_port(s: *us_socket_t): i32;
    fn us_socket_remote_port(s: *us_socket_t): i32;
    fn us_socket_remote_address(s: *us_socket_t, buf: [*]u8!, length: *i32);
    fn us_socket_local_address(s: *us_socket_t, buf: [*]u8!, length: *i32);
    fn us_get_remote_address_info(buf: *[16]u8, s: *us_socket_t, port: *i32): u32;
    fn us_get_local_address_info(buf: *[16]u8, s: *us_socket_t, port: *i32): u32;
    fn us_socket_timeout(s: *us_socket_t, seconds: u32);
    fn us_socket_long_timeout(s: *us_socket_t, minutes: u32);
    fn us_socket_nodelay(s: *us_socket_t, enable: i32);
    fn us_socket_keepalive(s: *us_socket_t, enable: i32, delay: u32): i32;
    fn us_socket_set_tos(s: *us_socket_t, tos: i32): i32;
    fn us_socket_get_tos(s: *us_socket_t): i32;
    fn us_socket_ext(s: *us_socket_t): *!;
    fn us_socket_group(s: *us_socket_t): *SocketGroup;
    fn us_socket_kind(s: *us_socket_t): u8;
    fn us_socket_set_kind(s: *us_socket_t, kind: u8);
    fn us_socket_set_ssl_raw_tap(s: *us_socket_t, enabled: i32);
    fn us_socket_detach(s: *us_socket_t): *us_socket_t;
    fn us_socket_set_ssl_defer_handshake_write(s: *us_socket_t, enabled: i32);
    fn us_socket_is_tls(s: *us_socket_t): i32;
    fn us_socket_write(s: *us_socket_t, data: [*]const u8!, length: i32): i32;
    fn us_socket_write_check_error(s: *us_socket_t, data: [*]const u8!, length: i32, fatal_write_error: *i32): i32;
    fn us_socket_ipc_write_fd(s: *us_socket_t, data: [*]const u8!, length: i32, fd: i32): i32;
    fn us_socket_write2(s: *us_socket_t, header: ([*]const u8)?, len: usize, payload: ([*]const u8)?, payload_len: usize): i32;
    fn us_socket_raw_writev(s: *us_socket_t, iov: [*]const UsIoVec!, count: i32): i32;
    fn us_socket_raw_write(s: *us_socket_t, data: [*]const u8!, length: i32): i32;
    fn us_socket_flush(s: *us_socket_t);
    fn us_socket_request_writable(s: *us_socket_t);
    fn us_socket_buffer_size(s: *us_socket_t, is_recv: i32, size: i32, out: *i32): i32;
    fn us_socket_open(s: *us_socket_t, is_client: i32, ip: ([*]const u8)?, ip_length: i32): (*us_socket_t)?;
    fn us_socket_pause(s: *us_socket_t);
    fn us_socket_resume(s: *us_socket_t);
    fn us_socket_read_now(s: *us_socket_t);
    fn us_socket_set_no_defer_eof_on_pause(s: *us_socket_t, no_defer: i32);
    fn us_internal_ssl_sni_resolve(s: *us_socket_t, ssl_ctx: *!?, failed: i32);
    fn us_internal_ssl_mark_sni_selected(s: *us_socket_t);
    fn us_socket_sni_resolve(s: *us_socket_t, ssl_ctx: *!?, failed: i32);
    fn us_socket_close(s: *us_socket_t, code: SocketCloseCode, reason: *!?): (*us_socket_t)?;
    fn us_socket_close_now(s: *us_socket_t): (*us_socket_t)?;
    fn us_socket_close_fin_then_reset(s: *us_socket_t): (*us_socket_t)?;
    fn us_socket_close_lingering(s: *us_socket_t): (*us_socket_t)?;
    fn us_socket_shutdown(s: *us_socket_t);
    fn us_socket_is_closed(s: *us_socket_t): i32;
    fn us_socket_shutdown_read(s: *us_socket_t);
    fn us_socket_is_shut_down(s: *us_socket_t): i32;
    fn us_socket_sendfile_needs_more(socket: *us_socket_t);
    fn us_socket_get_fd(s: *us_socket_t): i32;
    fn us_socket_verify_error(s: *us_socket_t): bun.uws.us_bun_verify_error_t;
    fn us_socket_get_error(s: *us_socket_t): i32;
    fn us_socket_is_established(s: *us_socket_t): i32;
    fn us_internal_socket_reject_send(s: *us_socket_t, err_code: i32);
    fn us_socket_rejected_send_error(s: *us_socket_t): i32;
    fn us_socket_queued_input(s: *us_socket_t): i32;
    fn us_socket_close_would_drop_output(s: *us_socket_t): i32;
    fn us_socket_ssl_spill_pending(s: *us_socket_t): u32;
    fn us_socket_adopt(s: *us_socket_t, group: *SocketGroup, kind: u8, old_ext_size: i32, ext_size: i32): (*us_socket_t)?;
    fn us_socket_adopt_tls(s: *us_socket_t, group: *SocketGroup, kind: u8, ssl_ctx: *bun.uws.SslCtx, sni: cstr?, old_ext_size: i32, ext_size: i32): (*us_socket_t)?;
    fn us_socket_adopt_tls_role(s: *us_socket_t, group: *SocketGroup, kind: u8, ssl_ctx: *bun.uws.SslCtx, sni: cstr?, is_client: i32, old_ext_size: i32, ext_size: i32): (*us_socket_t)?;
    fn us_socket_start_tls_handshake(s: *us_socket_t);
    fn us_socket_release_held_flight(s: *us_socket_t);
    fn us_socket_set_first_flight_before_fin(s: *us_socket_t);
    fn us_socket_set_owner_holds_tail(s: *us_socket_t);
    fn us_socket_feed_tls_initial_data(s: *us_socket_t, data: [*]const u8!, length: i32);
    fn us_socket_tls_feed(s: *us_socket_t, data: [*]const u8!, length: i32): (*us_socket_t)?;
}

export @opaque class us_socket_t {
    pub const CloseCode = SocketCloseCode;

    pub fn open(*_, is_client: bool, ip_addr: string?) {
        let client_int: i32 = if (is_client) 1 else 0;
        if (ip := ip_addr) {
            us_socket_open(_, client_int, ip.ptr, ip.len as i32);
        } else {
            us_socket_open(_, client_int, null, 0);
        }
    }

    pub fn close(*_, code: SocketCloseCode) {
        * = us_socket_close(_, code, null);
    }

    pub fn closeWithReason(*_, code: SocketCloseCode, reason: *!?) {
        * = us_socket_close(_, code, reason);
    }

    pub fn closeNow(*_) {
        * = us_socket_close_now(_);
    }

    pub fn closeFinThenReset(*_) {
        * = us_socket_close_fin_then_reset(_);
    }

    pub fn closeLingering(*_) {
        * = us_socket_close_lingering(_);
    }

    pub fn readNow(*_) {
        if (!bun.Environment.isWindows) {
            us_socket_read_now(_);
        }
    }

    pub fn localAddress(*_, buf: *u8[]): !string {
        let length: i32 = buf.len as i32;
        unsafe {
            us_socket_local_address(_, buf.ptr, &length);
        }
        if (length < 0) {
            let errno = bun.sys.getErrno(length);
            return bun.errnoToZigErr(errno);
        }
        return buf[0..(length as usize)];
    }

    pub fn remoteAddress(*_, buf: *u8[]): !string {
        let length: i32 = buf.len as i32;
        unsafe {
            us_socket_remote_address(_, buf.ptr, &length);
        }
        if (length < 0) {
            let errno = bun.sys.getErrno(length);
            return bun.errnoToZigErr(errno);
        }
        return buf[0..(length as usize)];
    }

    pub fn localAddressInfo(*_, buf: *[16]u8, port_out: *i32): u32 {
        return us_get_local_address_info(buf, _, port_out);
    }

    pub fn remoteAddressInfo(*_, buf: *[16]u8, port_out: *i32): u32 {
        return us_get_remote_address_info(buf, _, port_out);
    }

    pub fn ssl(*_): (*bun.BoringSSL.c.SSL)? {
        if (!_.isTLS()) return null;
        unsafe {
            return @ptrCast(us_socket_get_native_handle(_));
        }
    }

    pub fn getNativeHandle(*_): *!? {
        return us_socket_get_native_handle(_);
    }

    pub fn ext(*_, comptime T: type): *T {
        unsafe {
            return us_socket_ext(_) as *T;
        }
    }

    pub fn group(*_): *SocketGroup {
        return us_socket_group(_);
    }

    pub fn rawGroup(*_): *SocketGroup {
        return _.group();
    }

    pub fn kind(*_): SocketKind {
        return @enumFromInt(us_socket_kind(_));
    }

    pub fn setKind(*_, k: SocketKind) {
        us_socket_set_kind(_, @intFromEnum(k));
    }

    pub fn adopt(*_, g: *SocketGroup, k: SocketKind, old_ext: i32, new_ext: i32): (*us_socket_t)? {
        return us_socket_adopt(_, g, @intFromEnum(k), old_ext, new_ext);
    }

    pub fn adoptTLS(
        *_,
        g: *SocketGroup,
        k: SocketKind,
        ssl_ctx: *bun.uws.SslCtx,
        sni: cstr?,
        old_ext: i32,
        new_ext: i32,
    ): (*us_socket_t)? {
        return us_socket_adopt_tls(_, g, @intFromEnum(k), ssl_ctx, sni, old_ext, new_ext);
    }

    pub fn adoptTLSRole(
        *_,
        g: *SocketGroup,
        k: SocketKind,
        ssl_ctx: *bun.uws.SslCtx,
        sni: cstr?,
        is_client: bool,
        old_ext: i32,
        new_ext: i32,
    ): (*us_socket_t)? {
        return us_socket_adopt_tls_role(_, g, @intFromEnum(k), ssl_ctx, sni, if (is_client) 1 else 0, old_ext, new_ext);
    }

    pub fn feedTLSInitialData(*_, data: []const u8) {
        if (data.len > 0) {
            us_socket_feed_tls_initial_data(_, data.ptr, @as(i32, @intCast(data.len)));
        }
    }

    pub fn tlsFeed(*_, data: []const u8) {
        let offset: usize = 0;
        while (offset < data.len) {
            if (_.isClosed()) return;
            let rem = data.len - offset;
            let chunk_len: usize = if (rem > MAX_I32) MAX_I32 else rem;
            let chunk = data[offset..(offset + chunk_len)];
            * = unsafe { us_socket_tls_feed(_, chunk.ptr, @as(i32, @intCast(chunk.len))) };
            offset += chunk_len;
        }
    }

    pub fn write(*_, data: string): i32 {
        let clamped: usize = if (data.len > MAX_I32) MAX_I32 else data.len;
        return unsafe { us_socket_write(_, data.ptr, @as(i32, @intCast(clamped))) };
    }

    pub fn writeCheckError(*_, data: string): WriteCheckResult {
        let fatal: i32 = 0;
        let clamped: usize = if (data.len > MAX_I32) MAX_I32 else data.len;
        let written = unsafe { us_socket_write_check_error(_, data.ptr, @as(i32, @intCast(clamped)), &fatal) };
        return WriteCheckResult{ written: written, fatal: fatal };
    }

    pub fn writeFd(*_, data: string, file_descriptor: bun.FD): i32 {
        let clamped: usize = if (data.len > MAX_I32) MAX_I32 else data.len;
        return unsafe { us_socket_ipc_write_fd(_, data.ptr, @as(i32, @intCast(clamped)), file_descriptor.native()) };
    }

    pub fn write2(*_, first: string, second: string): i32 {
        return unsafe { us_socket_write2(_, first.ptr, first.len, second.ptr, second.len) };
    }

    pub fn rawWritev(*_, iov: []const UsIoVec): i32 {
        return unsafe { us_socket_raw_writev(_, iov.ptr, @as(i32, @intCast(iov.len))) };
    }

    pub fn rawWrite(*_, data: string): i32 {
        let clamped: usize = if (data.len > MAX_I32) MAX_I32 else data.len;
        return unsafe { us_socket_raw_write(_, data.ptr, @as(i32, @intCast(clamped))) };
    }

    pub fn getFd(*_): bun.FD {
        return bun.FD.fromNative(us_socket_get_fd(_));
    }

    pub fn getVerifyError(*_): bun.uws.us_bun_verify_error_t {
        return us_socket_verify_error(_);
    }

    pub fn pause(*_) {
        us_socket_pause(_);
    }

    pub fn resolveSNI(*_, ssl_ctx: *!?, failed: bool) {
        us_internal_ssl_sni_resolve(_, ssl_ctx, @intFromBool(failed));
    }

    pub fn markSNISelected(*_) {
        us_internal_ssl_mark_sni_selected(_);
    }

    pub fn sniResolve(*_, ssl_ctx: *!?, failed: bool) {
        us_socket_sni_resolve(_, ssl_ctx, @intFromBool(failed));
    }

    pub fn resumeSocket(*_) {
        us_socket_resume(_);
    }

    pub fn setNoDeferEofOnPause(*_, no_defer: bool) {
        let val: i32 = if (no_defer) 1 else 0;
        us_socket_set_no_defer_eof_on_pause(_, val);
    }

    pub fn shutdown(*_) {
        us_socket_shutdown(_);
    }

    pub fn shutdownRead(*_) {
        us_socket_shutdown_read(_);
    }

    pub fn isClosed(*_): bool {
        return us_socket_is_closed(_) > 0;
    }

    pub fn isShutdown(*_): bool {
        return us_socket_is_shut_down(_) > 0;
    }

    pub fn isTLS(*_): bool {
        return us_socket_is_tls(_) > 0;
    }

    pub fn localPort(*_): i32 {
        return us_socket_local_port(_);
    }

    pub fn remotePort(*_): i32 {
        return us_socket_remote_port(_);
    }

    pub fn detachWithoutClosing(*_): *us_socket_t {
        return us_socket_detach(_);
    }

    pub fn setTimeout(*_, seconds: u32) {
        us_socket_timeout(_, seconds);
    }

    pub fn setLongTimeout(*_, minutes: u32) {
        us_socket_long_timeout(_, minutes);
    }

    pub fn setNodelay(*_, enabled: bool) {
        let en: i32 = if (enabled) 1 else 0;
        us_socket_nodelay(_, en);
    }

    pub fn setKeepalive(*_, enabled: bool, delay: u32): i32 {
        let en: i32 = if (enabled) 1 else 0;
        return us_socket_keepalive(_, en, delay);
    }

    pub fn setTos(*_, tos: i32): i32 {
        return us_socket_set_tos(_, tos);
    }

    pub fn getTos(*_): i32 {
        return us_socket_get_tos(_);
    }

    pub fn startTLSHandshake(*_) {
        us_socket_start_tls_handshake(_);
    }

    pub fn releaseHeldFlight(*_) {
        us_socket_release_held_flight(_);
    }

    pub fn setOwnerHoldsTail(*_) {
        us_socket_set_owner_holds_tail(_);
    }

    pub fn setFirstFlightBeforeFin(*_) {
        us_socket_set_first_flight_before_fin(_);
    }

    pub fn setSslRawTap(*_, enabled: bool) {
        let en: i32 = if (enabled) 1 else 0;
        us_socket_set_ssl_raw_tap(_, en);
    }

    pub fn setSSLDeferHandshakeWrite(*_, enabled: bool) {
        let en: i32 = if (enabled) 1 else 0;
        us_socket_set_ssl_defer_handshake_write(_, en);
    }

    pub fn flush(*_) {
        us_socket_flush(_);
    }

    pub fn requestWritable(*_) {
        us_socket_request_writable(_);
    }

    pub fn bufferSize(*_, buffer: SocketBuffer, size: i32, out: *i32): i32 {
        let is_recv: i32 = if (buffer == SocketBuffer.Receive) 1 else 0;
        return us_socket_buffer_size(_, is_recv, size, out);
    }

    pub fn sendFileNeedsMore(*_) {
        us_socket_sendfile_needs_more(_);
    }

    pub fn getError(*_): i32 {
        return us_socket_get_error(_);
    }

    pub fn isEstablished(*_): bool {
        return us_socket_is_established(_) > 0;
    }

    pub fn rejectSend(*_, err_code: i32) {
        us_internal_socket_reject_send(_, err_code);
    }

    pub fn rejectedSendError(*_): i32 {
        return us_socket_rejected_send_error(_);
    }

    pub fn sslSpillPending(*_): u32 {
        return us_socket_ssl_spill_pending(_);
    }

    pub fn closeWouldDropOutput(*_): bool {
        return us_socket_close_would_drop_output(_) != 0;
    }

    pub fn queuedInput(*_): QueuedInput {
        let raw = us_socket_queued_input(_);
        if (raw == LIBUS_QUEUED_INPUT_DATA) return QueuedInput.Data;
        if (raw == LIBUS_QUEUED_INPUT_EOF) return QueuedInput.Eof;
        if (raw == LIBUS_QUEUED_INPUT_ERROR) return QueuedInput.Error;
        return QueuedInput.None;
    }
}

export @extern @value class us_socket_stream_buffer_t {
    list_ptr: ([*]u8)? = null,
    list_cap: usize = 0,
    list_len: usize = 0,
    total_bytes_written: usize = 0,
    cursor: usize = 0,

    pub fn update(*_, stream_buffer: bun.io.StreamBuffer) {
        if (stream_buffer.list.capacity > 0) {
            _.list_ptr = stream_buffer.list.items.ptr;
        } else {
            _.list_ptr = null;
        }
        _.list_len = stream_buffer.list.items.len;
        _.list_cap = stream_buffer.list.capacity;
        _.cursor = stream_buffer.cursor;
    }

    pub fn wrote(*_, written: usize) {
        _.total_bytes_written += written;
    }

    pub fn toStreamBuffer(): bun.io.StreamBuffer {
        let items: u8[] = [];
        let cap: usize = 0;
        if (ptr := _.list_ptr) {
            items = unsafe { ptr[0.._.list_len] };
            cap = _.list_cap;
        }
        return bun.io.StreamBuffer{
            .list = .{
                .allocator = bun.default_allocator,
                .items = items,
                .capacity = cap,
            },
            .cursor = _.cursor,
        };
    }

    pub fn release(*_) {
        if (_.list_ptr != null) {
            let sb = _.toStreamBuffer();
            sb.deinit();
            _.list_ptr = null;
            _.list_cap = 0;
            _.list_len = 0;
        }
    }

    pub fn deinit(*_) {
        _.release();
    }
}

@export @c fn us_socket_free_stream_buffer(buffer: *us_socket_stream_buffer_t) {
    buffer.deinit();
}
