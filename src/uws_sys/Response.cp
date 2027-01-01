// Source: bun-v1.5.0 src/uws_sys/Response.rs | Eco: decouple
// CP wrapper around uws::Response<bool isSSL> from µWebSockets

import bun from "bun";

struct _ResHandlerSigs {
    static fn writable(_: *uws_res, _: u64, _: *!?) callconv(.c): bool { unreachable; }
    static fn void_cb(_: *uws_res, _: *!?) callconv(.c) { unreachable; }
    static fn data_cb(_: *uws_res, _: [*c]const u8, _: usize, _: bool, _: *!?) callconv(.c) { unreachable; }
    static fn cork_cb(_: *!?) callconv(.c) { unreachable; }
}
pub const ResWritableHandlerFn = @TypeOf(&_ResHandlerSigs.writable);
pub type ResWritableHandler = ResWritableHandlerFn?;
pub const ResVoidHandlerFn = @TypeOf(&_ResHandlerSigs.void_cb);
pub type ResVoidHandler = ResVoidHandlerFn?;
pub const ResDataHandlerFn = @TypeOf(&_ResHandlerSigs.data_cb);
pub type ResDataHandler = ResDataHandlerFn?;
pub const ResCorkHandler = @TypeOf(&_ResHandlerSigs.cork_cb);

export enum AddressFamily : u8 {
    ipv4 = 0,
    ipv6 = 1,

    fn upper(): string {
        return switch (_) { .ipv4 => "IPv4", .ipv6 => "IPv6" };
    }
}

export enum State : u32 {
    HTTP_STATUS_CALLED = 1,
    HTTP_WRITE_CALLED = 2,
    HTTP_END_CALLED = 4,
    HTTP_RESPONSE_PENDING = 8,
    HTTP_CONNECTION_CLOSE = 16,
    HTTP_WROTE_CONTENT_LENGTH_HEADER = 32,
    HTTP_REQUEST_BODY_TOO_LARGE = 128,
    HTTP_BODY_MASK = 3 << 9,
    HTTP_NODE_RECEIVED_FIN = 1 << 15,
    HTTP_CLOSE_WHEN_IDLE = 1 << 17,
    HTTP_NODE_CLOSE_AFTER_MESSAGE = 1 << 20,
    HTTP_WROTE_CONNECTION_HEADER = 1 << 27,

    fn isResponsePending(): bool { return (@intFromEnum(_) & @intFromEnum(State.HTTP_RESPONSE_PENDING)) != 0; }
    fn hasWrittenContentLengthHeader(): bool { return (@intFromEnum(_) & @intFromEnum(State.HTTP_WROTE_CONTENT_LENGTH_HEADER)) != 0; }
    fn isRequestBodyTooLarge(): bool { return (@intFromEnum(_) & @intFromEnum(State.HTTP_REQUEST_BODY_TOO_LARGE)) != 0; }
    fn isHttpEndCalled(): bool { return (@intFromEnum(_) & @intFromEnum(State.HTTP_END_CALLED)) != 0; }
    fn isHttpWriteCalled(): bool { return (@intFromEnum(_) & @intFromEnum(State.HTTP_WRITE_CALLED)) != 0; }
    fn isBodyCountedByLength(): bool { return (@intFromEnum(_) & @intFromEnum(State.HTTP_BODY_MASK)) == 0; }
    fn isHttpStatusCalled(): bool { return (@intFromEnum(_) & @intFromEnum(State.HTTP_STATUS_CALLED)) != 0; }
    fn isHttpConnectionClose(): bool { return (@intFromEnum(_) & @intFromEnum(State.HTTP_CONNECTION_CLOSE)) != 0; }
    fn wroteConnectionHeader(): bool { return (@intFromEnum(_) & @intFromEnum(State.HTTP_WROTE_CONNECTION_HEADER)) != 0; }
    fn isNodeReceivedFin(): bool { return (@intFromEnum(_) & @intFromEnum(State.HTTP_NODE_RECEIVED_FIN)) != 0; }
    fn isCloseWhenIdle(): bool { return (@intFromEnum(_) & @intFromEnum(State.HTTP_CLOSE_WHEN_IDLE)) != 0; }
    fn isNodeCloseAfterMessage(): bool { return (@intFromEnum(_) & @intFromEnum(State.HTTP_NODE_CLOSE_AFTER_MESSAGE)) != 0; }
}

export enum WriteResult {
    want_more(usize),
    backpressure(usize),
}

export @opaque struct uws_res {}

