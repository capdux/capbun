// Source: bun-v1.5.0 src/uws_sys/h2.rs | Eco: decouple
// HTTP/2 bindings for uWebSockets in CP language

import bun from "bun";
import { State, WriteResult } from "./Response.cp";
import h3 from "./h3.cp";
import hpack from "./hpack.cp";

pub const Request = h3.Request;
comptime {
    * = hpack;
}
type OpaquePtr = *!?;

struct _h2_cb_sigs {
    @callconv("c") static fn handler(_: *Response, _: *Request, _: OpaquePtr) {}
    @callconv("c") static fn writable(_: *Response, _: u64, _: OpaquePtr): bool { return false; }
    @callconv("c") static fn void_h(_: *Response, _: OpaquePtr) {}
    @callconv("c") static fn data(_: *Response, _: [*c]const u8, _: usize, _: bool, _: OpaquePtr) {}
    @callconv("c") static fn cork(_: OpaquePtr) {}
    @callconv("c") static fn schedule_drain(_: OpaquePtr, _: OpaquePtr) {}
}
pub const HandlerFn = *const @TypeOf(_h2_cb_sigs.handler);
pub type Handler = HandlerFn?;
pub const WritableHandlerFn = *const @TypeOf(_h2_cb_sigs.writable);
pub type WritableHandler = WritableHandlerFn?;
pub const VoidHandlerFn = *const @TypeOf(_h2_cb_sigs.void_h);
pub type VoidHandler = VoidHandlerFn?;
pub const DataHandlerFn = *const @TypeOf(_h2_cb_sigs.data);
pub type DataHandler = DataHandlerFn?;
pub const CorkHandler = *const @TypeOf(_h2_cb_sigs.cork);
pub const ScheduleDrainHandler = *const @TypeOf(_h2_cb_sigs.schedule_drain);

