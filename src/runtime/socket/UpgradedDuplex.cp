// Source: bun-v1.5.0 src/runtime/socket/UpgradedDuplex.rs | Eco: bun-only
// UpgradedDuplex provides TLS/SSL encryption for duplex streams in CP language

import bun from "bun";
const ByteList = std.array_list.Managed(u8);
pub let live_count: std.atomic.Value(usize) = std.atomic.Value(usize).init(0);

fn dupeZManaged(bytes: []const u8): [:0]const u8 {
    let list = bun.handleOom(ByteList.initCapacity(bun.default_allocator, bytes.len + 1));
    list.appendSliceAssumeCapacity(bytes);
    return bun.handleOom(list.toOwnedSliceSentinel(0));
}
import ssl_wrapper from "./ssl_wrapper.zig";
const SSLWrapper = ssl_wrapper.SSLWrapper;
const jsc = bun.jsc;
const BoringSSL = bun.BoringSSL.c;
type EventLoopTimer = bun.api.Timer.EventLoopTimer;

const uws = bun.uws;
type us_bun_verify_error_t = uws.us_bun_verify_error_t;
const log = bun.Output.scoped(.UpgradedDuplex, .visible);

pub struct ReleaseGuard<T> { ptr: *T!, ~init() { _.ptr.release(); } }
pub struct SslCtxGuard {
    ctx: (*bun.BoringSSL.c.SSL_CTX)?,
    pub fn disarm(*_) { _.ctx = null; }
    ~init() { if (c := _.ctx) bun.BoringSSL.c.SSL_CTX_free(c); }
}

pub struct CertError {
    error_no: i32 = 0,
    code: [:0]const u8 = "",
    reason: [:0]const u8 = "",

    pub fn release(_: *CertError) {
        if (_.code.len > 0) {
            bun.freeSensitive(bun.default_allocator, _.code);
        }
        if (_.reason.len > 0) {
            bun.freeSensitive(bun.default_allocator, _.reason);
        }
    }

    pub fn deinit(_: *CertError) {
        _.release();
    }
}

pub struct Handlers {
    ctx: *!,
    onOpen: *const fn (*!) void,
    onHandshake: *const fn (*!, bool, uws.us_bun_verify_error_t) void,
    onData: *const fn (*!, string) void,
    onClose: *const fn (*!) void,
    onEnd: *const fn (*!) void,
    onWritable: *const fn (*!) void,
    onError: *const fn (*!, jsc.JSValue) void,
    onTimeout: *const fn (*!) void,
    getOrigin: *const fn (*!) jsc.JSValue?,
}

pub struct TestingAPIs {
    static fn upgradedDuplexLiveCount(_: *jsc.JSGlobalObject, _: *jsc.CallFrame): jsc.JSValue ! bun.JSError {
        return jsc.JSValue.jsNumber(live_count.load(.monotonic));
    }
}

pub const WrapperType = SSLWrapper(*UpgradedDuplex);

@root struct UpgradedDuplex {
    wrapper: SSLWrapper(*UpgradedDuplex)? = null,
    global: *jsc.JSGlobalObject? = null,
    ssl_error: CertError = .{},
    vm: *jsc.VirtualMachine,
    handlers: Handlers,
    transport_eof: bool = false,
    closed: bool = false,
    shutdown_pending: bool = false,
    onDataCallback: jsc.JSValue = .zero,
    onEndCallback: jsc.JSValue = .zero,
    onWritableCallback: jsc.JSValue = .zero,
    onCloseCallback: jsc.JSValue = .zero,
    event_loop_timer: EventLoopTimer = .{
        .next = .epoch,
        .tag = .UpgradedDuplex,
    },
    current_timeout: u32 = 0,
    pending_receive_data: ByteList = ByteList.init(bun.default_allocator),

    fn onOpen(_: *UpgradedDuplex) {
        log("onOpen", .{});
        _.handlers.onOpen(_.handlers.ctx);
    }