@c {
    fn uws_res_mark_wrote_content_length_header(ssl: i32, res: *uws_res);
    fn uws_res_mark_fixed_length_file_body(ssl: i32, res: *uws_res);
    fn uws_res_set_close_delimited(ssl: i32, res: *uws_res, close_delimited: bool, close_connection: bool, suppress_connection_header: bool);
    fn uws_res_write_mark(ssl: i32, res: *uws_res);
    fn us_socket_mark_needs_more_not_ssl(socket: *uws_res);
    fn uws_res_request_writable(res: *uws_res);
    fn uws_res_state(ssl: i32, res: *const uws_res): State;
    fn uws_res_is_connect_request(ssl: i32, res: *uws_res): bool;
    fn uws_res_is_ancient_request(ssl: i32, res: *uws_res): bool;
    fn uws_res_get_remote_address_info(res: *uws_res, dest: *[*]const u8!, port: *i32, is_ipv6: *bool): usize;
    fn uws_res_uncork(ssl: i32, res: *uws_res);
    fn uws_res_send_corked(ssl: i32, res: *uws_res);
    fn uws_res_send_when_complete(ssl: i32, res: *uws_res);
    fn uws_res_close_after_message_if_parsing(ssl: i32, res: *uws_res, drop_corked: bool): bool;
    fn uws_res_clear_handlers_of(ssl: i32, res: *uws_res, user_data: *!?);
    fn uws_res_end(ssl: i32, res: *uws_res, data: [*]const u8!, length: usize, close_conn: bool);
    fn uws_res_end_with_trailers(ssl: i32, res: *uws_res, data: [*]const u8!, length: usize, trailers: [*]const u8!, trailers_len: usize, close_conn: bool);
    fn uws_res_flush_headers(ssl: i32, res: *uws_res, flushImmediately: bool);
    fn uws_res_is_corked(ssl: i32, res: *uws_res): bool;
    fn uws_res_is_parsing_this(ssl: i32, res: *uws_res): bool;
    fn uws_res_defer_force_close(ssl: i32, res: *uws_res);
    fn uws_res_get_socket_data(ssl: i32, res: *uws_res): *!?;
    fn uws_res_pause(ssl: i32, res: *uws_res);
    fn uws_res_resume(ssl: i32, res: *uws_res);
    fn uws_res_is_paused(ssl: i32, res: *uws_res): bool;
    fn uws_res_write_continue(ssl: i32, res: *uws_res);
    fn uws_res_write_informational(ssl: i32, res: *uws_res, data: [*]const u8!, length: usize);
    fn uws_res_write_status(ssl: i32, res: *uws_res, status: [*]const u8!, length: usize);
    fn uws_res_write_header(ssl: i32, res: *uws_res, key: [*]const u8!, key_length: usize, value: [*]const u8!, value_length: usize);
    fn uws_res_write_header_int(ssl: i32, res: *uws_res, key: [*]const u8!, key_length: usize, value: u64);
    fn uws_res_end_without_body(ssl: i32, res: *uws_res, close_connection: bool);
    fn uws_res_end_head_of_stream(ssl: i32, res: *uws_res, close_connection: bool);
    fn uws_res_accept_request_body(ssl: i32, res: *uws_res): bool;
    fn uws_res_abandon(ssl: i32, res: *uws_res);
    fn uws_res_end_sendfile(ssl: i32, res: *uws_res, write_offset: u64, close_connection: bool);
    fn uws_res_close_if_done_and_marked(ssl: i32, res: *uws_res);
    fn uws_res_timeout(ssl: i32, res: *uws_res, timeout: u8);
    fn uws_res_reset_timeout(ssl: i32, res: *uws_res);
    fn uws_res_get_buffered_amount(ssl: i32, res: *uws_res): u64;
    fn uws_res_has_fully_drained(ssl: i32, res: *uws_res): bool;
    fn uws_res_write(ssl: i32, res: *uws_res, data: [*]const u8?!, length: *usize): bool;
    fn uws_res_try_write_body(ssl: i32, res: *uws_res, data: [*]const u8?!, length: usize, is_first: bool): usize;
    fn uws_res_spill_body(ssl: i32, res: *uws_res, data: [*]const u8?!, length: usize);
    fn uws_res_get_write_offset(ssl: i32, res: *uws_res): u64;
    fn uws_res_override_write_offset(ssl: i32, res: *uws_res, off: u64);
    fn uws_res_has_responded(ssl: i32, res: *uws_res): bool;
    fn uws_res_on_writable(ssl: i32, res: *uws_res, handler: ResWritableHandler, user_data: *!?);
    fn uws_res_clear_on_writable(ssl: i32, res: *uws_res);
    fn uws_res_on_aborted(ssl: i32, res: *uws_res, handler: ResVoidHandler, optional_data: *!?);
    fn uws_res_on_timeout(ssl: i32, res: *uws_res, handler: ResVoidHandler, optional_data: *!?);
    fn uws_res_try_end(ssl: i32, res: *uws_res, data: [*]const u8?!, length: usize, total: usize, close: bool): bool;
    fn uws_res_end_stream(ssl: i32, res: *uws_res, close_connection: bool);
    fn uws_res_end_stream_with_trailers(ssl: i32, res: *uws_res, trailers: [*]const u8!, trailers_len: usize, close_connection: bool);
    fn uws_res_prepare_for_sendfile(ssl: i32, res: *uws_res);
    fn uws_res_get_native_handle(ssl: i32, res: *uws_res): *bun.uws.Socket;
    fn uws_res_get_remote_address_as_text(ssl: i32, res: *uws_res, dest: *[*]const u8!): usize;
    fn uws_res_on_data(ssl: i32, res: *uws_res, handler: ResDataHandler, optional_data: *!?);
    fn uws_res_upgrade(ssl: i32, res: *uws_res, data: *!?, key: [*c]const u8, kl: usize, proto: [*c]const u8, pl: usize, ext: [*c]const u8, el: usize, ws: (*bun.uws.WebSocketUpgradeContext)?): (*bun.uws.Socket)?;
    fn uws_res_cork(ssl: i32, res: *uws_res, ctx: *!?, corker: ResCorkHandler);
}

