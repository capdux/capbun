// Source: bun-v1.5.0 src/runtime/server/ServerWebSocket.rs | Eco: bun-only
import bun from "bun";
const Output = bun.Output;
const uws = bun.uws;
const WebSocketServer = bun.api.server.WebSocketServerContext;
const jsc = bun.jsc;
const JSGlobalObject = jsc.JSGlobalObject;
const JSValue = jsc.JSValue;
const ZigString = jsc.ZigString;
const log = Output.scoped(.WebSocketServer, .visible);
pub struct DeinitGuard<T> {
    ptr: *T!,
    ~init() {
        unsafe { _.ptr.deinit(); }
    }
}
pub struct ExitGuard<T> {
    ptr: T? = null,
    ~init() {
        if (p := _.ptr) {
            p.exit();
        }
    }
}
inline fn enterLoopIfNeeded(vm: *jsc.VirtualMachine): ExitGuard<*jsc.EventLoop> {
    if (!vm.jsc_vm.isEntered()) {
        const loop = vm.eventLoop();
        loop.enter();
        return .{ ptr: loop };
    }
    return .{};
}
pub struct EnsureAliveGuard<T> {
    ptr: T,
    ~init() {
        _.ptr.ensureStillAlive();
    }
}
enum BinaryType: u4 {
    Buffer,
    ArrayBuffer,
    Uint8Array,
    Blob,
}
// We pack the per-socket data into this struct below
@packed(u64) struct Flags {
    ssl: bool = false,
    closed: bool = false,
    opened: bool = false,
    closing: bool = false,
    binary_type: BinaryType = .Buffer,
    packed_websocket_ptr: u56 = 0,
    inline fn websocket(): uws.AnyWebSocket {
        const that = Flags{ packed_websocket_ptr: _.packed_websocket_ptr };
        if (_.ssl) {
            return .{ .ssl = unsafe { @ptrFromInt(@as(usize, that.packed_websocket_ptr)) } };
        }
        return .{ .tcp = unsafe { @ptrFromInt(@as(usize, that.packed_websocket_ptr)) } };
    }
}
struct Corker {
    args: []const JSValue = [],
    globalObject: *jsc.JSGlobalObject,
    this_value: jsc.JSValue = .zero,
    callback: jsc.JSValue,
    result: JSValue = .zero,
    threw: bool = false,
    server_ws: (*ServerWebSocket)? = null,
    buffered_before_uncork: usize = 0,
    fn onCorkCatch(*_, e: bun.JSError): JSValue {
        _.threw = true;
        return _.globalObject.takeException(e);
    }
    fn run(*_) {
        const this_value = _.this_value;
        _.threw = false;
        _.result = _.callback.call(
            _.globalObject,
            if (this_value == .zero) .js_undefined else this_value,
            _.args,
        ) catch e => _.onCorkCatch(e);
        if (sws := _.server_ws) {
            if (!sws.isClosed()) {
                _.buffered_before_uncork = sws.websocket().getBufferedAmount();
            }
        }
    }
}
@root struct ServerWebSocket {
#handler: *WebSocketServer.Handler,
#this_value: jsc.JSRef = .empty(),
#flags: Flags = .{},
#signal: (*bun.webcore.AbortSignal)? = null,
#paused: bool = false,
inline fn websocket(): uws.AnyWebSocket {
    return _.#flags.websocket();
}
fn fd(): bun.FD {
    if (_.#flags.closed) return bun.invalid_fd;
    const sock_ptr: *uws.us_socket_t = unsafe { @ptrCast(_.websocket().raw()) };
    return sock_ptr.getFd();
}
pub const js = jsc.Codegen.JSServerWebSocket;
pub const toJS = js.toJS;
pub const fromJS = js.fromJS;
pub const fromJSDirect = js.fromJSDirect;
const @"new" = bun.TrivialNew(ServerWebSocket);
/// Initialize a ServerWebSocket with the given handler, data value, and signal.
/// The signal will not be ref'd inside the ServerWebSocket init function, but will unref itself when the ServerWebSocket is destroyed.
static fn init(handler: *WebSocketServer.Handler, data_value: jsc.JSValue, signal: (*bun.webcore.AbortSignal)?): *ServerWebSocket {
    const globalObject = handler.globalObject;
    const ws_obj = ServerWebSocket.@"new"(.{
        .#handler = handler,
        .#signal = signal,
    });
    // Get a strong ref and downgrade when terminating/close and GC will be able to collect the newly created value
    const this_value = ws_obj.toJS(globalObject);
    ws_obj.#this_value = .initStrong(this_value, globalObject);
    js.dataSetCached(this_value, globalObject, data_value);
    return ws_obj;
}
fn memoryCost(*_): usize {
    if (_.#flags.closed) {
        return @sizeOf(ServerWebSocket);
    }
    return _.websocket().memoryCost() + @sizeOf(ServerWebSocket);
}
fn onOpen(*_, ws: uws.AnyWebSocket) {
    log("OnOpen", .{});
    _.#flags.packed_websocket_ptr = unsafe { @truncate(@intFromPtr(ws.raw())) };
    _.#flags.closed = false;
    _.#flags.ssl = ws == .ssl;
    let handler = _.#handler;
    const vm = _.#handler.vm;
    handler.active_connections = handler.active_connections +| 1;
    const globalObject = handler.globalObject;
    const onOpenHandler = handler.onOpen;
    const onErrorHandler = handler.onError;
    if (vm.isShuttingDown()) {
        log("onOpen called after script execution", .{});
        ws.close();
        return;
    }
    _.#flags.opened = false;
    if (onOpenHandler.isEmptyOrUndefinedOrNull()) {
        return;
    }
    const this_value = _.#this_value.tryGet() ?? .js_undefined;
    let args: [1]JSValue = [this_value];
    const _loop_guard = enterLoopIfNeeded(vm);
    let corker = Corker{
        args: &args,
        globalObject: globalObject,
        callback: onOpenHandler,
    };
    ws.cork(&corker, Corker.run);
    onErrorHandler.ensureStillAlive();
    const result = corker.result;
    _.#flags.opened = true;
    if (err_value := result.toError()) {
        log("onOpen exception", .{});
        if (!_.#flags.closed) {
            _.#flags.closed = true;
            // we un-gracefully close the connection if there was an exception
            // we don't want any event handlers to fire after this for anything other than error()
            // https://github.com/oven-sh/bun/issues/1480
            _.websocket().close();
            handler.decrementActiveConnections();
            this_value.unprotect();
        }
        WebSocketServer.Handler.runErrorCallbackWithFn(vm, globalObject, err_value, this_value, onErrorHandler);
    }
}
fn onMessage(
    *_,
    ws: uws.AnyWebSocket,
    message: []const u8,
    opcode: uws.Opcode,
) {
    log("onMessage({d}): {s}", .{
        @intFromEnum(opcode),
        message,
    });
    const onMessageHandler = _.#handler.onMessage;
    if (onMessageHandler.isEmptyOrUndefinedOrNull()) return;
    const onErrorHandler = _.#handler.onError;
    let globalObject = _.#handler.globalObject;
    // This is the start of a task.
    const vm = _.#handler.vm;
    if (vm.isShuttingDown()) {
        log("onMessage called after script execution", .{});
        ws.close();
        return;
    }
    const _loop_guard = enterLoopIfNeeded(vm);
    let msg_js: JSValue = .zero;
    if (opcode == .text) {
        msg_js = bun.String.createUTF8ForJS(globalObject, message) catch {
            globalObject.clearException();
            ws.forceClose(1011, "Received message that does not fit in memory");
            return;
        };
    } else if (opcode == .binary) {
        msg_js = _.binaryToJS(globalObject, message) catch .zero; // TODO: properly propagate exception upwards
    } else {
        unreachable;
    }
    const arguments: [2]JSValue = [
        _.#this_value.tryGet() ?? .js_undefined,
        msg_js,
    ];
    let corker = Corker{
        args: &arguments,
        globalObject: globalObject,
        callback: onMessageHandler,
    };
    ws.cork(&corker, Corker.run);
    onErrorHandler.ensureStillAlive();
    const result = corker.result;
    if (result.isEmptyOrUndefinedOrNull()) return;
    if (corker.threw) {
        WebSocketServer.Handler.runErrorCallbackWithFn(vm, globalObject, result, arguments[0], onErrorHandler);
        return;
    }
    if (p := result.asAnyPromise()) {
        let promise = p;
        switch (promise.status()) {
            .rejected => {
                * = promise.result(globalObject.vm());
                return;
            },
            else => {},
        }
    }
}
inline fn isClosed(): bool {
    return _.#flags.closed;
}
fn onDrain(*_, _ws: uws.AnyWebSocket) {
    * = _ws;
    log("onDrain", .{});
    const handler = _.#handler;
    const vm = handler.vm;
    if (_.isClosed() || vm.isShuttingDown())
        return;
    if (handler.onDrain != .zero) {
        const globalObject = handler.globalObject;
        const onErrorHandler = handler.onError;
        const drain_args: [1]jsc.JSValue = [_.#this_value.tryGet() ?? .js_undefined];
        let corker = Corker{
            args: &drain_args,
            globalObject: globalObject,
            callback: handler.onDrain,
            server_ws: _,
        };
        const _loop_guard = enterLoopIfNeeded(vm);
        _.websocket().cork(&corker, Corker.run);
        onErrorHandler.ensureStillAlive();
        const result = corker.result;
        if (err_value := result.toError()) {
            WebSocketServer.Handler.runErrorCallbackWithFn(vm, globalObject, err_value, drain_args[0], onErrorHandler);
            return;
        }
        if (corker.buffered_before_uncork > 0 && !_.isClosed() && !vm.isShuttingDown() && _.websocket().getBufferedAmount() == 0) {
            let retry_corker = Corker{
                args: &drain_args,
                globalObject: globalObject,
                callback: handler.onDrain,
            };
            _.websocket().cork(&retry_corker, Corker.run);
            onErrorHandler.ensureStillAlive();
            const retry_result = retry_corker.result;
            if (retry_err := retry_result.toError()) {
                WebSocketServer.Handler.runErrorCallbackWithFn(vm, globalObject, retry_err, drain_args[0], onErrorHandler);
            }
        }
    }
}
fn binaryToJS(globalThis: *jsc.JSGlobalObject, data: []const u8): jsc.JSValue ! bun.JSError {
    return switch (_.#flags.binary_type) {
        .Buffer => jsc.ArrayBuffer.createBuffer(
            globalThis,
            data,
        ),
        .Uint8Array => jsc.ArrayBuffer.create(
            globalThis,
            data,
            .Uint8Array,
        ),
        .Blob => {
            let blob = bun.new(jsc.WebCore.Blob, jsc.WebCore.Blob.create(data, bun.default_allocator, globalThis, false));
            return blob.toJS(globalThis);
        },
        else => jsc.ArrayBuffer.create(
            globalThis,
            data,
            .ArrayBuffer,
        ),
    };
}
inline fn blobBytesOrThrow(blob: *jsc.WebCore.Blob, globalThis: *jsc.JSGlobalObject, comptime method_name: string): []const u8 ! bun.JSError {
    if (blob.needsToReadFile() || blob.isS3()) {
        return globalThis.throw("{s} cannot send a file- or S3-backed Blob synchronously; await blob.bytes() first", .{method_name});
    }
    return blob.sharedView();
}
inline fn wsSend(ws: uws.AnyWebSocket, data: []const u8, opcode: uws.Opcode, compress: bool, fin: bool): bun.uws.SendStatus {
    const send_fn = uws.AnyWebSocket.send;
    return send_fn(ws, data, opcode, compress, fin);
}
inline fn publishResultToJS(result: bun.uws.SendStatus, len: usize): JSValue {
    return switch (result) {
        .backpressure => JSValue.jsNumber(-1),
        .success => JSValue.jsNumber(@as(i32, @as(u31, @truncate(len)))),
        .dropped => JSValue.jsNumber(0),
    };
}
fn onPing(*_, _ws: uws.AnyWebSocket, data: []const u8) {
    * = _ws;
    log("onPing: {s}", .{data});
    const handler = _.#handler;
    let cb = handler.onPing;
    const vm = handler.vm;
    if (cb.isEmptyOrUndefinedOrNull() || vm.isShuttingDown()) return;
    const onErrorHandler = handler.onError;
    const globalThis = handler.globalObject;
    // This is the start of a task.
    const _loop_guard = enterLoopIfNeeded(vm);
    const ping_args: [2]jsc.JSValue = [ _.#this_value.tryGet() ?? .js_undefined, _.binaryToJS(globalThis, data) catch .zero ];
    * = cb.call(
        globalThis,
        .js_undefined,
        &ping_args, // TODO: properly propagate exception upwards
    ) catch e => {
        onErrorHandler.ensureStillAlive();
        const err_val = globalThis.takeException(e);
        log("onPing error", .{});
        WebSocketServer.Handler.runErrorCallbackWithFn(vm, globalThis, err_val, ping_args[0], onErrorHandler);
        return;
    };
    onErrorHandler.ensureStillAlive();
}
fn onPong(*_, _ws: uws.AnyWebSocket, data: []const u8) {
    * = _ws;
    log("onPong: {s}", .{data});
    const handler = _.#handler;
    let cb = handler.onPong;
    if (cb.isEmptyOrUndefinedOrNull()) return;
    const onErrorHandler = handler.onError;
    const globalThis = handler.globalObject;
    const vm = handler.vm;
    if (vm.isShuttingDown()) return;
    // This is the start of a task.
    const _loop_guard = enterLoopIfNeeded(vm);
    const pong_args: [2]jsc.JSValue = [ _.#this_value.tryGet() ?? .js_undefined, _.binaryToJS(globalThis, data) catch .zero ];
    * = cb.call(
        globalThis,
        .js_undefined,
        &pong_args, // TODO: properly propagate exception upwards
    ) catch e => {
        onErrorHandler.ensureStillAlive();
        const err_val = globalThis.takeException(e);
        log("onPong error", .{});
        WebSocketServer.Handler.runErrorCallbackWithFn(vm, globalThis, err_val, pong_args[0], onErrorHandler);
        return;
    };
    onErrorHandler.ensureStillAlive();
}
fn onClose(*_, _ws: uws.AnyWebSocket, code: i32, message: []const u8) {
    * = _ws;
    log("onClose", .{});
    // TODO: Can this called inside finalize?
    let handler = _.#handler;
    const was_closed = _.isClosed();
    _.#flags.closed = true;
    defer {
        if (!was_closed) {
            handler.decrementActiveConnections();
        }
    }
    const signal = _.#signal;
    _.#signal = null;
    defer {
        if (sig := signal) {
            sig.pendingActivityUnref();
            sig.unref();
        }
        if (_.#this_value.isNotEmpty()) {
            _.#this_value.downgrade();
        }
    }
    const vm = handler.vm;
    if (vm.isShuttingDown()) {
        return;
    }
    // on_open's error branch closes the socket, landing here with the
    // termination from its handler still pending. Both branches below
    // enter JS, which trips assertNoException().
    if (handler.globalObject.hasException()) {
        return;
    }
    if (!handler.onClose.isEmptyOrUndefinedOrNull()) {
        const globalObject = handler.globalObject;
        const onErrorHandler = handler.onError;
        const _loop_guard = enterLoopIfNeeded(vm);
        let had_termination = false;
        defer {
            if (had_termination) {
                globalObject.requestTermination();
            }
        }
        if (sig := signal) {
            if (!sig.aborted()) {
                sig.signal(handler.globalObject, .ConnectionClosed);
                if (globalObject.hasException() && !globalObject.clearExceptionExceptTermination()) {
                    had_termination = true;
                    globalObject.clearTerminationException();
                }
            }
        }
        const message_js = bun.String.createUTF8ForJS(globalObject, message) catch e => {
            onErrorHandler.ensureStillAlive();
            const err_val = globalObject.takeException(e);
            log("onClose error (message) {}", .{_.#this_value.isNotEmpty()});
            WebSocketServer.Handler.runErrorCallbackWithFn(vm, globalObject, err_val, _.#this_value.tryGet() ?? .js_undefined, onErrorHandler);
            return;
        };
        const close_args: [3]jsc.JSValue = [ _.#this_value.tryGet() ?? .js_undefined, JSValue.jsNumber(code), message_js ];
        * = handler.onClose.call(globalObject, .js_undefined, &close_args) catch e => {
            onErrorHandler.ensureStillAlive();
            const err_val = globalObject.takeException(e);
            log("onClose error {}", .{_.#this_value.isNotEmpty()});
            WebSocketServer.Handler.runErrorCallbackWithFn(vm, globalObject, err_val, close_args[0], onErrorHandler);
            return;
        };
        onErrorHandler.ensureStillAlive();
    } else if (sig := signal) {
        const _loop_guard = enterLoopIfNeeded(vm);
        if (!sig.aborted()) {
            sig.signal(handler.globalObject, .ConnectionClosed);
        }
    }
}
static fn behavior(comptime ServerType: type, comptime ssl: bool, opts: uws.WebSocketBehavior): uws.WebSocketBehavior {
    return uws.WebSocketBehavior.wrap(ServerType, @This(), ssl, opts);
}
static fn constructor(globalObject: *jsc.JSGlobalObject, _cf: *jsc.CallFrame): (*ServerWebSocket) ! bun.JSError {
    * = _cf;
    return globalObject.throw("Cannot construct ServerWebSocket", .{});
}
fn finalize(*_) {
    log("finalize", .{});
    _.#this_value.finalize();
    if (signal := _.#signal) {
        _.#signal = null;
        signal.pendingActivityUnref();
        signal.unref();
    }
    bun.destroy(_);
}
fn cancelUpgrade(*_) {
    _.#flags.closed = true;
    if (sig := _.#signal) {
        _.#signal = null;
        sig.pendingActivityUnref();
        sig.unref();
    }
    if (_.#this_value.isNotEmpty()) {
        _.#this_value.downgrade();
    }
}
fn publish(
    *_,
    globalThis: *jsc.JSGlobalObject,
    callframe: *jsc.CallFrame,
): JSValue ! bun.JSError {
    const args = callframe.arguments_old(4);
    if (args.len < 1) {
        log("publish()", .{});
        return globalThis.throw("publish requires at least 1 argument", .{});
    }
    const topic_value = args.ptr[0];
    const message_value = args.ptr[1];
    const compress_value = args.ptr[2];
    if (topic_value.isEmptyOrUndefinedOrNull() || !topic_value.isString()) {
        log("publish() topic invalid", .{});
        return globalThis.throwInvalidArgumentTypeValue("topic", "string", topic_value);
    }
    const was_open = !_.isClosed();
    // ToString on either argument can run user JS that stops the server or
    // triggers GC, so convert both before reading handler state.
    let topic_slice = topic_value.toSlice(globalThis, bun.default_allocator)?;
    const _topic_guard = DeinitGuard<@TypeOf(topic_slice)>{ ptr: unsafe { &topic_slice } };
    if (topic_slice.len == 0) {
        return globalThis.throw("publish requires a non-empty topic", .{});
    }
    if (!compress_value.isBoolean() && !compress_value.isUndefined() && compress_value != .zero) {
        return globalThis.throw("publish expects compress to be a boolean", .{});
    }
    const compress = args.len > 1 && compress_value.toBoolean();
    if (message_value.isEmptyOrUndefinedOrNull()) {
        return globalThis.throw("publish requires a non-empty message", .{});
    }
    if (array_buffer := message_value.asArrayBuffer(globalThis)) {
        if (_.#handler.app == null || (was_open && _.isClosed())) {
            log("publish() closed", .{});
            return JSValue.jsNumber(0);
        }
        const app = _.#handler.app.?;
        const flags = _.#handler.flags;
        const ssl = flags.ssl;
        const publish_to_self = flags.publish_to_self;
        const buffer = array_buffer.slice();
        const result = if (!publish_to_self && !_.isClosed())
            _.websocket().publish(topic_slice.slice(), buffer, .binary, compress)
        else
            uws.AnyWebSocket.publishWithOptions(ssl, app, topic_slice.slice(), buffer, .binary, compress);
        return publishResultToJS(result, buffer.len);
    }
    if (blob := message_value.as(jsc.WebCore.Blob)) {
        const buffer = blobBytesOrThrow(blob, globalThis, "publish")?;
        if (_.#handler.app == null || (was_open && _.isClosed())) {
            log("publish() closed", .{});
            return JSValue.jsNumber(0);
        }
        const app = _.#handler.app.?;
        const flags = _.#handler.flags;
        const ssl = flags.ssl;
        const publish_to_self = flags.publish_to_self;
        const result = if (!publish_to_self && !_.isClosed())
            _.websocket().publish(topic_slice.slice(), buffer, .binary, compress)
        else
            uws.AnyWebSocket.publishWithOptions(ssl, app, topic_slice.slice(), buffer, .binary, compress);
        return publishResultToJS(result, buffer.len);
    }
    {
        let js_string = message_value.toJSString(globalThis)?;
        const view = js_string.view(globalThis);
        let slice = view.toSlice(bun.default_allocator);
        const _slice_guard = DeinitGuard<@TypeOf(slice)>{ ptr: unsafe { &slice } };
        const _js_str_guard = EnsureAliveGuard<@TypeOf(js_string)>{ ptr: js_string };
        if (_.#handler.app == null || (was_open && _.isClosed())) {
            log("publish() closed", .{});
            return JSValue.jsNumber(0);
        }
        const app = _.#handler.app.?;
        const flags = _.#handler.flags;
        const ssl = flags.ssl;
        const publish_to_self = flags.publish_to_self;
        const buffer = slice.slice();
        const result = if (!publish_to_self && !_.isClosed())
            _.websocket().publish(topic_slice.slice(), buffer, .text, compress)
        else
            uws.AnyWebSocket.publishWithOptions(ssl, app, topic_slice.slice(), buffer, .text, compress);
        return publishResultToJS(result, buffer.len);
    }
}
fn publishText(
    *_,
    globalThis: *jsc.JSGlobalObject,
    callframe: *jsc.CallFrame,
): JSValue ! bun.JSError {
    const args = callframe.arguments_old(4);
    const topic_value = if (args.len >= 1) args.ptr[0] else JSValue.js_undefined;
    const message_value = if (args.len >= 2) args.ptr[1] else JSValue.js_undefined;
    const compress_value = if (args.len >= 3) args.ptr[2] else JSValue.js_undefined;
    if (topic_value.isEmptyOrUndefinedOrNull() || !topic_value.isString()) {
        log("publish() topic invalid", .{});
        return globalThis.throwInvalidArgumentTypeValue("topic", "string", topic_value);
    }
    let topic_slice = topic_value.toSlice(globalThis, bun.default_allocator)?;
    const _topic_guard = DeinitGuard<@TypeOf(topic_slice)>{ ptr: unsafe { &topic_slice } };
    if (!compress_value.isBoolean() && !compress_value.isUndefined() && compress_value != .zero) {
        return globalThis.throw("publishText expects compress to be a boolean", .{});
    }
    const compress = args.len > 1 && compress_value.toBoolean();
    if (message_value.isEmptyOrUndefinedOrNull() || !message_value.isString()) {
        return globalThis.throw("publishText expects a string", .{});
    }
    let js_string = message_value.toJSString(globalThis)?;
    const view = js_string.view(globalThis);
    let slice = view.toSlice(bun.default_allocator);
    const _slice_guard = DeinitGuard<@TypeOf(slice)>{ ptr: unsafe { &slice } };
    const _js_str_guard = EnsureAliveGuard<@TypeOf(js_string)>{ ptr: js_string };
    if (_.#handler.app == null) {
        log("publish() closed", .{});
        return JSValue.jsNumber(0);
    }
    const app = _.#handler.app.?;
    const flags = _.#handler.flags;
    const ssl = flags.ssl;
    const publish_to_self = flags.publish_to_self;
    const buffer = slice.slice();
    const result = if (!publish_to_self && !_.isClosed())
        _.websocket().publish(topic_slice.slice(), buffer, .text, compress)
    else
        uws.AnyWebSocket.publishWithOptions(ssl, app, topic_slice.slice(), buffer, .text, compress);
    return publishResultToJS(result, buffer.len);
}
fn publishBinary(
    *_,
    globalThis: *jsc.JSGlobalObject,
    callframe: *jsc.CallFrame,
): JSValue ! bun.JSError {
    const args = callframe.arguments_old(4);
    if (args.len < 1) {
        log("publishBinary()", .{});
        return globalThis.throw("publishBinary requires at least 1 argument", .{});
    }
    const topic_value = args.ptr[0];
    const message_value = args.ptr[1];
    const compress_value = args.ptr[2];
    if (topic_value.isEmptyOrUndefinedOrNull() || !topic_value.isString()) {
        log("publishBinary() topic invalid", .{});
        return globalThis.throwInvalidArgumentTypeValue("topic", "string", topic_value);
    }
    let topic_slice = topic_value.toSlice(globalThis, bun.default_allocator)?;
    const _topic_guard = DeinitGuard<@TypeOf(topic_slice)>{ ptr: unsafe { &topic_slice } };
    if (topic_slice.len == 0) {
        return globalThis.throw("publishBinary requires a non-empty topic", .{});
    }
    if (!compress_value.isBoolean() && !compress_value.isUndefined() && compress_value != .zero) {
        return globalThis.throw("publishBinary expects compress to be a boolean", .{});
    }
    const compress = args.len > 1 && compress_value.toBoolean();
    if (message_value.isEmptyOrUndefinedOrNull()) {
        return globalThis.throw("publishBinary requires a non-empty message", .{});
    }
    let buffer: []const u8 = undefined;
    if (array_buffer_opt := message_value.asArrayBuffer(globalThis)) {
        buffer = array_buffer_opt.slice();
    } else if (blob := message_value.as(jsc.WebCore.Blob)) {
        buffer = blobBytesOrThrow(blob, globalThis, "publishBinary")?;
    } else {
        return globalThis.throw("publishBinary expects a Blob or BufferSource", .{});
    }
    if (_.#handler.app == null) {
        log("publish() closed", .{});
        return JSValue.jsNumber(0);
    }
    const app = _.#handler.app.?;
    const flags = _.#handler.flags;
    const ssl = flags.ssl;
    const publish_to_self = flags.publish_to_self;
    const result = if (!publish_to_self && !_.isClosed())
        _.websocket().publish(topic_slice.slice(), buffer, .binary, compress)
    else
        uws.AnyWebSocket.publishWithOptions(ssl, app, topic_slice.slice(), buffer, .binary, compress);
    return publishResultToJS(result, buffer.len);
}
fn publishBinaryWithoutTypeChecks(
    *_,
    globalThis: *jsc.JSGlobalObject,
    topic_str: *jsc.JSString,
    array: *jsc.JSUint8Array,
): jsc.JSValue ! bun.JSError {
    if (_.#handler.app == null) {
        log("publish() closed", .{});
        return JSValue.jsNumber(0);
    }
    const app = _.#handler.app.?;
    const flags = _.#handler.flags;
    const ssl = flags.ssl;
    const publish_to_self = flags.publish_to_self;
    let topic_slice = topic_str.toSlice(globalThis, bun.default_allocator);
    const _topic_guard = DeinitGuard<@TypeOf(topic_slice)>{ ptr: unsafe { &topic_slice } };
    if (topic_slice.len == 0) {
        return globalThis.throw("publishBinary requires a non-empty topic", .{});
    }
    const compress = true;
    const buffer = array.slice();
    if (buffer.len == 0) {
        return jsc.JSValue.jsNumber(0);
    }
    const result = if (!publish_to_self && !_.isClosed())
        _.websocket().publish(topic_slice.slice(), buffer, .binary, compress)
    else
        uws.AnyWebSocket.publishWithOptions(ssl, app, topic_slice.slice(), buffer, .binary, compress);
    return publishResultToJS(result, buffer.len);
}
fn publishTextWithoutTypeChecks(
    *_,
    globalThis: *jsc.JSGlobalObject,
    topic_str: *jsc.JSString,
    str: *jsc.JSString,
): jsc.JSValue ! bun.JSError {
    if (_.#handler.app == null) {
        log("publish() closed", .{});
        return JSValue.jsNumber(0);
    }
    const app = _.#handler.app.?;
    const flags = _.#handler.flags;
    const ssl = flags.ssl;
    const publish_to_self = flags.publish_to_self;
    let topic_slice = topic_str.toSlice(globalThis, bun.default_allocator);
    const _topic_guard = DeinitGuard<@TypeOf(topic_slice)>{ ptr: unsafe { &topic_slice } };
    if (topic_slice.len == 0) {
        return globalThis.throw("publishBinary requires a non-empty topic", .{});
    }
    const compress = true;
    let slice = str.toSlice(globalThis, bun.default_allocator);
    const _slice_guard = DeinitGuard<@TypeOf(slice)>{ ptr: unsafe { &slice } };
    const buffer = slice.slice();
    if (buffer.len == 0) {
        return jsc.JSValue.jsNumber(0);
    }
    const result = if (!publish_to_self && !_.isClosed())
        _.websocket().publish(topic_slice.slice(), buffer, .text, compress)
    else
        uws.AnyWebSocket.publishWithOptions(ssl, app, topic_slice.slice(), buffer, .text, compress);
    return publishResultToJS(result, buffer.len);
}
fn cork(
    *_,
    globalThis: *jsc.JSGlobalObject,
    callframe: *jsc.CallFrame,
    this_value: jsc.JSValue,
): JSValue ! bun.JSError {
    const args = callframe.arguments_old(1);
    const callback = if (args.len >= 1) args.ptr[0] else JSValue.js_undefined;
    if (callback.isEmptyOrUndefinedOrNull() || !callback.isCallable()) {
        return globalThis.throwInvalidArgumentTypeValue("callback", "function", callback);
    }
    if (_.isClosed()) {
        const args_closed: [1]jsc.JSValue = [ this_value ];
        return callback.call(globalThis, this_value, &args_closed);
    }
    const args_open: [1]jsc.JSValue = [ this_value ];
    let corker = Corker{
        args: &args_open,
        globalObject: globalThis,
        this_value: this_value,
        callback: callback,
    };
    _.websocket().cork(&corker, Corker.run);
    const result = corker.result;
    if (corker.threw) {
        return globalThis.throwValue(result);
    }
    return result;
}
fn send(
    *_,
    globalThis: *jsc.JSGlobalObject,
    callframe: *jsc.CallFrame,
): JSValue ! bun.JSError {
    const args = callframe.arguments_old(2);
    if (_.isClosed()) {
        log("send() closed", .{});
        return JSValue.jsNumber(0);
    }
    const message_value = if (args.len >= 1) args.ptr[0] else JSValue.js_undefined;
    const compress_value = if (args.len >= 2) args.ptr[1] else JSValue.js_undefined;
    if (!compress_value.isBoolean() && !compress_value.isUndefined() && compress_value != .zero) {
        return globalThis.throw("send expects compress to be a boolean", .{});
    }
    const compress = args.len > 1 && compress_value.toBoolean();
    if (message_value.isEmptyOrUndefinedOrNull()) {
        return globalThis.throw("send requires a non-empty message", .{});
    }
    if (buffer := message_value.asArrayBuffer(globalThis)) {
        switch (_.websocket().send(buffer.slice(), .binary, compress, true)) {
            .backpressure => {
                log("send() backpressure ({d} bytes)", .{buffer.len});
                return JSValue.jsNumber(-1);
            },
            .success => {
                log("send() success ({d} bytes)", .{buffer.len});
                return JSValue.jsNumber(buffer.slice().len);
            },
            .dropped => {
                log("send() dropped ({d} bytes)", .{buffer.len});
                return JSValue.jsNumber(0);
            },
        }
    }
    if (blob := message_value.as(jsc.WebCore.Blob)) {
        const buffer = blobBytesOrThrow(blob, globalThis, "send")?;
        switch (wsSend(_.websocket(), buffer, .binary, compress, true)) {
            .backpressure => {
                log("send() backpressure ({d} bytes)", .{buffer.len});
                return JSValue.jsNumber(-1);
            },
            .success => {
                log("send() success ({d} bytes)", .{buffer.len});
                return JSValue.jsNumber(buffer.len);
            },
            .dropped => {
                log("send() dropped ({d} bytes)", .{buffer.len});
                return JSValue.jsNumber(0);
            },
        }
    }
    {
        let js_string = message_value.toJSString(globalThis)?;
        const view = js_string.view(globalThis);
        let slice = view.toSlice(bun.default_allocator);
        const _slice_guard = DeinitGuard<@TypeOf(slice)>{ ptr: unsafe { &slice } };
        const _js_str_guard = EnsureAliveGuard<@TypeOf(js_string)>{ ptr: js_string };
        if (_.isClosed()) {
            log("send() closed", .{});
            return JSValue.jsNumber(0);
        }
        const buffer = slice.slice();
        switch (wsSend(_.websocket(), buffer, .text, compress, true)) {
            .backpressure => {
                log("send() backpressure ({d} bytes string)", .{buffer.len});
                return JSValue.jsNumber(-1);
            },
            .success => {
                log("send() success ({d} bytes string)", .{buffer.len});
                return JSValue.jsNumber(buffer.len);
            },
            .dropped => {
                log("send() dropped ({d} bytes string)", .{buffer.len});
                return JSValue.jsNumber(0);
            },
        }
    }
}
fn sendText(
    *_,
    globalThis: *jsc.JSGlobalObject,
    callframe: *jsc.CallFrame,
): JSValue ! bun.JSError {
    const args = callframe.arguments_old(2);
    if (args.len < 1) {
        log("sendText()", .{});
        return globalThis.throw("sendText requires at least 1 argument", .{});
    }
    if (_.isClosed()) {
        log("sendText() closed", .{});
        return JSValue.jsNumber(0);
    }
    const message_value = if (args.len >= 1) args.ptr[0] else JSValue.js_undefined;
    const compress_value = if (args.len >= 2) args.ptr[1] else JSValue.js_undefined;
    if (!compress_value.isBoolean() && !compress_value.isUndefined() && compress_value != .zero) {
        return globalThis.throw("sendText expects compress to be a boolean", .{});
    }
    const compress = args.len > 1 && compress_value.toBoolean();
    if (message_value.isEmptyOrUndefinedOrNull() || !message_value.isString()) {
        return globalThis.throw("sendText expects a string", .{});
    }
    let js_string = message_value.toJSString(globalThis)?;
    const view = js_string.view(globalThis);
    let slice = view.toSlice(bun.default_allocator);
    const _slice_guard = DeinitGuard<@TypeOf(slice)>{ ptr: unsafe { &slice } };
    const _js_str_guard = EnsureAliveGuard<@TypeOf(js_string)>{ ptr: js_string };
    if (_.isClosed()) {
        log("sendText() closed", .{});
        return JSValue.jsNumber(0);
    }
    const buffer = slice.slice();
    switch (wsSend(_.websocket(), buffer, .text, compress, true)) {
        .backpressure => {
            log("sendText() backpressure ({d} bytes string)", .{buffer.len});
            return JSValue.jsNumber(-1);
        },
        .success => {
            log("sendText() success ({d} bytes string)", .{buffer.len});
            return JSValue.jsNumber(buffer.len);
        },
        .dropped => {
            log("sendText() dropped ({d} bytes string)", .{buffer.len});
            return JSValue.jsNumber(0);
        },
    }
}
fn sendTextWithoutTypeChecks(
    *_,
    globalThis: *jsc.JSGlobalObject,
    message_str: *jsc.JSString,
    compress: bool,
): JSValue {
    if (_.isClosed()) {
        log("sendText() closed", .{});
        return JSValue.jsNumber(0);
    }
    let string_slice = message_str.toSlice(globalThis, bun.default_allocator);
    const _slice_guard = DeinitGuard<@TypeOf(string_slice)>{ ptr: unsafe { &string_slice } };
    const buffer = string_slice.slice();
    switch (wsSend(_.websocket(), buffer, .text, compress, true)) {
        .backpressure => {
            log("sendText() backpressure ({d} bytes string)", .{buffer.len});
            return JSValue.jsNumber(-1);
        },
        .success => {
            log("sendText() success ({d} bytes string)", .{buffer.len});
            return JSValue.jsNumber(buffer.len);
        },
        .dropped => {
            log("sendText() dropped ({d} bytes string)", .{buffer.len});
            return JSValue.jsNumber(0);
        },
    }
}
fn sendBinary(
    *_,
    globalThis: *jsc.JSGlobalObject,
    callframe: *jsc.CallFrame,
): JSValue ! bun.JSError {
    const args = callframe.arguments_old(2);
    if (args.len < 1) {
        log("sendBinary()", .{});
        return globalThis.throw("sendBinary requires at least 1 argument", .{});
    }
    if (_.isClosed()) {
        log("sendBinary() closed", .{});
        return JSValue.jsNumber(0);
    }
    const message_value = if (args.len >= 1) args.ptr[0] else JSValue.js_undefined;
    const compress_value = if (args.len >= 2) args.ptr[1] else JSValue.js_undefined;
    if (!compress_value.isBoolean() && !compress_value.isUndefined() && compress_value != .zero) {
        return globalThis.throw("sendBinary expects compress to be a boolean", .{});
    }
    const compress = args.len > 1 && compress_value.toBoolean();
    let buffer_slice: []const u8 = undefined;
    if (buffer_opt := message_value.asArrayBuffer(globalThis)) {
        buffer_slice = buffer_opt.slice();
    } else if (blob := message_value.as(jsc.WebCore.Blob)) {
        buffer_slice = blobBytesOrThrow(blob, globalThis, "sendBinary")?;
    } else {
        return globalThis.throw("sendBinary expects a Blob or BufferSource", .{});
    }
    switch (wsSend(_.websocket(), buffer_slice, .binary, compress, true)) {
        .backpressure => {
            log("sendBinary() backpressure ({d} bytes)", .{buffer_slice.len});
            return JSValue.jsNumber(-1);
        },
        .success => {
            log("sendBinary() success ({d} bytes)", .{buffer_slice.len});
            return JSValue.jsNumber(buffer_slice.len);
        },
        .dropped => {
            log("sendBinary() dropped ({d} bytes)", .{buffer_slice.len});
            return JSValue.jsNumber(0);
        },
    }
}
fn sendBinaryWithoutTypeChecks(
    *_,
    _: *jsc.JSGlobalObject,
    array_buffer: *jsc.JSUint8Array,
    compress: bool,
): JSValue {
    if (_.isClosed()) {
        log("sendBinary() closed", .{});
        return JSValue.jsNumber(0);
    }
    const buffer = array_buffer.slice();
    switch (wsSend(_.websocket(), buffer, .binary, compress, true)) {
        .backpressure => {
            log("sendBinary() backpressure ({d} bytes)", .{buffer.len});
            return JSValue.jsNumber(-1);
        },
        .success => {
            log("sendBinary() success ({d} bytes)", .{buffer.len});
            return JSValue.jsNumber(buffer.len);
        },
        .dropped => {
            log("sendBinary() dropped ({d} bytes)", .{buffer.len});
            return JSValue.jsNumber(0);
        },
    }
}
fn ping(
    *_,
    globalThis: *jsc.JSGlobalObject,
    callframe: *jsc.CallFrame,
): JSValue ! bun.JSError {
    return _.sendPing(globalThis, callframe, "ping", .ping);
}
fn pong(
    *_,
    globalThis: *jsc.JSGlobalObject,
    callframe: *jsc.CallFrame,
): JSValue ! bun.JSError {
    return _.sendPing(globalThis, callframe, "pong", .pong);
}
const MAX_CONTROL_FRAME_PAYLOAD: usize = 125;
fn throwControlFrameTooLarge(globalThis: *jsc.JSGlobalObject, len: usize): bun.JSError {
    return globalThis.throwValue(globalThis.createRangeErrorInstance(
        "The data size must not be greater than {d} bytes. Received {d} bytes.",
        .{ MAX_CONTROL_FRAME_PAYLOAD, len },
    ));
}
inline fn sendPing(
    *_,
    globalThis: *jsc.JSGlobalObject,
    callframe: *jsc.CallFrame,
    comptime name: string,
    comptime opcode: uws.Opcode,
): JSValue ! bun.JSError {
    const args = callframe.arguments_old(2);
    if (_.isClosed()) {
        return JSValue.jsNumber(0);
    }
    if (args.len > 0) {
        let value = args.ptr[0];
        if (!value.isEmptyOrUndefinedOrNull()) {
            if (data := value.asArrayBuffer(globalThis)) {
                const buffer = data.slice();
                if (buffer.len > MAX_CONTROL_FRAME_PAYLOAD) {
                    return throwControlFrameTooLarge(globalThis, buffer.len);
                }
                if (_.isClosed()) {
                    return JSValue.jsNumber(0);
                }
                switch (wsSend(_.websocket(), buffer, opcode, false, true)) {
                    .backpressure => {
                        log("{s}() backpressure ({d} bytes)", .{ name, buffer.len });
                        return JSValue.jsNumber(-1);
                    },
                    .success => {
                        log("{s}() success ({d} bytes)", .{ name, buffer.len });
                        return JSValue.jsNumber(buffer.len);
                    },
                    .dropped => {
                        log("{s}() dropped ({d} bytes)", .{ name, buffer.len });
                        return JSValue.jsNumber(0);
                    },
                }
            } else if (blob := value.as(jsc.WebCore.Blob)) {
                const buffer = blobBytesOrThrow(blob, globalThis, name)?;
                if (buffer.len > MAX_CONTROL_FRAME_PAYLOAD) {
                    return throwControlFrameTooLarge(globalThis, buffer.len);
                }
                if (_.isClosed()) {
                    return JSValue.jsNumber(0);
                }
                switch (wsSend(_.websocket(), buffer, opcode, false, true)) {
                    .backpressure => {
                        log("{s}() backpressure ({d} bytes)", .{ name, buffer.len });
                        return JSValue.jsNumber(-1);
                    },
                    .success => {
                        log("{s}() success ({d} bytes)", .{ name, buffer.len });
                        return JSValue.jsNumber(buffer.len);
                    },
                    .dropped => {
                        log("{s}() dropped ({d} bytes)", .{ name, buffer.len });
                        return JSValue.jsNumber(0);
                    },
                }
            } else if (value.isString()) {
                const js_str = value.toJSString(globalThis)?;
                let string_value = js_str.toSlice(globalThis, bun.default_allocator);
                const _str_guard = DeinitGuard<@TypeOf(string_value)>{ ptr: unsafe { &string_value } };
                const buffer = string_value.slice();
                if (buffer.len > MAX_CONTROL_FRAME_PAYLOAD) {
                    return throwControlFrameTooLarge(globalThis, buffer.len);
                }
                if (_.isClosed()) {
                    return JSValue.jsNumber(0);
                }
                switch (wsSend(_.websocket(), buffer, opcode, false, true)) {
                    .backpressure => {
                        log("{s}() backpressure ({d} bytes)", .{ name, buffer.len });
                        return JSValue.jsNumber(-1);
                    },
                    .success => {
                        log("{s}() success ({d} bytes)", .{ name, buffer.len });
                        return JSValue.jsNumber(buffer.len);
                    },
                    .dropped => {
                        log("{s}() dropped ({d} bytes)", .{ name, buffer.len });
                        return JSValue.jsNumber(0);
                    },
                }
            } else {
                return globalThis.throwPretty("{s} expects a string, Blob, or BufferSource", .{name});
            }
        }
    }
    switch (_.websocket().send([], opcode, false, true)) {
        .backpressure => {
            log("{s}() backpressure ({d} bytes)", .{ name, 0 });
            return JSValue.jsNumber(-1);
        },
        .success => {
            log("{s}() success ({d} bytes)", .{ name, 0 });
            return JSValue.jsNumber(0);
        },
        .dropped => {
            log("{s}() dropped ({d} bytes)", .{ name, 0 });
            return JSValue.jsNumber(0);
        },
    }
}
fn getData(
    *_,
    _: *jsc.JSGlobalObject,
): JSValue {
    log("getData()", .{});
    if (this_value := _.#this_value.tryGet()) {
        return js.dataGetCached(this_value) ?? .js_undefined;
    }
    return .js_undefined;
}
fn setData(
    *_,
    globalObject: *jsc.JSGlobalObject,
    value: jsc.JSValue,
) {
    log("setData()", .{});
    if (this_value := _.#this_value.tryGet()) {
        js.dataSetCached(this_value, globalObject, value);
    }
}
fn getReadyState(
    *_,
    _: *jsc.JSGlobalObject,
): JSValue {
    log("getReadyState()", .{});
    if (_.isClosed()) {
        return JSValue.jsNumber(3);
    }
    return JSValue.jsNumber(1);
}
fn close(
    *_,
    globalThis: *jsc.JSGlobalObject,
    callframe: *jsc.CallFrame,
    // Since close() can lead to the close() callback being called, let's always ensure the `this` value is up to date.
    _: jsc.JSValue,
): JSValue ! bun.JSError {
    const args = callframe.arguments_old(2);
    log("close()", .{});
    if (_.isClosed()) {
        return JSValue.js_undefined;
    }
    const code = brk: {
        if (args.ptr[0] == .zero || args.ptr[0].isUndefined()) {
            // default exception code
            break :brk 1000;
        }
        if (!args.ptr[0].isNumber()) {
            return globalThis.throwInvalidArguments("close requires a numeric code or undefined", .{});
        }
        break :brk args.ptr[0].coerceToInt32(globalThis)?;
    };
    let message_value: ZigString.Slice = brk: {
        if (args.ptr[1] == .zero || args.ptr[1].isUndefined()) break :brk ZigString.Slice.empty;
        break :brk args.ptr[1].toSliceOrNull(globalThis)?;
    };
    const _msg_guard = DeinitGuard<@TypeOf(message_value)>{ ptr: unsafe { &message_value } };
    if (_.isClosed() || _.#flags.closing) {
        return JSValue.js_undefined;
    }
    if (_.#paused) {
        _.#paused = false;
        const sock_ptr: *uws.us_socket_t = unsafe { @ptrCast(_.websocket().raw()) };
        sock_ptr.resumeSocket();
    }
    _.#flags.closing = true;
    let reason = message_value.slice();
    if (reason.len > 123) {
        let end: usize = 123;
        while (end > 0 && (reason[end] & 0xC0) == 0x80) {
            end -= 1;
        }
        reason = reason[0..end];
    }
    _.websocket().end(code, reason);
    return JSValue.js_undefined;
}
fn terminate(
    *_,
    _: *jsc.JSGlobalObject,
    _: *jsc.CallFrame,
    _: jsc.JSValue,
): JSValue ! bun.JSError {
    log("terminate()", .{});
    if (_.isClosed()) {
        return JSValue.js_undefined;
    }
    _.#paused = false;
    _.#flags.closing = true;
    _.websocket().close();
    return JSValue.js_undefined;
}
fn pause(
    *_,
    _: *jsc.JSGlobalObject,
    _: *jsc.CallFrame,
): JSValue ! bun.JSError {
    log("pause()", .{});
    if (_.isClosed()) {
        return JSValue.js_undefined;
    }
    if (!_.#paused) {
        _.#paused = true;
        const sock_ptr: *uws.us_socket_t = unsafe { @ptrCast(_.websocket().raw()) };
        sock_ptr.pause();
    }
    return JSValue.js_undefined;
}
fn doResume(
    *_,
    _: *jsc.JSGlobalObject,
    _: *jsc.CallFrame,
): JSValue ! bun.JSError {
    log("resume()", .{});
    if (_.isClosed()) {
        return JSValue.js_undefined;
    }
    if (_.#paused) {
        _.#paused = false;
        const sock_ptr: *uws.us_socket_t = unsafe { @ptrCast(_.websocket().raw()) };
        sock_ptr.resumeSocket();
    }
    return JSValue.js_undefined;
}
fn getIsPaused(
    *_,
    _: *jsc.JSGlobalObject,
): JSValue {
    if (_.isClosed()) {
        return JSValue.jsBoolean(false);
    }
    return JSValue.jsBoolean(_.#paused);
}
fn getBinaryType(
    *_,
    globalThis: *jsc.JSGlobalObject,
): JSValue ! bun.JSError {
    log("getBinaryType()", .{});
    return switch (_.#flags.binary_type) {
        .Uint8Array => globalThis.commonStrings().uint8array(),
        .Buffer => globalThis.commonStrings().nodebuffer(),
        .ArrayBuffer => globalThis.commonStrings().arraybuffer(),
        .Blob => bun.String.static("blob").toJS(globalThis),
    };
}
fn setBinaryType(*_, globalThis: *jsc.JSGlobalObject, value: jsc.JSValue) ! bun.JSError {
    log("setBinaryType()", .{});
    if (value.isString()) {
        let slice = value.toSlice(globalThis, bun.default_allocator)?;
        defer slice.deinit();
        if (std.mem.eql(u8, slice.slice(), "blob")) {
            _.#flags.binary_type = .Blob;
            return;
        }
    }
    const btype = jsc.ArrayBuffer.BinaryType.fromJSValue(globalThis, value)?;
    switch (btype ??
        // some other value which we don't support
        .Float64Array) {
        .ArrayBuffer => {
            _.#flags.binary_type = .ArrayBuffer;
            return;
        },
        .Buffer => {
            _.#flags.binary_type = .Buffer;
            return;
        },
        .Uint8Array => {
            _.#flags.binary_type = .Uint8Array;
            return;
        },
        else => {
            return globalThis.throw("binaryType must be either \"uint8array\", \"arraybuffer\", \"nodebuffer\", or \"blob\"", .{});
        },
    }
}
fn getBufferedAmount(
    *_,
    _: *jsc.JSGlobalObject,
    _: *jsc.CallFrame,
): JSValue ! bun.JSError {
    log("getBufferedAmount()", .{});
    if (_.isClosed()) {
        return JSValue.jsNumber(0);
    }
    return JSValue.jsNumber(_.websocket().getBufferedAmount());
}
fn subscribe(
    *_,
    globalThis: *jsc.JSGlobalObject,
    callframe: *jsc.CallFrame,
): JSValue ! bun.JSError {
    const args = callframe.arguments_old(1);
    if (args.len < 1) {
        return globalThis.throw("subscribe requires at least 1 argument", .{});
    }
    if (_.isClosed()) {
        return JSValue.false;
    }
    if (!args.ptr[0].isString()) {
        return globalThis.throwInvalidArgumentTypeValue("topic", "string", args.ptr[0]);
    }
    let topic = args.ptr[0].toSlice(globalThis, bun.default_allocator)?;
    const _topic_guard = DeinitGuard<@TypeOf(topic)>{ ptr: unsafe { &topic } };
    if (topic.len == 0) {
        return globalThis.throw("subscribe requires a non-empty topic name", .{});
    }
    if (_.isClosed()) {
        return JSValue.false;
    }
    return JSValue.jsBoolean(_.websocket().subscribe(topic.slice()));
}
fn unsubscribe(*_, globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): JSValue ! bun.JSError {
    const args = callframe.arguments_old(1);
    if (args.len < 1) {
        return globalThis.throw("unsubscribe requires at least 1 argument", .{});
    }
    if (_.isClosed()) {
        return JSValue.false;
    }
    if (!args.ptr[0].isString()) {
        return globalThis.throwInvalidArgumentTypeValue("topic", "string", args.ptr[0]);
    }
    let topic = args.ptr[0].toSlice(globalThis, bun.default_allocator)?;
    const _topic_guard = DeinitGuard<@TypeOf(topic)>{ ptr: unsafe { &topic } };
    if (topic.len == 0) {
        return globalThis.throw("unsubscribe requires a non-empty topic name", .{});
    }
    if (_.isClosed()) {
        return JSValue.false;
    }
    return JSValue.jsBoolean(_.websocket().unsubscribe(topic.slice()));
}
fn isSubscribed(
    *_,
    globalThis: *jsc.JSGlobalObject,
    callframe: *jsc.CallFrame,
): JSValue ! bun.JSError {
    const args = callframe.arguments_old(1);
    if (args.len < 1) {
        return globalThis.throw("isSubscribed requires at least 1 argument", .{});
    }
    if (_.isClosed()) {
        return JSValue.false;
    }
    if (!args.ptr[0].isString()) {
        return globalThis.throwInvalidArgumentTypeValue("topic", "string", args.ptr[0]);
    }
    let topic = args.ptr[0].toSlice(globalThis, bun.default_allocator)?;
    const _topic_guard = DeinitGuard<@TypeOf(topic)>{ ptr: unsafe { &topic } };
    if (topic.len == 0) {
        return globalThis.throw("isSubscribed requires a non-empty topic name", .{});
    }
    if (_.isClosed()) {
        return JSValue.false;
    }
    return JSValue.jsBoolean(_.websocket().isSubscribed(topic.slice()));
}
fn getSubscriptions(
    *_,
    globalThis: *jsc.JSGlobalObject,
): JSValue ! bun.JSError {
    if (_.isClosed()) {
        return JSValue.createEmptyArray(globalThis, 0)?;
    }
    // Get the JSValue directly from C++
    return _.websocket().getTopicsAsJSArray(globalThis);
}
fn getRemoteAddress(
    *_,
    globalThis: *jsc.JSGlobalObject,
): JSValue ! bun.JSError {
    if (_.isClosed()) {
        return JSValue.js_undefined;
    }
    let buf: [64]u8 = std.mem.zeroes([64]u8);
    let text_buf: [512]u8 = undefined;
    const address_bytes = _.websocket().getRemoteAddress(&buf);
    const address: std.net.Address = switch (address_bytes.len) {
        4 => std.net.Address.initIp4(address_bytes[0..4].*, 0),
        16 => std.net.Address.initIp6(address_bytes[0..16].*, 0, 0, 0),
        else => return JSValue.js_undefined,
    };
    const text = bun.fmt.formatIp(address, &text_buf) catch unreachable;
    return bun.String.createUTF8ForJS(globalThis, text);
}
}