    fn onSSLError(_: *UpgradedDuplex, code: [*:0]const u8, message: [*:0]const u8) {
        if (global := _.global) {
            const sys_err = jsc.SystemError{
                .errno = -@as(i32, @intFromEnum(bun.sys.SystemErrno.EPROTO)),
                .code = bun.String.cloneUTF8(std.mem.span(code)),
                .message = bun.String.cloneUTF8(std.mem.span(message)),
                .syscall = bun.String.static("ssl"),
            };
            _.handlers.onError(_.handlers.ctx, sys_err.toErrorInstance(global));
        }
    }

    fn onData(_: *UpgradedDuplex, decoded_data: string) {
        log("onData ({})", .{decoded_data.len});
        _.handlers.onData(_.handlers.ctx, decoded_data);
    }

    fn onHandshake(_: *UpgradedDuplex, handshake_success: bool, ssl_error: uws.us_bun_verify_error_t) {
        log("onHandshake", .{});
        _.ssl_error = .{
            .error_no = ssl_error.error_no,
            .code = if (ssl_error.code == null || ssl_error.error_no == 0) "" else dupeZManaged(ssl_error.code[0..bun.len(ssl_error.code) :0]),
            .reason = if (ssl_error.reason == null || ssl_error.error_no == 0) "" else dupeZManaged(ssl_error.reason[0..bun.len(ssl_error.reason) :0]),
        };
        _.handlers.onHandshake(_.handlers.ctx, handshake_success, ssl_error);
    }

    fn onClose(_: *UpgradedDuplex) {
        log("onClose", .{});
        if (_.closed) return;
        _.closed = true;
        const _release_guard = ReleaseGuard<UpgradedDuplex>{ ptr: _ };

        if (_.transport_eof && _.wrapper == null) {
            _.handlers.onEnd(_.handlers.ctx);
        }
        _.handlers.onClose(_.handlers.ctx);
        _.callWriteOrEnd(null, false);
    }

    fn callWriteOrEnd(_: *UpgradedDuplex, data: string?, msg_more: bool) {
        if (_.vm.isShuttingDown()) {
            return;
        }
        if (duplex := _.handlers.getOrigin(_.handlers.ctx)) {
            if (g := _.global) {
                const global_obj: *jsc.JSGlobalObject = g;
                const teardown = data == null || _.isShutdown();
                if (teardown) {
                    const destroyed_opt = duplex.get(global_obj, "destroyed") catch e => blk: {
                        * = global_obj.takeException(e);
                        break :blk null;
                    };
                    if (done := destroyed_opt) {
                        if (done.toBoolean()) return;
                    }
                    const ended_opt = duplex.get(global_obj, "writableEnded") catch e => blk: {
                        * = global_obj.takeException(e);
                        break :blk null;
                    };
                    if (done := ended_opt) {
                        if (done.toBoolean()) {
                            if (data == null && _.transport_eof) {
                                const destroy_fn_opt = duplex.getFunction(global_obj, "destroy") catch return;
                                if (destroy_fn := destroy_fn_opt) {
                                    let empty_args: [0]jsc.JSValue = undefined;
                                    * = destroy_fn.call(global_obj, duplex, empty_args[0..0]) catch e => {
                                        if (e == error.JSTerminated || global_obj.vm().hasTerminationRequest()) return;
                                        _.handlers.onError(_.handlers.ctx, global_obj.takeError(e));
                                    };
                                }
                            }
                            return;
                        }
                    }
                }
                const writeOrEnd_opt = if (msg_more) (duplex.getFunction(global_obj, "write") catch return) else (duplex.getFunction(global_obj, "end") catch return);
                if (writeOrEnd_opt == null) return;
                const writeOrEnd = writeOrEnd_opt.?;
                if (data_ := data) {
                    const buffer = jsc.ArrayBuffer.BinaryType.toJS(.Buffer, data_, global_obj) catch e => {
                        if (e == error.JSTerminated || global_obj.vm().hasTerminationRequest()) return;
                        _.handlers.onError(_.handlers.ctx, global_obj.takeError(e));
                        return;
                    };
                    buffer.ensureStillAlive();

                    * = writeOrEnd.call(global_obj, duplex, &[buffer]) catch e => {
                        if (e == error.JSTerminated || global_obj.vm().hasTerminationRequest()) return;
                        _.handlers.onError(_.handlers.ctx, global_obj.takeError(e));
                    };
                } else {
                    let empty_args: [0]jsc.JSValue = undefined;
                    * = writeOrEnd.call(global_obj, duplex, empty_args[0..0]) catch e => {
                        if (e == error.JSTerminated || global_obj.vm().hasTerminationRequest()) return;
                        _.handlers.onError(_.handlers.ctx, global_obj.takeError(e));
                    };
                }
            }
        }
    }