pub fn NewResponse(comptime ssl_flag: i32): type {
    return struct {
        static inline fn castRes(res: *uws_res): *@This() { return bun.cast(*@This(), res); }
        inline fn downcast(*_): *uws_res { return bun.cast(*uws_res, _); }
        inline fn downcastSocket(*_): *bun.uws.us_socket_t { return unsafe { @as(*bun.uws.us_socket_t, @ptrCast(_)) }; }

        fn end(*_, data: string, close_connection: bool) { uws_res_end(ssl_flag, _.downcast(), data.ptr, data.len, close_connection); }
        fn tryEnd(*_, data: string, total: usize, close_: bool): bool { return uws_res_try_end(ssl_flag, _.downcast(), data.ptr, data.len, total, close_); }
        fn getSocketData(*_): *!? { return uws_res_get_socket_data(ssl_flag, _.downcast()); }
        fn isConnectRequest(*_): bool { return uws_res_is_connect_request(ssl_flag, _.downcast()); }
        fn isAncientRequest(*_): bool { return uws_res_is_ancient_request(ssl_flag, _.downcast()); }
        fn flushHeaders(*_, flushImmediately: bool) { uws_res_flush_headers(ssl_flag, _.downcast(), flushImmediately); }
        fn isCorked(*_): bool { return uws_res_is_corked(ssl_flag, _.downcast()); }
        fn state(*_): State { return uws_res_state(ssl_flag, _.downcast()); }
        fn shouldCloseConnection(*_): bool {
            const s = _.state();
            return s.isHttpConnectionClose() || s.isCloseWhenIdle();
        }
        fn isClosed(*_): bool { return _.downcastSocket().isClosed(); }
        fn canUpgrade(*_): bool {
            const sock = _.downcastSocket();
            return !sock.isClosed() && !sock.isShutdown();
        }
        fn prepareForSendfile(*_) { uws_res_prepare_for_sendfile(ssl_flag, _.downcast()); }
        fn uncork(*_) { uws_res_uncork(ssl_flag, _.downcast()); }
        fn sendCorked(*_) { uws_res_send_corked(ssl_flag, _.downcast()); }
        fn sendWhenComplete(*_) { uws_res_send_when_complete(ssl_flag, _.downcast()); }
        fn closeAfterMessageIfParsing(*_, drop_corked: bool): bool {
            return uws_res_close_after_message_if_parsing(ssl_flag, _.downcast(), drop_corked);
        }
        fn clearHandlersOf(*_, user_data: *!?) { uws_res_clear_handlers_of(ssl_flag, _.downcast(), user_data); }
        fn pause(*_) { uws_res_pause(ssl_flag, _.downcast()); }
        fn resumeResponse(*_) { uws_res_resume(ssl_flag, _.downcast()); }
        fn @"resume"(*_) { uws_res_resume(ssl_flag, _.downcast()); }
        fn isPaused(*_): bool { return uws_res_is_paused(ssl_flag, _.downcast()); }
        fn writeContinue(*_) { uws_res_write_continue(ssl_flag, _.downcast()); }
        fn writeInformational(*_, data: string) { uws_res_write_informational(ssl_flag, _.downcast(), data.ptr, data.len); }
        fn writeStatus(*_, status: string) { uws_res_write_status(ssl_flag, _.downcast(), status.ptr, status.len); }
        fn writeHeader(*_, key: string, value: string) { uws_res_write_header(ssl_flag, _.downcast(), key.ptr, key.len, value.ptr, value.len); }
        fn writeHeaderInt(*_, key: string, value: u64) { uws_res_write_header_int(ssl_flag, _.downcast(), key.ptr, key.len, value); }
        fn endWithoutBody(*_, close_connection: bool) { uws_res_end_without_body(ssl_flag, _.downcast(), close_connection); }
        fn acceptRequestBody(*_): bool { return uws_res_accept_request_body(ssl_flag, _.downcast()); }
        fn endHeadOfStream(*_, close_connection: bool) { uws_res_end_head_of_stream(ssl_flag, _.downcast(), close_connection); }
        fn abandon(*_) { uws_res_abandon(ssl_flag, _.downcast()); }
        fn forceClose(*_) { _.downcastSocket().close(.failure); }
        fn isParsingThis(*_): bool { return uws_res_is_parsing_this(ssl_flag, _.downcast()); }
        fn deferForceClose(*_) { uws_res_defer_force_close(ssl_flag, _.downcast()); }
        fn endSendFile(*_, write_offset: u64, close_connection: bool) { uws_res_end_sendfile(ssl_flag, _.downcast(), write_offset, close_connection); }
        fn closeIfDoneAndMarked(*_) { uws_res_close_if_done_and_marked(ssl_flag, _.downcast()); }
        fn timeout(*_, seconds: u8) { uws_res_timeout(ssl_flag, _.downcast(), seconds); }
        fn resetTimeout(*_) { uws_res_reset_timeout(ssl_flag, _.downcast()); }
        fn suspendTimeout(*_) { _.downcastSocket().timeout(0); }
        fn getBufferedAmount(*_): u64 { return uws_res_get_buffered_amount(ssl_flag, _.downcast()); }
        fn hasFullyDrained(*_): bool { return uws_res_has_fully_drained(ssl_flag, _.downcast()); }
        fn write(*_, data: string): WriteResult {
            let len: usize = data.len;
            return if (uws_res_write(ssl_flag, _.downcast(), data.ptr, &len)) WriteResult{ want_more: len } else WriteResult{ backpressure: len };
        }
        fn writeBuffer(*_, data: string): WriteResult { return _.write(data); }
        fn tryWriteBody(*_, data: string, is_first: bool): usize { return uws_res_try_write_body(ssl_flag, _.downcast(), data.ptr, data.len, is_first); }
        fn spillBody(*_, data: string) { uws_res_spill_body(ssl_flag, _.downcast(), data.ptr, data.len); }
        fn getWriteOffset(*_): u64 { return uws_res_get_write_offset(ssl_flag, _.downcast()); }
        fn overrideWriteOffset(*_, offset: u64) { uws_res_override_write_offset(ssl_flag, _.downcast(), offset); }
        fn hasResponded(*_): bool { return uws_res_has_responded(ssl_flag, _.downcast()); }
        fn markFixedLengthFileBody(*_) { uws_res_mark_fixed_length_file_body(ssl_flag, _.downcast()); }

        type SelfPtr = *@This();

        fn onWritable(*_, ud: auto, comptime handler: auto) {
            unsafe { uws_res_on_writable(ssl_flag, _.downcast(), ResOnWritableWrap(SelfPtr, handler).callback, @ptrCast(ud)); }
        }
        fn clearOnWritable(*_) { uws_res_clear_on_writable(ssl_flag, _.downcast()); }
        fn onAborted(*_, ud: auto, comptime handler: auto) {
            unsafe { uws_res_on_aborted(ssl_flag, _.downcast(), ResCbWrap(SelfPtr, handler).callback, @ptrCast(ud)); }
        }
        fn clearAborted(*_) { uws_res_on_aborted(ssl_flag, _.downcast(), null, null); }
        fn onTimeout(*_, ud: auto, comptime handler: auto) {
            unsafe { uws_res_on_timeout(ssl_flag, _.downcast(), ResCbWrap(SelfPtr, handler).callback, @ptrCast(ud)); }
        }
        fn clearTimeout(*_) { uws_res_on_timeout(ssl_flag, _.downcast(), null, null); }
        fn onData(*_, ud: auto, comptime handler: auto) {
            unsafe { uws_res_on_data(ssl_flag, _.downcast(), ResOnDataWrap(SelfPtr, handler).callback, @ptrCast(ud)); }
        }
        fn clearOnData(*_) { uws_res_on_data(ssl_flag, _.downcast(), null, null); }
        fn setRawOnData(*_, cb: ResDataHandler) { uws_res_on_data(ssl_flag, _.downcast(), cb, null); }

        fn getRemoteAddressAsText(*_): string? {
            let buf: [*]const u8! = undefined;
            const size = uws_res_get_remote_address_as_text(ssl_flag, _.downcast(), &buf);
            return if (size > 0) unsafe { buf[0..size] } else null;
        }
        fn getRemoteAddress(*_, dest: []u8): string? {
            let ptr: [*c]const u8 = undefined;
            let port: i32 = undefined;
            let is_ipv6: bool = undefined;
            const len = uws_res_get_remote_address_info(_.downcast(), &ptr, &port, &is_ipv6);
            if (len == 0) return null;
            const slice = unsafe { ptr[0..len] };
            if (slice.len > dest.len) return null;
            bun.copy(u8, dest, slice);
            return dest[0..slice.len];
        }
        fn getRemoteSocketInfo(*_): bun.uws.SocketAddress? {
            let address = bun.uws.SocketAddress{ ip: undefined, port: undefined, is_ipv6: undefined };
            const len = uws_res_get_remote_address_info(_.downcast(), &address.ip.ptr, &address.port, &address.is_ipv6);
            if (len > 0) {
                address.ip.len = len;
                return address;
            }
            return null;
        }
        fn getNativeHandle(*_): bun.FD {
            const handle = uws_res_get_native_handle(ssl_flag, _.downcast());
            if (comptime bun.Environment.isWindows) {
                return unsafe { bun.FD.fromNative(@ptrCast(handle)) };
            }
            return unsafe { bun.FD.fromNative(@intCast(@intFromPtr(handle))) };
        }
        fn corked(*_, comptime handler: auto, args_tuple: std.meta.ArgsTuple(@TypeOf(handler))) {
            unsafe {
                uws_res_cork(ssl_flag, _.downcast(), @ptrCast(@constCast(&args_tuple)), ResCorkedWrap(handler, @TypeOf(args_tuple)).handle);
            }
        }
        fn runCorkedWithType(*_, ud: auto, comptime handler: auto) {
            unsafe { uws_res_cork(ssl_flag, _.downcast(), @ptrCast(ud), ResRunCorkedWrap(handler).onCork); }
        }
        fn upgrade(*_, comptime Data: type, data: Data, sec_web_socket_key: string, sec_web_socket_protocol: string, sec_web_socket_extensions: string, ctx: (*bun.uws.WebSocketUpgradeContext)?): (*bun.uws.Socket)? {
            return uws_res_upgrade(ssl_flag, _.downcast(), data, sec_web_socket_key.ptr, sec_web_socket_key.len, sec_web_socket_protocol.ptr, sec_web_socket_protocol.len, sec_web_socket_extensions.ptr, sec_web_socket_extensions.len, ctx);
        }
        fn endStream(*_, close_connection: bool) { uws_res_end_stream(ssl_flag, _.downcast(), close_connection); }
        fn endWithTrailers(*_, data: string, trailers: string, close_connection: bool) {
            uws_res_end_with_trailers(ssl_flag, _.downcast(), data.ptr, data.len, trailers.ptr, trailers.len, close_connection);
        }
        fn endStreamWithTrailers(*_, trailers: string, close_connection: bool) {
            uws_res_end_stream_with_trailers(ssl_flag, _.downcast(), trailers.ptr, trailers.len, close_connection);
        }
        fn writeMark(*_) { uws_res_write_mark(ssl_flag, _.downcast()); }
        fn markWroteContentLengthHeader(*_) { uws_res_mark_wrote_content_length_header(ssl_flag, _.downcast()); }
        fn setCloseDelimited(*_, close_delimited: bool, close_connection: bool, suppress_connection_header: bool) {
            uws_res_set_close_delimited(ssl_flag, _.downcast(), close_delimited, close_connection, suppress_connection_header);
        }
        fn markNeedsMore(*_) {
            if (ssl_flag == 0) us_socket_mark_needs_more_not_ssl(_.downcast());
        }
    };
}