@c {
    fn uws_h2_create_app(ssl: i32, parent: *!, allow_http1: bool, idle_timeout_s: u32, max_request_body_size: u64): (*App)?;
    fn uws_h2_app_destroy(app: *App);
    fn uws_h2_app_on_schedule_drain(app: *App, cb: ScheduleDrainHandler, ud: *!?);
    fn uws_h2_app_drain(app: *App): bool;
    fn uws_h2_app_clear_routes(app: *App);
    fn uws_h2_app_get(app: *App, p: [*]const u8!, len: usize, h: Handler, ud: *!?);
    fn uws_h2_app_post(app: *App, p: [*]const u8!, len: usize, h: Handler, ud: *!?);
    fn uws_h2_app_put(app: *App, p: [*]const u8!, len: usize, h: Handler, ud: *!?);
    fn uws_h2_app_delete(app: *App, p: [*]const u8!, len: usize, h: Handler, ud: *!?);
    fn uws_h2_app_patch(app: *App, p: [*]const u8!, len: usize, h: Handler, ud: *!?);
    fn uws_h2_app_head(app: *App, p: [*]const u8!, len: usize, h: Handler, ud: *!?);
    fn uws_h2_app_options(app: *App, p: [*]const u8!, len: usize, h: Handler, ud: *!?);
    fn uws_h2_app_connect(app: *App, p: [*]const u8!, len: usize, h: Handler, ud: *!?);
    fn uws_h2_app_trace(app: *App, p: [*]const u8!, len: usize, h: Handler, ud: *!?);
    fn uws_h2_app_any(app: *App, p: [*]const u8!, len: usize, h: Handler, ud: *!?);
    fn uws_h2_res_state(res: *Response): State;
    fn uws_h2_res_end(res: *Response, data: [*]const u8!, len: usize, close_conn: bool);
    fn uws_h2_res_end_stream(res: *Response, close_conn: bool);
    fn uws_h2_res_is_closed(res: *Response): bool;
    fn uws_h2_res_request_body_ended(res: *Response): bool;
    fn uws_h2_res_force_close(res: *Response);
    fn uws_h2_res_try_end(res: *Response, data: [*]const u8!, len: usize, total: usize, close_conn: bool): bool;
    fn uws_h2_res_accept_request_body(res: *Response): bool;
    fn uws_h2_res_end_without_body(res: *Response, close_conn: bool);
    fn uws_h2_res_grow_request_window(res: *Response);
    fn uws_h2_res_pause(res: *Response);
    fn uws_h2_res_resume(res: *Response);
    fn uws_h2_res_write_status(res: *Response, status: [*]const u8!, len: usize);
    fn uws_h2_res_write_header(res: *Response, k: [*]const u8!, kl: usize, v: [*]const u8!, vl: usize);
    fn uws_h2_res_write_header_int(res: *Response, k: [*]const u8!, kl: usize, v: u64);
    fn uws_h2_res_write_continue(res: *Response);
    fn uws_h2_res_mark_wrote_content_length_header(res: *Response);
    fn uws_h2_res_write_mark(res: *Response);
    fn uws_h2_res_flush_headers(res: *Response, immediate: bool);
    fn uws_h2_res_write(res: *Response, data: [*]const u8?!, len: *usize): bool;
    fn uws_h2_res_has_responded(res: *Response): bool;
    fn uws_h2_res_get_buffered_amount(res: *Response): u64;
    fn uws_h2_res_get_write_offset(res: *Response): u64;
    fn uws_h2_res_override_write_offset(res: *Response, off: u64);
    fn uws_h2_res_get_socket_data(res: *Response): *!?;
    fn uws_h2_res_reset_timeout(res: *Response);
    fn uws_h2_res_timeout(res: *Response, timeout: u8);
    fn uws_h2_res_end_sendfile(res: *Response, write_offset: u64, close_conn: bool);
    fn uws_h2_res_on_writable(res: *Response, h: WritableHandler, ud: *!?);
    fn uws_h2_res_clear_on_writable(res: *Response);
    fn uws_h2_res_on_aborted(res: *Response, h: VoidHandler, ud: *!?);
    fn uws_h2_res_on_timeout(res: *Response, h: VoidHandler, ud: *!?);
    fn uws_h2_res_on_data(res: *Response, h: DataHandler, ud: *!?);
    fn uws_h2_res_cork(res: *Response, ud: *!?, h: CorkHandler);
    fn uws_h2_res_socket(res: *Response): *!;
    fn uws_h2_res_get_remote_address_info(res: *Response, dest: *[*]const u8!, port: *i32, is_ipv6: *bool): u64;
}

fn H2OnWritableWrap(comptime handler: auto): type {
    return struct {
        static fn cb(r: *Response, off: u64, p: *!?) callconv(.c): bool {
            unsafe { return handler(@ptrCast(@alignCast(p)), off, r); }
        }
    };
}

fn H2ResponseCbWrap(comptime handler: auto): type {
    return struct {
        static fn cb(r: *Response, p: *!?) callconv(.c) {
            unsafe { handler(@ptrCast(@alignCast(p)), r); }
        }
    };
}

fn H2OnDataWrap(comptime handler: auto): type {
    return struct {
        static fn cb(r: *Response, ptr: [*c]const u8, len: usize, last: bool, p: *!?) callconv(.c) {
            unsafe {
                const slice: string = if (len > 0) ptr[0..len] else "";
                handler(@ptrCast(@alignCast(p)), r, slice, last);
            }
        }
    };
}

fn H2CorkWrap(comptime handler: auto): type {
    return struct {
        static fn cb(p: *!?) callconv(.c) {
            unsafe { handler(@ptrCast(@alignCast(p))); }
        }
    };
}

fn H2RouteWrap(comptime handler: auto): type {
    return struct {
        static fn cb(res: *Response, req: *Request, p: *!?) callconv(.c) {
            unsafe { handler(@ptrCast(@alignCast(p)), req, res); }
        }
    };
}