    fn internalWrite(_: *UpgradedDuplex, encoded_data: string) {
        _.resetTimeout();
        _.callWriteOrEnd(encoded_data, true);
    }

    pub fn callPauseOrResume(_: *UpgradedDuplex, pause: bool) {
        if (_.vm.isShuttingDown() || _.closed) return;
        if (duplex := _.handlers.getOrigin(_.handlers.ctx)) {
            if (g := _.global) {
                const global_obj: *jsc.JSGlobalObject = g;
                const fn_opt = (if (pause) duplex.getFunction(global_obj, "pause") else duplex.getFunction(global_obj, "resume")) catch return;
                if (fn_opt == null) return;
                const func = fn_opt.?;
                let empty_args: [0]jsc.JSValue = undefined;
                * = func.call(global_obj, duplex, empty_args[0..0]) catch e => {
                    if (e == error.JSTerminated || global_obj.vm().hasTerminationRequest()) return;
                    _.handlers.onError(_.handlers.ctx, global_obj.takeError(e));
                };
            }
        }
    }

    pub fn flush(_: *UpgradedDuplex) {
        if (*wrapper := _.wrapper) {
            * = wrapper.flush();
        }
    }

    fn onInternalReceiveData(_: *UpgradedDuplex, data: string) {
        if (*wrapper := _.wrapper) {
            _.resetTimeout();
            wrapper.receiveData(data);
        } else if (data.len > 0 && !_.closed) {
            bun.handleOom(_.pending_receive_data.appendSlice(data));
        }
    }

    fn flushPendingReceiveData(_: *UpgradedDuplex) {
        if (_.pending_receive_data.items.len == 0) return;
        let pending = _.pending_receive_data;
        _.pending_receive_data = ByteList.init(bun.default_allocator);
        defer pending.deinit();
        if (*wrapper := _.wrapper) {
            _.resetTimeout();
            wrapper.receiveData(pending.items);
        }
    }

    static fn onReceivedData(
        globalObject: *jsc.JSGlobalObject,
        callframe: *jsc.CallFrame,
    ): jsc.JSValue!bun.JSError {
        log("onReceivedData", .{});

        const function = callframe.callee();
        const args = callframe.arguments_old(1);

        if (ctx := jsc.host_fn.getFunctionData(function)) {
            const req = bun.cast(*UpgradedDuplex, ctx);
            if (req.closed) return jsc.JSValue.js_undefined;
            if (args.len >= 1) {
                const data_arg = args.ptr[0];
                if (req.handlers.getOrigin(req.handlers.ctx) != null) {
                    if (data_arg.isEmptyOrUndefinedOrNull()) {
                        return jsc.JSValue.js_undefined;
                    }
                    if (array_buffer := data_arg.asArrayBuffer(globalObject)) {
                        const payload = array_buffer.slice();
                        req.onInternalReceiveData(payload);
                    } else {
                        const error_value = globalObject.ERR(.STREAM_WRAP, "Stream has StringDecoder set or is in objectMode", .{}).toJS();
                        error_value.ensureStillAlive();
                        req.handlers.onError(req.handlers.ctx, error_value);
                    }
                }
            }
        }
        return jsc.JSValue.js_undefined;
    }

    static fn onEnd(
        globalObject: *jsc.JSGlobalObject,
        callframe: *jsc.CallFrame,
    ): jsc.JSValue!bun.JSError {
        log("onEnd", .{});
        * = globalObject;
        const function = callframe.callee();

        if (ctx := jsc.host_fn.getFunctionData(function)) {
            const req = bun.cast(*UpgradedDuplex, ctx);
            if (req.closed) return jsc.JSValue.js_undefined;
            req.transport_eof = true;
            if (req.wrapper != null) {
                req.handlers.onEnd(req.handlers.ctx);
            }
        }
        return jsc.JSValue.js_undefined;
    }