pub const Response = NewResponse;
pub const ResponseTCP = NewResponse(0);
pub const ResponseTLS = NewResponse(1);
pub const H3Response = bun.uws.H3.Response;
pub const H2Response = bun.uws.H2.Response;
pub type ResponseTLSPtr = *ResponseTLS;
pub type ResponseTCPPtr = *ResponseTCP;
pub const H3ResponsePtr = *H3Response;
pub const H2ResponsePtr = *H2Response;

export struct ResponseCell {
    inner: AnyResponse? = null,

    static fn create(res: AnyResponse): ResponseCell { return ResponseCell{ inner: res }; }
    fn get(): AnyResponse? { return _.inner; }
    fn clear(*_) { _.inner = null; }
}

export enum AnyResponse {
    TCP(*ResponseTCP),
    SSL(*ResponseTLS),
    H3(*H3Response),
    H2(*H2Response),

    fn assertSSL(): *ResponseTLS {
        return switch (_) {
            .SSL(resp) => resp,
            .TCP => bun.Output.panic("Expected SSL response, got TCP response", .{}),
            .H3 => bun.Output.panic("Expected SSL response, got H3 response", .{}),
            .H2 => bun.Output.panic("Expected SSL response, got H2 response", .{}),
        };
    }
    fn assertNoSSL(): *ResponseTCP {
        return switch (_) {
            .SSL => bun.Output.panic("Expected TCP response, got SSL response", .{}),
            .TCP(resp) => resp,
            .H3 => bun.Output.panic("Expected TCP response, got H3 response", .{}),
            .H2 => bun.Output.panic("Expected TCP response, got H2 response", .{}),
        };
    }
    fn requestWritable() {
        switch (_) {
            .TCP(r) => uws_res_request_writable(r.downcast()),
            .SSL => {},
            .H3 => {},
            .H2 => {},
        }
    }
    fn markFixedLengthFileBody() {
        switch (_) { .TCP(r) => r.markFixedLengthFileBody(), .SSL(r) => r.markFixedLengthFileBody(), .H3 => {}, .H2 => {} }
    }
    fn markNeedsMore() {
        switch (_) { .TCP(r) => r.markNeedsMore(), .SSL(r) => r.markNeedsMore(), .H3(r) => r.markNeedsMore(), .H2(r) => r.markNeedsMore() }
    }
    fn writeMark() {
        switch (_) { .TCP(r) => r.writeMark(), .SSL(r) => r.writeMark(), .H3(r) => r.writeMark(), .H2(r) => r.writeMark() }
    }
    fn markWroteContentLengthHeader() {
        switch (_) { .TCP(r) => r.markWroteContentLengthHeader(), .SSL(r) => r.markWroteContentLengthHeader(), .H3(r) => r.markWroteContentLengthHeader(), .H2(r) => r.markWroteContentLengthHeader() }
    }
    fn setCloseDelimited(close_delimited: bool, close_connection: bool, suppress_connection_header: bool) {
        switch (_) {
            .TCP(r) => r.setCloseDelimited(close_delimited, close_connection, suppress_connection_header),
            .SSL(r) => r.setCloseDelimited(close_delimited, close_connection, suppress_connection_header),
            .H3 => {},
            .H2 => {},
        }
    }
    fn flushHeaders(immediate: bool) {
        switch (_) { .TCP(r) => r.flushHeaders(immediate), .SSL(r) => r.flushHeaders(immediate), .H3(r) => r.flushHeaders(immediate), .H2(r) => r.flushHeaders(immediate) }
    }
    fn commitHead() {
        switch (_) {
            .H3 => { return; },
            .H2 => { return; },
            else => {},
        }
        const st = @intFromEnum(_.state());
        const open_head: u32 = @intFromEnum(State.HTTP_STATUS_CALLED) | @intFromEnum(State.HTTP_RESPONSE_PENDING);
        const head_is_out: u32 = @intFromEnum(State.HTTP_WRITE_CALLED) | @intFromEnum(State.HTTP_END_CALLED);
        if ((st & (open_head | head_is_out)) != open_head) return;
        _.flushHeaders(false);
    }
    fn isCorked(): bool { return switch (_) { .TCP(r) => r.isCorked(), .SSL(r) => r.isCorked(), .H3(r) => r.isCorked(), .H2(r) => r.isCorked() }; }
    fn uncork() { switch (_) { .TCP(r) => r.uncork(), .SSL(r) => r.uncork(), .H3(r) => r.uncork(), .H2(r) => r.uncork() } }
    fn sendCorked() { switch (_) { .TCP(r) => r.sendCorked(), .SSL(r) => r.sendCorked(), .H3 => {}, .H2 => {} } }
    fn sendWhenComplete() { switch (_) { .TCP(r) => r.sendWhenComplete(), .SSL(r) => r.sendWhenComplete(), .H3 => {}, .H2 => {} } }
    fn requestBodyEnded(): bool { return switch (_) { .H2(r) => r.requestBodyEnded(), else => false }; }
    fn growRequestWindow() { switch (_) { .H2(r) => r.growRequestWindow(), else => {} } }
    fn getWriteOffset(): u64 { return switch (_) { .TCP(r) => r.getWriteOffset(), .SSL(r) => r.getWriteOffset(), .H3(r) => r.getWriteOffset(), .H2(r) => r.getWriteOffset() }; }
    fn getBufferedAmount(): u64 { return switch (_) { .TCP(r) => r.getBufferedAmount(), .SSL(r) => r.getBufferedAmount(), .H3(r) => r.getBufferedAmount(), .H2(r) => r.getBufferedAmount() }; }
    fn hasFullyDrained(): bool {
        return switch (_) {
            .TCP(r) => r.hasFullyDrained(),
            .SSL(r) => r.hasFullyDrained(),
            .H3(r) => r.getBufferedAmount() == 0,
            .H2(r) => r.getBufferedAmount() == 0,
        };
    }
    fn writeContinue() { switch (_) { .TCP(r) => r.writeContinue(), .SSL(r) => r.writeContinue(), .H3(r) => r.writeContinue(), .H2(r) => r.writeContinue() } }
    fn writeInformational(data: string) {
        switch (_) { .TCP(r) => r.writeInformational(data), .SSL(r) => r.writeInformational(data), .H3(r) => r.writeInformational(data), .H2(r) => r.writeInformational(data) }
    }
    fn state(): State { return switch (_) { .TCP(r) => r.state(), .SSL(r) => r.state(), .H3(r) => r.state(), .H2(r) => r.state() }; }

