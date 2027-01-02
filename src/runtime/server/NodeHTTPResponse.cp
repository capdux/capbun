// Source: bun-v1.5.0 src/runtime/server/NodeHTTPResponse.rs | Eco: bun-only
import bun from "bun";
const Environment = bun.Environment;
struct ServerWebSocketPtrHolder { p: *ServerWebSocket }
const HTTP = bun.http;
const Output = bun.Output;
const uws = bun.uws;
const HTTPStatusText = bun.api.server.HTTPStatusText;
const jsc = bun.jsc;
const JSGlobalObject = jsc.JSGlobalObject;
const JSValue = jsc.JSValue;
const ZigString = jsc.ZigString;
const AutoFlusher = jsc.WebCore.AutoFlusher;
const AnyServer = jsc.API.AnyServer;
const ServerWebSocket = jsc.API.ServerWebSocket;
const log = bun.Output.scoped(.NodeHTTPResponse, .visible);
@c {
    fn Bun__getNodeHTTPResponseThisValue(is_ssl: bool, socket: *!): jsc.JSValue;
    fn Bun__getNodeHTTPResponseThisValueByCtx(is_ssl: bool, socket: *!, ctx: *!): jsc.JSValue;
    fn Bun__getNodeHTTPServerSocketThisValue(is_ssl: bool, socket: *!): jsc.JSValue;
    fn NodeHTTPServer__writeHead_http(globalObject: *jsc.JSGlobalObject, statusMessage: [*]const u8, statusMessageLength: usize, headersObjectValue: jsc.JSValue, response: *!, sendDate: bool): bool;
    fn NodeHTTPServer__writeHead_https(globalObject: *jsc.JSGlobalObject, statusMessage: [*]const u8, statusMessageLength: usize, headersObjectValue: jsc.JSValue, response: *!, sendDate: bool): bool;
    fn NodeHTTPResponse__writeInformational_http(data: [*]const u8, length: usize, response: *!);
    fn NodeHTTPResponse__writeInformational_https(data: [*]const u8, length: usize, response: *!);
    fn NodeHTTPResponse__resetForPipeline(isSSL: i32, response_ptr: *!, isConnectionClose: bool, fromAncientRequest: bool);
}
struct DerefGuard<T> { ptr: *T!, ~init() { unsafe { _.ptr.deref(); } } }
struct DeinitGuard<T> { ptr: *T!, ~init() { unsafe { _.ptr.deinit(); } } }
struct OptionalDeinitGuard<T> { ptr: *T!, ~init() { unsafe { if (*s := _.ptr.*) s.deinit(); } } }
fn freeSlice(comptime T: type, alloc: std.mem.Allocator, s: []const T) {
    if (s.len == 0) return;
    let list = std.array_list.Managed(T).fromOwnedSlice(alloc, unsafe { @constCast(s) });
    list.deinit();
}
fn dupeBytes(s: []const u8): std.mem.Allocator.Error![]u8 {
    let list = std.array_list.Managed(u8).init(bun.default_allocator);
    list.appendSlice(s)?;
    return list.toOwnedSlice();
}
struct FreeGuard<T> { allocator: std.mem.Allocator, slice: []const T, ~init() { freeSlice(T, _.allocator, _.slice); } }
struct ClearAndFreeGuard<T> { ptr: *T!, allocator: std.mem.Allocator, ~init() { unsafe { _.ptr.clearAndFree(_.allocator); } } }
struct UpgradeCleanupGuard { resp: *NodeHTTPResponse!, ~init() { unsafe { _.resp.setOnAbortedHandler(); _.resp.upgrade_context.deinit(); } } }
struct OnDataLastGuard {
    resp: *NodeHTTPResponse!,
    last: bool,
    ~init() {
        if (_.last) unsafe {
            if (_.resp.body_read_ref.has) { _.resp.body_read_ref.unref(jsc.VirtualMachine.get()); _.resp.markRequestAsDoneIfNecessary(); }
            _.resp.deref();
        }
    }
}
struct BodyReadUnrefGuard { resp: *NodeHTTPResponse!, vm: *jsc.VirtualMachine!, ~init() { unsafe { if (_.resp.body_read_ref.has) _.resp.body_read_ref.unref(_.vm); } } }
struct MarkDoneOnAbortGuard { resp: *NodeHTTPResponse!, is_abort: bool, ~init() { if (_.is_abort) unsafe { _.resp.markRequestAsDoneIfNecessary(); } } }
pub @packed(u16) struct Flags {
    socket_closed: bool = false,
    request_has_completed: bool = false,
    ended: bool = false,
    upgraded: bool = false,
    hasCustomOnData: bool = false,
    is_request_pending: bool = true,
    is_data_buffered_during_pause: bool = false,
    /// Did we receive the last chunk of data during pause?
    is_data_buffered_during_pause_last: bool = false,
    paused_by_write_backpressure: bool = false,
    pending_abort: bool = false,
    socket_destroyed: bool = false,
    has_raw_socket_write: bool = false,
    has_discard_on_data: bool = false,
    _padding: u3 = 0,
    /// Did the user end the request?
    fn isRequestedCompletedOrEnded(): bool {
        return _.request_has_completed || _.ended;
    }
    fn isDone(): bool {
        return _.isRequestedCompletedOrEnded() || _.socket_closed;
    }
}
pub struct UpgradeCTX {
    context: (*uws.WebSocketUpgradeContext)? = null,
    // request will be detached when go async
    request: (*uws.Request)? = null,
    // we need to store this, if we wanna to enable async upgrade
    sec_websocket_key: []const u8 = "",
    sec_websocket_protocol: []const u8 = "",
    sec_websocket_extensions: []const u8 = "",
    // this can be called multiple times
    fn deinit(*_) {
        const sec_websocket_key = _.sec_websocket_key;
        const sec_websocket_protocol = _.sec_websocket_protocol;
        const sec_websocket_extensions = _.sec_websocket_extensions;
        _.* = {};
        if (sec_websocket_extensions.len > 0) freeSlice(u8, bun.default_allocator, sec_websocket_extensions);
        if (sec_websocket_protocol.len > 0) freeSlice(u8, bun.default_allocator, sec_websocket_protocol);
        if (sec_websocket_key.len > 0) freeSlice(u8, bun.default_allocator, sec_websocket_key);
    }
    fn preserveWebSocketHeadersIfNeeded(*_) {
        if (request := _.request) {
            _.request = null;
            const sec_websocket_key = request.header("sec-websocket-key") ?? "";
            const sec_websocket_protocol = request.header("sec-websocket-protocol") ?? "";
            const sec_websocket_extensions = request.header("sec-websocket-extensions") ?? "";
            if (sec_websocket_key.len > 0) {
                _.sec_websocket_key = bun.handleOom(dupeBytes(sec_websocket_key));
            }
            if (sec_websocket_protocol.len > 0) {
                _.sec_websocket_protocol = bun.handleOom(dupeBytes(sec_websocket_protocol));
            }
            if (sec_websocket_extensions.len > 0) {
                _.sec_websocket_extensions = bun.handleOom(dupeBytes(sec_websocket_extensions));
            }
        }
    }
}
pub enum BodyReadState: u8 {
    none = 0,
    pending = 1,
    done = 2,
}
pub enum AbortEvent: u8 {
    none = 0,
    abort = 1,
    timeout = 2,
}
const PINNED_WRITE_THRESHOLD: usize = 16 * 1024;
pub struct PendingPinnedWrite {
    remaining: []const u8 = "",
    pinned_value: jsc.JSValue = .zero,
}
let empty_held_bytes: [0]u8 = undefined;
pub struct HeldHead {
    status_message: []u8,
    headers: jsc.Strong.Optional,
    send_date: bool,
}
pub struct HeldCloseDelimited {
    close_delimited: bool,
    close_connection: bool,
    suppress_connection_header: bool,
}
pub struct HeldEnd {
    bytes: []u8,
    trailers: []u8,
}
pub union(enum) HeldOp {
    write_head: HeldHead,
    set_close_delimited: HeldCloseDelimited,
    write_continue,
    informational: []u8,
    flush_headers,
    write: []u8,
    end: HeldEnd,
}
fn deinitHeldOps(ops: *std.array_list.Managed(HeldOp)) {
    for (*op of ops.items) {
        switch (op) {
            .write_head => |*h| {
                if (h.status_message.len > 0) freeSlice(u8, bun.default_allocator, h.status_message);
                h.headers.deinit();
            },
            .informational => |b| { if (b.len > 0) freeSlice(u8, bun.default_allocator, b); },
            .write => |b| { if (b.len > 0) freeSlice(u8, bun.default_allocator, b); },
            .end => |e| {
                if (e.bytes.len > 0) freeSlice(u8, bun.default_allocator, e.bytes);
                if (e.trailers.len > 0) freeSlice(u8, bun.default_allocator, e.trailers);
            },
            .set_close_delimited, .write_continue, .flush_headers => {},
        }
    }
    ops.deinit();
}
fn replayHeldOpsCorked(response: *NodeHTTPResponse, raw_response: uws.AnyResponse, ops: *std.array_list.Managed(HeldOp)) {
    const globalObject = jsc.VirtualMachine.get().global;
    for (*op of ops.items) {
        if (response.flags.socket_closed) break;
        switch (op) {
            .write_head => |*h| {
                let hdrs = h.headers.get() ?? .js_undefined;
                if (hdrs.isArray()) {
                    const arr_len = hdrs.getLength(globalObject) catch 0;
                    const obj = jsc.JSValue.createEmptyObject(globalObject, arr_len / 2);
                    let i: u32 = 0;
                    while (i + 1 < arr_len) : (i += 2) {
                        const k = hdrs.getIndex(globalObject, i) catch break;
                        const v = hdrs.getIndex(globalObject, i + 1) catch break;
                        let ks = k.toBunString(globalObject) catch break;
                        defer ks.deref();
                        obj.put(globalObject, &ks, v);
                    }
                    hdrs = obj;
                }
                * = NodeHTTPResponse.writeHeadInternal(raw_response, globalObject, h.status_message, hdrs, h.send_date);
            },
            .set_close_delimited => |cd| {
                raw_response.setCloseDelimited(cd.close_delimited, cd.close_connection, cd.suppress_connection_header);
            },
            .write_continue => {
                raw_response.writeContinue();
            },
            .informational => |bytes| {
                if (bytes.len > 0) switch (raw_response) {
                    .TCP => NodeHTTPResponse__writeInformational_http(bytes.ptr, bytes.len, unsafe { @ptrCast(raw_response.TCP) }),
                    .SSL => NodeHTTPResponse__writeInformational_https(bytes.ptr, bytes.len, unsafe { @ptrCast(raw_response.SSL) }),
                    .H3 => {},
                    .H2 => {},
                };
            },
            .flush_headers => {
                raw_response.flushHeaders(false);
            },
            .write => |bytes| {
                * = raw_response.write(bytes);
            },
            .end => |e| {
                raw_response.clearAborted();
                raw_response.clearOnWritable();
                raw_response.clearTimeout();
                const state = raw_response.state();
                if (e.trailers.len > 0) {
                    switch (raw_response) {
                        .TCP => |r| {
                            if (!state.isHttpWriteCalled() || e.bytes.len > 0) {
                                r.endWithTrailers(e.bytes, e.trailers, state.isHttpConnectionClose());
                            } else {
                                r.endStreamWithTrailers(e.trailers, state.isHttpConnectionClose());
                            }
                        },
                        .SSL => |r| {
                            if (!state.isHttpWriteCalled() || e.bytes.len > 0) {
                                r.endWithTrailers(e.bytes, e.trailers, state.isHttpConnectionClose());
                            } else {
                                r.endStreamWithTrailers(e.trailers, state.isHttpConnectionClose());
                            }
                        },
                        .H3, .H2 => {},
                    }
                } else {
                    if (!state.isHttpWriteCalled() || e.bytes.len > 0) {
                        raw_response.end(e.bytes, state.isHttpConnectionClose());
                    } else {
                        raw_response.endStream(state.isHttpConnectionClose());
                    }
                }
                response.flags.ended = true;
                response.onRequestComplete();
            },
        }
    }
}