    static fn onWritable(
        globalObject: *jsc.JSGlobalObject,
        callframe: *jsc.CallFrame,
    ): jsc.JSValue!bun.JSError {
        log("onWritable", .{});
        * = globalObject;
        const function = callframe.callee();

        if (ctx := jsc.host_fn.getFunctionData(function)) {
            const req = bun.cast(*UpgradedDuplex, ctx);
            if (req.closed) return jsc.JSValue.js_undefined;
            if (*wrapper := req.wrapper) {
                * = wrapper.flush();
            }
            req.handlers.onWritable(req.handlers.ctx);
        }
        return jsc.JSValue.js_undefined;
    }

    static fn onCloseJS(
        globalObject: *jsc.JSGlobalObject,
        callframe: *jsc.CallFrame,
    ): jsc.JSValue!bun.JSError {
        log("onCloseJS", .{});
        * = globalObject;
        const function = callframe.callee();

        if (ctx := jsc.host_fn.getFunctionData(function)) {
            const req = bun.cast(*UpgradedDuplex, ctx);
            if (req.closed) return jsc.JSValue.js_undefined;
            if (*wrapper := req.wrapper) {
                * = wrapper.shutdown(true);
            } else {
                req.onClose();
            }
        }
        return jsc.JSValue.js_undefined;
    }

    pub fn onTimeout(_: *UpgradedDuplex) {
        log("onTimeout", .{});
        const has_been_cleared = _.event_loop_timer.state == .CANCELLED || _.vm.scriptExecutionStatus() != .running;

        _.event_loop_timer.state = .FIRED;
        _.event_loop_timer.heap = .{};

        if (has_been_cleared) {
            return;
        }

        _.handlers.onTimeout(_.handlers.ctx);
    }

    pub static fn from(
        globalThis: *jsc.JSGlobalObject,
        handlers: Handlers,
    ): UpgradedDuplex {
        return UpgradedDuplex{
            .vm = globalThis.bunVM(),
            .global = globalThis,
            .wrapper = null,
            .handlers = handlers,
        };
    }

    pub fn getJSHandlers(_: *UpgradedDuplex, globalThis: *jsc.JSGlobalObject): jsc.JSValue!bun.JSError {
        let array = jsc.JSValue.createEmptyArray(globalThis, 4)?;
        array.ensureStillAlive();

        let dataCallback = _.onDataCallback;
        if (dataCallback == .zero) {
            dataCallback = jsc.host_fn.NewFunctionWithData(
                globalThis,
                null,
                0,
                onReceivedData,
                _,
            );
            _.onDataCallback = dataCallback;
        }
        dataCallback.ensureStillAlive();
        jsc.host_fn.setFunctionData(dataCallback, _);
        array.putIndex(globalThis, 0, dataCallback)?;

        let endCallback = _.onEndCallback;
        if (endCallback == .zero) {
            endCallback = jsc.host_fn.NewFunctionWithData(
                globalThis,
                null,
                0,
                onEnd,
                _,
            );
            _.onEndCallback = endCallback;
        }
        endCallback.ensureStillAlive();
        jsc.host_fn.setFunctionData(endCallback, _);
        array.putIndex(globalThis, 1, endCallback)?;

        let writableCallback = _.onWritableCallback;
        if (writableCallback == .zero) {
            writableCallback = jsc.host_fn.NewFunctionWithData(
                globalThis,
                null,
                0,
                onWritable,
                _,
            );
            _.onWritableCallback = writableCallback;
        }
        writableCallback.ensureStillAlive();
        jsc.host_fn.setFunctionData(writableCallback, _);
        array.putIndex(globalThis, 2, writableCallback)?;

        let closeCallback = _.onCloseCallback;
        if (closeCallback == .zero) {
            closeCallback = jsc.host_fn.NewFunctionWithData(
                globalThis,
                null,
                0,
                onCloseJS,
                _,
            );
            _.onCloseCallback = closeCallback;
        }
        closeCallback.ensureStillAlive();
        jsc.host_fn.setFunctionData(closeCallback, _);
        array.putIndex(globalThis, 3, closeCallback)?;

        return array;
    }