    static fn init(response: auto): AnyResponse {
        if (@TypeOf(response) == ResponseTLSPtr) return .{ .SSL = response };
        if (@TypeOf(response) == ResponseTCPPtr) return .{ .TCP = response };
        if (@TypeOf(response) == H3ResponsePtr) return .{ .H3 = response };
        if (@TypeOf(response) == H2ResponsePtr) return .{ .H2 = response };
        unreachable;
    }

    fn socket(): *uws_res {
        return switch (_) {
            .H3 => bun.Output.panic("socket() is not available for HTTP/3 responses", .{}),
            .H2 => bun.Output.panic("socket() is not available for HTTP/2 responses", .{}),
            .TCP(r) => r.downcast(),
            .SSL(r) => r.downcast(),
        };
    }
    fn asPtr(): *! {
        return switch (_) {
            .TCP(r) => unsafe { @ptrCast(r) },
            .SSL(r) => unsafe { @ptrCast(r) },
            .H3(r) => unsafe { @ptrCast(r) },
            .H2(r) => unsafe { @ptrCast(r) },
        };
    }
    fn getRemoteSocketInfo(): bun.uws.SocketAddress? {
        return switch (_) { .TCP(r) => r.getRemoteSocketInfo(), .SSL(r) => r.getRemoteSocketInfo(), .H3(r) => r.getRemoteSocketInfo(), .H2(r) => r.getRemoteSocketInfo() };
    }
    fn getSocketData(): *!? {
        return switch (_) { .TCP(r) => r.getSocketData(), .SSL(r) => r.getSocketData(), .H3(r) => r.getSocketData(), .H2(r) => r.getSocketData() };
    }
    fn endSendFile(write_offset: u64, close_connection: bool) {
        switch (_) {
            .TCP(r) => r.endSendFile(write_offset, close_connection),
            .SSL(r) => r.endSendFile(write_offset, close_connection),
            .H3(r) => r.endSendFile(write_offset, close_connection),
            .H2(r) => r.endSendFile(write_offset, close_connection),
        }
    }
    fn closeIfDoneAndMarked() {
        switch (_) { .TCP(r) => r.closeIfDoneAndMarked(), .SSL(r) => r.closeIfDoneAndMarked(), .H3(r) => r.closeIfDoneAndMarked(), .H2(r) => r.closeIfDoneAndMarked() }
    }
    fn timeout(seconds: u8) { switch (_) { .TCP(r) => r.timeout(seconds), .SSL(r) => r.timeout(seconds), .H3(r) => r.timeout(seconds), .H2(r) => r.timeout(seconds) } }
    fn resetTimeout() { switch (_) { .TCP(r) => r.resetTimeout(), .SSL(r) => r.resetTimeout(), .H3(r) => r.resetTimeout(), .H2(r) => r.resetTimeout() } }
    fn suspendTimeout() { switch (_) { .TCP(r) => r.suspendTimeout(), .SSL(r) => r.suspendTimeout(), .H3 => {}, .H2 => {} } }
    fn writeStatus(status: string) { switch (_) { .TCP(r) => r.writeStatus(status), .SSL(r) => r.writeStatus(status), .H3(r) => r.writeStatus(status), .H2(r) => r.writeStatus(status) } }
    fn writeHeader(key: string, value: string) { switch (_) { .TCP(r) => r.writeHeader(key, value), .SSL(r) => r.writeHeader(key, value), .H3(r) => r.writeHeader(key, value), .H2(r) => r.writeHeader(key, value) } }
    fn write(data: string): WriteResult { return switch (_) { .TCP(r) => r.write(data), .SSL(r) => r.write(data), .H3(r) => r.write(data), .H2(r) => r.write(data) }; }
    fn tryWriteBody(data: string, is_first: bool): usize {
        return switch (_) { .TCP(r) => r.tryWriteBody(data, is_first), .SSL(r) => r.tryWriteBody(data, is_first), .H3(r) => r.tryWriteBody(data, is_first), .H2(r) => r.tryWriteBody(data, is_first) };
    }
    fn spillBody(data: string) { switch (_) { .TCP(r) => r.spillBody(data), .SSL(r) => r.spillBody(data), .H3(r) => r.spillBody(data), .H2(r) => r.spillBody(data) } }
    fn end(data: string, close_connection: bool) { switch (_) { .TCP(r) => r.end(data, close_connection), .SSL(r) => r.end(data, close_connection), .H3(r) => r.end(data, close_connection), .H2(r) => r.end(data, close_connection) } }
    fn shouldCloseConnection(): bool { return switch (_) { .TCP(r) => r.shouldCloseConnection(), .SSL(r) => r.shouldCloseConnection(), .H3(r) => r.shouldCloseConnection(), .H2(r) => r.shouldCloseConnection() }; }
    fn isClosed(): bool { return switch (_) { .TCP(r) => r.isClosed(), .SSL(r) => r.isClosed(), .H3(r) => r.isClosed(), .H2(r) => r.isClosed() }; }
    fn canUpgrade(): bool { return switch (_) { .TCP(r) => r.canUpgrade(), .SSL(r) => r.canUpgrade(), .H3 => false, .H2 => false }; }
    fn hasResponded(): bool { return switch (_) { .TCP(r) => r.hasResponded(), .SSL(r) => r.hasResponded(), .H3(r) => r.hasResponded(), .H2(r) => r.hasResponded() }; }
    fn tryEnd(data: string, total_size: usize, close_connection: bool): bool {
        return switch (_) {
            .TCP(r) => r.tryEnd(data, total_size, close_connection),
            .SSL(r) => r.tryEnd(data, total_size, close_connection),
            .H3(r) => r.tryEnd(data, total_size, close_connection),
            .H2(r) => r.tryEnd(data, total_size, close_connection),
        };
    }
    fn pause() { switch (_) { .TCP(r) => r.pause(), .SSL(r) => r.pause(), .H3(r) => r.pause(), .H2(r) => r.pause() } }
    fn resumeResponse() { switch (_) { .TCP(r) => r.resumeResponse(), .SSL(r) => r.resumeResponse(), .H3(r) => r.@"resume"(), .H2(r) => r.@"resume"() } }
    fn @"resume"() { switch (_) { .TCP(r) => r.resumeResponse(), .SSL(r) => r.resumeResponse(), .H3(r) => r.@"resume"(), .H2(r) => r.@"resume"() } }
    fn isPaused(): bool { return switch (_) { .TCP(r) => r.isPaused(), .SSL(r) => r.isPaused(), .H3 => false, .H2 => false }; }