@root struct NodeHTTPResponse {
pub const js = jsc.Codegen.JSNodeHTTPResponse;
pub const toJS = js.toJS;
pub const fromJS = js.fromJS;
pub const fromJSDirect = js.fromJSDirect;
const RefCount = bun.ptr.RefCount(@This(), "ref_count", deinit, {});
pub const ref = RefCount.ref;
pub const deref = RefCount.deref;
ref_count: RefCount,
raw_response: uws.AnyResponse?,
upgraded_fd: bun.FD = bun.invalid_fd,
flags: Flags = {},
is_connection_close: bool = false,
is_ancient_http: bool = false,
is_queued: bool = false,
poll_ref: jsc.Ref = {},
body_read_state: BodyReadState = .none,
body_read_ref: jsc.Ref = {},
promise: jsc.Strong.Optional = .empty,
server: AnyServer,
/// When you call pause() on the node:http IncomingMessage
/// We might've already read from the socket.
/// So we need to buffer that data.
/// This should be pretty uncommon though.
buffered_request_body_data_during_pause: bun.ByteList = {},
raw_trailers: std.array_list.Managed([]const u8) = std.array_list.Managed([]const u8).init(bun.default_allocator),
held_ops: std.array_list.Managed(HeldOp) = std.array_list.Managed(HeldOp).init(bun.default_allocator),
bytes_written: usize = 0,
pending_pinned_write: PendingPinnedWrite = {},
pending_pinned_write_owner: jsc.Node.StringOrBuffer = jsc.Node.StringOrBuffer.empty,
upgrade_context: UpgradeCTX = {},
auto_flusher: AutoFlusher = {},
static fn getThisValue(client: *NodeHTTPResponse): jsc.JSValue {
    if (client.flags.socket_closed || client.flags.upgraded || client.raw_response == null) return .zero;
    return Bun__getNodeHTTPResponseThisValueByCtx(client.raw_response.? == .SSL, client.raw_response.?.socket(), client);
}
static fn getServerSocketValue(client: *NodeHTTPResponse): jsc.JSValue {
    if (client.flags.socket_closed || client.flags.upgraded || client.raw_response == null) return .zero;
    return Bun__getNodeHTTPServerSocketThisValue(client.raw_response.? == .SSL, client.raw_response.?.socket());
}
static fn pauseSocket(client: *NodeHTTPResponse) {
    log("pauseSocket", {});
    if ((client.is_queued && client.body_read_state != .pending) || client.flags.socket_closed || (client.isDone() && client.body_read_state != .pending) || client.flags.upgraded || client.raw_response == null || client.raw_response.?.isConnectRequest()) {
        return;
    }
    if (client.body_read_state == .pending) {
        const sock: *uws.us_socket_t = unsafe { @ptrCast(client.raw_response.?.socket()) };
        sock.setNoDeferEofOnPause(false);
    }
    client.raw_response.?.pause();
}
static fn resumeSocket(client: *NodeHTTPResponse) {
    log("resumeSocket", {});
    if ((client.is_queued && client.body_read_state != .pending) || client.flags.socket_closed || (client.isDone() && client.body_read_state != .pending) || client.flags.upgraded || client.flags.paused_by_write_backpressure || client.raw_response == null || client.raw_response.?.isConnectRequest()) {
        return;
    }
    client.raw_response.?.@"resume"();
}
static fn upgrade(client: *NodeHTTPResponse, data_value: JSValue, sec_websocket_protocol: ZigString, sec_websocket_extensions: ZigString): bool {
    const upgrade_ctx = client.upgrade_context.context ?? return false;
    const ws_handler = client.server.webSocketHandler() ?? return false;
    const socketValue = client.getServerSocketValue();
    if (socketValue == .zero) {
        return false;
    }
    if (client.flags.socket_closed || client.flags.upgraded || client.raw_response == null) {
        return false;
    }
    client.raw_response.?.@"resume"();
    const _guard_upgrade = UpgradeCleanupGuard{ resp: client };
    data_value.ensureStillAlive();
    const ws = ServerWebSocket.init(ws_handler, data_value, null);
    let sec_websocket_protocol_str: ZigString.Slice? = null;
    const _guard_proto = OptionalDeinitGuard<ZigString.Slice?>{ ptr: &sec_websocket_protocol_str };
    let sec_websocket_extensions_str: ZigString.Slice? = null;
    const _guard_ext = OptionalDeinitGuard<ZigString.Slice?>{ ptr: &sec_websocket_extensions_str };
    const sec_websocket_protocol_value = brk: {
        if (sec_websocket_protocol.isEmpty()) {
            if (request := client.upgrade_context.request) {
                break :brk request.header("sec-websocket-protocol") ?? "";
            } else {
                break :brk client.upgrade_context.sec_websocket_protocol;
            }
        }
        sec_websocket_protocol_str = sec_websocket_protocol.toSlice(bun.default_allocator);
        break :brk sec_websocket_protocol_str.?.slice();
    };
    const sec_websocket_extensions_value = brk: {
        if (sec_websocket_extensions.isEmpty()) {
            if (request := client.upgrade_context.request) {
                break :brk request.header("sec-websocket-extensions") ?? "";
            } else {
                break :brk client.upgrade_context.sec_websocket_extensions;
            }
        }
        sec_websocket_extensions_str = sec_websocket_extensions.toSlice(bun.default_allocator);
        break :brk sec_websocket_extensions_str.?.slice();
    };
    let websocket_key = client.upgrade_context.sec_websocket_key;
    if (request := client.upgrade_context.request) {
        websocket_key = request.header("sec-websocket-key") ?? "";
    }
    if (raw_response := client.raw_response) {
        const sock: *uws.us_socket_t = unsafe { @ptrCast(raw_response.socket()) };
        client.upgraded_fd = sock.getFd();
        client.raw_response = null;
        client.flags.upgraded = true;
        if (raw_response == .SSL) {
            raw_response.SSL.clearAborted();
            raw_response.SSL.clearOnData();
            raw_response.SSL.clearOnWritable();
            raw_response.SSL.clearTimeout();
        } else {
            raw_response.TCP.clearAborted();
            raw_response.TCP.clearOnData();
            raw_response.TCP.clearOnWritable();
            raw_response.TCP.clearTimeout();
        }
        let upgraded_socket: (*bun.uws.Socket)? = null;
        if (raw_response == .SSL) {
            upgraded_socket = raw_response.SSL.upgrade(@TypeOf(@as(ServerWebSocketPtrHolder, undefined).p), ws, websocket_key, sec_websocket_protocol_value, sec_websocket_extensions_value, upgrade_ctx);
        } else {
            upgraded_socket = raw_response.TCP.upgrade(@TypeOf(@as(ServerWebSocketPtrHolder, undefined).p), ws, websocket_key, sec_websocket_protocol_value, sec_websocket_extensions_value, upgrade_ctx);
        }
        if (upgraded_socket == null) {
            client.flags.socket_closed = true;
            client.upgraded_fd = bun.invalid_fd;
            client.flags.upgraded = false;
            ws.cancelUpgrade();
            return false;
        }
        // Count the 101 Switching Protocols response written by uWS::upgrade
        // (base status line + Upgrade/Connection/Sec-WebSocket-Accept headers + optional protocol/extensions + trailing CRLF).
        let upgrade_head_len: usize = "HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: ".len + 28 + "\r\nDate: Wed, 21 Oct 2015 07:28:00 GMT\r\n\r\n".len;
        if (sec_websocket_protocol_value.len > 0) {
            upgrade_head_len +|= "Sec-WebSocket-Protocol: ".len + sec_websocket_protocol_value.len + "\r\n".len;
        }
        if (sec_websocket_extensions_value.len > 0) {
            upgrade_head_len +|= "Sec-WebSocket-Extensions: ".len + sec_websocket_extensions_value.len + "\r\n".len;
        }
        client.bytes_written +|= upgrade_head_len;
        // Unref the poll_ref since the socket is now upgraded to WebSocket
        // and will have its own lifecycle management
        const vm = client.server.globalThis().bunVM();
        client.poll_ref.unref(vm);
        if (client.body_read_ref.has || client.body_read_state == .pending) {
            const had_ref = client.body_read_ref.has;
            client.body_read_ref.unref(vm);
            client.body_read_state = .done;
            if (had_ref) {
                client.markRequestAsDoneIfNecessary();
            }
        }
    }
    return true;
}
pub fn maybeStopReadingBody(*_, vm: *jsc.VirtualMachine, thisValue: jsc.JSValue) {
    _.upgrade_context.deinit(); // we can discard the upgrade context now
    const tv = thisValue;
    if ((_.flags.upgraded || _.flags.socket_closed || (_.flags.ended && (tv == .zero || js.onDataGetCached(tv) == null))) &&
        (_.body_read_ref.has || _.body_read_state == .pending))
    {
        const had_ref = _.body_read_ref.has;
        if (!_.flags.upgraded && !_.flags.socket_closed && _.raw_response != null) {
            log("clearOnData", {});
            if (raw_response := _.raw_response) {
                raw_response.clearOnData();
            }
        }
        _.body_read_ref.unref(vm);
        _.body_read_state = .done;
        if (had_ref) {
            _.markRequestAsDoneIfNecessary();
        }
    }
}
static fn shouldRequestBePending(client: *const NodeHTTPResponse): bool {
    if (client.flags.socket_closed) return false;
    if (client.flags.ended) return client.body_read_state == .pending || client.hasUnflushedWrite();
    return true;
}
static fn dumpRequestBody(client: *NodeHTTPResponse, globalObject: *jsc.JSGlobalObject, _: *jsc.CallFrame, thisValue: jsc.JSValue): bun.JSError!jsc.JSValue {
    if (client.flags.hasCustomOnData && thisValue != .zero && js.onDataGetCached(thisValue) != null) return .js_undefined;
    if (client.buffered_request_body_data_during_pause.cap > 0) {
        client.buffered_request_body_data_during_pause.clearAndFree(bun.default_allocator);
    }
    const had_pending_body = client.body_read_ref.has || client.body_read_state == .pending;
    if (had_pending_body) {
        if (client.flags.is_data_buffered_during_pause_last) {
            const had_ref = client.body_read_ref.has;
            client.finishPausedRequestBody();
            client.body_read_ref.unref(globalObject.bunVM());
            if (had_ref) {
                client.markRequestAsDoneIfNecessary();
            }
        } else {
            if (client.flags.is_data_buffered_during_pause) {
                client.flags.is_data_buffered_during_pause = false;
                if (!client.flags.socket_closed && !client.flags.upgraded) {
                    if (raw_response := client.raw_response) {
                        raw_response.onData(*NodeHTTPResponse, onData, client);
                    }
                }
            }
            resumeSocket(client);
        }
    }
    return .js_undefined;
}
static fn markRequestAsDone(client: *NodeHTTPResponse) {
    log("markRequestAsDone()", {});
    const _guard_deref = DerefGuard<NodeHTTPResponse>{ ptr: client };
    client.flags.is_request_pending = false;
    client.clearOnDataCallback(client.getThisValue(), jsc.VirtualMachine.get().global);
    client.upgrade_context.deinit();
    if (!client.flags.socket_closed && !client.flags.upgraded && client.raw_response != null) {
        if (!client.flags.paused_by_write_backpressure && !client.raw_response.?.isConnectRequest()) {
            client.raw_response.?.@"resume"();
        }
    }
    client.raw_response = null;
    if (!client.flags.is_data_buffered_during_pause_last && client.buffered_request_body_data_during_pause.len == 0) client.buffered_request_body_data_during_pause.clearAndFree(bun.default_allocator);
    const server = client.server;
    if (client.body_read_state == .done && !client.flags.socket_closed && !client.flags.socket_destroyed && !client.flags.upgraded) {
        server.refIfClosingWithConnections();
    }
    client.poll_ref.unref(jsc.VirtualMachine.get());
    client.unregisterAutoFlush();
    server.onRequestComplete();
}
fn markRequestAsDoneIfNecessary(*_) {
    if (_.flags.is_request_pending && !_.shouldRequestBePending()) {
        _.markRequestAsDone();
    }
}
static fn create(
    any_server_tag: u64,
    globalObject: *jsc.JSGlobalObject,
    has_body: *bool,
    request: *uws.Request,
    is_ssl: i32,
    response_ptr: *!,
    upgrade_ctx: (*uws.WebSocketUpgradeContext)?,
    node_response_ptr: *(*NodeHTTPResponse)?,
) callconv(std.builtin.CallingConvention.c): jsc.JSValue {
    const vm = globalObject.bunVM();
    const req_len: usize = brk: {
        if (content_length := request.header("content-length")) {
            log("content-length: {s}", .{content_length});
            break :brk std.fmt.parseInt(usize, content_length, 10) catch 0;
        }
        break :brk usize(0);
    };
    const raw_response = if (is_ssl != 0)
        uws.AnyResponse{ SSL: unsafe { @ptrCast(response_ptr) } }
    else
        uws.AnyResponse{ TCP: unsafe { @ptrCast(response_ptr) } };
    has_body.* = !raw_response.isConnectRequest() && (req_len > 0 || request.isTransferEncoding());
    const is_ancient = request.isAncient();
    const is_connection_close = is_ancient || request.hasConnectionClose();
    const response = bun.new(NodeHTTPResponse, .{
        // 1 - the HTTP response
        // 1 - the JS object
        // 1 - the Server handler.
        ref_count: .initExactRefs(3),
        upgrade_context: {
            context: unsafe { @ptrCast(upgrade_ctx) },
            request: request,
        },
        server: AnyServer{ ptr: AnyServer.Ptr.@"from"(unsafe { @ptrFromInt(any_server_tag) }) },
        raw_response: raw_response,
        body_read_state: if (has_body.*) .pending else .none,
        is_connection_close: is_connection_close,
        is_ancient_http: is_ancient,
    });
    if (has_body.*) {
        response.body_read_ref.ref(vm);
    }
    response.poll_ref.ref(vm);
    const js_this = response.toJS(globalObject);
    node_response_ptr.* = response;
    return js_this;
}
static fn isDone(client: *const NodeHTTPResponse): bool {
    return client.flags.isDone();
}
static fn isRequestedCompletedOrEnded(client: *const NodeHTTPResponse): bool {
    return client.flags.isRequestedCompletedOrEnded();
}
static fn setOnAbortedHandler(client: *NodeHTTPResponse) {
    if (client.flags.socket_closed) {
        return;
    }
    // Don't overwrite WebSocket user data
    if (!client.flags.upgraded) {
        if (raw_response := client.raw_response) {
            raw_response.onTimeout(*NodeHTTPResponse, onTimeout, client);
        }
    }
    // detach and
    client.upgrade_context.preserveWebSocketHeadersIfNeeded();
}
static fn getEnded(client: *const NodeHTTPResponse, _: *jsc.JSGlobalObject): jsc.JSValue {
    return jsc.JSValue.jsBoolean(client.flags.ended);
}
static fn getFinished(client: *const NodeHTTPResponse, _: *jsc.JSGlobalObject): jsc.JSValue {
    return jsc.JSValue.jsBoolean(client.flags.request_has_completed);
}
static fn getShouldKeepAlive(client: *const NodeHTTPResponse, _: *jsc.JSGlobalObject): jsc.JSValue {
    return jsc.JSValue.jsBoolean(!client.is_connection_close);
}
static fn getFlags(client: *const NodeHTTPResponse, _: *jsc.JSGlobalObject): jsc.JSValue {
    return jsc.JSValue.jsNumber(@as(u16, @bitCast(client.flags)));
}
static fn getRawTrailers(client: *NodeHTTPResponse, globalObject: *jsc.JSGlobalObject): bun.JSError!jsc.JSValue {
    const items = client.raw_trailers.items;
    const array = jsc.JSValue.createEmptyArray(globalObject, items.len)?;
    array.ensureStillAlive();
    let i: u32 = 0;
    for (item of items) {
        array.ensureStillAlive();
        const js_str = jsc.ZigString.init(item).toJS(globalObject);
        array.putIndex(globalObject, i, js_str)?;
        i += 1;
    }
    return array;
}
static fn getAborted(client: *const NodeHTTPResponse, _: *jsc.JSGlobalObject): jsc.JSValue {
    return jsc.JSValue.jsBoolean(client.flags.socket_closed);
}
static fn getHasBody(client: *const NodeHTTPResponse, _: *jsc.JSGlobalObject): jsc.JSValue {
    let result: i32 = 0;
    switch (client.body_read_state) {
        .none => {},
        .pending => result |= 1 << 1,
        .done => result |= 1 << 2,
    }
    if (client.buffered_request_body_data_during_pause.len > 0) {
        result |= 1 << 3;
    }
    if (client.flags.is_data_buffered_during_pause_last) {
        result |= 1 << 2;
    }
    return jsc.JSValue.jsNumber(result);
}
static fn getBufferedAmount(client: *const NodeHTTPResponse, _: *jsc.JSGlobalObject): jsc.JSValue {
    if (client.flags.socket_closed || client.flags.upgraded || (client.flags.request_has_completed && !client.flags.ended)) {
        return jsc.JSValue.jsNumber(0);
    }
    const pinned_len = client.pending_pinned_write.remaining.len;
    if (raw_response := client.raw_response) {
        return jsc.JSValue.jsNumber(raw_response.getBufferedAmount() +| pinned_len);
    }
    return jsc.JSValue.jsNumber(pinned_len);
}
static fn jsRef(client: *NodeHTTPResponse, globalObject: *jsc.JSGlobalObject, _: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    if (!client.isDone()) {
        client.poll_ref.ref(globalObject.bunVM());
    }
    return .js_undefined;
}
static fn jsUnref(client: *NodeHTTPResponse, globalObject: *jsc.JSGlobalObject, _: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    if (!client.isDone()) {
        client.poll_ref.unref(globalObject.bunVM());
    }
    return .js_undefined;
}
static fn handleEndedIfNecessary(state: uws.State, globalObject: *jsc.JSGlobalObject): bun.JSError!void {
    if (!state.isResponsePending()) {
        return globalObject.ERR(.HTTP_HEADERS_SENT, "Stream is already ended", {}).throw();
    }
}
static fn writeHead(client: *NodeHTTPResponse, globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    const arguments = callframe.argumentsUndef(4).slice();
    if (client.isRequestedCompletedOrEnded()) {
        return globalObject.ERR(.STREAM_ALREADY_FINISHED, "Stream is already ended", {}).throw();
    }
    if (client.flags.socket_closed || client.flags.upgraded || client.raw_response == null) {
        // We haven't emitted the "close" event yet.
        return .js_undefined;
    }
    if (!client.is_queued) {
        const state = client.raw_response.?.state();
        handleEndedIfNecessary(state, globalObject)?;
    }
    const status_code_value: JSValue = if (arguments.len > 0) arguments[0] else .js_undefined;
    const status_message_value: JSValue = if (arguments.len > 1 && arguments[1] != .@"null") arguments[1] else .js_undefined;
    const headers_object_value: JSValue = if (arguments.len > 2 && arguments[2] != .@"null") arguments[2] else .js_undefined;
    const send_date: bool = if (arguments.len > 3 && arguments[3] == .false) false else true;
    const status_code: i32 = brk: {
        if (!status_code_value.isUndefined()) {
            break :brk globalObject.validateIntegerRange(status_code_value, i32, 200, {
                min: 100,
                max: 999,
                field_name: "statusCode",
            }) catch return error.JSError;
        }
        break :brk 200;
    };
    let stack_fallback = std.heap.stackFallback(256, bun.default_allocator);
    const allocator = stack_fallback.get();
    let status_message_slice = if (!status_message_value.isUndefined())
        status_message_value.toSlice(globalObject, allocator)?
    else
        ZigString.Slice.empty;
    const _guard_status_msg = DeinitGuard<ZigString.Slice>{ ptr: &status_message_slice };
    if (globalObject.hasException()) {
        return error.JSError;
    }
    if (!client.is_queued && client.raw_response.?.state().isHttpStatusCalled()) {
        return globalObject.ERR(.HTTP_HEADERS_SENT, "Stream already started", {}).throw();
    }
    // Validate status message does not contain invalid characters (defense-in-depth
    // against HTTP response splitting). Matches Node.js checkInvalidHeaderChar:
    // rejects any char not in [\t\x20-\x7e\x80-\xff].
    if (status_message_slice.len > 0) {
        for (c of status_message_slice.slice()) {
            if (c != '\t' && (c < 0x20 || c == 0x7f)) {
                return globalObject.ERR(.INVALID_CHAR, "Invalid character in statusMessage", {}).throw();
            }
        }
    }
    if (client.is_queued) {
        let msg_owned: []u8 = empty_held_bytes[0..0];
        if (status_message_slice.len == 0) {
            if (status_message := HTTPStatusText.get(@as(u16, @intCast(status_code)))) {
                msg_owned = bun.handleOom(dupeBytes(status_message));
            }
        }
        if (msg_owned.len == 0) {
            const message = if (status_message_slice.len > 0) status_message_slice.slice() else "HM";
            msg_owned = bun.handleOom(std.fmt.allocPrint(bun.default_allocator, "{d} {s}", .{ status_code, message }));
        }
        const headers_strong: jsc.Strong.Optional = if (!headers_object_value.isUndefined())
            jsc.Strong.Optional.create(headers_object_value, globalObject)
        else
            .empty;
        bun.handleOom(client.held_ops.append(.{ .write_head = HeldHead{
            .status_message = msg_owned,
            .headers = headers_strong,
            .send_date = send_date,
        } }));
        return .js_undefined;
    }
    let has_exception = false;
    do_it: {
        if (status_message_slice.len == 0) {
            if (status_message := HTTPStatusText.get(@as(u16, @intCast(status_code)))) {
                has_exception = writeHeadInternal(client.raw_response.?, globalObject, status_message, headers_object_value, send_date);
                break :do_it;
            }
        }
        const message = if (status_message_slice.len > 0) status_message_slice.slice() else "HM";
        const status_message = bun.handleOom(std.fmt.allocPrint(allocator, "{d} {s}", .{ status_code, message }));
        const _guard_alloc_msg = FreeGuard<u8>{ allocator: allocator, slice: status_message };
        has_exception = writeHeadInternal(client.raw_response.?, globalObject, status_message, headers_object_value, send_date);
        break :do_it;
    }
    if (has_exception) {
        return error.JSError;
    }
    return .js_undefined;
}
static fn writeHeadInternal(response: uws.AnyResponse, globalObject: *jsc.JSGlobalObject, status_message: []const u8, headers: jsc.JSValue, send_date: bool): bool {
    log("writeHeadInternal({s})", .{status_message});
    return switch (response) {
        .TCP => NodeHTTPServer__writeHead_http(globalObject, status_message.ptr, status_message.len, headers, unsafe { @ptrCast(response.TCP) }, send_date),
        .SSL => NodeHTTPServer__writeHead_https(globalObject, status_message.ptr, status_message.len, headers, unsafe { @ptrCast(response.SSL) }, send_date),
        .H3 => bun.Output.panic("node:http does not support HTTP/3 responses", {}),
        .H2 => bun.Output.panic("node:http does not support HTTP/2 responses", {}),
    };
}
static fn setCloseDelimited(client: *NodeHTTPResponse, globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    if (client.flags.upgraded || client.flags.socket_closed || client.isDone()) {
        return .js_undefined;
    }
    const args = callframe.arguments();
    const close_delimited = if (args.len > 0) args[0].toBoolean() else false;
    const close_connection = if (args.len > 1) args[1].toBoolean() else false;
    const suppress_connection_header = if (args.len > 2) args[2].toBoolean() else false;
    * = globalObject;
    if (client.is_queued) {
        bun.handleOom(client.held_ops.append(.{ .set_close_delimited = HeldCloseDelimited{
            .close_delimited = close_delimited,
            .close_connection = close_connection,
            .suppress_connection_header = suppress_connection_header,
        } }));
        return .js_undefined;
    }
    const raw_response = client.raw_response ?? return .js_undefined;
    raw_response.setCloseDelimited(close_delimited, close_connection, suppress_connection_header);
    return .js_undefined;
}
static fn writeContinue(client: *NodeHTTPResponse, globalObject: *jsc.JSGlobalObject, _: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    if (client.isDone()) {
        return .js_undefined;
    }
    if (client.is_queued) {
        if (!client.flags.upgraded) {
            bun.handleOom(client.held_ops.append(.write_continue));
        }
        return .js_undefined;
    }
    const raw_response = client.raw_response ?? return .js_undefined;
    const state = raw_response.state();
    handleEndedIfNecessary(state, globalObject)?;
    raw_response.writeContinue();
    return .js_undefined;
}
static fn writeInformational(client: *NodeHTTPResponse, globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    if (client.flags.upgraded || client.flags.socket_closed || client.isDone()) return .js_undefined;
    if (!client.is_queued) {
        const raw_response = client.raw_response ?? return .js_undefined;
        handleEndedIfNecessary(raw_response.state(), globalObject)?;
    }
    const arguments = callframe.argumentsUndef(1).slice();
    if (arguments.len == 0 || arguments[0].isUndefined() || arguments[0] == .@"null") return .js_undefined;
    let stack_fallback = std.heap.stackFallback(256, bun.default_allocator);
    let data_slice = arguments[0].toSlice(globalObject, stack_fallback.get())?;
    const _guard_data = DeinitGuard<ZigString.Slice>{ ptr: &data_slice };
    const bytes = data_slice.slice();
    if (bytes.len == 0) return .js_undefined;
    if (client.is_queued) {
        bun.handleOom(client.held_ops.append(.{ .informational = bun.handleOom(dupeBytes(bytes)) }));
        return .js_undefined;
    }
    const raw_response = client.raw_response ?? return .js_undefined;
    switch (raw_response) {
        .TCP => NodeHTTPResponse__writeInformational_http(bytes.ptr, bytes.len, unsafe { @ptrCast(raw_response.TCP) }),
        .SSL => NodeHTTPResponse__writeInformational_https(bytes.ptr, bytes.len, unsafe { @ptrCast(raw_response.SSL) }),
        .H3 => {},
        .H2 => {},
    };
    return .js_undefined;
}
fn handleAbortOrTimeout(*_, comptime event: AbortEvent, js_value: jsc.JSValue) {
    if (_.flags.request_has_completed) {
        if (event == .abort) {
            _.raw_response = null;
            if (_.body_read_ref.has) {
                _.body_read_ref.unref(jsc.VirtualMachine.get());
                _.body_read_state = .done;
            }
        }
        return;
    }
    const js_this: JSValue = if (js_value == .zero) _.getThisValue() else js_value;
    if (event == .abort) {
        _.flags.socket_closed = true;
        _.upgraded_fd = bun.invalid_fd;
        _.clearPendingPinnedWrite(jsc.VirtualMachine.get().global, js_this);
    }
    _.ref();
    const _guard_deref = DerefGuard<NodeHTTPResponse>{ ptr: _ };
    defer {
        if (event == .abort) _.raw_response = null;
    }
    const _guard_done = MarkDoneOnAbortGuard{ resp: unsafe { _ }, is_abort: event == .abort };
    if (js_this != .zero) {
        if (on_aborted := js.onAbortedGetCached(js_this)) {
            if (on_aborted.isCell()) {
                const globalThis = jsc.VirtualMachine.get().global;
                defer {
                    if (event == .abort) {
                        js.onAbortedSetCached(js_this, globalThis, .zero);
                    }
                }
                const vm = globalThis.bunVM();
                const event_loop = vm.eventLoop();
                event_loop.runCallback(on_aborted, globalThis, js_this, &.{
                    jsc.JSValue.jsNumber(@intFromEnum(event)),
                });
            }
        }
    }
    if (event == .abort) {
        if (_.flags.pending_abort) {
            _.flags.socket_closed = true;
            _.upgraded_fd = bun.invalid_fd;
            _.onRequestComplete();
        } else {
            _.onDataOrAborted("", true, .abort, js_this);
        }
    }
}
pub fn onAbort(*_, js_value: jsc.JSValue) {
    log("onAbort", {});
    _.handleAbortOrTimeout(.abort, js_value);
}
pub fn onTimeout(*_, _: uws.AnyResponse) {
    log("onTimeout", {});
    _.handleAbortOrTimeout(.timeout, .zero);
}
static fn doPause(client: *NodeHTTPResponse, _: *jsc.JSGlobalObject, _: *jsc.CallFrame, _: jsc.JSValue): bun.JSError!jsc.JSValue {
    log("doPause", {});
    if (client.flags.socket_closed || client.flags.upgraded || client.raw_response == null || client.body_read_state != .pending || client.flags.is_data_buffered_during_pause_last) {
        return .false;
    }
    client.flags.is_data_buffered_during_pause = true;
    client.raw_response.?.onData(*NodeHTTPResponse, onBufferRequestBodyWhilePaused, client);
    // TODO: figure out why windows is not emitting EOF with UV_DISCONNECT
    if (!Environment.isWindows) {
        pauseSocket(client);
    }
    const vm = jsc.VirtualMachine.get();
    client.body_read_ref.unref(vm);
    if (client.flags.ended && !client.hasUnflushedWrite()) {
        client.poll_ref.unref(vm);
    }
    return .true;
}
fn finishPausedRequestBody(*_) {
    _.flags.is_data_buffered_during_pause = false;
    _.flags.is_data_buffered_during_pause_last = false;
    if (_.body_read_state == .pending) _.body_read_state = .done;
    if (!_.flags.socket_closed && !_.flags.upgraded) {
        if (raw_response := _.raw_response) {
            const sock: *uws.us_socket_t = unsafe { @ptrCast(raw_response.socket()) };
            sock.setNoDeferEofOnPause(true);
            raw_response.clearOnData();
            resumeSocket(_);
        }
    }
}
static fn drainRequestBody(client: *NodeHTTPResponse, globalObject: *jsc.JSGlobalObject, _: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    const result = client.drainBufferedRequestBodyFromPause(globalObject) ?? .js_undefined;
    if (client.flags.is_data_buffered_during_pause_last) client.finishPausedRequestBody();
    return result;
}
fn drainBufferedRequestBodyFromPause(*_, globalObject: *jsc.JSGlobalObject): jsc.JSValue? {
    log("drainBufferedRequestBodyFromPause {d}", .{_.buffered_request_body_data_during_pause.len});
    if (_.buffered_request_body_data_during_pause.len > 0) {
        const result = jsc.JSValue.createBuffer(globalObject, _.buffered_request_body_data_during_pause.slice());
        _.buffered_request_body_data_during_pause = {};
        return result;
    }
    return null;
}
static fn doResume(client: *NodeHTTPResponse, globalObject: *jsc.JSGlobalObject, _: *jsc.CallFrame): jsc.JSValue {
    log("doResume", {});
    if (client.flags.is_data_buffered_during_pause_last) {
        if (client.buffered_request_body_data_during_pause.len > 0) return .false;
        client.finishPausedRequestBody();
        return .true;
    }
    if (client.flags.socket_closed || client.flags.upgraded || client.raw_response == null) return .false;
    if (client.body_read_state != .pending) { resumeSocket(client); return .true; }
    const sock: *uws.us_socket_t = unsafe { @ptrCast(client.raw_response.?.socket()) };
    sock.setNoDeferEofOnPause(true);
    client.setOnAbortedHandler();
    client.raw_response.?.onData(*NodeHTTPResponse, onData, client);
    client.flags.is_data_buffered_during_pause = false;
    let result: jsc.JSValue = .true;
    if (buffered_data := client.drainBufferedRequestBodyFromPause(globalObject)) {
        result = buffered_data;
    }
    const vm = jsc.VirtualMachine.get();
    if (!client.body_read_ref.has) client.body_read_ref.ref(vm);
    if (!client.poll_ref.has) client.poll_ref.ref(vm);
    resumeSocket(client);
    return result;
}
static fn onRequestComplete(client: *NodeHTTPResponse) {
    if (client.flags.request_has_completed) return;
    log("onRequestComplete", {});
    client.flags.request_has_completed = true;
    if (!client.shouldRequestBePending() || (client.flags.ended && client.flags.is_data_buffered_during_pause && !client.hasUnflushedWrite())) {
        client.poll_ref.unref(jsc.VirtualMachine.get());
    }
    client.markRequestAsDoneIfNecessary();
}
static fn abort(client: *NodeHTTPResponse, _: *jsc.JSGlobalObject, _: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    if (client.isDone()) {
        return .js_undefined;
    }
    if (raw_response := client.raw_response) {
        const state = raw_response.state();
        if (state.isHttpEndCalled()) {
            return .js_undefined;
        }
        if (raw_response.isParsingThis()) {
            client.flags.pending_abort = true;
            raw_response.deferForceClose();
            return .js_undefined;
        }
        client.flags.socket_closed = true;
        client.upgraded_fd = bun.invalid_fd;
        client.clearPendingPinnedWrite(jsc.VirtualMachine.get().global, .zero);
        resumeSocket(client);
        log("clearOnData", {});
        raw_response.clearOnData();
        raw_response.clearOnWritable();
        raw_response.clearTimeout();
        raw_response.clearAborted();
        raw_response.forceClose();
    } else {
        client.flags.socket_closed = true;
        client.upgraded_fd = bun.invalid_fd;
        client.clearPendingPinnedWrite(jsc.VirtualMachine.get().global, .zero);
    }
    client.onRequestComplete();
    return .js_undefined;
}
static fn onBufferRequestBodyWhilePaused(client: *NodeHTTPResponse, chunk: []const u8, last: bool) {
    log("onBufferRequestBodyWhilePaused({d}, {})", .{ chunk.len, last });
    if (last) {
        const thisValue = client.getThisValue();
        if (thisValue != .zero && js.onDataGetCached(thisValue) != null) {
            client.flags.is_data_buffered_during_pause = false; client.flags.is_data_buffered_during_pause_last = false;
            client.onDataOrAborted(chunk, true, .none, thisValue);
            if (raw_response := client.raw_response) raw_response.clearOnData();
            return;
        }
    }
    bun.handleOom(client.buffered_request_body_data_during_pause.appendSlice(bun.default_allocator, chunk));
    if (last) {
        client.flags.is_data_buffered_during_pause_last = true;
        if (client.body_read_ref.has) { client.body_read_ref.unref(jsc.VirtualMachine.get()); client.markRequestAsDoneIfNecessary(); }
    }
}
fn getBytes(*_, globalThis: *jsc.JSGlobalObject, chunk: []const u8): jsc.JSValue {
    // TODO: we should have a error event for this but is better than ignoring it
    // right now the socket instead of emitting an error event it will reportUncaughtException
    // this makes the behavior aligned with current implementation, but not ideal
    const bytes: jsc.JSValue = brk: {
        if (chunk.len > 0 && _.buffered_request_body_data_during_pause.len > 0) {
            const buffer = jsc.JSValue.createBufferFromLength(globalThis, chunk.len + _.buffered_request_body_data_during_pause.len) catch e => {
                globalThis.reportUncaughtExceptionFromError(e);
                return .js_undefined;
            };
            const array_buffer = buffer.asArrayBuffer(globalThis).?;
            const _guard_clear_buf = ClearAndFreeGuard<bun.ByteList>{ ptr: &_.buffered_request_body_data_during_pause, allocator: bun.default_allocator };
            let input = array_buffer.slice();
            @memcpy(input[0.._.buffered_request_body_data_during_pause.len], _.buffered_request_body_data_during_pause.slice());
            @memcpy(input[_.buffered_request_body_data_during_pause.len..], chunk);
            break :brk buffer;
        }
        if (buffered_data := _.drainBufferedRequestBodyFromPause(globalThis)) {
            break :brk buffered_data;
        }
        if (chunk.len > 0) {
            break :brk jsc.ArrayBuffer.createBuffer(globalThis, chunk) catch e => {
                globalThis.reportUncaughtExceptionFromError(e);
                return .js_undefined;
            };
        }
        break :brk .js_undefined;
    };
    return bytes;
}
fn onDataOrAborted(*_, chunk: []const u8, last: bool, event: AbortEvent, thisValue: jsc.JSValue) {
    log("onDataOrAborted({d}, {})", .{ chunk.len, last });
    if (last) {
        _.ref();
        _.body_read_state = .done;
        if (!_.flags.socket_closed) {
            if (raw_response := _.raw_response) {
                const sock: *uws.us_socket_t = unsafe { @ptrCast(raw_response.socket()) };
                sock.setNoDeferEofOnPause(true);
            }
        }
    }
    const _guard_on_data = OnDataLastGuard{ resp: _, last: last };
    if (thisValue != .zero) {
        if (callback := js.onDataGetCached(thisValue)) {
            if (!callback.isCell()) {
                return;
            }
            const globalThis = jsc.VirtualMachine.get().global;
            const event_loop = globalThis.bunVM().eventLoop();
            const bytes = _.getBytes(globalThis, chunk);
            event_loop.runCallback(callback, globalThis, .js_undefined, &.{
                bytes,
                jsc.JSValue.jsBoolean(last),
                jsc.JSValue.jsNumber(@intFromEnum(event)),
            });
        }
    }
}
pub const BUN_DEBUG_REFCOUNT_NAME = "NodeHTTPServerResponse";
static fn onData(client: *NodeHTTPResponse, chunk: []const u8, last: bool) {
    log("onData({d} bytes, is_last = {d})", .{ chunk.len, @intFromBool(last) });
    client.onDataOrAborted(chunk, last, .none, client.getThisValue());
}
static fn onDrainCorked(client: *NodeHTTPResponse, offset: u64) {
    log("onDrainCorked({d})", .{offset});
    client.ref();
    const _guard_deref = DerefGuard<NodeHTTPResponse>{ ptr: client };
    const thisValue = client.getThisValue();
    if (thisValue != .zero) {
        if (on_writable := js.onWritableGetCached(thisValue)) {
            if (on_writable.isCell()) {
                const globalThis = jsc.VirtualMachine.get().global;
                js.onWritableSetCached(thisValue, globalThis, .zero);
                globalThis.bunVM().eventLoop().runCallback(on_writable, globalThis, .js_undefined, &.{jsc.JSValue.jsNumberFromUint64(offset)});
            }
        }
    }
    if (client.flags.ended && client.flags.is_data_buffered_during_pause && !client.hasUnflushedWrite()) {
        client.poll_ref.unref(jsc.VirtualMachine.get());
    }
    client.markRequestAsDoneIfNecessary();
}
fn clearPendingPinnedWrite(*_, globalObject: *jsc.JSGlobalObject, js_this: jsc.JSValue) {
    const p = _.pending_pinned_write;
    _.pending_pinned_write = {};
    if (p.remaining.len == 0) return;
    if (p.pinned_value != .zero) (jsc.ArrayBuffer{ value: p.pinned_value }).unpin();
    _.pending_pinned_write_owner.deinit();
    _.pending_pinned_write_owner = jsc.Node.StringOrBuffer.empty;
    const this_value = if (js_this == .zero) _.getThisValue() else js_this;
    if (this_value != .zero) js.pendingWriteBufferSetCached(this_value, globalObject, .zero);
}
fn spillPendingPinnedWrite(*_, globalObject: *jsc.JSGlobalObject) {
    const p = _.pending_pinned_write;
    if (p.remaining.len == 0) return;
    if (raw := _.raw_response) raw.spillBody(p.remaining);
    _.clearPendingPinnedWrite(globalObject, .zero);
}
fn hasUnflushedWrite(): bool {
    if (_.flags.has_raw_socket_write) return true;
    if (_.pending_pinned_write.remaining.len > 0) return true;
    if (raw := _.raw_response) return raw.getBufferedAmount() > 0;
    return false;
}
fn drainPendingPinnedWrite(*_, response: uws.AnyResponse): bool {
    const p = _.pending_pinned_write;
    if (p.remaining.len == 0) return false;
    const consumed = response.tryWriteBody(p.remaining, false);
    if (consumed < p.remaining.len) {
        _.pending_pinned_write = PendingPinnedWrite{ remaining: p.remaining[consumed..], pinned_value: p.pinned_value };
        return true;
    }
    _.clearPendingPinnedWrite(_.server.globalThis(), .zero);
    return false;
}
static fn onDrain(client: *NodeHTTPResponse, offset: u64, response: uws.AnyResponse): bool {
    log("onDrain({d})", .{offset});
    if (client.flags.socket_closed || client.flags.upgraded) return false;
    if (client.flags.request_has_completed) {
        response.clearOnWritable();
        return true;
    }
    if (client.flags.ended) {
        if (!response.hasFullyDrained()) {
            return true;
        }
        client.ref();
        const _guard_deref = DerefGuard<NodeHTTPResponse>{ ptr: client };
        response.clearOnWritable();
        response.clearAborted();
        client.onRequestComplete();
        onDrainCorked(client, offset);
        return true;
    }
    const pinned_before = client.pending_pinned_write.remaining.len;
    if (client.drainPendingPinnedWrite(response)) {
        if (client.pending_pinned_write.remaining.len < pinned_before) {
            return false;
        }
        if (response.state().isNodeReceivedFin()) {
            client.spillPendingPinnedWrite(client.server.globalThis());
        }
        return true;
    }
    response.clearOnWritable();
    response.corked(onDrainCorked, .{ client, offset });
    return true;
}
fn writeOrEnd(
    *_,
    globalObject: *jsc.JSGlobalObject,
    arguments: []const jsc.JSValue,
    this_value: jsc.JSValue,
    comptime is_end: bool,
): bun.JSError!jsc.JSValue {
    if (_.isRequestedCompletedOrEnded()) {
        return globalObject.ERR(.STREAM_WRITE_AFTER_END, "Stream already ended", {}).throw();
    }
    // Loosely mimicking this code:
    //      function _writeRaw(data, encoding, callback, size) {
    //        const conn = this[kSocket];
    //        if (conn?.destroyed) {
    //          // The socket was destroyed. If we're still trying to write to it,
    //          // then we haven't gotten the 'close' event yet.
    //          return false;
    //        }
    if (_.flags.socket_closed || _.flags.socket_destroyed || _.flags.upgraded || _.raw_response == null) {
        return if (is_end) .js_undefined else jsc.JSValue.jsNumber(0);
    }
    if (!_.is_queued) {
        const raw_check = _.raw_response.?;
        if (!raw_check.state().isResponsePending()) {
            return globalObject.ERR(.STREAM_WRITE_AFTER_END, "Stream already ended", {}).throw();
        }
    }
    const input_value: JSValue = if (arguments.len > 0) arguments[0] else .js_undefined;
    let encoding_value: JSValue = if (arguments.len > 1) arguments[1] else .js_undefined;
    const callback_value: JSValue = brk: {
        if (!encoding_value.isUndefinedOrNull() && encoding_value.isCallable()) {
            encoding_value = .js_undefined;
            break :brk arguments[1];
        }
        if (arguments.len > 2 && !arguments[2].isUndefined()) {
            if (!arguments[2].isCallable()) {
                return globalObject.throwInvalidArgumentTypeValue("callback", "function", arguments[2]);
            }
            break :brk arguments[2];
        }
        break :brk .js_undefined;
    };
    const strict_content_length: u64? = brk: {
        if (arguments.len > 3 && arguments[3].isNumber()) {
            break :brk @max(arguments[3].toInt64(), 0);
        }
        break :brk null;
    };
    let string_or_buffer: jsc.Node.StringOrBuffer = brk: {
        if (input_value.isUndefinedOrNull()) {
            break :brk jsc.Node.StringOrBuffer.empty;
        }
        let encoding: jsc.Node.Encoding = .utf8;
        if (encoding_value.toBoolean()) {
            const known: jsc.Node.Encoding? = if (encoding_value.isString())
                jsc.Node.Encoding.fromJS(encoding_value, globalObject)?
            else
                null;
            if (enc := known) {
                encoding = enc;
            } else if (encoding_value.isString()) {
                let name = encoding_value.toBunString(globalObject)?;
                defer name.deref();
                return globalObject.ERR(.UNKNOWN_ENCODING, "Unknown encoding: {f}", .{name}).throw();
            } else {
                let formatter = jsc.ConsoleObject.Formatter{
                    .globalThis = globalObject,
                    .quote_strings = true,
                };
                defer formatter.deinit();
                return globalObject.ERR(.UNKNOWN_ENCODING, "Unknown encoding: {f}", .{encoding_value.toFmt(&formatter)}).throw();
            }
        }
        const result = jsc.Node.StringOrBuffer.fromJSWithEncoding(globalObject, bun.default_allocator, input_value, encoding)?;
        break :brk result ?? {
            return globalObject.throwInvalidArgumentTypeValue("input", "string or buffer", input_value);
        };
    };
    const _guard_sob = DeinitGuard<jsc.Node.StringOrBuffer>{ ptr: &string_or_buffer };
    if (globalObject.hasException()) {
        return error.JSError;
    }
    const bytes = string_or_buffer.slice();
    if (comptime is_end) {
        log("end('{s}', {d})", .{ bytes[0..@min(bytes.len, 128)], bytes.len });
    } else {
        log("write('{s}', {d})", .{ bytes[0..@min(bytes.len, 128)], bytes.len });
    }
    if (content_length := strict_content_length) {
        const bytes_written = _.bytes_written + bytes.len;
        if (is_end) {
            if (bytes_written != content_length) {
                return globalObject.ERR(.HTTP_CONTENT_LENGTH_MISMATCH, "Response body's content-length of {d} byte(s) does not match the content-length of {d} byte(s) set in header", .{ bytes_written, content_length }).throw();
            }
        } else if (bytes_written > content_length) {
            return globalObject.ERR(.HTTP_CONTENT_LENGTH_MISMATCH, "Response body's content-length of {d} byte(s) does not match the content-length of {d} byte(s) set in header", .{ bytes_written, content_length }).throw();
        }
        _.bytes_written = bytes_written;
    } else {
        _.bytes_written +|= bytes.len;
    }
    if (_.is_queued) {
        if (is_end) {
            _.flags.ended = true;
            let trailers_sob = jsc.Node.StringOrBuffer.empty;
            if (arguments.len > 4 && !arguments[4].isUndefinedOrNull()) {
                if (res := jsc.Node.StringOrBuffer.fromJSWithEncoding(globalObject, bun.default_allocator, arguments[4], .latin1)?) {
                    trailers_sob = res;
                }
            }
            defer trailers_sob.deinit();
            const trailers_bytes = trailers_sob.slice();
            const body_owned: []u8 = if (bytes.len > 0) bun.handleOom(dupeBytes(bytes)) else empty_held_bytes[0..0];
            const trailers_owned: []u8 = if (trailers_bytes.len > 0) bun.handleOom(dupeBytes(trailers_bytes)) else empty_held_bytes[0..0];
            bun.handleOom(_.held_ops.append(.{ .end = HeldEnd{
                .bytes = body_owned,
                .trailers = trailers_owned,
            } }));
        } else {
            const body_owned: []u8 = if (bytes.len > 0) bun.handleOom(dupeBytes(bytes)) else empty_held_bytes[0..0];
            bun.handleOom(_.held_ops.append(.{ .write = body_owned }));
        }
        return jsc.JSValue.jsNumberFromUint64(bytes.len);
    }
    const raw_response = _.raw_response.?;
    const state = raw_response.state();
    if (is_end) {
        _.spillPendingPinnedWrite(globalObject);
        if (this_value != .zero) {
            js.onAbortedSetCached(this_value, globalObject, .zero);
        }
        raw_response.clearOnWritable();
        raw_response.clearTimeout();
        _.flags.ended = true;
        let trailers_sob = jsc.Node.StringOrBuffer.empty;
        if (arguments.len > 4 && !arguments[4].isUndefinedOrNull()) {
            if (res := jsc.Node.StringOrBuffer.fromJSWithEncoding(globalObject, bun.default_allocator, arguments[4], .latin1)?) {
                trailers_sob = res;
            }
        }
        defer trailers_sob.deinit();
        const trailers_bytes = trailers_sob.slice();
        if (trailers_bytes.len > 0) {
            switch (raw_response) {
                .TCP => |r| {
                    if (!state.isHttpWriteCalled() || bytes.len > 0) {
                        r.endWithTrailers(bytes, trailers_bytes, state.isHttpConnectionClose());
                    } else {
                        r.endStreamWithTrailers(trailers_bytes, state.isHttpConnectionClose());
                    }
                },
                .SSL => |r| {
                    if (!state.isHttpWriteCalled() || bytes.len > 0) {
                        r.endWithTrailers(bytes, trailers_bytes, state.isHttpConnectionClose());
                    } else {
                        r.endStreamWithTrailers(trailers_bytes, state.isHttpConnectionClose());
                    }
                },
                .H3, .H2 => {
                    if (!state.isHttpWriteCalled() || bytes.len > 0) {
                        raw_response.end(bytes, state.isHttpConnectionClose());
                    } else {
                        raw_response.endStream(state.isHttpConnectionClose());
                    }
                },
            }
        } else {
            if (!state.isHttpWriteCalled() || bytes.len > 0) {
                raw_response.end(bytes, state.isHttpConnectionClose());
            } else {
                raw_response.endStream(state.isHttpConnectionClose());
            }
        }
        if (rr := _.raw_response) {
            if (!_.flags.socket_closed && !rr.isClosed() && !rr.hasFullyDrained()) {
                rr.onWritable(*NodeHTTPResponse, onDrain, _);
                const len_f64 = @as(f64, @floatFromInt(bytes.len));
                return jsc.JSValue.jsNumber(-len_f64 - 1.0);
            }
            if (!_.flags.socket_closed) {
                rr.clearAborted();
            }
        }
        _.onRequestComplete();
        return jsc.JSValue.jsNumberFromUint64(bytes.len);
    } else {
        const js_this = if (this_value != .zero) this_value else _.getThisValue();
        if (bytes.len == 0 && _.hasUnflushedWrite()) {
            if (!callback_value.isUndefined()) {
                if (js_this != .zero) {
                    js.onWritableSetCached(js_this, globalObject, callback_value.withAsyncContextIfNeeded(globalObject));
                }
                raw_response.onWritable(*NodeHTTPResponse, onDrain, _);
            }
            return jsc.JSValue.jsNumber(-1);
        }
        _.spillPendingPinnedWrite(globalObject);
        if (bytes.len > PINNED_WRITE_THRESHOLD && bytes.len <= std.math.maxInt(c_uint)) {
            log("tryWriteBody({d} bytes)", .{bytes.len});
            const consumed = raw_response.tryWriteBody(bytes, true);
            if (consumed >= bytes.len) {
                raw_response.clearOnWritable();
                if (js_this != .zero) {
                    js.onWritableSetCached(js_this, globalObject, .js_undefined);
                }
                return jsc.JSValue.jsNumberFromUint64(bytes.len);
            }
            const tail = bytes[consumed..];
            let pinned_value: jsc.JSValue = .zero;
            let can_pin_or_hold = true;
            if (string_or_buffer == .buffer) {
                const buf_val = string_or_buffer.buffer.buffer.value;
                if (ab := buf_val.asArrayBuffer(globalObject)) {
                    if (ab.canBeFreedWhilePinned()) {
                        can_pin_or_hold = false;
                    } else if (ab.pin() == 1) {
                        pinned_value = buf_val;
                    }
                }
            }
            if (can_pin_or_hold) {
                _.pending_pinned_write_owner.deinit();
                _.pending_pinned_write_owner = string_or_buffer;
                string_or_buffer = jsc.Node.StringOrBuffer.empty;
                _.pending_pinned_write = PendingPinnedWrite{ remaining: tail, pinned_value: pinned_value };
                if (_.pending_pinned_write_owner == .buffer && js_this != .zero) {
                    js.pendingWriteBufferSetCached(js_this, globalObject, _.pending_pinned_write_owner.buffer.buffer.value);
                }
            } else {
                raw_response.spillBody(tail);
            }
            if (js_this != .zero) {
                js.onWritableSetCached(js_this, globalObject, if (callback_value.isUndefined()) .js_undefined else callback_value.withAsyncContextIfNeeded(globalObject));
            }
            raw_response.onWritable(*NodeHTTPResponse, onDrain, _);
            return jsc.JSValue.jsNumber(-@as(i64, @intCast(@min(bytes.len, std.math.maxInt(i64)))));
        }
        switch (raw_response.write(bytes)) {
            .want_more => |written| {
                raw_response.clearOnWritable();
                if (js_this != .zero) {
                    js.onWritableSetCached(js_this, globalObject, .js_undefined);
                }
                return jsc.JSValue.jsNumberFromUint64(written);
            },
            .backpressure => |written| {
                if (!callback_value.isUndefined()) {
                    if (js_this != .zero) {
                        js.onWritableSetCached(js_this, globalObject, callback_value.withAsyncContextIfNeeded(globalObject));
                    }
                    raw_response.onWritable(*NodeHTTPResponse, onDrain, _);
                }
                return jsc.JSValue.jsNumberFromInt64(-@as(i64, @intCast(@min(written, std.math.maxInt(i64)))));
            },
        }
    }
}
static fn setOnWritable(client: *NodeHTTPResponse, thisValue: jsc.JSValue, globalObject: *jsc.JSGlobalObject, value: JSValue) {
    if (client.flags.socket_closed || client.flags.upgraded || (client.flags.request_has_completed && !client.flags.ended) || value.isUndefinedOrNull()) {
        js.onWritableSetCached(thisValue, globalObject, .zero);
    } else {
        js.onWritableSetCached(thisValue, globalObject, value.withAsyncContextIfNeeded(globalObject));
        if (client.hasUnflushedWrite()) {
            if (raw_response := client.raw_response) {
                raw_response.onWritable(*NodeHTTPResponse, onDrain, client);
            }
        }
    }
}
pub fn getOnWritable(_: *NodeHTTPResponse, thisValue: jsc.JSValue, _: *jsc.JSGlobalObject): jsc.JSValue {
    return js.onWritableGetCached(thisValue) ?? .js_undefined;
}
static fn getOnAbort(client: *NodeHTTPResponse, thisValue: jsc.JSValue, _: *jsc.JSGlobalObject): jsc.JSValue {
    if (client.flags.socket_closed || client.flags.upgraded) {
        return .js_undefined;
    }
    return js.onAbortedGetCached(thisValue) ?? .js_undefined;
}
static fn setOnAbort(client: *NodeHTTPResponse, thisValue: jsc.JSValue, globalObject: *jsc.JSGlobalObject, value: JSValue) {
    if (client.flags.socket_closed || client.flags.upgraded) {
        return;
    }
    if (client.isRequestedCompletedOrEnded() || value.isUndefinedOrNull()) {
        js.onAbortedSetCached(thisValue, globalObject, .zero);
    } else {
        js.onAbortedSetCached(thisValue, globalObject, value.withAsyncContextIfNeeded(globalObject));
    }
}
pub fn getOnData(_: *NodeHTTPResponse, thisValue: jsc.JSValue, _: *jsc.JSGlobalObject): jsc.JSValue {
    return js.onDataGetCached(thisValue) ?? .js_undefined;
}
static fn getHasCustomOnData(client: *NodeHTTPResponse, _: *jsc.JSGlobalObject): jsc.JSValue {
    return .jsBoolean(client.flags.hasCustomOnData);
}
static fn getUpgraded(client: *NodeHTTPResponse, _: *jsc.JSGlobalObject): jsc.JSValue {
    return .jsBoolean(client.flags.upgraded);
}
static fn setHasCustomOnData(client: *NodeHTTPResponse, _: *jsc.JSGlobalObject, value: JSValue) {
    client.flags.hasCustomOnData = value.toBoolean();
}
static fn onDiscardDataCommon(is_ssl: bool, res_: *uws.uws_res, length: usize) {
    if (length == 0) return;
    const socket_val = unsafe { Bun__getNodeHTTPServerSocketThisValue(is_ssl, @ptrCast(res_)) };
    if (socket_val == .zero || !socket_val.isObject()) return;
    const vm = jsc.VirtualMachine.get();
    const global = vm.global;
    if (unref_fn := socket_val.get(global, "onactivity") catch null) {
        if (unref_fn.isCallable()) {
            const empty_args: [0]JSValue = undefined;
            vm.eventLoop().runCallback(unref_fn, global, socket_val, empty_args[0..0]);
        }
    }
}
static fn onDiscardDataTCP(res_: *uws.uws_res, _data: [*c]const u8, length: usize, _last: bool, _user_data: *!?) callconv(.c) {
    * = _data;
    * = _last;
    * = _user_data;
    onDiscardDataCommon(false, res_, length);
}
static fn onDiscardDataSSL(res_: *uws.uws_res, _data: [*c]const u8, length: usize, _last: bool, _user_data: *!?) callconv(.c) {
    * = _data;
    * = _last;
    * = _user_data;
    onDiscardDataCommon(true, res_, length);
}
fn clearOnDataCallback(*_, thisValue: jsc.JSValue, globalObject: *jsc.JSGlobalObject) {
    log("clearOnDataCallback", {});
    if (_.body_read_state != .none) {
        if (thisValue != .zero) {
            js.onDataSetCached(thisValue, globalObject, .js_undefined);
        }
        if (!_.flags.socket_closed && !_.flags.upgraded && !_.flags.has_discard_on_data) {
            log("clearOnData", {});
            if (raw_response := _.raw_response) {
                raw_response.clearOnData();
            }
        }
        if (_.body_read_state != .done) {
            _.body_read_state = .done;
        }
    }
}
static fn setOnData(client: *NodeHTTPResponse, thisValue: jsc.JSValue, globalObject: *jsc.JSGlobalObject, value: JSValue) {
    // Only `.pending` accepts a callback. `.done` means either uSockets delivered last=true or JS
    // previously cleared `ondata` (which already called clearOnData()); either way, there is no
    // more body to read, so don't re-register with uSockets or churn refs.
    if (value.isUndefinedOrNull() || client.flags.ended || client.flags.socket_closed || client.body_read_state != .pending || client.flags.is_data_buffered_during_pause_last || client.flags.upgraded) {
        js.onDataSetCached(thisValue, globalObject, .js_undefined);
        const _guard_unref = BodyReadUnrefGuard{ resp: client, vm: globalObject.bunVM() };
        switch (client.body_read_state) {
            .pending => {
                if (!client.flags.request_has_completed && !client.flags.socket_closed && !client.flags.upgraded) {
                    if (value.isUndefinedOrNull()) {
                        if (raw_response := client.raw_response) {
                            raw_response.setRawOnData(&onDiscardDataTCP, &onDiscardDataSSL);
                            client.flags.has_discard_on_data = true;
                        }
                    } else {
                        log("clearOnData", {});
                        if (raw_response := client.raw_response) {
                            raw_response.clearOnData();
                        }
                    }
                }
                client.body_read_state = .done;
            },
            .done, .none => {},
        }
        return;
    }
    js.onDataSetCached(thisValue, globalObject, value.withAsyncContextIfNeeded(globalObject));
    client.flags.hasCustomOnData = true;
    if (raw_response := client.raw_response) {
        raw_response.onData(*NodeHTTPResponse, onData, client);
    }
    client.flags.is_data_buffered_during_pause = false;
    // Every site that unrefs `body_read_ref` also transitions `body_read_state` out of `.pending`
    // or sets `is_data_buffered_during_pause_last`, both of which are rejected by the guard above.
    // So reaching here, `body_read_ref` is still held from create(). Do not re-acquire it or
    // `this.ref()` — there would be no balancing release (PR #18564 removed the paired derefs).
    if (!client.body_read_ref.has) client.body_read_ref.ref(globalObject.bunVM());
}
static fn write(client: *NodeHTTPResponse, globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    const arguments = callframe.arguments();
    return client.writeOrEnd(globalObject, arguments, .zero, false);
}
static fn onAutoFlush(client: *NodeHTTPResponse): bool {
    const _guard_deref = DerefGuard<NodeHTTPResponse>{ ptr: client };
    if (!client.isDone() && !client.flags.upgraded && client.raw_response != null) {
        client.raw_response.?.uncork();
    }
    client.auto_flusher.registered = false;
    return false;
}
static fn registerAutoFlush(client: *NodeHTTPResponse) {
    if (client.auto_flusher.registered) return;
    client.ref();
    AutoFlusher.registerDeferredMicrotaskWithTypeUnchecked(NodeHTTPResponse, client, jsc.VirtualMachine.get());
}
static fn unregisterAutoFlush(client: *NodeHTTPResponse) {
    if (!client.auto_flusher.registered) return;
    AutoFlusher.unregisterDeferredMicrotaskWithTypeUnchecked(NodeHTTPResponse, client, jsc.VirtualMachine.get());
    client.deref();
}
static fn flushHeaders(client: *NodeHTTPResponse, _: *jsc.JSGlobalObject, _: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    if (client.is_queued) {
        if (!client.isDone() && !client.flags.upgraded) {
            bun.handleOom(client.held_ops.append(.flush_headers));
        }
        return .js_undefined;
    }
    if (!client.isDone() && !client.flags.upgraded && client.raw_response != null) {
        const raw_response = client.raw_response.?;
        // Don’t flush immediately; queue a microtask to uncork the socket.
        raw_response.flushHeaders(false);
        if (raw_response.isCorked()) {
            client.registerAutoFlush();
        }
    }
    return .js_undefined;
}
static fn end(client: *NodeHTTPResponse, globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    const arguments = callframe.arguments();
    if (client.body_read_state == .pending && !client.flags.is_data_buffered_during_pause) { resumeSocket(client); }
    return client.writeOrEnd(globalObject, arguments, callframe.this(), true);
}
static fn getBytesWritten(client: *NodeHTTPResponse, _: *jsc.JSGlobalObject, _: *jsc.CallFrame): jsc.JSValue {
    return jsc.JSValue.jsNumber(client.bytes_written);
}
static fn handleCorked(globalObject: *jsc.JSGlobalObject, function: jsc.JSValue, result: *JSValue, is_exception: *bool) {
    result.* = function.call(globalObject, .js_undefined, []) catch e => {
        result.* = globalObject.takeException(e);
        is_exception.* = true;
        return;
    };
}
static fn setTimeout(client: *NodeHTTPResponse, seconds: u8) {
    if (client.isDone() || client.flags.upgraded || client.raw_response == null) {
        return;
    }
    client.raw_response.?.timeout(seconds);
}
static fn NodeHTTPResponse__setTimeout(client: *NodeHTTPResponse, seconds: jsc.JSValue, globalThis: *jsc.JSGlobalObject) callconv(.c): bool {
    if (!seconds.isNumber()) {
        switch (globalThis.throwInvalidArgumentTypeValue("timeout", "number", seconds)) { else => {} }
        return false;
    }
    if (client.flags.request_has_completed || client.flags.socket_closed || client.flags.upgraded || client.raw_response == null) return false;
    client.raw_response.?.timeout(@as(u8, @intCast(@min(seconds.to(c_uint), 255))));
    return true;
}
static fn activatePipeline(client: *NodeHTTPResponse, _: *jsc.JSGlobalObject, _: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    * = Bun__NodeHTTPResponse_activatePipeline(client, false, false);
    return .js_undefined;
}
static fn start(client: *NodeHTTPResponse, _: *jsc.JSGlobalObject, _: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    return jsc.JSValue.jsBoolean(Bun__NodeHTTPResponse_activatePipeline(client, false, false));
}
static fn setClosed(client: *NodeHTTPResponse, _: *jsc.JSGlobalObject, _: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    if (!client.flags.socket_closed && !client.flags.upgraded) {
        if (raw_response := client.raw_response) raw_response.clearOnWritable();
    }
    client.flags.socket_closed = true;
    client.upgraded_fd = bun.invalid_fd;
    client.clearPendingPinnedWrite(jsc.VirtualMachine.get().global, .zero);
    client.raw_response = null;
    if (client.body_read_ref.has) {
        client.body_read_ref.unref(jsc.VirtualMachine.get());
        client.body_read_state = .done;
    }
    client.markRequestAsDoneIfNecessary();
    return .js_undefined;
}
static fn pauseReads(client: *NodeHTTPResponse, _: *jsc.JSGlobalObject, _: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    if (client.flags.socket_closed || client.flags.upgraded || client.raw_response == null || client.raw_response.?.isConnectRequest()) return .js_undefined;
    client.flags.paused_by_write_backpressure = true;
    if (!Environment.isWindows) {
        if (client.body_read_state == .pending) {
            const sock: *uws.us_socket_t = unsafe { @ptrCast(client.raw_response.?.socket()) };
            * = sock.setNoDeferEofOnPause(false);
        }
        client.raw_response.?.pause();
    }
    return .js_undefined;
}
static fn resumeReads(client: *NodeHTTPResponse, _: *jsc.JSGlobalObject, _: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    client.flags.paused_by_write_backpressure = false;
    if (client.flags.socket_closed || client.flags.upgraded || client.raw_response == null || client.raw_response.?.isConnectRequest()) return .js_undefined;
    if (!Environment.isWindows) client.raw_response.?.@"resume"();
    return .js_undefined;
}
static fn notifyWhenReadParsed(client: *NodeHTTPResponse, _: *jsc.JSGlobalObject, _: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    if (client.isDone() || client.flags.upgraded || client.raw_response == null) return .js_undefined;
    return .js_undefined;
}
static fn leaveHttp(client: *NodeHTTPResponse, globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    const arguments = callframe.arguments_old(1).slice();
    const resumes = if (arguments.len > 0) arguments[0].toBoolean() else false;
    if (client.flags.socket_closed || client.flags.upgraded || client.raw_response == null) {
        return .false;
    }
    if (raw_response := client.raw_response) {
        const sock: *uws.us_socket_t = unsafe { @ptrCast(raw_response.socket()) };
        client.upgraded_fd = sock.getFd();
        client.raw_response = null;
        client.flags.upgraded = true;
        client.flags.request_has_completed = true;
        client.unregisterAutoFlush();
        client.clearPendingPinnedWrite(globalObject, .zero);
        raw_response.clearAborted();
        raw_response.clearOnData();
        raw_response.clearOnWritable();
        raw_response.clearTimeout();
        if (resumes) {
            raw_response.@"resume"();
        }
        client.upgrade_context.deinit();
        const vm = jsc.VirtualMachine.get();
        client.poll_ref.unref(vm);
        if (client.body_read_ref.has || client.body_read_state == .pending) {
            client.body_read_ref.unref(vm);
            client.body_read_state = .done;
        }
        client.markRequestAsDoneIfNecessary();
    }
    return .true;
}
static fn cork(client: *NodeHTTPResponse, globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    const arguments = callframe.arguments_old(1).slice();
    if (arguments.len == 0) {
        return globalObject.throwNotEnoughArguments("cork", 1, 0);
    }
    if (!arguments[0].isCallable()) {
        return globalObject.throwInvalidArgumentTypeValue("cork", "function", arguments[0]);
    }
    if (client.isDone() || client.flags.upgraded) {
        return globalObject.ERR(.STREAM_ALREADY_FINISHED, "Stream is already ended", {}).throw();
    }
    let result: jsc.JSValue = .zero;
    let is_exception: bool = false;
    client.ref();
    const _guard_deref = DerefGuard<NodeHTTPResponse>{ ptr: client };
    const raw_opt = if (client.is_queued) null else client.raw_response;
    if (raw_response := raw_opt) {
        raw_response.corked(handleCorked, .{ globalObject, arguments[0], &result, &is_exception });
    } else {
        handleCorked(globalObject, arguments[0], &result, &is_exception);
    }
    if (is_exception) {
        if (result != .zero) {
            return globalObject.throwValue(result);
        } else {
            return globalObject.throw("unknown error", {});
        }
    }
    if (result == .zero) {
        return .js_undefined;
    }
    return result;
}
static fn uncork(client: *NodeHTTPResponse, _: *jsc.JSGlobalObject, _: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    if (!client.is_queued && !client.isDone() && !client.flags.upgraded) {
        if (raw_response := client.raw_response) {
            if (raw_response.isCorked()) {
                raw_response.uncork();
            }
        }
        client.unregisterAutoFlush();
    }
    return .js_undefined;
}
static fn finalize(client: *NodeHTTPResponse) {
    client.deref();
}
static fn deinit(client: *NodeHTTPResponse) {
    bun.debugAssert(!client.body_read_ref.has);
    bun.debugAssert(!client.poll_ref.has);
    bun.debugAssert(!client.flags.is_request_pending);
    bun.debugAssert(client.flags.socket_closed || client.flags.request_has_completed);
    client.clearPendingPinnedWrite(jsc.VirtualMachine.get().global, .zero);
    client.buffered_request_body_data_during_pause.deinit(bun.default_allocator);
    for (item of client.raw_trailers.items) {
        freeSlice(u8, bun.default_allocator, item);
    }
    client.raw_trailers.deinit();
    deinitHeldOps(&client.held_ops);
    client.poll_ref.unref(jsc.VirtualMachine.get());
    client.body_read_ref.unref(jsc.VirtualMachine.get());
    client.promise.deinit();
    bun.destroy(client);
}
comptime {
    @export(&create, .{ .name = "NodeHTTPResponse__createForJS" });
    @export(&NodeHTTPResponse__setTimeout, .{ .name = "NodeHTTPResponse__setTimeout" });
    @export(&Bun__NodeHTTPResponse_onClose, .{ .name = "Bun__NodeHTTPResponse_onClose" });
    @export(&Bun__NodeHTTPResponse_setClosed, .{ .name = "Bun__NodeHTTPResponse_setClosed" });
    @export(&Bun__NodeHTTPResponse_setSocketDestroyed, .{ .name = "Bun__NodeHTTPResponse_setSocketDestroyed" });
    @export(&Bun__NodeHTTPResponse_markDisplaced, .{ .name = "Bun__NodeHTTPResponse_markDisplaced" });
    @export(&Bun__NodeHTTPResponse_markUpgradedDisplaced, .{ .name = "Bun__NodeHTTPResponse_markUpgradedDisplaced" });
    @export(&Bun__NodeHTTPResponse_setQueued, .{ .name = "Bun__NodeHTTPResponse_setQueued" });
    @export(&Bun__NodeHTTPResponse_activatePipeline, .{ .name = "Bun__NodeHTTPResponse_activatePipeline" });
    @export(&Bun__NodeHTTPResponse_isClosedOrCompleted, .{ .name = "Bun__NodeHTTPResponse_isClosedOrCompleted" });
    @export(&Bun__NodeHTTPResponse_onTrailer, .{ .name = "Bun__NodeHTTPResponse_onTrailer" });
    @export(&Bun__NodeHTTPResponse_setHasRawSocketWrite, .{ .name = "Bun__NodeHTTPResponse_setHasRawSocketWrite" });
}
static fn Bun__NodeHTTPResponse_setHasRawSocketWrite(response: *NodeHTTPResponse, pending: bool) callconv(.c) {
    if (response.flags.has_raw_socket_write == pending) return;
    response.flags.has_raw_socket_write = pending;
    const vm = jsc.VirtualMachine.get();
    if (pending) {
        if (!response.flags.socket_closed && !response.flags.upgraded && !response.poll_ref.has) {
            response.poll_ref.ref(vm);
        }
    } else if (response.flags.ended && response.flags.is_data_buffered_during_pause && !response.hasUnflushedWrite()) {
        response.poll_ref.unref(vm);
    }
}
static fn Bun__NodeHTTPResponse_onTrailer(response: *NodeHTTPResponse, name: [*]const u8, name_len: usize, value: [*]const u8, value_len: usize) callconv(.c) {
    const nl = name_len;
    const vl = value_len;
    const name_slice = unsafe { name[0..nl] };
    const value_slice = unsafe { value[0..vl] };
    const name_copy = bun.handleOom(dupeBytes(name_slice));
    const value_copy = bun.handleOom(dupeBytes(value_slice));
    const pair: [2][]const u8 = [ name_copy, value_copy ];
    bun.handleOom(response.raw_trailers.appendSlice(&pair));
}
static fn Bun__NodeHTTPResponse_onClose(response: *NodeHTTPResponse, js_value: jsc.JSValue) callconv(.c) { response.onAbort(js_value); }
static fn Bun__NodeHTTPResponse_setClosed(response: *NodeHTTPResponse) callconv(.c) {
    response.flags.socket_closed = true;
    response.upgraded_fd = bun.invalid_fd;
    response.clearPendingPinnedWrite(jsc.VirtualMachine.get().global, .zero);
    deinitHeldOps(&response.held_ops);
    response.held_ops = std.array_list.Managed(HeldOp).init(bun.default_allocator);
    response.raw_response = null;
    if (response.body_read_ref.has) { response.body_read_ref.unref(jsc.VirtualMachine.get()); response.body_read_state = .done; }
    response.markRequestAsDoneIfNecessary();
}
static fn Bun__NodeHTTPResponse_setSocketDestroyed(response: *NodeHTTPResponse) callconv(.c) {
    response.flags.socket_destroyed = true;
}
static fn markDisplacedCommon(response: *NodeHTTPResponse) {
    response.raw_response = null;
    response.is_queued = false;
    response.flags.socket_closed = true;
    response.upgraded_fd = bun.invalid_fd;
    response.flags.upgraded = true;
    deinitHeldOps(&response.held_ops);
    response.held_ops = std.array_list.Managed(HeldOp).init(bun.default_allocator);
    if (response.body_read_ref.has) { response.body_read_ref.unref(jsc.VirtualMachine.get()); response.body_read_state = .done; }
    response.promise.deinit();
    response.markRequestAsDoneIfNecessary();
}
static fn Bun__NodeHTTPResponse_markDisplaced(response: *NodeHTTPResponse) callconv(.c) {
    if (!response.flags.socket_closed && !response.flags.upgraded) {
        if (raw_response := response.raw_response) raw_response.clearOnWritable();
    }
    const globalObject = jsc.VirtualMachine.get().global;
    if (!response.is_queued) {
        const this_value = response.getThisValue();
        if (this_value != .zero) js.onWritableSetCached(this_value, globalObject, .zero);
    }
    response.spillPendingPinnedWrite(globalObject);
    markDisplacedCommon(response);
}
static fn Bun__NodeHTTPResponse_markUpgradedDisplaced(response: *NodeHTTPResponse) callconv(.c) { response.clearPendingPinnedWrite(jsc.VirtualMachine.get().global, .zero); markDisplacedCommon(response); }
static fn Bun__NodeHTTPResponse_setQueued(response: *NodeHTTPResponse, queued: bool) callconv(.c) { response.is_queued = queued; }
static fn Bun__NodeHTTPResponse_isClosedOrCompleted(response: *NodeHTTPResponse) callconv(.c): bool { return response.flags.request_has_completed || response.flags.socket_closed || response.flags.upgraded; }
static fn Bun__NodeHTTPResponse_activatePipeline(response: *NodeHTTPResponse, is_connection_close: bool, is_ancient_http: bool) callconv(.c): bool {
    if (response.flags.request_has_completed || response.flags.socket_closed || response.flags.upgraded) return false;
    response.is_queued = false;
    if (raw_response := response.raw_response) {
        const use_close = response.is_connection_close || is_connection_close;
        const use_ancient = response.is_ancient_http || is_ancient_http;
        switch (raw_response) {
            .TCP => |r| NodeHTTPResponse__resetForPipeline(0, unsafe { @ptrCast(r) }, use_close, use_ancient),
            .SSL => |r| NodeHTTPResponse__resetForPipeline(1, unsafe { @ptrCast(r) }, use_close, use_ancient),
            .H3 => {},
            .H2 => {},
        }
        response.setOnAbortedHandler();
        if (response.held_ops.items.len > 0) {
            let ops = response.held_ops;
            response.held_ops = std.array_list.Managed(HeldOp).init(bun.default_allocator);
            raw_response.corked(replayHeldOpsCorked, .{ response, raw_response, &ops });
            deinitHeldOps(&ops);
        }
        return true;
    }
    return false;
}
}
pub export fn Bun__NodeHTTPRequest__onResolve(globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame) callconv(jsc.conv): jsc.JSValue {
    log("onResolve", {});
    const arguments = callframe.arguments_old(2).slice();
    const resp: *NodeHTTPResponse = arguments[1].@"as"(NodeHTTPResponse).?;
    resp.promise.deinit();
    const _guard_deref = DerefGuard<NodeHTTPResponse>{ ptr: resp };
    resp.maybeStopReadingBody(globalObject.bunVM(), arguments[1]);
    if (!resp.isDone() && !resp.flags.socket_destroyed && !resp.flags.pending_abort && !resp.flags.upgraded && resp.raw_response != null) {
        const this_value = resp.getThisValue();
        if (this_value != .zero) {
            js.onAbortedSetCached(this_value, globalObject, .zero);
        }
        log("clearOnData", {});
        if (raw_response := resp.raw_response) {
            raw_response.clearOnData();
            if (resp.body_read_ref.has) { resp.body_read_ref.unref(globalObject.bunVM()); resp.body_read_state = .done; }
            raw_response.clearOnWritable();
            raw_response.clearTimeout();
            if (raw_response.state().isResponsePending()) {
                raw_response.endWithoutBody(raw_response.state().isHttpConnectionClose());
            }
        }
        resp.onRequestComplete();
    }
    return .js_undefined;
}
pub export fn Bun__NodeHTTPRequest__onReject(globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame) callconv(jsc.conv): jsc.JSValue {
    const arguments = callframe.arguments_old(2).slice();
    const e = arguments[0];
    const resp: *NodeHTTPResponse = arguments[1].@"as"(NodeHTTPResponse).?;
    resp.promise.deinit();
    resp.maybeStopReadingBody(globalObject.bunVM(), arguments[1]);
    const _guard_deref = DerefGuard<NodeHTTPResponse>{ ptr: resp };
    if (!resp.isDone() && !resp.flags.socket_destroyed && !resp.flags.pending_abort && !resp.flags.upgraded && resp.raw_response != null) {
        const this_value = resp.getThisValue();
        if (this_value != .zero) {
            js.onAbortedSetCached(this_value, globalObject, .zero);
        }
        log("clearOnData", {});
        if (raw_response := resp.raw_response) {
            raw_response.clearOnData();
            if (resp.body_read_ref.has) { resp.body_read_ref.unref(globalObject.bunVM()); resp.body_read_state = .done; }
            raw_response.clearOnWritable();
            raw_response.clearTimeout();
            if (raw_response.state().isHttpWriteCalled()) {
                resp.clearPendingPinnedWrite(globalObject, .zero);
                raw_response.clearAborted();
                if (raw_response.isParsingThis()) {
                    resp.flags.pending_abort = true;
                    raw_response.deferForceClose();
                } else {
                    resp.flags.socket_closed = true;
                    resp.upgraded_fd = bun.invalid_fd;
                    raw_response.forceClose();
                }
            } else {
                if (!raw_response.state().isHttpStatusCalled()) {
                    raw_response.writeStatus("500 Internal Server Error");
                }
                raw_response.endStream(raw_response.state().isHttpConnectionClose());
            }
        }
        resp.onRequestComplete();
    }
    * = globalObject.bunVM().uncaughtException(globalObject, e, true);
    return .js_undefined;
}