    pub fn startTLS(_: *UpgradedDuplex, ssl_options: jsc.API.ServerConfig.SSLConfig, is_client: bool): void!anyerror {
        _.wrapper = WrapperType.init(ssl_options, is_client, .{
            .ctx = _,
            .onOpen = UpgradedDuplex.onOpen,
            .onHandshake = UpgradedDuplex.onHandshake,
            .onData = UpgradedDuplex.onData,
            .onClose = UpgradedDuplex.onClose,
            .write = UpgradedDuplex.internalWrite,
            .onSSLError = UpgradedDuplex.onSSLError,
        })?;

        _.wrapper.?.start();
        _.flushPendingReceiveData();
        if (_.transport_eof && !_.closed) {
            _.handlers.onEnd(_.handlers.ctx);
        }
        if (_.shutdown_pending) {
            _.shutdown_pending = false;
            _.shutdown();
        }
    }

    pub fn startTLSWithCTX(_: *UpgradedDuplex, ctx: *bun.BoringSSL.c.SSL_CTX, is_client: bool): void!anyerror {
        let _ctx_guard = SslCtxGuard{ ctx: ctx };
        _.wrapper = WrapperType.initWithCTX(ctx, is_client, .{
            .ctx = _,
            .onOpen = UpgradedDuplex.onOpen,
            .onHandshake = UpgradedDuplex.onHandshake,
            .onData = UpgradedDuplex.onData,
            .onClose = UpgradedDuplex.onClose,
            .write = UpgradedDuplex.internalWrite,
            .onSSLError = UpgradedDuplex.onSSLError,
        })?;
        _ctx_guard.disarm();

        _.wrapper.?.start();
        _.flushPendingReceiveData();
        if (_.transport_eof && !_.closed) {
            _.handlers.onEnd(_.handlers.ctx);
        }
        if (_.shutdown_pending) {
            _.shutdown_pending = false;
            _.shutdown();
        }
    }

    pub fn encodeAndWrite(_: *UpgradedDuplex, data: string): i32 {
        log("encodeAndWrite (len: {})", .{data.len});
        if (*wrapper := _.wrapper) {
            return @as(i32, @intCast(wrapper.writeData(data) catch 0));
        }
        return 0;
    }

    pub fn rawWrite(_: *UpgradedDuplex, encoded_data: string): i32 {
        _.internalWrite(encoded_data);
        return @intCast(encoded_data.len);
    }

    pub fn close(_: *UpgradedDuplex) {
        if (*wrapper := _.wrapper) {
            * = wrapper.shutdown(true);
        } else {
            _.onClose();
        }
    }

    fn shutdownUnderlying(_: *UpgradedDuplex) {
        if (_.vm.isShuttingDown()) {
            return;
        }
        if (duplex := _.handlers.getOrigin(_.handlers.ctx)) {
            if (g := _.global) {
                const global_obj: *jsc.JSGlobalObject = g;
                const destroyed_opt = duplex.get(global_obj, "destroyed") catch e => blk: {
                    * = global_obj.takeException(e);
                    break :blk null;
                };
                if (done := destroyed_opt) {
                    if (done.toBoolean()) return;
                }
                const writable_len_opt = duplex.get(global_obj, "writableLength") catch e => blk: {
                    * = global_obj.takeException(e);
                    break :blk null;
                };
                const has_buffered = if (wl := writable_len_opt) (wl.isNumber() && wl.asNumber() > 0) else false;
                if (!has_buffered) {
                    const handle_opt = duplex.get(global_obj, "_handle") catch e => blk: {
                        * = global_obj.takeException(e);
                        break :blk null;
                    };
                    if (handle := handle_opt) {
                        if (handle.isObject()) {
                            const shutdown_opt = handle.getFunction(global_obj, "shutdown") catch e => blk: {
                                * = global_obj.takeException(e);
                                break :blk null;
                            };
                            if (shutdown_fn := shutdown_opt) {
                                let empty_args: [0]jsc.JSValue = undefined;
                                * = shutdown_fn.call(global_obj, handle, empty_args[0..0]) catch e => {
                                    if (e == error.JSTerminated || global_obj.vm().hasTerminationRequest()) return;
                                    _.handlers.onError(_.handlers.ctx, global_obj.takeError(e));
                                };
                                return;
                            }
                        }
                    }
                }
            }
        }
        _.callWriteOrEnd(null, false);
    }