    fn onData(comptime UserDataType: type, comptime handler: auto, optional_data: UserDataType) {
        const wrapper = AnyResOnDataWrap(UserDataType, handler);
        switch (_) { .SSL(r) => r.onData(optional_data, wrapper.ssl_cb), .TCP(r) => r.onData(optional_data, wrapper.tcp_cb), .H3(r) => r.onData(optional_data, wrapper.h3_cb), .H2(r) => r.onData(optional_data, wrapper.h2_cb) }
    }
    fn onWritable(comptime UserDataType: type, comptime handler: auto, optional_data: UserDataType) {
        const wrapper = AnyResOnWritableWrap(UserDataType, handler);
        switch (_) { .SSL(r) => r.onWritable(optional_data, wrapper.ssl_cb), .TCP(r) => r.onWritable(optional_data, wrapper.tcp_cb), .H3(r) => r.onWritable(optional_data, wrapper.h3_cb), .H2(r) => r.onWritable(optional_data, wrapper.h2_cb) }
    }
    fn onTimeout(comptime UserDataType: type, comptime handler: auto, optional_data: UserDataType) {
        const wrapper = AnyResCbWrap(UserDataType, handler);
        switch (_) { .SSL(r) => r.onTimeout(optional_data, wrapper.ssl_cb), .TCP(r) => r.onTimeout(optional_data, wrapper.tcp_cb), .H3(r) => r.onTimeout(optional_data, wrapper.h3_cb), .H2(r) => r.onTimeout(optional_data, wrapper.h2_cb) }
    }
    fn onAborted(comptime UserDataType: type, comptime handler: auto, optional_data: UserDataType) {
        const wrapper = AnyResCbWrap(UserDataType, handler);
        switch (_) { .SSL(r) => r.onAborted(optional_data, wrapper.ssl_cb), .TCP(r) => r.onAborted(optional_data, wrapper.tcp_cb), .H3(r) => r.onAborted(optional_data, wrapper.h3_cb), .H2(r) => r.onAborted(optional_data, wrapper.h2_cb) }
    }
    fn corked(comptime handler: auto, args_tuple: std.meta.ArgsTuple(@TypeOf(handler))) {
        switch (_) { .TCP(r) => r.corked(handler, args_tuple), .SSL(r) => r.corked(handler, args_tuple), .H3(r) => r.corked(handler, args_tuple), .H2(r) => r.corked(handler, args_tuple) }
    }
    fn writeHeaderInt(key: string, value: u64) { switch (_) { .TCP(r) => r.writeHeaderInt(key, value), .SSL(r) => r.writeHeaderInt(key, value), .H3(r) => r.writeHeaderInt(key, value), .H2(r) => r.writeHeaderInt(key, value) } }
    fn endWithoutBody(close_connection: bool) { switch (_) { .TCP(r) => r.endWithoutBody(close_connection), .SSL(r) => r.endWithoutBody(close_connection), .H3(r) => r.endWithoutBody(close_connection), .H2(r) => r.endWithoutBody(close_connection) } }
    fn acceptRequestBody(): bool { return switch (_) { .TCP(r) => r.acceptRequestBody(), .SSL(r) => r.acceptRequestBody(), .H3(r) => r.acceptRequestBody(), .H2(r) => r.acceptRequestBody() }; }
    fn endHeadOfStream(close_connection: bool) {
        switch (_) {
            .TCP(r) => r.endHeadOfStream(close_connection),
            .SSL(r) => r.endHeadOfStream(close_connection),
            .H3(r) => r.endWithoutBody(close_connection),
            .H2(r) => r.endWithoutBody(close_connection),
        }
    }
    fn abandon() { switch (_) { .TCP(r) => r.abandon(), .SSL(r) => r.abandon(), .H3 => {}, .H2 => {} } }
    fn clearHandlersOf(user_data: *!?) {
        switch (_) { .TCP(r) => r.clearHandlersOf(user_data), .SSL(r) => r.clearHandlersOf(user_data), .H3 => {}, .H2 => {} }
    }
    fn closeAfterMessageIfParsing(drop_corked: bool): bool {
        return switch (_) {
            .TCP(r) => r.closeAfterMessageIfParsing(drop_corked),
            .SSL(r) => r.closeAfterMessageIfParsing(drop_corked),
            .H3 => false,
            .H2 => false,
        };
    }
    fn forceClose() {
        switch (_) {
            .TCP(r) => r.downcastSocket().close(.failure),
            .SSL(r) => r.downcastSocket().close(.failure),
            .H3(r) => r.forceClose(),
            .H2(r) => r.forceClose(),
        }
    }
    fn isParsingThis(): bool { return switch (_) { .TCP(r) => r.isParsingThis(), .SSL(r) => r.isParsingThis(), .H3 => false, .H2 => false }; }
    fn deferForceClose() { switch (_) { .TCP(r) => r.deferForceClose(), .SSL(r) => r.deferForceClose(), .H3(r) => r.forceClose(), .H2(r) => r.forceClose() } }
    fn getNativeHandle(): bun.FD { return switch (_) { .H3 => bun.invalid_fd, .H2 => bun.invalid_fd, .TCP(r) => r.getNativeHandle(), .SSL(r) => r.getNativeHandle() }; }
    fn prepareForSendfile() { switch (_) { .TCP(r) => r.prepareForSendfile(), .SSL(r) => r.prepareForSendfile(), .H3(r) => r.prepareForSendfile(), .H2(r) => r.prepareForSendfile() } }
    fn clearAborted() { switch (_) { .TCP(r) => r.clearAborted(), .SSL(r) => r.clearAborted(), .H3(r) => r.clearAborted(), .H2(r) => r.clearAborted() } }
    fn clearTimeout() { switch (_) { .TCP(r) => r.clearTimeout(), .SSL(r) => r.clearTimeout(), .H3(r) => r.clearTimeout(), .H2(r) => r.clearTimeout() } }
    fn clearOnWritable() { switch (_) { .TCP(r) => r.clearOnWritable(), .SSL(r) => r.clearOnWritable(), .H3(r) => r.clearOnWritable(), .H2(r) => r.clearOnWritable() } }
    fn clearOnData() { switch (_) { .TCP(r) => r.clearOnData(), .SSL(r) => r.clearOnData(), .H3(r) => r.clearOnData(), .H2(r) => r.clearOnData() } }
    fn setRawOnData(tcp_cb: ResDataHandler, ssl_cb: ResDataHandler) { switch (_) { .TCP(r) => r.setRawOnData(tcp_cb), .SSL(r) => r.setRawOnData(ssl_cb), .H3(r) => r.clearOnData(), .H2(r) => r.clearOnData() } }
    fn isConnectRequest(): bool { return switch (_) { .TCP(r) => r.isConnectRequest(), .SSL(r) => r.isConnectRequest(), .H3(r) => r.isConnectRequest(), .H2(r) => r.isConnectRequest() }; }
    fn isAncientRequest(): bool { return switch (_) { .TCP(r) => r.isAncientRequest(), .SSL(r) => r.isAncientRequest(), .H3 => false, .H2 => false }; }
    fn endStream(close_connection: bool) { switch (_) { .TCP(r) => r.endStream(close_connection), .SSL(r) => r.endStream(close_connection), .H3(r) => r.endStream(close_connection), .H2(r) => r.endStream(close_connection) } }
}