export @opaque struct Response {
    fn end(*_, data: string, close_connection: bool) { uws_h2_res_end(_, data.ptr, data.len, close_connection); }
    fn tryEnd(*_, data: string, total: usize, close_connection: bool): bool { return uws_h2_res_try_end(_, data.ptr, data.len, total, close_connection); }
    fn acceptRequestBody(*_): bool { return uws_h2_res_accept_request_body(_); }
    fn endWithoutBody(*_, close_connection: bool) { uws_h2_res_end_without_body(_, close_connection); }
    fn endStream(*_, close_connection: bool) { uws_h2_res_end_stream(_, close_connection); }
    fn endSendFile(*_, write_offset: u64, close_connection: bool) { uws_h2_res_end_sendfile(_, write_offset, close_connection); }
    fn closeIfDoneAndMarked(*_) { * = _; }
    fn write(*_, data: string): WriteResult {
        let len: usize = data.len;
        return if (uws_h2_res_write(_, data.ptr, &len)) WriteResult{ want_more: len } else WriteResult{ backpressure: len };
    }
    fn tryWriteBody(*_, data: string, is_first: bool): usize {
        * = is_first;
        * = _.write(data);
        return data.len;
    }
    fn spillBody(*_, data: string) { * = _.write(data); }
    fn writeStatus(*_, status: string) { uws_h2_res_write_status(_, status.ptr, status.len); }
    fn writeHeader(*_, key: string, value: string) { uws_h2_res_write_header(_, key.ptr, key.len, value.ptr, value.len); }
    fn writeHeaderInt(*_, key: string, value: u64) { uws_h2_res_write_header_int(_, key.ptr, key.len, value); }
    fn writeInformational(*_, data: string) { * = _; * = data; }
    fn writeMark(*_) { uws_h2_res_write_mark(_); }
    fn markWroteContentLengthHeader(*_) { uws_h2_res_mark_wrote_content_length_header(_); }
    fn writeContinue(*_) { uws_h2_res_write_continue(_); }
    fn flushHeaders(*_, immediate: bool) { uws_h2_res_flush_headers(_, immediate); }
    fn pause(*_) { uws_h2_res_pause(_); }
    fn @"resume"(*_) { uws_h2_res_resume(_); }
    fn timeout(*_, seconds: u8) { uws_h2_res_timeout(_, seconds); }
    fn resetTimeout(*_) { uws_h2_res_reset_timeout(_); }
    fn getWriteOffset(*_): u64 { return uws_h2_res_get_write_offset(_); }
    fn overrideWriteOffset(*_, off: u64) { uws_h2_res_override_write_offset(_, off); }
    fn getBufferedAmount(*_): u64 { return uws_h2_res_get_buffered_amount(_); }
    fn hasResponded(*_): bool { return uws_h2_res_has_responded(_); }
    fn state(*_): State { return uws_h2_res_state(_); }
    fn shouldCloseConnection(*_): bool { return _.state().isHttpConnectionClose(); }
    fn isClosed(*_): bool { return uws_h2_res_is_closed(_); }
    fn requestBodyEnded(*_): bool { return uws_h2_res_request_body_ended(_); }
    fn growRequestWindow(*_) { uws_h2_res_grow_request_window(_); }
    fn isCorked(*_): bool { * = _; return false; }
    fn uncork(*_) { * = _; }
    fn isConnectRequest(*_): bool { * = _; return false; }
    fn prepareForSendfile(*_) { * = _; }
    fn markNeedsMore(*_) { * = _; }
    fn getSocketData(*_): *!? { return uws_h2_res_get_socket_data(_); }
    fn socketPtr(*_): *! { return uws_h2_res_socket(_); }
    fn getRemoteSocketInfo(*_): bun.uws.SocketAddress? {
        let addr = bun.uws.SocketAddress{ ip: undefined, port: undefined, is_ipv6: undefined };
        let ip_ptr: [*]const u8! = undefined;
        const len = uws_h2_res_get_remote_address_info(_, &ip_ptr, &addr.port, &addr.is_ipv6);
        if (len == 0) return null;
        unsafe { addr.ip = ip_ptr[0..len]; }
        return addr;
    }

    fn forceClose(*_) { uws_h2_res_force_close(_); }
    fn onWritable(*_, ud: auto, comptime handler: auto) {
        unsafe { uws_h2_res_on_writable(_, H2OnWritableWrap(handler).cb, @ptrCast(ud)); }
    }
    fn clearOnWritable(*_) { uws_h2_res_clear_on_writable(_); }
    fn onAborted(*_, ud: auto, comptime handler: auto) {
        unsafe { uws_h2_res_on_aborted(_, H2ResponseCbWrap(handler).cb, @ptrCast(ud)); }
    }
    fn clearAborted(*_) { uws_h2_res_on_aborted(_, null, null); }
    fn onTimeout(*_, ud: auto, comptime handler: auto) {
        unsafe { uws_h2_res_on_timeout(_, H2ResponseCbWrap(handler).cb, @ptrCast(ud)); }
    }
    fn clearTimeout(*_) { uws_h2_res_on_timeout(_, null, null); }
    fn onData(*_, ud: auto, comptime handler: auto) {
        unsafe { uws_h2_res_on_data(_, H2OnDataWrap(handler).cb, @ptrCast(ud)); }
    }
    fn clearOnData(*_) { uws_h2_res_on_data(_, null, null); }

    fn corked(*_, comptime handler: auto, args: auto) {
        const __unused_self = _; * = __unused_self;
        @call(.auto, handler, args);
    }
    fn runCorkedWithType(*_, ud: auto, comptime handler: auto) {
        unsafe { uws_h2_res_cork(_, @ptrCast(ud), H2CorkWrap(handler).cb); }
    }
}

