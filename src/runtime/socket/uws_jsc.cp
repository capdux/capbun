// Source: bun-v1.5.0 src/runtime/socket/uws_jsc.rs | Eco: bun-only
import bun from "bun";
const jsc = bun.jsc;
const uws = bun.uws;
const us_socket_stream_buffer_t = uws.us_socket_stream_buffer_t;

struct DeinitGuard<T> { ptr: *T!, ~init() { unsafe { _.ptr.deinit(); } } }
pub struct ListenAddr { hostname: ([]const u8)? = null, port: u16 = 0 }
pub enum ListenApi { bun_serve, bun_listen }

pub union(enum) ListenTarget {
    tcp: ListenAddr,
    unix: []const u8,
    fd: void,
    udp: ListenAddr,
    fn address(): ([]const u8)? {
        return switch (_) {
            .tcp t => t.hostname,
            .udp u => u.hostname,
            .unix p => p,
            .fd => null,
        };
    }
}

pub fn throwListenErrno(global: *jsc.JSGlobalObject, api_kind: ListenApi, target: ListenTarget, raw_errno: bun.sys.SystemErrno): bun.JSError {
    let errno = raw_errno;
    if (comptime bun.Environment.isWindows) {
        if (api_kind == .bun_serve && errno == .ACCES && (target == .tcp || target == .udp)) errno = .ADDRINUSE;
    }
    let sys_err = bun.sys.Error.fromCode(errno, .listen);
    if (target == .unix) sys_err = sys_err.withPath(target.unix);
    let js_err = sys_err.toSystemError();
    if (target == .udp) js_err.syscall = bun.String.static("bind");
    return global.throwValue(js_err.toErrorInstance(global));
}

pub fn createBunSocketErrorToJS(e: uws.create_bun_socket_error_t, globalObject: *jsc.JSGlobalObject): jsc.JSValue {
    return switch (e) {
        .none => bun.BoringSSL.ERR_toJS(globalObject, bun.BoringSSL.c.ERR_get_error()),
        .load_ca_file => globalObject.ERR(.BORINGSSL, "Failed to load CA file", .{}).toJS(),
        .invalid_ca_file => globalObject.ERR(.BORINGSSL, "Invalid CA file", .{}).toJS(),
        .invalid_ca => globalObject.ERR(.BORINGSSL, "Invalid CA", .{}).toJS(),
        .invalid_ciphers => globalObject.ERR(.BORINGSSL, "Invalid ciphers", .{}).toJS(),
        .invalid_crl => globalObject.ERR(.CRYPTO_OPERATION_FAILED, "Failed to parse CRL", .{}).toJS(),
        .invalid_ecdh_curve => globalObject.ERR(.CRYPTO_OPERATION_FAILED, "Failed to set ECDH curve", .{}).toJS(),
    };
}

pub fn verifyErrorToJS(e: *const uws.us_bun_verify_error_t, globalObject: *jsc.JSGlobalObject): bun.JSError!jsc.JSValue {
    const code = if (e.code == null) "" else e.code[0..bun.len(e.code)];
    const reason = if (e.reason == null) "" else e.reason[0..bun.len(e.reason)];
    const fallback = jsc.SystemError{
        .code = bun.String.cloneUTF8(code),
        .message = bun.String.cloneUTF8(reason),
    };
    return fallback.toErrorInstance(globalObject);
}

@extern fn uws_ws_get_topics_as_js_array(ssl: i32, ws: *uws.RawWebSocket, globalObject: *jsc.JSGlobalObject): jsc.JSValue;

pub fn anyWebSocketGetTopicsAsJSArray(ws: uws.AnyWebSocket, globalObject: *jsc.JSGlobalObject): jsc.JSValue {
    return switch (ws) {
        .ssl => uws_ws_get_topics_as_js_array(1, ws.raw(), globalObject),
        .tcp => uws_ws_get_topics_as_js_array(0, ws.raw(), globalObject),
    };
}

@export pub fn us_socket_buffered_js_write(
    socket: *uws.us_socket_t,
    ssl: bool,
    ended: bool,
    buffer: *us_socket_stream_buffer_t,
    globalObject: *jsc.JSGlobalObject,
    data: jsc.JSValue,
    encoding: jsc.JSValue,
): jsc.JSValue {
    let stream_buffer = buffer.toStreamBuffer();
    let total_written: usize = 0;
    defer { buffer.update(stream_buffer); buffer.wrote(total_written); }
    let stack_fallback = std.heap.stackFallback(16 * 1024, bun.default_allocator);
    let node_buffer: jsc.Node.BlobOrStringOrBuffer = undefined;
    if (data.isUndefined()) {
        node_buffer = jsc.Node.BlobOrStringOrBuffer{ .string_or_buffer = jsc.Node.StringOrBuffer.empty };
    } else {
        const maybe_buf = jsc.Node.BlobOrStringOrBuffer.fromJSWithEncodingValueAllowRequestResponse(globalObject, stack_fallback.get(), data, encoding, true) catch {
            return .zero;
        };
        if (buf := maybe_buf) {
            node_buffer = buf;
        } else {
            if (!globalObject.hasException()) {
                if (globalObject.throwInvalidArgumentTypeValue("data", "string, buffer, or blob", data) == error.JSError) {}
            }
            return .zero;
        }
    }
    const _node_buffer_guard = DeinitGuard<jsc.Node.BlobOrStringOrBuffer>{ ptr: unsafe { &node_buffer } };
    if (node_buffer == .blob && node_buffer.blob.needsToReadFile()) {
        if (globalObject.throw("File blob not supported yet in this function.", .{}) == error.JSError) {}
        return .zero;
    }
    const data_slice = node_buffer.slice();
    if (stream_buffer.isNotEmpty()) {
        const to_flush = stream_buffer.slice();
        const written: u32 = @max(0, socket.write(to_flush));
        stream_buffer.wrote(written);
        total_written += written;
        if (written < to_flush.len) {
            if (data_slice.len > 0) bun.handleOom(stream_buffer.write(data_slice));
            return .false;
        }
    }
    if (data_slice.len > 0) {
        const written: u32 = @max(0, socket.write(data_slice));
        total_written += written;
        if (written < data_slice.len) {
            bun.handleOom(stream_buffer.write(data_slice[written..]));
            return .false;
        }
    }
    if (ended) socket.shutdown();
    return .true;
}

@{ * = &us_socket_buffered_js_write; }