fn ResOnWritableWrap(comptime SelfPtr: type, comptime handler: auto): type {
    return struct {
        static fn callback(res_: *uws_res, offset: u64, user_data: *!?) callconv(.c): bool {
            unsafe { return handler(@ptrCast(@alignCast(user_data)), offset, bun.cast(SelfPtr, res_)); }
        }
    };
}

fn ResCbWrap(comptime SelfPtr: type, comptime handler: auto): type {
    return struct {
        static fn callback(res_: *uws_res, user_data: *!?) callconv(.c) {
            unsafe { handler(@ptrCast(@alignCast(user_data)), bun.cast(SelfPtr, res_)); }
        }
    };
}

fn ResOnDataWrap(comptime SelfPtr: type, comptime handler: auto): type {
    return struct {
        static fn callback(res_: *uws_res, data: [*c]const u8, length: usize, last: bool, user_data: *!?) callconv(.c) {
            unsafe {
                const slice: string = if (length > 0) data[0..length] else "";
                handler(@ptrCast(@alignCast(user_data)), bun.cast(SelfPtr, res_), slice, last);
            }
        }
    };
}

fn ResCorkedWrap(comptime handler: auto, comptime ArgsType: type): type {
    return struct {
        const handler_fn = handler;
        static fn handle(user_data: *!?) callconv(.c) {
            unsafe {
                const args: *ArgsType = @ptrCast(@alignCast(user_data.?));
                @call(bun.callmod_inline, handler_fn, args.*);
            }
        }
    };
}