export @opaque struct App {
    static fn create(ssl: bool, parent: *!, allow_http1: bool, idle_timeout_s: u32, max_request_body_size: u64): (*App)? {
        return uws_h2_create_app(if (ssl) 1 else 0, parent, allow_http1, idle_timeout_s, max_request_body_size);
    }

    fn destroy(*_) { uws_h2_app_destroy(_); }
    fn onScheduleDrain(*_, cb: ScheduleDrainHandler, ud: *!?) { uws_h2_app_on_schedule_drain(_, cb, ud); }
    fn drain(*_): bool { return uws_h2_app_drain(_); }
    fn clearRoutes(*_) { uws_h2_app_clear_routes(_); }

    fn route(*_, comptime f: auto, pattern: string, ud: auto, comptime handler: auto) {
        unsafe { f(_, pattern.ptr, pattern.len, H2RouteWrap(handler).cb, @ptrCast(ud)); }
    }

    fn get(*_, p: string, ud: auto, comptime h: auto) { _.route(uws_h2_app_get, p, ud, h); }
    fn post(*_, p: string, ud: auto, comptime h: auto) { _.route(uws_h2_app_post, p, ud, h); }
    fn put(*_, p: string, ud: auto, comptime h: auto) { _.route(uws_h2_app_put, p, ud, h); }
    fn delete(*_, p: string, ud: auto, comptime h: auto) { _.route(uws_h2_app_delete, p, ud, h); }
    fn patch(*_, p: string, ud: auto, comptime h: auto) { _.route(uws_h2_app_patch, p, ud, h); }
    fn head(*_, p: string, ud: auto, comptime h: auto) { _.route(uws_h2_app_head, p, ud, h); }
    fn options(*_, p: string, ud: auto, comptime h: auto) { _.route(uws_h2_app_options, p, ud, h); }
    fn any(*_, p: string, ud: auto, comptime h: auto) { _.route(uws_h2_app_any, p, ud, h); }

    fn method(*_, m: bun.http.Method, p: string, ud: auto, comptime h: auto) {
        switch (m) {
            .GET => _.get(p, ud, h),
            .POST => _.post(p, ud, h),
            .PUT => _.put(p, ud, h),
            .DELETE => _.delete(p, ud, h),
            .PATCH => _.patch(p, ud, h),
            .OPTIONS => _.options(p, ud, h),
            .HEAD => _.head(p, ud, h),
            .CONNECT => _.route(uws_h2_app_connect, p, ud, h),
            .TRACE => _.route(uws_h2_app_trace, p, ud, h),
            else => {},
        }
    }
}