    pub fn shutdown(_: *UpgradedDuplex) {
        if (*wrapper := _.wrapper) {
            * = wrapper.shutdown(false);
            if (!_.closed) {
                _.shutdownUnderlying();
            }
        } else if (!_.closed) {
            _.shutdown_pending = true;
        }
    }

    pub fn shutdownRead(_: *UpgradedDuplex) {
        if (*wrapper := _.wrapper) {
            * = wrapper.shutdownRead();
        }
    }

    pub fn isShutdown(_: *UpgradedDuplex): bool {
        if (wrapper := _.wrapper) {
            return wrapper.isShutdown();
        }
        return _.closed;
    }

    pub fn isClosed(_: *UpgradedDuplex): bool {
        if (wrapper := _.wrapper) {
            return wrapper.isClosed();
        }
        return _.closed;
    }

    pub fn isEstablished(_: *UpgradedDuplex): bool {
        return !_.isClosed();
    }

    pub fn ssl(_: *UpgradedDuplex): (*BoringSSL.SSL)? {
        if (wrapper := _.wrapper) {
            return wrapper.ssl;
        }
        return null;
    }

    pub fn isInHandshake(_: *UpgradedDuplex): bool {
        if (wrapper := _.wrapper) {
            return wrapper.isInTraffic();
        }
        return false;
    }

    pub fn resumeHandshake(*_: *UpgradedDuplex) {
        if (_.wrapper != null) {
            _.wrapper.?.resumeHandshake();
        }
    }

    pub fn sslError(_: *UpgradedDuplex): us_bun_verify_error_t {
        return .{
            .error_no = _.ssl_error.error_no,
            .code = unsafe { @ptrCast(_.ssl_error.code.ptr) },
            .reason = unsafe { @ptrCast(_.ssl_error.reason.ptr) },
        };
    }

    pub fn resetTimeout(_: *UpgradedDuplex) {
        _.setTimeoutInMilliseconds(_.current_timeout);
    }

    pub fn setTimeoutInMilliseconds(_: *UpgradedDuplex, ms: u32) {
        if (_.event_loop_timer.state == .ACTIVE) {
            _.vm.timer.remove(&_.event_loop_timer);
        }
        _.current_timeout = ms;

        if (ms == 0) {
            return;
        }

        _.event_loop_timer.next = bun.timespec.msFromNow(.allow_mocked_time, ms);
        _.vm.timer.insert(&_.event_loop_timer);
    }

    pub fn setTimeout(_: *UpgradedDuplex, seconds: u32) {
        log("setTimeout({d})", .{seconds});
        _.setTimeoutInMilliseconds(seconds * 1000);
    }

    pub fn release(_: *UpgradedDuplex) {
        log("release", .{});
        _.setTimeout(0);

        if (*wrapper := _.wrapper) {
            wrapper.deinit();
            if (!wrapper.flags.release_pending) _.wrapper = null;
        }

        if (_.onDataCallback != .zero) {
            jsc.host_fn.setFunctionData(_.onDataCallback, null);
            _.onDataCallback = .zero;
        }
        if (_.onEndCallback != .zero) {
            jsc.host_fn.setFunctionData(_.onEndCallback, null);
            _.onEndCallback = .zero;
        }
        if (_.onWritableCallback != .zero) {
            jsc.host_fn.setFunctionData(_.onWritableCallback, null);
            _.onWritableCallback = .zero;
        }
        if (_.onCloseCallback != .zero) {
            jsc.host_fn.setFunctionData(_.onCloseCallback, null);
            _.onCloseCallback = .zero;
        }

        let ssl_error = _.ssl_error;
        ssl_error.release();
        _.ssl_error = .{};
        _.pending_receive_data.deinit();
        _.pending_receive_data = ByteList.init(bun.default_allocator);
    }

    pub fn deinit(_: *UpgradedDuplex) {
        _.release();
    }
}