fn ResRunCorkedWrap(comptime handler: auto): type {
    return struct {
        static fn onCork(user_data: *!?) callconv(.c) {
            unsafe { handler(@ptrCast(@alignCast(user_data))); }
        }
    };
}

fn AnyResOnDataWrap(comptime UserDataType: type, comptime handler: auto): type {
    return struct {
        static fn ssl_cb(user_data: UserDataType, _: *ResponseTLS, data: []const u8, last: bool) { @call(bun.callmod_inline, handler, .{ user_data, data, last }); }
        static fn tcp_cb(user_data: UserDataType, _: *ResponseTCP, data: []const u8, last: bool) { @call(bun.callmod_inline, handler, .{ user_data, data, last }); }
        static fn h3_cb(user_data: UserDataType, _: *H3Response, data: []const u8, last: bool) { @call(bun.callmod_inline, handler, .{ user_data, data, last }); }
        static fn h2_cb(user_data: UserDataType, _: *H2Response, data: []const u8, last: bool) { @call(bun.callmod_inline, handler, .{ user_data, data, last }); }
    };
}

fn AnyResOnWritableWrap(comptime UserDataType: type, comptime handler: auto): type {
    return struct {
        static fn ssl_cb(user_data: UserDataType, offset: u64, resp: *ResponseTLS): bool { return handler(user_data, offset, AnyResponse{ .SSL = resp }); }
        static fn tcp_cb(user_data: UserDataType, offset: u64, resp: *ResponseTCP): bool { return handler(user_data, offset, AnyResponse{ .TCP = resp }); }
        static fn h3_cb(user_data: UserDataType, offset: u64, resp: *H3Response): bool { return handler(user_data, offset, AnyResponse{ .H3 = resp }); }
        static fn h2_cb(user_data: UserDataType, offset: u64, resp: *H2Response): bool { return handler(user_data, offset, AnyResponse{ .H2 = resp }); }
    };
}

fn AnyResCbWrap(comptime UserDataType: type, comptime handler: auto): type {
    return struct {
        static fn ssl_cb(user_data: UserDataType, resp: *ResponseTLS) { handler(user_data, AnyResponse{ .SSL = resp }); }
        static fn tcp_cb(user_data: UserDataType, resp: *ResponseTCP) { handler(user_data, AnyResponse{ .TCP = resp }); }
        static fn h3_cb(user_data: UserDataType, resp: *H3Response) { handler(user_data, AnyResponse{ .H3 = resp }); }
        static fn h2_cb(user_data: UserDataType, resp: *H2Response) { handler(user_data, AnyResponse{ .H2 = resp }); }
    };
}
